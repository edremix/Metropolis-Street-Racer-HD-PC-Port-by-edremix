#include "dreamcomp/settings.h"
#include "dream/render/input.h"
#include "dream/render/vehicle_pack.h"
#include "dream/render/input_menu.h"
#include <fstream>
#include <iostream>
#include <sstream>
#include <iomanip>
#include <cstdlib>
#include <stdexcept>
#include <cmath>
using namespace dream::render;
void env(const char* key,const std::string& value) {
#ifdef _WIN32
 _putenv_s(key,value.c_str());
#else
 setenv(key,value.c_str(),1);
#endif
}
void check(bool value,const char* message){if(!value)throw std::runtime_error(message);std::cout<<"PASS: "<<message<<'\n';}
int main(int argc,char** argv) try {
 if(argc==4 && std::string(argv[1])=="--audit") {
    const std::filesystem::path source=argv[2],scratch=argv[3];
    check(!std::filesystem::exists(scratch),"fresh paint comparison folder");std::filesystem::create_directories(scratch/"hd");
    std::ifstream manifest(source/"manifest.tsv");std::string line;
    unsigned tested=0;double error=0;std::uint64_t channels=0;unsigned max_error=0;
    std::ofstream details(scratch/"fidelity.csv");details<<"identity,width,height,mae,max_error\n";
    while(std::getline(manifest,line)) {
        std::istringstream row(line);char type;std::string name;unsigned w,h;row>>type>>name>>w>>h;if(type!='D')continue;
        png::Image original,hd;
        if(!png::read_file(source/"originals"/(name+".png"),original)||!png::read_file(source/"hd"/(name+".png"),hd))throw std::runtime_error("invalid comparison input");
        TextureInfo t;t.width=w;t.height=h;t.vq=true;
        std::vector<std::uint8_t> bytes(std::size_t(w)*h+4096,0);
        const auto key=vehicle_paint_key(t,bytes.data(),bytes.size());std::ostringstream alias;alias<<std::hex<<std::setfill('0')<<std::setw(16)<<key;
        std::filesystem::copy_file(source/"hd"/(name+".png"),scratch/"hd"/(alias.str()+".png"),std::filesystem::copy_options::overwrite_existing);
        {std::ofstream f(scratch/"manifest.tsv");f<<"D "<<alias.str()<<' '<<w<<' '<<h<<'\n';}
        {std::ofstream f(scratch/"format.txt");f<<"MSR-VEHICLE-HD 2\n";}
        VehiclePack pack;if(!pack.open(scratch))throw std::runtime_error("comparison manifest rejected");
        const auto* actual=pack.find(t,0,bytes.data(),bytes.size(),original.pixels);
        if(!actual || actual->pixels.size()!=hd.pixels.size())throw std::runtime_error("reference-free comparison failed");
        double local=0;unsigned peak=0;
        for(std::size_t i=0;i<hd.pixels.size();++i)for(unsigned c=0;c<3;++c) {
            const auto delta=std::abs(int((actual->pixels[i]>>(c*8))&255)-int((hd.pixels[i]>>(c*8))&255));
            error+=double(delta)*delta;local+=delta;peak=std::max(peak,unsigned(delta));++channels;
        }
        max_error=std::max(max_error,peak);details<<name<<','<<w<<','<<h<<','<<local/(hd.pixels.size()*3)<<','<<peak<<'\n';++tested;
    }
    std::cout<<"Paint comparison: "<<tested<<" identities, PSNR "<<10*std::log10(255.0*255.0/(error/channels))<<" dB, max channel difference "<<max_error<<"\n";
    check(tested==271,"all dynamic vehicle identities compared without packaged original files");
    return 0;
 }
 if(argc!=2)throw std::runtime_error("fresh test directory required");
 const auto root=std::filesystem::absolute(argv[1]);
 check(!std::filesystem::exists(root),"fresh isolated test root");std::filesystem::create_directories(root);
 env("RECOMPLAUNCHER_DATA","");env("DREAMCOMP_PORTABLE_DATA",(root/"portable").string());
 check(dreamcomp::default_config_dir("msr")==root/"portable","standalone portable settings root");
 env("RECOMPLAUNCHER_DATA",(root/"managed").string());
 check(dreamcomp::default_config_dir("msr")==root/"managed","launcher root takes precedence over portable marker");
 env("RECOMPLAUNCHER_DATA","");env("DREAMCOMP_PORTABLE_DATA","");
 dreamcomp::Settings settings;settings.load(root/"settings.ini");settings.set("fps","60");settings.set("volume","45");settings.set("custom_setting","retained");
 check(settings.save(),"annotated settings saved");dreamcomp::Settings reloaded;reloaded.load(root/"settings.ini");
 check(reloaded.get("volume")=="45" && reloaded.get("custom_setting")=="retained","comments preserve known and custom values");
 std::ifstream in(root/"settings.ini");std::string text((std::istreambuf_iterator<char>(in)),{});
 check(text.find("30 native FPS")!=std::string::npos && text.find("Custom setting preserved")!=std::string::npos,"built-in and custom settings have explanations");
 const auto binding=Binding{BindSource::Button,"a",1};const auto serialized=binding.text();
 env("RECOMPLAUNCHER_PAD","playstation");check(binding.label()=="CROSS","PlayStation positional south label");
 env("RECOMPLAUNCHER_PAD","switch");check(binding.label()=="B" && controller_button_label("b")=="A","Switch positional labels without remapping");
 env("RECOMPLAUNCHER_PAD","xbox");check(binding.label()=="A" && binding.text()==serialized,"Xbox labels keep binding serialization unchanged");
 env("RECOMPLAUNCHER_PAD","unknown");set_detected_controller_style(ControllerPromptStyle::PlayStation);check(binding.label()=="CROSS","unknown launcher value falls back to detected pad");
 env("RECOMPLAUNCHER_PAD","");set_detected_controller_style(ControllerPromptStyle::Xbox);
 std::vector<std::uint32_t> menu_image(1280*960);
 for(const char* family : {"xbox","playstation","switch"}) {
     env("RECOMPLAUNCHER_PAD",family);InputMenu menu;menu.open(Bindings::defaults());menu.move(-3);menu.adjust(1,2);
     menu.draw(menu_image.data(),1280,1280,960,{"KEYBOARD",std::string(family)+" GAMEPAD"});
     check(png::write_file(root/(std::string("controller-")+family+".png"),menu_image.data(),1280,960),"controller screen fixture rendered");
 }
 env("RECOMPLAUNCHER_PAD","");
 const auto dir=root/"cars";std::filesystem::create_directories(dir/"hd");
 TextureInfo texture;texture.width=8;texture.height=8;texture.vq=true;
 std::vector<std::uint8_t> vram(4096,0);auto key=vehicle_paint_key(texture,vram.data(),vram.size());
 std::ostringstream id;id<<std::hex<<std::setfill('0')<<std::setw(16)<<key;
 std::vector<std::uint32_t> hd(32*32,0xff204080u),native(64,0xff20c020u);
 check(png::write_file(dir/"hd"/(id.str()+".png"),hd.data(),32,32),"synthetic HD paint fixture written");
 {std::ofstream f(dir/"manifest.tsv");f<<"D "<<id.str()<<" 8 8\nS 0000000000000007 8 8\n";}
 check(png::write_file(dir/"hd/0000000000000007.png",hd.data(),32,32),"static material fixture written");
 {std::ofstream f(dir/"format.txt");f<<"MSR-VEHICLE-HD 2\n";}
 VehiclePack cars;check(cars.open(dir),"reference-free manifest opens");
 const auto* painted=cars.find(texture,0,vram.data(),vram.size(),native);
 check(painted && painted->pixels.front()==native.front() && cars.recoloured==1,"native green paint survives red HD art without reference files");
 const auto* stat=cars.find(texture,7,vram.data(),vram.size(),native);
 check(stat && stat->pixels==hd,"static HD material needs no original reference");
 check(!std::filesystem::exists(dir/"originals"),"no reference image was written or required");
 {std::ofstream f(dir/"format.txt");f<<"unsupported\n";}
 VehiclePack invalid;check(!invalid.open(dir),"unknown material format rejected");
 std::filesystem::remove(dir/"format.txt");VehiclePack legacy;check(legacy.open(dir),"legacy manifest remains accepted");
 check(!legacy.find(texture,0,vram.data(),vram.size(),native),"legacy paint still refuses a missing declared reference");
 return 0;
}catch(const std::exception& e){std::cerr<<"FAIL: "<<e.what()<<'\n';return 1;}
