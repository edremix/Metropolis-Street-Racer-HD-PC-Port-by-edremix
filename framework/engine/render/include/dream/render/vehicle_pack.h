#pragma once
#include "dream/render/texture_pack.h"
#include <utility>

namespace dream::render {
// A colour-independent identity for MSR's VQ paint textures. The native palette
// changes with the selected paint; the texel indices and UV layout do not.
std::uint64_t vehicle_paint_key(const TextureInfo&,const std::uint8_t*,std::size_t);
class VehiclePack {
public:
    bool open(const std::filesystem::path&,std::string* error=nullptr);
    bool active() const {return !static_.empty() || !painted_.empty();}
    std::size_t size() const {return static_.size()+painted_.size();}
    // Static replacements don't need the guest's decoded pixels, so let the
    // renderer resolve them before spending time decoding the original texture.
    const png::Image* find_static(const TextureInfo&,std::uint64_t hash,bool count_replacement=true);
    // Load HD vehicle PNGs into the bounded CPU cache before the guest starts.
    std::size_t preload(std::size_t max_bytes=std::size_t{128}<<20);
    std::vector<std::pair<std::uint64_t,const png::Image*>> static_images() const;
    const png::Image* loaded_static(std::uint64_t hash) const;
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
