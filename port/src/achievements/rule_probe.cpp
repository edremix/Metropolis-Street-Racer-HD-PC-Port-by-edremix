#include "pal_compat.h"
#include "cJSON.h"
#include "rc_consoles.h"
#include <algorithm>
#include <cmath>
#include <cctype>
#include <cstdio>
#include <fstream>
#include <memory>
#include <set>
#include <sstream>

namespace msr::achievements {
thread_local RuleProbe* RuleProbe::evaluating_ = nullptr;
RuleProbe::RuleProbe() { rc_runtime_init(&runtime_); }
RuleProbe::~RuleProbe() { rc_runtime_destroy(&runtime_); }

bool RuleProbe::load(const std::filesystem::path& file, std::string& error) {
    error.clear();
    if (!items_.empty()) { error = "Rules are already loaded"; return false; }
    std::ifstream input(file, std::ios::binary | std::ios::ate);
    if (!input || input.tellg() <= 0 || input.tellg() > 8 * 1024 * 1024) {
        error = "Rules export is missing, empty or larger than 8 MiB"; return false;
    }
    const auto length = static_cast<std::size_t>(input.tellg());
    input.seekg(0);
    std::string text(length, '\0');
    if (!input.read(text.data(), static_cast<std::streamsize>(length))) { error = "Cannot read rules export"; return false; }
    std::unique_ptr<cJSON, decltype(&cJSON_Delete)> json(cJSON_ParseWithLength(text.data(), text.size()), cJSON_Delete);
    if (!json) { error = "Rules export is not valid JSON"; return false; }
    const auto* game = cJSON_GetObjectItemCaseSensitive(json.get(), "PatchData");
    if (!game) game = json.get();
    const auto* id = cJSON_GetObjectItemCaseSensitive(game, "ID");
    const auto* console = cJSON_GetObjectItemCaseSensitive(game, "ConsoleID");
    if (!cJSON_IsNumber(id) || id->valuedouble != 343 ||
        !cJSON_IsNumber(console) || console->valuedouble != static_cast<double>(RC_CONSOLE_DREAMCAST)) {
        error = "Export must be MSR Game ID 343, Dreamcast"; return false;
    }
    const auto* list = cJSON_GetObjectItemCaseSensitive(game, "Achievements");
    if ((!cJSON_IsObject(list) && !cJSON_IsArray(list)) || cJSON_GetArraySize(list) > 1024) {
        error = "Missing or oversized Achievements collection"; return false;
    }
    std::set<unsigned> ids;
    const cJSON* row = nullptr;
    cJSON_ArrayForEach(row, list) {
        const auto* flags = cJSON_GetObjectItemCaseSensitive(row, "Flags");
        if (flags && (!cJSON_IsNumber(flags) || flags->valuedouble != 3)) continue;
        const auto* number = cJSON_GetObjectItemCaseSensitive(row, "ID");
        const auto* title = cJSON_GetObjectItemCaseSensitive(row, "Title");
        const auto* condition = cJSON_GetObjectItemCaseSensitive(row, "MemAddr");
        if (!cJSON_IsNumber(number) || number->valuedouble < 1 || number->valuedouble > 0x7fffffffu ||
            std::floor(number->valuedouble) != number->valuedouble || !cJSON_IsString(title) ||
            std::strlen(title->valuestring) > 512 || !cJSON_IsString(condition) ||
            std::strlen(condition->valuestring) > 65536 || !ids.insert(static_cast<unsigned>(number->valuedouble)).second) {
            error = "Invalid or duplicate achievement entry"; break;
        }
        const auto aid = static_cast<unsigned>(number->valuedouble);
        if (std::strlen(condition->valuestring) == 32 &&
            std::all_of(condition->valuestring, condition->valuestring + 32,
                [](unsigned char c) { return std::isxdigit(c) != 0; })) {
            error = "MemAddr contains only a checksum. Use the Connect API export or an emulator PatchData cache, not the Web API";
            break;
        }
        const int status = rc_runtime_activate_achievement(&runtime_, aid, condition->valuestring, nullptr, 0);
        if (status != RC_OK) { error = "Rule " + std::to_string(aid) + ": " + rc_error_str(status); break; }
        const auto* points = cJSON_GetObjectItemCaseSensitive(row, "Points");
        const bool notice = aid >= 100000000 && cJSON_IsNumber(points) && points->valuedouble == 0 &&
            std::string(title->valuestring).rfind("Warning:", 0) == 0;
        items_.push_back({aid, title->valuestring, 0, 0, notice});
    }
    if (items_.empty() && error.empty()) error = "Export contains no official achievement rules";
    if (!error.empty()) {
        rc_runtime_destroy(&runtime_); rc_runtime_init(&runtime_); items_.clear(); return false;
    }
    // Enumerate the actual parser's direct references, not a heuristic regex.
    // Always return valid here: inventory must not mutate any original conditions.
    static_addresses_.clear(); evaluating_ = this;
    rc_runtime_validate_addresses(&runtime_, event, inventory_address);
    evaluating_ = nullptr;
    std::sort(static_addresses_.begin(), static_addresses_.end());
    static_addresses_.erase(std::unique(static_addresses_.begin(), static_addresses_.end()), static_addresses_.end());
    return true;
}

int RuleProbe::inventory_address(std::uint32_t address) {
    if (evaluating_) evaluating_->static_addresses_.push_back(address);
    return 1;
}
unsigned RuleProbe::game_rules() const {
    return static_cast<unsigned>(std::count_if(items_.begin(), items_.end(), [](const Item& item) { return !item.service_notice; }));
}

std::uint32_t RuleProbe::read(std::uint32_t address, std::uint8_t* out, std::uint32_t count, void* ud) {
    auto& self = *static_cast<RuleProbe*>(ud);
    const auto result = read_ram(self.ram_, address, out, count);
    if (result != count) ++self.invalid_reads_;
    return result;
}
void RuleProbe::event(const rc_runtime_event_t* event) {
    if (evaluating_ && event->type == RC_RUNTIME_EVENT_ACHIEVEMENT_TRIGGERED)
        evaluating_->pending_hits_.push_back(event->id);
}
void RuleProbe::frame(const std::uint8_t* ram, std::uint64_t guest_frame) {
    if (frames_ && guest_frame == last_frame_) return;
    if (frames_ && guest_frame < last_frame_) reset();
    ram_ = ram; guest_frame_ = guest_frame; last_frame_ = guest_frame; ++frames_;
    const auto invalid_before = invalid_reads_;
    pending_hits_.clear(); evaluating_ = this;
    rc_runtime_do_frame(&runtime_, event, read, this, nullptr);
    evaluating_ = nullptr;
    if (invalid_reads_ != invalid_before) {
        // An invalid address is not a zero-valued game variable. Discard apparent hits.
        rc_runtime_reset(&runtime_); return;
    }
    for (const auto id : pending_hits_) {
        const auto it = std::find_if(items_.begin(), items_.end(), [id](const Item& i) { return i.id == id; });
        if (it != items_.end()) {
            if (!it->hits) it->first_frame = guest_frame_;
            ++it->hits;
            std::printf("RA offline compatibility: %s #%u at frame %llu (not submitted)\n",
                it->service_notice ? "service notice" : "condition met for", id, static_cast<unsigned long long>(guest_frame_));
        }
    }
}
void RuleProbe::reset() { rc_runtime_reset(&runtime_); ++resets_; }
std::uint64_t RuleProbe::hits() const {
    std::uint64_t result = 0;
    for (const auto& item : items_) if (!item.service_notice) result += item.hits;
    return result;
}
bool RuleProbe::report(const std::filesystem::path& file) const {
    std::unique_ptr<cJSON, decltype(&cJSON_Delete)> json(cJSON_CreateObject(), cJSON_Delete);
    cJSON_AddNumberToObject(json.get(), "game_id", 343);
    cJSON_AddBoolToObject(json.get(), "offline_only", 1);
    cJSON_AddNullToObject(json.get(), "pal_compatibility_verified");
    cJSON_AddNumberToObject(json.get(), "game_rule_records", game_rules());
    cJSON_AddNumberToObject(json.get(), "service_notice_records", size() - game_rules());
    auto* addresses = cJSON_AddArrayToObject(json.get(), "static_direct_ram_addresses");
    for (const auto address : static_addresses_) cJSON_AddItemToArray(addresses, cJSON_CreateNumber(address));
    cJSON_AddNumberToObject(json.get(), "frames_evaluated", static_cast<double>(frames_));
    cJSON_AddNumberToObject(json.get(), "invalid_memory_reads", static_cast<double>(invalid_reads_));
    cJSON_AddNumberToObject(json.get(), "timeline_resets", static_cast<double>(resets_));
    auto* items = cJSON_AddArrayToObject(json.get(), "observations");
    for (const auto& item : items_) {
        auto* row = cJSON_CreateObject();
        cJSON_AddNumberToObject(row, "id", item.id);
        cJSON_AddBoolToObject(row, "service_notice", item.service_notice);
        cJSON_AddNumberToObject(row, "condition_hits", static_cast<double>(item.hits));
        cJSON_AddNumberToObject(row, "first_frame", static_cast<double>(item.first_frame));
        cJSON_AddItemToArray(items, row);
    }
    char* text = cJSON_Print(json.get());
    if (!text) return false;
    std::error_code ec;
    if (!file.parent_path().empty()) std::filesystem::create_directories(file.parent_path(), ec);
    std::ofstream out(file, std::ios::binary | std::ios::trunc);
    out << text << '\n'; cJSON_free(text);
    return static_cast<bool>(out);
}
} // namespace msr::achievements
