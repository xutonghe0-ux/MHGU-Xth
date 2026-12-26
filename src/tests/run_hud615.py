from pathlib import Path
import os,subprocess
root=Path(__file__).resolve().parents[1]
out=root.parent/'build/hud615';out.mkdir(exist_ok=True,parents=True)
t=(root/'runtime/touch.cpp').read_text('utf8')
m=(root/'runtime/hle/mousecam.c').read_text('utf8')
w=(root/'runtime/hle/weapon.c').read_text('utf8')
h=(root/'runtime/hle/hudbar.c').read_text('utf8')
def extract(s,a,b):return s[s.index(a):s.index(b,s.index(a))]
source=r"""
#include <atomic>
#include <cmath>
#include <cstring>
#include <cstdint>
#include <cstdio>
#include <cassert>
#include <algorithm>
#include <vector>
#include <string>
#include "config.h"
#define LOG(...) ((void)0)
#define _Thread_local thread_local
uint64_t ticks=1000000000;uint64_t plat_now_ns(){return ticks;}
"""+extract(m,'typedef struct {uint32_t owner,id;','static bool target611(')+r"""
unsigned rawStage=0,group=16;int kind=0,drawn=1;
uint32_t weapon_hunter(){return 0x8000000;}
int weapon_type(){return kind;}int weapon_drawn(){return drawn;}
#define PL_ACT_ST 0x2506u
unsigned read16(uint32_t a){return a==0x8000000+PL_ACT_ST?group:rawStage;}
#define LD16(a) read16(a)
"""+w[w.index('int weapon_charge615(void)'):]+r"""
#undef LD16
std::atomic<float> ammoX615{-.225f},ammoY615{-.025f},ammoScale615{1};
float g_render_aspect=16.f/9.f;uint64_t g_present_count=1;bool g_touch_bar=true;
int hudMode=HUD_BAR;int config_live_touch_hud(){return hudMode;}
int weapon_ranged(uint32_t){return 1;}
"""+t[t.index('extern "C" float touch_ammo_transform615('):]+r"""
struct Cpu{};enum {WEAPON_BOWGUN=1};
int shellRequested=-1,slotRequested=-1,cacheSlot=-1,pouchCount=20,capacity=3;
uint32_t LD32(uint32_t){return 0x8008000;}
bool sane(uint32_t a){return a==0x8008000;}
uint16_t shellmap[146];
uint16_t table16(uint32_t a){assert(a>=0x18280a4&&a<0x18280a4+292);return shellmap[(a-0x18280a4)/2];}
#define LD16(a) table16(a)
uint32_t hcall(Cpu*,uint32_t fn,uint32_t,uint32_t arg,uint32_t){
 if(fn==0x2e19b8)return 0x8009000;
 if(fn==0x2e1108)return capacity;
 if(fn==0x4fef48)return arg==7?200:0;
 if(fn==0x4ffba0)return arg==7?pouchCount:0;
 if(fn==0x4ff990){cacheSlot=arg;return 0;}
 if(fn==0x4ffc1c){shellRequested=arg;return 0;}
 assert(false);return 0;
}
std::vector<std::string> keys;
bool host_input_press(const char *s,unsigned n){assert(n==8);keys.push_back(s);return true;}
"""+extract(h,'static int wheel_ammo615(','static struct {uint32_t owner;int steps;bool reload;uint16_t use_id;} ammo_request619')+r"""
#undef LD16
bool chargeFeedback615(uint32_t hunter,bool menu=false,bool typing=false,bool edit=false,bool quest=true){
 struct {bool edit;}s{edit};struct {bool strong=false;}tap_after;
"""+'    static uint32_t chargeOwner615;static unsigned chargeMask615;\n    int level615=!menu && !typing && !s.edit && quest ? weapon_charge615():0;\n    if(chargeOwner615!=hunter){chargeOwner615=hunter;chargeMask615=0;}\n    if(!level615)chargeMask615=0;\n    if(level615>0 && !(chargeMask615&(1u<<level615))){tap_after.strong=true;chargeMask615|=1u<<level615;}\n'+r"""
 return tap_after.strong;
}
int main(){
 rawStage=1;assert(chargeFeedback615(1));assert(!chargeFeedback615(1));
 rawStage=2;assert(chargeFeedback615(1));rawStage=3;assert(chargeFeedback615(1));
 rawStage=2;assert(!chargeFeedback615(1));rawStage=3;assert(!chargeFeedback615(1));
 rawStage=0;assert(!chargeFeedback615(1));rawStage=1;assert(chargeFeedback615(1));
 assert(!chargeFeedback615(1,true));assert(!chargeFeedback615(1,false,true));
 rawStage=2;assert(chargeFeedback615(2));
 float a[3]={0,10,0};target_stable615(0,1,2,a);a[0]=5;ticks+=16666667;target_stable615(0,1,2,a);assert(a[0]==0);
 a[0]=99;ticks+=16666667;target_stable615(0,1,2,a);assert(a[0]==0);
 a[0]=101;ticks+=16666667;target_stable615(0,1,2,a);assert(a[0]==101);
 a[0]=22;target_stable615(0,2,2,a);assert(a[0]==22);
 a[0]=23;ticks+=300000000;target_stable615(0,2,2,a);assert(a[0]==23);
 for(unsigned i=0;i<8;i++){rawStage=0xfff8|i;assert(weapon_charge615()==(i<=3?i:0));}
 kind=7;assert(weapon_charge615()==0);kind=0;drawn=0;assert(weapon_charge615()==0);drawn=1;group=1;assert(weapon_charge615()==0);group=16;
 float x,y;float k=touch_ammo_transform615(640,570,1,1,&x,&y);
 assert(k==1&&fabsf(x-(1222-162))<.01f&&fabsf(y-214.5f)<.01f);
 ammoScale615=2;g_present_count++;k=touch_ammo_transform615(650,575,1,1,&x,&y);assert(k==2&&fabsf(x-1080)<.01f&&fabsf(y-224.5f)<.01f);
 for(float aspect:{4.f/3,16.f/9,20.f/9}){g_render_aspect=aspect;ammoScale615=1;touch_ammo_transform615(640,570,1,1,&x,&y);float width=720*aspect;assert(fabsf(x/1280*width-(width*3055/3200-162))<.01f);}
 hudMode=HUD_ON;assert(touch_ammo_transform615(640,570,1,1,&x,&y)==1);hudMode=HUD_BAR;
 shellmap[0]=200;shellmap[1]=17;Cpu c;assert(wheel_ammo615(400)==17);
 assert(wheel_reload615(&c,0x8000000,400));assert(cacheSlot==7&&shellRequested==17&&keys.size()==1&&keys[0]=="X");
 drawn=0;keys.clear();assert(wheel_reload615(&c,0x8000000,400));assert(keys.size()==3&&keys[0]=="R"&&keys[1]=="A"&&keys[2]=="X");
 keys.clear();pouchCount=0;assert(wheel_reload615(&c,0x8000000,400));assert(keys.empty());assert(!wheel_reload615(&c,0x8000000,402));
 capacity=0;assert(wheel_reload615(&c,0x8000000,400)&&keys.empty());
 for(int mode=0;mode<=4;mode++)assert(hud_ammo_arrows615(mode)==(mode<2));
 for(int slot=-1;slot<14;slot++)assert(swipe_allowed569(slot,SW_GYRO615));
 puts("PASS 615 small motion, native charge query, ammo position/scale/aspect, native reload routing and gyro choices");
}
"""
driver=(root/'tests/run_detail541.py').read_text('utf8')
exec(driver[driver.index("(out/'test.cpp').write_text"):])
