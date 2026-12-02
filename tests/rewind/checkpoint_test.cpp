#include "dream/runtime/system.h"
#include "dream/runtime/fenv.h"
#include "dream/runtime/aica/aica.h"
#include "dream/runtime/pvr/core.h"
#include "doctest.h"

using namespace dream;

TEST_CASE("rewind: PVR restores a partial FIFO and pending render timing") {
    System sys;
    pvr::Core graphics(sys.sched,sys.holly,sys.spg,sys.memory);
    auto word=[&](unsigned i,std::uint32_t value) {
        graphics.write(pvr::Core::kFifoBase+i*4,value,4);
    };
    graphics.write(pvr::Core::kRegBase+pvr::Core::kTaListInit,0x80000000,4);
    word(0,4u<<29); word(1,1); word(2,2);
    const auto core=sys.checkpoint_core();
    const auto video=graphics.checkpoint();
    std::vector<std::uint32_t> rendered;
    graphics.on_render=[&](const auto& stream) {rendered=stream;};
    auto future=[&] {
        for(unsigned i=3;i<8;++i) word(i,i);
        for(unsigned i=0;i<8;++i) word(i,i==0?(7u<<29)|(1u<<28):0);
        for(unsigned i=0;i<8;++i) word(i,0);
        graphics.write(pvr::Core::kRegBase+pvr::Core::kStartRender,1,4);
    };
    future();
    const auto expected=rendered;
    REQUIRE(expected.size()==24);
    const auto pending_core=sys.checkpoint_core();
    const auto pending_video=graphics.checkpoint();
    const auto completion=sys.sched.next_deadline();
    (void)completion;
    const auto target=graphics.render_base_cycles+4*expected.size()+1;
    sys.ctx.cycles=target; sys.sched.advance_to(target);
    REQUIRE(sys.holly.raised(holly::Irq::RenderDone));

    graphics.reset();
    auto prepared=graphics.prepare_checkpoint(video);
    sys.restore_core_checkpoint(core);
    graphics.apply_checkpoint(std::move(prepared));
    rendered.clear(); future();
    CHECK(rendered==expected);
    CHECK(graphics.ta.lists[0].polygons==1);
    CHECK(graphics.ta.lists[0].vertices==1);
    CHECK(graphics.ta.invalid==0);
    CHECK_FALSE(sys.holly.raised(holly::Irq::RenderDone));
    sys.ctx.cycles=target; sys.sched.advance_to(target);
    CHECK(sys.holly.raised(holly::Irq::RenderDone));

    auto pending=graphics.prepare_checkpoint(pending_video);
    sys.restore_core_checkpoint(pending_core);
    graphics.apply_checkpoint(std::move(pending));
    CHECK_FALSE(sys.holly.raised(holly::Irq::RenderDone));
    sys.ctx.cycles=target; sys.sched.advance_to(target);
    CHECK(sys.holly.raised(holly::Irq::RenderDone));
}

TEST_CASE("rewind: saved mirror TA contexts survive graphics reset and restore") {
    System sys;
    pvr::Core graphics(sys.sched,sys.holly,sys.spg,sys.memory);
    auto reg=[&](auto off,auto value) {graphics.write(pvr::Core::kRegBase+off,value,4);};
    auto chunk=[&](std::uint32_t header) {
        std::uint32_t words[8]={header,1,2,3,4,5,6,7};
        graphics.write_burst(pvr::Core::kFifoBase,words);
    };
    reg(pvr::Core::kTaIspBase,0x100000u); reg(pvr::Core::kTaListInit,0x80000000u);
    chunk(4u<<29); chunk(0);
    reg(pvr::Core::kTaIspBase,0x200000u); reg(pvr::Core::kTaListInit,0x80000000u);
    chunk((4u<<29)|(2u<<24)); chunk(0);
    const auto core=sys.checkpoint_core();
    const auto video=graphics.checkpoint();
    std::vector<std::uint32_t> rendered;
    graphics.on_render=[&](const auto& stream) {rendered=stream;};
    reg(pvr::Core::kParamBase,0x100000u); reg(pvr::Core::kStartRender,1u);
    const auto expected=rendered;
    REQUIRE(expected.size()==16);
    graphics.reset();
    auto prepared=graphics.prepare_checkpoint(video);
    sys.restore_core_checkpoint(core); graphics.apply_checkpoint(std::move(prepared));
    rendered.clear();
    reg(pvr::Core::kParamBase,0x100000u); reg(pvr::Core::kStartRender,1u);
    CHECK(rendered==expected);
}

