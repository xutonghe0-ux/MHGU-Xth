// Independent touch HUD item bar: live pouch snapshot + use-slot command queue.
//
// Threading:
//  - hudbar_frame runs on the game thread, hooked into the unconditional FN_ITEM_BAR handler
//    (runtime/hle/itembar.c), so it can LD16/LD32 guest memory and guest_call safely.
//  - hudbar_use_slot / hudbar_copy are called from the touch (UI) thread: they only touch an atomic
//    request and a mutex-guarded snapshot; they never read guest memory directly.
//
// Anchored on-device (A097b / A103 / A106):
//  * Live manager 19b391f0; entries 4B, code u16 @ +0x1a+4k, count u16 @ +0x1c+4k.
//  * Selected slot u16 @ pl+0x3298; runtime code cache u16 @ pl+0x2520.
//  * Use path: write slot + code cache, then host_input_press("Y", 8) (native item-use button).
//    Bare FN_DO_ACTION 085 is rejected by the vtable+0x718 validator; do not call it directly.
#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include "hudbar.h"
#include "../config.h"
#include "se_sound.h"
#include "input.h"
#include "wheel_recipes.inc"
#include "wheel_item_limits.inc"

extern int presence_in_quest(void);
extern int weapon_drawn(void);
extern bool weapon_auto_run_allowed(void);

#include "../hle.h"
#include "mousecam.h"

#define PL_ITEM_SLOT 0x3298u    // u16: selected pouch slot (manager entry index)
#define PL_CODE_CACHE 0x2520u   // u16: selected runtime pouch code (idle 0 -> code on use)

// Live pouch manager layout (A097b on-device anchor, object captured by the passive core/lookup hooks):
// entries are 4 bytes each; internal item code u16 @ +0x1a+4k, held count u16 @ +0x1c+4k. The second,
// parallel copy of the same table sits at +0xe2. code -> bare item id mapping is still offline work (#4).
// The manager lives in the static/UI segment and its address is fixed for this build; passive hooks only
// capture it once the bar navigates, so fall back to this fixed address when nothing has been captured yet.
#define MGR_CODE_OFF  0x1au
#define MGR_CNT_OFF   0x1cu
#define MGR_ENTRY_STRIDE 4u
#define MGR_FALLBACK  0x19b391f0u

// Native navigation functions (guest image offsets, ARM mode). FN_SLOTMAP maps a native pouch slot
// (0..23 / 0x28 empty place) to the internal manager entry index; FN_ITEM_NEXT walks the sparse occupied
// chain from a slot, dir 0 = right/forward, 1 = left/backward, stopping at the 0x28 empty place.
#define FN_SLOTMAP    0x48813cu
#define FN_ITEM_NEXT  0x4880fcu
// [#107] Eligibility probes shared with itembar.c: is-local / is-busy / vtable+0x230 can-select.
#define FN_PL_IS_LOCAL 0x47bcd0u
#define FN_PL_BUSY     0x47b918u
#define VF_CAN_SELECT  0x230u

static uint32_t hcall(Cpu *c, uint32_t fn, uint32_t r0, uint32_t r1, uint32_t r2) {
    uint32_t saved[16];
    for (int i = 0; i < 16; i++) saved[i] = c->r[i];
    c->r[0] = r0, c->r[1] = r1, c->r[2] = r2;
    guest_call(c, fn);
    uint32_t v = c->r[0];
    for (int i = 0; i < 16; i++) c->r[i] = saved[i];
    return v;
}

static pthread_mutex_t g_mu = PTHREAD_MUTEX_INITIALIZER;
static volatile int g_run_interrupt;
static volatile int g_use_busy;
typedef struct { uint16_t id; uint8_t craft, use_after, immediate, action_aware, controller; } WheelRequest;
static WheelRequest g_wheel_queue[32];
static unsigned g_wheel_head, g_wheel_count;
static void queue_wheel_request_locked(WheelRequest request);
static int g_controller_item_pending;
bool hudbar_controller_use_pending(void) {
    return __atomic_load_n(&g_controller_item_pending, __ATOMIC_ACQUIRE) != 0;
}
void hudbar_queue_controller_item(uint16_t id) {
    if (!id) return;
    pthread_mutex_lock(&g_mu);
    // Do not accumulate repeated presses behind an in-flight controller use.
    if (!g_controller_item_pending && !g_use_busy && !g_wheel_count) {
        __atomic_store_n(&g_controller_item_pending, 1, __ATOMIC_RELEASE);
        queue_wheel_request_locked((WheelRequest){.id=id,.action_aware=1,.controller=1});
    }
    pthread_mutex_unlock(&g_mu);
}


void hudbar_queue_controller_wheel(uint16_t id, int mode) {
    if (!id) return;
    pthread_mutex_lock(&g_mu);
    if (!g_controller_item_pending && !g_use_busy && !g_wheel_count) {
        __atomic_store_n(&g_controller_item_pending, 1, __ATOMIC_RELEASE);
        queue_wheel_request_locked((WheelRequest){.id=id,.craft=mode!=0,
            .use_after=mode==2,.immediate=mode!=0,.action_aware=mode==0,.controller=2});
    }
    pthread_mutex_unlock(&g_mu);
}

static void queue_wheel_request_locked(WheelRequest request) {
    if (g_wheel_count >= sizeof(g_wheel_queue)/sizeof(*g_wheel_queue)) return;
    unsigned tail=(g_wheel_head+g_wheel_count)%((unsigned)(sizeof(g_wheel_queue)/sizeof(*g_wheel_queue)));
    g_wheel_queue[tail]=request;
    ++g_wheel_count;
}

void hudbar_queue_item(uint16_t id) {
    pthread_mutex_lock(&g_mu);
    if (id) queue_wheel_request_locked((WheelRequest){.id=id});
    pthread_mutex_unlock(&g_mu);
}

void hudbar_queue_item_action_aware(uint16_t id) {
    pthread_mutex_lock(&g_mu);
    if (id) queue_wheel_request_locked((WheelRequest){.id=id,.action_aware=1});
    pthread_mutex_unlock(&g_mu);
    // Run interruption is decided on the game thread from the queued request.
}

void hudbar_queue_craft(uint16_t id, bool use_after, bool immediate) {
    pthread_mutex_lock(&g_mu);
    if (id) queue_wheel_request_locked((WheelRequest){.id=id,.craft=1,.use_after=use_after,.immediate=immediate});
    pthread_mutex_unlock(&g_mu);
}

