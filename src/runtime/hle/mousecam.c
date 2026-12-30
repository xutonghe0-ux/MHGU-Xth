#include <string.h>
#include "scope_drag_math.h"
// Mouse look on the hunt camera's own angles, not through the right stick. The stick turns the camera at a speed
// (past a round dead zone of about 39% tilt, faster with more tilt), so a mouse fed into it can't make small precise
// turns; here each count moved turns the camera by a fixed angle (MOUSECAM_DEG_PER_COUNT x [Mouse]
// MouseSensitivity), as in a PC game.
//
// The quest camera (uQuestCamera, 0xb00 bytes) keeps its angles as 16-bit units (0x10000 = a full turn): +0x9e8 /
// +0x9ec the pitch / yaw it heads for, +0x9e0 / +0x9e4 where it is (smoothed toward those each update), +0x9d8 /
// +0x9dc the angles the eye is placed by (the smoothed ones, the pitch then lifted off the ground). The stick handler
// (main+0x255CC; r0 = the camera, r1 = the game's invert option: bit 0 up / down, bit 1 left / right, from options
// byte +0x64, copied to +0x97c, or +0x980's for the second camera type) adds the stick's turn to +0x9e8 / +0x9ec,
// pitch clamped to +-0x3f00 (89 degrees). The game calls it only while the player may turn the camera (not in
// cutscenes, menus, while carving...), so it is hooked: after it, the mouse's movement since the last update goes to
// both the heading and the smoothed angles (no smoothing lag), with the game's invert option.
//
// While aiming (the Bow's R, a Bowgun's aim...) the stick turns the hunter instead and the camera follows: the
// handler isn't called, the hunter's turn is applied by 0x4a1738 (r0 = the player, r1 = which weapon's aim), to the
// hunter's yaw +0x14a0 and aim pitch +0x14b8 / +0x14bc (a float, -100 to 100; +0x2714, 16-bit units, for mode 1). The
// aim camera (0x227870) takes +0x96c from that yaw and +0x968 from that pitch, spread over its aim limits (camera
// parameters 0x1d up and 0x1e down, degrees), and steps its own eye angles toward them. So 0x4a1738 is hooked
// too, gated by the native aiming query and with the aiming invert option (options byte +0x66).
//
// Where neither runs (villages, whose camera doesn't turn, or other cameras) host_input.c gives the mouse to the
// right stick as before (mousecam_active).
//
// The lock-on (runtime/touch.cpp: the target icon, a long press on L, a controller's right stick click): in the same
// hook, the camera turns toward the nearest large monster every update, eased, as in the newer games. The camera's
// yaw unit u looks along (x, z) = (-sin, -cos)(u * 2 pi / 0x10000) (measured on a Galaxy S25: the eye +0x40 toward the
// target point +0x60); its pitch is positive looking up. Only a monster in the hunter's zone of the map counts (+0x1054
// of each: the game's own "(Diff Area)"), or the camera would stare at a wall. Monsters: sEnemy (0x1a51fe0) +0x1c, ten slots; each
// one's status block (+0x1428) has its place at +0x40 and a network id at +0x1b6 (a large monster's below 10000).
//
// A shot with the lock-on on goes to the monster: arrows and shells leave along the hunter's heading (hunter +0x14a0, in
// the camera's units; (x, z) = (sin, cos); written, the hunter turns at once; +0xfec and +0x2ee4 are copies of it; its
// place is at +0xa0; measured on a Motorola g06). An unaimed fire press turns toward the monster for that shot;
// manual aiming retains the player's direction unless PersistentLockOn is enabled.
//
// A bow's charge from normal stance is redirected until its release. Bowguns redirect only unaimed shots;
// their unaimed shells stay level. Without persistent tracking, manual aim and styles keep their own direction.
#include <math.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>

#include "../config.h"
#include "../hle.h"
#include "input.h"
#include "mousecam.h"
#include "../lock_motion530.h"
#include "hbg603.h"

#define FN_CAMERA_STICK 0x2255ccu  // uQuestCamera's right stick handler: r0 = the camera, r1 = the invert bits
#define FN_AIM_TURN     0x4a1738u  // the hunter's turn while aiming: r0 = the player, r1 = the mode
#define FN_AIMING       0x4a05b8u  // the aim camera's own action query: (hunter, 1, 0), not merely an aim-turn call
#define FN_BOW_CHARGING 0x13b93dcu // pure Bow action query, also used by the native yellow-guide gate
#define FN_BOW_AIM_LIMIT 0x13b8fa4u // (hunter, 0=up/1=down), s0=degrees from the current Bow action's resource
#define FN_CAM_PARAM    0x21eadcu  // (camera, parameter): s0 = the camera's parameter
#define G_OPTIONS       0x1a8ca48u  // the game's options object *
#define OPT_AIM_INVERT  0x66u      // options byte: the invert bits while aiming
#define QC_PLAYER       0x85cu
#define QC_EYE_PITCH    0x9d8u
#define QC_EYE_YAW      0x9dcu
#define QC_PITCH_NOW    0x9e0u
#define QC_YAW_NOW      0x9e4u
#define QC_PITCH_TO     0x9e8u
#define QC_YAW_TO       0x9ecu
#define QC_PARAM_AIM_UP   0x1du
#define QC_PARAM_AIM_DOWN 0x1eu
#define PL_AIM_YAW      0x14a0u
#define PL_BOW_YAW      0xfecu     // Bow charge/shot handlers restore the facing from this saved yaw
#define PL_AIM_PITCH    0x14b8u    // (the float, and +4 the copy the camera reads)
#define PL_AIM_PITCH2   0x14bcu
#define PL_AIM_LEAN     0x2714u    // (mode 1's pitch: 16-bit units, +-AIM_LEAN_MAX)
#define AIM_LEAN_MAX    0x2000
#define AIM_PITCH_MAX   100.0f
#define UNITS_PER_DEG   (65536.0f / 360.0f)
#define UNITS_PER_RAD   (65536.0f / (2.0f * 3.14159265f))
#define PITCH_MAX       0x3f00     // (the stick handler's clamp)
#define MOUSECAM_DEG_PER_COUNT 0.08f
#define ACTIVE_NS 200000000ull     // the handler ran this recently: the mouse is the camera's

static pthread_mutex_t g_lock = PTHREAD_MUTEX_INITIALIZER;
static float g_dx, g_dy;           // counts moved since the handler last ran (x right, y down)
static int g_cycle_req;            // (host thread) lock-on targets asked for, taken one per hunt camera update
static volatile uint64_t g_seen_ns;  // when a handler last ran
static float g_rest_yaw, g_rest_pitch;  // (the fractions of a unit left over, so slow movements add up)
static float g_trail_dx, g_trail_dy;    // (counts a smoothing setting still holds back)
static int g_log_on = -1;               // MHGU_MOUSECAM_LOG=1: every turn applied, with the camera's angles
static bool g_last_aim;                 // (the last turn went to the aiming hunter)
static uint32_t g_cam;             // (the game's thread) the camera the stick handler last had
static uint32_t g_stick_runs;      // (the game's thread) how many times it ran
static uint32_t g_aim_hunter, g_aim_action;
static uint64_t g_aim_seen_ns;

