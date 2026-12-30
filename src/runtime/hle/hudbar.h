// Independent touch HUD item bar: live pouch snapshot + use-slot command queue.
// Snapshot offsets / use-action cache are NOT anchored yet (offline build): the reader fills empty
// slots until a real device re-anchors the pouch array and the hunter code/id cache. See
// HUD逆向诊断/路线C与HUD交接.md.
#pragma once
#include <stdint.h>
#include <stdbool.h>
#include "input.h"

struct Cpu;
typedef struct {uint16_t id,count;int shell; uint8_t loaded, internal, siege;} AmmoSlot617;
int hudbar_ammo617(AmmoSlot617 out[3]);

typedef struct {
    uint16_t id;       // bare item id (0: empty slot)
    uint16_t count;    // held count
    uint16_t code;     // runtime pouch code (pre code->id mapping)
    uint16_t mgr_slot; // manager entry index this snapshot entry came from
} HudSlot;

// Snapshot covers the whole manager entry table. The NEXT core caps entries at 0x32 (50); the old
// 16 truncated k>=16 entries out of g_snap, so put_native could not resolve them and the centre/right
// slots rendered blank (on-device 2026-11-13: sel=16 window [k14,k15,k16,k17,k18] showed only k14/k15).
#define HUDBAR_SLOTS 50
static inline bool hudbar_should_interrupt_run(bool wheel_pending, bool use_busy, bool bar_may,
                                               int drawn, uint64_t buttons) {
    (void)bar_may;
    return wheel_pending && !use_busy && drawn == 0 && (buttons & (1ull << BTN_R));
}
void hudbar_craft_item(uint16_t id, bool use_after);
void hudbar_queue_item(uint16_t id);
void hudbar_queue_controller_item(uint16_t id);
void hudbar_queue_controller_wheel(uint16_t id, int mode);
bool hudbar_controller_use_pending(void);
void hudbar_queue_item_action_aware(uint16_t id); // use now if no player action is active; otherwise wait for idle
void hudbar_queue_craft(uint16_t id, bool use_after, bool immediate);

void hudbar_init(void);                                   // main thread, after itembar_init
void hudbar_frame(struct Cpu *c, uint32_t pl);           // game thread, per item-bar update
void hudbar_use_slot(int slot);                           // touch thread: request using a slot
void hudbar_set_use_slot(int w);                          // [probe #104] 1: write PL_ITEM_SLOT on use; 0: code cache only
void hudbar_notify_nav(void);                             // [#104] our own navigation moved the selection: sync the self-drawn view anchor
void hudbar_select_slot(int slot);                        // debug: select-only, write cache, no Y
int hudbar_copy_if_changed(HudSlot out[HUDBAR_SLOTS], uint32_t *generation); // -1 if already current
int  hudbar_copy(HudSlot *out, int max);                  // touch thread: snapshot copy
bool hud_item_usable(uint16_t id);                        // quick-bar usable? false: hidden from our HUD
uint16_t hudbar_selected_mgr(void);                       // native selected pouch slot (pl+0x3298), 0x28 = empty place
int  hudbar_index_for_mgr(uint16_t mgr);                  // snapshot index for a manager slot, -1 if absent
int hudbar_snapshot(HudSlot *out, int max, int window[5]);
int  hudbar_window(int *out, int max);                   // five visible snapshot indices [L2,L1,C,R1,R2], -1 empty
int  hudbar_has_left(void);                              // [#146] 1: another held item exists to the left of centre
int  hudbar_has_right(void);                             // [#146] 1: another held item exists to the right of centre
int  hudbar_center_index(void);                           // [#107] centre snapshot index for a Y press, -1 if empty / in town / unusable
int  hudbar_may(void);                                    // [#107] per-frame eligibility mirrored from itembar.c (local / not busy / can-select)
int  hudbar_use_busy(void);                               // [#112] 1 while a dispatched use action is still in flight; new uses are dropped
bool hudbar_run_interrupt_active(void);                  // suppress running R until a queued wheel item starts/finishes
void hudbar_debug_dump(void);                             // control file: log the live snapshot to log.txt

// UI requests are consumed on the local game thread, without L input.
bool hudbar_siege_active669(uint32_t hunter);
bool hudbar_ammo_step619(int direction);
void hudbar_ammo_reload619(void);

void hudbar_ammo_use620(uint16_t id);