TEST_CASE("rewind: graphics checkpoint ownership is validated before restore") {
    System sys;
    pvr::Core a(sys.sched,sys.holly,sys.spg,sys.memory);
    pvr::Core b(sys.sched,sys.holly,sys.spg,sys.memory);
    auto saved=a.checkpoint();
    CHECK_THROWS_AS(b.prepare_checkpoint(saved),std::invalid_argument);
    CHECK_THROWS_AS(a.prepare_checkpoint(pvr::Core::Checkpoint{}),std::invalid_argument);
}

TEST_CASE("rewind: audio replay preserves PCM, ADPCM, noise, ARM and DSP phases") {
    unsigned format = 0;
    SUBCASE("PCM16") { format=0; }
    SUBCASE("PCM8") { format=1; }
    SUBCASE("ADPCM") { format=2; }
    SUBCASE("streaming ADPCM") { format=3; }
    SUBCASE("noise") { format=4; }
    System sys;
    aica::Aica sound(sys.sched, sys.holly, sys.memory);
    auto write = [&](std::uint32_t off, std::uint32_t value, unsigned size=2) {
        sound.write(aica::Aica::kRegBase + off, value, size);
    };
    // ARM loop increments r0; no host-side instruction state is recreated on load.
    sys.memory.write32(0x00800000, 0xE2800001);
    sys.memory.write32(0x00800004, 0xEAFFFFFD);
    for (unsigned i=0;i<64;++i)
        sys.memory.write16(0x00801000 + i*2, i<32 ? 8000 : static_cast<std::uint16_t>(-8000));
    write(0x04,0x1000); write(0x08,0); write(0x0C,64);
    write(0x10,31); write(0x14,31); write(0x18,0);
    write(0x1C, (3u<<10) | (3u<<5) | 2u); // nontrivial random LFO
    write(0x24,15u<<8); write(0x28,1u<<5); write(0x2800,15);
    write(0x3400,0x0100); // nonempty DSP program
    const auto ctrl = (1u<<9) | (format==4 ? 1u<<10 : format<<7);
    write(0,ctrl | (1u<<14) | (1u<<15));
    write(aica::Aica::kArmRst,0,1);
    const auto tick = aica::Aica::kSh4CyclesPerSample;
    sys.ctx.cycles = tick*4000;
    sys.sched.advance_to(sys.ctx.cycles);
    const auto core = sys.checkpoint_core();
    const auto audio = sound.checkpoint();
    std::vector<std::pair<std::int16_t,std::int16_t>> samples;
    sound.on_sample = [&](auto l,auto r) { samples.emplace_back(l,r); };
    const auto target = sys.ctx.cycles + tick*2000;
    sys.ctx.cycles = target;
    sys.sched.advance_to(target);
    const auto expected = samples;
    REQUIRE(expected.size() == 2000);
    const auto expected_r0 = sound.arm.reg(0);
    const auto expected_pc = sound.arm.next_pc();
    const auto expected_timer = sound.reg16(0x2890);
    bool nonzero = false;
    for (const auto& sample : expected) nonzero |= sample.first!=0 || sample.second!=0;
    CHECK(nonzero);
    CHECK(expected_r0 > audio.arm.registers[0].I);

    sound.reset();
    sys.memory.write32(0x00801000,0);
    sound.validate_checkpoint(audio);
    sys.restore_core_checkpoint(core);
    sound.apply_checkpoint(audio);
    CHECK(sound.arm.reg(0) == audio.arm.registers[0].I);
    CHECK(sound.last_left == audio.last_left);
    CHECK(sound.last_right == audio.last_right);
    samples.clear();
    sys.ctx.cycles = target;
    sys.sched.advance_to(target);
    CHECK(samples == expected);
    CHECK(sound.arm.reg(0) == expected_r0);
    CHECK(sound.arm.next_pc() == expected_pc);
    CHECK(sound.reg16(0x2890) == expected_timer);
}

