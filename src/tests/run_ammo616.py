from pathlib import Path
import os,subprocess
root=Path(__file__).resolve().parents[1]
out=root.parent/'build/ammo616';out.mkdir(parents=True,exist_ok=True)
h=(root/'runtime/hle/hudbar.c').read_text('utf8')
start=h.index('    HudSlot target;\n',h.index('void hudbar_frame('))
end=h.index('    if (g_use_y_end_frame &&',start)
source=r'''
#include <cassert>
#include <cstdint>
#include <cstdio>
#define __ATOMIC_RELEASE 0
#define __ATOMIC_ACQUIRE 0
#define __atomic_store_n(p,v,o) (*(p)=(v))
#define __atomic_load_n(p,o) (*(p))
struct Cpu{};
bool pin_tap654=false;
unsigned hcall(Cpu*,unsigned,unsigned,unsigned,unsigned){assert(false);return 0;}
struct HudSlot {uint16_t id;int count;};
typedef struct {uint16_t id;uint8_t craft,use_after,immediate,action_aware,controller;}WheelRequest;
WheelRequest g_wheel_queue[32];unsigned g_wheel_head,g_wheel_count;
HudSlot g_snap[4];int g_snap_n;
int g_mu,g_use_busy,g_use_y_end_frame,g_run_interrupt,g_bar_may=1,g_req_slot=-1,g_controller_item_pending;
int state=1,number=0,drawn=1,crafts,reloads,uses,craftBudget;
uint64_t input_buttons=0;
constexpr int PL_ACT_ST=0,PL_ACT_NO=2,BTN_R=6;
void pthread_mutex_lock(int*){}void pthread_mutex_unlock(int*){}
int input_y_release_frame(){return 100;}
int LD16(uint32_t a){return a==0x8000000+PL_ACT_ST?state:number;}
int weapon_drawn(){return drawn;}
int wheel_ammo615(uint16_t id){return id==400?17:-1;}
bool wheel_reload615(Cpu*,uint32_t,uint16_t id){assert(id==400);reloads++;return true;}
uint16_t craft_item(Cpu*,unsigned id){if(craftBudget-->0){crafts++;return id;}return 0;}
void fill_snapshot(uint32_t){}void se_mix_success_trigger(){}
void frame(int req=-1){Cpu instance,*c=&instance;uint32_t pl=0x8000000,h=pl;
''' + h[start:end] + r'''
 uses++;
}
void reset(){g_wheel_head=g_wheel_count=0;g_snap_n=1;g_snap[0]={400,5};g_use_busy=g_use_y_end_frame=g_run_interrupt=0;g_req_slot=-1;state=drawn=g_bar_may=1;number=0;crafts=reloads=uses=craftBudget=0;}
void queue(int mode,bool controller=false){g_wheel_queue[0]={400,uint8_t(mode!=0),uint8_t(mode==2),uint8_t(mode!=0),uint8_t(mode==0),uint8_t(controller?2:0)};g_wheel_count=1;if(controller)g_controller_item_pending=1;}
int main(){
 for(bool controller:{false,true})for(int mode=0;mode<3;mode++){
  reset();queue(mode,controller);craftBudget=mode?1:0;
  frame();if(mode==2)frame();
  assert(!uses&&crafts==(mode?1:0)&&reloads==(mode==1?0:1));
  assert(!g_wheel_count&&(!controller||!g_controller_item_pending));
 }
 reset();frame(0);assert(reloads==1&&!uses); // snapshot / older request path
 reset();g_snap[0]={200,3};frame(0);assert(!reloads&&uses==1);
 reset();queue(0);state=16;number=5;frame();assert(!reloads&&!uses&&g_wheel_count==1);
 state=1;number=0;frame();assert(reloads==1&&!uses&&!g_wheel_count);
 reset();queue(2);craftBudget=0;frame();frame();assert(!crafts&&reloads==1&&!uses);
 puts("PASS yellow use and green craft+use route ammo through X reload; craft-only and ordinary items retain behaviour; busy actions defer");
}
'''
source=source.replace('#include <cstdio>','#include <cstdio>\n#include <initializer_list>')
source=source.replace('(WheelRequest){','WheelRequest{')
driver=(root/'tests/run_detail541.py').read_text('utf8')
driver=driver.replace('/std:c++17','/std:c++20')
exec(driver[driver.index("(out/'test.cpp').write_text"):])