void hudbar_craft_item(uint16_t id, bool use_after) { hudbar_queue_craft(id,use_after,true); }
static HudSlot g_snap[HUDBAR_SLOTS];
static int g_snap_n;
static int index_for_mgr_locked(uint16_t mgr);
static uint16_t g_sel_mgr = 0x28u;   // native selected pouch slot (0x28 = empty "(No Item)" place)
// Self-drawn view anchor: the slot the five-slot window centres on. It follows our own navigation
// (swipe / arrows / jump) but NOT a use: using a side item writes the slot for the validator, yet the
// independent HUD must keep showing the same five slots in place instead of recentring on the used item.
static uint16_t g_view_mgr = 0x28u;
static volatile int g_nav_dirty = 1;  // first frame syncs the view anchor to the native selection
static uint32_t g_last_obj;  // manager object the last snapshot read from (debug)
static uint16_t g_raw_code[HUDBAR_SLOTS], g_raw_count[HUDBAR_SLOTS];
static uint32_t g_raw_obj;
static int g_raw_valid;
// The five-slot display is derived only from the view anchor and the published pouch snapshot.
// Avoid repeating native NEXT guest calls and the manager-slot lookup scan while both are stable.
static uint32_t g_snap_generation;
static uint32_t g_window_generation;
static uint16_t g_window_view_mgr;
static int g_window_valid;
static int g_frame_cnt;      // hudbar_frame invocations (debug: proves the item-bar hook fires)
static uint32_t g_seen_pl;   // last valid player pointer (debug: detects a rebuilt player object / new session)
// [#107] Per-frame eligibility mirrored from itembar.c (local, not busy, can-select). The host-thread Y
// diversion reads this; a Y press only uses the centre slot when the native bar itself would allow one.
static volatile int g_bar_may;
// [#146] Whether another held item exists to the left / right of the centre (0x28 empty place = that end).
static volatile int g_hasL = 1, g_hasR = 1;

// [#120] Use-action mutex: a use dispatched from either path (tap slot / centre Y) holds the lock until the
// native action itself finishes. The lock follows the hunter's live action code, NOT a fixed action timer:
// at dispatch we snapshot the idle action; we watch for the native to enter the use action (the action code
// changes away from that snapshot, eligibility drops, or the busy probe rises), then hold the lock until the
// action code returns to that snapshot (or a known idle pose). may/busy do not toggle mid-animation on-device,
// so they are not used to time the release. A second use arriving meanwhile is dropped at hudbar_use_slot, so
// one use cannot interrupt the other. The watched count dropping only confirms the action consumed the item;
// it does not time the lock off.
static uint64_t g_use_dispatch_ns;   // dispatch time (stuck-deadlock guard only; does NOT gate normal release)
static uint16_t g_use_mon_mgr;       // manager entry watched for its count dropping
static uint16_t g_use_count0;        // held count captured at dispatch
static int g_use_consumed;           // 1 once the watched count dropped below its dispatch value
static uint64_t g_use_y_end_frame; // scripted Y ends here; require a later game-read release
static int g_use_saw_y;
static int g_use_pin654;
static int g_use_entered;            // 1 once the native action was observed to start
static uint16_t g_use_st0;           // act_st captured at dispatch (idle baseline)
static uint16_t g_use_no0;           // act_no captured at dispatch (idle baseline)
#define PL_ACT_ST     0x2506u        // player: current action (u16 act_st @+0x2506, act_no @+0x250a)
#define PL_ACT_NO     0x250au
#define USE_STUCK_MS  5000u          // deadlock guard only: releases if an entered action never returns to idle

// [#111] Entering a hunt: recentre on the empty place (0x28) as the centre slot, including the native
// selected slot / code cache. Set on the town->field edge; applied on the first frame with a valid pl, then
// released (or dropped after the max deadline if pl never became valid). Pouch order / items are untouched.
static volatile int g_recenter;
static uint64_t g_recenter_ns;
#define RECENTER_MAX_MS 1500u

extern void movelog_vtgroup_poll(void);  // (movelog.c) per-frame poll for the heap vtable-group probe
extern void movelog_icondump_poll(uint32_t pl);  // (movelog.c) per-frame poll for the icon-control field dump

// Five visible slots, mirrored straight from the native bar navigation. We do NOT collect our own cycle
// or wrap modulo: each visible position is asked from the native FN_ITEM_NEXT handler the same way the
// native bar draws. Centre = the native selected slot; right = two successive forward steps (dir 0);
// left = two successive backward steps (dir 1). When native reaches the 0x28 empty place that side slot
// stays blank. Index 2 = centre, 3/4 = right, 1/0 = left. -1 = empty place.
static int g_win[5];

// Map a native slot onto the snapshot and place it in a visible window slot (-1 if empty / unknown /
// already shown elsewhere: the five visible slots must not repeat the same item).
static void put_native(int win_slot, uint16_t mgr, bool *used) {
    if (mgr == 0x28u) return;
    int idx = index_for_mgr_locked(mgr);
    if (idx < 0 || g_snap[idx].id == 0 || g_snap[idx].count == 0) return;
    if (used[idx]) return;
    used[idx] = true;
    g_win[win_slot] = idx;
}

static void fill_window(Cpu *c, uint32_t pl) {
    for (int k = 0; k < 5; k++) g_win[k] = -1;
    bool used[HUDBAR_SLOTS] = { false };

    uint16_t sel = g_view_mgr;
    put_native(2, sel, used);  // centre: self-drawn view anchor (0x28 = empty place)

    // Right: two successive native forward neighbours. The 0x28 slot is an in-ring empty placeholder,
    // not an end: when a step lands on it, take one more native NEXT to wrap to the other end (the
    // outer NEXT itself completes the wrap; we do not modulo or collect our own cycle).
    uint32_t cur = sel;
    for (int d = 1; d <= 2; d++) {
        cur = hcall(c, FN_ITEM_NEXT, pl, cur, 0);
        if (cur == 0x28u) cur = hcall(c, FN_ITEM_NEXT, pl, cur, 0);
        if (cur == 0x28u) break;
        put_native(2 + d, (uint16_t)cur, used);
    }
    // Left: two successive native backward neighbours (same placeholder skip/wrap).
    cur = sel;
    for (int d = 1; d <= 2; d++) {
        cur = hcall(c, FN_ITEM_NEXT, pl, cur, 1);
        if (cur == 0x28u) cur = hcall(c, FN_ITEM_NEXT, pl, cur, 1);
        if (cur == 0x28u) break;
        put_native(2 - d, (uint16_t)cur, used);
    }
}

static bool hudbar_window_needs_refresh(uint32_t snap_generation,
                                        uint32_t window_generation,
                                        uint16_t view_mgr,
                                        uint16_t window_view_mgr,
                                        int window_valid) {
    return !window_valid || snap_generation != window_generation || view_mgr != window_view_mgr;
}

static volatile int g_req_slot = -1;  // touch -> game thread pending use request (-1: none)
static volatile int g_req_sel = -1;   // debug: select-only request, writes slot/code cache without Y
static volatile int g_use_write_slot = 1;  // [probe #104] 1: huduse writes PL_ITEM_SLOT (current path); 0: write code cache only, test whether Y still uses it and whether the bar stays put

void hudbar_set_use_slot(int w) { g_use_write_slot = w != 0; }
void hudbar_notify_nav(void) { g_nav_dirty = 1; }

static bool sane(uint32_t a) { return a >= 0x08000000u && a < 0xF0000000u && !(a & 3); }

void hudbar_use_slot(int slot) {
    if (slot < 0 || slot >= HUDBAR_SLOTS) return;
    if (g_use_busy) { LOG("[hudbar] use slot %d dropped: previous use still busy\n", slot); return; }
    __atomic_store_n(&g_req_slot, slot, __ATOMIC_RELEASE);
}

// [#112] 1 while a dispatched use action is still in flight; read by the host-thread Y diversion so it
// leaves the native Y bit alone instead of queuing a centre use on top of the running action.
int hudbar_use_busy(void) { return g_use_busy; }
bool hudbar_run_interrupt_active(void) { return __atomic_load_n(&g_run_interrupt,__ATOMIC_ACQUIRE) != 0; }

