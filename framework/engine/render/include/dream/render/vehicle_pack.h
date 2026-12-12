#pragma once
#include "dream/render/texture_pack.h"

namespace dream::render {
// A colour-independent identity for MSR's VQ paint textures. The native palette
// changes with the selected paint; the texel indices and UV layout do not.
std::uint64_t vehicle_paint_key(const TextureInfo&,const std::uint8_t*,std::size_t);
class VehiclePack {
public:
    bool open(const std::filesystem::path&,std::string* error=nullptr);
    bool active() const {return !static_.empty() || !painted_.empty();}
    std::size_t size() const {return static_.size()+painted_.size();}
    const png::Image* find(const TextureInfo&,std::uint64_t,const std::uint8_t*,std::size_t,
                           const std::vector<std::uint32_t>&);
    std::uint64_t replaced=0,recoloured=0,failed=0,plates=0;
    std::size_t cache_bytes() const {return bytes_;}
    std::size_t budget=std::size_t{128}<<20;
private:
    struct Entry {std::uint32_t w=0,h=0;std::string name;};
    struct Loaded {png::Image original,hd;std::uint64_t used=0;bool failed=false;};
    std::filesystem::path directory_;
    std::unordered_map<std::uint64_t,Entry> static_,painted_;
    std::unordered_map<std::uint64_t,Loaded> loaded_;
    png::Image scratch_;
    std::size_t bytes_=0;
    std::uint64_t clock_=0;
    bool reference_free_=false;
    Loaded* load(std::uint64_t,const Entry&);
};
}
