#include "dream/render/vehicle_pack.h"
#include "dream/render/plate_hd.h"
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <fstream>
#include <limits>
#include <sstream>
#include <cstdio>
#include <thread>

namespace dream::render {
std::uint64_t vehicle_paint_key(const TextureInfo& t,const std::uint8_t* v,std::size_t size) {
    if(!t.vq || t.indexed())return 0;
    auto input=texture_hash_input(t,v,size,nullptr);
    if(input.size()<2068)return 0;
    input.erase(input.begin()+20,input.begin()+2068);
    return xxh64(input.data(),input.size(),0x56454849434c4531ull);
}
bool VehiclePack::open(const std::filesystem::path& dir,std::string* error) {
    std::ifstream f(dir/"manifest.tsv");
    if(!f){if(error)*error="vehicle manifest not found";return false;}
    decltype(static_) stat,paint;
    std::string line;unsigned count=0;
    while(std::getline(f,line)) {
        if(line.empty())continue;
        std::istringstream row(line);char type;std::string id;Entry entry;
        if(!(row>>type>>id>>entry.w>>entry.h) || (type!='S'&&type!='D') || id.size()!=16 ||
           !std::all_of(id.begin(),id.end(),[](char c){return (c>='0'&&c<='9')||(c>='a'&&c<='f');}) ||
           !entry.w || !entry.h || entry.w>1024 || entry.h>1024 || ++count>8192) {
            if(error)*error="invalid vehicle manifest";return false;
        }
        entry.name=id;
        const auto key=std::stoull(id,nullptr,16);
        if(!(type=='D'?paint:stat).emplace(key,entry).second) {
            if(error)*error="duplicate vehicle identity";return false;
        }
    }
    if(stat.empty()&&paint.empty()){if(error)*error="empty vehicle manifest";return false;}
    std::ifstream version(dir/"format.txt");std::string format;std::getline(version,format);
    if(!format.empty() && format.back()=='\r')format.pop_back();
    if(!format.empty() && format!="MSR-VEHICLE-HD 2") {if(error)*error="unknown vehicle pack format";return false;}
    directory_=dir;static_=std::move(stat);painted_=std::move(paint);
    reference_free_=format=="MSR-VEHICLE-HD 2";
    loaded_.clear();bytes_=0;clock_=0;return true;
}
VehiclePack::Loaded* VehiclePack::load(std::uint64_t key,const Entry& e) {
    auto found=loaded_.find(key);
    if(found!=loaded_.end()){found->second.used=++clock_;return found->second.failed?nullptr:&found->second;}
    const bool paint=painted_.find(key)!=painted_.end();
    // Static materials retain only the 4x HD image; painted materials also keep
    // their native colour basis. Estimate the real cache cost to avoid needless
    // LRU eviction while the fleet pack is being warmed.
    const auto expected=std::size_t(e.w)*e.h*4*(paint?17:16);
    while(!loaded_.empty() && bytes_+expected>budget) {
        auto oldest=std::min_element(loaded_.begin(),loaded_.end(),[](const auto& a,const auto& b){return a.second.used<b.second.used;});
        bytes_-=(oldest->second.original.pixels.size()+oldest->second.hd.pixels.size())*4;
        loaded_.erase(oldest);
    }
    auto& value=loaded_[key];value.used=++clock_;
    bool ok=expected<=budget && png::read_file(directory_/"hd"/(e.name+".png"),value.hd) &&
        value.hd.width==e.w*4 && value.hd.height==e.h*4;
    // Static materials never need a native reference. Paint variants in format 2
    // derive their low-frequency colour basis from the HD art itself, in memory.
    // Nothing extracted from the disc is required or reconstructed as a package file.
    if(ok && paint && reference_free_) {
        value.original.width=e.w;value.original.height=e.h;
        value.original.pixels.resize(std::size_t(e.w)*e.h);
        for(unsigned y=0;y<e.h;++y)for(unsigned x=0;x<e.w;++x) {
            unsigned channels[4]{};
            // The whole footprint is more faithful than centre-only sampling on
            // the restored fleet's high-contrast edges (see the palette audit).
            for(unsigned dy=0;dy<4;++dy)for(unsigned dx=0;dx<4;++dx) {
                const auto p=value.hd.pixels[(y*4+dy)*value.hd.width+x*4+dx];
                for(unsigned c=0;c<4;++c)channels[c]+=(p>>(c*8))&255;
            }
            std::uint32_t p=0;for(unsigned c=0;c<4;++c)p|=((channels[c]+8)/16)<<(c*8);
            value.original.pixels[y*e.w+x]=p;
        }
    } else if(ok && paint) {
        ok=png::read_file(directory_/"originals"/(e.name+".png"),value.original) && value.original.width==e.w && value.original.height==e.h;
    }
    if(!ok) {value.failed=true;value.original={};value.hd={};++failed;return nullptr;}
    bytes_+=(value.original.pixels.size()+value.hd.pixels.size())*4;
    return &value;
}
std::size_t VehiclePack::preload(std::size_t max_bytes) {
    const auto limit=std::min(max_bytes,budget);
    std::size_t count=0;
    auto warm=[&](std::uint64_t key,const Entry& entry,bool paint) {
        if(loaded_.count(key))return;
        const auto expected=std::size_t(entry.w)*entry.h*4*(paint?17:16);
        if(expected>limit || bytes_>limit-expected)return;
        if(load(key,entry))++count;
    };
    // Cars are selected before their body textures are first drawn. Prioritise
    // palette-dependent body artwork so the bounded warm-up prevents those menu
    // hitches; static trim, glass and badges can be loaded on demand afterwards.
    for(const auto& [key,entry]:painted_)warm(key,entry,true);
    for(const auto& [key,entry]:static_)warm(key,entry,false);
    return count;
}
bool VehiclePack::preload_async(std::size_t max_bytes) {
    if (!active() || async_preload_)
        return false;
    auto state = std::make_shared<AsyncPreloadState>();
    const auto directory = directory_;
    const auto cache_budget = budget;
    const auto limit = std::min(max_bytes, cache_budget);
    try {
        std::thread([state, directory, cache_budget, limit] {
            try {
                auto staged = std::make_unique<VehiclePack>();
                std::string error;
                if (staged->open(directory, &error)) {
                    staged->budget = cache_budget;
                    const auto start = std::chrono::steady_clock::now();
                    const auto count = staged->preload(limit);
                    const auto elapsed = std::chrono::duration<double, std::milli>(
                        std::chrono::steady_clock::now() - start).count();
                    std::lock_guard lock(state->mutex);
                    state->staged = std::move(staged);
                    state->count = count;
                    state->milliseconds = elapsed;
                }
            } catch (...) {
                // A failed background warm-up must leave the synchronous cache path usable.
            }
            std::lock_guard lock(state->mutex);
            state->done = true;
        }).detach();
    } catch (...) {
        return false;
    }
    async_preload_ = std::move(state);
    return true;
}
void VehiclePack::publish_async_preload() {
    if (!async_preload_)
        return;
    std::unique_ptr<VehiclePack> staged;
    {
        std::lock_guard lock(async_preload_->mutex);
        if (!async_preload_->done)
            return;
        staged = std::move(async_preload_->staged);
        async_preloaded_ = async_preload_->count;
        async_preload_ms_ = async_preload_->milliseconds;
    }
    async_preload_.reset();
    if (!staged)
        return;

    // Merge on the render thread, where returned image pointers cannot be in use
    // concurrently. Existing demand-loaded entries win; staged entries fill the
    // remaining cache budget and can be evicted normally afterwards.
    for (auto it = staged->loaded_.begin(); it != staged->loaded_.end();) {
        auto node = staged->loaded_.extract(it++);
        if (loaded_.find(node.key()) != loaded_.end())
            continue;
        const auto cost = (node.mapped().original.pixels.size() +
                           node.mapped().hd.pixels.size()) * sizeof(std::uint32_t);
        while (!loaded_.empty() && bytes_ + cost > budget) {
            auto oldest = std::min_element(loaded_.begin(), loaded_.end(),
                [](const auto& a, const auto& b) { return a.second.used < b.second.used; });
            bytes_ -= (oldest->second.original.pixels.size() +
                       oldest->second.hd.pixels.size()) * sizeof(std::uint32_t);
            loaded_.erase(oldest);
        }
        if (cost > budget)
            continue;
        node.mapped().used = ++clock_;
        bytes_ += cost;
        loaded_.insert(std::move(node));
    }
    failed += staged->failed;
}
std::vector<std::pair<std::uint64_t,const png::Image*>> VehiclePack::static_images() const {
    std::vector<std::pair<std::uint64_t,const png::Image*>> images;
    images.reserve(static_.size());
    for(const auto& [key,entry]:static_) {
        const auto it=loaded_.find(key);
        if(it!=loaded_.end() && !it->second.failed && !it->second.hd.pixels.empty())
            images.emplace_back(key,&it->second.hd);
    }
    return images;
}
const png::Image* VehiclePack::loaded_static(std::uint64_t hash) const {
    const auto it=loaded_.find(hash);
    if(it==loaded_.end() || it->second.failed || it->second.hd.pixels.empty())return nullptr;
    return &it->second.hd;
}
const png::Image* VehiclePack::find(const TextureInfo& t,std::uint64_t hash,
        const std::uint8_t* v,std::size_t size,const std::vector<std::uint32_t>& pixels) {
    publish_async_preload();
    if(!active())return nullptr;
    auto it=static_.find(hash);bool paint=false;std::uint64_t key=hash;const Entry* entry=nullptr;
    if(it!=static_.end())entry=&it->second;
    else if(t.vq) {
        key=vehicle_paint_key(t,v,size);auto p=painted_.find(key);
        if(p!=painted_.end()){entry=&p->second;paint=true;}
    }
    if(!entry) {
        if(!t.vq && !t.indexed() && !t.mipmapped && t.format==PixelFormat::Rgb565 && make_hd_plate(pixels,t.width,t.height,scratch_)) {
            ++replaced;++plates;return &scratch_;
        }
        return nullptr;
    }
    if(entry->w!=t.width || entry->h!=t.height)return nullptr;
    auto* value=load(key,*entry);if(!value)return nullptr;
    if(!paint){++replaced;return &value->hd;}
    if(pixels.size()!=std::size_t(t.width)*t.height)return nullptr;
    scratch_.width=value->hd.width;scratch_.height=value->hd.height;
    scratch_.pixels.resize(value->hd.pixels.size());
    struct AxisSample {unsigned lo,hi;float blend;};
    std::vector<AxisSample> x_samples(scratch_.width),y_samples(scratch_.height);
    for(unsigned x=0;x<scratch_.width;++x) {
        const float s=std::clamp((x+.5f)/4.f-.5f,0.f,float(t.width-1));
        const unsigned lo=unsigned(s);
        x_samples[x]={lo,std::min(lo+1,t.width-1),s-lo};
    }
    for(unsigned y=0;y<scratch_.height;++y) {
        const float s=std::clamp((y+.5f)/4.f-.5f,0.f,float(t.height-1));
        const unsigned lo=unsigned(s);
        y_samples[y]={lo,std::min(lo+1,t.height-1),s-lo};
    }
    // Carry the native palette into the HD image. Interpolate the difference from
    // the reference palette, rather than tinting windows, badges or lights globally.
    // Horizontal samples are shared by all output rows that touch the same source row;
    // computing the full 2D bilinear footprint again for every 4x output pixel did
    // redundant work on the render thread while selecting or first seeing a car.
    using HorizontalSample = std::array<float, 6>; // reference RGB, current RGB
    std::array<std::vector<HorizontalSample>, 2> horizontal_rows;
    std::array<unsigned, 2> cached_source_rows{std::numeric_limits<unsigned>::max(),
                                                std::numeric_limits<unsigned>::max()};
    const auto recolour_start = std::chrono::steady_clock::now();
    for (unsigned y = 0; y < scratch_.height; ++y) {
        const auto& ys = y_samples[y];
        const auto ensure_horizontal_row = [&](unsigned source_y, unsigned protected_slot) {
            for (unsigned slot = 0; slot < cached_source_rows.size(); ++slot)
                if (cached_source_rows[slot] == source_y)
                    return slot;

            const unsigned slot = protected_slot < cached_source_rows.size()
                                     ? 1u - protected_slot
                                     : 0u;
            auto& row = horizontal_rows[slot];
            row.resize(scratch_.width);
            const auto source_row = std::size_t(source_y) * t.width;
            for (unsigned x = 0; x < scratch_.width; ++x) {
                const auto& xs = x_samples[x];
                const auto p0 = source_row + xs.lo;
                const auto p1 = source_row + xs.hi;
                const float f = xs.blend;
                const auto original0 = value->original.pixels[p0];
                const auto original1 = value->original.pixels[p1];
                const auto current0 = pixels[p0];
                const auto current1 = pixels[p1];
                for (unsigned channel = 0; channel < 3; ++channel) {
                    const unsigned shift = channel * 8;
                    const float original_a = float((original0 >> shift) & 255);
                    const float original_b = float((original1 >> shift) & 255);
                    const float current_a = float((current0 >> shift) & 255);
                    const float current_b = float((current1 >> shift) & 255);
                    row[x][channel] = original_a * (1.f - f) + original_b * f;
                    row[x][channel + 3] = current_a * (1.f - f) + current_b * f;
                }
            }
            cached_source_rows[slot] = source_y;
            return slot;
        };

        const unsigned low_slot = ensure_horizontal_row(ys.lo, 2);
        const unsigned high_slot = ys.hi == ys.lo
                                       ? low_slot
                                       : ensure_horizontal_row(ys.hi, low_slot);
        const auto& low = horizontal_rows[low_slot];
        const auto& high = horizontal_rows[high_slot];
        const float fy = ys.blend;
        for (unsigned x = 0; x < scratch_.width; ++x) {
            const auto n = std::size_t(y) * scratch_.width + x;
            auto out = value->hd.pixels[n] & 0xff000000u;
            for (unsigned channel = 0; channel < 3; ++channel) {
                const float original = low[x][channel] * (1.f - fy) + high[x][channel] * fy;
                const float current = low[x][channel + 3] * (1.f - fy) +
                                      high[x][channel + 3] * fy;
                const float detail = float((value->hd.pixels[n] >> (channel * 8)) & 255) - original;
                const float gain = std::clamp((current + 8.f) / (original + 8.f), 0.f, 2.f);
                const auto colour = unsigned(std::clamp(std::lround(current + detail * gain), 0l, 255l));
                out |= colour << (channel * 8);
            }
            scratch_.pixels[n] = out;
        }
    }
    recolour_ns += static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(
                                                   std::chrono::steady_clock::now() - recolour_start)
                                                   .count());
    ++replaced;++recoloured;return &scratch_;
}
const png::Image* VehiclePack::find_static(const TextureInfo& t,std::uint64_t hash,bool count_replacement) {
    publish_async_preload();
    const auto it=static_.find(hash);
    if(it==static_.end() || it->second.w!=t.width || it->second.h!=t.height)return nullptr;
    auto* value=load(hash,it->second);
    if(!value)return nullptr;
    if(count_replacement)++replaced;
    return &value->hd;
}
}
