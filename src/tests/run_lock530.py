from pathlib import Path
import os,subprocess
root=Path(__file__).resolve().parents[1];out=root.parent/'build/lock-tests';out.mkdir(parents=True,exist_ok=True)
menu=(root/'runtime/hle/mousecam.c').read_text('utf8');touch=(root/'runtime/touch.cpp').read_text('utf8')
code=menu[menu.index('// The native target selector exposes'):menu.index('// Where a locked shot goes:')]
hit=touch[touch.index('static int target_hit530('):touch.index('struct EditorZone {')]
source=r"""
#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <algorithm>
#include "lock_motion530.h"
static int g_lock;void pthread_mutex_lock(int*){}void pthread_mutex_unlock(int*){}
struct Cpu{uint32_t r[16];};
static unsigned char mem[0x80000];
#define LD32(p) (*(uint32_t*)(mem+(p)))
#define LD16(p) (*(uint16_t*)(mem+(p)))
#define LD8(p) (mem[(p)])
#define LDF(p) (*(float*)(mem+(p)))
#define ST32(p,v) (LD32(p)=(uint32_t)(v))
#define G_SENEMY 0x20
#define QC_PLAYER 0x85c
#define ZONE 0x1054
static uint64_t now=1000000000ull;static int mode=1,g_cycle_req,original_calls;
static uint32_t g_lock_en,g_target_id,g_target_hunter;
uint64_t plat_now_ns(){return now;}int config_live_lock_on(){return mode;}
uint32_t weapon_hunter(){return 0x5000;}bool sane(uint32_t p){return p>=0x100 && p<0x70000;}
void fnhook_call_original(Cpu*,uint32_t pc){assert(pc==0x21fec4);++original_calls;}
"""+code+r"""
enum{TZ_TARGET=0};
struct Zones{int n[1];float cx[1][128],cy[1][128];};
struct Rect{float x0,y0,x1,y1;bool in(float x,float y)const{return x>=x0&&x<=x1&&y>=y0&&y<=y1;}};
"""+hit+r"""
int main(){
 Cpu c{};c.r[0]=0x1000;uint32_t cam=c.r[0],a=0x10000,b=0x20000;
 ST32(cam+QC_PLAYER,weapon_hunter());ST32(G_SENEMY,0x4000);
 ST32(0x4000+0x1c,a);ST32(0x4000+0x20,b);
 ST32(a+0x1428,0x35000);ST32(b+0x1428,0x36000);
 LD16(0x35000+0x1b6)=10;LD16(0x36000+0x1b6)=11;
 target_update530(&c);assert(original_calls==1);assert(mousecam_target_slots530()==3);
 assert(mousecam_target_tap530(0));target_update530(&c);assert(LD32(cam+0xa6c)==1);assert(mousecam_target_locked530());
 assert(!mousecam_target_tap530(0));target_update530(&c);assert(LD32(cam+0xa6c)==0);assert(!mousecam_target_locked530());
 assert(mousecam_target_tap530(0));target_update530(&c);
 assert(mousecam_target_tap530(1));target_update530(&c);assert(LD32(cam+0xa6c)==2&&g_lock_en==b);
 assert(mousecam_target_tap530(0));target_update530(&c);assert(LD32(cam+0xa6c)==1&&g_lock_en==a);
 assert(!mousecam_target_tap530(0));target_update530(&c);
 // Several taps before the next native frame still obey A/B identity.
 assert(mousecam_target_tap530(0));assert(mousecam_target_tap530(1));assert(!mousecam_target_tap530(1));
 target_update530(&c);assert(!mousecam_target_locked530()&&LD32(cam+0xa6c)==0);
 assert(mousecam_target_tap530(0));target_update530(&c);g_cycle_req=1;target_update530(&c);
 assert(LD32(cam+0xa6c)==2&&g_lock_en==b);assert(!g_cycle_req);
 assert(!mousecam_target_toggle530());target_update530(&c);assert(!LD32(cam+0xa6c));
 assert(mousecam_target_toggle530());target_update530(&c);assert(LD32(cam+0xa6c)==1);
 // Replacing a pending icon must not select its replacement.
 assert(mousecam_target_tap530(1));ST32(0x4000+0x20,0);target_update530(&c);assert(!mousecam_target_locked530());
 ST32(0x4000+0x20,b);target_update530(&c);
 // Custom native two-enemy list can reverse the icon order.
 LD8(cam+0xa8e)=1;ST32(cam+0xa70,b);ST32(cam+0xa74,a);target_update530(&c);
 assert(mousecam_target_tap530(0));target_update530(&c);assert(g_lock_en==b);
 // Native mode never changes camera angles and only creates one event per stop.
 mode=2;target_update530(&c);assert(!mousecam_target_locked530());
 assert(mousecam_target_tap530(1));target_update530(&c);
 ST32(cam+0x9ec,0x1234);ST32(cam+0x9e8,0x5678);
 for(int i=0;i<4;i++){now+=40000000;LDF(0x35000+0x40)+=10;target_update530(&c);assert(!mousecam_target_center530(true));}
 int centers=0;for(int i=0;i<30;i++){now+=40000000;target_update530(&c);centers+=mousecam_target_center530(true);}
 assert(centers==1);assert(LD32(cam+0x9ec)==0x1234&&LD32(cam+0x9e8)==0x5678);
 now+=40000000;LDF(0x35000+0x40)+=10;target_update530(&c);
 centers=0;for(int i=0;i<10;i++){now+=40000000;target_update530(&c);centers+=mousecam_target_center530(true);}assert(centers==1);
 // The deadlock mode never generates an automatic L.
 mode=1;target_update530(&c);assert(mousecam_target_tap530(0));target_update530(&c);
 for(int i=0;i<10;i++){now+=40000000;LDF(0x36000+0x40)+=i<3?10:0;target_update530(&c);assert(!mousecam_target_center530(true));}
 Zones z{};z.n[0]=2;z.cx[0][0]=z.cx[0][1]=90;z.cy[0][0]=40;z.cy[0][1]=80;
 for(float scale:{.5f,1.f,1.5f,2.5f}){
  Rect rect{10,20,10+100*scale,20+200*scale};
  assert(target_hit530(z,rect,20,20+20*scale)==0);
  assert(target_hit530(z,rect,20,20+180*scale)==1);
  assert(target_hit530(z,rect,-1,20)==-1);
 }
 z.cx[0][1]=180;z.cy[0][1]=40;Rect rect{10,20,210,120};
 assert(target_hit530(z,rect,30,50)==0&&target_hit530(z,rect,190,50)==1);
 // Native alternate icon maps to slot three, not the old first enemy.
 ST32(cam+0xa78,b);ST32(cam+0xa64,3);ST32(cam+0xa6c,0);target_update530(&c);
 assert(mousecam_target_tap530(0));target_update530(&c);assert(LD32(cam+0xa6c)==3&&g_lock_en==b);
 // A busy attack may retry briefly, but expired stop events never leak later.
 target_center_ns530=now;assert(!mousecam_target_center530(false));assert(target_center_ns530==now);
 assert(mousecam_target_center530(true));assert(!mousecam_target_center530(true));
 target_center_ns530=now;now+=300000000;assert(!mousecam_target_center530(true));
 mode=0;target_update530(&c);assert(!mousecam_target_locked530());
 // No target or stale scene must not turn an unrelated tap into a lock.
 now+=300000000;assert(!mousecam_target_slots530());assert(!mousecam_target_locked530());
 LockMotion530 m{};assert(!lock_motion_sample530(&m,1,1,0,0,0,now));
 now+=40000000;assert(!lock_motion_sample530(&m,1,1,10,0,0,now));
 now+=40000000;assert(!lock_motion_sample530(&m,2,2,10,0,0,now));
 now+=250000000;assert(!lock_motion_sample530(&m,2,2,10,0,0,now));
 puts("PASS: A/A cancel, A/B/A switch, quick taps, swipe, controller, stale identity, native order, one L per stop, no stationary repeats, deadlock isolation, moved/scaled hit regions");
}
"""
(out/'test.cpp').write_text(source,'utf8')
vc=r'C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat'
p=subprocess.run(f'call "{vc}" >nul && set',shell=True,capture_output=True,text=True,check=True);env=os.environ.copy()
for line in p.stdout.splitlines():
 k,sep,v=line.partition('=')
 if sep:env[k]=v
