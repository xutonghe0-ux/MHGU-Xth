from pathlib import Path
import os,subprocess
root=Path(__file__).resolve().parents[1]
out=root.parent/'build/edges597';out.mkdir(exist_ok=True,parents=True)
t=(root/'runtime/touch.cpp').read_text('utf8')
def part(a,b):
 i=t.index(a);return t[i:t.index(b,i)]
source=r"""
#include "icon_dock597.h"
#include <cassert>
#include <cstdio>
#include <atomic>
#include <cstdint>
using namespace dock597;
enum {F_DOCK597,F_PAD567,F_BUTTON,C_SETTINGS,SDL_EVENT_FINGER_MOTION,SDL_EVENT_FINGER_UP,SDL_EVENT_FINGER_CANCELED,TB_PAD_ICON};
struct Layout{Dock padDock{Top,.5f},gearDock{};};
struct State{Layout layout,saved;bool typing=false;float w,h;}g_s;
struct Event{int type;};
struct Finger{int kind,ctl,part;bool done;float x0,y0,x,y;};
std::atomic<float> padOffset559,gearSlide562;
std::atomic<uint64_t> padTap554,gearTap562;
int writes=0;
bool save_active_layout(State&){++writes;return true;}
bool overlay_menu_open(){return false;}
bool touch_show_setting(int){return true;}
"""+part('static bool padHit465','static int keeperPage465')+r"""
bool event(State&s,Finger*f,Event*e,float x,float y){
    uint64_t now=123;
"""+part('    // Capture drags before','    if(e->type==SDL_EVENT_FINGER_UP && face561')+r"""
    return false;
}
int main(){
 int checks=0;
 for(float aspect:{4.f/3,16.f/9,3168.f/1440,21.f/9}){
  auto &s=g_s;float h=s.h=1440,w=s.w=aspect*h;
  for(int edge:{Left,Right,Top,Bottom})for(float a:{.15f,.5f,.85f}){
   Dock d{edge,a};float r=.041f*h;
   auto open=position(d,r,w,h,0);
   auto closed=position(d,r,w,h,1);
   auto half=position(d,r,w,h,.5f);
   assert(fabsf(half.x*2-open.x-closed.x)<.01f&&fabsf(half.y*2-open.y-closed.y)<.01f);
   float distance=std::min({closed.x,w-closed.x,closed.y,h-closed.y});
   assert(fabsf((distance+r)/(2*r)-.2f)<.0001f);
   s.layout.padDock=d;padOffset559=1;
   assert(padHit465(std::clamp(closed.x,1.f,w-1),std::clamp(closed.y,1.f,h-1),w,h));
   assert(!padHit465(open.x,open.y,w,h));
   for(float size:{.5f,1.f,2.2f}){
    auto gear=position(d,.04f*h*size,w,h,0,&open);
    assert(hypotf(gear.x-open.x,gear.y-open.y)>r+.04f*h*size);
   }
   for(int kind:{F_BUTTON,F_PAD567}){
    Finger f{kind,C_SETTINGS,0,false,w/2,h/2};
    Event motion{SDL_EVENT_FINGER_MOTION},up{SDL_EVENT_FINGER_UP},cancel{SDL_EVENT_FINGER_CANCELED};
    int before=writes;
    assert(!event(s,&f,&up,w/2+5,h/2));
    assert(event(s,&f,&motion,open.x,open.y)&&f.kind==F_DOCK597);
    assert(event(s,&f,&cancel,open.x,open.y)&&writes==before);
    f={kind,C_SETTINGS,0,false,w/2,h/2};
    assert(event(s,&f,&motion,open.x,open.y));
    assert(event(s,&f,&up,open.x,open.y)&&writes==before+1);
    auto saved=kind==F_BUTTON?s.saved.gearDock:s.saved.padDock;
    assert(saved.edge==edge && fabsf(saved.along-a)<.0001f);
    ++checks;
   }
  }
 }
 printf("PASS %d dock, hit, tap, cancel, release and spacing cases\n",checks);
}
"""
driver=(root/'tests/run_detail541.py').read_text('utf8')
exec(driver[driver.index("(out/'test.cpp').write_text"):])
