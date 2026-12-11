#include "pal_compat.h"
#include "dream/runtime/host_ext.h"
#include "dream/runtime/system.h"
#include "dreamcomp/settings.h"
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <utility>
#include <array>

namespace {
class CompatibilityProbe final : public dream::host::Extension {
    msr::achievements::RuleProbe rules_;
    std::filesystem::path output_;
    std::filesystem::path settings_file_;
    std::filesystem::path snapshot_;
    std::filesystem::path trace_path_;
    std::ofstream trace_;
    std::array<std::uint32_t, 8> last_state_{};
    unsigned trace_rows_ = 0;
    std::vector<std::pair<std::string, std::string>> cheat_overrides_;
    bool configured_cheats_ = false;
    bool ready_ = false, held_ = false, mods_ = false;
public:
    const char* name() const override { return "MSR PAL achievements (offline compatibility tools)"; }
    void adjust_args(std::vector<std::string>& args) override {
        for (std::size_t i = 1; i + 1 < args.size(); ++i)
            if (args[i] == "--settings") settings_file_ = args[i + 1];
        if (settings_file_.empty() && !std::getenv("RECOMPLAUNCHER_DATA"))
            if (const char* file = std::getenv("DREAMCOMP_SETTINGS")) settings_file_ = file;
        for (std::size_t i = 1; i + 1 < args.size(); ++i) if (args[i] == "--set") {
            const auto eq = args[i + 1].find('=');
            if (eq == std::string::npos) continue;
            const auto key = args[i + 1].substr(0, eq);
            if (key == "cheat_cars" || key == "cheat_open_all" || key == "cheat_menu")
                cheat_overrides_.emplace_back(key, args[i + 1].substr(eq + 1));
        }
        // Gameplay file replacements are unsuitable for a vanilla compatibility test.
        for (std::size_t i = 1; i + 1 < args.size(); ++i) if (args[i] == "--mod") {
            std::error_code ec;
            for (std::filesystem::recursive_directory_iterator it(args[i + 1], ec), end;
                 !ec && it != end; it.increment(ec)) {
                if (it->is_regular_file(ec)) { mods_ = true; break; }
            }
        }
    }
    int parse_arg(int i, int argc, char** argv) override {
        if (std::string(argv[i]) == "--ra-compat-rules" && i + 1 < argc) {
            std::string error;
            if (!rules_.load(argv[i + 1], error)) {
                std::fprintf(stderr, "RA offline compatibility: %s\n", error.c_str()); std::exit(2);
            }
            return 2;
        }
        if (std::string(argv[i]) == "--ra-compat-report" && i + 1 < argc) { output_ = argv[i + 1]; return 2; }
        if (std::string(argv[i]) == "--ra-compat-ram-snapshot" && i + 1 < argc) { snapshot_ = argv[i + 1]; return 2; }
        if (std::string(argv[i]) == "--ra-compat-state-trace" && i + 1 < argc) { trace_path_ = argv[i + 1]; return 2; }
        return 0;
    }
    void usage(std::FILE* out) override {
        std::fprintf(out, "  --ra-compat-rules FILE  evaluate an MSR rules export locally; no account or submissions\n"
                          "  --ra-compat-report FILE diagnostic output (default: settings folder)\n"
                          "  --ra-compat-ram-snapshot FILE private 16 MiB guest RAM capture at stop; never distribute\n"
                          "  --ra-compat-state-trace FILE offline numeric menu candidates; not validated mappings\n");
    }
    void on_start(dream::System&) override {
        if (!snapshot_.empty()) {
            std::error_code ec;
            const bool exists = std::filesystem::exists(snapshot_, ec);
            if (exists || ec) {
                std::fprintf(stderr, "RA compatibility: snapshot output exists or is inaccessible; choose a fresh path\n");
                std::exit(2);
            }
        }
        if (!trace_path_.empty()) {
            std::error_code ec;
            if (trace_path_ == snapshot_ || std::filesystem::exists(trace_path_, ec) || ec) {
                std::fprintf(stderr, "RA compatibility: trace requires a fresh, separate output path\n");
                std::exit(2);
            }
            trace_.open(trace_path_, std::ios::out | std::ios::trunc);
            if (!trace_) { std::fprintf(stderr, "RA compatibility: cannot open state trace\n"); std::exit(2); }
            trace_ << "guest_frame,pal_candidate_537c4c_u16,pal_candidate_537c70_u16,pal_candidate_537c72_u16,"
                      "us_53c08c_u16,us_53c0b0_u16,us_53c0b2_u16,pal_candidate_181ce0_u32,us_186120_u32\n";
        }
        if (!rules_.size()) return;
        dreamcomp::Settings settings;
        settings.load(settings_file_.empty() ? dreamcomp::default_config_dir("msr") / "settings.ini" : settings_file_);
        for (const auto& value : cheat_overrides_) settings.set(value.first, value.second);
        configured_cheats_ = settings.get_bool("cheat_cars", false) || settings.get_bool("cheat_open_all", false) ||
            settings.get_bool("cheat_menu", false);
        if (output_.empty()) output_ = (settings_file_.empty() ? dreamcomp::default_config_dir("msr") :
            settings_file_.parent_path()) / "achievement-compatibility.json";
        std::printf("RA offline compatibility: %u unchanged game rules, %u service notices; no login, no network, no unlock submissions\n",
            rules_.game_rules(), rules_.size() - rules_.game_rules());
    }
    void on_vblank(dream::System& sys) override {
        if (!rules_.size() && !trace_.is_open()) return;
        const bool main = sys.memory.read32(0x0C01002C) == 0x8C115FC0;
        if (!main) { if (ready_) rules_.reset(); ready_ = false; return; }
        if (trace_.is_open() && trace_rows_ < 20000) {
            const std::array<std::uint32_t, 8> state{
                sys.memory.read16(0x8C537C4C), sys.memory.read16(0x8C537C70), sys.memory.read16(0x8C537C72),
                sys.memory.read16(0x8C53C08C), sys.memory.read16(0x8C53C0B0), sys.memory.read16(0x8C53C0B2),
                sys.memory.read32(0x8C181CE0), sys.memory.read32(0x8C186120)};
            if (!trace_rows_ || state != last_state_ || !ready_) {
                trace_ << sys.spg.frames();
                for (auto value : state) trace_ << ',' << value;
                trace_ << '\n'; last_state_ = state; ++trace_rows_;
            }
        }
        ready_ = true;
        if (!rules_.size()) return;
        const bool cheats = configured_cheats_ || mods_ || sys.memory.read32(0x8C1A7DB8) || sys.memory.read32(0x8C1A7DB4) ||
            sys.memory.read32(0x8C1A7F34) ||
            // PAL's named ForceTimeOfDay registration: zero is the real clock.
            sys.memory.read32(0x8C1A7DBC);
        if (cheats && !held_) {
            // A cheat may already have modified the career even after its toggle clears.
            // Restart with a clean card/settings before treating observations as vanilla.
            held_ = true; rules_.reset();
            std::printf("RA offline compatibility: held for this run: cheats or disc-file mods active\n");
        }
        if (!held_) rules_.frame(sys.memory.ram(), sys.spg.frames());
    }
    void on_stop(dream::System& sys, const char*) override {
        if (trace_.is_open()) {
            trace_.close();
            std::printf("RA compatibility: %u numeric state changes recorded; candidate addresses only\n", trace_rows_);
        }
        if (!snapshot_.empty()) {
            std::ofstream out(snapshot_, std::ios::binary | std::ios::trunc);
            out.write(reinterpret_cast<const char*>(sys.memory.ram()), msr::achievements::ram_size);
            if (out) std::printf("RA compatibility: private 16 MiB guest RAM snapshot written; do not distribute\n");
            else std::fprintf(stderr, "RA compatibility: could not write private RAM snapshot\n");
        }
        if (!rules_.size()) return;
        if (!rules_.report(output_)) std::fprintf(stderr, "RA offline compatibility: cannot write report\n");
        std::printf("RA offline compatibility: %llu frames evaluated, %llu condition hits, %llu invalid reads; PAL support remains unverified\n",
            static_cast<unsigned long long>(rules_.frames()), static_cast<unsigned long long>(rules_.hits()),
            static_cast<unsigned long long>(rules_.invalid_reads()));
    }
};
CompatibilityProbe probe;
dream::host::Register register_probe(probe);
} // namespace