env['TEMP']=env['TMP']=str(out)
compiler=Path(next(v for k,v in env.items() if k.lower()=='vctoolsinstalldir'))/'bin/Hostx64/x64/cl.exe'
p=subprocess.run([str(compiler),'/nologo','/std:c++17','/EHsc','/I'+str(root/'runtime'),str(out/'test.cpp'),'/Fe'+str(out/'test.exe'),'/Fo'+str(out/'test.obj')],env=env,capture_output=True)
(out/'compile.log').write_bytes(p.stdout+p.stderr)
if p.returncode:print((p.stdout+p.stderr).decode(errors='replace'))
p.check_returncode();p=subprocess.run([str(out/'test.exe')],capture_output=True)
(out/'result.log').write_bytes(p.stdout+p.stderr);print((p.stdout+p.stderr).decode(errors='replace'));p.check_returncode()

assert 'ready=mode==2 && on' in touch
assert 'if(ready && center)host_input_press("L",2);' in touch
assert 'g_lock_shots = on && mode==1' in touch
assert 'g_lock_follow = on && mode==1' in touch
assert '(lock_on >= 0 && lock_on <= 2)' in touch
config=(root/'runtime/config.c').read_text('utf8')
assert 'Off|false|no|0,Deadlock|On|true|yes|1,Native|2' in config
print('PASS: native mode excludes continuous follow and auto-aim; old On/Off layouts migrate')
