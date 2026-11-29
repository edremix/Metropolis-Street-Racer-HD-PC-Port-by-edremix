#include "dream/render/plate_hd.h"
#include <algorithm>
#include <array>
#include <cmath>
namespace dream::render {
bool make_hd_plate(const std::vector<std::uint32_t>& px,unsigned w,unsigned h,png::Image& out) {
    if(w!=64 || h!=16 || px.size()!=w*h)return false;
    auto channel=[](unsigned p,unsigned n){return float((p>>(n*8))&255);};
    unsigned bright=0,white=0,yellow=0,ink=0;std::array<bool,1024> mask{};
    for(unsigned y=2;y<14;++y)for(unsigned x=3;x<61;++x) {
        const auto p=px[y*w+x];float r=channel(p,0),g=channel(p,1),b=channel(p,2);
        if(r>145 && g>130) {++bright;if(b>130)++white;else if(b<100)++yellow;}
        const float luma=.213f*r+.715f*g+.072f*b;
        if(luma<85) {mask[y*w+x]=true;++ink;}
    }
    // White/yellow neutral plate, dark lettering in the central band. Other small
    // vehicle/road textures retain their normal decoder and sampler.
    if(bright<350 || ink<12 || ink>330 || std::max(white,yellow)<bright*9/10)return false;
    const bool rear=yellow>white;
    if(rear) {
        // Native yellow render targets contain dark border/screw pixels and a
        // smeared row below the ten-pixel text band. Never enlarge these as ink.
        for(unsigned y=0;y<h;++y)for(unsigned x=0;x<w;++x)
            if(y<3 || y>12)mask[y*w+x]=false;
        std::array<bool,1024> visited{};
        for(unsigned seed=0;seed<mask.size();++seed) {
            if(!mask[seed] || visited[seed])continue;
            std::array<unsigned,1024> component{};unsigned count=1;
            component[0]=seed;visited[seed]=true;
            for(unsigned head=0;head<count;++head) {
                const int x=component[head]%w,y=component[head]/w;
                for(int dy=-1;dy<=1;++dy)for(int dx=-1;dx<=1;++dx) {
                    const int nx=x+dx,ny=y+dy;
                    if(nx<0 || nx>=int(w) || ny<0 || ny>=int(h))continue;
                    const unsigned n=ny*w+nx;
                    if(mask[n] && !visited[n]) {visited[n]=true;component[count++]=n;}
                }
            }
            if(count<4)for(unsigned i=0;i<count;++i)mask[component[i]]=false;
        }
    }
    std::array<float,1024> distance{};
    for(unsigned y=0;y<h;++y)for(unsigned x=0;x<w;++x) {
        float nearest=4096;
        for(unsigned v=0;v<h;++v)for(unsigned u=0;u<w;++u)
            if(mask[y*w+x]!=mask[v*w+u]) {
                const float dx=float(x)-u,dy=float(y)-v;nearest=std::min(nearest,dx*dx+dy*dy);
            }
        distance[y*w+x]=(std::sqrt(nearest)-.5f)*(mask[y*w+x]?1.f:-1.f);
    }
    constexpr unsigned scale=8;
    out.width=w*scale;out.height=h*scale;out.pixels.resize(out.width*out.height);
    for(unsigned y=0;y<out.height;++y)for(unsigned x=0;x<out.width;++x) {
        const float nx=(x+.5f)/scale,ny=(y+.5f)/scale;
        const float sx=std::clamp(nx-.5f,0.f,float(w-1)),sy=std::clamp(ny-.5f,0.f,float(h-1));
        const unsigned x0=unsigned(sx),y0=unsigned(sy),x1=std::min(x0+1,w-1),y1=std::min(y0+1,h-1);
        const float fx=sx-x0,fy=sy-y0;
        const float sd=(1-fy)*((1-fx)*distance[y0*w+x0]+fx*distance[y0*w+x1])+fy*((1-fx)*distance[y1*w+x0]+fx*distance[y1*w+x1]);
        const float coverage=std::clamp(sd*scale+.5f,0.f,1.f);
        const float bevel=std::min({nx,ny,w-nx,h-ny});
        const float shade=std::clamp(bevel/.65f,0.f,1.f);
        const float light=1.f-.045f*std::cos(ny*3.14159265f/h);
        float r=(rear?249.f:240.f)*light,g=(rear?205.f:241.f)*light,b=(rear?28.f:238.f)*light;
        const float edge=std::clamp((bevel-.30f)*scale,0.f,1.f);
        r=(35.f+95.f*shade)*(1-edge)+r*edge;
        g=(36.f+96.f*shade)*(1-edge)+g*edge;
        b=(34.f+94.f*shade)*(1-edge)+b*edge;
        for(float centre:{2.f,62.f}) {
            const float dx=nx-centre,dy=ny-8.f;
            const float screw=std::clamp((.42f-std::sqrt(dx*dx+dy*dy))*scale+.5f,0.f,1.f);
            const float metal=std::abs(dy)<.075f?45.f:145.f;
            r=r*(1-screw)+metal*screw;g=g*(1-screw)+metal*screw;b=b*(1-screw)+metal*screw;
        }
        r=r*(1-coverage)+13.f*coverage;g=g*(1-coverage)+15.f*coverage;b=b*(1-coverage)+16.f*coverage;
        out.pixels[y*out.width+x]=unsigned(std::clamp(std::lround(r),0l,255l))|
            unsigned(std::clamp(std::lround(g),0l,255l))<<8|unsigned(std::clamp(std::lround(b),0l,255l))<<16|0xff000000u;
    }
    return true;
}
}
