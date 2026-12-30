// Two-button inputs (the Hunting Horn's X+A, the Lance's X+A+R...) at high frame rates. The player's input update
// (0x47ca28, every weapon) holds a press for a moment to see whether another button joins it: it sets bit 0 of the
// player's input bits (+0x1444) and a countdown (+0x1448 = 2.0, 0x47d558), takes 1.0 off the countdown each update
// (0x47ca84: `vmov.f32 s2, #-1.0`, then `vadd`) and gives the press on its own when it reaches 0. Two updates: 67 ms at
// the Switch's 30 updates a second, 17 ms at 120 fps, 8 ms at 240, so both buttons had to go down almost together.
// The patched constant takes s = step / 2 updates off instead (step: the engine's frame step in 60 fps frames, s = 1
// at 30 fps; at most 1, below 30 fps as the original): the window lasts 67 ms at any frame rate (tools/gen.py PATCHES,
// "Two-button input window"). [Controls] ComboInputWindow = Strict keeps 1.0 per update.
//
// Three buttons (R+X+A: the Lance's charge, the Gunlance's Wyvern's Fire) at high frame rates. The window ends on the
// second press and resolves what it has (0x47cb44): the third button had to come in that same update, 33 ms wide on
// the Switch and 7 ms at 150 fps, or R+X (a guard thrust) came out. The longer window made it worse: R pressed just
// before X and A used to be alone and held by then. And a mod that reports held buttons as pressed every update (Better
// Inputs, for its hold-to-repeat: the pad's new-press word, 0x5de064) ended every window after one update, and turned
// R held for a while + X into R+X at once. So for the local player, between 30 and any higher frame rate, in Lenient:
// combowin_begin (0x47ca38) gives the code that decides (up to 0x47cc58, combowin_end puts the word back) a corrected
// new-press word: R / ZR is new only when it really went down, a running window sees only real presses (a held button
// repeats once per window: 67 ms, as on the Switch), and a press that makes two of R, X and A, with the third not
// held, waits for it, one 30 fps update at most and with the window stopped. A lone press isn't delayed. And a button
// left over from a two-button input, when the other was let go first, doesn't repeat until it goes up: Better Inputs
// went on repeating X alone after X+A, which read as an X tap and, with R held, a poke instead of the charge.
#include "../config.h"
#include "../hle.h"
#include <stdatomic.h>

#define G_SYSTEM  0x2326764u  // engine system object *: +0x68 the frame step in 60 fps frames
#define G_OPTIONS 0x1a97f78u  // options object *: +0x446e 0: R is the modifier button, else ZR (0x85f93c)
#define PL_LOCAL  0x13ccu     // player: bit 0 the local player's
#define PL_HELD   0x13f4u     // player: u16 buttons held
#define PL_NEW    0x13f8u     // player: u16 buttons newly pressed
#define PL_FLAGS  0x1444u     // player: bit 0 a window is running, bits 13+ the presses it holds
#define PAD_R     0x40u
#define PAD_ZR    0x800u
#define PAD_FACE  0x1b0u      // A, B, X, Y
#define PAD_XA    0x120u
#define WAIT_STEP 2.0f        // the longest a press waits for the third button: one 30 fps update, in 60 fps frames

static _Thread_local bool g_stop;      // this update's window doesn't count down
static _Thread_local uint32_t g_pl;    // the player whose new-press word is changed until combowin_end ...
static _Thread_local uint16_t g_word;  // ... and the word
static _Atomic uint32_t input_updates,xa_sample604;
uint32_t xa_poll604(void){return atomic_load(&xa_sample604);}

uint32_t combowin_input_updates(void) {
    return atomic_load_explicit(&input_updates, memory_order_relaxed);
}

// The first sample of 115/2045 may still have the 114 motion clock.
// Observe each local update even before a swipe is queued. Remember the
// first opening across loops of the same hold, never across separate holds.
static unsigned advance_hold576(unsigned phase,float frame){
    if(!phase && frame>=0 && frame<30)return 1;
    if(phase==1 && frame>=30)return 2;
    return phase;
}
static _Atomic uint64_t hold_sample576;
unsigned hold_phase576(uint32_t pl){
    uint64_t v=atomic_load(&hold_sample576);
    return (v>>32)==pl ? (unsigned)v : 0;
}
// On entry the action/table can switch before the previous motion clock resets.
// Publish only thresholds observed during this local player's fresh startup.
static _Atomic uint64_t entry_sample578;
unsigned entry_phase578(uint32_t pl){
    uint64_t v=atomic_load(&entry_sample578);
    return (v>>32)==pl ? (unsigned)v : 0;
}
static void sample_hold576(uint32_t pl){
    if(LD16(pl+0x2506)==1 && LD16(pl+0x250a)==0x114 && LD16(pl+0x24ac)==2044){
        unsigned old=entry_phase578(pl);
        float f=LDF(pl+0x14d0);
        unsigned next=old;
        if(f>=0 && f<20)next=1;
        else if(old && f>=20 && f<=70)next=f>=30?3:2;
        if(next!=old){
            atomic_store(&entry_sample578,((uint64_t)pl<<32)|next);
            LOG("[Xth] Y579 entry phase=%u frame=%.2f\n",next,(double)f);
        }
    }else if(atomic_load(&entry_sample578))atomic_store(&entry_sample578,0);
    unsigned phase=hold_phase576(pl);
    if(LD16(pl+0x2506)!=1 || LD16(pl+0x250a)!=0x115 || LD16(pl+0x24ac)!=2045){
        if(atomic_load(&hold_sample576))atomic_store(&hold_sample576,0);
        return;
    }
    float frame=LDF(pl+0x14d0);
    unsigned next=advance_hold576(phase,frame);
    if(next!=phase){
        atomic_store(&hold_sample576,((uint64_t)pl<<32)|next);
        LOG("[Xth] Y579 hold phase=%u frame=%.2f\n",next,(double)frame);
    }
}

