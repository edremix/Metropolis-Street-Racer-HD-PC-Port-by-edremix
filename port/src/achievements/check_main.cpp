#include "pal_compat.h"
#include "cJSON.h"
#include <cstdio>
#include <fstream>
#include <memory>

int main(int argc, char** argv) {
    std::filesystem::path disc, reference, report;
    for (int i = 1; i < argc; ++i) {
        const std::string flag = argv[i];
        if (i + 1 >= argc) { std::fprintf(stderr, "Missing option value\n"); return 2; }
        if (flag == "--disc") disc = argv[++i];
        else if (flag == "--reference-gdi") reference = argv[++i];
        else if (flag == "--report") report = argv[++i];
        else { std::fprintf(stderr, "Unknown option\n"); return 2; }
    }
    if (disc.empty()) {
        std::puts("MSR PAL achievement compatibility check (offline; no account or unlocks)\n"
                  "Usage: msr-achievement-check --disc FILE.chd|FILE.gdi [--report FILE.json] [--reference-gdi FILE.gdi]");
        return 2;
    }
    msr::achievements::Fingerprint result;
    std::string error, reference_hash;
    if (!msr::achievements::fingerprint(disc, result, error)) {
        std::fprintf(stderr, "%s\n", error.c_str()); return 2;
    }
    if (!reference.empty() && (!msr::achievements::reference_gdi_hash(reference, reference_hash) || reference_hash != result.hash)) {
        std::fprintf(stderr, "Stock rcheevos GDI cross-check failed\n"); return 3;
    }
    std::unique_ptr<cJSON, decltype(&cJSON_Delete)> json(cJSON_CreateObject(), cJSON_Delete);
    cJSON_AddNumberToObject(json.get(), "game_id", 343);
    cJSON_AddStringToObject(json.get(), "edition", "Europe PAL V1.009");
    cJSON_AddStringToObject(json.get(), "product", result.product.c_str());
    cJSON_AddStringToObject(json.get(), "region", result.region.c_str());
    cJSON_AddStringToObject(json.get(), "disc_version", result.version.c_str());
    cJSON_AddStringToObject(json.get(), "retroachievements_md5", result.hash.c_str());
    cJSON_AddStringToObject(json.get(), "boot_sha1", result.boot_sha1.c_str());
    cJSON_AddStringToObject(json.get(), "main_module_sha1", result.main_sha1.c_str());
    auto* registrations = cJSON_AddArrayToObject(json.get(), "pal_debug_registrations");
    for (const auto& registration : result.registrations) {
        auto* item = cJSON_CreateObject();
        cJSON_AddStringToObject(item, "name", registration.name.c_str());
        cJSON_AddNumberToObject(item, "ram_offset", registration.ram_offset);
        cJSON_AddNumberToObject(item, "instruction", registration.instruction);
        cJSON_AddNumberToObject(item, "type", registration.type);
        cJSON_AddItemToArray(registrations, item);
    }
    cJSON_AddBoolToObject(json.get(), "stock_gdi_cross_check", !reference.empty());
    cJSON_AddBoolToObject(json.get(), "offline_only", 1);
    cJSON_AddNullToObject(json.get(), "pal_compatibility_verified");
    cJSON_AddStringToObject(json.get(), "status", "Awaiting PAL set compatibility testing and supported-hash registration");
    char* text = cJSON_Print(json.get());
    if (!text) return 2;
    if (!report.empty()) {
        std::ofstream out(report, std::ios::binary | std::ios::trunc);
        out << text << '\n';
        if (!out) { cJSON_free(text); std::fprintf(stderr, "Cannot write report\n"); return 2; }
    }
    std::puts(text); cJSON_free(text);
    return 0;
}
