// Bow charge shows the native direction guide and arc-shot landing circle.
// main v1.4.0 (fb08f1d20fd1204fe7070672777f869b): uShellPlEffectW10 effect 4 asks
// 0x13b7750 at LR 0x657690; landing effects 5/6/7 ask at LR 0x656ef0.
// The local resource setup also needs slot 2 for styles without a native arc-shot marker.
// Charge level, suppression and collision checks still govern the landing circle.
#include "../hle.h"
#include "mousecam.h"
#include "../config.h"
#include "input.h"
#include <math.h>
#include "reticle_bounds.h"

#define BOW_GUIDE_AIM         0x13b7750u
#define BOW_GUIDE_AIM_LR      0x657690u
#define BOW_LANDING_AIM_LR    0x656ef0u
#define BOW_GUIDE_CHARGING    0x13b93dcu  // pure act_st/act_no query, Bow virtual +0x694
#define BOW_GUIDE_DRAWN_FLAGS 0x2749u
#define BOW_GUIDE_STYLE       0x468818u
#define BOW_LANDING_STYLE_LR  0x656c78u
#define BOW_GUIDE_PARAM       0x47c708u   // (hunter, parameter): native Bow resource parameter accessor

static void bow_landing_style(Cpu *c) {
    uint32_t hunter = c->r[0];
    // This native local-owner check is available before the global player slot is published.
    bool ours = c->r[14] == BOW_LANDING_STYLE_LR && hunter >= 0x08000000u && hunter < 0xf0000000u &&
                !(hunter & 3) && weapon_ranged(hunter) == WEAPON_BOW && (LD32(hunter + 0x13cc) & 1);
    fnhook_call_next(c, BOW_GUIDE_STYLE);
    uint32_t style = c->r[0];
    if (!ours || (style != 2 && style != 3 && style != 5)) return;
    Cpu query = *c;
    query.r[0] = hunter, query.r[1] = 0x1b;
    guest_call(&query, BOW_GUIDE_PARAM);
    if (query.r[0] >= 3) return;  // The native marker-resource table has only three entries.
    c->r[0] = 0;  // Allow only this resource branch; the hunter's actual style stays unchanged.
    LOG("[bow_guide] enabled landing resource for style %u (bow parameter %u)\n", style, query.r[0]);
}

static void bow_guide_visible(Cpu *c) {
    uint32_t hunter = c->r[0];
    bool ours = (c->r[14] == BOW_GUIDE_AIM_LR || c->r[14] == BOW_LANDING_AIM_LR) && hunter &&
                hunter == weapon_hunter() && weapon_ranged(hunter) == WEAPON_BOW;
    fnhook_call_next(c, BOW_GUIDE_AIM);
    // Preserve manual/plugin visibility; only add the local charging guides.
    if (!ours || c->r[0] || !(LD8(hunter + BOW_GUIDE_DRAWN_FLAGS) & 1)) return;
    // guest_call preserves only LR; isolate the query from the next hook's CPU/VFP result.
    Cpu query = *c;
    query.r[0] = hunter;
    guest_call(&query, BOW_GUIDE_CHARGING);
    if (query.r[0]) c->r[0] = 1;
}

extern bool hbg_center605(uint32_t hunter);
static void marker_bounds_fix(Cpu *c) {
    uint32_t viewport=c->r[0],point=c->r[1],caller=c->r[14],strict=c->r[2];
    float margin_x=c->v.f[0],margin_y=c->v.f[1];
    uint64_t held;int32_t axes[4];input_get(&held,axes);
    uint32_t hunter=weapon_hunter();
    bool inspect=viewport>=0x08000000u && viewport<0xefffff80u && point>=0x08000000u && point<0xeffffff0u &&
                 weapon_ranged(hunter) && (held&(1ull<<BTN_R));
    float x=0,y=0,w=0;
    if(inspect) {
        x=LDF(point);y=LDF(point+4);w=LDF(point+12);
    }
    fnhook_call_next(c,0x218dccu);
    // This caller consumes 0x7511a4's fixed 1280x720 UI projection.
    // Compare like units, without touching the render viewport or coordinates.
    if(inspect && caller==0x81e7c0u && strict==0) {
        // This caller passes the same temporary stack vector to the native
        // UI placement routine at 0x81e7f4. Keep depth and the artwork intact.
        if(point==c->r[13] && LD32(hunter)==0x194bdc4u && weapon_drawn()==1 &&
           hbg_center605(hunter) && reticle_center605(&x,&y,w)){
            STF(point,x);STF(point+4,y);
        }
        c->r[0]=reticle_ui_visible(x,y,w,margin_x,margin_y,1280.f,720.f);
    }

}
#include <stdatomic.h>
#include "slash606.h"
extern uint32_t xa_poll604(void);
extern int swipe_drawn601(void);
extern void slash_axes579(uint32_t,int,int*,int*);
static _Atomic uint64_t staged606;
void slash_set606(uint32_t h,int side){
    atomic_store(&staged606,((uint64_t)h<<32)|((xa_poll604()&~3u)|(uint32_t)(side+1)));
}
static void lateral606(Cpu *c){
    uint32_t h=c->r[0],lr=c->r[14];
    uint64_t stage=atomic_load(&staged606);
    if(!h || h!=(stage>>32) || !sector606(lr,(uint32_t)stage,xa_poll604()) ||
       h!=weapon_hunter() || weapon_type()!=7 || !swipe_drawn601() ||
       (LD16(h+0x13f4)&0x120)!=0x120){
        fnhook_call_next(c,0x47f728u);return;
    }
    int x,y,side=(int)(stage&3)-1;
    slash_axes579(h,side,&x,&y);
    uint16_t a=LD16(h+0x140c),m=LD16(h+0x1410);
    ST16(h+0x140c,angle606(x,y));ST16(h+0x1410,side?50:0);
    fnhook_call_next(c,0x47f728u);
    ST16(h+0x140c,a);ST16(h+0x1410,m);
}
void bow_reticle_init(void) {
    if(!fnhook_set_outer(0x47f728u,hle_register("Xth:lateral606",lateral606)))
        LOG("[Xth] lateral606 unavailable\n");
    if(!fnhook_set_outer(0x218dccu,hle_register("reticle:bounds",marker_bounds_fix)))
        LOG("[reticle] low-resolution visibility fix unavailable\n");
    if (!fnhook_set_outer(BOW_GUIDE_AIM, hle_register("bow_guide:visible", bow_guide_visible)))
        LOG("[bow_guide] disabled: native charge-guide hook unavailable\n");
    if (!fnhook_set_outer(BOW_GUIDE_STYLE, hle_register("bow_guide:landing_style", bow_landing_style)))
        LOG("[bow_guide] native landing-resource hook unavailable\n");
}
