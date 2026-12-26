// Whether the local hunter has the weapon out (the touch controls: running with the thumb past the stick's rim is R,
// which with the weapon out is some weapons' guard: runtime/touch.cpp runs only sheathed).
// main v1.4.0: the game's own question is a virtual of the hunter, slot 94, FN_DRAWN (0x4a2444): bit 0 of the byte
// +0x2749. The hunter has a class per weapon (0x1949a88..0x19515ec, on 0x19491bc) and each of them has that same
// function in that slot, so the slot tells a hunter of any weapon, and nothing else needs to know which one it is.
// The local player's slot (sGameControl *0x1a8ca48 +0x30 its number; sPlayer *0x1a85b58 +0x1c the 4 slots) has held
// the hunter, or on some hunts an object of another class (vtable 0x198bf48, no place in the world) that points to the
// hunter at +0x15b0 or +0x3010: both seen on a Galaxy S25. No fixed address or layout of a session is kept here.
// Which weapon: the classes are uPlayerQuest00 .. 15, in the order of the game's weapon numbers (no 05; 15 the Prowler):
// 04 the heavy bowgun, 06 the light one, 10 the bow. Checked on a Motorola g06 with a heavy bowgun: 0x194bdc4.
#include "../hle.h"
#include <math.h>
#include "input.h"
#include "mousecam.h"
#include "../auto_run.h"

#define G_SPLAYER     0x1a85b58u
#define G_GAMECONTROL 0x1a8ca48u
#define VT_DRAWN      94u          // the slot of the vtable
#define FN_DRAWN      0x4a2444u
#define PL_FLAGS      0x2749u      // (bit 0: the weapon is out, drawing included)
#define PL_DATA       0x13c4u
#define PD_WEAPON     0x14cu
#define PL_ACT_ST     0x2506u      // the current action (u16 act_st, act_no: hle/movelog.c)
#define PL_ACT_NO     0x250au
#define VT_HEAVY      0x194bdc4u   // those classes' vtables
#define VT_LIGHT      0x194c694u
#define VT_BOW        0x194e9e0u
#define LINK_A        0x15b0u
#define LINK_B        0x3010u
#define MAIN_LO       0x00200000u  // (main's image: a vtable is in it)
#define MAIN_HI       0x02347000u

static bool sane(uint32_t a) { return a >= 0x08000000u && a < 0xF0000000u && !(a & 3); }

static bool is_hunter(uint32_t p) {
    if (!sane(p)) return false;
    uint32_t vt = LD32(p);
    return vt >= MAIN_LO && vt < MAIN_HI && !(vt & 3) && LD32(vt + 4 * VT_DRAWN) == FN_DRAWN;
}

// The local hunter, 0 if there is none now (a menu, a town's loading, a Prowler)
uint32_t weapon_hunter(void) {
    uint32_t gc = LD32(G_GAMECONTROL), sp = LD32(G_SPLAYER);
    if (!sane(gc) || !sane(sp)) return 0;
    uint32_t slot = LD32(gc + 0x30);
    if (slot > 3) return 0;
    uint32_t pl = LD32(sp + 0x1c + 4u * slot), h = 0;
    if (!sane(pl)) return 0;
    if (is_hunter(pl)) h = pl;
    else if (is_hunter(LD32(pl + LINK_A))) h = LD32(pl + LINK_A);
    else if (is_hunter(LD32(pl + LINK_B))) h = LD32(pl + LINK_B);
    return h;
}

// The player's data holds the weapon id used by the game's weapon tables (15: Prowler).
int weapon_type(void) {
    uint32_t gc = LD32(G_GAMECONTROL), sp = LD32(G_SPLAYER);
    if (!sane(gc) || !sane(sp)) return -1;
    uint32_t slot = LD32(gc + 0x30);
    if (slot > 3) return -1;
    uint32_t pl = LD32(sp + 0x1c + 4u * slot);
    uint32_t pd = sane(pl) ? LD32(pl + PL_DATA) : 0;
    if (!sane(pd)) return -1;
    uint32_t type = LD32(pd + PD_WEAPON);
    return type <= 15 && type != 5 ? (int)type : -1;
}