// Debug-only: point the native selected-slot / code cache at a HUD slot WITHOUT synthesizing a Y press.
// Used to capture the selected-item icon quad per slot on-device without consuming the item.
void hudbar_select_slot(int slot) {
    if (slot < 0 || slot >= HUDBAR_SLOTS) return;
    __atomic_store_n(&g_req_sel, slot, __ATOMIC_RELEASE);
}

int hudbar_copy_if_changed(HudSlot out[HUDBAR_SLOTS], uint32_t *generation) {
    pthread_mutex_lock(&g_mu);
    int n = -1;
    if (*generation != g_snap_generation) {
        *generation = g_snap_generation;
        n = g_snap_n;
        memcpy(out, g_snap, (size_t)n * sizeof(*out));
    }
    pthread_mutex_unlock(&g_mu);
    return n;
}

int hudbar_copy(HudSlot *out, int max) {
    if (!out || max <= 0) return 0;
    pthread_mutex_lock(&g_mu);
    int n = g_snap_n < max ? g_snap_n : max;
    for (int i = 0; i < n; i++) out[i] = g_snap[i];
    pthread_mutex_unlock(&g_mu);
    return n;
}

uint16_t hudbar_selected_mgr(void) {
    return g_sel_mgr;
}

static int index_for_mgr_locked(uint16_t mgr) {
    for (int i = 0; i < g_snap_n; i++)
        if (g_snap[i].mgr_slot == mgr) return i;
    return -1;
}

int hudbar_index_for_mgr(uint16_t mgr) {
    pthread_mutex_lock(&g_mu);
    int i = index_for_mgr_locked(mgr);
    pthread_mutex_unlock(&g_mu);
    return i;
}

int hudbar_snapshot(HudSlot *out, int max, int window[5]) {
    pthread_mutex_lock(&g_mu);
    int n = g_snap_n < max ? g_snap_n : max;
    for (int i = 0; i < n; ++i) out[i] = g_snap[i];
    for (int i = 0; i < 5; ++i) window[i] = g_win[i];
    pthread_mutex_unlock(&g_mu);
    return n;
}

int hudbar_window(int *out, int max) {
    pthread_mutex_lock(&g_mu);
    int n = 5 < max ? 5 : max;
    for (int i = 0; i < n; i++) out[i] = g_win[i];
    pthread_mutex_unlock(&g_mu);
    return n;
}

int hudbar_has_left(void)  { return g_hasL; }
int hudbar_has_right(void) { return g_hasR; }

extern volatile uint64_t g_town_ns;  // (hle/quickhunt.c: when a town's walking-around update last ran)

// [#107] Snapshot index of the centre slot for a Y press. -1 when the centre is empty / unusable, or the player is
// in town (native Y keeps its own meaning there). Read from the host (UI) thread; the snapshot/window are mutex
// guarded, so this never touches guest memory directly.
int hudbar_center_index(void) {
    uint64_t now = plat_now_ns();
    if (g_town_ns != 0 && now - g_town_ns < 1000 * 1000000ull) return -1;
    if (!g_bar_may) return -1;  // menu / another player / busy / weapon out: native Y keeps its own meaning
    pthread_mutex_lock(&g_mu);
    int c = g_win[2];
    if (c < 0 || c >= g_snap_n || g_snap[c].count == 0 || g_snap[c].id == 0) c = -1;
    pthread_mutex_unlock(&g_mu);
    return c;
}

int hudbar_may(void) { return g_bar_may; }

void hudbar_debug_dump(void) {
    HudSlot tmp[HUDBAR_SLOTS];
    int n = hudbar_copy(tmp, HUDBAR_SLOTS);
    LOG("[snap] obj=%08x n=%d frames=%d sel=%u (0x28=empty)\n", g_last_obj, n, g_frame_cnt, g_sel_mgr);
    {
        int w[5] = {-1, -1, -1, -1, -1};
        hudbar_window(w, 5);
        LOG("[snap] view_mgr=%u sel_mgr=%u nav_dirty=%d busy=%d win=[%d,%d,%d,%d,%d]\n",
            g_view_mgr, g_sel_mgr, g_nav_dirty, g_use_busy, w[0], w[1], w[2], w[3], w[4]);
    }
    for (int i = 0; i < n; i++) LOG("[snap] slot %2d code=%3u cnt=%3u id=%3u mgr=%u\n", i, tmp[i].code, tmp[i].count, tmp[i].id, tmp[i].mgr_slot);
}

// Internal runtime consumable code -> bare item id. On-device anchors:
//   code  9 = id18  Potion 回复药
//   code 24 = id48  Hot Drink 热饮
//   code 26 = id52  Psychoserum 千里眼之药
// A128 test build: hypothesis H1 = id = code * 2 (code = id >> 1). Verify on-device against
// 望远镜 id16 (code8), 冷饮 id46 (code23), 秘药 id56 (code28), 千里眼 id52 (code26).
static uint16_t code_to_id(uint16_t code) {
    return (uint16_t)(code * 2u);
}

// Items that never appear in the field quick-use bar: combo/skill books and the empty placeholder.
// They sit in the pouch manager but cannot be consumed with Y, so our HUD hides them. Extend this
// list as more non-bar items are identified offline from the itm table.
static const uint16_t g_hide_ids[] = {
    2, 4, 6, 8, 10, 12, 14,  // 调和书1..5 / 收纳高手技/力之书
    172, 174,                 // 小木桶 / 大木桶: 放置类, 不进野外快捷栏
    186                       // 未选择道具 placeholder
};
bool hud_item_usable(uint16_t id) {
    if (id == 0) return false;
    for (size_t i = 0; i < sizeof(g_hide_ids) / sizeof(g_hide_ids[0]); i++)
        if (id == g_hide_ids[i]) return false;
    return true;
}

// Read the live pouch into g_snap. Entries are kept POSITIONALLY per manager slot k=0..15: a blank /
// hidden slot stays in place as an id=0 placeholder instead of being compressed out, so consuming an
// item leaves its own slot empty and the neighbours do not slide toward the centre. The render side
// walks this array around the native selected slot, skipping id=0 blanks.
static void fill_snapshot(uint32_t h) {
    (void)h;
    uint32_t obj = movelog_pouch_obj();
    if (!sane(obj)) obj = MGR_FALLBACK;
    if (!sane(obj)) return;

    // The game mutates this small table directly, so check its raw pairs each frame;
    // item-id mapping and the contended published snapshot only change when a pair does.
    uint16_t codes[HUDBAR_SLOTS], counts[HUDBAR_SLOTS];
    bool changed = !g_raw_valid || g_raw_obj != obj;
    for (int k = 0; k < HUDBAR_SLOTS; ++k) {
        uint32_t ent = obj + MGR_CODE_OFF + MGR_ENTRY_STRIDE * (uint32_t)k;
        codes[k] = LD16(ent);
        counts[k] = LD16(ent + 2u);
        if (!changed && (codes[k] != g_raw_code[k] || counts[k] != g_raw_count[k])) changed = true;
    }
    if (!changed) return;

    HudSlot next[HUDBAR_SLOTS];
    for (int k = 0; k < HUDBAR_SLOTS; ++k) {
        HudSlot *slot = &next[k];
        slot->code = codes[k];
        slot->count = counts[k];
        slot->mgr_slot = (uint16_t)k;
        slot->id = 0;
        if (codes[k] && counts[k]) {
            uint16_t mapped = code_to_id(codes[k]);
            if (hud_item_usable(mapped)) slot->id = mapped;
        }
    }

    // Publish only after all guest reads/mapping are done, keeping UI readers' lock hold short.
    pthread_mutex_lock(&g_mu);
    memcpy(g_snap, next, sizeof next);
    g_snap_n = HUDBAR_SLOTS;
    g_last_obj = obj;
    ++g_snap_generation;
    pthread_mutex_unlock(&g_mu);
    memcpy(g_raw_code, codes, sizeof codes);
    memcpy(g_raw_count, counts, sizeof counts);
    g_raw_obj = obj;
    g_raw_valid = 1;
}