TEST_CASE("rewind: audio rejects invalid snapshots and foreign mixer ownership") {
    System sys;
    aica::Aica sound(sys.sched,sys.holly,sys.memory);
    auto saved = sound.checkpoint();
    saved.timer_step[0] = 0;
    CHECK_THROWS_AS(sound.validate_checkpoint(saved),std::invalid_argument);
    auto valid = sound.checkpoint();
    aica::Aica other(sys.sched,sys.holly,sys.memory);
    CHECK_THROWS_AS(other.validate_checkpoint(valid),std::invalid_argument);
    auto event=sys.sched.add("unsafe audio capture",[&](auto,auto) {
        CHECK_THROWS_AS(sound.checkpoint(),std::logic_error);
        CHECK_THROWS_AS(sound.validate_checkpoint(valid),std::logic_error);
    });
    sys.sched.request(event,0);
    sys.sched.advance_to(0);
}

TEST_CASE("rewind: CPU, memory, timer and video checkpoints replay the same future") {
    System sys;
    bool interlace = false;
    SUBCASE("progressive") {}
    SUBCASE("interlaced") { interlace = true; }
    if (interlace) sys.spg.write(pvr::Spg::kPvrBase + 0xD0, 0x10, 4);
    auto& m = sys.memory;
    m.write16(sh4::Intc::kBase + 4, 0xF000);
    m.write32(sh4::Tmu::kBase + 8, 99);
    m.write32(sh4::Tmu::kBase + 12, 99);
    m.write16(sh4::Tmu::kBase + 16, 0x20);
    m.write8(sh4::Tmu::kBase + 4, 1);
    m.write32(holly::Intc::kBase + 0x30, 8);
    const auto frame_cycles = sys.spg.frame_cycles();
    sys.ctx.cycles = frame_cycles + 5000;
    sys.sched.advance_to(sys.ctx.cycles);
    m.write32(0x8C000100, 42);
    sys.ctx.r[0] = 123;
    sys.ctx.fr[0] = 1.25f;
    sys.ctx.xf[0] = 2.5f;
    const auto saved = sys.checkpoint_core();
    const auto target = sys.ctx.cycles + frame_cycles * 3;
    std::vector<std::uint64_t> observed;
    sys.spg.on_vblank_out = [&] {
        observed.push_back(sys.sched.now());
        observed.push_back(sys.tmu.tcnt(0));
        observed.push_back(sys.spg.read(pvr::Spg::kStatus, 4));
        observed.push_back(sys.intc.pending(sh4::Irq::Tmu0));
        ++sys.ctx.r[0];
        m.write32(0x8C000100, m.read32(0x8C000100) + 1);
    };
    sys.ctx.cycles = target;
    sys.sched.advance_to(target);
    const auto expected = observed;
    REQUIRE_FALSE(expected.empty());
    const auto expected_cpu = sys.ctx.r[0];
    const auto expected_ram = m.read32(0x8C000100);
    const auto expected_deadlines = sys.sched.checkpoint().deadlines;
    const auto expected_video = sys.spg.read(pvr::Spg::kStatus, 4);
    const auto expected_timer = sys.tmu.tcnt(0);

    // Disturb every category before applying the old checkpoint.
    sys.ctx.r[0] = 0;
    sys.ctx.fr[0] = sys.ctx.xf[0] = 0;
    sys.ctx.fpscr = 0;
    fenv::apply(fenv::from_fpscr(0));
    m.write32(0x8C000100, 999);
    m.write8(sh4::Tmu::kBase + 4, 0);
    sys.intc.ipra = 0;
    sys.intc.set_pending(sh4::Irq::Tmu0, false);
    sys.holly.reset();
    sys.spg.set_vclk_div(true);
    sys.restore_core_checkpoint(saved);
    CHECK(m.read32(0x8C000100) == 42);
    CHECK(sys.ctx.r[0] == 123);
    CHECK(sys.ctx.fr[0] == 1.25f);
    CHECK(sys.ctx.xf[0] == 2.5f);
    CHECK(fenv::current() == fenv::from_fpscr(saved.cpu.fpscr));
    CHECK(sys.intc.pending(sh4::Irq::Tmu0));
    CHECK(sys.intc.ipra == 0xF000);
    CHECK(sys.holly.istnrm == saved.bus_interrupts.istnrm);
    CHECK(sys.spg.frames() == saved.video_timing.frames);
    CHECK(sys.spg.scanline() == saved.video_timing.scanline);

    observed.clear();
    sys.ctx.cycles = target;
    sys.sched.advance_to(target);
    CHECK(observed == expected);
    CHECK(sys.ctx.r[0] == expected_cpu);
    CHECK(m.read32(0x8C000100) == expected_ram);
    CHECK(sys.sched.checkpoint().deadlines == expected_deadlines);
    CHECK(sys.spg.read(pvr::Spg::kStatus, 4) == expected_video);
    CHECK(sys.tmu.tcnt(0) == expected_timer);
}

