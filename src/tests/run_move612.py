from pathlib import Path
import os,subprocess
root=Path(__file__).resolve().parents[1]
out=root.parent/'build/test612';out.mkdir(exist_ok=True,parents=True)
m=(root/'runtime/hle/mousecam.c').read_text('utf8')
cfg=(root/'runtime/config_store.c').read_text('utf8')
source=r"""
#include <cassert>
#include <cstdio>
#include <cmath>
#include <cstdint>
#include <cstring>
typedef int SDL_AtomicInt;
#define SDL_GetAtomicInt(a) (*(a))
#define SDL_SetAtomicInt(a,b) (*(a)=(b))
#define get_float(a) 1.f
int preset_behavior_active=1,point611=0,gyro611=0,reverse613=0,reverseY614=0,volume614[2]={16,16},presetY614=0,presetVol614[2]={-1,-1};
enum {SW_OFF556=16};
"""+cfg[cfg.index('static SDL_AtomicInt preset612;'):cfg.index('static void publish_live')]+r"""
enum {PL_AIM_YAW,PL_BOW_YAW,PL_AIM_LEAN,PL_AIM_PITCH,PL_AIM_PITCH2,BTN_A=0,WEAPON_BOW=1,WEAPON_BOWGUN=2};
#define LOCK_MOVE_DEADZONE 3000
#define UNITS_PER_DEG (65536.f/360.f)
#define ST32(p,v) mem[p]=v
#define LD32(p) mem[p]
#define ST16(p,v) mem[p]=v
#define STF(p,v) mem[p]=v
float mem[8];
int kind=2,axes612[4];uint64_t buttons;unsigned act;
struct {float yaw,pitch;} free606={90,12};
int weapon_ranged(unsigned){return kind;}
unsigned weapon_action(unsigned){return act;}
void input_get(uint64_t *b,int32_t *a){*b=buttons;memcpy(a,axes612,sizeof axes612);}
"""+m[m.index('static bool left_stick_active(const int32_t sticks[4]) {'):m.index('}',m.index('static bool left_stick_active(const int32_t sticks[4]) {'))+1]+m[m.index('static void sync606'):m.index('void camera606')]+r"""
int main(){
 for(int i=0;i<=1;i++)for(int j=0;j<=1;j++)for(int k=1;k<=50;k++){
    config_preset612(i,j,k*.1f,k%2,(k+1)%2,0,1);
    assert(config_reverse_y614()==(k+1)%2);assert(config_volume614(0)==0 && config_volume614(1)==1);
    config_toggle_gyro615();assert(config_gyro611()==!j);config_toggle_gyro615();
    assert(config_reverse613()==k%2);
    assert(config_point611()==i && config_gyro611()==j && fabsf(config_gain611()-k*.1f)<.001f);
 }
 config_preset612(-1,-1,1,0,0,-1,-1);assert(!config_gyro611() && !config_point611());
 for(kind=1;kind<=2;kind++)for(int i=0;i<8;i++){
    axes612[0]=int(30000*cos(i*.785398));axes612[1]=int(30000*sin(i*.785398));
    mem[0]=i+1;mem[1]=i+2;sync606(0);assert(mem[0]==i+1 && mem[1]==i+2);
 }
 kind=2;buttons=1;sync606(0);assert(mem[0]==16384);
 buttons=0;axes612[0]=axes612[1]=0;act=0x20010;mem[0]=12;sync606(0);assert(mem[0]==12);
 act=0;sync606(0);assert(mem[0]==16384);
 puts("PASS 612 movement, fire and preset settings");
}
"""
driver=(root/'tests/run_detail541.py').read_text('utf8')
exec(driver[driver.index("(out/'test.cpp').write_text"):])
