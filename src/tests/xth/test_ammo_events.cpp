#include <cassert>
#include <cstdio>
#include <cmath>
#include <cstdint>
const uint64_t MS=1000000;
enum {F_NONE,F_AMMO_GESTURE,SDL_EVENT_FINGER_MOTION,SDL_EVENT_FINGER_UP,SDL_EVENT_FINGER_CANCELED};
enum{BTN_X=2};
#define B(b) (1ull<<(b))
struct Rect{float x0,y0,x1,y1;bool in(float x,float y)const{return x>=x0&&x<=x1&&y>=y0&&y<=y1;}};
struct AmmoGeom{Rect row;};
struct Finger{int kind;float x,y,x0,y0,swipe_y;bool moved,done,bar_open;uint64_t t0;bool shortcut_pick=false;};
struct State{float h;int wheel_binding=-1;bool wheel_cat=false;};struct Zones{};struct Event{int type;};
bool enabled=true,g_visible=true,overlay=false;int swipes=0,cancels=0;uint64_t sent=0;
uint16_t selected=0,bound=0;
uint16_t weapon_selected_ammo(){return selected;}
void bind_wheel(State &s,uint16_t id){bound=id;s.wheel_binding=-1;}
bool ammo_enabled(const State&){return enabled;}
bool overlay_menu_open(){return overlay;}
void cancel_item_gestures(State&){cancels++;}
void item_swipe(State&,Finger&,uint64_t){swipes++;}
AmmoGeom ammo_geom(const State&,const Zones&){return {{100,100,200,200}};}
void pulse(State&,uint64_t b,uint64_t n){assert(n==80*MS);sent|=b;}
void tap_due(uint64_t){} uint64_t gesture_key(int,int){return 0;}void recompute_held(State&){}
bool handle(State &s,Finger *f,Event *e,float x,float y,uint64_t now,const Zones &z){
#include "production-ammo-event.inc"
 return false;
}
int main(){State s={1000};Zones z;Event e={SDL_EVENT_FINGER_UP};
 Finger f={F_AMMO_GESTURE,150,150,150,150,0,false,false,false,0};
 handle(s,&f,&e,150,150,100*MS,z);assert(sent==B(BTN_X)&&swipes==0&&cancels==0);
 sent=0;f={F_AMMO_GESTURE,150,150,150,150,0,false,false,false,0};e.type=SDL_EVENT_FINGER_MOTION;
 handle(s,&f,&e,150,210,60*MS,z);assert(f.moved&&f.swipe_y==60&&swipes==1&&sent==0);
 e.type=SDL_EVENT_FINGER_UP;handle(s,&f,&e,150,150,100*MS,z);assert(sent==0);
 f={F_AMMO_GESTURE,150,150,150,150,0,false,false,false,0};e.type=SDL_EVENT_FINGER_CANCELED;
 handle(s,&f,&e,150,150,100*MS,z);assert(sent==0&&cancels==1);
 f={F_AMMO_GESTURE,150,150,150,150,0,false,false,false,0};enabled=false;e.type=SDL_EVENT_FINGER_UP;
 handle(s,&f,&e,150,150,100*MS,z);assert(sent==0&&cancels==2);
 enabled=true;s.wheel_binding=2;selected=362;
 f={F_AMMO_GESTURE,150,150,150,150,0,false,false,false,0};
 handle(s,&f,&e,150,150,100*MS,z);assert(bound==362&&sent==0&&s.wheel_binding==-1);
 s.wheel_binding=2;selected=0;bound=0;
 f={F_AMMO_GESTURE,150,150,150,150,0,false,false,false,0};
 handle(s,&f,&e,150,150,100*MS,z);assert(bound==0&&sent==0&&s.wheel_binding==2);
 puts("PASS: production ammo event branch: tap X only; swipe owns gesture without reload; cancellation and hidden controls suppress actions");}