TEST_CASE("rewind: invalid core checkpoints leave the live machine unchanged") {
    System sys;
    auto saved = sys.checkpoint_core();
    sys.memory.write32(0x8C000100, 999);
    sys.ctx.r[0] = 123;
    auto assert_untouched = [&] {
        CHECK(sys.memory.read32(0x8C000100) == 999);
        CHECK(sys.ctx.r[0] == 123);
        CHECK(sys.sched.now() == 0);
    };
    SUBCASE("bad video timing") {
        ++saved.video_timing.line_cycles;
        CHECK_THROWS_AS(sys.restore_core_checkpoint(saved), std::invalid_argument);
    }
    SUBCASE("bad timer mode") {
        saved.timers.shift[0] = 100;
        CHECK_THROWS_AS(sys.restore_core_checkpoint(saved), std::invalid_argument);
    }
    SUBCASE("changed event registry") {
        saved.scheduler.names[0] = "other timer";
        CHECK_THROWS_AS(sys.restore_core_checkpoint(saved), std::invalid_argument);
    }
    SUBCASE("other machine") {
        System other;
        saved.owner = &other;
        CHECK_THROWS_AS(sys.restore_core_checkpoint(saved), std::invalid_argument);
    }
    SUBCASE("CPU behind scheduler") {
        saved.scheduler.now = 1;
        CHECK_THROWS_AS(sys.restore_core_checkpoint(saved), std::invalid_argument);
    }
    SUBCASE("nested exception") {
        sys.nesting = 1;
        CHECK_THROWS_AS(sys.checkpoint_core(), std::logic_error);
        CHECK_THROWS_AS(sys.restore_core_checkpoint(saved), std::logic_error);
        sys.nesting = 0;
    }
    SUBCASE("active event") {
        int event = sys.sched.add("attempt unsafe capture", [&](auto, auto) {
            CHECK_THROWS_AS(sys.checkpoint_core(), std::logic_error);
            CHECK_THROWS_AS(sys.restore_core_checkpoint(saved), std::logic_error);
        });
        sys.sched.request(event, 0);
        sys.sched.advance_to(0);
    }
    assert_untouched();
}