static bool sane(uint32_t a);
// Independent angle inbox: only the aiming finger submits elevation. Use the
// game's encoded pitch as the source of truth, not the mirrored float fields.
static float elevation_pending, bow_yaw_pending;
static struct Bow607 {uint32_t h; uint64_t ns; float x,y; bool aim;} screen607;
void bow_screen607(uint32_t h,float x,float y,bool aim){
    if(!h || !isfinite(x) || !isfinite(y))return;
    pthread_mutex_lock(&g_lock);
    uint64_t now=plat_now_ns();
    if(h!=screen607.h || now-screen607.ns>150000000ull)screen607=(struct Bow607){0};
    screen607.h=h;screen607.ns=now;screen607.x+=x;screen607.y+=y;screen607.aim|=aim;
    pthread_mutex_unlock(&g_lock);
}
static _Thread_local uint32_t native607,normalInvert607;
#include "free606.h"
extern bool hbg_scope_held602(void);
static _Thread_local Free606 free606;
#include "aim611.h"
static _Thread_local Anchor611 anchor611;
static struct {uint32_t cam,h; float mx,my,u,v,gx,gy;uint64_t time;bool tap;} inbox611;
static bool target611(uint32_t,float*,float*,uint32_t*,uint32_t*);
void projection611(uint32_t cam,float x,float y){
    if(!(fabsf(x)>.05f && fabsf(y)>.05f && fabsf(x)<100 && fabsf(y)<100))return;
    pthread_mutex_lock(&g_lock);inbox611.cam=cam;inbox611.mx=fabsf(x);inbox611.my=fabsf(y);pthread_mutex_unlock(&g_lock);
}
static void owner611(uint32_t h){
    uint64_t now=plat_now_ns();
    if(inbox611.h!=h || now-inbox611.time>150000000ull){
        inbox611.gx=inbox611.gy=0;inbox611.tap=false;
    }
    inbox611.time=now;inbox611.h=h;
}
void point611_add(uint32_t h,float u,float v){
    if(!(u>=0 && u<=1 && v>=0 && v<=1))return;
    pthread_mutex_lock(&g_lock);owner611(h);
    inbox611.tap=true;inbox611.u=u;inbox611.v=v;
    pthread_mutex_unlock(&g_lock);
}
void gyro611_add(uint32_t h,float x,float y){
    if(!isfinite(x)||!isfinite(y))return;
    pthread_mutex_lock(&g_lock);owner611(h);inbox611.gx+=x;inbox611.gy+=y;pthread_mutex_unlock(&g_lock);
}
static float gunX606,gunY606;
static uint32_t gunOwner606;
static uint64_t gunTime606;
void drag606(uint32_t h,float x,float y){
    if(weapon_ranged(h)!=WEAPON_BOWGUN && !(scope611(h) && (config_point611() || config_gyro611() || (config_live_lock_on()==1 && mousecam_target_locked530())))){reticle_bow_drag_add(x,y);return;}
    if(!isfinite(x)||!isfinite(y))return;
    pthread_mutex_lock(&g_lock);
    uint64_t now=plat_now_ns();
    if(h!=gunOwner606 || now-gunTime606>150000000ull)gunX606=gunY606=0;
    gunOwner606=h;gunTime606=now;gunX606+=x;gunY606+=y;
    pthread_mutex_unlock(&g_lock);
}
static bool left_stick_active(const int32_t sticks[4]);
static void sync606(uint32_t h){
    // The native movement controller also uses PL_AIM_YAW for walking.
    // Keep the camera independent; hand heading back to locomotion until fire.
    uint64_t keys;int32_t axes[4];input_get(&keys,axes);
    bool gun=weapon_ranged(h)==WEAPON_BOWGUN;
    bool walking=left_stick_active(axes) || weapon_action(h)==0x20010u;
    bool writeHeading=!walking || (gun && (keys&(1ull<<BTN_A)));
    float p=free606.pitch;
    // Use the same angular scale on both sides of horizontal for guns.
    // The old negative branch amplified depression by 1.5x.
    static uint64_t lastShot;
    if(gun && p<0 && (keys&(1ull<<BTN_A)) && plat_now_ns()-lastShot>180000000ull){
        lastShot=plat_now_ns();
        LOG("[Xth] aim672 pitch=%.2f action=%x shell=%u loaded=%u\n",
            (double)p,weapon_action(h),LD32(h+0x2b78u),(LD32(h+0x2b80u)>>16)&255);
    }
    if(writeHeading)ST32(h+PL_AIM_YAW,(uint16_t)lrintf(free606.yaw*UNITS_PER_DEG));
    ST16(h+PL_AIM_LEAN,(uint16_t)lrintf(p*UNITS_PER_DEG));
    bool bow=weapon_ranged(h)==WEAPON_BOW;
    if(bow && writeHeading)ST32(h+PL_BOW_YAW,LD32(h+PL_AIM_YAW));
    float normalized=bow?p*(100.f/60.f):p*(100.f/45.f);
    STF(h+PL_AIM_PITCH,normalized);STF(h+PL_AIM_PITCH2,normalized);
}
void camera606(uint32_t cam,uint32_t h){
    pthread_mutex_lock(&g_lock);
    float x=gunX606,y=gunY606;
    if(h!=gunOwner606 || plat_now_ns()-gunTime606>150000000ull)x=y=0;
    gunX606=gunY606=0;
    float mx=inbox611.cam==cam?inbox611.mx:1.f,my=inbox611.cam==cam?inbox611.my:1.75f;
    float gx=inbox611.gx,gy=inbox611.gy,u=inbox611.u,v=inbox611.v;
    bool tap=inbox611.tap,fresh=inbox611.h==h && plat_now_ns()-inbox611.time<=150000000ull;
    inbox611.gx=inbox611.gy=0;inbox611.tap=false;
    pthread_mutex_unlock(&g_lock);
    uint64_t buttons;int32_t axes[4];input_get(&buttons,axes);
    bool scope=h && scope611(h);
    bool bow=h && weapon_ranged(h)==WEAPON_BOW;
    float lineX=0,lineY=0;uint32_t en=0,id=0;
    bool tether=scope && target611(h,&lineX,&lineY,&en,&id);
    if(!h || !weapon_ranged(h) || (bow && !scope) ||
       !manual606(hbg_scope_held602(),weapon_drawn()==1,(buttons&(1ull<<BTN_B))!=0,tether?0:axes[2],tether?0:axes[3])){
        free606=(Free606){0};anchor611=(Anchor611){0};return;
    }
    if(free606.h!=h || free606.cam!=cam){free606=(Free606){0};anchor611=(Anchor611){0};}
    if(!fresh || !scope || !config_point611())tap=false;
    if(!fresh || !scope || !config_gyro611())gx=gy=0;
    if(tether){
        float dt=LDF(cam+28);
        if(dt>0 && dt<=6){
            x-=stick611(axes[2])*dt*2.5f*config_live_scope_x();
            y+=stick611(axes[3])*dt*1.5f*config_live_scope_y();
        }
    }
    if(!tether)anchor611=(Anchor611){0};
    if(!free606.h && !x && !y && !tap && !gx && !gy && !tether)return;
    uint32_t opt=LD32(G_OPTIONS);
    if(sane(opt) && (LD8(opt+OPT_AIM_INVERT)&2))x=-x;
    float e[3],t[3],pos[3];
    memcpy(e,G2H(cam+0x40),12);memcpy(t,G2H(cam+0x60),12);memcpy(pos,G2H(h+0x40),12);
    float pitch=free606.h?free606.pitch:atan2f(t[1]-e[1],hypotf(t[0]-e[0],t[2]-e[2]))*57.29578f;
    float yaw=free606.h?free606.yaw:atan2f(t[0]-e[0],t[2]-e[2])*57.29578f;
    if(tap)ray611(u,v,mx,my,pitch,&x,&y);
    float ax=yaw+x+gx,ay=pitch+y+gy;
    if(tether)relative611(&anchor611,h,en,id,lineX,lineY,mx,my,&ax,&ay);
    if(!orbit606(e,t,pos,&free606,remainderf(ax-yaw,360.f),ay-pitch)){
        free606=(Free606){0};anchor611=(Anchor611){0};return;
    }
    if(!free606.h)LOG("[Xth] free aim 606 action=%x\n",weapon_action(h));
    free606.h=h;free606.cam=cam;sync606(h);
    memcpy(G2H(cam+0x40),e,12);memcpy(G2H(cam+0x60),t,12);
}
void reticle_bow_drag_add(float yaw_degrees, float pitch_degrees) {
    if(!isfinite(yaw_degrees) || !isfinite(pitch_degrees)) return;
    pthread_mutex_lock(&g_lock);
    bow_yaw_pending+=yaw_degrees;elevation_pending+=pitch_degrees;
    pthread_mutex_unlock(&g_lock);
}
void reticle_lift_add(float degrees) {
    if (!isfinite(degrees)) return;
    pthread_mutex_lock(&g_lock);
    elevation_pending += degrees;
    pthread_mutex_unlock(&g_lock);
}
void reticle_lift_update(Cpu *context, uint32_t player) {
    pthread_mutex_lock(&g_lock);
    float change = elevation_pending, yaw_change = bow_yaw_pending;
    elevation_pending = bow_yaw_pending = 0;
    pthread_mutex_unlock(&g_lock);
    uint32_t owner607=native607;native607=0;
    if (!player || (!change && !yaw_change) || !weapon_ranged(player)) return;
    // Ask the game's actual aim predicate using a copied CPU context. The generic
    // mousecam timestamp is also refreshed by aim_turn and cannot reject aiming.
    Cpu probe = *context;
    probe.r[0] = player;
    probe.r[1] = 1;
    probe.r[2] = 0;
    guest_call(&probe, FN_AIMING);
    static uint64_t accepted, rejected, reported;
    uint64_t held;
    int32_t axes[4];
    input_get(&held, axes);
    unsigned action = weapon_action(player);
    unsigned group = action >> 16, number = action & 65535u;
    bool heavy_crouch = weapon_type() == 4 && weapon_drawn() == 1 && group == 0x10 &&
        (number == 26 || number == 28 || number == 29 || number == 33 || number == 98);
    // After leaving HBG crouch, the game can keep the standing action
    // 0001:0000 while R is held and FN_AIMING remains false (user log).
    // Only admit that neutral pose with the weapon drawn; do not latch a
    // crouch episode across release, sheathing, rolls or other actions.
    bool heavy_standing = weapon_type() == 4 && group == 1 && number == 0 && weapon_drawn() == 1;
    // Bow actions observed with held-R elevation in the user repro are not
    // reported by FN_AIMING. Keep this weapon-specific and drawn-only.
    bool bow_held_pose = weapon_ranged(player) == WEAPON_BOW && weapon_drawn() == 1 &&
        ((group == 1 && number == 0) ||
         (group == 2 && (number == 0 || number == 2 || number == 13)) ||
         (group == 0x10 && (number == 0 || number == 2 || number == 3 ||
                           number == 11 || number == 12 || number == 13 ||
                           number == 20 || number == 37 || number == 53)));
    // Light bowgun neutral quick-aim is not reported by FN_AIMING in the user log.
    // Match the actual light-bowgun vtable, drawn weapon and held R below.
    bool light_neutral = LD32(player)==0x194c694u && weapon_drawn()==1 && group==1 && number==0;
    bool known_held_aim = (held & (1ull << BTN_R)) &&
        ((group == 1 && number >= 45 && number <= 48) || (group == 2 && number == 16) || heavy_crouch || heavy_standing || light_neutral || bow_held_pose);
    // The query returns zero for the quick-aim actions observed on V2408A.
    // Held R + a known aiming action is independent evidence, without camera timestamps.
    bool bow607=owner607==player && weapon_ranged(player)==WEAPON_BOW && weapon_drawn()==1;
    const bool aim = probe.r[0] != 0 || known_held_aim || bow607;
    if (aim) accepted++; else rejected++;
    uint64_t now = plat_now_ns();
    if (now - reported >= 2000000000ull) {
        LOG("[reticle-lift] applied %llu rejected %llu, action %08x native-aim %u delta %.3f\n",
            (unsigned long long)accepted, (unsigned long long)rejected,
            action, probe.r[0] != 0, change);
        reported = now;
    }
    if (!aim) return;
    if (weapon_ranged(player) == WEAPON_BOW) {
        // Bow mode 3 owns normalized pitch; its action handlers regenerate lean
        // from that value using 60 degrees, unlike bowgun mode 1's lean source.
        float up, down;
        Cpu limits = *context;
        limits.r[0] = player; limits.r[1] = 0;
        guest_call(&limits, FN_BOW_AIM_LIMIT); up = limits.v.f[0];
        limits = *context; limits.r[0] = player; limits.r[1] = 1;
        guest_call(&limits, FN_BOW_AIM_LIMIT); down = limits.v.f[0];
        if (!isfinite(up) || !isfinite(down) || up <= 0 || down <= 0 || up > 180 || down > 180) return;
        if(yaw_change) {
            uint32_t options=LD32(G_OPTIONS);
            if(sane(options) && (LD8(options+OPT_AIM_INVERT)&2)) yaw_change=-yaw_change;
            uint32_t heading=(LD32(player+PL_AIM_YAW)+(int32_t)lrintf(yaw_change*UNITS_PER_DEG))&0xffffu;
            ST32(player+PL_AIM_YAW,heading);
            ST32(player+PL_BOW_YAW,heading);
        }
        float pitch = LDF(player + PL_AIM_PITCH);
        if (!isfinite(pitch)) pitch = 0;
        pitch = fminf(100.f, fmaxf(-100.f, pitch));
        float degrees = pitch * (pitch >= 0 ? up : down) / 100.f;
        degrees = fminf(up, fmaxf(-down, degrees + change));
        pitch = degrees * 100.f / (degrees >= 0 ? up : down);
        STF(player + PL_AIM_PITCH, pitch);
        STF(player + PL_AIM_PITCH2, pitch);
        ST16(player + PL_AIM_LEAN, (uint16_t)(int16_t)lrintf(pitch * .6f * UNITS_PER_DEG));
        return;
    }
    if(LD32(player)==0x194bdc4u && yaw_change!=0){
        if(!(held & (1ull<<BTN_R)) || weapon_drawn()!=1)return;
        uint32_t options=LD32(G_OPTIONS);
        bool inverse=sane(options) && (LD8(options+OPT_AIM_INVERT)&2);
        int32_t turn=hbg_turn603(yaw_change,inverse);
        if(turn){
            ST32(player+PL_AIM_YAW,hbg_yaw603(LD32(player+PL_AIM_YAW),turn));
            // Match aim_turn, but never feed the delta through take_turn or the right stick too.
            uint32_t cam=g_cam;
            if(sane(cam) && LD32(cam+QC_PLAYER)==player)
                ST32(cam+QC_EYE_YAW,hbg_yaw603(LD32(cam+QC_EYE_YAW),turn));
        }
        if(!change)return;
    }
    double angle = (int16_t)LD16(player + PL_AIM_LEAN) * (360.0 / 65536.0) + change;
    if (angle < -30.0) angle = -30.0;
    if (angle > 45.0) angle = 45.0;
    float normalized = (float)(angle * (100.0/45.0));
    STF(player + PL_AIM_PITCH, normalized);
    STF(player + PL_AIM_PITCH2, normalized);
    ST16(player + PL_AIM_LEAN, (uint16_t)(int16_t)lrint(angle * (65536.0/360.0)));
}

