from pathlib import Path
import subprocess,os
root=Path(__file__).resolve().parents[1]
out=root.parent/'build/modal571';out.mkdir(exist_ok=True)
t=(root/'runtime/touch.cpp').read_text('utf8')
def block(a,b):
 i=t.index(a);return t[i:t.index(b,i)]
source=r"""
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <initializer_list>
#include "hub_detail571.h"
#include "village_touch512.h"
enum {F_NONE=0,BTN_A=0,BTN_B=1,F_QBACK=1,SDL_EVENT_FINGER_UP=2,SDL_EVENT_FINGER_MOTION=3};
#define B(k) (1u<<(k))
struct Finger{int kind,ctl,part,simple_mode;unsigned btn;float x0,y0;bool done,moved;};
struct State{Finger f[2];float w=3168,h=1440;bool menu,edit,typing,in_quest;int layout;};
struct Event{int type;};
bool reveal465=true,g_visible=true,prompt=true,hub=false,departure=true;
float g_render_aspect=2.2f;
int sent=-1;unsigned epoch=7;
bool prompt_active529(){return prompt;}int visible_choice522(){return -1;}
bool hubDetail571(){return hub;}bool ldn_net_up(){return true;}
bool departure_shape571(){return departure;}
unsigned prompt_epoch529(){return epoch;}unsigned choice_epoch522(){return 0;}
int control_profile(State&){return 0;}
int hit(int,float x,float y,float,float,int*,float,bool,bool,bool,bool,int){return x>2650?BTN_A:x>2300&&y>1100?BTN_B:-1;}
int finger_buttons(Finger f){return B(f.ctl);}
void tap_due(int){}
bool overlay_menu_open(){return false;}bool save_shape542(){return false;}
bool results538(){return false;}bool touch_loading_active(){return false;}
void outside_press529(Finger&,const char*k,int){sent=k[0];}
void host_input_press(const char*k,int){sent=k[0];}
void prompt_choose529(int row,unsigned){sent=row;}
int prompt_hit529(float x,float y){return fabs(y-520)<28&&fabs(x-570)<60?0:fabs(y-520)<28&&fabs(x-710)<60?1:-2;}
"""+block('static bool hubOutside571','static bool hidden465')+block('static int modalKey571','extern "C" bool touch_event')+r"""
bool down(State&s,Finger*f,float x,float y){
 *f={};f->x0=x;f->y0=y;
"""+block('        if(!s.edit && !s.typing && (prompt_active529() || visible_choice522()>=0)){','        if(!s.edit && !s.typing && prompt_active529() &&\n           (touch_loading_active()')+r"""
 return false;
}
bool up(State&s,Finger*f,float x,float y){
 Event event{SDL_EVENT_FINGER_UP};auto e=&event;
"""+block('        if(f->ctl==47 || f->ctl==48){','        if(f->ctl==46){')+block('        if(f->ctl==33){','        if(f->ctl==34){')+r"""
 return false;
}
int main(){
 State s{};auto f=s.f;
 auto tap=[&](float x,float y){sent=-1;assert(down(s,f,x,y));assert(up(s,f,x,y));return sent;};
 for(bool show:{true,false}){reveal465=show;assert(tap(1448,1032)==0);assert(tap(1726,1032)==1);}
 reveal465=true;assert(tap(2737,974)==0);assert(tap(2464,1220)=='B');
 departure=false;assert(tap(2737,974)=='A');
 sent=-1;assert(down(s,f,2737,974));epoch++;up(s,f,2737,974);assert(sent==-1);
 unsigned m=0;for(float x:{256.f,1024.f})for(float y:{96.f,576.f})m|=hub_corner571(x,y);
 assert(!hub_match571(m));
 for(float x:{528.f,752.f})for(float y:{592.f,636.f})m|=hub_corner571(x,y);
 assert(hub_match571(m));prompt=false;hub=true;reveal465=false;
 assert(tap(100,660)=='B'&&tap(3000,1000)=='B');assert(!down(s,f,1584,1228)&&!down(s,f,1900,360));
 sent=-1;assert(down(s,f,200,700));up(s,f,500,700);assert(sent==-1);
 puts("PASS modal ownership and hub bounds");
}
"""
driver=(root/'tests/run_detail541.py').read_text('utf8')
exec(driver[driver.index("(out/'test.cpp').write_text"):])