static int g_anchor_n;  // anchor dumps already emitted (diagnosis, rate-limited)

// Resolve every native slot through FN_SLOTMAP to its manager entry, read code/count off that entry, then
// walk the native FN_ITEM_NEXT chain both ways from the selected slot. The [anchor] lines pair native slot
// numbers (the namespace PL_ITEM_SLOT and FN_ITEM_NEXT speak) with manager entry index / code / id.
static void anchor_dump(Cpu *c, uint32_t pl) {
    uint32_t mgr = movelog_pouch_obj();
    if (!sane(mgr)) mgr = MGR_FALLBACK;
    uint16_t sel = LD16(pl + PL_ITEM_SLOT);
    LOG("[anchor] pl=%08x mgr=%08x sel=%u (0x28=empty)\n", pl, mgr, sel);
    for (int s = 0; s < 24; s++) {
        int32_t idx = (int32_t)hcall(c, FN_SLOTMAP, pl, (uint32_t)s, 0);
        if (idx < 0 || idx >= HUDBAR_SLOTS) continue;
        uint32_t ent = mgr + MGR_CODE_OFF + MGR_ENTRY_STRIDE * (uint32_t)idx;
        uint16_t code = sane(ent) ? LD16(ent) : 0;
        uint16_t cnt  = sane(ent) ? LD16(ent + 2u) : 0;
        LOG("[anchor] slot=%2d idx=%2d code=%3u cnt=%3u id=%3u\n", s, idx, code, cnt, code * 2u);
    }
    uint32_t cur = sel;
    LOG("[anchor] chain dir0:");
    for (int k = 0; k < 12; k++) {
        cur = hcall(c, FN_ITEM_NEXT, pl, cur, 0);
        LOG(" %u", cur);
        if (cur == 0x28u) break;
    }
    cur = sel;
    LOG(" | dir1:");
    for (int k = 0; k < 12; k++) {
        cur = hcall(c, FN_ITEM_NEXT, pl, cur, 1);
        LOG(" %u", cur);
        if (cur == 0x28u) break;
    }
    LOG("\n");
}

// [#111] Clear every self-drawn bar cache/anchor to the cold-start empty layout. When do_recenter=1 the
// enter-hunt recentre flag is armed so the first valid frame also writes the native selected slot / code
// cache back to the empty place (0x28). Pouch order / items are untouched.
static void bar_reset_empty(int do_recenter, const char *why) {
    pthread_mutex_lock(&g_mu);
    g_wheel_head = g_wheel_count = 0;
    __atomic_store_n(&g_controller_item_pending, 0, __ATOMIC_RELEASE);
    g_snap_n = 0;
    g_raw_valid = 0;
    ++g_snap_generation;
    g_window_valid = 0;
    for (int k = 0; k < HUDBAR_SLOTS; k++) {
        g_snap[k].id = 0;
        g_snap[k].count = 0;
        g_snap[k].code = 0;
        g_snap[k].mgr_slot = (uint16_t)k;
    }
    for (int k = 0; k < 5; k++) g_win[k] = -1;
    pthread_mutex_unlock(&g_mu);
    g_view_mgr = 0x28u;
    g_sel_mgr = 0x28u;
    g_nav_dirty = 0;
    g_use_busy = 0;
    g_use_consumed = 0;
    g_use_entered = 0;
    g_use_y_end_frame = 0;
    g_use_saw_y = 0;
    g_recenter = do_recenter;
    g_recenter_ns = plat_now_ns();
    __atomic_store_n(&g_req_slot, -1, __ATOMIC_RELEASE);
    __atomic_store_n(&g_req_sel, -1, __ATOMIC_RELEASE);
    LOG("%s\n", why);
}

static unsigned pouch_count(uint32_t bag,unsigned id) {
    unsigned count=0;
    for (unsigned i=0;i<40;i++)
        if (LD16(bag+0x1a+4*i)==id) count+=LD16(bag+0x1c+4*i);
    return count;
}

static uint16_t craft_item(Cpu *c,unsigned id) {
    if (!id || (id&1) || id/2>=sizeof(item_limits)/sizeof(*item_limits) ||
        LD32(0x394474u)!=0xe92d47f0u || LD32(0x39b7fcu)!=0xe92d4ff0u) return 0;
    unsigned target=id/2;
    uint32_t bag=LD32(0x1a584b8u),meta=LD32(0x1a583a8u);
    if (!sane(bag)||!sane(meta)||pouch_count(bag,target)>=item_limits[target]) return 0;
    for (unsigned i=0;i<sizeof(wheel_recipes)/sizeof(*wheel_recipes);i++) {
        const WheelRecipe *r=&wheel_recipes[i];
        if (r->result!=target) continue;
        unsigned a=pouch_count(bag,r->a),b=pouch_count(bag,r->b);
        if (!a||!b||(r->a==r->b&&a<2)) continue;
        uint32_t recipe=hcall(c,0x39463cu,meta,r->a,r->b);
        if (!sane(recipe)||LD32(recipe+0x10)!=target) continue;
        uint32_t saved=c->r[3];
        c->r[3]=0;
        uint32_t result=hcall(c,0x394474u,meta,r->a,r->b);
        c->r[3]=saved;
        unsigned product=result&65535,n=result>>16;
        if (!product||product>=sizeof(item_limits)/sizeof(*item_limits)||!n||n>99) return 0;
        unsigned char snapshot[200];
        memcpy(snapshot,G2H(bag+0x1a),sizeof snapshot);
        c->r[3]=0; hcall(c,0x39b7fcu,bag,r->a,(uint32_t)-1);
        c->r[3]=0; hcall(c,0x39b7fcu,bag,r->b,(uint32_t)-1);
        unsigned before=pouch_count(bag,product);
        unsigned limit=item_limits[product];
        if (before>=limit) n=0;
        else if (n>limit-before) n=limit-before;
        bool ok=n && pouch_count(bag,r->a)==a-(r->a==r->b?2:1) &&
                     pouch_count(bag,r->b)==b-(r->a==r->b?2:1);
        if (ok) {
            c->r[3]=0; hcall(c,0x39b7fcu,bag,product,n);
            ok=pouch_count(bag,product)==before+n;
        }
        c->r[3]=saved;
        if (!ok) {
            memcpy(G2H(bag+0x1a),snapshot,sizeof snapshot);
            continue;  // Another recipe for the same item may fit the pouch.
        }
        if (ok && product==target) hcall(c,0x394c94u,meta,recipe,0);
        return ok && product==target?id:0;
    }
    return 0;
}

