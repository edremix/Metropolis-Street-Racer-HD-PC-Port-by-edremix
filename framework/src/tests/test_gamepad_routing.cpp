#include "dream/render/vk/window.h"
#include <SDL3/SDL.h>
#include <cstdio>
#include <stdexcept>
using dream::render::PadControl;
void check(bool b,const char* s){if(!b)throw std::runtime_error(s);}
int main(int argc, char** argv){try{
 SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS,"1");
 check(SDL_Init(SDL_INIT_VIDEO|SDL_INIT_GAMEPAD),"SDL init");
 SDL_VirtualJoystickDesc d{};SDL_INIT_INTERFACE(&d);d.type=SDL_JOYSTICK_TYPE_GAMEPAD;
 d.naxes=6;d.nbuttons=15;d.axis_mask=63;d.button_mask=32767;
 d.name="Idle first pad";auto idle=SDL_AttachVirtualJoystick(&d);
 d.name="Xbox test second pad";auto xbox=SDL_AttachVirtualJoystick(&d);
 check(idle&&xbox,"attach");
 const bool preferred=argc>1 && std::string(argv[1])=="--preferred";
 if(preferred){char guid[33]{};SDL_GUIDToString(SDL_GetGamepadGUIDForID(xbox),guid,sizeof guid);
#ifdef _WIN32
 _putenv_s("MSR_GAMEPAD_GUID",guid);
#endif
 }

 dream::render::vk::Window w;check(w.create("Gamepad regression",640,480,false),"window");w.poll();
 auto j=SDL_OpenJoystick(xbox);check(j,"open virtual joystick");
 if(preferred){SDL_SetJoystickVirtualAxis(j,0,32767);SDL_UpdateJoysticks();w.poll();
 check(w.pad_value(0,PadControl::StickRight)>0.9f,"preferred GUID must select player one before a button");
 SDL_SetJoystickVirtualAxis(j,0,0);SDL_UpdateJoysticks();w.poll();}

 check(SDL_SetJoystickVirtualButton(j,0,true),"press A");SDL_UpdateJoysticks();w.poll();
 check(w.pad_held(0,PadControl::A),"second controller must drive player 1");
 check(!w.pad_held(1,PadControl::A),"player 2 must not receive same A");
 SDL_SetJoystickVirtualButton(j,0,false);SDL_UpdateJoysticks();w.poll();
 auto first=SDL_OpenJoystick(idle);SDL_SetJoystickVirtualButton(first,1,true);SDL_UpdateJoysticks();w.poll();
 check(!w.pad_held(0,PadControl::B),"later input must preserve multiplayer order");
 d.name="Hotplug third pad";auto third=SDL_AttachVirtualJoystick(&d);w.poll();
 SDL_SetJoystickVirtualButton(j,0,true);SDL_UpdateJoysticks();w.poll();
 check(w.pad_held(0,PadControl::A),"hotplug must preserve selected controller");
 SDL_DetachVirtualJoystick(xbox);w.poll();
 SDL_SetJoystickVirtualButton(first,0,true);SDL_UpdateJoysticks();w.poll();
 check(w.pad_held(0,PadControl::A),"disconnect must allow remaining controller");
 w.destroy();SDL_DetachVirtualJoystick(idle);SDL_DetachVirtualJoystick(third);
 std::puts("PASS: second-pad selection, multiplayer stability, hotplug, disconnect");return 0;
 }catch(const std::exception& e){std::fprintf(stderr,"FAIL: %s (%s)\n",e.what(),SDL_GetError());return 1;}}