// The game's option Bow Controls (sGameControl +0x6c, the options copied there from the save): 0 Type 1, X draws and R
// enters the aiming mode; 1 Type 2, R draws and X enters it (X then stays in it until pressed again). Measured on a
// Motorola g06 by writing it: the next press of X went from the aiming mode to a shot.
int weapon_bow_type(void) {
    uint32_t gc = LD32(G_GAMECONTROL);
    return sane(gc) ? LD8(gc + 0x6c) == 1 : 0;
}

// 1 the weapon is out, 0 sheathed, -1 not known
int weapon_drawn(void) {
    uint32_t h = weapon_hunter();
    return h ? LD8(h + PL_FLAGS) & 1 : -1;
}

// Directional gestures must not use a lingering Valor hold bit after sheathing.
int swipe_drawn601(void){
    uint32_t h=weapon_hunter();
    if(!h)return 0;
    unsigned g=LD16(h+PL_ACT_ST),a=LD16(h+PL_ACT_NO);
    if(weapon_type()==7){
        unsigned table=LD16(h+0x24ac);
        if(g==2 && (a==0x2f || a==0x30 || table==1000))return 0;
        if(g==1 && (a==0x114 || a==0x115))
            return table==(a==0x114?2044:2045) && (LD8(h+PL_FLAGS)&0x41u)!=0;
    }
    if(g==1 && (a==0x114 || a==0x115))return 1;
    return (LD8(h+PL_FLAGS)&1u) && LD8(h+0x114cu);
}

// Valor entry may precede the hold flag. The flag may also linger into
// normal locomotion after an evade (same recovery cases as auto-run).
int weapon_valor_sheathing552(void) {
    uint32_t h=weapon_hunter();
    if (!h) return 0;
    unsigned group=LD16(h+PL_ACT_ST), action=LD16(h+PL_ACT_NO);
    if(group==1 && (action==0x115 || action==0x122 || action==0x116 ||
                    action==0x119 || action==0x117 || action==0x124)) return 1;
    if(!(LD8(h+PL_FLAGS)&0x40u)) return 0;
    if(group==2 && !LD8(h+0x114cu)) {
        unsigned motion=LD16(h+1204);
        if(action==16 || (action==0x30 && (motion==3 || motion==4))) return 0;
    }
    return 1;
}

// The follow-up table is absent during locked transitions (see movelog.c).
int weapon_followups569(uint32_t h) {
    if (!h) return 0;
    unsigned id = LD16(h + 0x24ac);
    return id >= 1000 && id < 9999 && LD32(h + 0x24a8) != 0;
}

// WEAPON_*: of a hunter (0: none, or another weapon)
int weapon_ranged(uint32_t h) {
    uint32_t vt = h ? LD32(h) : 0;
    return vt == VT_BOW ? WEAPON_BOW : vt == VT_HEAVY || vt == VT_LIGHT ? WEAPON_BOWGUN : 0;
}

uint16_t weapon_selected_ammo(void) {
    uint32_t hunter = weapon_hunter();
    if (weapon_ranged(hunter) != WEAPON_BOWGUN) return 0;
    uint32_t selected = LD32(hunter + 0x2b78u);
    if (selected >= 74) return 0;
    // Native item-code / shell-index pairs. The second group of standard
    // ammo entries aliases the same shell indices.
    for (unsigned i = 0; i < 73; ++i) {
        uint32_t entry = 0x18280a4u + 4 * i;
        if (LD16(entry + 2) == selected) return 2 * LD16(entry);
    }
    return 0;
}

// the hunter is in the common actions of aiming with a gun or a bow (R held: 0001:045 going in, 046 held, 048 back from
// walking; 0002:016 walking so)
bool weapon_aiming(uint32_t h) {
    if (!h || !weapon_ranged(h)) return false;
    uint32_t st = LD16(h + PL_ACT_ST), no = LD16(h + PL_ACT_NO);
    return (st == 1 && no >= 45 && no <= 48) || (st == 2 && no == 16) || mousecam_hunter_aiming(h);
}

// the hunter's current action, st << 16 | no (the log of a shot that found no aim it knew)
unsigned weapon_action(uint32_t h) { return h ? (unsigned)LD16(h + PL_ACT_ST) << 16 | LD16(h + PL_ACT_NO) : 0; }

// the hunter is in a move of the weapon's own (a shot, a reload), not a roll or a stagger
bool weapon_moving(uint32_t h) { return h && (LD16(h + PL_ACT_ST) & 0x7fff) == 0x10; }