static bool sane(uint32_t a) { return a >= 0x08000000u && a < 0xF0000000u && !(a & 3); }

bool mousecam_active(void) {
    uint64_t seen = g_seen_ns;
    return seen && plat_now_ns() - seen < ACTIVE_NS;
}

bool mousecam_hunter_aiming(uint32_t hunter) {
    uint64_t seen = __atomic_load_n(&g_aim_seen_ns, __ATOMIC_ACQUIRE);
    if (!seen || !hunter || hunter != __atomic_load_n(&g_aim_hunter, __ATOMIC_RELAXED) ||
        plat_now_ns() - seen >= 150000000ull) return false;
    unsigned action = weapon_action(hunter);
    // Recoil keeps the scope open briefly without calling the aim handler. A common idle/roll/knockback ends it.
    return action == __atomic_load_n(&g_aim_action, __ATOMIC_RELAXED) || (action >> 16 & 0x7fff) == 0x10;
}

void mousecam_add(float dx, float dy) {
    pthread_mutex_lock(&g_lock);
    g_dx += dx, g_dy += dy;
    pthread_mutex_unlock(&g_lock);
}

void mousecam_target_cycle(int dir) {
    pthread_mutex_lock(&g_lock);
    if(dir<0){if(g_cycle_req>-8)--g_cycle_req;}else if(g_cycle_req<8)++g_cycle_req;  // (no runaway: a queued tap each is a target)
    pthread_mutex_unlock(&g_lock);
}

static int clamp_pitch(int p) { return p < -PITCH_MAX ? -PITCH_MAX : p > PITCH_MAX ? PITCH_MAX : p; }
static struct { uint32_t hunter; float yaw, pitch; uint64_t time; } normal_gyro_pending;
void normal_gyro_add(uint32_t hunter, float yaw, float pitch) {
    pthread_mutex_lock(&g_lock);
    uint64_t now = plat_now_ns();
    if (normal_gyro_pending.hunter != hunter || now - normal_gyro_pending.time > 100000000ull)
        normal_gyro_pending.yaw = normal_gyro_pending.pitch = 0;
    normal_gyro_pending.hunter = hunter;
    normal_gyro_pending.yaw += yaw;
    normal_gyro_pending.pitch += pitch;
    normal_gyro_pending.time = now;
    pthread_mutex_unlock(&g_lock);
}

// A screen drag belongs to one quest camera update, independent of the charge finger.
void quest_bow607(uint32_t cam,uint32_t h){
    pthread_mutex_lock(&g_lock);
    struct Bow607 b=screen607;screen607=(struct Bow607){0};
    float gyro_yaw = normal_gyro_pending.yaw, gyro_pitch = normal_gyro_pending.pitch;
    bool gyro_fresh = h && normal_gyro_pending.hunter == h &&
        plat_now_ns() - normal_gyro_pending.time <= 100000000ull;
    normal_gyro_pending.yaw = normal_gyro_pending.pitch = 0;
    pthread_mutex_unlock(&g_lock);
    if (gyro_fresh && config_normal_gyro() && !scope611(h) && !weapon_aiming(h) && !LD8(cam+0xa98)) {
        int yaw = hbg_turn603(gyro_yaw, false);
        int pitch = hbg_turn603(gyro_pitch, false);
        int to = (int16_t)LD32(cam+QC_PITCH_TO);
        int next = clamp_pitch(to+pitch);
        ST32(cam+QC_YAW_NOW, hbg_yaw603(LD32(cam+QC_YAW_NOW), yaw));
        ST32(cam+QC_YAW_TO, hbg_yaw603(LD32(cam+QC_YAW_TO), yaw));
        ST32(cam+QC_PITCH_NOW, (uint16_t)clamp_pitch((int16_t)LD32(cam+QC_PITCH_NOW)+next-to));
        ST32(cam+QC_PITCH_TO, (uint16_t)next);
    }
    if(!h || b.h!=h || (!b.x && !b.y) || plat_now_ns()-b.ns>150000000ull ||
       weapon_ranged(h)!=WEAPON_BOW || weapon_drawn()!=1)return;
    bool native=LD8(cam+0xa98)!=0;
    bool aim=native || b.aim;
    float gain=config_live_touch_camera()*config_live_mouse_sensitivity();
    float dx=-b.x*gain*(aim?230.f*config_live_scope_x():92.f);
    float dy=-b.y*gain*92.f*config_live_mouse_sensitivity_y()*(aim?config_live_scope_y():1.f);
    if(config_live_mouse_invert_y())dy=-dy;
    uint32_t opt=LD32(G_OPTIONS);
    unsigned inv=aim && sane(opt)?LD8(opt+OPT_AIM_INVERT):normalInvert607;
    if(inv&1)dy=-dy;
    if(native){
        native607=h;reticle_bow_drag_add(dx,dy);return;
    }
    int yaw=hbg_turn603(dx,(inv&2)!=0),pitch=hbg_turn603(dy,false);
    int to=(int16_t)LD32(cam+QC_PITCH_TO),next=clamp_pitch(to+pitch);
    ST32(cam+QC_YAW_NOW,hbg_yaw603(LD32(cam+QC_YAW_NOW),yaw));
    ST32(cam+QC_YAW_TO,hbg_yaw603(LD32(cam+QC_YAW_TO),yaw));
    ST32(cam+QC_PITCH_NOW,(uint16_t)clamp_pitch((int16_t)LD32(cam+QC_PITCH_NOW)+next-to));
    ST32(cam+QC_PITCH_TO,(uint16_t)next);
}


