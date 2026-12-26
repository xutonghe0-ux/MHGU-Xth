from pathlib import Path
import os,subprocess
root=Path(__file__).resolve().parents[1]
out=root.parent/'build/stick621';out.mkdir(parents=True,exist_ok=True)
t=(root/'runtime/touch.cpp').read_text('utf8')
assert t.index('if(stick_begin621(s,*f,x,y))')<t.index('if(!s.edit && !s.typing && !reveal465 && town_touch504())')
assert t.index('if(stick_begin621(s,*f,x,y))')<t.index('if (!s.menu && !s.typing && !s.wheel_open && g_visible && edge_start')
assert t.index('Geo move621=place')<t.index('if (c < 0 && edit_edge_visible(side)')
source=r"""
#include <cassert>
#include <cmath>
#include <cstdio>
enum {C_STICK=1,F_MENU=2,F_STICK=3,TB_STICK=4};
constexpr float KNOB=.4f;
struct Point {float x,y;};struct Geo {Point c;float r;};
struct Layout {float cx=100,cy=700,r=80;};
struct State {bool edit=false,typing=false,menu=false,wheel_open=false,in_quest=false,stick_on=false;
 float w=2200,h=1000,bx=0,by=0,kx=0,ky=0;Layout layout;};
struct Finger {int kind=0,ctl=0;};
bool g_visible=true,overlay=false,prompt=false,opened=false,show=true,allowed=true,floating=false;
int choice=-1,mode=0,stick_calls=0;
bool overlay_menu_open(){return overlay;}bool prompt_active529(){return prompt;}
int visible_choice522(){return choice;}bool menuptr_open(){return opened;}int quest428_mode(){return mode;}
bool touch_show_setting(int){return show;}
int control_profile(const State&){return 0;}int ranged_layout_profile(int p){return p;}
bool in_mode(int,bool,bool,int){return allowed;}
Geo place(const Layout&l,int,float,float){return {{l.cx,l.cy},l.r};}
bool floating_stick_enabled(const State&){return floating;}
void stick_to(State&s,float x,float y){s.kx=x;s.ky=y;stick_calls++;}
"""+t[t.index('static bool stick_begin621('):t.index('// The visible R face keeps')]+r"""
int main(){
 for(bool quest:{false,true})for(bool flip:{false,true})for(bool floatmode:{false,true}){
  State s;s.in_quest=quest;s.layout.cx=flip?2100:100;floating=floatmode;
  Finger f;float x=s.layout.cx,y=s.layout.cy;
  // The control center and rim are inside a 25%-height edge swipe region.
  assert(stick_begin621(s,f,x,y));assert(f.kind==F_STICK&&s.stick_on&&f.ctl==C_STICK);
  assert(s.bx==x&&s.by==y);
  int calls=stick_calls;Finger second;
  assert(stick_begin621(s,second,x,y));assert(second.kind==F_MENU&&stick_calls==calls);
  s.stick_on=false;f={};assert(stick_begin621(s,f,x+(flip?-1:1)*s.layout.r*1.2f,y));
  s.stick_on=false;f={};assert(!stick_begin621(s,f,1100,700));
  // Modal, hidden, edit and typing contexts retain their existing ownership.
  for(int block=0;block<12;block++){
   s.stick_on=false;s.edit=block==0;s.typing=block==1;s.menu=block==2;s.wheel_open=block==3;
   g_visible=block!=4;overlay=block==5;prompt=block==6;choice=block==7?0:-1;
   opened=block==8;mode=block==9?1:0;show=block!=10;allowed=block!=11;f={};
   assert(!stick_begin621(s,f,x,y)&&!s.stick_on&&!f.kind);
  }
  s={};g_visible=true;overlay=prompt=opened=false;choice=-1;mode=0;show=allowed=true;
 }
 puts("PASS stick621 town/quest left/right edge overlap, fixed/floating, rim, second finger, modal guards and input/editor routing order");
}
"""
source=source.replace('#include <cstdio>','#include <cstdio>\n#include <initializer_list>')
driver=(root/'tests/run_detail541.py').read_text('utf8')
exec(driver[driver.index("(out/'test.cpp').write_text"):])
