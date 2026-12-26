#include "../native_bridges.h"
// The mouse wheel turns the item bar directly: one item left or right per notch, without holding L (host_input.c).
//
// The player keeps the selected pouch slot at +0x3298 (u16: 0x28 the empty "(No Item)" place, else the slot: in a test
// save 0 Potion, 1 Mega Potion). Its item bar handler (0x4f7f38, r0 = the player; called every update from 0x49baf4)
// returns early unless f_47bcd0(player) == 1, f_47b918(player) == 0 and vfunc +0x230(player, 1) == 1 (the player may
// pick an item now). Then, while the bar is open (L held: vfunc +0x25c(player, 1)) or for the player's actions 0x43 /
// 0x44 (vfunc +0x2e8, "action pressed": an item to the left / right without L), it moves the selection: actions 0xa /
// 0x44 right, 9 / 0x43 left: +0x3298 = f_4880fc(player, slot, 0 right / 1 left), which skips the empty slots (and
// stops at the empty place, the bar's left end), and sets bit 1 (right) or 2 (left) of +0x253c for the bar's turn
// animation. The handler is hooked: after it, a notch of
// the wheel does the same, past the same checks. One notch per update, at most a few waiting; notches while the
// handler doesn't run (towns, menus, cutscenes) are dropped; those while the player may not pick an item wait 0.6 s.
// Touch has a separate replacement slot and 120 ms lifetime. Cancellation never clears wheel/controller notches.
//
// A Prowler (uOtomo) has a bar of its own: slot u16 at +0x3336 (0-8, wrapping around), turn bits at +0x3338, moved by
// 0x1417d68 (r0 = the Palico; uOtomo's vtable +0x5c4, called right after the hunters' handler): the same logic without
// the f_47b918 check, with vfunc +0x230(player, 0x10) and with actions 0x47 / 0x48 instead of 0x43 / 0x44. The hunters'
// handler still runs for a Palico and its checks pass, so it is told apart there (a hunter's pouch slot means nothing
// on a Palico).
#include <pthread.h>

#include "../hle.h"
#include "itembar.h"
#include "mousecam.h"
#include "../config.h"
#include "hudbar.h"
extern int presence_in_quest(void);
void custom_itembar_frame(Cpu *c);
void custom_itembar_scroll(int steps, const char *src);
void custom_itembar_jump(int steps);

#define FN_ITEM_BAR      0x4f7f38u  // the player's item bar handler (r0 = the player)
#define FN_PL_IS_LOCAL   0x47bcd0u  // (player) 1: the handler goes on
#define FN_PL_BUSY       0x47b918u  // (player) 0: the handler goes on
#define FN_ITEM_NEXT     0x4880fcu  // (player, slot, 0 right / 1 left): the next slot holding an item
#define VF_CAN_SELECT    0x230u     // vfunc (player, 1) 1: may pick an item now
#define PL_ITEM_SLOT     0x3298u    // u16: the selected pouch slot
#define PL_ITEM_FLAGS    0x253cu    // bit 1: turned right, bit 2: turned left (the bar's animation)
#define FN_PROWLER_BAR   0x1417d68u // a Prowler's item bar handler (r0 = the Palico)
#define FN_PROWLER_NEXT  0x1417efcu // (Palico, slot, 0 right / 1 left): the next slot holding something
#define VF_PROWLER_BAR   0x5c4u     // holds FN_PROWLER_BAR in uOtomo's vtable only
#define OT_ITEM_SLOT     0x3336u    // u16: a Prowler's selected slot
#define OT_ITEM_FLAGS    0x3338u    // as PL_ITEM_FLAGS
#define FN_PROWLER_USE   0x4b3118u  // (actor, action ID): resolves the action and sets the native use request
#define MAX_WAITING      4
#define ACTIVE_NS        200000000ull  // notches older than the handler's last run by this much are dropped

