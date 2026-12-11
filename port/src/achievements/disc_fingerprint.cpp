#include "pal_compat.h"
#include "dream/runtime/gdrom/disc.h"
#include "dream/runtime/sha1.h"
#include "rc_hash.h"
#include <algorithm>
#include <array>
#include <memory>

namespace msr::achievements {
namespace {
struct TrackReader {
    std::unique_ptr<dream::gdrom::Disc> disc;
    dream::gdrom::Track track;
};
void* RC_CCONV open_track(const char* path, std::uint32_t number, const rc_hash_iterator_t*) {
    std::string error;
    auto disc = dream::gdrom::open_disc(std::filesystem::u8path(path), error);
    if (!disc) return nullptr;
    const dream::gdrom::Track* selected = nullptr;
    for (const auto& t : disc->tracks()) {
        if (t.number == number) selected = &t;
        if (number == RC_HASH_CDTRACK_LAST) selected = &t;
        if (number == RC_HASH_CDTRACK_FIRST_DATA && t.data && !selected) selected = &t;
        if (number == RC_HASH_CDTRACK_LARGEST && t.data && (!selected || t.sectors > selected->sectors)) selected = &t;
    }
    if (!selected || !selected->data) return nullptr;
    const auto track = *selected;
    return new TrackReader{std::move(disc), track};
}
std::size_t RC_CCONV read_sector(void* opaque, std::uint32_t sector, void* out, std::size_t count) {
    auto& reader = *static_cast<TrackReader*>(opaque);
    auto* dest = static_cast<std::uint8_t*>(out);
    std::size_t done = 0;
    std::array<std::uint8_t, 2048> bytes{};
    while (done < count && sector >= reader.track.lba && sector < reader.track.end_lba()) {
        if (!reader.disc->read_user(sector++, bytes.data())) break;
        const auto n = std::min(bytes.size(), count - done);
        std::memcpy(dest + done, bytes.data(), n);
        done += n;
    }
    return done;
}
void RC_CCONV close_track(void* opaque) { delete static_cast<TrackReader*>(opaque); }
std::uint32_t RC_CCONV first_sector(void* opaque) { return static_cast<TrackReader*>(opaque)->track.lba; }
std::string field(const std::uint8_t* data, unsigned offset, unsigned size) {
    std::string s(reinterpret_cast<const char*>(data + offset), size);
    for (auto& c : s) if (static_cast<unsigned char>(c) < 32 || static_cast<unsigned char>(c) > 126) c = ' ';
    while (!s.empty() && s.back() == ' ') s.pop_back();
    return s;
}
} // namespace

std::vector<Registration> scan_registrations(const std::vector<std::uint8_t>& module) {
    // Narrow, independently observed PAL registration call shape. This is not a
    // general SH-4 interpreter or a guessed regional address relocation.
    constexpr std::uint32_t base = 0x0C010000;
    std::vector<Registration> result;
    if (module.size() > 16u * 1024 * 1024) return result;
    const auto word = [&](std::size_t at) { return unsigned(module[at]) | (unsigned(module[at + 1]) << 8); };
    const auto literal = [&](std::size_t at) -> std::uint32_t {
        const auto address = ((base + static_cast<std::uint32_t>(at) + 4) & ~3u) + (word(at) & 255) * 4;
        const auto off = static_cast<std::size_t>(address - base);
        if (off > module.size() || module.size() - off < 4) return 0;
        return unsigned(module[off]) | (unsigned(module[off + 1]) << 8) |
            (unsigned(module[off + 2]) << 16) | (unsigned(module[off + 3]) << 24);
    };
    for (std::size_t at = 0; at + 10 <= module.size(); at += 2) {
        if ((word(at) & 0xFF00) != 0xD300 || (word(at + 2) & 0xFF00) != 0xD400 ||
            (word(at + 4) & 0xFF00) != 0xD600 || word(at + 6) != 0x430B ||
            (word(at + 8) & 0xFF00) != 0xE500 || literal(at) != 0x8C0168CC) continue;
        const auto pointer = literal(at + 2) & 0x1FFFFFFFu;
        const auto variable = literal(at + 4) & 0x1FFFFFFFu;
        if (pointer < base || variable < 0x0C000000 || variable >= 0x0D000000) continue;
        const auto start = static_cast<std::size_t>(pointer - base);
        if (start >= module.size()) continue;
        std::string name;
        auto cursor = start;
        for (; cursor < module.size() && cursor - start <= 128; ++cursor) {
            const auto c = module[cursor];
            if (!c || c < 32 || c > 126) break;
            name.push_back(static_cast<char>(c));
        }
        if (name.empty() || name.size() > 128 || cursor >= module.size() || module[cursor]) continue;
        result.push_back({name, variable - 0x0C000000, base + static_cast<std::uint32_t>(at), word(at + 8) & 255});
    }
    return result;
}

bool fingerprint(const std::filesystem::path& path, Fingerprint& result, std::string& error) {
    result = {};
    auto disc = dream::gdrom::open_disc(path, error);
    if (!disc) return false;
    const auto* hd = disc->hd_track();
    std::array<std::uint8_t, 2048> ip{};
    if (!hd || !disc->read_user(hd->lba, ip.data()) || std::memcmp(ip.data(), "SEGA SEGAKATANA ", 16)) {
        error = "No Dreamcast IP.BIN metadata in the high-density data track"; return false;
    }
    std::vector<std::uint8_t> boot;
    if (!dream::gdrom::read_root_file(*disc, "", boot)) { error = "Cannot read the original boot executable"; return false; }
    result.boot_sha1 = dream::sha1_hex(boot.data(), boot.size());
    result.product = field(ip.data(), 0x40, 10);
    result.version = field(ip.data(), 0x4a, 6);
    result.region = field(ip.data(), 0x30, 8);
    // Same exact-copy check as the PAL runtime. Never substitute the US RA hash.
    if (result.boot_sha1 != "f3696894ddc82202a3aef3ac2fec1d473f7be4ff") {
        error = "This tool requires the project's Europe PAL V1.009 disc"; return false;
    }
    const auto utf8 = path.generic_u8string();
    const std::string name(reinterpret_cast<const char*>(utf8.data()), utf8.size());
    rc_hash_iterator_t iterator{};
    rc_hash_initialize_iterator(&iterator, name.c_str(), nullptr, 0);
    iterator.callbacks.cdreader = {};
    iterator.callbacks.cdreader.open_track_iterator = open_track;
    iterator.callbacks.cdreader.read_sector = read_sector;
    iterator.callbacks.cdreader.close_track = close_track;
    iterator.callbacks.cdreader.first_track_sector = first_sector;
    char hash[33]{};
    const bool ok = rc_hash_generate(hash, RC_CONSOLE_DREAMCAST, &iterator) != 0;
    rc_hash_destroy_iterator(&iterator);
    if (!ok) { error = "rcheevos could not fingerprint this disc"; return false; }
    result.hash = hash;
    std::vector<std::uint8_t> module;
    if (dream::gdrom::read_root_file(*disc, "MSR.BIN", module)) {
        result.main_sha1 = dream::sha1_hex(module.data(), module.size());
        result.registrations = scan_registrations(module);
    }
    return true;
}

bool reference_gdi_hash(const std::filesystem::path& path, std::string& hash) {
    // Independent stock rcheevos GDI reader, to cross-check the native CHD adapter.
    const auto utf8 = path.generic_u8string();
    const std::string name(reinterpret_cast<const char*>(utf8.data()), utf8.size());
    char value[33]{};
    if (!rc_hash_generate_from_file(value, RC_CONSOLE_DREAMCAST, name.c_str())) return false;
    hash = value; return true;
}
} // namespace msr::achievements
