from pathlib import Path
import os,subprocess
root=Path(__file__).resolve().parents[1]
out=root.parent/'build/new617';out.mkdir(parents=True,exist_ok=True)
h=(root/'runtime/hle/hudbar.c').read_text('utf8')
m=(root/'runtime/hle/mousecam.c').read_text('utf8')
source=r'''
#include <cassert>
#include <cstdint>
#include <cstring>
#include <cmath>
#include <cstdio>
#include <string>
#include <initializer_list>
#include "config.h"
#include "hold_x617.h"
#include "ammo_name617.h"
#define _Thread_local thread_local
uint64_t ticks=1000000000;uint64_t plat_now_ns(){return ticks;}
''' + m[m.index('typedef struct {uint32_t owner,id;'):m.index('static bool target611(',m.index('typedef struct {uint32_t owner,id;'))] + r'''
struct Cpu{};
struct AmmoSlot617 {uint16_t id,count;int shell;};
uint32_t native620=0xaabbccdd;void ST32(uint32_t,uint32_t value){native620=value;}
int g_mu,kind=1,selected=2,setslot619=-1,pressed619=0;bool quest=true;
#define LOG(...) ((void)0)
int weapon_drawn(){return 1;}
bool host_input_press(const char *key,unsigned){assert(!strcmp(key,"X"));pressed619++;return true;}
constexpr int WEAPON_BOWGUN=1;
void pthread_mutex_lock(int*){}void pthread_mutex_unlock(int*){}
bool presence_in_quest(){return quest;}
int config_live_touch_hud(){return HUD_BAR;}
int weapon_ranged(uint32_t){return kind;}
bool sane(uint32_t a){return a==0x8008000;}
uint32_t LD32(uint32_t a){return (a&0xffff)==0x2b78?selected:0x8008000;}
int wheel_ammo615(uint16_t id){return id>=200 && id<=210?(id-200)/2:-1;}
uint16_t ids[50],counts[50];
bool allowed[74];
uint32_t hcall(Cpu*,uint32_t fn,uint32_t r0,uint32_t r1,uint32_t){
 if(fn==0x4ff990){assert(false);return 0;}
 if(fn==0x4ff1cc){assert((native620&255)==r1);setslot619=r1;return 0;}
 if(fn==0x4fec70){selected=wheel_ammo615(ids[native620&255]);return 0;}
 if(fn==0x4fef48)return ids[r1]/2;
 if(fn==0x4ffba0)return counts[r1];
 if(fn==0x2e19b8)return allowed[r1]?0x8009000:0;
 if(fn==0x2e1108)return 4;
 assert(false);return 0;
}
''' + h[h.index('static struct {uint32_t owner;int steps;bool reload;uint16_t use_id;} ammo_request619'):h.index('void hudbar_frame(Cpu *c, uint32_t pl)')] + r'''
int main(){
 for(int slot=-1;slot<14;slot++){
   assert(swipe_allowed569(slot,SW_PRE_HOLD_X617)==(slot==10||slot==11));
   assert(swipe_allowed569(slot,SW_HOLD_X617)==(slot==10||slot==11));
 }
 HoldX617 hold;
 assert(hold.update(1,100,1,0,1,false,true)==1);
 assert(hold.update(1,100,2,1000000000,1,false,true)==1);
 assert(hold.update(1,100,3,2000000000,2,false,true)==0);
 assert(hold.update(1,100,3,2001000000,0,false,true)==0);
 assert(hold.update(1,100,4,2010000000,0,false,true)==2);
 for(int i=0;i<1000;i++)assert(hold.update(1,100,5+i,2020000000ull+i*1000000ull,0,false,true)==2);
 assert(hold.update(1,100,1005,4000000000,0,true,true)==0&&!hold.phase);
 assert(hold.update(2,100,1,0,0,false,false)==2);
 assert(hold.update(2,101,2,100000000,0,false,false)==0&&!hold.phase);
 // No synthetic Y prefix or fixed delay outside the native blocked window.
 for(int gate:{0,2}){
  hold={};assert(hold.update(1,100,1,0,gate,false,true)==2);
  assert(hold.update(1,100,1,1,gate,false,true)==2);
  assert(hold.update(1,100,2,2,gate,true,true)==0);
 }
 // Release while waiting cancels without ever emitting X.
 hold={};assert(hold.update(1,100,1,0,1,false,true)==1);
 assert(hold.update(1,100,2,10,1,true,true)==0);
 // Re-entering the blocked window during Y-up continues waiting.
 hold={};assert(hold.update(1,100,1,0,1,false,true)==1);
 assert(hold.update(1,100,2,1,2,false,true)==0);
 assert(hold.update(1,100,3,2,1,false,true)==1);
 assert(hold.update(1,100,4,3,2,false,true)==0);
 assert(hold.update(1,100,4,50000003,0,false,true)==2);
 // Hidden item rectangles must not veto movement in independent HUD modes.
 assert(ammo_name617("LV1贯通弹",50)=="1贯通50");
 assert(ammo_name617("LV2贯穿弹",23)=="2贯通23");
 assert(ammo_name617("LV1 通常弹",99)=="1通常99");
 assert(ammo_name617("斩裂弹",12)=="斩裂12");
 float p[3]={0,0,0};target_stable615(0,1,1,p);
 for(int i=1;i<100;i++){ticks+=1000000;p[0]=float(i);target_stable615(0,1,1,p);assert(p[0]==0);}
 p[0]=100;target_stable615(0,1,1,p);assert(p[0]==100);
 p[0]=150;p[1]=0;target_stable615(0,1,1,p);assert(p[0]==100);
 p[0]=150;target_stable615(0,2,1,p);assert(p[0]==150);
 ids[0]=200;counts[0]=99;ids[1]=202;counts[1]=40;ids[2]=204;counts[2]=30;ids[3]=206;counts[3]=20;
 ids[4]=204;counts[4]=30; // alias is not duplicated
 allowed[0]=allowed[1]=allowed[2]=true;
 Cpu c;ammo_snapshot617(&c,0x8000000);AmmoSlot617 view[3];
 assert(hudbar_ammo617(view)&&view[0].id==202&&view[1].id==204&&view[2].id==200);
 selected=0;ticks+=100000001;ammo_snapshot617(&c,0x8000000);hudbar_ammo617(view);
 assert(view[0].id==204&&view[1].id==200&&view[2].id==202);
 counts[0]=50;ticks+=100000001;ammo_snapshot617(&c,0x8000000);hudbar_ammo617(view);assert(view[1].count==50);
 // Direct switch and reload never emit L, X/B switching pulses, or stick writes.
 assert(hudbar_ammo_step619(1));ticks++;ammo_snapshot617(&c,0x8000000);hudbar_ammo617(view);
 assert(selected==2&&setslot619==2&&view[1].id==204&&pressed619==0);
 assert(hudbar_ammo_step619(-1));ticks++;ammo_snapshot617(&c,0x8000000);assert(selected==0);
 hudbar_ammo_use620(204);ticks++;ammo_snapshot617(&c,0x8000000);assert(pressed619==1&&selected==2&&setslot619==2);
 hudbar_ammo_use620(202);ticks++;ammo_snapshot617(&c,0x8000000);assert(pressed619==2&&selected==1&&setslot619==1);
 hudbar_ammo_use620(200);ticks++;ammo_snapshot617(&c,0x8000000);assert(pressed619==3&&selected==0&&setslot619==0);
 assert(hudbar_ammo_step619(1));ticks++;ammo_snapshot617(&c,0x8000001);assert(selected==0);
 quest=false;ticks+=100000001;ammo_snapshot617(&c,0x8000000);assert(!hudbar_ammo617(view));
 puts("PASS 617 held-X lifecycle, Y release separation, 100-unit deadlock filter, compact names, native ammo snapshot order/count/weapon filtering");
}
'''
touch=(root/'runtime/touch.cpp').read_text('utf8')
assert 'if (!hud_has_bar(config_live_touch_hud()) && !s.menu && item.in(x, y)) return false;' in touch
assert 'hudbar_ammo_use620(rows620[row620].id)' in touch
assert 'hcall(c,0x4ff990u,h,native_slots619[center],0)' not in h
source=source.replace('(AmmoSlot617){','AmmoSlot617{')
driver=(root/'tests/run_detail541.py').read_text('utf8').replace('/std:c++17',"/std:c++20','/utf-8")
exec(driver[driver.index("(out/'test.cpp').write_text"):])
