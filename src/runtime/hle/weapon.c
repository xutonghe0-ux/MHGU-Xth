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
#include "../config.h"
#include <math.h>
#include "input.h"
#include "hudbar.h"
#include "mousecam.h"
#include "../haptics.h"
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
    unsigned table=LD16(h+0x24ac);
    // Valor's hold flag can outlive the weapon model change. Use the native
    // drawn state even while the old entry/hold action is still visible.
    if (!(LD8(h+PL_FLAGS)&1u) || !LD8(h+0x114cu)) return 0;
    if (g==2 && (a==0x2f || a==0x30 || a==0x31 || table==1000)) return 0;
    if (g==1 && (a==0x114 || a==0x115) && weapon_type()==7)
        return table==(a==0x114?2044:2045);
    return 1;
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
// Bit zero stays set while the game gathers a possible X/A/R chord.
bool weapon_chord_pending720(void){
    uint32_t h=weapon_hunter();
    return h && (LD32(h+0x1444u)&1u);
}
float weapon_command_frame714(uint32_t h){return h?LDF(h+0x14d0):0;}

// Great Sword (0x1360058) and Long Sword (0x1399114) set different
// command bits for the same physical input.
static bool greatsword_command719(int key,unsigned k){
    switch(key){
    case 6: return k==4 || k==25 || k==12 || k==29 || k==18 || k==5 || k==17 || k==3 || k==16;
    case 4: return k==4 || k==25 || k==2 || k==9 || k==26 || k==29 || k==22 || k==30;
    case 0: return k==23;
    case SW_XA556: return k==4 || k==25 || k==1 || k==8;
    default: return true;
    }
}
static bool longsword_command719(int key,unsigned k){
    switch(key){
    case 6: return k==0 || k==3 || k==8 || k==12 || k==19 || k==23 || k==29 || k==7 || k==25;
    case 4: return k==2 || k==11 || k==14 || k==12 || k==29 || k==7 || k==25 || k==26 || k==27 || k==28;
    case 0: return k==6 || k==9 || k==13 || k==20 || k==24;
    case SW_XA556: return k==1 || k==4 || k==17 || k==18 || k==21 || k==22 || k==7 || k==25 || k==26;
    default: return true;
    }
}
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
        float opening=start-pre;
        if(opening<best)best=opening;
    }
    if(best==10000)return 0;
    *remaining=best-f;
    return (act<<16)|id;
}

// Common command bits produced by the local player's input update (0x47ca28).
static bool common_command721(int key,unsigned bit){
    switch(key){
    case 6: return bit==10 || bit==11 || bit==30 || bit==87;
    case 4: return bit==2 || bit==5 || bit==6 || bit==9 || bit==39 || bit==40 || bit==64;
    case 0: return bit==17 || bit==27 || bit==70;
    case SW_RXA556: return bit==18 || bit==19;
    case SW_RX556: return bit==15 || bit==16 || bit==79;
    case SW_RA556: return bit==15 || bit==16;
    case SW_XA556: return bit==32;
    default: return false;
    }
}

static bool pre_command721(uint32_t c,int weapon,int key,int family){
    unsigned kind=LD16(c+0x6a)&0xfff, bit=LD32(c+0x6c);
    if(family==4)return kind==19 && LD16(c+0x66)==241;
    if(kind==6 || kind==7 || kind==11 || kind==16){
        if(family==2)return bit==49 || bit==50 || bit==24 || bit==4;
        if(family==3)return bit==92 || bit==1 || bit==91;
        return common_command721(key,bit);
    }
    if(family!=1 || (kind!=8 && kind!=9 && kind!=12 && kind!=17))return false;
    if(key==SW_RXA556 || key==SW_RX556 || key==SW_RA556)key=0;
    if(weapon==7)return longsword_command719(key,bit);
    if(weapon==0)return greatsword_command719(key,bit);
    return true;
}

// 0x4ea950 tests the input at start - pre and executes it at start.
// Negative bounds are relative to the motion end, 999 refers to its last frame.
static float command_bound721(float value,float end,bool loops){
    if(value>=999.f)return end-(loops?1.f:0.f);
    return value<0.f ? end+value : value;
}

unsigned preinput_table721(uint32_t h){
    return h ? LD16(h+0x24ac) : 0;
}