// Fail closed while drawing, Valor sheathing, any weapon action, or an unknown hunter.
static bool auto_run_allowed_raw(void) {
 uint32_t h=weapon_hunter();
 if(!h)return false;
 // Carried-object locomotion uses its own action group. The native carry-run
 // animations are known from plcarry.c; never extend this exemption to weapon actions.
 unsigned motion=LD16(h+1204),group=LD16(h+PL_ACT_ST),action=LD16(h+PL_ACT_NO);
 // Real carried-item states from log8: stand 1000:0/33, walk
 // 1000:1/34, manual-R run 1000:2/35. Match both action and motion.
 if(!(LD8(h+PL_FLAGS)&0x41u)&&!LD8(h+0x114cu)&&group==0x1000u&&action<=2u&&motion==0x33u+action)return true;
 if(!(LD8(h+PL_FLAGS)&0x41u)&&((group==0x1000u&&(action==0x3e8u||action==0x3e9u))||motion==0xc90u||motion==0xc91u||motion==0xc92u||motion==0x138fu))return true;
 // After a Valor evade the old hold flag can survive into normal walking.
 // Only normalize it in the native idle/walk state, never in the Valor chain.
 unsigned flags=LD8(h+PL_FLAGS);
 if(group==2&&action==16&&!LD8(h+0x114cu))flags&=~0x40u;
 // Logged Valor recovery: action remains 2:30 after animation becomes native
 // walk (3/4), with weapon and auxiliary drawn state both clear.
 if(group==2&&action==0x30u&&!(flags&1u)&&!LD8(h+0x114cu)&&(motion==3u||motion==4u))return true;
 return auto_run_sheathed(flags,LD8(h+0x114cu),group,action);
}

bool weapon_auto_run_allowed(void){return auto_run_allowed_raw();}

bool weapon_prowler_run_allowed(void) {
 uint32_t gc=LD32(G_GAMECONTROL), sp=LD32(G_SPLAYER);
 if (!sane(gc) || !sane(sp)) return false;
 unsigned slot=LD32(gc+0x30);
 if (slot>=4) return false;
 uint32_t pl=LD32(sp+0x1c+4*slot);
 uint32_t data=sane(pl)?LD32(pl+PL_DATA):0;
 return sane(data) && LD32(data+PD_WEAPON)==15 &&
        !(LD8(pl+PL_FLAGS)&1) && LD16(pl+PL_ACT_ST)<=2;
}

// main v1.4.0 0x4a3e50 changes float hunter+0x13e0 and clamps it to
// hunter+0x13e4; 0x4a44e0 initializes current from max and 0x4a5c2c
// changes the food-adjusted maximum. HUD 0x82dde4 turns red at <=150
// internal units (25 displayed; the numeric HUD divides by 6 at 0x82e910).
// Read floats, never write game stamina.
bool weapon_auto_run_stamina(bool *rest) {
 uint32_t h=weapon_hunter();
 static uint32_t previous;
 // A temporary missing sample/menu must not clear the recovery latch.
 if(!h)return false;
 if(h!=previous) {*rest=false;previous=h;}
 float current,maximum;
 uint32_t a=LD32(h+0x13e0u),b=LD32(h+0x13e4u);
 memcpy(&current,&a,sizeof current);memcpy(&maximum,&b,sizeof maximum);
 return auto_run_stamina(rest,current,maximum);
}

// MHGU 1.4.0 local hunter: three signed 16-bit charges followed by three limits.
bool weapon_art_ready545(int slot) {
    if ((unsigned)slot >= 3u) return false;
    uint32_t hunter = weapon_hunter();
    if (!hunter) return false;
    uint32_t offset = 2u * (unsigned)slot;
    int full = (int16_t)LD16(hunter + 0x275eu + offset);
    int charge = (int16_t)LD16(hunter + 0x2758u + offset);
    return full > 0 && full <= 30000 && charge >= full && charge <= 30000;
}

