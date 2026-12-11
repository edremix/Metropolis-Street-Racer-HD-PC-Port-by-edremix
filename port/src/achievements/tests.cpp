#include "pal_compat.h"
#include "cJSON.h"
#include <algorithm>
#include <array>
#include <cstdio>
#include <fstream>
#include <limits>
#include <stdexcept>

namespace {
void check(bool value, const char* message) {
    if (!value) throw std::runtime_error(message);
    std::printf("PASS: %s\n", message);
}
void write(const std::filesystem::path& path, const char* text) {
    std::ofstream out(path); out << text;
    if (!out) throw std::runtime_error("Cannot write synthetic fixture");
}
} // namespace
int main(int argc, char** argv) {
    try {
        if (argc != 2) throw std::runtime_error("Usage: msr-achievement-tests <fresh test directory>");
        const auto dir = std::filesystem::absolute(argv[1]);
        if (std::filesystem::exists(dir)) throw std::runtime_error("Test directory already exists");
        std::filesystem::create_directories(dir);
        std::vector<std::uint8_t> ram(msr::achievements::ram_size);
        std::vector<std::uint8_t> module(512);
        const auto put16 = [&](unsigned at, unsigned v) { module[at] = std::uint8_t(v); module[at + 1] = std::uint8_t(v >> 8); };
        const auto put32 = [&](unsigned at, unsigned v) { put16(at, v); put16(at + 2, v >> 16); };
        put16(0, 0xD30F); put16(2, 0xD410); put16(4, 0xD610); put16(6, 0x430B); put16(8, 0xE502);
        put32(64, 0x8C0168CC); put32(68, 0x8C010100); put32(72, 0x8C1A7DB4);
        std::memcpy(module.data() + 256, "AutoCheat", 10);
        auto registrations = msr::achievements::scan_registrations(module);
        check(registrations.size() == 1 && registrations[0].name == "AutoCheat" && registrations[0].ram_offset == 0x1A7DB4,
              "Named PAL registration is resolved from actual PC-relative literal operands");
        put32(72, 0x8D000000);
        check(msr::achievements::scan_registrations(module).empty(), "Registration pointers outside Dreamcast main RAM are refused");
        put32(72, 0x8C1A7DB4); put32(64, 0x8C0168CE);
        check(msr::achievements::scan_registrations(module).empty(), "Unrelated call targets are not treated as variable registrations");
        put32(64, 0x8C0168CC); std::fill(module.begin() + 256, module.end(), 'A');
        check(msr::achievements::scan_registrations(module).empty(), "Unterminated registration names are refused");
        std::array<std::uint8_t, 4> out{};
        ram[0] = 0x12; ram[1] = 0x34; ram.back() = 0x56;
        check(msr::achievements::read_ram(ram.data(), 0, out.data(), 2) == 2 && out[0] == 0x12 && out[1] == 0x34,
              "Dreamcast RA offsets preserve raw little-endian bytes");
        check(msr::achievements::read_ram(ram.data(), msr::achievements::ram_size - 1, out.data(), 1) == 1 && out[0] == 0x56,
              "Last RAM byte is readable");
        check(msr::achievements::read_ram(ram.data(), msr::achievements::ram_size - 1, out.data(), 2) == 0,
              "Reads spanning RAM end are refused");
        check(msr::achievements::read_ram(ram.data(), std::numeric_limits<std::uint32_t>::max(), out.data(), 4) == 0,
              "Overflow and unmapped addresses are refused");
        const auto fixture = dir / "synthetic-rules.json";
        write(fixture, R"({"ID":343,"ConsoleID":40,"Achievements":{"10001":{"ID":10001,"Title":"Synthetic test only","MemAddr":"0xH001234=1","Flags":3}}})");
        std::string error;
        msr::achievements::RuleProbe rules;
        check(rules.load(fixture, error) && rules.size() == 1, "Object export loads unchanged conditions");
        ram[0x1234] = 1; rules.frame(ram.data(), 1);
        check(rules.hits() == 0, "Already-true conditions do not count at startup");
        ram[0x1234] = 0; rules.frame(ram.data(), 2);
        ram[0x1234] = 1; rules.frame(ram.data(), 3); rules.frame(ram.data(), 4);
        check(rules.hits() == 1 && rules.frames() == 4, "A live condition transition counts once");
        rules.frame(ram.data(), 2);
        check(rules.hits() == 1, "Rewind resets runtime history and does not invent a hit");
        ram[0x1234] = 0; rules.frame(ram.data(), 3);
        ram[0x1234] = 1; rules.frame(ram.data(), 4);
        check(rules.hits() == 2, "Rules can be observed again on the new timeline");
        check(rules.report(dir / "report.json"), "Metadata-only offline report written");
        write(dir / "bad-game.json", R"({"ID":344,"ConsoleID":40,"Achievements":[]})");
        msr::achievements::RuleProbe bad_game;
        check(!bad_game.load(dir / "bad-game.json", error), "Other games are rejected");
        write(dir / "bad-rule.json", R"({"ID":343,"ConsoleID":40,"Achievements":[{"ID":1,"Title":"Bad","MemAddr":"invalid"}]})");
        msr::achievements::RuleProbe bad_rule;
        check(!bad_rule.load(dir / "bad-rule.json", error) && bad_rule.size() == 0, "Invalid conditions fail transactionally");
        check(bad_rule.load(fixture, error), "A failed load can be retried cleanly");
        write(dir / "service-notice.json", R"({"ID":343,"ConsoleID":40,"Achievements":[{"ID":10001,"Title":"Synthetic game condition","MemAddr":"0xH001234=1","Points":1,"Flags":3},{"ID":101000001,"Title":"Warning: Synthetic service notice","MemAddr":"1=1.2.","Points":0,"Flags":3}]})");
        msr::achievements::RuleProbe notice;
        check(notice.load(dir / "service-notice.json", error) && notice.size() == 2 && notice.game_rules() == 1,
              "Zero-point service warnings are distinguished from game achievements");
        check(notice.static_address_count() == 1, "Parser inventory includes memory references, not constant operands");
        for (unsigned frame = 1; frame <= 4; ++frame) notice.frame(ram.data(), frame);
        check(notice.hits() == 0, "A service warning cannot count as a gameplay achievement");
        check(notice.report(dir / "service-notice-report.json"), "Service notice classification retained in the report");
        write(dir / "checksum.json", R"({"ID":343,"ConsoleID":40,"Achievements":[{"ID":1,"Title":"Checksum only","MemAddr":"0123456789abcdef0123456789abcdef"}]})");
        msr::achievements::RuleProbe checksum;
        check(!checksum.load(dir / "checksum.json", error) && error.find("checksum") != std::string::npos,
              "Web API checksums are not mistaken for executable rules");
        write(dir / "cache.json", R"({"PatchData":{"ID":343,"ConsoleID":40,"Achievements":[{"ID":2,"Title":"Bounds","MemAddr":"0xH1000000=0","Flags":3}]}})");
        msr::achievements::RuleProbe invalid;
        check(invalid.load(dir / "cache.json", error), "PatchData array cache format loads");
        invalid.frame(ram.data(), 1);
        check(invalid.invalid_reads() > 0 && invalid.hits() == 0, "Invalid memory is counted and never treated as proof of compatibility");
        std::puts("All offline compatibility tests passed. No account or network used.");
        return 0;
    } catch (const std::exception& e) { std::fprintf(stderr, "%s\n", e.what()); return 1; }
}
