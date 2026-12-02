#include "dream/runtime/system.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>

#include "dream/runtime/hle/bios.h"
#include "dream/runtime/fenv.h"
#include "dream/runtime/sh4/ops.h"
#ifdef DREAM_DEV_INTERPRETER
#include "dream/runtime/devinterp/interpreter.h"
#endif

namespace dream {

void System::require_quiescent_checkpoint() const {
    if (nesting != 0 || !frame_pcs.empty() || !frame_sps.empty() ||
        advancing_for_device || sched.dispatching())
        throw std::logic_error("core checkpoint requires a quiescent CPU boundary");
}

System::CoreCheckpoint System::checkpoint_core() const {
    require_quiescent_checkpoint();
    if (ctx.cycles < sched.now())
        throw std::logic_error("CPU clock is behind the checkpoint scheduler");
    CoreCheckpoint state;
    state.owner = this;
    state.cpu = ctx;
    state.memory = memory.checkpoint();
    state.scheduler = sched.checkpoint();
    state.cpu_interrupts = intc.checkpoint();
    state.timers = tmu.checkpoint();
    state.bus_interrupts = holly.checkpoint();
    state.video_timing = spg.checkpoint();
    return state;
}

void System::restore_core_checkpoint(const CoreCheckpoint& state) {
    require_quiescent_checkpoint();
    if (state.owner != this || state.cpu.cycles < state.scheduler.now)
        throw std::invalid_argument("core checkpoint owner or clock mismatch");
    // All potentially failing checks precede mutation. Scheduler restore performs
    // its allocation before changing time; all operations after it are fixed-size.
    memory.validate_checkpoint(state.memory);
    tmu.validate_checkpoint(state.timers);
    spg.validate_checkpoint(state.video_timing);
    sched.restore_checkpoint(state.scheduler);
    memory.restore_checkpoint(state.memory);
    tmu.apply_checkpoint(state.timers);
    holly.restore_checkpoint(state.bus_interrupts);
    intc.restore_checkpoint(state.cpu_interrupts);
    spg.apply_checkpoint(state.video_timing);
    ctx = state.cpu;
    fenv::apply(fenv::from_fpscr(ctx.fpscr));
}

System::System() : tmu(sched, intc), holly(intc), spg(sched, holly) {
    memory.map_p4(sh4::Intc::kBase, sh4::Intc::kBase + 0x10, &intc);
    memory.map_p4(sh4::Tmu::kBase, sh4::Tmu::kEnd, &tmu);
    memory.map_mmio(holly::Intc::kBase, holly::Intc::kEnd, &holly);
    memory.map_mmio(pvr::Spg::kRegLo, pvr::Spg::kRegHi, &spg);
    memory.map_mmio(pvr::Spg::kStatus, pvr::Spg::kStatus + 4, &spg);
    reset();
}

System::~System() {
    if (sh4::hooks() == this)
        sh4::set_hooks(nullptr);
}

void System::reset() {
    ctx = sh4::Ctx{};
    ctx.sr = 0x700000F0u;
    sh4::write_fpscr(ctx, 0x00040001u);
    ctx.next_event = 0;
    tmu.reset();
    holly.reset();
    spg.reset();
    interrupts_delivered = traps_taken = 0;
    nesting = max_nesting = 0;
}

void System::install() {
    sh4::set_hooks(this);
    // Devices live in the present: bring the scheduler up to the guest clock before any register
    // access, so timers and drive status reflect the cycles emitted code has accumulated since the
    // last interrupt poll. Guarded because an event run here may itself touch a device.
    memory.on_device_access = [this] {
        if (advancing_for_device || sched.now() >= ctx.cycles)
            return;
        advancing_for_device = true;
        sched.advance_to(ctx.cycles);
        advancing_for_device = false;
    };
}

void System::arm_next_poll(sh4::Ctx& c) noexcept {
    // Poll again when the next event is due, or immediately if something is already deliverable.
    c.next_event = intc.select(sh4::read_sr(c)) ? c.cycles : sched.next_deadline();
}

// SH-4 exception entry (SH7750 manual 5.x; Flycast Do_Interrupt): SSR/SPC/SGR saved, BL, MD and
// RB set (bank swap), then the handler at VBR + offset runs as a nested guest call until its RTE.
void System::enter_exception(sh4::Ctx& c, ::dream::Memory& m, std::uint32_t vector_offset) {
    std::array<std::uint32_t, 16> registers_before;
    std::copy(c.r, c.r + 16, registers_before.begin());
    c.ssr = sh4::read_sr(c);
    c.spc = c.pc;
    c.sgr = c.r[15];
    sh4::write_sr(c, c.ssr | sh4::SR_BL | sh4::SR_MD | sh4::SR_RB);
    const std::uint32_t handler = c.vbr + vector_offset;
    c.pc = handler;
    ++nesting;
    max_nesting = std::max(max_nesting, nesting);
    frame_pcs.push_back(c.spc);
    frame_sps.push_back(c.sgr);
    // A non-local return inside the handler unwinds through here: keep the frame books straight.
    struct Frame {
        System& s;
        ~Frame() {
            s.frame_pcs.pop_back();
            s.frame_sps.pop_back();
            --s.nesting;
        }
    } frame{*this};
    static const bool trace = std::getenv("DREAM_TRACE_NONLOCAL") != nullptr;
    const std::uint32_t pr_before = c.pr, sp_before = c.r[15];
    if (trace)
        std::fprintf(stderr, "irq: vector 0x%03x at pc 0x%08x pr 0x%08x r15 0x%08x nesting %u\n",
                     vector_offset, c.spc, c.pr, c.r[15], nesting);
    struct Report {
        const bool on;
        sh4::Ctx& c;
        std::uint32_t pr, sp;
        const std::array<std::uint32_t, 16>& registers_before;
        ~Report() {
            if (std::getenv("DREAM_TRACE_IRQ_REGS") && std::uncaught_exceptions() == 0) {
                for (unsigned i = 0; i < 16; ++i)
                    if (registers_before[i] != c.r[i])
                        std::fprintf(stderr, "irq register changed: pc %08x r%u %08x -> %08x\n",
                                     c.spc, i, registers_before[i], c.r[i]);
            }
            if (on)
                std::fprintf(stderr, "irq done: pr 0x%08x -> 0x%08x, r15 0x%08x -> 0x%08x\n", pr,
                             c.pr, sp, c.r[15]);
        }
    } report{trace, c, pr_before, sp_before, registers_before};
#ifdef DREAM_DEV_INTERPRETER
    if (interpret_all) {
        devinterp::Options iopt;
        iopt.call_translated = false;
        iopt.native_lo = hle::Bios::kHookSystem;
        iopt.native_hi = hle::Bios::kHookGd2 + 2;
        devinterp::run(c, m, 0, iopt, nullptr);  // the handler's RTE ends the run
    } else
#endif
        sh4::call_indirect(c, m, handler);  // returns after the handler's RTE
}

unsigned System::deliver_pending(sh4::Ctx& c, ::dream::Memory& m) {
    unsigned delivered = 0;
    while (auto sel = intc.select(sh4::read_sr(c))) {
        memory.intevt = sel->intevt;
        ++interrupts_delivered;
        ++delivered;
        enter_exception(c, m, 0x600);
        if (delivered > 64)  // a handler that never clears its source would loop forever
            break;
    }
    return delivered;
}

void System::on_poll(sh4::Ctx& c, ::dream::Memory& m) {
    if (c.cycles > sched.now())
        sched.advance_to(c.cycles);  // devices raise their interrupts here
    deliver_pending(c, m);
    arm_next_poll(c);
    if (on_quiescent_poll && &c == &ctx && &m == &memory && nesting == 0 &&
        !advancing_for_device && !sched.dispatching())
        on_quiescent_poll(*this);
}

void System::on_trapa(sh4::Ctx& c, ::dream::Memory& m, std::uint32_t imm) {
    memory.tra = (imm & 0xFFu) << 2;
    memory.expevt = 0x160;
    ++traps_taken;
    enter_exception(c, m, 0x100);
    arm_next_poll(c);
}

void System::on_rte(sh4::Ctx& c, ::dream::Memory& m) {
    const bool switched =
        !frame_pcs.empty() && (c.spc != frame_pcs.back() || c.r[15] != frame_sps.back());
    sh4::write_sr(c, c.ssr);
    c.pc = c.spc;
    if (switched) {
        // The handler resumes a different context (Katana's scheduler ran inside the VBlank
        // handler): the interrupted host frames belong to the suspended task. Drop them and let
        // run_guest re-enter the resumed task at its SPC (docs/emitter-design.md, "Non-local
        // returns"). The delivery frame's bookkeeping unwinds through enter_exception.
        ++task_switch_rtes;
        if (first_switches.size() < 8)
            first_switches.push_back({frame_pcs.back(), frame_sps.back(), c.spc, c.r[15]});
        sh4::nonlocal_return(c, m, c.spc);
    }
    // The emitted `return` after rte() unwinds to enter_exception's call site.
}

void System::on_untranslated(sh4::Ctx& c, ::dream::Memory& m, std::uint32_t target) {
    // Recorded either way: the log is what the next translate pass reads (ADR 2).
    untranslated.record(target, 4, false);
    if (untranslated_sites.size() < 32)
        untranslated_sites.emplace_back(target, c.pc);
#ifdef DREAM_DEV_INTERPRETER
    // Run the untranslated code from memory until it returns to the caller's PR (or RTEs, for an
    // exception handler), calling translated functions natively on the way.
    const std::uint32_t return_to = c.pr;
    c.pc = target;
    devinterp::Stats st;
    devinterp::run(c, m, return_to, {}, &st);
    interpreter_runs += st.runs;
    interpreted_instructions += st.instructions;
    interpreter_native_calls += st.native_calls;
#else
    (void)m;
    char buf[96];
    std::snprintf(buf, sizeof buf, "untranslated call target 0x%08x from pc 0x%08x", target, c.pc);
    throw UntranslatedCall(target, c.pc, buf);
#endif
}

void System::on_resume(sh4::Ctx& c, ::dream::Memory& m, std::uint32_t pc) {
    untranslated.record(pc, 4, false);
    if (untranslated_sites.size() < 32)
        untranslated_sites.emplace_back(pc, c.pc);
#ifdef DREAM_DEV_INTERPRETER
    // No return address to stop at: interpret until the run ends or the next non-local return
    // (which propagates to sh4::run_guest).
    c.pc = pc;
    devinterp::Stats st;
    devinterp::run(c, m, 0xFFFFFFFFu, {}, &st);
    interpreter_runs += st.runs;
    interpreted_instructions += st.instructions;
    interpreter_native_calls += st.native_calls;
#else
    (void)m;
    char buf[96];
    std::snprintf(buf, sizeof buf, "cannot resume at 0x%08x (non-local return from pc 0x%08x)", pc,
                  c.pc);
    throw UntranslatedCall(pc, c.pc, buf);
#endif
}

}  // namespace dream
