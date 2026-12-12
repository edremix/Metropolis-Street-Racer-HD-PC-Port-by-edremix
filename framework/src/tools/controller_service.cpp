// Short-lived SDL controller bridge for the Windows setup UI. No ROM or game state.
#include <SDL3/SDL.h>
#include <atomic>
#include <iostream>
#include <map>
#include <string>
#include <thread>
#include <algorithm>

static std::string quoted(const char* text) {
    std::string s="\"";
    if(text) for(unsigned char c : std::string(text)) {
        if(c=='"' || c=='\\') {s+='\\';s+=c;}
        else if(c<32) s+=' ';
        else s+=c;
    }
    return s+'"';
}
int main() {
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS,"1");
    if(!SDL_Init(SDL_INIT_VIDEO|SDL_INIT_GAMEPAD)) return 1;
    std::atomic<bool> stop=false;
    // EOF also exits when the launcher closes unexpectedly.
    std::thread commands([&]{std::string line;while(std::getline(std::cin,line)) {
        if(line=="quit")break;
    } stop=true;});
    std::map<SDL_JoystickID,SDL_Gamepad*> pads;
    while(!stop) {
        SDL_PumpEvents();SDL_UpdateGamepads();
        int count=0;auto* ids=SDL_GetGamepads(&count);
        for(auto it=pads.begin();it!=pads.end();) {
            if(!ids || std::find(ids,ids+count,it->first)==ids+count) {
                SDL_CloseGamepad(it->second);it=pads.erase(it);
            } else ++it;
        }
        for(int i=0;i<count;i++)if(!pads.count(ids[i])) {
            if(auto* g=SDL_OpenGamepad(ids[i]))pads.emplace(ids[i],g);
        }
        SDL_free(ids);
        std::cout<<"{\"devices\":[";
        bool first=true;
        for(auto [id,g]:pads) {
            if(!first)std::cout<<',';first=false;
            char guid[33]{};SDL_GUIDToString(SDL_GetGamepadGUIDForID(id),guid,sizeof guid);
            std::cout<<"{\"Id\":"<<id<<",\"Name\":"<<quoted(SDL_GetGamepadName(g))
                <<",\"Guid\":"<<quoted(guid)<<",\"Type\":"<<static_cast<int>(SDL_GetGamepadType(g))
                <<",\"Buttons\":[";
            bool comma=false;
            for(int i=0;i<15;i++)if(SDL_GetGamepadButton(g,static_cast<SDL_GamepadButton>(i))) {
                if(comma)std::cout<<',';comma=true;std::cout<<i;
            }
            std::cout<<"],\"Axes\":[";
            for(int i=0;i<6;i++) {if(i)std::cout<<',';std::cout<<SDL_GetGamepadAxis(g,static_cast<SDL_GamepadAxis>(i));}
            std::cout<<"]}";
        }
        std::cout<<"]}"<<std::endl;
        SDL_Delay(50);
    }
    for(auto [id,g]:pads)SDL_CloseGamepad(g);
    commands.join();SDL_Quit();return 0;
}