TEST_CASE("rewind: all memory backing restores without replacing host mappings") {
    mem::DcMemory memory;
    auto* const ram_address = memory.ram();
    auto* const vram_address = memory.vram();
    memory.write32(0x8C000100, 0x12345678);
    memory.write8(0x04000010, 12);
    memory.write8(0x00800010, 34);
    memory.write8(0x7C000010, 56);
    memory.bios()[0] = 78;
    memory.flash()[0] = 90;
    memory.set_qacr(0, 0x0C);
    memory.sq_write32(0xE0000000, 0xAABBCCDD);
    memory.tra = 0x44;
    const auto saved = memory.checkpoint();
    memory.write32(0x8C000100, 0);
    memory.write8(0x04000010, 0);
    memory.write8(0x00800010, 0);
    memory.write8(0x7C000010, 0);
    memory.bios()[0] = memory.flash()[0] = 0;
    memory.set_qacr(0, 0);
    memory.sq_write32(0xE0000000, 0);
    memory.tra = 0;
    memory.restore_checkpoint(saved);
    CHECK(memory.ram() == ram_address);
    CHECK(memory.vram() == vram_address);
    CHECK(memory.read32(0xAC000100) == 0x12345678);
    CHECK(memory.read8(0x04000010) == 12);
    CHECK(memory.read8(0x00800010) == 34);
    CHECK(memory.read8(0x7C000010) == 56);
    CHECK(memory.bios()[0] == 78);
    CHECK(memory.flash()[0] == 90);
    CHECK(memory.qacr(0) == 0x0C);
    CHECK(memory.tra == 0x44);
    memory.sq_flush(0xE0000200);
    CHECK(memory.read32(0x0C000200) == 0xAABBCCDD);
    std::uint32_t dirty_bytes = 0;
    memory.take_vram_dirty([&](auto begin, auto end) { dirty_bytes += end - begin; });
    CHECK(dirty_bytes == mem::DcMemory::kVramSize);
}

TEST_CASE("rewind: malformed memory checkpoint cannot partially replace live RAM") {
    mem::DcMemory memory;
    auto saved = memory.checkpoint();
    memory.write32(0x8C000100, 0x12345678);
    saved.flash.pop_back();
    CHECK_THROWS_AS(memory.restore_checkpoint(saved), std::invalid_argument);
    CHECK(memory.read32(0x8C000100) == 0x12345678);
    memory.set_journaling(true);
    CHECK_THROWS_AS(memory.checkpoint(), std::logic_error);
    CHECK_THROWS_AS(memory.restore_checkpoint(saved), std::logic_error);
}

TEST_CASE("rewind: scheduler replay preserves timing, tie order and cancelled events") {
    sched::Scheduler scheduler;
    std::vector<std::uint64_t> seen;
    const int first = scheduler.add("first", [&](auto now, auto) { seen.push_back(now * 10 + 1); });
    const int second = scheduler.add("second", [&](auto now, auto) { seen.push_back(now * 10 + 2); });
    scheduler.add("cancelled", [](auto, auto) { FAIL("cancelled event executed"); });
    scheduler.advance_to(50);
    scheduler.request(first, 20);
    scheduler.request(second, 20);
    const auto saved = scheduler.checkpoint();
    scheduler.advance_to(100);
    const auto expected = seen;
    seen.clear();
    scheduler.restore_checkpoint(saved);
    CHECK(scheduler.now() == 50);
    scheduler.advance_to(100);
    CHECK(seen == expected);
    CHECK(seen == std::vector<std::uint64_t>{701, 702});

    auto invalid = saved;
    invalid.names[0] = "different device";
    CHECK_THROWS_AS(scheduler.restore_checkpoint(invalid), std::invalid_argument);
    CHECK(scheduler.now() == 100);
    CHECK(scheduler.next_deadline() == sched::kNever);
}

TEST_CASE("rewind: checkpoint rejects active device dispatch and recovers after exceptions") {
    sched::Scheduler scheduler;
    const auto saved = scheduler.checkpoint();
    const int id = scheduler.add("device", [&](auto, auto) {
        CHECK(scheduler.dispatching());
        CHECK_THROWS_AS(scheduler.checkpoint(), std::logic_error);
        CHECK_THROWS_AS(scheduler.restore_checkpoint(saved), std::logic_error);
        throw std::runtime_error("device failure");
    });
    scheduler.request(id, 1);
    CHECK_THROWS_AS(scheduler.advance_to(1), std::runtime_error);
    CHECK_FALSE(scheduler.dispatching());
    CHECK_NOTHROW(scheduler.checkpoint());
}

