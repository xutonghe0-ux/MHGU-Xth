from pathlib import Path
import os,subprocess
root=Path(__file__).resolve().parents[1]
out=root.parent/'build/zone557';out.mkdir(exist_ok=True)
t=(root/'runtime/touch.cpp').read_text('utf8')
def part(a,b):
 i=t.index(a);return t[i:t.index(b,i)]
source=r"""
#include <algorithm>
#include <cmath>
#include <cassert>
#include <cstdint>
enum {C_STICK=0, F_NONE=0,F_STICK=1,STYLE_CLASSIC=2,UNIVERSAL_LAYOUT=3,TB_STICK=4,
SDL_EVENT_FINGER_DOWN=5,SDL_EVENT_FINGER_UP=6,SDL_EVENT_FINGER_CANCELED=7};
using SDL_FingerID=int;
struct SDL_Event{int type;struct{int fingerID;float x,y;}tfinger;};
struct Finger{int kind,ctl,id;float x,y,x0,y0;uint64_t t0;};
struct Layout{float scale[1]={1};int style=1;};
struct State{bool loaded=true,in_quest=true,edit=false,typing=false,stick_on=false,run=false;
float bx,by,kx,ky,fx,fy,w=2000,h=1000;Layout layout;int layout_profile=1;Finger f[10]{};};
struct {float r;}DEFS[]={{.1f}};
struct Rect{};
struct Geo{struct{float x,y;}c;};
bool g_visible=true,floating=false;
bool floating_stick_enabled(const State&){return floating;}
bool overlay_menu_open(){return false;}
bool touch_show_setting(int){return true;}
bool in_stick_zone(State&,float x,float,const Rect&){return x<700;}
Geo place(Layout,int,float,float){return {{300,600}};}
uint64_t SDL_GetTicksNS(){return 1;}
void reset_touch_input(State &s){for(auto &f:s.f)f={};s.stick_on=s.run=false;}
"""+part('void stick_to(State','uint64_t finger_buttons(')+part('static void movementAxes557','// The guard and Finger')+r"""
int main(){
 for(bool mode:{false,true})for(int style:{1,2})for(int end:{6,7}){
  State s{};s.layout.style=style;floating=mode;
  SDL_Event e{5,{42,.15f,.60f}};
  zoneEvent557(s,&e);e.type=8;e.tfinger.y=.35f;zoneEvent557(s,&e);s.run=true;
  s.f[3].kind=8;
  for(int i=0;i<200;++i){int x=0,y=0;zoneInput557(s,&x,&y);assert(s.run&&s.stick_on&&s.f[0].id==42&&!s.f[3].kind&&x==0&&y>32760);}
  e.tfinger.x=.3f;e.tfinger.y=.6f;zoneEvent557(s,&e);
  int x=0,y=0;zoneInput557(s,&x,&y);assert(x>32760&&abs(y)<2);
  e.type=end;e.tfinger.fingerID=43;zoneEvent557(s,&e);assert(s.stick_on);
  e.tfinger.fingerID=42;zoneEvent557(s,&e);x=y=0;zoneInput557(s,&x,&y);assert(!x&&!y&&!s.run&&!s.stick_on);
 }
}
"""
base=Path(__file__).with_name('run_detail541.py').read_text('utf8')
exec(base[base.index("(out/'test.cpp').write_text"):])
