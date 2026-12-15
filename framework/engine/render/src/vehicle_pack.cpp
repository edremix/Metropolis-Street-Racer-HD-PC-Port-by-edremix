#include "dream/render/vehicle_pack.h"
#include "dream/render/plate_hd.h"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <sstream>
#include <cstdio>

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
    for(const auto& [key,entry]:static_)warm(key,entry,false);
    for(const auto& [key,entry]:painted_)warm(key,entry,true);
    return count;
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
    for(unsigned y=0;y<scratch_.height;++y)for(unsigned x=0;x<scratch_.width;++x) {
        const auto& xs=x_samples[x];
        const auto& ys=y_samples[y];
        const unsigned x0=xs.lo,y0=ys.lo,x1=xs.hi,y1=ys.hi;
        const float fx=xs.blend,fy=ys.blend;
        const unsigned indices[4]={y0*t.width+x0,y0*t.width+x1,y1*t.width+x0,y1*t.width+x1};
        const float weights[4]={(1-fx)*(1-fy),fx*(1-fy),(1-fx)*fy,fx*fy};
        const auto n=y*scratch_.width+x;auto out=value->hd.pixels[n]&0xff000000u;
        for(unsigned channel=0;channel<3;++channel) {
            float original=0,current=0;
            for(unsigned k=0;k<4;++k) {
                original+=float((value->original.pixels[indices[k]]>>(channel*8))&255)*weights[k];
                current+=float((pixels[indices[k]]>>(channel*8))&255)*weights[k];
            }
            const float detail=float((value->hd.pixels[n]>>(channel*8))&255)-original;
            const float gain=std::clamp((current+8.f)/(original+8.f),0.f,2.f);
            const auto colour=unsigned(std::clamp(std::lround(current+detail*gain),0l,255l));
            out|=colour<<(channel*8);
        }
        scratch_.pixels[n]=out;
    }
    ++replaced;++recoloured;return &scratch_;
}
const png::Image* VehiclePack::find_static(const TextureInfo& t,std::uint64_t hash,bool count_replacement) {
    const auto it=static_.find(hash);
    if(it==static_.end() || it->second.w!=t.width || it->second.h!=t.height)return nullptr;
    auto* value=load(hash,it->second);
    if(!value)return nullptr;
    if(count_replacement)++replaced;
    return &value->hd;
}
}
