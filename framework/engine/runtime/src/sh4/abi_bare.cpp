// Harness implementation of the emitted-code ABI: a function table, direct calls, and hard
// failures for anything that needs the real runtime (exceptions, interrupts, untranslated code).
#include <algorithm>
#include <cstdio>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "dream/runtime/sh4/abi.h"
#ifdef DREAM_DEV_INTERPRETER
#include "dream/runtime/devinterp/replay.h"
#endif
#include <exception>

#include "dream/runtime/sh4/ops.h"

namespace dream::sh4 {
namespace {

std::vector<FunctionEntry>& table() {
    static std::vector<FunctionEntry> t;
    return t;
}

std::string hex(std::uint32_t v) {
    char buf[16];
    std::snprintf(buf, sizeof buf, "0x%08x", v);
    return buf;
}

}  // namespace

namespace {
// A direct-mapped cache in front of find_function. The guest calls through registers relentlessly
// -- 5.9 million times a guest second on Crazy Taxi, one every 34 guest cycles -- and each one was
// a binary search over a few thousand entries followed by a short scan.
//
// Only unambiguous addresses go in, and that is what makes it safe. find_function is not a pure
// function of the address: where a title installs an overlay, several entries share one address and
// the right one is chosen by reading a signature out of guest memory, so the answer there changes
// during the run. register_functions sorts signed entries *before* the unsigned one at the same
// address, so an address whose first entry is unsigned has no overlay at all and its answer is a
// property of the table alone. Those are cached; everything else takes the slow path every time,
// exactly as before.
constexpr std::size_t kFnCacheSize = 1u << 12;
struct FnCacheEntry {
    std::uint32_t phys;
    GuestFn fn;  // null means the slot is empty; only hits are cached
};
FnCacheEntry g_fn_cache[kFnCacheSize]{};

inline std::size_t fn_cache_slot(std::uint32_t phys) noexcept {
    return (phys >> 1) & (kFnCacheSize - 1);  // guest instructions are two-byte aligned
}

// Anything that can change what find_function would answer has to empty this, or a run would keep
// using a translation that is no longer the right one.
void flush_fn_cache() noexcept {
    for (auto& e : g_fn_cache) {
        e.phys = 0;
        e.fn = nullptr;
    }
}

}  // namespace

void invalidate_function_cache() noexcept { flush_fn_cache(); }

void register_functions(const FunctionEntry* entries, std::size_t count) noexcept {
    flush_fn_cache();
    // Keyed by physical address so every RAM alias (P0/P1/P2/P3) of an entry resolves in O(log n).
    auto& t = table();
    for (std::size_t i = 0; i < count; ++i)
        t.push_back(FunctionEntry{entries[i].address & 0x1FFFFFFFu, entries[i].fn,
                                  entries[i].signature, entries[i].signature_words,
                                  entries[i].end ? entries[i].end & 0x1FFFFFFFu : 0u,
                                  entries[i].resume, entries[i].guard_address, entries[i].guard_value,
                                  entries[i].resume_points, entries[i].resume_point_count});
    // Signed (overlay) entries sort before the unconditional one at the same address.
    std::sort(t.begin(), t.end(), [](const FunctionEntry& a, const FunctionEntry& b) {
        if (a.address != b.address)
            return a.address < b.address;
        return (a.signature != nullptr || a.guard_address != 0) >
               (b.signature != nullptr || b.guard_address != 0);
    });
}

namespace {
std::uint32_t g_interp_lo = 0, g_interp_hi = 0;
// Individually hidden functions, in addition to the range. A contiguous range can say "somewhere
// between here and there", which is enough to find a neighbourhood and no more; isolating a bug to
// the function that holds it needs to hide an arbitrary subset, so that a set can be shrunk until
// removing any one member brings the fault back.
std::vector<std::pair<std::uint32_t, std::uint32_t>> g_interp_set;

bool interpreted(std::uint32_t phys) noexcept {
    if (g_interp_lo != g_interp_hi && phys >= g_interp_lo && phys < g_interp_hi)
        return true;
    // Each entry is a whole function, not just its first address: a range hides everything inside
    // a function, including the resume points a non-local return lands on, and a set has to mean
    // the same thing or the two do not answer the same question.
    auto it =
        std::upper_bound(g_interp_set.begin(), g_interp_set.end(), phys,
                         [](std::uint32_t a, const std::pair<std::uint32_t, std::uint32_t>& e) {
                             return a < e.first;
                         });
    if (it == g_interp_set.begin())
        return false;
    --it;
    return phys < it->second;
}
}  // namespace

ReplayScope::ReplayScope(std::uint32_t fn_address, std::uint32_t assumed_mode) noexcept
    : fn_(fn_address), assumed_(assumed_mode), uncaught_(std::uncaught_exceptions()) {
#ifdef DREAM_DEV_INTERPRETER
    if (auto* r = ::dream::devinterp::replay())
        r->enter(fn_, assumed_);
#endif
}

ReplayScope::~ReplayScope() {
#ifdef DREAM_DEV_INTERPRETER
    // A non-local return unwinds through here. Running the interpreter while an exception is in
    // flight would be a second control transfer on top of the first, so the call is abandoned.
    if (std::uncaught_exceptions() != uncaught_)
        return;
    if (auto* r = ::dream::devinterp::replay())
        r->exit(fn_);
#endif
}

void set_interpret_range(std::uint32_t lo, std::uint32_t hi) noexcept {
    g_interp_lo = lo & 0x1FFFFFFFu;
    g_interp_hi = hi & 0x1FFFFFFFu;
    flush_fn_cache();  // hiding a function changes what find_function answers for it
}

void set_interpret_functions(const std::vector<std::pair<std::uint32_t, std::uint32_t>>& fns) {
    g_interp_set.clear();
    g_interp_set.reserve(fns.size());
    for (const auto& [lo, hi] : fns)
        if (hi > lo)
            g_interp_set.push_back({lo & 0x1FFFFFFFu, hi & 0x1FFFFFFFu});
    std::sort(g_interp_set.begin(), g_interp_set.end());
    flush_fn_cache();  // same reason as the range above
}

GuestFn find_function(std::uint32_t address, ::dream::Memory* m) noexcept {
    const std::uint32_t phys = address & 0x1FFFFFFFu;
    FnCacheEntry& slot = g_fn_cache[fn_cache_slot(phys)];
    if (slot.fn != nullptr && slot.phys == phys)
        return slot.fn;
    const auto& t = table();
    if (interpreted(phys))
        return nullptr;
    auto it =
        std::lower_bound(t.begin(), t.end(), phys,
                         [](const FunctionEntry& e, std::uint32_t a) { return e.address < a; });
    const bool has_overlay = it != t.end() && it->address == phys &&
                             (it->signature || it->guard_address);
    for (; it != t.end() && it->address == phys; ++it) {
        if (it->guard_address && (!m || m->read32(it->guard_address) != it->guard_value))
            continue;
        if (!it->signature) {
            // Reached only when no signed entry precedes it at this address, so this answer cannot
            // change while the table and the interpret set stand.
            // A previously nonmatching overlay can become active after a disc module is loaded.
            // Cache only addresses that have no signed alternatives.
            if (!has_overlay) {
                slot.phys = phys;
                slot.fn = it->fn;
            }
            return it->fn;
        }
        if (!m)
            continue;
        bool same = true;
        for (std::uint32_t i = 0; same && i < it->signature_words; ++i)
            same = m->read16(address + 2 * i) == it->signature[i];
        if (same)
            return it->fn;
    }
    return nullptr;
}

namespace {
Hooks* g_hooks = nullptr;
}

void set_hooks(Hooks* h) noexcept {
    g_hooks = h;
}
Hooks* hooks() noexcept {
    return g_hooks;
}

namespace {
// The registered function whose range contains `address` and whose signature (if any) matches
// memory. Ranges can overlap (discovery keeps shared tails as their own functions), so the scan
// walks back from the first entry above the address.
const FunctionEntry* find_containing(std::uint32_t address, ::dream::Memory* m) noexcept {
    const auto& t = table();
    const std::uint32_t phys = address & 0x1FFFFFFFu;
    auto it =
        std::upper_bound(t.begin(), t.end(), phys,
                         [](std::uint32_t a, const FunctionEntry& e) { return a < e.address; });
    const FunctionEntry* fallback = nullptr;
    for (int n = 0; it != t.begin() && n < 1024; ++n) {
        --it;
        if (fallback && it->address != fallback->address)
            return fallback;
        if (!it->end || phys < it->address || phys >= it->end)
            continue;
        if (phys != it->address && it->resume_points &&
            !std::binary_search(it->resume_points, it->resume_points + it->resume_point_count, phys))
            continue;
        if (it->guard_address && (!m || m->read32(it->guard_address) != it->guard_value))
            continue;
        if (!it->signature) {
            fallback = &*it;
            continue;
        }
        if (!m)
            continue;
        bool same = true;
        for (std::uint32_t i = 0; same && i < it->signature_words; ++i)
            same = m->read16(it->address + 2 * i) == it->signature[i];
        if (same)
            return &*it;
    }
    return fallback;
}
}  // namespace

namespace {
bool trace_nonlocal() {
    static const bool on = std::getenv("DREAM_TRACE_NONLOCAL") != nullptr;
    return on;
}
}  // namespace

void nonlocal_return(Ctx& c, ::dream::Memory&, std::uint32_t pc) {
    if (trace_nonlocal())
        std::fprintf(stderr, "nonlocal: rts from pc 0x%08x to 0x%08x (r15 0x%08x)\n", c.pc, pc,
                     c.r[15]);
    c.pc = pc;
    throw NonLocalReturn{pc};
}

namespace {
// A resume fault can mean that the executable has no translation for this PC, *or* that
// the registered translation is correctly rejected because a different overlay is in RAM.
// Report these separately. Never print guest instruction bytes; a module guard, address
// and match status are sufficient. Keep the same bounded lookup window as find_containing.
[[maybe_unused]] void report_resume_candidates(::dream::Memory& m, std::uint32_t pc) {
    const std::uint32_t phys = pc & 0x1FFFFFFFu;
    const auto& t = table();
    auto it = std::upper_bound(t.begin(), t.end(), phys,
                               [](std::uint32_t a, const FunctionEntry& e) { return a < e.address; });
    unsigned candidates = 0;
    for (int n = 0; it != t.begin() && n < 1024; ++n) {
        --it;
        const bool exact = it->address == phys;
        if (!exact && (!it->end || phys < it->address || phys >= it->end))
            continue;
        ++candidates;
        if (candidates > 8)
            continue;
        std::fprintf(stderr, "resume-candidate: entry=0x%08x end=0x%08x exact=%s",
                     it->address, it->end, exact ? "yes" : "no");
        if (it->guard_address) {
            // Generated module guards point into ordinary RAM. Do not introduce MMIO reads
            // merely to print a diagnostic, even if a future title defines a non-RAM guard.
            if (Memory::is_ram(it->guard_address) &&
                Memory::is_ram(it->guard_address + 3u)) {
                const auto actual = m.read32(it->guard_address);
                std::fprintf(stderr, " guard@0x%08x expected=0x%08x actual=0x%08x(%s)",
                             it->guard_address, it->guard_value, actual,
                             actual == it->guard_value ? "match" : "mismatch");
            } else {
                std::fprintf(stderr, " guard@0x%08x=not-checked(non-RAM)", it->guard_address);
            }
        } else {
            std::fprintf(stderr, " guard=none");
        }
        const char* signature_status = "none";
        if (it->signature) {
            signature_status = "match";
            for (std::uint32_t i = 0; i < it->signature_words; ++i) {
                const auto address = it->address + 2u * i;
                if (!Memory::is_ram(address) || !Memory::is_ram(address + 1u)) {
                    signature_status = "not-checked(non-RAM)";
                    break;
                }
                if (m.read16(address) != it->signature[i]) {
                    signature_status = "mismatch";
                    break;
                }
            }
        }
        const bool label = exact || !it->resume_points ||
            std::binary_search(it->resume_points, it->resume_points + it->resume_point_count, phys);
        std::fprintf(stderr, " signature=%s range=%s resume-label=%s resume-handler=%s\n",
                     signature_status, it->end > phys ? "yes" : "no", label ? "yes" : "no",
                     it->resume ? "yes" : "no");
    }
    std::fprintf(stderr, "resume-miss: pc=0x%08x physical=0x%08x candidates=%u hidden=%s%s\n",
                 pc, phys, candidates, interpreted(phys) ? "yes" : "no",
                 candidates > 8 ? " (first 8 shown)" : "");
}
}  // namespace

void resume_miss(Ctx& c, ::dream::Memory& m, std::uint32_t pc) {
#ifndef DREAM_DEV_INTERPRETER
    // Release faults are rare. Preserve the original exception if a diagnostic read fails.
    try {
        report_resume_candidates(m, pc);
    } catch (const std::exception&) {
        std::fprintf(stderr, "resume-miss diagnostics unavailable at 0x%08x\n", pc);
    }
#endif
    if (g_hooks) {
        g_hooks->on_resume(c, m, pc);
        return;
    }
    throw std::runtime_error("cannot resume translated code at " + hex(pc));
}

namespace {
thread_local bool skip_resume_entry_poll = false;
}

bool resume_entry_poll() noexcept {
    return !std::exchange(skip_resume_entry_poll, false);
}

[[noreturn]] void checkpoint_return(Ctx& c, ::dream::Memory&, std::uint32_t pc) {
    c.pc = pc;
    throw CheckpointReturn{pc};
}

void resume_at(Ctx& c, ::dream::Memory& m, std::uint32_t pc, bool skip_entry_poll) {
    if (trace_nonlocal()) {
        const FunctionEntry* e = find_containing(pc, &m);
        std::fprintf(stderr, "resume: 0x%08x -> %s 0x%08x (pr 0x%08x r15 0x%08x)\n", pc,
                     e ? (e->address == (pc & 0x1FFFFFFFu) ? "entry" : "inside") : "untranslated",
                     e ? e->address : 0u, c.pr, c.r[15]);
    }
    c.pc = pc;
    const std::uint32_t phys = pc & 0x1FFFFFFFu;
    if (!interpreted(phys)) {
        if (const FunctionEntry* e = find_containing(pc, &m)) {
            if (e->address == phys && (!skip_entry_poll || !e->resume)) {
                e->fn(c, m);
                return;
            }
            if (e->resume) {
                struct PollScope {
                    bool previous;
                    explicit PollScope(bool skip)
                        : previous(std::exchange(skip_resume_entry_poll, skip)) {}
                    ~PollScope() { skip_resume_entry_poll = previous; }
                } poll_scope(skip_entry_poll);
                e->resume(c, m, pc);
                return;
            }
        }
    }
    resume_miss(c, m, pc);
}

namespace {
template <typename Start>
void run_guest_impl(Ctx& c, ::dream::Memory& m, Start start) {
    const std::uint32_t stop_pr = c.pr;
    std::uint32_t pc = 0;
    bool resumed = false;
    bool checkpoint_chain = false;
    for (;;) {
        try {
            if (!resumed) {
                start();
                return;  // the entry function returned through PR, as translated code does
            }
            // After a non-local return the host stack no longer mirrors the guest's: every return
            // comes back here and continues at PR.
            resume_at(c, m, pc, checkpoint_chain);
            if (c.pr == stop_pr)
                return;
            if (trace_nonlocal())
                std::fprintf(
                    stderr,
                    "run_guest: resumed code returned (pc 0x%08x), continuing at pr 0x%08x\n", c.pc,
                    c.pr);
            pc = c.pr;
        } catch (const CheckpointReturn& n) {
            if (n.pc == stop_pr)
                return;
            pc = n.pc;
            resumed = true;
            checkpoint_chain = true;
        } catch (const NonLocalReturn& n) {
            if (n.pc == stop_pr)
                return;
            pc = n.pc;
            resumed = true;
            checkpoint_chain = false;
        }
    }
}
}  // namespace

void run_guest(Ctx& c, ::dream::Memory& m, std::uint32_t entry) {
    run_guest_impl(c, m, [&] { call_indirect(c, m, entry); });
}

void run_guest(Ctx& c, ::dream::Memory& m, GuestFn entry) {
    run_guest_impl(c, m, [&] { entry(c, m); });
}

void call_indirect(Ctx& c, ::dream::Memory& m, std::uint32_t target) {
    if (GuestFn fn = find_function(target, &m)) {
        fn(c, m);
        return;
    }
    // A call or jump through a register that lands *inside* an already-translated function. That
    // is an ordinary thing for SH-4 code to do and it is not a missing translation: the block is
    // compiled, it simply is not a function entry and so has no row of its own in the table. The
    // function's resume entry can start at any of its block starts, which is the same door a
    // non-local return comes through.
    //
    // Without this, the only way to reach such a block was to name it in the game's TOML as an
    // extra discovery seed -- which gives it top rank, makes the enclosing function's branch to it
    // "foreign" (translator/src/analysis/discover.cpp), and truncates that function. Crazy Taxi's
    // display-list builder was split that way and produced corrupt texture control words: 152
    // texture decode failures against none. Reaching the block is the runtime's job, not the
    // config's.
    const std::uint32_t phys = target & 0x1FFFFFFFu;
    if (!interpreted(phys)) {
        if (const FunctionEntry* e = find_containing(target, &m); e && e->resume) {
            c.pc = target;
            // resume() dispatches on its own block starts and calls resume_miss for anything else,
            // so a target that is inside the range but not a block start still faults honestly
            // rather than running from the wrong place.
            e->resume(c, m, target);
            return;
        }
    }
    if (g_hooks) {
        g_hooks->on_untranslated(c, m, target);
        return;
    }
    throw std::runtime_error("untranslated call target " + hex(target) + " from pc " + hex(c.pc));
}

void deliver_irq(Ctx& c, ::dream::Memory& m) {
    if (g_hooks) {
        g_hooks->on_poll(c, m);
        return;
    }
    c.next_event = ~std::uint64_t{0};  // the bare harness never raises interrupts
}

void trapa(Ctx& c, ::dream::Memory& m, std::uint32_t imm) {
    if (g_hooks) {
        g_hooks->on_trapa(c, m, imm);
        return;
    }
    throw std::runtime_error("TRAPA #" + std::to_string(imm) + " at " + hex(c.pc) +
                             " (no exception model in the bare harness)");
}

bool rte(Ctx& c, ::dream::Memory& m) {
    if (g_hooks) {
        const bool unwind = g_hooks->in_exception_frame();
        g_hooks->on_rte(c, m);
        return unwind;
    }
    // The bare harness delivers no exceptions, so an RTE can only be a jump.
    write_sr(c, c.ssr);
    c.pc = c.spc;
    return false;
}

void unimplemented(Ctx& c, std::uint32_t raw, std::uint32_t pc) {
    char buf[96];
    std::snprintf(buf, sizeof buf, "unimplemented instruction 0x%04x at 0x%08x", raw, pc);
    c.pc = pc;
    throw std::runtime_error(buf);
}

// DREAM_TRACE_RETURNS=path: one line per guest return with the rts address and the register
// state, from translated code built with --trace and from the dev interpreter alike, so the two
// runs of a title can be diffed to the first divergent return (docs/runtime-devinterp.md).
void trace_return(Ctx& c, ::dream::Memory&, std::uint32_t rts_pc) {
    static FILE* out = [] {
        const char* path = std::getenv("DREAM_TRACE_RETURNS");
        return path ? std::fopen(path, "w") : nullptr;
    }();
    if (!out)
        return;
    std::fprintf(out, "%08x", rts_pc);
    for (int i = 0; i < 16; ++i) std::fprintf(out, " %08x", c.r[i]);
    std::fprintf(out, " %08x %08x\n", c.pr, read_sr(c));
}

}  // namespace dream::sh4
