// Metropolis Street Racer: what this port tells dreamcomp. Game facts with sources: docs/GAME-INTERNALS.md.
#include "dreamcomp/hook.h"
#include "dreamcomp/port.h"
#include "dream/runtime/system.h"
#include <algorithm>
#include <cstdlib>
#include <cstdio>
#include "msr_graphics.h"
#include "dreamcomp/settings.h"

namespace {
bool mirror_enabled = false;

// Development-only resume probe. No state is rewound or written to disk. It
// verifies that a real MSR run can abandon its native stack at a quiet boundary
// and re-enter the same translated CPU location before adding full snapshots.
void install_rewind_probe(dream::System& sys, dreamcomp::Settings&) {
    const char* enabled = std::getenv("MSR_REWIND_RESUME_PROBE");
    if (!enabled || *enabled != '1') return;
    std::printf("rewind probe: resume-only test, not gameplay rewind\n");
    sys.on_quiescent_poll = [last_frame = std::uint64_t{0}](dream::System& current) mutable {
        const auto frame = current.spg.frames();
        if (frame == last_frame || frame == 0) return;
        last_frame = frame;
        if (frame == 1 || frame % 1000 == 0) {
            std::printf("rewind probe: frame %llu, resume pc %08x, nesting %u\n",
                static_cast<unsigned long long>(frame), current.ctx.pc, current.nesting);
            std::fflush(stdout);
        }
        dream::sh4::checkpoint_return(current.ctx, current.memory, current.ctx.pc);
    };
}

// PAL V1.009 projection locations independently verified in the owner's MSR.BIN.
// The 16:9 reference values are also listed in Flycast core/cheats.cpp (GPL-2.0+).
// Generalise their 4/3 factor so 21:9 and 32:9 keep the vertical field of view.
void apply_widescreen(dream::System& sys, float aspect) {
    auto& m = sys.memory;
    if (m.read32(0x0C01002C) != 0x8C115FC0)
        return; // The intro occupies the same memory before the main module loads.
    const auto projection = msr::projection(aspect);
    // FE_CAMERA (0x0C011E28) passes this separate 960-pixel focal length
    // to the projection builder; race FOV values alone do not affect showrooms.
    dreamcomp::write_f32(m, 0x0C106950, projection.showroom_focal);
    dreamcomp::write_f32(m, 0x0C106B5C, projection.vertical);
    dreamcomp::write_f32(m, 0x0C1111F4, projection.race_fov[0]);
    dreamcomp::write_f32(m, 0x0C1111F8, projection.race_fov[1]);
    dreamcomp::write_f32(m, 0x0C1111FC, projection.race_fov[2]);
    dreamcomp::write_f32(m, 0x0C111200, projection.race_fov[3]);
}

void apply_cheats(dream::System& sys, dreamcomp::Settings& settings) {
    auto& m = sys.memory;
    if (m.read32(0x0C01002C) != 0x8C115FC0) return;
    mirror_enabled = m.read32(0x8C184F3C)!=0;
    // PAL V1.009's own named debug variables, registered at 0x0C018302/328/370.
    // Leave native values alone when disabled. A fresh launch resets these globals.
    if (settings.get_bool("cheat_cars", false)) m.write32(0x8C1A7DB8, 1);
    if (settings.get_bool("cheat_open_all", false)) m.write32(0x8C1A7DB4, 1);
    if (settings.get_bool("cheat_menu", false)) {
        m.write32(0x8C1A7F34, 1);
        // Original grant routine 0x0C05F88E sets profile bytes at +12968,
        // indexed by the registered cheat table. Validate that table before use.
        const auto count=m.read32(0x8C11000C);
        if (count>0 && count<=8 && m.read32(0x8C536618)==0x8C0F2618)
            for (unsigned i=0;i<count;++i) m.write8(0x8C184EAC+i,1);
    }
}

const dreamcomp::PortInfo kInfo = [] {
    dreamcomp::PortInfo p;
    p.id = "msr";
    p.title = "Metropolis Street Racer";
    p.settings_defaults = {{"visual_preset","original"},{"aspect","original"},{"scale","1"},{"fullscreen","false"},
        {"fit","letterbox"},{"fps","60"},{"frame_timing","exact"},{"latency","standard"},
        {"hud_layout","center"},{"sharp_2d","true"},{"texture_pack","off"},{"dump_textures","false"},
        {"volume","100"},{"rumble","100"},{"clip","hard"},{"mods",""},
        {"cheat_cars","false"},{"cheat_open_all","false"},{"cheat_menu","false"}};
    p.widescreen = apply_widescreen;
    p.max_aspect = 32.0f / 9.0f;
    p.hud = msr::hud_rule();
    p.on_frame = [](dream::render::Frame& frame) { msr::preserve_mirror(frame,mirror_enabled); };
    p.on_vblank = apply_cheats;
    p.on_start = install_rewind_probe;
    return p;
}();
dreamcomp::RegisterPort g_register(kInfo);

}  // namespace