TEST_CASE("rewind: quiescent hook runs after callback and is excluded from nested delivery") {
    System sys;
    unsigned called = 0;
    sys.on_quiescent_poll = [&](System& current) {
        CHECK(&current == &sys);
        CHECK_FALSE(current.sched.dispatching());
        CHECK(current.nesting == 0);
        CHECK_NOTHROW(current.sched.checkpoint());
        ++called;
    };
    int id = sys.sched.add("nested poll", [&](auto, auto) {
        sys.on_poll(sys.ctx, sys.memory);
        CHECK(called == 0);
    });
    sys.sched.request(id, 1);
    sys.ctx.cycles = 1;
    sys.on_poll(sys.ctx, sys.memory);
    CHECK(called == 1);
    sys.nesting = 1;
    sys.on_poll(sys.ctx, sys.memory);
    CHECK(called == 1);
    sys.nesting = 0;
    sys.on_poll(sys.ctx, sys.memory);
    CHECK(called == 2);
}

namespace {
bool stale_frame_executed = false;
void checkpoint_entry(sh4::Ctx& c, Memory& m) {
    c.pc = 0x8C00A004;
    sh4::deliver_irq(c, m);
    stale_frame_executed = true;
}
void checkpoint_resume(sh4::Ctx& c, Memory&, std::uint32_t pc) {
    CHECK(pc == 0x8C00A004);
    CHECK_FALSE(sh4::resume_entry_poll());
    CHECK(sh4::resume_entry_poll()); // suppression is consumed exactly once
    CHECK(c.r[0] == 123);
    c.r[1] = 456;
}
}

TEST_CASE("rewind: restored CPU abandons stale native stack and resumes translated block") {
    static const std::uint32_t points[] = {0x0C00A004};
    static const sh4::FunctionEntry entries[] = {
        {0x8C00A000, checkpoint_entry, nullptr, 0, 0x8C00A010, checkpoint_resume,
         0, 0, points, 1}};
    static const bool registered = [] { sh4::register_functions(entries, 1); return true; }();
    (void)registered;
    System sys;
    sys.install();
    sys.ctx.pr = 0;
    stale_frame_executed = false;
    sys.on_quiescent_poll = [&](System& current) {
        current.ctx.r[0] = 123;
        sh4::checkpoint_return(current.ctx, current.memory, 0x8C00A004);
    };
    sh4::run_guest(sys.ctx, sys.memory, 0x8C00A000);
    CHECK_FALSE(stale_frame_executed);
    CHECK(sys.ctx.r[1] == 456);
    CHECK(sys.nesting == 0);
    CHECK(sh4::resume_entry_poll()); // no state escapes the dispatcher scope
}

namespace {
std::vector<bool> observed_resume_polls;
bool simulate_task_switch = false;
void chain_entry(sh4::Ctx& c, Memory& m) {
    sh4::checkpoint_return(c, m, 0x0C00B004);
}
void chain_inner(sh4::Ctx& c, Memory& m, std::uint32_t) {
    observed_resume_polls.push_back(sh4::resume_entry_poll());
    if (simulate_task_switch)
        sh4::nonlocal_return(c, m, 0x0C00C004);
    c.pr = 0x0C00C004;
}
void chain_outer(sh4::Ctx& c, Memory&, std::uint32_t) {
    observed_resume_polls.push_back(sh4::resume_entry_poll());
    c.pr = 0;
}
}

TEST_CASE("rewind: checkpoint return chain skips extra polls but real task switch restores them") {
    static const std::uint32_t inner_points[] = {0x0C00B004};
    static const std::uint32_t outer_points[] = {0x0C00C004};
    static const sh4::FunctionEntry entries[] = {
        {0x0C00B000, chain_entry, nullptr, 0, 0x0C00B010, chain_inner,
         0, 0, inner_points, 1},
        {0x0C00C000, chain_entry, nullptr, 0, 0x0C00C010, chain_outer,
         0, 0, outer_points, 1}};
    static const bool registered = [] { sh4::register_functions(entries, 2); return true; }();
    (void)registered;
    System sys;
    sys.install();
    for (bool task_switch : {false, true}) {
        simulate_task_switch = task_switch;
        observed_resume_polls.clear();
        sys.ctx.pr = 0;
        sh4::run_guest(sys.ctx, sys.memory, 0x0C00B000);
        REQUIRE(observed_resume_polls.size() == 2);
        CHECK_FALSE(observed_resume_polls[0]);
        CHECK(observed_resume_polls[1] == task_switch);
        CHECK(sh4::resume_entry_poll());
    }
}