bool touch_lock_active(void);  // (runtime/touch.cpp: the lock-on is on and the player is not turning the camera)
bool touch_lock_on(void);      // (the lock-on is on, whatever the camera is doing)
#define ZONE       0x1054u       // (u8, of a hunter and of a monster: which zone of the map it is in)
#define MUZZLE_Y   110.0f        // (a shot leaves this far above the hunter's feet)
#define PL_PLACE   0xa0u
#define SHOT_NS    400000000ull  // (the fire button let go: the shot may leave a little later, on a bow always)
#define BOW_DRAG_NS 150000000ull // allow the charge action to start; never replay an old drag after a pause
#define LOCK_MOVE_DEADZONE 3000  // match host_input.c's per-axis gamepad drift filter
#define G_SENEMY 0x1a51fe0u
#define LOCK_TAU 0.12f       // seconds for the camera to turn ~63% of the way to the monster (eased)
#define LOCK_RANGE 6000.0f   // (a monster farther away from the hunter than this is not followed)
#define LOCK_HEIGHT 90.0f    // (the camera aims this far above the monster's feet)
#define LOCK_NEAR0 120.0f    // closer than this (under the monster) the camera holds its heading,
#define LOCK_NEAR1 380.0f    // farther than this the full follow (eased between)

// The touch owner is separate from ordinary camera movement. A serial guards against a cancel or
// a new finger arriving while a native action query runs. The game thread alone writes hunter angles.
static struct {
    uint32_t hunter;
    int type;
    bool held, manual;
    uint64_t serial, moved_ns, ended_ns, charge_ns;
    float dx, dy, yaw_rest;
} g_bow_drag;

static void bow_drag_clear(void) {  // g_lock held
    uint64_t serial = g_bow_drag.serial + 1;
    memset(&g_bow_drag, 0, sizeof g_bow_drag);
    g_bow_drag.serial = serial;
}

void mousecam_bow_drag_reset(void) {
    pthread_mutex_lock(&g_lock);
    bow_drag_clear();
    pthread_mutex_unlock(&g_lock);
}

void mousecam_bow_drag_begin(uint32_t hunter, int type) {
    pthread_mutex_lock(&g_lock);
    bow_drag_clear();
    if (sane(hunter) && (type == 0 || type == 1)) {
        g_bow_drag.hunter = hunter, g_bow_drag.type = type, g_bow_drag.held = true;
    }
    pthread_mutex_unlock(&g_lock);
}

void mousecam_bow_drag_add(float dx, float dy) {
    if (!isfinite(dx) || !isfinite(dy) || (dx == 0 && dy == 0)) return;
    pthread_mutex_lock(&g_lock);
    if (g_bow_drag.hunter && g_bow_drag.held) {
        uint64_t now = plat_now_ns();
        if (now - g_bow_drag.moved_ns >= BOW_DRAG_NS) g_bow_drag.dx = g_bow_drag.dy = 0;
        g_bow_drag.dx += dx, g_bow_drag.dy += dy, g_bow_drag.moved_ns = now;
    }
    pthread_mutex_unlock(&g_lock);
}

void mousecam_bow_drag_end(bool cancel) {
    pthread_mutex_lock(&g_lock);
    if (cancel) bow_drag_clear();
    else if (g_bow_drag.held) g_bow_drag.held = false, g_bow_drag.ended_ns = plat_now_ns();
    pthread_mutex_unlock(&g_lock);
}

static bool bow_drag_manual(uint32_t hunter) {
    pthread_mutex_lock(&g_lock);
    uint64_t since = g_bow_drag.held ? g_bow_drag.charge_ns : g_bow_drag.ended_ns;
    bool manual = hunter && hunter == g_bow_drag.hunter && g_bow_drag.manual &&
                  since && plat_now_ns() - since < SHOT_NS;
    pthread_mutex_unlock(&g_lock);
    return manual;
}

void mousecam_bow_charge_tick(Cpu *c) {
    pthread_mutex_lock(&g_lock);
    uint32_t h = g_bow_drag.hunter;
    int type = g_bow_drag.type;
    uint64_t serial = g_bow_drag.serial;
    pthread_mutex_unlock(&g_lock);
    if (!h) return;

    uint64_t buttons;
    int32_t sticks[4];
    input_get(&buttons, sticks);
    bool valid = h == weapon_hunter() && weapon_ranged(h) == WEAPON_BOW &&
                 weapon_bow_type() == type && weapon_drawn() == 1 &&
                 !(buttons & ((1ull << BTN_A) | (1ull << BTN_B) | (1ull << BTN_Y)));
    bool charging = false;
    float up = 0, down = 0;
    if (valid) {
        // A native call may change all CPU/VFP registers. Neither query may alter the surrounding hook's result.
        Cpu query = *c;
        query.r[0] = h, query.r[1] = 1, query.r[2] = 0;
        guest_call(&query, FN_AIMING);
        valid = !query.r[0];  // a manually opened aim mode keeps the existing aim/lock path
        if (valid) {
            query = *c;
            query.r[0] = h;
            guest_call(&query, FN_BOW_CHARGING);
            charging = query.r[0] != 0;
            if (charging) {
                query = *c;
                query.r[0] = h, query.r[1] = 0;
                guest_call(&query, FN_BOW_AIM_LIMIT);
                up = query.v.f[0];
                query = *c;
                query.r[0] = h, query.r[1] = 1;
                guest_call(&query, FN_BOW_AIM_LIMIT);
                down = query.v.f[0];
                valid = isfinite(up) && isfinite(down) && up > 0 && down > 0 && up <= 180 && down <= 180;
            }
        }
    }
    pthread_mutex_lock(&g_lock);
    if (serial != g_bow_drag.serial) { pthread_mutex_unlock(&g_lock); return; }
    uint64_t now = plat_now_ns();
    if (!valid || (!g_bow_drag.held && now - g_bow_drag.ended_ns >= SHOT_NS)) {
        bow_drag_clear();
        pthread_mutex_unlock(&g_lock);
        return;
    }
    if (now - g_bow_drag.moved_ns >= BOW_DRAG_NS) g_bow_drag.dx = g_bow_drag.dy = 0;
    if (!charging) {
        // After a real charge, do not carry a release/recovery drag into a later charge.
        if (g_bow_drag.charge_ns) g_bow_drag.dx = g_bow_drag.dy = 0;
        if (g_bow_drag.held && g_bow_drag.charge_ns && now - g_bow_drag.charge_ns >= SHOT_NS) bow_drag_clear();
        pthread_mutex_unlock(&g_lock);
        return;
    }
    g_bow_drag.charge_ns = now;
    float dx = g_bow_drag.dx, dy = g_bow_drag.dy;
    g_bow_drag.dx = g_bow_drag.dy = 0;
    if (dx != 0 || dy != 0) {
        uint32_t options = LD32(G_OPTIONS);
        unsigned invert = sane(options) ? LD8(options + OPT_AIM_INVERT) : 0;
        float scale = MOUSECAM_DEG_PER_COUNT * config_live_mouse_sensitivity();
        float yaw = -dx * scale * UNITS_PER_DEG;
        float pitch = -dy * scale * config_live_mouse_sensitivity_y();
        if (invert & 2) yaw = -yaw;
        if (config_live_mouse_invert_y()) pitch = -pitch;
        if (invert & 1) pitch = -pitch;
        yaw += g_bow_drag.yaw_rest;
        int turn = (int)yaw;
        g_bow_drag.yaw_rest = yaw - turn;
        uint32_t heading = (LD32(h + PL_AIM_YAW) + (uint32_t)turn) & 0xffffu;
        // Both the guide and the shot must turn. Several native Bow handlers reload +0xfec on release.
        ST32(h + PL_AIM_YAW, heading), ST32(h + PL_BOW_YAW, heading);
        float aim = LDF(h + PL_AIM_PITCH);
        if (!isfinite(aim)) aim = 0;
        float degrees = aim * (aim >= 0 ? up : down) / AIM_PITCH_MAX;
        degrees = fminf(up, fmaxf(-down, degrees + pitch));
        aim = AIM_PITCH_MAX * degrees / (degrees >= 0 ? up : down);
        STF(h + PL_AIM_PITCH, aim), STF(h + PL_AIM_PITCH2, aim);
        g_bow_drag.manual = true;
    }
    if (g_bow_drag.manual) {
        // Bow mode 3 uses trunc(pitch)/100 * 60 degrees, not mode 1's +/-45-degree lean. A charge-entry
        // animation clears lean after this hook; refresh next tick even when the finger has stopped moving.
        float aim = LDF(h + PL_AIM_PITCH);
        if (isfinite(aim))
            ST16(h + PL_AIM_LEAN, (uint16_t)(int16_t)((float)(int)aim * (60.0f / 100.0f) * UNITS_PER_DEG + .5f));
    }
    pthread_mutex_unlock(&g_lock);
}
// A model's skeleton (the hunter's and every monster's, measured on a Motorola g06 in the arena): +0x490 the number of
// joints, +0x494 their array, 0xa0 bytes each (+0x00 a vtable in main's image, +0x10 the world matrix's rows, its
// translation at +0x40 with w = 1.0, +0x60 the rotation, +0x70 the scale, +0x91 the parent: 0xff the root). The root
// is the pelvis, the body's middle (a quadruped's at 190 of the 215 its back's joints reach; its feet at 0).
#define EN_JOINTS   0x490u
#define JOINT_SIZE  0xa0u
#define JOINT_POS   0x40u