static pthread_mutex_t g_lock = PTHREAD_MUTEX_INITIALIZER;
static int g_steps;                  // notches waiting: < 0 left, > 0 right
static volatile uint64_t g_seen_ns;  // when the handler last ran
static uint64_t g_steps_ns;          // when the last one came
#define KEEP_NS 600000000ull         // a notch the player may not take now (a swing, a roll) waits this long
static int g_touch_dir;             // one touch-owned step: replacement, never an accumulating queue
static uint64_t g_touch_ns, g_touch_serial;
#define TOUCH_KEEP_NS 120000000ull   // enough for the next guest tick after finger-up, not a later completed attack
static uint16_t g_cat_actions[8], g_cat_selected;
static uint16_t g_cat_window[5];
static bool g_cat_window_valid;
static int g_cat_steps;
static uint64_t g_cat_steps_ns;
static uint32_t g_cat_actor, g_cat_record;
static uint64_t g_cat_seen;
static uint8_t g_cat_identity[8];
static volatile int g_cat_use_slot = -1, g_cat_use_action;
static volatile uint64_t g_cat_use_ns;

bool hudbar_prowler_copy(uint16_t actions[8], uint16_t *selected_slot) {
    if (!actions) return false;
    pthread_mutex_lock(&g_lock);
    for (int i=0;i<8;i++) actions[i]=g_cat_actions[i];
    if (selected_slot) *selected_slot=g_cat_selected;
    bool active=g_cat_actor!=0 && plat_now_ns()-g_cat_seen<ACTIVE_NS;
    pthread_mutex_unlock(&g_lock);
    return active;
}

bool hudbar_prowler_window(uint16_t actions[8], uint16_t slots[5]) {
    pthread_mutex_lock(&g_lock);
    bool active=g_cat_actor!=0 && g_cat_window_valid && plat_now_ns()-g_cat_seen<ACTIVE_NS;
    if (active) {
        for (int i=0;i<8;i++) actions[i]=g_cat_actions[i];
        for (int i=0;i<5;i++) slots[i]=g_cat_window[i];
    }
    pthread_mutex_unlock(&g_lock);
    return active;
}

void itembar_prowler_scroll(int steps) {
    uint64_t now=plat_now_ns();
    pthread_mutex_lock(&g_lock);
    if (g_cat_actor && now-g_cat_seen<ACTIVE_NS) {
        g_cat_steps_ns=now;
        g_cat_steps+=steps;
        if (g_cat_steps>MAX_WAITING) g_cat_steps=MAX_WAITING;
        if (g_cat_steps<-MAX_WAITING) g_cat_steps=-MAX_WAITING;
    }
    pthread_mutex_unlock(&g_lock);
}

int hudbar_prowler_cost(uint16_t action) {
    // Base support gauge cost from spt_act_base, in whole gauge segments.
    static const uint8_t segments[] = {
        0, 0, 2, 3, 1, 3, 2, 1, 1, 0,
        0, 2, 3, 4, 0, 2, 2, 3, 4, 4,
        5, 1, 1, 2, 1, 1, 2, 1, 3, 4,
        2, 2, 0, 2, 1, 1, 4, 4, 1, 2,
        1, 2, 2, 1, 2, 4, 2, 1, 1, 3,
        1, 2, 1, 1, 1, 2, 0, 0,
    };
    return action && action < sizeof(segments) ? segments[action] : -1;
}

void hudbar_prowler_use(unsigned slot, uint16_t action) {
    if (slot>=8 || !action || action>56) return;
    __atomic_store_n(&g_cat_use_action,(int)action,__ATOMIC_RELAXED);
    __atomic_store_n(&g_cat_use_ns,plat_now_ns(),__ATOMIC_RELAXED);
    __atomic_store_n(&g_cat_use_slot,(int)slot,__ATOMIC_RELEASE);
}

bool itembar_active(void) {
    uint64_t seen = g_seen_ns;
    return seen && plat_now_ns() - seen < ACTIVE_NS;
}

