#pragma once
#include "dreamcomp/port.h"
#include <algorithm>
#include <array>
#include "dream/render/display_list.h"

namespace msr {
inline void preserve_mirror(dream::render::Frame& frame, bool enabled) {
    if(!enabled) return;
    auto& opaque=frame.lists[static_cast<unsigned>(dream::render::ListType::Opaque)];
    if(opaque.empty()) return;
    auto& background=opaque.front();
    if(background.count!=4 || background.first+4!=frame.vertices.size() ||
       ((background.isp>>29)&7)!=7) return;
    for(std::size_t i=1;i<opaque.size();++i) {
        const auto& p=opaque[i];
        // The game's world pass excludes this native 192x64 rear-view rectangle.
        // Carry that exclusion to the implicit background plane as well: otherwise
        // it paints sky into the mirror between the main and mirror renders.
        if(p.tile_clip!=3 || p.clip_x1-p.clip_x0!=192 || p.clip_y0!=32 || p.clip_y1!=96 ||
           p.count<3 || p.first+p.count>frame.vertices.size()) continue;
        if(frame.vertices[p.first].z==frame.vertices[p.first+1].z) continue;
        background.tile_clip=3;
        background.clip_x0=p.clip_x0;background.clip_x1=p.clip_x1;
        background.clip_y0=p.clip_y0;background.clip_y1=p.clip_y1;
        frame.preserve_colour=true;
        return;
    }
}
struct Projection { float showroom_focal; float vertical; std::array<float,4> race_fov; };
inline Projection projection(float aspect) {
    const float ratio=std::clamp(aspect,4.0f/3.0f,32.0f/9.0f)/(4.0f/3.0f);
    return {960.0f/ratio,0.9f*ratio,{1.5f/ratio,1.2f/ratio,0.8f/ratio,2.0f/ratio}};
}

inline dreamcomp::PortInfo::HudRule hud_rule() {
    dreamcomp::PortInfo::HudRule rule;
    rule.enabled = true;
    rule.polygons = true;
    // MSR's 2D overlays use near, fixed depths (e.g. 0.512821/0.526316).
    // Classify by depth, never by how many other pieces share the layer. Menu
    // animations change that coverage and made unchanged logos switch correction.
    rule.overlay_z = 0.1f;
    rule.min_shared = 0xffffffffu;
    rule.backdrop_cover = 1000.0f;
    return rule;
}
}