// The large monster the lock-on follows, remembered by its pointer and the id the game gave it: kept while it is
// still a valid one in the hunter's zone, else the nearest. The host's target control (mousecam_target_cycle) turns
// to the next valid one in slot order, around, one request per update. (the hunt camera's thread alone)
static uint32_t g_lock_en, g_target_id, g_target_hunter;
static int g_lock_slot = -1;

// A large monster the lock-on may follow: sEnemy slot k, the monster and its id, where it is, how far
typedef struct {
    uint32_t en, id;
    float x, y, z, d2;
    int slot;
} LockChoice;

// The valid monsters around (x, z), in slot order: sEnemy's ten slots with a live large monster (a network id below
// 10000) in the hunter's zone, a finite place, and no farther than LOCK_RANGE. Returns how many (at most 10).
static int lock_choices(LockChoice out[10], uint32_t hunter, float x, float z) {
    uint32_t sen = LD32(G_SENEMY);
    if (!sane(sen)) return 0;
    int n = 0;
    for (int k = 0; k < 10; k++) {
        uint32_t en = LD32(sen + 0x1c + 4u * (uint32_t)k), info = sane(en) ? LD32(en + 0x1428) : 0;
        if (!sane(info)) continue;
        uint32_t id = LD16(info + 0x1b6);
        if (id == 0xffff || id >= 10000) continue;
        if (hunter && LD8(en + ZONE) != LD8(hunter + ZONE)) continue;  // (not through the map's walls)
        float mx = LDF(info + 0x40), my = LDF(info + 0x44), mz = LDF(info + 0x48);
        if (!isfinite(mx) || !isfinite(my) || !isfinite(mz)) continue;
        float d2 = (mx - x) * (mx - x) + (mz - z) * (mz - z);
        if (d2 > LOCK_RANGE * LOCK_RANGE) continue;
        LockChoice *c = &out[n++];
        c->en = en, c->id = id, c->x = mx, c->y = my, c->z = mz, c->d2 = d2, c->slot = k;
    }
    return n;
}

// This update's monster and its place, or false. update: take at most one of the host's cycle requests (the camera's
// and the hunter's hooks both ask, once an update; the 4 ms gate keeps one tap from counting twice in one update).
static bool confirmed601(uint32_t hunter);
static bool lock_target(float x, float y, float z, float out[3], bool update) {
    (void)y;
    uint32_t hunter = weapon_hunter();
    if(!confirmed601(hunter))return false;
    LockChoice c[10];
    int n = lock_choices(c, hunter, x, z), cur = -1;
    if (hunter != g_target_hunter) g_lock_en = g_target_id = 0, g_lock_slot = -1, g_target_hunter = hunter;
    for (int i = 0; i < n && g_lock_en; i++)
        if (c[i].en == g_lock_en && c[i].id == g_target_id) cur = i;
    (void)update;
    if(n==0)return false;
    if(cur<0 || !confirmed601(hunter))return false;
    g_lock_en = c[cur].en, g_target_id = c[cur].id, g_lock_slot = c[cur].slot;
    out[0] = c[cur].x, out[1] = c[cur].y, out[2] = c[cur].z;
    return true;
}

// The native target selector exposes two icon slots. Keep their enemy identity, not
// their current position in a list: disappearing/spawning monsters cannot inherit a tap.
typedef struct {uint32_t en,id;} TargetSlot530;
static TargetSlot530 target_slots530[2],target_chosen530,target_request530;
static uint64_t target_seen530,target_center_ns530;
static bool target_locked530,target_request_pending530,target_request_lock530;
static unsigned target_native_slot530;
static unsigned target_indices530[2]={1,2};
static LockMotion530 target_motion530;
static bool target_same530(TargetSlot530 a,TargetSlot530 b){return a.en && a.en==b.en && a.id==b.id;}
static TargetSlot530 target_identity530(uint32_t en){
    TargetSlot530 value={0};
    if(!sane(en))return value;
    uint32_t info=LD32(en+0x1428);
    if(!sane(info))return value;
    uint32_t id=LD16(info+0x1b6);
    if(id>=10000)return value;
    value.en=en;value.id=id;return value;
}
static bool target_fresh530(void){return target_seen530 && plat_now_ns()-target_seen530<200000000ull;}
bool mousecam_target_tap530(int slot){
    pthread_mutex_lock(&g_lock);
    if(slot<0 || slot>1 || !target_fresh530() || !target_slots530[slot].en){
        bool locked=target_locked530;pthread_mutex_unlock(&g_lock);return locked;
    }
    TargetSlot530 next=target_slots530[slot];
    g_cycle_req=0;
    target_request_lock530=!(target_locked530 && target_same530(target_chosen530,next));
    target_chosen530=next;target_locked530=target_request_lock530;
    target_request530=next;target_request_pending530=true;target_center_ns530=0;
    bool locked=target_locked530;
    fprintf(stderr,"[target530] tap icon=%d enemy=%x id=%u lock=%d mode=%d\n",
        slot+1,next.en,next.id,locked,config_live_lock_on());
    pthread_mutex_unlock(&g_lock);return locked;
}
bool mousecam_target_toggle530(void){
    pthread_mutex_lock(&g_lock);
    int slot=target_native_slot530==target_indices530[1]?1:0;
    if(target_locked530){
        target_request530=target_chosen530;target_request_lock530=false;
        g_cycle_req=0;target_locked530=false;target_request_pending530=true;target_center_ns530=0;
        pthread_mutex_unlock(&g_lock);return false;
    }
    if(!target_slots530[slot].en)slot=1-slot;
    pthread_mutex_unlock(&g_lock);
    return mousecam_target_tap530(slot);
}
bool mousecam_target_locked530(void){
    pthread_mutex_lock(&g_lock);bool yes=target_fresh530() && target_locked530;
    pthread_mutex_unlock(&g_lock);return yes;
}
unsigned mousecam_target_slots530(void){
    pthread_mutex_lock(&g_lock);
    unsigned mask=target_fresh530()?((target_slots530[0].en?1u:0u)|(target_slots530[1].en?2u:0u)):0;
    pthread_mutex_unlock(&g_lock);return mask;
}
bool mousecam_target_center530(bool ready){
    pthread_mutex_lock(&g_lock);
    uint64_t stamp=target_center_ns530;
    bool fresh=target_locked530 && target_fresh530() && stamp && plat_now_ns()-stamp<250000000ull;
    bool yes=ready && fresh;
    if(ready || !fresh)target_center_ns530=0;
    pthread_mutex_unlock(&g_lock);return yes;
}
static void target_update530(Cpu *c){
    uint32_t cam=c->r[0];
    fnhook_call_original(c,0x21fec4u);
    if(!sane(cam) || LD32(cam+QC_PLAYER)!=weapon_hunter())return;
    TargetSlot530 slots[2]={{0}};
    unsigned indices[2]={1,2};
    if(LD8(cam+0xa8e)){
        // Native icon zero represents entry three when the game selects its alternate.
        if(LD32(cam+0xa64)==3 || LD32(cam+0xa6c)==3)indices[0]=3;
        for(int i=0;i<2;i++)slots[i]=target_identity530(LD32(cam+0xa6c+4*indices[i]));
    }else{
        uint32_t sen=LD32(G_SENEMY);int n=0;
        if(sane(sen))for(int i=0;i<10 && n<2;i++){
            uint32_t en=LD32(sen+0x1c+4*i);
            if(sane(en) && !LD8(en+0xb5f7))slots[n++]=target_identity530(en);
        }
    }
    pthread_mutex_lock(&g_lock);
    static int old_mode=-1;
    static uint32_t old_hunter,old_camera;
    int mode=config_live_lock_on();
    if(mode!=old_mode || old_hunter!=weapon_hunter() || old_camera!=cam){
        old_hunter=weapon_hunter();old_camera=cam;
        old_mode=mode;target_locked530=false;target_request_pending530=false;
        target_center_ns530=0;lock_motion_reset530(&target_motion530);
    }
    target_seen530=plat_now_ns();
    memcpy(target_slots530,slots,sizeof slots);
    memcpy(target_indices530,indices,sizeof indices);
    int selected=-1;
    if(target_request_pending530){
        for(int i=0;i<2;i++)if(target_same530(slots[i],target_request530))selected=i;
        if(selected>=0){
            ST32(cam+0xa68,1);ST32(cam+0xa6c,target_request_lock530?indices[selected]:0);
            target_locked530=target_request_lock530;
        }else target_locked530=false;
        target_request_pending530=false;lock_motion_reset530(&target_motion530);
    }
    if(g_cycle_req && mode){
        int from=target_same530(slots[1],target_chosen530)?1:0;
        int to=slots[1-from].en?1-from:from;
        if(slots[to].en){
            target_chosen530=slots[to];target_locked530=true;
            ST32(cam+0xa68,1);ST32(cam+0xa6c,indices[to]);
            lock_motion_reset530(&target_motion530);target_center_ns530=0;
        }
        g_cycle_req=0;
    }
    selected=-1;
    for(int i=0;i<2;i++)if(target_same530(slots[i],target_chosen530))selected=i;
    target_native_slot530=LD32(cam+0xa6c);
    if(selected<0 || target_native_slot530!=indices[selected])target_locked530=false;
    if(target_locked530 && mode){
        g_lock_en=target_chosen530.en;g_target_id=target_chosen530.id;
        g_target_hunter=weapon_hunter();
        uint32_t info=LD32(g_lock_en+0x1428);
        if(mode==2 && LD8(g_lock_en+ZONE)==LD8(g_target_hunter+ZONE)){
            if(lock_motion_sample530(&target_motion530,g_lock_en,g_target_id,
                LDF(info+0x40),LDF(info+0x44),LDF(info+0x48),target_seen530))
                target_center_ns530=target_seen530;
        }else lock_motion_reset530(&target_motion530);
    }else{target_center_ns530=0;lock_motion_reset530(&target_motion530);}
    pthread_mutex_unlock(&g_lock);
}

