// ROM-free startup/overlay resume regression; no game instructions are embedded.
// Build from the repository root:
//   c++ -std=c++20 -Iframework/engine/runtime/include tests/msr-crash/resume_probe.cpp framework/engine/runtime/src/sh4/abi_bare.cpp -o resume_probe
#include "dream/runtime/sh4/abi.h"

#include <cstdio>
#include <cstdlib>
#include <stdexcept>
#include <string>

using namespace dream;
namespace {
constexpr std::uint32_t startup = 0x0c010000u;
constexpr std::uint32_t cached = 0x8c010000u;
constexpr std::uint32_t uncached = 0xac010000u;
constexpr std::uint32_t guard = startup + 0x2cu;
// Arbitrary test values (not the game's code or literal values).
constexpr std::uint32_t boot_guard = 0x11223344u;
constexpr std::uint32_t game_guard = 0x55667788u;
constexpr std::uint16_t signature[] = {0x0009u, 0x0009u};
int boot_hits = 0, game_hits = 0;
void boot(sh4::Ctx&, Memory&) { ++boot_hits; }
void game(sh4::Ctx&, Memory&) { ++game_hits; }
void request_resume(sh4::Ctx& c, Memory& m) { sh4::nonlocal_return(c, m, uncached); }
void check(bool value, const char* message) {
    if (!value) {
        std::fprintf(stderr, "FAIL: %s\n", message);
        std::exit(1);
    }
}
void expect_miss(sh4::Ctx& c, Memory& m, std::uint32_t pc) {
    bool missed = false;
    try {
        sh4::resume_at(c, m, pc);
    } catch (const std::runtime_error& e) {
        missed = std::string(e.what()).find("cannot resume translated code at") != std::string::npos;
    }
    check(missed, "unexpectedly accepted untranslated or nonmatching code");
}
}  // namespace

int main() {
    // Match the MSR shape: two startup translations at one physical PC, the first module
    // identified by a guard, the second by the same guard address plus a signature.
    const sh4::FunctionEntry boot_entry[] = {
        {startup, &boot, nullptr, 0, startup + 4u, nullptr, guard, boot_guard},
    };
    const sh4::FunctionEntry game_entry[] = {
        {startup, &game, signature, 2, startup + 4u, nullptr, guard, game_guard},
    };
    sh4::register_functions(boot_entry, 1);
    sh4::register_functions(game_entry, 1);
    BareMemory m;
    sh4::Ctx c{};
    m.write16(cached, signature[0]);
    m.write16(cached + 2u, signature[1]);

    m.write32(guard, boot_guard);
    check(sh4::find_function(uncached, &m) == &boot, "boot alias lookup");
    sh4::run_guest(c, m, &request_resume);
    check(boot_hits == 1 && game_hits == 0, "nonlocal boot return");
    m.write32(guard, game_guard);
    check(sh4::find_function(uncached, &m) == &game, "game alias lookup");
    sh4::run_guest(c, m, &request_resume);
    sh4::resume_at(c, m, cached);
    check(boot_hits == 1 && game_hits == 2, "nonlocal game return and cached alias");

    m.write32(guard, 0xdeadbeefu);
    expect_miss(c, m, uncached); // both candidates must show guard mismatch
    m.write32(guard, game_guard);
    m.write16(cached, 0x000bu);
    expect_miss(c, m, uncached); // overlay guard matches but signature fails
    expect_miss(c, m, uncached + 0x800u); // no registered candidate
    check(boot_hits == 1 && game_hits == 2, "miss did not bypass guard or signature");
    std::puts("PASS: guarded startup/nonlocal alias regression");
}
