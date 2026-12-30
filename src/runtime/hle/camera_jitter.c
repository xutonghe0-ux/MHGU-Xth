// Camera hooks for held-R aiming, centered HBG view and event-camera detection.
#include <math.h>
#include <string.h>
#include <stdatomic.h>
#include "../camera_jitter.h"
#include "../config.h"
#include "../hle.h"
#include "../nvn/nvn.h"
#define FN_LOOKAT 0x21c33cu
#define FN_EVENT_LOOKAT 0xb57a10u
static bool readable(uint32_t a,uint32_t n){return a>=0x1000u && a<0xFFFFFFFFu-n && !(a&3);}
#include "mousecam.h"
#include "hbg600.h"
// Advance exactly once per quest update, never once per render pass.
extern bool hbg_scope_held602(void);
static _Thread_local struct {uint32_t cam,h;float ticks;uint64_t start;} view601;
static _Atomic uint32_t center_owner605;
bool hbg_center605(uint32_t hunter){
    return hunter && atomic_load(&center_owner605)==hunter && hbg_scope_held602();
}
extern void quest_bow607(uint32_t,uint32_t);
extern float shoulder_depth675(uint32_t,const float*,const float*);
extern void camera606(uint32_t,uint32_t);
static void quest601(Cpu *c){
    uint32_t cam=c->r[0];
    uint32_t local607=weapon_hunter();
    uint32_t owner609=local607 && readable(cam,0xaa0) && LD32(cam)==MAIN_BASE+0x1730d0cu &&
        LD32(cam+0x85c)==local607 ? local607:0;
    quest_bow607(cam,owner609);
    fnhook_call_original(c,MAIN_BASE+0x2225cu);
    uint32_t h=weapon_hunter(),opt=LD32(0x1a8ca48u);
    camera606(cam,h && readable(cam,0xaa0) && LD32(cam)==MAIN_BASE+0x1730d0cu &&
        LD32(cam+0x85c)==h ? h:0);
    if(!h || !readable(cam,0xaa0) || LD32(cam)!=MAIN_BASE+0x1730d0cu ||
       LD32(cam+0x85c)!=h || LD32(h)!=0x194bdc4u || !(LD8(h+0x2749)&1) ||
       !readable(opt,0x70)){
        atomic_store(&center_owner605,0);
        view601.ticks=0;view601.start=0;return;
    }
    if(view601.cam!=cam || view601.h!=h){view601.ticks=0;view601.start=0;}
    view601.cam=cam;view601.h=h;
    float old=view601.ticks;
    bool aiming=held602(&view601.start,plat_now_ns(),hbg_scope_held602());
    atomic_store(&center_owner605,aiming?h:0);
    view601.ticks=LD8(opt+0x69)==0 ? hbg_ticks601(old,LDF(cam+28),aiming) : 0;
    if((old==0 && view601.ticks>0) || (old>0 && view601.ticks==0))
        LOG("[Xth] HBG602 held-R shoulder=%d tick=%.2f\n",(int)aiming,(double)LDF(cam+28));
}
static void lookat(Cpu *c) {
    uint32_t cam=c->r[1],h=0;
    float eye[3],target[3],pos[3],up[3],a[3],b[3];
    bool changed=false;
    if(readable(cam,0xaa0) && LD32(cam)==MAIN_BASE+0x1730d0cu && cam==view601.cam && view601.ticks>0 &&
       (h=weapon_hunter()) && h==view601.h && h==LD32(cam+0x85c) && LD32(h)==0x194bdc4u && (LD8(h+0x2749)&1)){
        uint32_t mgr=LD32(MAIN_BASE+0x184d750u);
        if(readable(mgr,0x58) && mgr>=0x08000000u && mgr<0xf0000000u && LD32(mgr+0x54)==cam){
            memcpy(eye,G2H(cam+0x40),12);memcpy(target,G2H(cam+0x60),12);
            memcpy(up,G2H(cam+0x50),12);memcpy(pos,G2H(h+0x40),12);
            changed=hbg_view600(eye,target,up,pos,a,b);
            if (changed) {
                float forward[3];
                float length = 0;
                for (int i = 0; i < 3; ++i) {
                    forward[i] = target[i] - eye[i];
                    length += forward[i] * forward[i];
                }
                length = sqrtf(length);
                for (int i = 0; i < 3; ++i) forward[i] /= length;
                float depth = shoulder_depth675(h, pos, forward);
                for (int i = 0; i < 3; ++i)
                    b[i] = pos[i] + forward[i] * depth;
                b[1] += 110.f;
            }
            if(changed){hbg_blend601(eye,target,a,b,view601.ticks);memcpy(G2H(cam+0x40),a,12);memcpy(G2H(cam+0x60),b,12);}
        }
    }
    fnhook_call_original(c,FN_LOOKAT);
    if(changed){memcpy(G2H(cam+0x40),eye,12);memcpy(G2H(cam+0x60),target,12);}
}
static _Atomic uint64_t event_seen542;
bool event_camera542(void){
    uint64_t seen=atomic_load(&event_seen542);
    return seen && plat_now_ns()-seen<160000000ull;
}
static void event_lookat(Cpu *c) {
    atomic_store(&event_seen542,plat_now_ns());
    fnhook_call_original(c,FN_EVENT_LOOKAT);
}
// Optional low-end HUD queries stay inert, matching normal operation before
// the removed opt-in projection jitter test hooks.
bool camjit_latest(CamRecord *out){(void)out;return false;}
bool camjit_get(uint64_t seq,CamRecord *out){(void)seq;(void)out;return false;}
int camjit_menu_cameras(float (*m05)[2],int max){(void)m05;(void)max;return 0;}
void camjit_menu_viewport(int i,float w,float h){(void)i;(void)w;(void)h;}
void camjit_init(void){
    fnhook_set(FN_EVENT_LOOKAT,hle_register("Xth:event_lookat",event_lookat));
    fnhook_set(MAIN_BASE+0x2225cu,hle_register("Xth:quest601",quest601));
    fnhook_set(FN_LOOKAT,hle_register("Xth:lookat",lookat));
}