static bool confirmed601(uint32_t hunter){
    if(!hunter || config_live_lock_on()!=1)return false;
    pthread_mutex_lock(&g_lock);
    bool ok=target_locked530 && target_fresh530() && !target_request_pending530 &&
        hunter==g_target_hunter && g_lock_en && g_lock_en==target_chosen530.en &&
        g_target_id==target_chosen530.id && target_native_slot530!=0;
    pthread_mutex_unlock(&g_lock);
    return ok;
}

// Where a locked shot goes: the monster's body, not its feet. The root joint (the pelvis) when it is well off the
// ground, else the middle of the skeleton's box (a monster whose root is low); false: no skeleton to read (its feet
// and a fixed height then)
static bool body_center(uint32_t en, float feet_y, float out[3]) {
    if (!sane(en)) return false;
    uint32_t n = LD32(en + EN_JOINTS), arr = LD32(en + EN_JOINTS + 4);
    if (n < 3 || n > 512 || !sane(arr)) return false;
    float lo[3] = {1e30f, 1e30f, 1e30f}, hi[3] = {-1e30f, -1e30f, -1e30f}, root[3] = {0};
    bool have_root = false;
    int good = 0;
    for (uint32_t i = 0; i < n; i++) {
        uint32_t j = arr + i * JOINT_SIZE, vt = LD32(j);
        if (vt < 0x00200000u || vt >= 0x02347000u) break;  // (not a joint: the array is not what it was measured to be)
        float p[3] = {LDF(j + JOINT_POS), LDF(j + JOINT_POS + 4), LDF(j + JOINT_POS + 8)};
        if (!isfinite(p[0]) || !isfinite(p[1]) || !isfinite(p[2]) || LDF(j + JOINT_POS + 12) != 1.0f) continue;
        for (int k = 0; k < 3; k++) lo[k] = fminf(lo[k], p[k]), hi[k] = fmaxf(hi[k], p[k]);
        if (!have_root && LD8(j + 0x91) == 0xff) root[0] = p[0], root[1] = p[1], root[2] = p[2], have_root = true;
        good++;
    }
    if (good < 3 || hi[1] - lo[1] < 1.0f || hi[1] - feet_y > 5000.0f) return false;
    if (have_root && root[1] - lo[1] > 0.35f * (hi[1] - lo[1])) {
        out[0] = root[0], out[1] = root[1], out[2] = root[2];
    } else {
        for (int k = 0; k < 3; k++) out[k] = 0.5f * (lo[k] + hi[k]);
    }
    return true;
}

// Estimate depth only. Keep the player's lateral and vertical aiming offsets.
float shoulder_depth675(uint32_t h, const float *pos, const float *forward) {
    TargetSlot530 slots[2];
    pthread_mutex_lock(&g_lock);
    bool fresh = target_fresh530();
    memcpy(slots, target_slots530, sizeof slots);
    pthread_mutex_unlock(&g_lock);
    float depth = 900.f, best = 1.f;
    if (!fresh) return depth;
    for (int i = 0; i < 2; ++i) {
        uint32_t en = slots[i].en;
        if (!en || !target_same530(slots[i], target_identity530(en)) ||
            LD8(en + ZONE) != LD8(h + ZONE)) continue;
        uint32_t info = LD32(en + 0x1428);
        float x = LDF(info + 0x40) - pos[0];
        float y = LDF(info + 0x44) + LOCK_HEIGHT - pos[1] - MUZZLE_Y;
        float z = LDF(info + 0x48) - pos[2];
        float along = x*forward[0] + y*forward[1] + z*forward[2];
        if (!(along > 50 && along < LOCK_RANGE)) continue;
        float width = 300.f + along * .18f;
        float score = (x*x + y*y + z*z - along*along)/(width*width);
        if (score < best) {
            best = score;
            depth = fmaxf(160.f, along);
        }
    }
    return depth;
}

// one update of the lock-on: the camera's heading and its smoothed angles eased toward the monster
// Keep sub-100-unit target motion out of the deadlock camera. Movement
// accumulates against the last accepted point, so slow walking is retained.
typedef struct {uint32_t owner,id;float accepted[3];uint64_t seen;} Stable615;
static _Thread_local Stable615 stable615[2];
static void target_stable615(int channel,uint32_t en,uint32_t id,float t[3]){
    Stable615 *s=&stable615[channel];uint64_t now=plat_now_ns();
    float dx=t[0]-s->accepted[0],dy=t[1]-s->accepted[1],dz=t[2]-s->accepted[2];
    if(s->owner!=en || s->id!=id || now-s->seen>250000000ull ||
       dx*dx+dy*dy+dz*dz>=10000.f){
        s->owner=en;s->id=id;memcpy(s->accepted,t,sizeof s->accepted);
    }else memcpy(t,s->accepted,sizeof s->accepted);
    s->seen=now;
}
static bool target611(uint32_t h,float *yaw,float *pitch,uint32_t *en,uint32_t *id){
    if(!touch_lock_on() || config_live_lock_on()!=1)return false;
    float x=LDF(h+PL_PLACE),y=LDF(h+PL_PLACE+4),z=LDF(h+PL_PLACE+8),t[3],body[3];
    if(!isfinite(x+y+z) || !lock_target(x,y,z,t,true))return false;
    *en=g_lock_en;*id=g_target_id;
    float height=body_center(*en,t[1],body)?body[1]:t[1]+LOCK_HEIGHT;
    t[1]=height-LOCK_HEIGHT;target_stable615(0,*en,*id,t);
    float dx=t[0]-x,dz=t[2]-z,dist=hypotf(dx,dz);
    if(!(dist>1.f))return false;
    height=t[1]+LOCK_HEIGHT;
    *yaw=atan2f(dx,dz)*57.29578f;
    *pitch=atan2f(height-y-MUZZLE_Y,dist)*57.29578f;
    return isfinite(*yaw) && isfinite(*pitch);
}
static void lock_follow(uint32_t cam, float dt) {
    float t[3];
    float hx = LDF(cam + 0x60), hy = LDF(cam + 0x64), hz = LDF(cam + 0x68);  // (the target point: by the hunter)
    if (!isfinite(hx) || !lock_target(hx, hy, hz, t, true)) return;
    // Small target-root corrections are suppressed only for the deadlock mode.
    // Native movement-stop lock keeps its original follow behaviour.
    if (config_live_lock_on() == 1) target_stable615(1,g_lock_en,g_target_id,t);
    float dx = t[0] - hx, dz = t[2] - hz, dist = sqrtf(dx * dx + dz * dz);
    // under the monster (its root's bearing swings with every step): the follow fades out, the camera holds
    float f = (dist - LOCK_NEAR0) / (LOCK_NEAR1 - LOCK_NEAR0);
    f = f < 0 ? 0 : f > 1 ? 1 : f;
    float k = (1.0f - expf(-dt / LOCK_TAU)) * f * f * (3.0f - 2.0f * f);
    if (k <= 0.0f) return;
    const float U = 65536.0f / (2.0f * 3.14159265f);
    int want = (int)lrintf(atan2f(-dx, -dz) * U) & 0xffff;
    int yaw_to = (int)(LD32(cam + QC_YAW_TO) & 0xffff), dy = (int16_t)(uint16_t)(want - yaw_to);
    int step = (int)lrintf(dy * k);
    if (!step && dy && k > .05f) step = dy > 0 ? 1 : -1;
    if (step) {
        ST32(cam + QC_YAW_TO, (uint32_t)(yaw_to + step) & 0xffffu);
        ST32(cam + QC_YAW_NOW, (LD32(cam + QC_YAW_NOW) + (uint32_t)step) & 0xffffu);
    }
    // the pitch: toward the monster's body, gently and within a comfortable range (looking a little down)
    float rise = (t[1] + LOCK_HEIGHT) - hy;
    int pwant = (int)lrintf(atan2f(rise, dist) * U);
    if (pwant > 0x0c00) pwant = 0x0c00;
    if (pwant < -0x0e00) pwant = -0x0e00;
    int pto = (int16_t)LD32(cam + QC_PITCH_TO), pstep = (int)lrintf((pwant - pto) * k * 0.6f);
    if (pstep) {
        int next = clamp_pitch(pto + pstep), now_p = clamp_pitch((int16_t)LD32(cam + QC_PITCH_NOW) + pstep);
        ST32(cam + QC_PITCH_TO, (uint32_t)next & 0xffffu);
        ST32(cam + QC_PITCH_NOW, (uint32_t)now_p & 0xffffu);
    }
}

static bool left_stick_active(const int32_t sticks[4]) {
    return sticks[0] <= -LOCK_MOVE_DEADZONE || sticks[0] >= LOCK_MOVE_DEADZONE ||
           sticks[1] <= -LOCK_MOVE_DEADZONE || sticks[1] >= LOCK_MOVE_DEADZONE;
}

static uint64_t lock_cancel_buttons(int ranged) {
    return (1ull << BTN_B) | (1ull << BTN_Y) | (1ull << (ranged == WEAPON_BOW ? BTN_A : BTN_X));
}

