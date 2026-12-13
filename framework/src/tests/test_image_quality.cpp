#include "dream/render/mip_chain.h"
#include "dream/render/vk/present.h"
#include "dream/render/vk/window.h"
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <stdexcept>
#include <vector>

using namespace dream::render;
void check(bool value,const char* message) { if(!value)throw std::runtime_error(message); }

int main(int argc,char** argv) try {
    check(make_mip_chain({0,0xffffffff,0xffffffff,0},2,2)[0][0]==0x80808080,"legacy path changed");
    check(make_mip_chain({0,0xffffffff,0xffffffff,0},2,2,true)[0][0]==0x80ffffff,"transparent edges contaminated RGB");
    auto odd=make_mip_chain({0xff000000,0xff000000,0xff000000,0xff000000,0xffffffff},5,1,true);
    check(odd.size()==2 && (odd.back()[0]&255)==51,"odd final column lost");
    auto tall=make_mip_chain({0xff000000,0xff000000,0xff000000,0xff000000,0xffffffff},1,5,true);
    check(tall.back()[0]==odd.back()[0],"odd final row lost");
    auto transparent=make_mip_chain({0x00ff0000,0x0000ffff},2,1,true);
    check(transparent[0][0]==0,"transparent garbage survived");
    check(make_mip_chain({},0,1,true).empty(),"invalid dimensions accepted");
    auto constant=make_mip_chain(std::vector<std::uint32_t>(35,0x7f123456),7,5,true);
    for(const auto& l:constant)for(auto p:l)check(p==0x7f123456,"constant colour changed");
    std::puts("PASS: alpha-aware and exact NPOT mip filtering; legacy remains unchanged");
    if(argc<2)return 0;
    const std::filesystem::path dir=argv[1];std::filesystem::create_directories(dir);
    vk::Window window;
    window.set_present_mode(vk::Window::PresentMode::Immediate);
    check(window.create("MSR image-quality validation",256,256,true),window.error().c_str());
    auto render=[&](const char* name,int fixture,bool aa,float sharp,bool overlay=false,unsigned scale=1) {
        vk::present_options().post_aa=aa;vk::present_options().sharpening=sharp;
        vk::Presenter presenter;presenter.overlay_layer=overlay;
        check(presenter.create(window.context(),window.render_pass()),presenter.error().c_str());
        const auto size=window.extent();const unsigned sw=size.width*scale,sh=size.height*scale;
        std::vector<std::uint32_t> source(sw*sh);
        for(unsigned y=0;y<sh;++y)for(unsigned x=0;x<sw;++x) {
            unsigned c=fixture==0?96:fixture==1?(float(x)>0.37f*y+45.f*scale?255:0):unsigned(128+24*std::sin(float(x)*0.9f));
            source[y*sw+x]=0xff000000u|c|(c<<8)|(c<<16);
        }
        for(int frame=0;frame<3;++frame) {
            window.poll();std::uint32_t index;VkCommandBuffer cmd;
            check(window.begin_frame(index,cmd),"begin frame failed");
            if(frame==0)check(presenter.upload(cmd,source.data(),sw,sh),"upload failed");
            VkClearValue clears[2]{};clears[0].color={{0,0,0,1}};
            VkRenderPassBeginInfo rp{VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO};
            rp.renderPass=window.render_pass();rp.framebuffer=window.framebuffer(index);rp.renderArea.extent=size;rp.clearValueCount=2;rp.pClearValues=clears;
            vkCmdBeginRenderPass(cmd,&rp,VK_SUBPASS_CONTENTS_INLINE);
            VkViewport vp{0,0,float(size.width),float(size.height),0,1};VkRect2D sc{{0,0},size};
            vkCmdSetViewport(cmd,0,1,&vp);vkCmdSetScissor(cmd,0,1,&sc);
            check(presenter.draw(cmd,size),"present draw failed");
            vkCmdEndRenderPass(cmd);check(window.end_frame(index),"present failed");
        }
        std::vector<std::uint8_t> rgb;std::uint32_t w,h;
        check(window.read_pixels(rgb,w,h),"GPU readback failed");
        FILE* file=std::fopen((dir/(std::string(name)+".ppm")).string().c_str(),"wb");check(file,"cannot write fixture");
        std::fprintf(file,"P6\n%u %u\n255\n",w,h);std::fwrite(rgb.data(),1,rgb.size(),file);std::fclose(file);
        return rgb;
    };
    check(render("constant-off",0,false,0)==render("constant-on",0,true,0.3f),"post effects altered flat colour");
    auto off=render("edge-off",1,false,0),on=render("edge-on",1,true,0);
    auto fractional=[](const auto& a){unsigned n=0;for(auto p:a)n+=p>0 && p<255;return n;};
    check(fractional(on)>fractional(off)+30,"edge smoothing did not create antialiased edge pixels");
    check(render("overlay-off",1,false,0,true)==render("overlay-on",1,true,0.3f,true),"HUD overlay changed");
    check(render("ssaa-off",1,false,0,false,2)==render("ssaa-on",1,true,0,false,2),"edge AA undid supersampling");
    off=render("detail-off",2,false,0);on=render("detail-on",2,false,0.3f);
    auto energy=[](const auto& a){double avg=0,variance=0;for(auto p:a)avg+=p;avg/=a.size();for(auto p:a)variance+=(p-avg)*(p-avg);return variance;};
    check(energy(on)>energy(off),"sharpening did not restore local contrast");
    std::puts("PASS: actual Vulkan flat-colour invariance, diagonal edge AA, HUD bypass and sharpening");
    return 0;
} catch(const std::exception& e) {std::fprintf(stderr,"FAIL: %s\n",e.what());return 1;}