void itembar_scroll(int steps, const char *src) {
    if (hud_has_bar(config_live_touch_hud())) {
        uint16_t cat_actions[8];
        if (hudbar_prowler_copy(cat_actions,NULL)) itembar_prowler_scroll(steps);
        else custom_itembar_scroll(steps, src);
        return;
    }
    uint64_t seen = g_seen_ns, now = plat_now_ns();
    if (!seen || now - seen >= ACTIVE_NS) return;  // (no item bar now)
    pthread_mutex_lock(&g_lock);
    g_steps_ns = now;
    g_steps += steps;
    if (g_steps > MAX_WAITING) g_steps = MAX_WAITING;
    if (g_steps < -MAX_WAITING) g_steps = -MAX_WAITING;
    pthread_mutex_unlock(&g_lock);
}

void itembar_touch_scroll(int direction) {
    uint64_t seen = g_seen_ns, now = plat_now_ns();
    if (!direction || !seen || now - seen >= ACTIVE_NS) return;
    pthread_mutex_lock(&g_lock);
    g_touch_dir = direction > 0 ? 1 : -1;
    g_touch_ns = now;
    ++g_touch_serial;
    pthread_mutex_unlock(&g_lock);
}

void itembar_touch_cancel(void) {
    pthread_mutex_lock(&g_lock);
    g_touch_dir = 0;
    g_touch_ns = 0;
    ++g_touch_serial;  // also invalidates a request whose guest permission/next-slot query is in flight
    pthread_mutex_unlock(&g_lock);
}

static uint32_t call(Cpu *c, uint32_t fn, uint32_t r0, uint32_t r1, uint32_t r2) {
    uint32_t saved[16];
    for (int i = 0; i < 16; i++) saved[i] = c->r[i];
    c->r[0] = r0, c->r[1] = r1, c->r[2] = r2;
    guest_call(c, fn);
    uint32_t v = c->r[0];
    for (int i = 0; i < 16; i++) c->r[i] = saved[i];
    return v;
}

static bool sane(uint32_t a) { return a >= 0x08000000u && a < 0xF0000000u && !(a & 3); }

typedef struct {
    uint32_t next, slot, flags;  // FN_*_NEXT, then the offsets of the selected slot and of the turn bits
    uint32_t select_arg;         // vfunc +0x230's argument
    bool busy_check;             // f_47b918 has to answer 0
} Bar;
static const Bar HUNTER = {FN_ITEM_NEXT, PL_ITEM_SLOT, PL_ITEM_FLAGS, 1, true};
static const Bar PROWLER = {FN_PROWLER_NEXT, OT_ITEM_SLOT, OT_ITEM_FLAGS, 0x10, false};

