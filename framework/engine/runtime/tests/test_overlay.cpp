#include "dream/runtime/sh4/abi.h"
#include "dream/runtime/system.h"

#include "doctest.h"

using namespace dream;

namespace {
int hits_a = 0, hits_b = 0;
void fa(sh4::Ctx&, Memory&) {
    ++hits_a;
}
void fb(sh4::Ctx&, Memory&) {
    ++hits_b;
}
const std::uint16_t sig_a[] = {0x6206, 0xD002};
const std::uint16_t sig_b[] = {0x64F6, 0x60F6};
const sh4::FunctionEntry overlay_table[] = {{0x8C0F0000u, &fa, sig_a, 2},
                                            {0x8C0F0000u, &fb, sig_b, 2}};
const sh4::FunctionEntry fallback_table[] = {{0x8C0F1000u, &fa, nullptr, 0},
                                             {0x8C0F1000u, &fb, sig_b, 2}};
}  // namespace

TEST_CASE("overlay: resume at an entry and inside a function prefers matching module") {
    static int selected = 0;
    static const sh4::FunctionEntry entries[] = {
        {0x8C0F2000u, +[](sh4::Ctx&, Memory&) { selected = 1; }, nullptr, 0,
         0x8C0F2010u, +[](sh4::Ctx&, Memory&, std::uint32_t) { selected = 3; }},
        {0x8C0F2000u, +[](sh4::Ctx&, Memory&) { selected = 2; }, sig_b, 2,
         0x8C0F2010u, +[](sh4::Ctx&, Memory&, std::uint32_t) { selected = 4; }}
    };
    System sys;
    sh4::register_functions(entries, 2);
    auto& m = sys.memory;
    m.write16(0x8C0F2000u, sig_b[0]);
    m.write16(0x8C0F2002u, sig_b[1]);
    sh4::resume_at(sys.ctx, m, 0xAC0F2000u);
    CHECK(selected == 2);
    sh4::resume_at(sys.ctx, m, 0xAC0F2004u);
    CHECK(selected == 4);
    m.write16(0x8C0F2000u, 0x0009);
    sh4::resume_at(sys.ctx, m, 0x8C0F2004u);
    CHECK(selected == 3);
}

TEST_CASE("overlay: a cached boot fallback must yield to a newly loaded module") {
    System sys;
    sh4::register_functions(fallback_table, 2);
    auto& m = sys.memory;
    m.write16(0x8C0F1000u, 0x0009);
    m.write16(0x8C0F1002u, 0x0009);
    CHECK(sh4::find_function(0x8C0F1000u, &m) == &fa);
    m.write16(0x8C0F1000u, sig_b[0]);
    m.write16(0x8C0F1002u, sig_b[1]);
    CHECK(sh4::find_function(0x8C0F1000u, &m) == &fb);
    CHECK(sh4::find_function(0xAC0F1000u, &m) == &fb);
}

TEST_CASE("overlay: identical instructions require the matching module literal") {
    static int selected = 0;
    static const sh4::FunctionEntry entries[] = {
        {0x8C0F3000u, +[](sh4::Ctx&, Memory&) { selected = 1; }, nullptr, 0, 0x8C0F3010u,
         +[](sh4::Ctx&, Memory&, std::uint32_t) { selected = 3; }},
        {0x8C0F3000u, +[](sh4::Ctx&, Memory&) { selected = 2; }, sig_b, 2, 0x8C0F3010u,
         +[](sh4::Ctx&, Memory&, std::uint32_t) { selected = 4; }, 0x8C0F4000u, 0x12345678u}
    };
    System sys;
    sh4::register_functions(entries, 2);
    auto& m = sys.memory;
    m.write16(0x8C0F3000u, sig_b[0]);
    m.write16(0x8C0F3002u, sig_b[1]);
    m.write32(0x8C0F4000u, 0);
    CHECK(sh4::find_function(0x8C0F3000u, &m) == entries[0].fn);
    sh4::resume_at(sys.ctx, m, 0x8C0F3004u);
    CHECK(selected == 3);
    m.write32(0x8C0F4000u, 0x12345678u);
    CHECK(sh4::find_function(0x8C0F3000u, &m) == entries[1].fn);
    sh4::resume_at(sys.ctx, m, 0xAC0F3004u);
    CHECK(selected == 4);
    m.write32(0x8C0F4000u, 0);
    CHECK(sh4::find_function(0x8C0F3000u, &m) == entries[0].fn);
}

