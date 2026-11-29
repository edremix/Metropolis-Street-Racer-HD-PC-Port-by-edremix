#pragma once
#include <algorithm>
#include <cstdint>
#include <vector>

namespace dream::render {
// Runtime mip levels for replacement art, including non-power-of-two PNGs.
inline std::vector<std::vector<std::uint32_t>> make_mip_chain(
    const std::vector<std::uint32_t>& base, unsigned w, unsigned h) {
    std::vector<std::vector<std::uint32_t>> levels;
    if (!w || !h || base.size() < static_cast<std::size_t>(w)*h) return levels;
    while (w>1 || h>1) {
        const auto& src=levels.empty()?base:levels.back();
        const unsigned nw=std::max(1u,w/2), nh=std::max(1u,h/2);
        std::vector<std::uint32_t> next(static_cast<std::size_t>(nw)*nh);
        for(unsigned y=0;y<nh;++y)for(unsigned x=0;x<nw;++x) {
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