// Shell mapping used by weapon_selected_ammo. Non-ammo requests retain Y use.
static int wheel_ammo615(uint16_t id){
    for(unsigned i=0;i<73;i++){
        uint32_t entry=0x18280a4u+4*i;
        if(2*LD16(entry)==id)return LD16(entry+2);
    }
    return -1;
}
// Ordinary magazine eligibility does not establish siege eligibility.
bool hudbar_siege_active669(uint32_t hunter) {
    if (hunter != weapon_hunter() || weapon_type() != 4 || weapon_drawn() != 1)
        return false;
    const unsigned action=weapon_action(hunter);
    if ((action >> 16) != 0x10) return false;
    switch (action & 65535u) {
    case 26: case 28: case 29: case 33: case 98: return true;
    default: return false;
    }
}
static bool wheel_reload615(Cpu *c,uint32_t h,uint16_t id){
    int shell=wheel_ammo615(id);
    if(shell<0 || shell>=74 || weapon_ranged(h)!=WEAPON_BOWGUN)return false;
    if (hudbar_siege_active669(h)) return true;
    uint32_t pd=LD32(h+0x13c4u);
    if(!sane(pd))return true;
    uint32_t shot=hcall(c,0x2e19b8u,pd+4,(unsigned)shell,0);
    if(!shot || !hcall(c,0x2e1108u,shot,0,0))return true;
    // Match the native pouch namespace, including ammo absent from the item bar.
    for(unsigned slot=0;slot<50;slot++){
        if(2*hcall(c,0x4fef48u,h,slot,0)!=id || (int)hcall(c,0x4ffba0u,h,slot,0)<=0)continue;
        hcall(c,0x4ff990u,h,slot,0);
        hcall(c,0x4ffc1cu,h,(unsigned)shell,0);
        if(weapon_drawn()==0){host_input_press("R",8);host_input_press("A",8);}
        host_input_press("X",8);
        LOG("[Xth] wheel reload item=%u shell=%d slot=%u input=X\n",id,shell,slot);
        return true;
    }
    return true; // Ammo must never fall through to an item-use Y press.
}
static struct {uint32_t owner;int steps;bool reload;uint16_t use_id;} ammo_request619;
bool hudbar_ammo_step619(int direction){
    pthread_mutex_lock(&g_mu);
    bool ok=ammo_request619.owner && ammo_request619.steps>-8 && ammo_request619.steps<8;
    if(ok)ammo_request619.steps+=direction>0?1:-1;
    pthread_mutex_unlock(&g_mu);return ok;
}
void hudbar_ammo_reload619(void){
    pthread_mutex_lock(&g_mu);if(ammo_request619.owner)ammo_request619.reload=true;pthread_mutex_unlock(&g_mu);
}
void hudbar_ammo_use620(uint16_t id){
    static uint16_t last_id;
    static uint64_t last_ns;
    uint64_t now=plat_now_ns();
    pthread_mutex_lock(&g_mu);
    // A single finger-up can be observed twice when the independent bar
    // overlaps the native HUD. Collapse only the same ammo request in a short
    // window, while allowing immediate changes to a different ammo type.
    bool duplicate=(id && id==last_id && now-last_ns<180000000ull);
    if(!duplicate && ammo_request619.owner){
        ammo_request619.use_id=id;ammo_request619.reload=true;
        last_id=id;last_ns=now;
        LOG("[Xth] ammo620 request id=%u\n",id);
    }
    pthread_mutex_unlock(&g_mu);
}
// The native navigation routine 4ff990 interprets its argument as a starting
// point and may walk to another slot. Commit the exact pouch slot instead.
static void ammo_select620(Cpu *c,uint32_t h,unsigned slot,int shell){
    uint32_t state=LD32(h+0x2b80u);
    ST32(h+0x2b80u,(state&0xffffff00u)|(slot&255u));
    hcall(c,0x4ff1ccu,h,slot,0);
    // Native ammo-change refresh updates the shell AND magazine capacity /
    // loaded-round state. The old shell-only setter left those fields stale.
    hcall(c,0x4fec70u,h,0,0);
    LOG("[Xth] ammo641 slot=%u actual=%u target=%d shell=%u capacity=%u loaded=%u\n",
        slot,LD32(h+0x2b80u)&255u,shell,LD32(h+0x2b78u),
        LD32(h+0x2b84u)&255u,(LD32(h+0x2b80u)>>16)&255u);
}
static AmmoSlot617 ammo617[3];
int hudbar_ammo617(AmmoSlot617 out[3]){
    pthread_mutex_lock(&g_mu);memcpy(out,ammo617,sizeof ammo617);pthread_mutex_unlock(&g_mu);
    return out[1].id!=0;
}
static void ammo_snapshot617(Cpu *c,uint32_t h){
    static uint32_t owner;static uint64_t due;
    uint64_t now=plat_now_ns();
    int steps=0;bool reload=false;uint16_t use_id=0;
    bool active=hud_has_bar(config_live_touch_hud()) && weapon_ranged(h)==WEAPON_BOWGUN && presence_in_quest();
    pthread_mutex_lock(&g_mu);
    if(active && ammo_request619.owner==h){steps=ammo_request619.steps;reload=ammo_request619.reload;use_id=ammo_request619.use_id;}
    ammo_request619.owner=active?h:0;ammo_request619.steps=0;ammo_request619.reload=false;ammo_request619.use_id=0;
    pthread_mutex_unlock(&g_mu);
    if(owner==h && now<due && !steps && !reload)return;
    owner=h;due=now+100000000ull;
    const bool siege=hudbar_siege_active669(h);
    AmmoSlot617 next[3]={{0}},all[50];unsigned native_slots619[50];int n=0,center=-1;
    if(hud_has_bar(config_live_touch_hud()) && weapon_ranged(h)==WEAPON_BOW && presence_in_quest()){
        // Native L+X/B owns selection. Never call the gun magazine setters here.
        unsigned selectedSlot=LD32(h+0x2b80u)&255u;
        all[n++]=(AmmoSlot617){412,0,-1,0,0,0};
        center=0;
        for(unsigned slot=0;slot<50;slot++){
            unsigned code=hcall(c,0x4fef48u,h,slot,0);
            if(code<208 || code>217)continue;
            unsigned count=hcall(c,0x4ffba0u,h,slot,0);
            if(!count || count>65535)continue;
            int i=1;
            while(i<n && all[i].id!=2*code)i++;
            if(i==n)all[n++]=(AmmoSlot617){2*code,count,-1,0,0,0};
            if(slot==selectedSlot)center=i;
        }
        next[1]=all[center];
        if(n>1)next[0]=all[(center+n-1)%n];
        if(n>2)next[2]=all[(center+1)%n];
        static int last=-1;
        if(last!=(int)selectedSlot){
            LOG("[Xth] bow672 slot=%u center=%u types=%d\n",selectedSlot,next[1].id,n);
            last=selectedSlot;
        }
    }else if(active){
        uint32_t pd=LD32(h+0x13c4u);
        int selected=(int)LD32(h+0x2b78u), matching_shell=-1;
        unsigned selected_slot=LD8(h+0x2b80u);
        if(sane(pd))for(unsigned slot=0;slot<50;slot++){
            uint16_t id=(uint16_t)(2*hcall(c,0x4fef48u,h,slot,0));
            int shell=wheel_ammo615(id);if(!id || shell<0 || shell>=74)continue;
            unsigned count=hcall(c,0x4ffba0u,h,slot,0);if(count>65535)continue;
            uint32_t shot=hcall(c,0x2e19b8u,pd+4,(unsigned)shell,0);
            if(!shot || !hcall(c,0x2e1108u,shot,0,0))continue;
            // The native refresh uses +75 for pouch ammunition. The built-in bank uses the shell directly.
            unsigned item=id/2;
            bool internal=item>=132 && item<=205;
            unsigned magazine=(unsigned)shell+((item>=100 && item<=131)?75:0);
            uint8_t loaded=magazine<=106?LD8(h+0x2b86u+magazine):0;
            if(siege && slot==selected_slot && shell==(int)LD32(h+0x2b7cu)){
                int rounds=(int16_t)LD16(h+0x3326u);
                loaded=rounds>0 && rounds<=255?(uint8_t)rounds:0;
            }
            if(!count && !loaded && slot!=selected_slot)continue;
            // Different native item IDs can share the same shell and have separate magazines.
            int duplicate=0;
            while(duplicate<n && all[duplicate].id!=id)++duplicate;
            if(duplicate<n){
                if(slot==selected_slot){center=duplicate;native_slots619[duplicate]=slot;}
                continue;
            }
            bool can_siege=weapon_type()==4 && (LD8(shot+4)&3)==3;
            native_slots619[n]=slot;
            all[n]=(AmmoSlot617){id,(uint16_t)count,shell,loaded,internal,can_siege};
            if(slot==selected_slot)center=n;
            if(shell==selected && matching_shell<0)matching_shell=n;
            n++;
        }
        // The native selected-shell field can temporarily become invalid when the last round is fired.
        // Keep showing the remaining supported ammo instead of blanking all three HUD slots.
        if(center<0)center=matching_shell;
        if(center<0 && n>0){
            for(int i=0;i<n;i++)if(all[i].count){center=i;break;}
            if(center<0)center=0;
            // The native selected-shell field can remain stale after the last
            // round is fired. Commit the fallback slot back to the game so the
            // next reload and subsequent snapshots use the same ammo identity.

        }
        if(center>=0){
            // Keep the independent bar's center and the game's native ammo
            // selection identical. The native field may still point at an
            // exhausted shell even after the bar has moved to a stocked one.
            if(!siege && (all[center].shell!=selected || native_slots619[center]!=selected_slot))
                ammo_select620(c,h,native_slots619[center],all[center].shell);
            if(!siege && steps && n>1){
                center=((center-steps)%n+n)%n;
                ammo_select620(c,h,native_slots619[center],all[center].shell);
                LOG("[Xth] ammo620 direct shell=%d steps=%d input=no-L\n",all[center].shell,steps);
            }
            if(!siege && reload){
                bool found=!use_id;
                for(int i=0;i<n;i++)if(all[i].id==use_id){center=i;found=true;break;}
                if(!found)reload=false;
            }
            if(!siege && reload && all[center].count){
                ammo_select620(c,h,native_slots619[center],all[center].shell);
                if(weapon_drawn()==0){host_input_press("R",8);host_input_press("A",8);}
                host_input_press("X",8);
                LOG("[Xth] ammo620 reload input=X\n");
            } else if(!siege && reload) {
                LOG("[Xth] ammo620 reload skipped: empty shell=%d\n",all[center].shell);
            }
            next[1]=all[center];
            if(n>1)next[0]=all[(center+n-1)%n];
            if(n>2)next[2]=all[(center+1)%n];
        }
    }
    pthread_mutex_lock(&g_mu);memcpy(ammo617,next,sizeof next);pthread_mutex_unlock(&g_mu);
}
void hudbar_frame(Cpu *c, uint32_t pl) {
    uint32_t h = weapon_hunter();
    // Only the local hunter owns this queue and its completion state.
    if (pl != h || !sane(pl)) return;
    ammo_snapshot617(c,h);
    g_frame_cnt++;
    fill_snapshot(h);
    bool native_busy = false;
    if (pl && sane(pl)) {
        g_sel_mgr = LD16(pl + PL_ITEM_SLOT);
        uint32_t vt = LD32(pl);
        uint32_t cs = vt ? LD32(vt + VF_CAN_SELECT) : 0;
        native_busy = hcall(c, FN_PL_BUSY, pl, 0, 0) != 0;
        bool may = hcall(c, FN_PL_IS_LOCAL, pl, 0, 0) == 1 &&
                   !native_busy &&
                   cs && hcall(c, cs, pl, 1, 0) == 1;
        g_bar_may = may ? 1 : 0;
    } else {
        g_bar_may = 0;
    }

    bool wheel_pending=false;
    pthread_mutex_lock(&g_mu);
    if (g_wheel_count && !g_wheel_queue[g_wheel_head].craft) {
        wheel_pending=true;
    }
    pthread_mutex_unlock(&g_mu);
    uint64_t input_buttons=0;
    int32_t input_sticks[4];
    input_get(&input_buttons,input_sticks);
    if (hudbar_should_interrupt_run(wheel_pending || __atomic_load_n(&g_req_slot,__ATOMIC_ACQUIRE)>=0,g_use_busy!=0,g_bar_may!=0,weapon_drawn(),input_buttons)) {
        if (!__atomic_exchange_n(&g_run_interrupt,1,__ATOMIC_ACQ_REL))
            (void)0;
    } else if (!wheel_pending && __atomic_load_n(&g_req_slot,__ATOMIC_ACQUIRE)<0 && !g_use_busy) {
        if (__atomic_exchange_n(&g_run_interrupt,0,__ATOMIC_ACQ_REL))
            (void)0;
    }

    // [#120] While the dispatched action is in flight, track the native action code instead of a timer.
    // Once the watched count drops we note the item was consumed. entered = the native accepted the order
    // (action code moved off the idle snapshot, eligibility dropped, or busy rose). Release when either:
    //  - rejected: within the short frame grace the action never started and eligibility is still up
    //    (the native ignored the use); or
    //  - finished: the action started, and the action code returned to the idle baseline / a known idle
    //    pose. may/native_busy do NOT toggle during the animation on-device, so they are not completion
    //    signals; the stuck guard frees the lock only if an entered action never returns to idle.
    if (g_use_busy) {
        uint64_t nowu = plat_now_ns();
        int cnt_now = -1;
        pthread_mutex_lock(&g_mu);
        for (int i = 0; i < g_snap_n; i++) {
            if (g_snap[i].mgr_slot == g_use_mon_mgr) { cnt_now = g_snap[i].count; break; }
        }
        pthread_mutex_unlock(&g_mu);
        if (!g_use_consumed && cnt_now >= 0 && g_use_count0 > 0 && cnt_now < g_use_count0) {
            g_use_consumed = 1;
            (void)0;
        }
        uint16_t cur_st = (pl && sane(pl)) ? LD16(pl + PL_ACT_ST) : 0;
        uint16_t cur_no = (pl && sane(pl)) ? LD16(pl + PL_ACT_NO) : 0;
        if (input_buttons & (1ull << BTN_Y)) g_use_saw_y = 1;
        // Eligibility/busy alone also changes during Valor recovery. It is not
        // evidence that the item press was accepted.
        if (g_use_consumed || (g_use_saw_y &&
            (cur_st != g_use_st0 || cur_no != g_use_no0))) g_use_entered = 1;

        // [#120] Back to idle, NOT may/busy: on-device log2 shows may=1 and native_busy=0 throughout the
        // use animation, so those probes do not toggle and cannot gate completion. Release only after the
        // action code returned to the dispatch snapshot, or to a known idle pose (1:000 standing,
        // 2:016 walking). entered already guarantees the native left idle first, so a mid-action pose
        // matching the idle list cannot release early.
        bool at_baseline = (cur_st == g_use_st0 && cur_no == g_use_no0);
        bool at_idle = (cur_st == 1 && cur_no == 0) || (cur_st == 2 && (cur_no == 1 || cur_no == 2 || cur_no == 9 || cur_no == 16));
        const bool y_released = input_y_release_frame() > g_use_y_end_frame;
        bool rejected = y_released && !g_use_consumed && !g_use_entered && (g_bar_may || g_use_pin654);
        bool finished = y_released && g_use_entered && (at_baseline || at_idle);
        bool stuck = nowu - g_use_dispatch_ns >= USE_STUCK_MS * 1000000ull;
        if (rejected || finished || stuck) {
            g_use_busy = 0;
            __atomic_store_n(&g_controller_item_pending, 0, __ATOMIC_RELEASE);
            __atomic_store_n(&g_run_interrupt,0,__ATOMIC_RELEASE);
            (void)0;
        }
    }

    // [#111] Quest end / abandon: leaving the hunt back to a town resets the whole self-drawn bar to the
    // cold-start empty layout before the next quest loads. Only our own caches are cleared; the native pouch
    // order / selected-slot logic is untouched. The town->field edge below re-asserts the empty anchor as a
    // second check when departing again.
    {
        uint64_t nowt = plat_now_ns();
        bool in_town = g_town_ns != 0 && nowt - g_town_ns < 1000 * 1000000ull;
        static bool s_was_town = true;
        if (!s_was_town && in_town) {
            char why[128];
            snprintf(why, sizeof(why), "[hudbar] field->town: bar reset to empty (native sel=%u)", g_sel_mgr);
            bar_reset_empty(0, why);
        }
        if (s_was_town && !in_town) {
            char why[128];
            snprintf(why, sizeof(why), "[hudbar] town->field: reset view anchor %u -> 0x28 (native sel=%u)",
                     g_view_mgr, g_sel_mgr);
            bar_reset_empty(1, why);
        }
        // [#111] Independent session-rebuild signal: the player object pointer changes when a quest loads /
        // reloads even if the return-to-town screen never refreshes g_town_ns (so the town edge above stays
        // stuck in field state and never re-arms the recentre). On a changed pointer, reset the self-drawn
        // bar and arm the recentre so the new session opens with the empty place centred.
        if (pl && sane(pl)) {
            if (g_seen_pl && pl != g_seen_pl) {
                char why[160];
                snprintf(why, sizeof(why), "[hudbar] pl changed %08x -> %08x (frame %d): bar reset + recentre",
                         g_seen_pl, pl, g_frame_cnt);
                bar_reset_empty(1, why);
            }
            g_seen_pl = pl;
        }
        s_was_town = in_town;
    }

    // [#111] Apply the enter-hunt recentre: on the first valid frame write the native selected slot / code
    // cache back to the empty place (0x28) and keep the self-drawn anchor there, so the blank slot opens in
    // the middle. Released after applying; a short max deadline drops it if pl never becomes valid.
    if(config_live_touch_hud()==HUD_WHEEL){
        // Follow the native selection without resetting it to the empty slot.
        g_recenter=0;
        g_sel_mgr=LD16(pl+PL_ITEM_SLOT);
        g_view_mgr=g_sel_mgr;
    }
    if (g_recenter) {
        if (pl && sane(pl)) {
            ST16(pl + PL_ITEM_SLOT, 0x28u);
            ST16(pl + PL_CODE_CACHE, 0);
            g_view_mgr = 0x28u;
            g_sel_mgr = 0x28u;
            g_nav_dirty = 0;
            g_recenter = 0;
            (void)0;
        } else if (plat_now_ns() - g_recenter_ns >= RECENTER_MAX_MS * 1000000ull) {
            g_recenter = 0;
        }
    }

    // Only our own navigation (swipe / arrows / jump) moves the self-drawn window; a use writes the
    // selected slot for the validator but must not recentre the view, so the anchor holds its old value.
    if (g_nav_dirty) { g_view_mgr = g_sel_mgr; g_nav_dirty = 0; }

    // Walk the native FN_ITEM_NEXT chain both ways from the selected slot and cache the five visible
    // positions (centre + two each side), mapped onto the snapshot. The HUD window reads these directly.
    if (pl && sane(pl)) {
        pthread_mutex_lock(&g_mu);
        if (hudbar_window_needs_refresh(g_snap_generation, g_window_generation,
                                        g_view_mgr, g_window_view_mgr, g_window_valid)) {
            fill_window(c, pl);
            g_window_generation = g_snap_generation;
            g_window_view_mgr = g_view_mgr;
            g_window_valid = 1;
        }
        pthread_mutex_unlock(&g_mu);
    }

    int reqsel = __atomic_exchange_n(&g_req_sel, -1, __ATOMIC_ACQ_REL);
    if (reqsel >= 0) {
        if (pl && sane(pl)) {
            HudSlot st;
            pthread_mutex_lock(&g_mu);
            bool ok = reqsel < g_snap_n;
            if (ok) st = g_snap[reqsel];
            pthread_mutex_unlock(&g_mu);
            if (ok) {
                ST16(pl + PL_ITEM_SLOT, st.mgr_slot);
                ST16(pl + PL_CODE_CACHE, st.code);
                (void)0;
            }
        }
    }

    // Consumed after reqsel so the dump sees the freshly-written code cache / selected slot.


    if (h != pl || !sane(pl) || !presence_in_quest()) return;

    // Keep the tap pending through Valor sheathing. Do not interpret the existing
    // sheath animation as acceptance of a synthetic item-use press.
    // Also wait until the input sample actually contains an R release before Y.
    // The native special-item predicate accepts internal item code 0x4e
    // (public item ID 156, Dung Bomb) in its supported restraint states.
    // Keep the normal item gate intact. The original Y handler still validates,
    // consumes and ends the pin. Never force an action or edit item counts here.
    int pending654=__atomic_load_n(&g_req_slot,__ATOMIC_ACQUIRE);
    uint16_t pending_id654=0;
    pthread_mutex_lock(&g_mu);
    if(pending654>=0 && pending654<g_snap_n && g_snap[pending654].count)
        pending_id654=g_snap[pending654].id;
    pthread_mutex_unlock(&g_mu);
    const bool pin_tap654 = pending_id654==156 &&
        hcall(c,FN_PL_IS_LOCAL,pl,0,0)==1 && hcall(c,0x4fae10u,pl,0x4e,0)!=0;
    const bool tap_ready = !g_use_busy &&
                          ((g_bar_may && !native_busy && (weapon_drawn() || weapon_auto_run_allowed())) || pin_tap654) &&
                          !(input_buttons & ((1ull << BTN_R) | (1ull << BTN_Y))) &&
                          (!g_use_y_end_frame || input_y_release_frame() > g_use_y_end_frame);
    int req = tap_ready ? __atomic_exchange_n(&g_req_slot, -1, __ATOMIC_ACQ_REL) : -1;

    // Resolve the requested HUD slot against the live snapshot (under lock), then point the native
    // selected-slot / code cache at it and let the native input path use it.
    // On-device anchor (A106): bare DO_ACTION 085 is rejected by the vtable+0x718 validator; the
    // working path writes slot@0x3298 + code@0x2520, then synthesizes a native Y press (the item-use
    // face button) so the 0x4ea state machine does eligibility / pre-writes / dispatch itself.
    HudSlot target;
    pthread_mutex_lock(&g_mu);
    WheelRequest wheel_request={0};
    bool have_wheel_request=false;
    if (g_wheel_count && g_wheel_queue[g_wheel_head].craft) {
        wheel_request=g_wheel_queue[g_wheel_head];
        g_wheel_head=(g_wheel_head+1)%((unsigned)(sizeof(g_wheel_queue)/sizeof(*g_wheel_queue)));
        --g_wheel_count;
        have_wheel_request=true;
    } else if (req < 0 && !g_use_busy && g_wheel_count &&
               (!g_use_y_end_frame || input_y_release_frame() > g_use_y_end_frame)) {
        const bool interrupting_run = __atomic_load_n(&g_run_interrupt,__ATOMIC_ACQUIRE) != 0;
        unsigned st = LD16(pl + PL_ACT_ST), no = LD16(pl + PL_ACT_NO);
        const bool idle = (st == 1 && no == 0) || (st == 2 && (no == 1 || no == 2 || no == 3 || no == 9 || no == 16));
        const bool running = !weapon_drawn() && (input_buttons & (1ull << BTN_R));

        const bool immediate_craft = g_wheel_queue[g_wheel_head].craft && g_wheel_queue[g_wheel_head].immediate;
        const bool action_active = !running && !interrupting_run && !idle;
        const bool action_aware_ready = !g_wheel_queue[g_wheel_head].action_aware || !action_active;
        if (action_aware_ready && ((g_bar_may && idle) || interrupting_run || immediate_craft ||
                                   g_wheel_queue[g_wheel_head].action_aware)) {
            wheel_request=g_wheel_queue[g_wheel_head];
            g_wheel_head=(g_wheel_head+1)%((unsigned)(sizeof(g_wheel_queue)/sizeof(*g_wheel_queue)));
            --g_wheel_count;
            have_wheel_request=true;
        }
    }
    if (have_wheel_request && wheel_request.craft) {
        if (req >= 0) __atomic_store_n(&g_req_slot, req, __ATOMIC_RELEASE);
        pthread_mutex_unlock(&g_mu);
        bool crafted = false;
        for (unsigned batch = 0; batch < 99 && craft_item(c, wheel_request.id); ++batch)
            crafted = true;
        fill_snapshot(h);
        if (crafted) se_mix_success_trigger();
        bool queued_use_after = false;
        if (wheel_request.use_after) {
            pthread_mutex_lock(&g_mu);
            bool usable = wheel_ammo615(wheel_request.id)>=0;
            for (int i = 0; i < g_snap_n; ++i)
                if (g_snap[i].id == wheel_request.id && g_snap[i].count) { usable = true; break; }
            if (usable && g_wheel_count < sizeof(g_wheel_queue) / sizeof(*g_wheel_queue)) {
                const unsigned capacity = sizeof(g_wheel_queue) / sizeof(*g_wheel_queue);
                g_wheel_head = (g_wheel_head + capacity - 1) % capacity;
                g_wheel_queue[g_wheel_head] = (WheelRequest){.id = wheel_request.id, .action_aware = 1,
                    .controller = wheel_request.controller};
                ++g_wheel_count;
                queued_use_after = true;
            }
            pthread_mutex_unlock(&g_mu);
        }
        if (wheel_request.controller && !queued_use_after)
            __atomic_store_n(&g_controller_item_pending, 0, __ATOMIC_RELEASE);
        return;
    }
    if(have_wheel_request && wheel_ammo615(wheel_request.id)>=0){
        pthread_mutex_unlock(&g_mu);
        wheel_reload615(c,pl,wheel_request.id);
        if(wheel_request.controller)__atomic_store_n(&g_controller_item_pending,0,__ATOMIC_RELEASE);
        return;
    }
    if (have_wheel_request && req<0) {
            uint16_t id=wheel_request.id;
            for (int i = 0; i < g_snap_n; ++i)
                if (g_snap[i].id == id && g_snap[i].count) { req = i; break; }
    }
    if (req < 0 || req >= g_snap_n || g_snap[req].count == 0) {
        if (have_wheel_request && wheel_request.controller)
            __atomic_store_n(&g_controller_item_pending, 0, __ATOMIC_RELEASE);
        pthread_mutex_unlock(&g_mu); return;
    }
    target = g_snap[req];
    pthread_mutex_unlock(&g_mu);

    // Requests resolved through the item snapshot use the same ammo route as
    // direct wheel requests. An ammo item must never become a Y item-use press.
    if(wheel_ammo615(target.id)>=0){
        wheel_reload615(c,pl,target.id);
        if(wheel_request.controller)__atomic_store_n(&g_controller_item_pending,0,__ATOMIC_RELEASE);
        return;
    }

    // UI requests can be replaced between eligibility and atomic consumption.
    // Revalidate the resolved item before applying the special pin exception.
    if(pin_tap654 && (target.id!=156 || !target.count ||
       !hcall(c,0x4fae10u,pl,0x4e,0))) return;

    if (g_use_y_end_frame && input_y_release_frame() <= g_use_y_end_frame) {
        __atomic_store_n(&g_req_slot, req, __ATOMIC_RELEASE);
        return;
    }
    if (g_use_write_slot || pin_tap654) ST16(pl + PL_ITEM_SLOT, target.mgr_slot);
    ST16(pl + PL_CODE_CACHE, target.code);
    (void)0;
    // The input thread must drop physical/automatic R before delivering native Y.
    if(weapon_drawn()==0)__atomic_store_n(&g_run_interrupt,1,__ATOMIC_RELEASE);
    // No busy ownership if the synthetic-input queue rejected the request.
    const unsigned use_frames = wheel_request.controller == 1 ? 2 : 8;
    if (!host_input_press("Y", use_frames)) {
        if (wheel_request.controller) __atomic_store_n(&g_controller_item_pending, 0, __ATOMIC_RELEASE);
        return;
    }
    g_use_y_end_frame = g_present_count + use_frames + 1;
    g_use_saw_y = 0;
    // [#119] Mark the action in flight; the lock clears in hudbar_frame once the native action returns to
    // idle (eligible + not busy), driven by live action state rather than a fixed timer.
    g_use_busy = 1;
    g_use_pin654 = pin_tap654;
    if(pin_tap654)LOG("[Xth] pinned Dung Bomb use selected slot=%u code=%u native Y\n",target.mgr_slot,target.code);
    g_use_dispatch_ns = plat_now_ns();
    g_use_mon_mgr = target.mgr_slot;
    g_use_count0 = target.count;
    g_use_consumed = 0;
    g_use_entered = 0;
    g_use_st0 = LD16(pl + PL_ACT_ST);
    g_use_no0 = LD16(pl + PL_ACT_NO);
}

void hudbar_init(void) {
    // Hooks are reused from itembar.c (unconditional FN_ITEM_BAR handler); nothing to register here yet.
}
