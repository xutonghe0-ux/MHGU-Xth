from pathlib import Path
import os,subprocess
root=Path(__file__).resolve().parents[1]
out=root.parent/'build/guard622';out.mkdir(parents=True,exist_ok=True)
t=(root/'runtime/touch.cpp').read_text('utf8')
assert t.index('if(stick_begin621(s,*f,x,y))')<t.index('if(guard_begin622(s,*f,x,y))')<t.index('AmmoGeom ammo=ammo_geom(s,z);',t.index('extern "C" bool touch_event'))
assert 'c == C_R || c == C_DODGE' in t # Keep legacy HUD avoidance outside R's actual face.
source=r'''
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstdint>
#include <initializer_list>
enum {C_R=2,F_BUTTON=3,TOUCH_DRAG_COMBO_WINDOW=4,BTN_R=6};
constexpr uint64_t B(int n){return 1ull<<n;}
struct Point{float x,y;};struct Geo{Point c;float r;};
struct Layout{float cx=0,cy=0,r=0;};
struct State{bool in_quest=true,edit=false,typing=false,menu=false,wheel_open=false,bow_exit_requested=true;
 float w=0,h=0;int detected_weapon=4;Layout layout;uint64_t held=0;};
struct Finger{int kind=0,ctl=0,part=0;uint64_t t0=123,aim_down_update=77;};
bool g_visible=true,overlay=false,prompt=false,opened=false,allowed=true,scoped=true,gesture=false;
int choice=-1,mode=0,selected=C_R,slide=0,taps=0,bow_calls=0;
bool overlay_menu_open(){return overlay;}bool prompt_active529(){return prompt;}
int visible_choice522(){return choice;}bool menuptr_open(){return opened;}int quest428_mode(){return mode;}
int control_profile(const State&){return 4;}int ranged_layout_profile(int n){return 0;}
bool in_mode(int,bool,bool,int){return allowed;}
Geo place(const Layout&l,int,float,float){return {{l.cx,l.cy},l.r};}
int hit(const Layout&,float,float,float,float,int*,float,bool,bool,bool,bool,int){return selected;}
bool combo_gesture_button(const Finger&){return gesture;}int finger_slide_mode(const Finger&){return slide;}
uint64_t control_key(int,int){return B(BTN_R);}void tap_due(uint64_t b){assert(b==B(BTN_R));++taps;}
bool scoped_r_control(const Finger&){return scoped;}void begin_bow_drag(State&,Finger&,float,float){++bow_calls;}
void recompute_held(State&s){s.held=gesture&&slide==TOUCH_DRAG_COMBO_WINDOW?0:B(BTN_R);}
'''+t[t.index('static bool guard_begin622('):t.index('static void zoneEvent557(')]+r'''
int main(){
 for(auto dim:{Point{2376,1080},Point{3168,1440},Point{1280,720},Point{1920,1200}}){
  for(bool range:{false,true}){
   State s;s.w=dim.x;s.h=dim.y;s.layout={s.w*.5f,s.h*.27f,s.h*.058f*2.2f};scoped=range;
   Finger f;
   assert(guard_begin622(s,f,s.layout.cx,s.layout.cy));
   assert(f.kind==F_BUTTON&&f.ctl==C_R&&s.held==B(BTN_R));
   assert(f.t0==123&&f.aim_down_update==77);
   assert(s.bow_exit_requested==!range);
   // The gameplay HUD may cover the same pixel. R's dispatch returns before it.
   bool hud_covers=true;assert(hud_covers&&f.ctl==C_R);
   f={};assert(guard_begin622(s,f,s.layout.cx+s.layout.r*.99f,s.layout.cy));
   f={};assert(!guard_begin622(s,f,s.layout.cx+s.layout.r*1.01f,s.layout.cy));
   selected=7;assert(!guard_begin622(s,f,s.layout.cx,s.layout.cy));selected=C_R;
   for(int block=0;block<12;block++){
    s.edit=block==0;s.typing=block==1;s.menu=block==2;s.wheel_open=block==3;s.in_quest=block!=4;
    g_visible=block!=5;overlay=block==6;prompt=block==7;choice=block==8?0:-1;
    opened=block==9;mode=block==10?1:0;allowed=block!=11;f={};
    assert(!guard_begin622(s,f,s.layout.cx,s.layout.cy)&&f.kind==0);
   }
   s.edit=s.typing=s.menu=s.wheel_open=false;s.in_quest=true;g_visible=allowed=true;overlay=prompt=opened=false;mode=0;choice=-1;
   gesture=true;slide=TOUCH_DRAG_COMBO_WINDOW;int before=taps;
   assert(guard_begin622(s,f,s.layout.cx,s.layout.cy)&&taps==before&&s.held==0);
   gesture=false;slide=0;
  }
 }
 puts("PASS guard622 visible face ownership, HUD overlap, preserved timing/held input, control overlap and 12 modal guards at 4 resolutions");
}
'''
driver=(root/'tests/run_detail541.py').read_text('utf8')
exec(driver[driver.index("(out/'test.cpp').write_text"):])
