#pragma once

#include <cstdint>
#include <cstring>
#include <filesystem>
#include <string>
#include <vector>
#include "rc_runtime.h"

namespace msr::achievements {
inline constexpr std::uint32_t ram_size = 16u << 20;
// RA Dreamcast addresses are offsets 0..0xFFFFFF into physical 0x0C000000 RAM.
// No mirroring or speculative US-to-PAL relocation is performed.
inline std::uint32_t read_ram(const std::uint8_t* ram, std::uint32_t address,
                              std::uint8_t* out, std::uint32_t count) {
    if (!ram || !out || address >= ram_size || count > ram_size - address) return 0;
    std::memcpy(out, ram + address, count);
    return count;
}

struct Registration {
    std::string name;
    std::uint32_t ram_offset = 0, instruction = 0, type = 0;
};
std::vector<Registration> scan_registrations(const std::vector<std::uint8_t>& module);
struct Fingerprint {
    std::string hash, boot_sha1, product, region, version;
    std::string main_sha1;
    std::vector<Registration> registrations;
};
bool fingerprint(const std::filesystem::path& disc, Fingerprint& result, std::string& error);
bool reference_gdi_hash(const std::filesystem::path& disc, std::string& hash);

// Local diagnostic evaluator only. This never initializes either service, logs in,
// sends unlocks, modifies RAM or changes the supplied condition strings.
class RuleProbe {
public:
    RuleProbe();
    ~RuleProbe();
    RuleProbe(const RuleProbe&) = delete;
    RuleProbe& operator=(const RuleProbe&) = delete;
    bool load(const std::filesystem::path& file, std::string& error);
    void frame(const std::uint8_t* ram, std::uint64_t guest_frame);
    void reset();
    bool report(const std::filesystem::path& file) const;
    unsigned size() const { return static_cast<unsigned>(items_.size()); }
    unsigned game_rules() const;
    unsigned static_address_count() const { return static_cast<unsigned>(static_addresses_.size()); }
    std::uint64_t frames() const { return frames_; }
    std::uint64_t hits() const;
    std::uint64_t invalid_reads() const { return invalid_reads_; }
private:
    struct Item { unsigned id; std::string title; std::uint64_t hits = 0, first_frame = 0; bool service_notice = false; };
    rc_runtime_t runtime_{};
    std::vector<Item> items_;
    std::vector<unsigned> pending_hits_;
    std::vector<std::uint32_t> static_addresses_;
    const std::uint8_t* ram_ = nullptr;
    std::uint64_t frames_ = 0, guest_frame_ = 0, last_frame_ = 0, resets_ = 0, invalid_reads_ = 0;
    static thread_local RuleProbe* evaluating_;
    static std::uint32_t read(std::uint32_t address, std::uint8_t* out, std::uint32_t count, void* ud);
    static void event(const rc_runtime_event_t* event);
    static int inventory_address(std::uint32_t address);
};
} // namespace msr::achievements