#include "warning692.inc"
static _Atomic unsigned trace_left573;
void trace_y573(void) { atomic_store(&trace_left573, 40); }
void combowin_begin(uint32_t pl) {
    static uint32_t last_pl;
    static uint16_t last_held, waiting;  // (waiting: presses kept from the code that decides)
    static uint16_t combo, leftover;     // the buttons of the last input of two or more; those still held after it broke up
    static float waited;
    if (!(LD8(pl + PL_LOCAL) & 1)) return;
    sample_hold576(pl);
    uint32_t tick604=atomic_fetch_add_explicit(&input_updates,1,memory_order_relaxed)+1;
    uint16_t xa604=LD16(pl+PL_HELD)&PAD_XA;
    atomic_store(&xa_sample604,(tick604<<2)|(xa604==PAD_XA?3u:xa604?1u:0u));
    uint32_t sys = LD32(G_SYSTEM);
    float step = sys ? LDF(sys + 0x68) : 0.0f;
    warning_sample692(pl,step);
    uint16_t held = LD16(pl + PL_HELD);
    unsigned left=atomic_load(&trace_left573);
    if(left && atomic_compare_exchange_strong(&trace_left573,&left,left-1)){
        if(left==40 || left==29 || left==1 || LD16(pl+PL_NEW))
            LOG("[Xth] Xth582 native poll=%u held=%04x new=%04x action=%x:%x table=%u\n",
                41-left,held,LD16(pl+PL_NEW),LD16(pl+0x2506),LD16(pl+0x250a),LD16(pl+0x24ac));
    }
    if (pl != last_pl || config_live_combo_window() == COMBO_STRICT || !(step > 0.0f && step < 2.0f)) {
        last_pl = pl, last_held = held, waiting = 0, waited = 0.0f, combo = leftover = 0;
        return;
    }
    uint32_t opt = LD32(G_OPTIONS);
    uint16_t mod = opt && LD8(opt + 0x446e) ? PAD_ZR : PAD_R;
    uint16_t attack = mod | PAD_FACE, three = mod | PAD_XA;
    uint16_t word = LD16(pl + PL_NEW);
    uint32_t flags = LD32(pl + PL_FLAGS);
    uint16_t real = word & ~last_held;
    last_held = held;
    bool window = flags & 1;
    uint16_t saved = window ? (flags >> 13) & 0xfff : 0;
    uint16_t press = word & attack & (real | (uint16_t)~mod);
    if (window) press &= real;
    if (combo & ~held) leftover |= combo & held, combo = 0;
    leftover &= held;
    press &= real | (uint16_t)~leftover;
    if (waiting) {
        waiting |= real & three;
        waited += step;
        if (((held | saved | waiting) & three) == three || (real & attack & ~three) || (waiting & ~held) || waited >= WAIT_STEP) {
            press |= waiting;
            waiting = 0, waited = 0.0f;
        } else {
            press = 0;
            g_stop = true;
        }
    } else {
        uint16_t got = (saved | press) & three;
        if (__builtin_popcount(got) == 2 && (press & three & real) && !(press & ~three) && !(three & ~got & held)) {
            waiting = press;
            press = 0;
            g_stop = true;
        }
    }
    // A held modifier still belongs to a complete chord when its face keys arrive.
    // Keep filtering modifier repeats for ordinary single- and two-button inputs.
    if ((held & mod) && ((saved | press) & PAD_XA) == PAD_XA && (press & PAD_XA))
        press |= mod;
    if (press && __builtin_popcount((saved | press) & attack) >= 2) combo = (saved | press) & attack;
    g_pl = pl, g_word = word;
    ST16(pl + PL_NEW, (word & ~attack) | press);
}

void combowin_end(uint32_t pl) {
    if (g_pl == pl) ST16(pl + PL_NEW, g_word);
    g_pl = 0, g_stop = false;
}

float combowin_tick(void) {
    if (g_stop) return 0.0f;
    if (config_live_combo_window() == COMBO_STRICT) return 1.0f;
    uint32_t sys = LD32(G_SYSTEM);
    float s = sys ? LDF(sys + 0x68) * 0.5f : 1.0f;
    return s > 0.0f && s < 1.0f ? s : 1.0f;
}
