from pathlib import Path
import os,subprocess
root=Path(__file__).resolve().parents[1]
out=root.parent/'build/feedback561';out.mkdir(exist_ok=True)
def extract(file,a,b):
 t=(root/'runtime'/file).read_text('utf8')
 return t[t.index(a):t.index(b,t.index(a))]
source=r"""
#include <cassert>
#include <cstdint>
#include <string>
#include <vector>
#include <functional>
#include "config.h"
#define MS 1000000ull
using JNIEnv=int;using jint=int;
int motor,amp,dur,plays,stops,rumble_amp;
bool amp_control=true,enabled=true,g_visible=true;
int m_rumble=1,m_stop=2;
uint64_t tick;
JNIEnv *jni(){return &motor;}
uint64_t plat_now_ns(){return tick;}
uint64_t SDL_GetTicksNS(){return tick;}
int config_live_touch_vibration(){return enabled;}
int config_live_touch_button_camera(){return TOUCH_DRAG_RADIUS;}
bool overlay_menu_open(){return false;}
void call(JNIEnv*,int m,int a=0,int ms=0){if(m==1){amp=a;dur=ms;++plays;}else ++stops;}
enum{F_BUTTON=1,C_DODGE=2};
struct Finger{int kind,ctl,radial_stage;bool radial,done;uint64_t adaptive_down_ns,t0;};
struct State{Finger f[2];bool menu,edit,typing,wheel_open;};
struct TapAfterUnlock{bool soft=false,strong=false;};
TapAfterUnlock *pending_taps;
struct Row{};
int selectedPos;std::vector<std::string> options;std::function<void(int)> selectPos;
void add_choice(std::vector<Row>&,const char*,const char*,int n,const std::vector<std::string>&items,std::function<void(int)> fn,const char*){
 selectedPos=n;options=items;selectPos=fn;
}
"""+extract("haptics.c","static uint64_t softDue561","void haptics_tap(uint64_t key)")+extract("touch.cpp","static void strong561","std::atomic<bool> g_gear_only")+extract("settings_panel.cpp","static const std::vector<std::string> &gestureChoices556","static void gestureRows556")+r"""
int main(){
 std::vector<Row> rows;
 for(int i=-1;i<14;i++){
    bool inner=i>=0&&i%2==0&&i!=8;
    int picked=-1;
    swipeChoice561(rows,"","",SW_OFF556,i,[&](int n){picked=n;});
    unsigned expected=0;for(int v=0;v<SW_COUNT556;v++)if(swipe_allowed569(i,v))expected++;
    assert(selectedPos==0&&options[0]=="关闭"&&options.size()==expected);
    for(int n=0;n<(int)options.size();n++){
      selectPos(n);
      assert(n?picked!=SW_OFF556:picked==SW_OFF556);
      assert(picked>=0&&picked<SW_COUNT556);
      assert(swipe_allowed569(i,picked));
      swipeChoice561(rows,"","",picked,i,[&](int v){picked=v;});assert(selectedPos==n);
    }
 }
 State s{};auto step=[&](int ms,bool strong=false){
    tick=ms*MS;TapAfterUnlock out;pending_taps=&out;
    {Feedback561 feedback{s,out};if(strong)strong561();}
    haptics_swipe561(out.soft,out.strong);
 };
 s.f[0]={F_BUTTON,C_DODGE};step(400);assert(!plays);
 step(401);assert(plays==1&&amp==24&&dur==100);
 step(460);assert(plays==1);step(490);assert(plays==1);step(491);assert(plays==2);
 s.f[1]={F_BUTTON,0,1,true};s.f[0]={};step(500,true);assert(amp==255&&dur==40&&plays==3);
 step(510);assert(plays==3);step(541);assert(plays==4&&amp==24);
 s.f[1]={};step(542);assert(stops==1);step(543);assert(stops==1);
 step(560,true);assert(plays==5&&amp==255);
 enabled=false;step(610,true);assert(plays==5);
 enabled=true;amp_control=false;s.f[1]={F_BUTTON,0,1,true};step(620);assert(dur==4&&plays==6);
 s.menu=true;step(630);assert(stops==2);
}
"""
base=Path(__file__).with_name('run_detail541.py').read_text('utf8')
base=base.replace("/std:c++17", "/std:c++17','/utf-8")
exec(base[base.index("(out/'test.cpp').write_text"):])