bool preinput_blocked721(uint32_t h,int family,int key){
    if(!h || !family)return false;
    if(!(LD8(h+0x13cc)&1) || (int16_t)LD16(h+0x13d6)<=0 || LDF(h+0x24e0)>0)return true;
    uint32_t table=LD32(h+0x24a8);
    if(!sane(table))return true;
    uint32_t list=LD32(table+20),count=LD32(table+8);
    if(!sane(list) || !count || count>48)return true;
    unsigned id=preinput_table721(h);
    // Both neutral tables also accept direct inputs outside the combo list.
    if(id==1000 || id==2000)return false;
    int weapon=weapon_type();
    float frame=LDF(h+0x14d0),end=LDF(h+1284),loop=LDF(h+1288);
    if(!isfinite(frame) || frame<0 || !isfinite(end))return true;
    if(LDF(h+1268)<=0 || (LD32(h+4344)&1)){
        float delta=LDF(h+0x14d4);
        if(isfinite(delta) && delta>0)frame+=delta;
        if(end>0 && frame>=end)frame=loop>0 ? loop+frame-end : end;
    }
    for(unsigned i=0;i<count;++i){
        uint32_t entry=LD32(list+i*4);
        if(!sane(entry) || !LD8(entry+4))continue;
        uint32_t c=LD32(entry+8);
        if(!sane(c) || !pre_command721(c,weapon,key,family))continue;
        if((LD32(c+0x78)&0x4000u) && LDF(h+0x24e4)>0)continue;
        float pre=LDF(entry+12),start=LDF(entry+16),stop=LDF(entry+20);
        if(!isfinite(pre) || !isfinite(start) || !isfinite(stop))continue;
        if(pre>=999.f)return false;
        float first=command_bound721(start,end,loop>0)-pre;
        float last=command_bound721(stop,end,loop>0);
        if(frame+.0005f>=first && (last<1.f || frame<=last+.0005f))return false;
    }
    return true;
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

// Native charge stage from the hunter's shared charge field.
int weapon_charge615(void){
    uint32_t hunter = weapon_hunter();
    if (!hunter || weapon_drawn() != 1 || LD16(hunter + PL_ACT_ST) != 0x10) return 0;
    int weapon = weapon_type();
    unsigned max_level = 3;
    if (weapon == 2) {
        // Hammer can start charging drawn or sheathed, then hold still or move.
        switch (LD16(hunter + PL_ACT_NO)) {
        case 0x06:
        case 0x07:
        case 0x08:
        case 0x11:
            break;
        default:
            return 0;
        }
        max_level = 4;
    } else if (weapon != 0) {
        return 0;
    }
    unsigned level = LD16(hunter + 0x2b72u) & 7u;
    return level <= max_level ? (int)level : 0;
}

static int weapon_only689(int active) {
    static uint32_t owner, previous;
    static int lastWeapon;
    static unsigned lastMotion;
    static bool fired, inStance;
    static uint64_t impactStart;
    static float swordFrames;
    static float stanceFrames;
    static float lastFrame;
    uint32_t h = active ? weapon_hunter() : 0;
    int w = h ? weapon_type() : -1;
    if ((w != 7 && w != 4) || !sane(LD32(h + PL_DATA))) {
        owner = 0;
        return 0;
    }
    unsigned style = LD8(LD32(h + PL_DATA) + 0x4d9);
    unsigned action = weapon_action(h) & 0x7fffffffu;
    unsigned motion = LD16(h + 1204);
    float frame = LDF(h + 0x14d0);
    if (!isfinite(frame)) return 0;
    bool fresh = owner != h || lastWeapon != w;
    bool changed = fresh || previous != action;
    bool animationChanged = !fresh && (motion != lastMotion || frame + 3.f < lastFrame);
    bool stance = w == 4 && style == 5 && (action == 0x10114 || action == 0x10115);
    bool continuing = stance && inStance && !fresh &&
                      !(previous == 0x10115 && action == 0x10114);
    if (!continuing) {
        stanceFrames = 0;
        if (changed || stance) fired = false;
    } else {
        // Entry and hold may use different clips. Count only advancing game frames.
        float delta = frame - lastFrame;
        if (delta < 0 || motion != lastMotion) delta = frame;
        if (delta > 0 && delta <= 12.f) stanceFrames += delta;
    }
    inStance = stance;
    // A new action can still report the outgoing animation for one update.
    if (changed) {
        impactStart = 0;
        swordFrames = 0;
    } else if (w == 7) {
        float elapsed = frame - lastFrame;
        if (elapsed < 0) elapsed = frame;
        if (elapsed > 0 && elapsed <= 12.f) swordFrames += elapsed;
    }
    bool valorSword = w == 7 && style == 5;
    bool first = valorSword && action == 0x10006d && motion == 1411 && frame >= 37.2f;
    bool third = valorSword && action == 0x100075 && motion == 1466;
    // Frame 45 stalls on contact. The marked pulse is 85 ms into that frame.
    bool slash = false;
    if (third && frame >= 45.f && !fired) {
        uint64_t now = plat_now_ns();
        if (!impactStart) impactStart = now;
        slash = now - impactStart >= 83000000ull;
    }
    if (w == 7 && style != 5 && action == 0x100075 && swordFrames >= 24.f)
        slash = true;
    // 0x1e follows the triple cut. Do not retrigger on 0x1f recovery.
    bool round = w == 7 && action == 0x10001e && swordFrames >= 15.f;
    // First gold spark at 1.017 s in the reference clip, before reload input.
    bool ready = stance && stanceFrames >= 60.f;
    bool buzz = !fired && (first || slash || round || ready);
    if (buzz) fired = true;
    if (buzz || ((changed || animationChanged) && (stance || (action >> 16) == 16)))
        LOG("[Xth] feedback687 w=%d style=%u action=%x motion=%u frame=%.1f stance=%.1f buzz=%d\n",
            w,style,action,motion,(double)frame,(double)stanceFrames,buzz);
    owner = h;
    lastWeapon = w;
    previous = action;
    lastMotion = motion;
    lastFrame = frame;
    if (!buzz) return 0;
    if (first) return HAPTIC_SPIRIT_I;
    if (slash) return HAPTIC_DOUBLE;
    if (round) return HAPTIC_ROUND;
    return HAPTIC_WEAPON_STAGE;
}

// Recorded action/motion pairs and pulse onset from the editor exports.
static int recorded_weapon_vibration(uint32_t hunter) {
    static uint32_t owner;
    static int previous_effect;
    static float previous_frame;
    static uint64_t entered;
    static bool fired;

    int effect = 0;
    float frame = 0, trigger_frame = 0;
    uint64_t delay_ns = 0;
    if (hunter) {
        int weapon = weapon_type();
        unsigned action = weapon_action(hunter) & 0x7fffffffu;
        unsigned motion = LD16(hunter + 1204);
        frame = LDF(hunter + 0x14d0);
        if (isfinite(frame) && frame >= 0) {
            if (weapon == 0 && action == 0x00100058 && motion == 1469) {
                effect = HAPTIC_GS_MOVING_SLASH;
                trigger_frame = 14.f;
            } else if (weapon == 0 && action == 0x0010005f && motion == 1415) {
                effect = HAPTIC_GS_CHARGED_SLASH;
                trigger_frame = 44.f;
            } else if (weapon == 0 && action == 0x0010004a && motion == 1408) {
                effect = HAPTIC_GS_VALOR;
                trigger_frame = 33.f;
            } else if (weapon == 2 && action == 0x0010003d && motion == 1415) {
                effect = HAPTIC_HAMMER_UP;
                trigger_frame = 27.f;
            } else if (weapon == 2 && action == 0x00100004 && motion == 1391) {
                effect = HAPTIC_HAMMER_HOME;
                trigger_frame = 34.f;
            } else if (weapon == 2 && action == 0x0010003e && motion == 1415) {
                effect = HAPTIC_HAMMER_UP;
                trigger_frame = 20.f;
            } else if (weapon == 2 && action == 0x00100010 && motion == 1386) {
                effect = HAPTIC_HAMMER_UP;
                trigger_frame = 70.f;
            } else if (weapon == 2 && action == 0x00100012 && (motion == 1383 || motion == 1384)) {
                // Spin loops back to 38. Only the frame 56 cue repeats.
                static unsigned last_motion;
                static int cue;
                static const int spin[] = {6, 27, 56}, finish[] = {11, 40};
                bool spinning = motion == 1383;
                const int *frames = spinning ? spin : finish;
                int count = spinning ? 3 : 2;
                if (owner != hunter || previous_effect != -1 || motion != last_motion || frame + 3.f < previous_frame) {
                    cue = 0;
                    while (cue < count && frames[cue] + 2.f < frame) ++cue;
                }
                owner = hunter;
                previous_effect = -1;
                previous_frame = frame;
                last_motion = motion;
                if (cue >= count || frame < frames[cue]) return 0;
                ++cue;
                if (spinning) return HAPTIC_HAMMER_SPIN;
                return cue == 1 ? HAPTIC_HAMMER_UP : HAPTIC_HAMMER_IMPACT;
            } else if (weapon == 3 && action == 0x00100033 && motion == 1392) {
                effect = HAPTIC_LANCE_CHARGE_END;
                delay_ns = 51000000ull;
            }
        }
    }
    uint64_t now = plat_now_ns();
    if (owner != hunter || effect != previous_effect || frame + 3.f < previous_frame) {
        // Opening the settings or unpausing mid-animation must not replay a pulse.
        fired = effect && (delay_ns ? frame > 1.f : frame > trigger_frame + 1.f);
        entered = now;
    }
    owner = hunter;
    previous_effect = effect;
    previous_frame = frame;
    if (!effect || fired || frame < trigger_frame || now - entered < delay_ns) return 0;
    fired = true;
    return effect;
}

#include "roar689.inc"

int weapon_feedback672(int active) {
    bool enabled = config_live_weapon_extra_vibration();
    int recorded = recorded_weapon_vibration(active && enabled ? weapon_hunter() : 0);
    int weapon = weapon_only689(active);
    bool roar = tigrex689(active ? weapon_hunter() : 0);
    extern bool warning_take692(void);
    bool other = warning_take692();
    if (config_live_monster_attack_vibration() && config_live_monster_vibration_strength() && (roar || (active && other))) return HAPTIC_ROAR;
    return enabled ? (recorded ? recorded : weapon) : 0;
}
