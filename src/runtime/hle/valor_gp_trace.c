#ifdef MHGU_GP_DIAGNOSTIC
// Bounded transition-only GP observation; no guest state or timing modifications.
#include "../hle.h"
#include "../config.h"
#include "mousecam.h"
#include <math.h>
#define GP_ACTION 0x139e110u
#define ANIMATION_UPDATE 0xb51a80u
#define MOVE_LIMIT 36u
static unsigned anim_move, anim_motion, anim_rows;
static uint64_t anim_start, anim_last_log;
static double anim_step, anim_advance, anim_stopped_step, anim_speed_step;
static unsigned anim_calls, anim_stopped_calls;
static bool anim_open;
static uint32_t actor;
static unsigned moves, rows;
static uint64_t last_frame, started_ns;
static double elapsed;
static bool observing;
static uint32_t observed_flags;
static unsigned observed_action, observed_group;
static uint64_t began_frame;
static bool summary_open;
static bool gp_action_active;

static void animation_report(uint32_t pl, const char *reason) {
    if (!anim_open) return;
    LOG("[valor-anim400] move=%u fps=%.0f motion=%u motion_now=%u reason=%s wall_ms=%.3f calls=%u step=%.6f advance=%.6f stopped_calls=%u stopped_step=%.6f speed_step=%.6f frame=%.6f speed=%.6f pause=%.6f layer_flags=%08x action=%04x:%04x stage=%u\n",
        anim_move,config_live_fps(),anim_motion,LD16(pl+1204),reason,
        (double)(plat_now_ns()-anim_start)/1000000.0,anim_calls,anim_step,anim_advance,
        anim_stopped_calls,anim_stopped_step,anim_speed_step,LDF(pl+1276),LDF(pl+1292),
        LDF(pl+5872),LD32(pl+1212),LD16(pl+0x2506),LD16(pl+0x250a),LD8(pl+5));
}

static void trace_animation(Cpu *c) {
    uint32_t pl=c->r[0];
    bool local=anim_open && pl==actor && pl==weapon_hunter();
    unsigned motion=local?LD16(pl+1204):0;
    float before=local?LDF(pl+1276):0, step=local?LDF(pl+28):0;
    float speed=local?LDF(pl+1292):0;
    bool stopped=local && (LD32(pl+1212)&0x10);
    fnhook_call_original(c,ANIMATION_UPDATE);
    if (!local) return;
    if (motion!=anim_motion) {
        animation_report(pl,"motion-change");
        anim_open=false;
        return;
    }
    anim_calls++;
    if (isfinite(step) && step>=0 && isfinite(speed)) {
        anim_step+=step; anim_speed_step+=step*speed;
        if (stopped) {anim_stopped_calls++;anim_stopped_step+=step;}
    }
    float after=LDF(pl+1276);
    if (isfinite(before) && isfinite(after)) anim_advance+=after-before;
    uint64_t now=plat_now_ns();
    if ((LD8(pl+1206)&4) || now-anim_start>5000000000ull) {
        animation_report(pl,(LD8(pl+1206)&4)?"animation-finished":"timeout");
        anim_open=false;
    } else if (anim_rows<48 && now-anim_last_log>=100000000ull) {
        animation_report(pl,"sample");anim_rows++;anim_last_log=now;
    }
}

// Called from the existing local-player update, including after a GP action
// has been cancelled and its own callback no longer executes.
void valor_gp_trace_poll(uint32_t pl, int after_update) {
    if (pl==actor && (LD16(pl+0x2506)!=0x10 || LD16(pl+0x250a)!=0x82)) gp_action_active=false;
    if (anim_open && pl==actor && (LD16(pl+0x2506)!=0x10 || LD16(pl+0x250a)!=0x82)) {
        animation_report(pl,"action-exit");anim_open=false;
    }
    if (!summary_open || pl!=actor || moves>MOVE_LIMIT) return;
    uint32_t flags=LD32(pl+0x2510);
    unsigned group=LD16(pl+0x2506), action=LD16(pl+0x250a);
    if (((flags^observed_flags)&0x10) || group!=observed_group || action!=observed_action) {
        LOG("[valor-gp-summary400] move=%u fps=%.0f phase=%s frame=%llu updates=%llu wall_ms=%.3f action=%04x:%04x previous=%04x:%04x flags=%08x:%08x timer=%.6f reason=%s\n",
            moves,config_live_fps(),after_update?"after-player":"before-player",
            (unsigned long long)g_present_count,(unsigned long long)(g_present_count-began_frame),
            (double)(plat_now_ns()-started_ns)/1000000.0,group,action,observed_group,observed_action,
            observed_flags,flags,LDF(pl+0x2528),
            group!=0x10 || action!=observed_action?"action-exit":"flag-edge");
        observed_flags=flags;observed_group=group;observed_action=action;
        // Preserve a definitive completion even when the action callback stops.
        if (group!=0x10 || !((flags)&0x10)) summary_open=false;
    }
}