// After a bar's handler has run: turns the bar a notch if one is waiting and the player may pick an item now.
static void turn(Cpu *c, uint32_t pl, const Bar *b) {
    uint64_t now = plat_now_ns(), seen = g_seen_ns;
    g_seen_ns = now;
    pthread_mutex_lock(&g_lock);
    now = plat_now_ns();  // requests can arrive after the sample above while this thread waits for the lock
    if (seen && now - seen >= ACTIVE_NS) g_steps = g_touch_dir = 0;  // (scrolled while it didn't run)
    if (g_touch_dir && now - g_touch_ns >= TOUCH_KEEP_NS) g_touch_dir = 0;
    bool touch = g_touch_dir != 0;
    int dir = touch ? g_touch_dir : g_steps > 0 ? 1 : g_steps < 0 ? -1 : 0;
    uint64_t serial = g_touch_serial;
    pthread_mutex_unlock(&g_lock);
    if (!dir || !sane(pl) || call(c, FN_PL_IS_LOCAL, pl, 0, 0) != 1) return;  // (another player's: not ours)
    uint32_t vt = LD32(pl);
    uint32_t can_select = vt ? LD32(vt + VF_CAN_SELECT) : 0;  // (vtables are in main's image: not heap addresses)
    bool may = (!b->busy_check || call(c, FN_PL_BUSY, pl, 0, 0) == 0) && can_select &&
               call(c, can_select, pl, b->select_arg, 0) == 1;
    pthread_mutex_lock(&g_lock);
    if (!may) {
        now = plat_now_ns();
        if (g_touch_dir && now - g_touch_ns >= TOUCH_KEEP_NS) g_touch_dir = 0;
        if (now - g_steps_ns > KEEP_NS) g_steps = 0;
        pthread_mutex_unlock(&g_lock);
        return;
    }
    pthread_mutex_unlock(&g_lock);
    uint32_t slot = call(c, b->next, pl, LD16(pl + b->slot), dir > 0 ? 0 : 1);
    pthread_mutex_lock(&g_lock);
    // Cancellation/reversal can arrive while guest queries run. Commit only the request which was checked.
    if (touch) {
        if (g_touch_serial != serial || g_touch_dir != dir || plat_now_ns() - g_touch_ns >= TOUCH_KEEP_NS) {
            pthread_mutex_unlock(&g_lock);
            return;
        }
        g_touch_dir = 0;
    } else {
        if ((dir > 0 && g_steps <= 0) || (dir < 0 && g_steps >= 0)) {
            pthread_mutex_unlock(&g_lock);
            return;
        }
        g_steps -= dir;
    }
    ST16(pl + b->slot, slot);
    ST32(pl + b->flags, LD32(pl + b->flags) | (dir > 0 ? 2u : 4u));
    pthread_mutex_unlock(&g_lock);
}

static void item_bar(Cpu *c) {
    uint32_t pl = c->r[0];
    uint32_t cvt = sane(pl) ? LD32(pl) : 0;
    const int mode564=config_live_touch_hud();
    if (hud_has_bar(mode564) && pl == weapon_hunter() && cvt && LD32(cvt + VF_PROWLER_BAR) != FN_PROWLER_BAR) {
        if (pl == weapon_hunter()) mousecam_bow_charge_tick(c);
        g_seen_ns = plat_now_ns();
        custom_itembar_frame(c);
        return;
    }
    fnhook_call_original(c, FN_ITEM_BAR);
    if (pl == weapon_hunter()) {
        mousecam_bow_charge_tick(c);
        { reticle_lift_update(c, pl); mousecam_lock_shot(); }  // native aim-checked elevation, then lock tracking
    }
    uint32_t vt = sane(pl) ? LD32(pl) : 0;
    if (vt && LD32(vt + VF_PROWLER_BAR) == FN_PROWLER_BAR) return;  // (a Palico: prowler_bar's, right after this)
    turn(c, pl, &HUNTER);
    // Standalone wheel keeps native navigation but needs the same live pouch
    // and use/craft queue as the six-slot bar. That path already returned above.
    if(mode564==HUD_WHEEL && vt && pl==weapon_hunter())hudbar_frame(c,pl);
}

