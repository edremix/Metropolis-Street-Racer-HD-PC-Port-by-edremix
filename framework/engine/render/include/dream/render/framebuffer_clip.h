#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace dream::render {
struct ClipRect {
    std::uint32_t x=0, y=0, width=0, height=0;
    bool operator==(const ClipRect&) const = default;
};
inline ClipRect framebuffer_clip(std::uint32_t x, std::uint32_t y,
                                 std::uint32_t width, std::uint32_t height) {
    if (!x && !y) return {0,0,width,height}; // registers not configured yet
    const auto x0=std::min(x&0x7ffu,width), y0=std::min(y&0x3ffu,height);
    const auto x1=std::min(((x>>16)&0x7ffu)+1,width);
    const auto y1=std::min(((y>>16)&0x3ffu)+1,height);
    return {x0,y0,x1>x0?x1-x0:0,y1>y0?y1-y0:0};
}
inline ClipRect intersect_clip(ClipRect a, ClipRect b) {
    const auto x=std::max(a.x,b.x), y=std::max(a.y,b.y);
    const auto end_x=std::min(std::uint64_t(a.x)+a.width,std::uint64_t(b.x)+b.width);
    const auto end_y=std::min(std::uint64_t(a.y)+a.height,std::uint64_t(b.y)+b.height);
    return {x,y,end_x>x?static_cast<std::uint32_t>(end_x-x):0,
                end_y>y?static_cast<std::uint32_t>(end_y-y):0};
}
inline ClipRect scale_clip(ClipRect r, float left, float top, float width, float height,
                          std::uint32_t target_width, std::uint32_t target_height) {
    if (width<=0 || height<=0) return {};
    auto scale=[](double n,double origin,double size,std::uint32_t target,bool end) {
        const double v=(n-origin)*target/size;
        return static_cast<std::uint32_t>(std::clamp(end?std::ceil(v):std::floor(v),0.0,double(target)));
    };
    const auto x0=scale(r.x,left,width,target_width,false);
    const auto y0=scale(r.y,top,height,target_height,false);
    const auto x1=scale(std::uint64_t(r.x)+r.width,left,width,target_width,true);
    const auto y1=scale(std::uint64_t(r.y)+r.height,top,height,target_height,true);
    return {x0,y0,r.width&&x1>x0?x1-x0:0,r.height&&y1>y0?y1-y0:0};
}
} // namespace dream::render