uint64_t weapon_art_buttons(int slot) {
    if (slot < 0 || slot >= 3) return 0;
    uint32_t opt = LD32(0x1a97f78u);
    if (!sane(opt)) return 0;
    unsigned type = LD8(opt + 0x446cu);
    bool shoulders = LD8(opt + 0x446eu) != 0, directions = LD8(opt + 0x446fu) != 0;
    const uint64_t dpad[] = {1ull << BTN_UP, 1ull << BTN_RIGHT, 1ull << BTN_DOWN};
    const uint64_t stick[] = {1ull << 21, 1ull << 22, 1ull << 23};  // Npad right-stick Up / Right / Down
    const uint64_t face[] = {1ull << BTN_X, 1ull << BTN_A, 1ull << BTN_B};
    uint64_t zl = 1ull << (shoulders ? BTN_L : BTN_ZL);
    static bool warned;
    switch (type) {
    case 0: return directions ? stick[slot] : dpad[slot];
    case 1:
        return slot == 0 ? (1ull << (shoulders ? BTN_ZR : BTN_R)) | (1ull << BTN_A) | (1ull << BTN_B) :
               slot == 1 ? zl : 1ull << (shoulders ? BTN_R : BTN_ZR);
    case 2: return zl | face[slot];
    case 3: return directions ? dpad[slot] : stick[slot];
    default:
        if (!warned) warned = true, LOG("[weapon] Hunter Art control type %u is not known\n", type);
        return 0;
    }
}

// 0x4e9d54 checks the command delay, 0x4811d0/0x481474 use player
// motion time. The animation length at +0x504 is NOT elapsed time.
// Return 0 outside this transition, 1 while locked, 2 once actionable.
// Native command families. Only delay if every candidate is still closed.
// Unknown command kinds, non-combat actions and unsupported tables pass through.
unsigned swipe_window583(uint32_t h,int family,float *remaining){
    *remaining=0;
    if(!h || !family || LD16(h+PL_ACT_ST)!=0x10)return 0;
    unsigned id=LD16(h+0x24ac),act=LD16(h+PL_ACT_NO);
    uint32_t t=LD32(h+0x24a8);
    if(id<1000 || id>=3000 || !sane(t))return 0;
    uint32_t list=LD32(t+0x14),n=LD32(t+8);
    if(!sane(list) || !n || n>48)return 0;
    float f=LDF(h+0x14d0),best=10000;
    if(!(f>=0 && f<1000))return 0;
    for(unsigned i=0;i<n;i++){
        uint32_t e=LD32(list+4*i);
        if(!sane(e)||!LD8(e+4))continue;
        uint32_t c=LD32(e+8);
        if(!sane(c))continue;
        unsigned group=LD16(c+0x64)&0x7fff,kind=LD16(c+0x6a)&0xfff,k=LD32(c+0x6c);
        bool match=false;
        switch(family){
        case 1: match=group==0x10 && (kind==8 || kind==12);break;
        case 2: match=group==1 && kind==6 && (k==49 || k==50 || k==24);break;
        case 3: match=group==1 && kind==6 && k==92;break;
        case 4: match=kind==19 && (LD16(c+0x66)==241);break;
        }
        if(!match)continue;
        float pre=LDF(e+12),start=LDF(e+16),end=LDF(e+20);
        if(!(pre>=0 && pre<=999 && start>=0 && start<1000) || (end>0 && f>end))continue;
        if(start-pre<best)best=start-pre;
    }
    if(best==10000)return 0;
    *remaining=best-f;
    return (act<<16)|id;
}
// Same active command list and PreFrame/StartFrame fields as 0x46d42c,
// 0x46d018 and 0x4ea950. Never defer a move whose table is unknown.
unsigned slash_window582(uint32_t h,int side,float *remaining){
    *remaining=0;
    if(!h || weapon_type()!=7 || LD16(h+PL_ACT_ST)!=0x10)return 0;
    unsigned id=LD16(h+0x24ac),act=LD16(h+PL_ACT_NO);
    uint32_t t=LD32(h+0x24a8);
    if(id<2000 || id>=3000 || !sane(t))return 0;
    uint32_t list=LD32(t+0x14),n=LD32(t+8);
    if(!sane(list) || !n || n>48)return 0;
    float f=LDF(h+0x14d0);
    if(!(f>=0 && f<1000))return 0;
    float best=10000;
    for(unsigned i=0;i<n;i++){
        uint32_t e=LD32(list+4*i);
        if(!sane(e)||!LD8(e+4))continue;
        uint32_t c=LD32(e+8);
        if(!sane(c)||(LD16(c+0x64)&0x7fff)!=0x10||(LD16(c+0x6a)&0xfff)!=8)continue;
        unsigned k=LD32(c+0x6c);
        if(side ? (k!=17 && k!=18) : k!=4)continue;
        float pre=LDF(e+12),start=LDF(e+16),end=LDF(e+20);
        if(!(pre>=0 && pre<=999 && start>=0 && start<1000) || (end>0 && f>end))continue;
        if(start-pre<best)best=start-pre;
    }
    if(best==10000)return 0;
    *remaining=best-f;
    return (act<<16)|id;
}
int slash_held582(uint32_t h){return h && (LD16(h+0x13f4)&0x120);}
unsigned hold_phase576(uint32_t pl);
unsigned entry_phase578(uint32_t pl);
int valor_gate575(uint32_t h,int binding,int logit){
    if(!h || LD16(h+PL_ACT_ST)!=1)return 0;
    unsigned act=LD16(h+PL_ACT_NO), tbl=LD16(h+0x24ac);
    if(act!=0x114 && act!=0x115)return 0;
    float frame=LDF(h+0x14d0),delay=LDF(h+0x24e0);
    // w07_m5, plcmd_w07_tatsujin. 099/100/101 vs 102/087.
    // Other weapons use the native entry -> hold transition.
    int ls=(tbl==2044 || tbl==2045) && weapon_type()==7;
    int start=0,open=act==0x115;
    unsigned phase=hold_phase576(h);
    if(ls){
        // 0x4ea950: command acceptance starts at StartFrame - PreFrame.
        // w07_m5 2044: 099 (X+A) 56-26, 087/102 (R) 50-30.
        // 2045: both 30-30. Require a sampled fresh clock even at zero.
        if(act==0x114 && tbl==2044){
            start=binding==1 ? 56-26 : binding==2 ? 50-30 : 50;
            phase=entry_phase578(h);
            open=frame>=start && (!binding || (phase>=(binding==1?3u:2u) && frame<=(binding==1?70:56)));
        }else if(act==0x115 && tbl==2045){
            start=binding ? 0 : 30;
            open=phase==2 || (binding && phase==1);
        }else open=0;
    }
    int ready=delay<=0 && LD32(h+0x24a8) && open;
    if(logit)LOG("[Xth] Y578 phase=%u act=%x table=%u frame=%.2f start=%d delay=%.2f ready=%d\n",
                  phase,act,tbl,(double)frame,start,(double)delay,ready);
    return ready?2:1;
}

 // Mirror the Long Sword lateral sectors (0x13991ec, 0x47f728).
 // Convert hunter-local sideways to the stick axes used by the current camera.