static void prowler_bar(Cpu *c) {
    uint32_t pl = c->r[0];
    fnhook_call_original(c, FN_PROWLER_BAR);
    uint16_t actions[8]={0};
    bool active=false;
    if (presence_in_quest() && sane(pl) && call(c,FN_PL_IS_LOCAL,pl,0,0)==1) {
        uint32_t data=LD32(pl+0x13c4u), record=data?data+4u:0;
        if (sane(record)) {
            active=true;
            bool changed=record!=g_cat_record;
            for(int i=0;i<8;i++) if(LD8(record+0x274u+i)!=g_cat_identity[i]) changed=true;
            if(changed) {
                g_cat_record=record;
                for(int i=0;i<8;i++)g_cat_identity[i]=LD8(record+0x274u+i);
            }
            for(int i=0;i<8;i++) {
                uint8_t id=LD8(record+0x244u+i);
                if(id && id<=56) actions[i]=id;
            }
        }
    }
    int requested=-1;
    uint64_t use_ns=__atomic_load_n(&g_cat_use_ns,__ATOMIC_RELAXED);
    if (active) requested=__atomic_exchange_n(&g_cat_use_slot,-1,__ATOMIC_ACQ_REL);
    else if (use_ns && plat_now_ns()-use_ns>1000000000ull)
        __atomic_exchange_n(&g_cat_use_slot,-1,__ATOMIC_ACQ_REL);
    int expected=__atomic_load_n(&g_cat_use_action,__ATOMIC_RELAXED);
    turn(c, pl, &PROWLER);
    // Six-slot navigation has a dedicated mailbox: the hunter handler must
    // never consume a Prowler step before the Prowler handler gets it.
    pthread_mutex_lock(&g_lock);
    int cat_steps=g_cat_steps;
    g_cat_steps=0;
    if (!active || plat_now_ns()-g_cat_steps_ns>KEEP_NS) cat_steps=0;
    pthread_mutex_unlock(&g_lock);
    if (cat_steps) {
        uint32_t vt=LD32(pl), can_select=vt?LD32(vt+VF_CAN_SELECT):0;
        if (can_select && call(c,can_select,pl,0x10,0)==1) {
            unsigned slot=LD16(pl+OT_ITEM_SLOT);
            int direction=cat_steps>0?0:1;
            for(int n=cat_steps>0?cat_steps:-cat_steps;n>0;--n)
                slot=call(c,FN_PROWLER_NEXT,pl,slot,direction);
            ST16(pl+OT_ITEM_SLOT,(uint16_t)slot);
            ST32(pl+OT_ITEM_FLAGS,LD32(pl+OT_ITEM_FLAGS)|(direction?4u:2u));
        }
    }
    if (requested>=0 && requested<8 && active && actions[requested]==expected &&
        (hud_has_bar(config_live_touch_hud()) || hud_has_wheel(config_live_touch_hud())) && !(LD32(pl+0x2500u)&0x800u)) {
        // The use resolver accepts an explicit skill ID and writes +0x32ac,
        // not the selected bar slot +0x3336. A side-slot tap must not scroll
        // either the native selector or the six-slot window.
        call(c,FN_PROWLER_USE,pl,(uint32_t)expected,0);
    }
    uint16_t selected=active?LD16(pl+OT_ITEM_SLOT):0;
    uint16_t window[5];
    pthread_mutex_lock(&g_lock);
    bool refresh=active && (!g_cat_window_valid || g_cat_actor!=pl || g_cat_record==0 ||
                           selected!=g_cat_selected);
    for(int i=0;i<8;i++) if(actions[i]!=g_cat_actions[i]) refresh=active;
    pthread_mutex_unlock(&g_lock);
    if (refresh) {
        // Use the game's own validity/skip rules, and only rebuild after a change.
        window[2]=selected;
        window[3]=(uint16_t)call(c,FN_PROWLER_NEXT,pl,selected,0);
        window[4]=(uint16_t)call(c,FN_PROWLER_NEXT,pl,window[3],0);
        window[1]=(uint16_t)call(c,FN_PROWLER_NEXT,pl,selected,1);
        window[0]=(uint16_t)call(c,FN_PROWLER_NEXT,pl,window[1],1);
    }
    pthread_mutex_lock(&g_lock);
    if (!active) g_cat_window_valid=false;
    else if (refresh) {
        for(int i=0;i<5;i++) g_cat_window[i]=window[i];
        g_cat_window_valid=true;
    }
    g_cat_actor=active?pl:0;
    g_cat_seen=plat_now_ns();
    for(int i=0;i<8;i++) {
        g_cat_actions[i]=actions[i];
    }
    g_cat_selected=selected;
    pthread_mutex_unlock(&g_lock);
}

void itembar_init(void) {
    native_bridge_bind(FN_ITEM_BAR, "itembar:item_bar", item_bar, false);
    native_bridge_bind(FN_PROWLER_BAR, "itembar:prowler_bar", prowler_bar, false);
}

void itembar_jump(int steps) { if (hud_has_bar(config_live_touch_hud())) custom_itembar_jump(steps); else itembar_scroll(steps, "jump"); }