static void trace_gp(Cpu *c) {
    uint32_t pl=c->r[0], variant=c->r[1];
    bool local=pl==weapon_hunter() && weapon_type()==7;
    unsigned stage=local?LD8(pl+5):0;
    if (local && (actor!=pl || stage==0 || !gp_action_active)) {
        if (anim_open) {animation_report(actor,"next-move");anim_open=false;}
        if (summary_open) valor_gp_trace_poll(pl,0);
        actor=pl; moves++; rows=0; elapsed=0; started_ns=plat_now_ns(); observing=true;
        began_frame=g_present_count; summary_open=false;
    }
    float step=local?LDF(pl+0x1c):0;
    uint32_t before=local?LD32(pl+0x2510):0;
    float timer=local?LDF(pl+0x2528):0;
    double logic=elapsed;
    fnhook_call_original(c,GP_ACTION);
    if (!local) return;
    last_frame=g_present_count;
    gp_action_active=true;
    if (stage==0) {
        observed_flags=LD32(pl+0x2510);
        observed_group=LD16(pl+0x2506);observed_action=LD16(pl+0x250a);
        summary_open=true;
        if (moves<=MOVE_LIMIT) {
            anim_move=moves;anim_motion=LD16(pl+1204);anim_rows=0;
            anim_start=anim_last_log=plat_now_ns();
            anim_step=anim_advance=anim_stopped_step=anim_speed_step=0;
            anim_calls=anim_stopped_calls=0;anim_open=true;
            animation_report(pl,"prepare-start");
        }
    }
    if (isfinite(step) && step>0) elapsed+=step;
    unsigned after_stage=LD8(pl+5);
    uint32_t after=LD32(pl+0x2510);
    float after_timer=LDF(pl+0x2528);
    // Keep the budget for transitions, not the first 24 consecutive frames.
    bool edge=((before^after)&0x10)!=0;
    bool expired=timer>0 && after_timer<=0;
    bool changed_stage=stage!=after_stage;
    if (moves<=MOVE_LIMIT && observing && (rows==0 || edge || expired || changed_stage)) {
        LOG("[valor-gp-boundary] move=%u fps=%.0f frame=%llu variant=%u stage=%u:%u action=%04x:%04x step=%.6f logic=%.6f:%.6f wall_ms=%.3f flags=%08x:%08x timer=%.6f:%.6f edge=%d expire=%d\n",
            moves,config_live_fps(),(unsigned long long)g_present_count,variant,stage,after_stage,
            LD16(pl+0x2506),LD16(pl+0x250a),step,logic,elapsed,
            (double)(plat_now_ns()-started_ns)/1000000.0,before,after,timer,after_timer,edge,expired);
        rows++;
        if (rows>=16 || after_stage==0) observing=false;
    }
}
void valor_gp_trace_init(void) {
    // Always bind: users can change FPS after boot, including from an old 240 setting.
    if (fnhook_set(GP_ACTION,hle_register("valor-gp:boundary-only",trace_gp)))
        LOG("[valor-gp-boundary] fix400 ready: animation speed/pause trace; observation only, 36 moves; GP unchanged\n");
    if (fnhook_set(ANIMATION_UPDATE,hle_register("valor-gp:animation-observe",trace_animation)))
        LOG("[valor-anim400] ready: local preparation only; 100ms samples, max 48 per move; no guest writes\n");
}

#endif