// Both hooks see the same explicit cancellation; native aiming alone must not block persistent scoped fire.
static bool lock_canceled(uint32_t hunter, int ranged, uint64_t buttons) {
    static uint32_t previous_hunter, previous_weapon;
    static bool held;
    uint32_t weapon = hunter ? LD32(hunter) : 0;
    if (hunter != previous_hunter || weapon != previous_weapon || !ranged)
        previous_hunter = hunter, previous_weapon = weapon, held = false;
    if (!ranged) return false;
    uint64_t fire_button = 1ull << (ranged != WEAPON_BOW ? BTN_A : weapon_bow_type() ? BTN_R : BTN_X);
    bool fire = (buttons & fire_button) != 0;
    if (!fire) held = false;
    bool cancel = weapon_drawn() != 1 || (buttons & lock_cancel_buttons(ranged));
    if (cancel) held = fire;
    return cancel || held;
}

// A bow's or a bowgun's shot follows the monster only while the left stick is centered.
void mousecam_lock_shot(void) {
    static uint64_t fired;
    static uint32_t previous_hunter, previous_weapon;
    static bool canceled;
    uint32_t h = weapon_hunter();
    int ranged = weapon_ranged(h);
    uint32_t weapon = h ? LD32(h) : 0;
    if (h != previous_hunter || weapon != previous_weapon || !ranged) {
        previous_hunter = h, previous_weapon = weapon, fired = 0, canceled = false;
        if (!ranged) { lock_canceled(h, ranged, 0); return; }
    }
    uint64_t b, now = plat_now_ns();
    int32_t sticks[4];
    input_get(&b, sticks);
    // (a bowgun: A fires; a bow: what draws it, by the game's Bow Controls; A is its melee attack)
    uint64_t fire_button = 1ull << (ranged != WEAPON_BOW ? BTN_A : weapon_bow_type() ? BTN_R : BTN_X);
    bool fire = (b & fire_button) != 0;
    if (!fire) canceled = false;
    uint64_t aim_button = 1ull << (ranged == WEAPON_BOW && weapon_bow_type() ? BTN_X : BTN_R);
    bool cancel = lock_canceled(h, ranged, b) || weapon_aiming(h) || (b & aim_button);
    if (cancel) { fired = 0, canceled = fire; return; }
    if (bow_drag_manual(h)) { fired = 0; return; }  // this dragged charge and its delayed release keep the manual direction
    if(free606.h==h && (ranged==WEAPON_BOWGUN || scope611(h)) && hbg_scope_held602() && weapon_drawn()==1){
        sync606(h);fired=0;return;
    }
    if (!touch_lock_on()) { fired = 0; return; }
    if (canceled) return;  // centering the stick cannot undo a dodge, sheathe or manual-aim cancellation
    unsigned action = weapon_action(h);
    if (!weapon_moving(h) && !(fire && action == 0x00010000u)) { fired = 0; return; }
    if (fire) fired = now;
    // A fire press is enough to redirect a locked bowgun shot while standing still. R remains entirely user-controlled.
    bool shooting = fire || (fired && now - fired < SHOT_NS);
    if (!shooting || left_stick_active(sticks)) return;
    float x = LDF(h + PL_PLACE), y = LDF(h + PL_PLACE + 4), z = LDF(h + PL_PLACE + 8), t[3];
    if (!isfinite(x) || !lock_target(x, y, z, t, true)) return;
    float body[3], aim_y = t[1] + LOCK_HEIGHT;  // (no skeleton to read: a fixed height over its feet)
    if (body_center(g_lock_en, t[1], body)) t[0] = body[0], t[2] = body[2], aim_y = body[1];
    float dx = t[0] - x, dz = t[2] - z, dist = sqrtf(dx * dx + dz * dz);
    if (dist < LOCK_NEAR0) return;  // (under it: the bearing swings)
    const float U = 65536.0f / (2.0f * 3.14159265f);
    ST32(h + PL_AIM_YAW, (uint32_t)lrintf(atan2f(dx, dz) * U) & 0xffffu);
    if (ranged != WEAPON_BOW) return;
    float rise = atan2f(aim_y - (y + MUZZLE_Y), dist);  // (radians; up is positive)
    const float UP = 45.0f * 3.14159265f / 180.0f, DOWN = 30.0f * 3.14159265f / 180.0f;
    if (rise > UP) rise = UP;
    if (rise < -DOWN) rise = -DOWN;
    float aim = 100.0f * rise / (rise >= 0.0f ? UP : DOWN);
    STF(h + PL_AIM_PITCH, aim), STF(h + PL_AIM_PITCH2, aim);
    ST16(h + PL_AIM_LEAN, (uint16_t)(int16_t)lrintf(rise * U));
}

// (debug) MHGU_CAMLOG=1: twice a second, the hunt camera (eye, target, its angles) and the large monsters' places
static void camlog(uint32_t cam) {
    static int on = -1;
    static uint64_t next;
    if (on < 0) on = getenv("MHGU_CAMLOG") != NULL;
    uint64_t now = plat_now_ns();
    if (!on || now < next || !sane(cam)) return;
    next = now + 500000000ull;
    LOG("[camlog] cam %08x eye %.1f %.1f %.1f tgt %.1f %.1f %.1f | pitch now %d to %d yaw now %d to %d\n", cam,
        LDF(cam + 0x40), LDF(cam + 0x44), LDF(cam + 0x48), LDF(cam + 0x60), LDF(cam + 0x64), LDF(cam + 0x68),
        (int16_t)LD32(cam + QC_PITCH_NOW), (int16_t)LD32(cam + QC_PITCH_TO), (int)(LD32(cam + QC_YAW_NOW) & 0xffff),
        (int)(LD32(cam + QC_YAW_TO) & 0xffff));
    uint32_t sen = LD32(0x1a51fe0u);
    if (!sen) return;
    for (int k = 0; k < 10; k++) {
        uint32_t en = LD32(sen + 0x1c + 4u * (uint32_t)k), info = en ? LD32(en + 0x1428) : 0;
        if (!info) continue;
        uint32_t id = LD16(info + 0x1b6);
        LOG("[camlog]   enemy %d %08x id %u at %.1f %.1f %.1f | zone %u | +0x370 %d +0x374 %d%s\n", k, en, id,
            LDF(info + 0x40), LDF(info + 0x44), LDF(info + 0x48), LD8(en + 0x1054), (int32_t)LD32(info + 0x370),
            (int32_t)LD32(info + 0x374), en == g_lock_en ? " (followed)" : "");
    }
}

// Mouse and touch movement since the last update, as whole units of yaw and pitch (false: no movement).
static unsigned keys747;
void mousecam_keys747(unsigned keys) { __atomic_store_n(&keys747, keys, __ATOMIC_RELAXED); }

static bool take_turn(uint32_t invert, int *iy, int *ip) {
    uint64_t now = plat_now_ns(), seen = g_seen_ns;
    g_seen_ns = now;
    pthread_mutex_lock(&g_lock);
    float dx = g_dx, dy = g_dy;
    g_dx = g_dy = 0;
    pthread_mutex_unlock(&g_lock);
    bool stale = !seen || now - seen >= ACTIVE_NS;
    if (stale)
        g_rest_yaw = g_rest_pitch = g_trail_dx = g_trail_dy = 0, dx = dy = 0;
    float sm = config_live_mouse_smoothing();  // (smoothing: each update takes the share of what is waiting that 1 - sm says)
    if (sm > 0.0f) {
        g_trail_dx += dx, g_trail_dy += dy;
        dx = g_trail_dx * (1.0f - sm), dy = g_trail_dy * (1.0f - sm);
        g_trail_dx -= dx, g_trail_dy -= dy;
        if (fabsf(g_trail_dx) < 0.01f && fabsf(dx) < 0.01f) g_trail_dx = 0, dx = 0;
        if (fabsf(g_trail_dy) < 0.01f && fabsf(dy) < 0.01f) g_trail_dy = 0, dy = 0;
    } else {
        g_trail_dx = g_trail_dy = 0;
    }
    // the camera keys: their speed for the time since the last update (none in the first: no time to measure)
    float key_yaw = 0, key_pitch = 0;
    extern unsigned input_view_camera_keys(void);
    unsigned keys = __atomic_load_n(&keys747, __ATOMIC_RELAXED) | input_view_camera_keys();
    if (keys && !stale) {
        float step = (float)config_live_camera_key_speed() * UNITS_PER_DEG * (float)(now - seen) * 1e-9f;
        key_yaw = ((keys & 1) ? step : 0.0f) - ((keys & 2) ? step : 0.0f);    // (left raises the yaw: the mouse's right lowers it)
        step *= 0.375f;
        key_pitch = ((keys & 4) ? step : 0.0f) - ((keys & 8) ? step : 0.0f);  // (up raises the pitch, as the mouse's up)
    }
    if (dx == 0 && dy == 0 && key_yaw == 0 && key_pitch == 0) return false;

    float s = MOUSECAM_DEG_PER_COUNT * UNITS_PER_DEG * config_live_mouse_sensitivity();
    float yaw = -dx * s, pitch = -dy * s * config_live_mouse_sensitivity_y();  // (right turns the yaw down, up raises the pitch: as the stick)
    if (config_live_mouse_invert_y()) pitch = -pitch;
    yaw += key_yaw;
    pitch += key_pitch;
    if (invert & 1) pitch = -pitch;
    if (invert & 2) yaw = -yaw;
    yaw += g_rest_yaw, pitch += g_rest_pitch;
    *iy = (int)yaw, *ip = (int)pitch;
    g_rest_yaw = yaw - (float)*iy, g_rest_pitch = pitch - (float)*ip;
    return true;
}