void slash_axes579(uint32_t h,int side,int *x,int *y){
    *x=side*32767;*y=0;
    if(!side || !h || weapon_type()!=7 || LD32(h+0x2540) || (LD32(h+0x2510)&0x4000))return;
    float camera=0,unit=6.28318530718f/65536.f;
    if(LD8(h+0x2ed6)==1)camera=LD16(h+0x2ef0)*unit;
    else{
        uint32_t mgr=LD32(0x2326504u);
        if(!sane(mgr))return;
        uint32_t cam=LD32(mgr+0x54);
        if(!sane(cam))return;
        float dx=LDF(cam+0x60)-LDF(cam+0x40),dz=LDF(cam+0x68)-LDF(cam+0x48);
        if(!(dx*dx+dz*dz>0.0001f) || !isfinite(dx) || !isfinite(dz))return;
        camera=atan2f(dx,dz);
    }
    float delta=LD16(h+0x14a0)*unit-camera;
    *x=(int)lrintf(side*32767.f*cosf(delta));
    *y=(int)lrintf(side*32767.f*sinf(delta));
}

// Native GS aim/charge query vfunc +0x7e8 = 0x4699b0 returns
// hunter+0x2b72 & 7. Values 1..3 are the actual native charge levels.
int weapon_charge615(void){
    uint32_t h=weapon_hunter();
    if(!h || weapon_type()!=0 || weapon_drawn()!=1 || LD16(h+PL_ACT_ST)!=0x10)return 0;
    unsigned level=LD16(h+0x2b72u)&7u;
    return level<=3?(int)level:0;
}
