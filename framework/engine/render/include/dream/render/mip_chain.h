#pragma once
#include <algorithm>
#include <cstdint>
#include <vector>

namespace dream::render {
// Runtime mip levels for replacement art, including non-power-of-two PNGs.
inline std::vector<std::vector<std::uint32_t>> make_mip_chain(
    const std::vector<std::uint32_t>& base, unsigned w, unsigned h, bool stable = false) {
    std::vector<std::vector<std::uint32_t>> levels;
    if (!w || !h || base.size() < static_cast<std::size_t>(w)*h) return levels;
    while (w>1 || h>1) {
        const auto& src=levels.empty()?base:levels.back();
        const unsigned nw=std::max(1u,w/2), nh=std::max(1u,h/2);
        const bool stable_even = stable && (w & 1u) == 0 && (h & 1u) == 0;
        std::vector<std::uint32_t> next(static_cast<std::size_t>(nw)*nh);
        for(unsigned y=0;y<nh;++y)for(unsigned x=0;x<nw;++x) {
            if (stable) {
                if (stable_even) {
                    // For even dimensions each destination texel covers exactly a 2x2
                    // source block. This is algebraically identical to the exact-area
                    // path below, with the shared coverage weights cancelled out.
                    const std::uint32_t p[4]={src[(y*2)*w+x*2],src[(y*2)*w+x*2+1],
                        src[(y*2+1)*w+x*2],src[(y*2+1)*w+x*2+1]};
                    unsigned alpha=0;
                    std::uint64_t rgb[3]={};
                    for(const auto texel:p) {
                        const unsigned a=texel>>24;
                        alpha+=a;
                        for(unsigned c=0;c<3;++c)rgb[c]+=((texel>>(c*8))&255u)*a;
                    }
                    std::uint32_t value=((alpha+2)/4)<<24;
                    if(alpha)for(unsigned c=0;c<3;++c)
                        value|=static_cast<std::uint32_t>((rgb[c]+alpha/2)/alpha)<<(c*8);
                    next[y*nw+x]=value;
                    continue;
                }
                // Exact box coverage includes the odd final row/column of NPOT art.
                // Average straight-alpha RGB by opacity: invisible dark texels must
                // not turn a distant fence or decal's visible edge black.
                const unsigned x0=x*w,x1=(x+1)*w,y0=y*h,y1=(y+1)*h;
                std::uint64_t alpha=0, rgb[3]={};
                for(unsigned sy=y0/nh;sy<=(y1-1)/nh;++sy)
                    for(unsigned sx=x0/nw;sx<=(x1-1)/nw;++sx) {
                        const std::uint64_t weight=std::uint64_t(std::min(x1,(sx+1)*nw)-std::max(x0,sx*nw))
                            *(std::min(y1,(sy+1)*nh)-std::max(y0,sy*nh));
                        const std::uint32_t p=src[sy*w+sx];
                        const std::uint64_t a=(p>>24)*weight;
                        alpha+=a;
                        for(unsigned c=0;c<3;++c)rgb[c]+=((p>>(c*8))&255u)*a;
                    }
                const std::uint64_t area=std::uint64_t(w)*h;
                std::uint32_t value=std::uint32_t((alpha+area/2)/area)<<24;
                if(alpha)for(unsigned c=0;c<3;++c)value|=std::uint32_t((rgb[c]+alpha/2)/alpha)<<(c*8);
                next[y*nw+x]=value;
                continue;
            }
            std::uint32_t value=0;
            for(unsigned shift=0;shift<32;shift+=8) {
                unsigned sum=0;
                for(unsigned dy=0;dy<2;++dy)for(unsigned dx=0;dx<2;++dx)
                    sum+=(src[std::min(y*2+dy,h-1)*w+std::min(x*2+dx,w-1)]>>shift)&255u;
                value|=((sum+2)/4)<<shift;
            }
            next[y*nw+x]=value;
        }
        levels.push_back(std::move(next));w=nw;h=nh;
    }
    return levels;
}
}