static void log_turn(const char *what, uint32_t cam, int iy, int ip, uint32_t yaw0, uint32_t pitch0) {
    if (g_log_on < 0) g_log_on = getenv("MHGU_MOUSECAM_LOG") != NULL;
    if (!g_log_on) return;
    LOG("[mousecam] %s turn yaw %+d pitch %+d units; camera yaw %04x -> %04x, pitch %04x -> %04x\n", what, iy, ip, yaw0,
        LD32(cam + QC_YAW_TO) & 0xffffu, pitch0, LD32(cam + QC_PITCH_TO) & 0xffffu);
}

// (control file "camstat": where the hunt camera looks and whether the mouse has it)
void mousecam_status(void) {
    uint32_t cam = g_cam;
    if (!sane(cam)) return (void)LOG("[mousecam] no hunt camera seen yet (active %d)\n", mousecam_active());
    LOG("[mousecam] camera %08x active %d yaw %04x (now %04x) pitch %04x (now %04x) aim-last %d\n", cam, mousecam_active(),
        LD32(cam + QC_YAW_TO) & 0xffffu, LD32(cam + QC_YAW_NOW) & 0xffffu, LD32(cam + QC_PITCH_TO) & 0xffffu,
        LD32(cam + QC_PITCH_NOW) & 0xffffu, g_last_aim);
}

static void stick_unsmoothed(uint32_t cam, uint32_t yaw_to0, uint32_t pitch_to0) {
    int dy = (int16_t)(uint16_t)(LD32(cam + QC_YAW_TO) - yaw_to0);
    int dp = (int16_t)LD32(cam + QC_PITCH_TO) - (int16_t)pitch_to0;
    if (dy) ST32(cam + QC_YAW_NOW, (LD32(cam + QC_YAW_NOW) + (uint32_t)dy) & 0xffffu);
    if (dp) ST32(cam + QC_PITCH_NOW, (uint32_t)clamp_pitch((int16_t)LD32(cam + QC_PITCH_NOW) + dp) & 0xffffu);
}

static void camera_stick(Cpu *c) {
    uint32_t cam = c->r[0], invert = c->r[1];
    normalInvert607=invert;
    // The virtual right stick feeds the same native axes; the game's own camera handler must consume them. (The old
    // suppression here left the shown right stick with no camera response.)
    bool direct = sane(cam) && !config_live_stick_camera_smoothing() && !weapon_aiming(weapon_hunter());
    uint32_t yaw_before = direct ? LD32(cam + QC_YAW_TO) : 0;
    uint32_t pitch_before = direct ? LD32(cam + QC_PITCH_TO) : 0;
    fnhook_call_original(c, FN_CAMERA_STICK);
    if (direct) stick_unsmoothed(cam, yaw_before, pitch_before);
    camlog(cam);
    g_cam = cam, g_stick_runs++;
    uint64_t now = plat_now_ns(), seen = g_seen_ns;
    if (sane(cam) && seen && now - seen < ACTIVE_NS && !free606.h && touch_lock_active() && !weapon_aiming(weapon_hunter())) {
        float dt = (now - seen) / 1e9f;
        lock_follow(cam, dt > 0.1f ? 0.1f : dt);
    }
    int iy, ip;
    if (!take_turn(invert, &iy, &ip) || !sane(cam)) return;
    g_last_aim = false;
    uint32_t yaw0 = LD32(cam + QC_YAW_TO) & 0xffffu, pitch0 = LD32(cam + QC_PITCH_TO) & 0xffffu;
    if (iy) {
        ST32(cam + QC_YAW_TO, (LD32(cam + QC_YAW_TO) + (uint32_t)iy) & 0xffffu);
        ST32(cam + QC_YAW_NOW, (LD32(cam + QC_YAW_NOW) + (uint32_t)iy) & 0xffffu);
    }
    if (ip) {
        int to = (int16_t)LD32(cam + QC_PITCH_TO), next = clamp_pitch(to + ip);
        int now_p = clamp_pitch((int16_t)LD32(cam + QC_PITCH_NOW) + next - to);
        ST32(cam + QC_PITCH_TO, (uint32_t)next & 0xffffu);
        ST32(cam + QC_PITCH_NOW, (uint32_t)now_p & 0xffffu);
        if (next != to + ip) g_rest_pitch = 0;  // (at the limit)
    }
    log_turn("camera", cam, iy, ip, yaw0, pitch0);
}

static float cam_param(Cpu *c, uint32_t cam, uint32_t id) {
    c->r[0] = cam, c->r[1] = id;
    guest_call(c, FN_CAM_PARAM);
    return c->v.f[0];
}

// The hunter's aim pitch moved by ip camera units; the units the camera's pitch really moved (0 at the limits).
static int aim_pitch(Cpu *c, uint32_t cam, uint32_t pl, int ip) {
    int up = (int)(cam_param(c, cam, QC_PARAM_AIM_UP) * UNITS_PER_DEG + 0.5f);
    int down = (uint16_t)(int)(cam_param(c, cam, QC_PARAM_AIM_DOWN) * UNITS_PER_DEG + 0.5f);
    int range = (uint16_t)(up + down);  // (as the aim camera's: its pitch = -down + (aim + 100) * range / 200)
    if (!range) return 0;
    float units_per_aim = (float)range / (2.0f * AIM_PITCH_MAX);
    float was = LDF(pl + PL_AIM_PITCH), aim = was + (float)ip / units_per_aim;
    if (aim > AIM_PITCH_MAX) aim = AIM_PITCH_MAX, g_rest_pitch = 0;
    if (aim < -AIM_PITCH_MAX) aim = -AIM_PITCH_MAX, g_rest_pitch = 0;
    STF(pl + PL_AIM_PITCH, aim);
    STF(pl + PL_AIM_PITCH2, aim);
    return (int)((aim - was) * units_per_aim);
}



static void aim_turn(Cpu *c) {
    uint32_t pl = c->r[0], mode = c->r[1], cam = g_cam;
    fnhook_call_original(c, FN_AIM_TURN);
    if(pl && free606.h==pl && hbg_scope_held602() && weapon_drawn()==1 && (weapon_ranged(pl)==WEAPON_BOWGUN || scope611(pl))){sync606(pl);return;}
    static uint32_t last_runs;
    bool stick_ran = g_stick_runs != last_runs;  // (some options keep the stick on the camera while aiming)
    last_runs = g_stick_runs;
    if (!sane(pl) || !sane(cam) || LD32(cam + QC_PLAYER) != pl || !weapon_ranged(pl)) return;
    // This shared turn helper also runs outside the scope. Use the same weapon/style action query as the native
    // aim camera (0x227870), otherwise persistent tracking steers ordinary movement and tilts the hunt camera.
    Cpu query = *c;
    query.r[0] = pl, query.r[1] = 1, query.r[2] = 0;
    guest_call(&query, FN_AIMING);
    if (!query.r[0]) {
        __atomic_store_n(&g_aim_seen_ns, 0, __ATOMIC_RELEASE);
        return;
    }
    __atomic_store_n(&g_aim_hunter, pl, __ATOMIC_RELAXED);
    __atomic_store_n(&g_aim_action, weapon_action(pl), __ATOMIC_RELAXED);
    __atomic_store_n(&g_aim_seen_ns, plat_now_ns(), __ATOMIC_RELEASE);
    int iy, ip;
    bool turned = !stick_ran && take_turn(LD8(LD32(G_OPTIONS) + OPT_AIM_INVERT), &iy, &ip);

    if (stick_ran || !turned) return;
    g_last_aim = true;
    uint32_t yaw0 = LD32(pl + PL_AIM_YAW) & 0xffffu, pitch0 = LD32(cam + QC_EYE_PITCH) & 0xffffu;
    if (iy) {
        ST32(pl + PL_AIM_YAW, (LD32(pl + PL_AIM_YAW) + (uint32_t)iy) & 0xffffu);
        ST32(cam + QC_EYE_YAW, (LD32(cam + QC_EYE_YAW) + (uint32_t)iy) & 0xffffu);
    }
    if (!ip) return;
    if (mode == 1) {
        int lean = (int16_t)LD16(pl + PL_AIM_LEAN) + ip;
        ST16(pl + PL_AIM_LEAN, lean < -AIM_LEAN_MAX ? -AIM_LEAN_MAX : lean > AIM_LEAN_MAX ? AIM_LEAN_MAX : lean);
    } else {
        int moved = aim_pitch(c, cam, pl, ip);
        ST32(cam + QC_EYE_PITCH, (LD32(cam + QC_EYE_PITCH) + (uint32_t)moved) & 0xffffu);
    }
    if (g_log_on == 1) LOG("[mousecam] aim turn yaw %+d pitch %+d units; hunter yaw %04x -> %04x, eye pitch %04x -> %04x (mode %u)\n", iy, ip, yaw0, LD32(pl + PL_AIM_YAW) & 0xffffu, pitch0, LD32(cam + QC_EYE_PITCH) & 0xffffu, mode);
}

void mousecam_init(void) {
    g_log_on = getenv("MHGU_MOUSECAM_LOG") != NULL;
    fnhook_set(0x21fec4u,hle_register("mousecam:target530",target_update530));
    fnhook_set(FN_CAMERA_STICK, hle_register("mousecam:camera_stick", camera_stick));
    fnhook_set(FN_AIM_TURN, hle_register("mousecam:aim_turn", aim_turn));
}