TEST_CASE("resume: overlapping function ranges must contain the actual resume label") {
    static int selected = 0;
    static const std::uint32_t outer_points[] = {0x0C0F5000u, 0x0C0F5040u};
    static const std::uint32_t inner_points[] = {0x0C0F5020u};
    static const sh4::FunctionEntry entries[] = {
        {0x8C0F5000u, +[](sh4::Ctx&, Memory&) { selected = 1; }, nullptr, 0, 0x8C0F5100u,
         +[](sh4::Ctx&, Memory&, std::uint32_t) { selected = 1; }, 0, 0, outer_points, 2},
        {0x8C0F5020u, +[](sh4::Ctx&, Memory&) { selected = 2; }, nullptr, 0, 0x8C0F5100u,
         +[](sh4::Ctx&, Memory&, std::uint32_t) { selected = 2; }, 0, 0, inner_points, 1}
    };
    System sys;
    sh4::register_functions(entries, 2);
    sh4::resume_at(sys.ctx, sys.memory, 0xAC0F5040u);
    CHECK(selected == 1);
    sh4::resume_at(sys.ctx, sys.memory, 0x8C0F5020u);
    CHECK(selected == 2);
}

TEST_CASE("module: a guarded boot function becomes unavailable after replacement") {
    static const sh4::FunctionEntry entries[] = {
        {0x8C0F6000u, &fa, nullptr, 0, 0x8C0F6004u, nullptr, 0x8C0F6010u, 0x11112222u}
    };
    System sys;
    sh4::register_functions(entries, 1);
    auto& m = sys.memory;
    CHECK(sh4::find_function(0x8C0F6000u, &m) == nullptr);
    m.write32(0x8C0F6010u, 0x11112222u);
    CHECK(sh4::find_function(0x8C0F6000u, &m) == &fa);
    m.write32(0x8C0F6010u, 0x33334444u);
    CHECK(sh4::find_function(0x8C0F6000u, &m) == nullptr);
}

TEST_CASE("overlay: one address dispatches to the translation whose code is in RAM") {
    System sys;
    sys.install();
    sh4::register_functions(overlay_table, 2);
    auto& m = sys.memory;
    m.write16(0x8C0F0000u, 0x6206);
    m.write16(0x8C0F0002u, 0xD002);
    sh4::call_indirect(sys.ctx, m, 0x8C0F0000u);
    CHECK(hits_a == 1);
    CHECK(hits_b == 0);
    m.write16(0x8C0F0000u, 0x64F6);
    m.write16(0x8C0F0002u, 0x60F6);
    sh4::call_indirect(sys.ctx, m, 0xAC0F0000u);  // any RAM alias
    CHECK(hits_a == 1);
    CHECK(hits_b == 1);
    CHECK(sh4::find_function(0x8C0F0000u) == nullptr);  // no memory to check against
    // Neither translation matches: the address is untranslated for the miss handler.
    m.write16(0x8C0F0000u, 0x000B);  // rts
    m.write16(0x8C0F0002u, 0x0009);  // nop
    sys.ctx.pr = 0x8C0F0100u;
#ifdef DREAM_DEV_INTERPRETER
    sh4::call_indirect(sys.ctx, m, 0x8C0F0000u);
#else
    CHECK_THROWS_AS(sh4::call_indirect(sys.ctx, m, 0x8C0F0000u), UntranslatedCall);
#endif
    CHECK(hits_a == 1);
    CHECK(hits_b == 1);
    CHECK(sys.untranslated.total() == 1);
}
