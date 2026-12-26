from pathlib import Path
import os,subprocess
root=Path(__file__).resolve().parents[1]
out=root.parent/'build/bowmeal549';out.mkdir(exist_ok=True)
t=(root/'runtime/touch.cpp').read_text('utf8')
v=(root/'runtime/nvn/vulkan/exec.c').read_text('utf8')
def part(s,a,b):
 i=s.index(a);return s[i:s.index(b,i)]
source=r"""
#include <cassert>
#include <initializer_list>
#include "village_touch512.h"
struct Finger{int ctl=45,kind=1,btn=123;bool done=false;float x0=1090,y0=242;};
struct State{bool edit=false,typing=false;float h=576;};
struct Event{int type;};
enum{SDL_EVENT_FINGER_MOTION=1,SDL_EVENT_FINGER_UP=2,F_NONE=0};
bool reveal465=false,modal=false;
int menu=123,steps=0;
bool overlay_menu_open(){return false;}
bool prompt_active529(){return modal;}
bool prompt_window_visible537(){return false;}
int visible_choice522(){return -1;}
int detail_live541(){return 0;}
bool meal519(){return true;}
int menuptr_menu_id(){return menu;}
int menuptr_pages(){return 9;}
void page460(int d,bool tap){assert(!tap);steps+=d;}
"""+part(t,'static int swipe434(','static bool toggle570(')+part(t,'static bool meal_blank549','static bool meal_skip542')+r"""
bool gesture(Finger *f,Event *e,float x,float y){
 State s;
"""+part(t,'        if(f->ctl==45) {','        if(f->ctl==44) {')+r"""
 return false;
}
bool hidden(float pos_y,bool g_bow_bar549,bool g_touch_cat_bar=false,bool g_touch_bar=true){
 float pos_x=1030,new_pos_x=0,new_pos_y=0;bool item_bar_part=pos_y>=500;
"""+part(v,'                    bool cat_skill_row =','                    if (arts_part && (cat_skill_row || !touch_arts_visible554()))')+r"""
 return new_pos_x<0;
}
int main(){
 for(int y=500;y<550;y++){assert(hidden(y,false));assert(!hidden(y,true));assert(!hidden(y,false,true));}
 assert(hidden(620,true)&&hidden(620,false)&&hidden(620,false,true));
 assert(!hidden(620,false,false,false));
 float m[4];meal_map519(1280.f/576,m);
 for(float y:{188.f,242.f,325.f,369.f})assert(meal_blank549((1090-m[1])/m[0],(y*720/576-m[3])/m[2],2));
 assert(!meal_blank549(1090,150,2)&&!meal_blank549(1090,250,8)&&!meal_blank549(1090,410,2));
 for(int dir:{-1,1}){
  Finger f;Event e{1};steps=0;
  for(int i=1;i<=5;i++)gesture(&f,&e,1090+dir*20*i,245);
  assert(steps==0);e.type=2;gesture(&f,&e,1090+dir*110,245);assert(steps==dir&&f.kind==0);
 }
 for(int k=0;k<5;k++){
  Finger f;Event e{k==0?3:2};menu=k==1?124:123;modal=k==2;steps=0;
  gesture(&f,&e,k==3?1090:1190,k==4?390:242);assert(!steps&&f.kind==0);
 }
}
"""
base=Path(__file__).with_name('run_detail541.py').read_text('utf8')
exec(base[base.index("(out/'test.cpp').write_text"):])
