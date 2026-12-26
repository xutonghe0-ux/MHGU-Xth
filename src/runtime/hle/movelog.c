// (debug) MHGU_LOG_MOVES=1: logs the player's actions and command table changes, for mapping a weapon's moves to its
// tables.
// A move picks the table of follow-up commands (input -> next action, frame window) it allows; the tables are the
// per-style rPlCmdTblList in arc\player\quest\w<weapon>_m<style>.arc (and com_m<style>.arc for the common moves).
// The game sets one through two functions (player, id, start frame[, mode]): id 1000 + n is common table n, 2000 + n
// the weapon's table n, 0 and 9999 none. The player keeps the id at +0x24ac and the table at +0x24a8.
// Actions (act_st, act_no, act_param, as in the commands' rPlBaseCmd: act_st 0x0001 common, 0x0010 weapon; bit 15
// set on some) start through the player's vtable +0x2f8 (0x4ab670, "do"; it first lets the weapon class remap them,
// vtable +0x718), which the command handling calls for a matched command, or 0x4831e0 ("set", e.g. back to idle);
// both logged.
// MHGU_CONTROL's "plact <act_st hex> <act_no> [param]" starts that action on the player (through "do"), and
// "plsweep <act_st hex> <first> <last>" each in turn, logging how long the player stays in it (for finding one).
// Every change of the player's action is logged too ("is"), also those started some other way than "do" / "set".
// MHGU_PLSNAP=<file>: the player's memory (PLSNAP_BYTES) every update for PLSNAP_UPDATES updates from a knockback
// (1:85 / 1:86) or the control file's "plsnap [updates]", appended to the file: per update a header {"PSNP", frame,
// step (f32, 60 fps frames), player} and the bytes (for finding a status timer by comparing the updates).
#include <stdlib.h>
#include <stdio.h>

#include "../hle.h"
#include "hudbar.h"
#include "../config.h"
#include "input.h"

#define FN_SET_CMDTBL   0x4e9b7cu  // (player, id, start frame)
#define FN_SET_CMDTBL2  0x4e9c50u  // (player, id, start frame, mode)
#define FN_SET_ACTION   0x4831e0u  // (player, act_st, act_no, act_param)
#define FN_DO_ACTION    0x4ab670u  // (player, act_st, act_no, act_param)
#define FN_PL_INPUT     0x47ca28u  // (player): its input update, every update
#define PL_ACT_ST       0x2506u    // player: the current action (u16 act_st, act_no)
#define PL_ACT_NO       0x250au
#define G_SYSTEM        0x2326764u  // engine system object *: +0x68 the frame step in 60 fps frames
#define PLSNAP_BYTES    0x3800u
#define PLSNAP_UPDATES  900

// (debug) pouch probe: getter 0x4f80f8 resolves a pouch slot to an (item_id, count) u16 pair.
// ABI fixed by disasm: r0=obj, r1=out_code(sb), r2=out_cnt(r8), r3=out3(r7), sl=out4,
// slot on the first outgoing stack word (the getter's r5 = [sp+0x2c]); a miss returns r0=0 and
// leaves the outputs at 0xff. ARM function: entry 0x4f80f8 = push{r4,r5,r6,r7,r8,sb,sl,lr}
// (raw word 0xe92d47f0); 0x4f8100 is body+8, NOT a separate entry. Old note "0x4f80f8 blx lr stub"
// was a Thumb misread of the first two bytes f0 47 (0x47f0=bx lr); the vtable slots in data all
// point at 0x4f80f8, confirming it as the real entry.
// Known pouch (Books 2/4/6/8, Mega Potion 20 x9, Barrel Bomb S 176 x9, Ancient Potion 58 x2, Dung Bomb 156 x9).
#define FN_POUCH_GETTER 0x4f80f8u
#define FN_NEXT_CORE    0x39bfccu  // core of FN_ITEM_NEXT: entry r0 = the pouch/singleton object, r1=slot, r2=dir
#define FN_SLOTMAP      0x48813cu  // (player, slot) -> internal entry index; global manager -> FN_LOOKUP
#define FN_LOOKUP       0x39c21cu  // (manager, code) -> entry count s16; entry code+0x1a, count+0x1c, third+0x1e
#define FN_ITEM_NEXT    0x4880fcu  // (player, slot, 0 right / 1 left) -> next slot holding an item; bar navigation
#define POUCH_SLOT0     8u    // real slot numbering starts at 8 (jump table (slot-8)>>1)
#define POUCH_SLOTS     50   // probe dump entry count; core caps at 0x32(50), aligned with HUDBAR_SLOTS (old 16 truncated k>=16)
#define MGR_VT          0x0196c620u  // inventory/pouch manager class vtable (found by heap diff)
#define HEAP_LO         0x0c000000u
#define HEAP_HI         0x0c400000u

static FILE *g_snap;
static volatile int g_snap_req;
static int g_snap_left;

void movelog_snap(int updates) {
    __atomic_store_n(&g_snap_req, updates > 0 ? updates : PLSNAP_UPDATES, __ATOMIC_RELEASE);
}

static volatile int g_req;  // plact / plsweep from the control file
static uint32_t g_req_st, g_req_no, g_req_param;
static volatile int g_sweep;
static uint32_t g_sweep_st, g_sweep_next, g_sweep_last, g_sweep_cur = ~0u;
static uint64_t g_sweep_start_ns, g_sweep_wait_ns;

// MHGU_LOG_INPUT=1: independent of MHGU_LOG_MOVES, registers only the FN_PL_INPUT hook and dumps the raw/derived
// key words and the submitted action bits, to map an injected Npad bit to the slot-switch actions 0x43/9 (left)
// and 0x44/10 (right). Action bits live in a bit array at pl+0x1414: word (act>>5)*4, bit (act&0x1f).
static int g_log_moves, g_log_input;

void movelog_request(uint32_t st, uint32_t no, uint32_t param) {
    g_req_st = st, g_req_no = no, g_req_param = param;
    __atomic_store_n(&g_req, 1, __ATOMIC_RELEASE);
}

void movelog_sweep(uint32_t st, uint32_t first, uint32_t last) {
    g_sweep_st = st, g_sweep_next = first, g_sweep_last = last, g_sweep_cur = ~0u, g_sweep_wait_ns = 0;
    __atomic_store_n(&g_sweep, 1, __ATOMIC_RELEASE);
}

#define PL_ITEM_SLOT 0x3298u  // u16: the selected pouch slot

// hunter resolution, mirroring hle/weapon.c (the FN_PL_INPUT r0 may be a controller wrapper, not the hunter root)
#define G_SPLAYER      0x1a85b58u
#define G_GAMECONTROL  0x1a8ca48u
#define FN_DRAWN       0x4a2444u
#define VT_DRAWN       94u
#define MAIN_LO        0x00200000u
#define MAIN_HI        0x02347000u
#define CODE_LO        0x01000000u  // real vtable / code pointers live here; 0x02xxxxxx halfwords are packed data noise
#define CODE_HI        0x01a00000u
#define LINK_A         0x15b0u
#define LINK_B         0x3010u

static bool poke_sane(uint32_t a) { return a >= 0x08000000u && a < 0xF0000000u && !(a & 3); }
// Wider read guard: also covers the 0x02-0x08 data/scratch segment the game passes as getter output buffers
// (e.g. 05771140/05771148), which poke_sane (heap-only) rejects.
static bool rd_sane(uint32_t a) { return a >= 0x02000000u && a < 0xF0000000u && !(a & 3); }
static bool poke_is_hunter(uint32_t p) {
    if (!poke_sane(p)) return false;
    uint32_t vt = LD32(p);
    return vt >= MAIN_LO && vt < MAIN_HI && !(vt & 3) && LD32(vt + 4 * VT_DRAWN) == FN_DRAWN;
}
static uint32_t resolve_hunter(void) {
    uint32_t gc = LD32(G_GAMECONTROL), sp = LD32(G_SPLAYER);
    if (!poke_sane(gc) || !poke_sane(sp)) return 0;
    uint32_t slot = LD32(gc + 0x30);
    if (slot > 3) return 0;
    uint32_t pl = LD32(sp + 0x1c + 4u * slot);
    if (!poke_sane(pl)) return 0;
    if (poke_is_hunter(pl)) return pl;
    if (poke_is_hunter(LD32(pl + LINK_A))) return LD32(pl + LINK_A);
    if (poke_is_hunter(LD32(pl + LINK_B))) return LD32(pl + LINK_B);
    return 0;
}

// Action bit in the pl+0x1414 bit array (0x285de4 submit / 0x285e2c query): word (act>>5)*4, bit (act&0x1f).
static int act_bit(uint32_t pl, uint32_t act) {
    if (!poke_sane(pl)) return 0;
    return (int)((LD32(pl + 0x1414u + (act >> 5) * 4u) >> (act & 31)) & 1u);
}

static volatile int g_pouch_req;
static uint32_t g_oid, g_ocnt;  // guest u16 output buffers, allocated once
static volatile uint32_t g_pouch_obj;  // singleton/pouch object captured by the FN_ITEM_NEXT core hook
static volatile uint32_t g_lookup_obj; // manager object captured by the FN_LOOKUP hook (live per-player pouch)
static volatile uint32_t g_lookup_real; // subset of g_lookup_obj whose vtable == MGR_VT (real inventory mgr; UI mirror skipped)
static FILE *g_trace;                   // getter_trace.bin: raw pre/post registers of real FN_POUCH_GETTER calls
static int g_trace_n;                   // distinct (r0,r1) traces captured
static FILE *g_next_trace;              // next_trace.bin: raw pre/post registers of the outer FN_ITEM_NEXT calls
static int g_next_n;                    // distinct (r0,r1) next-nav traces captured
static volatile uint32_t g_next_obj;    // last FN_ITEM_NEXT r0 (player/wrapper as passed by the bar handler)

// Exposed for the independent HUD snapshot: the live pouch manager captured by the passive core/lookup
// hooks. On A097b this is 0x19b391f0 (vt 0x0193f5f8); entries hold internal code @+0x1a+4k, count @+0x1c+4k.
uint32_t movelog_pouch_obj(void) { return g_lookup_obj ? g_lookup_obj : g_pouch_obj; }
static volatile uint32_t g_next_ret;    // last FN_ITEM_NEXT r0 return (next occupied slot)

void movelog_pouch(void) { __atomic_store_n(&g_pouch_req, 1, __ATOMIC_RELEASE); }

// A097: outer FN_ITEM_NEXT / FN_SLOTMAP resolve the manager through a global triple-deref. The literal pool
// words at 0x488138 / 0x48816c hold these; the chain is either absolute (pool word -> global pointer) or
// PC-relative (pc + pool word). Both variants are read and dumped so the real manager slot can be identified.
#define LIT_NEXT       0x015b2700u
#define LIT_SLOTMAP    0x015b26c4u
#define PC_NEXT        0x00488128u
#define PC_SLOTMAP     0x00488164u
static volatile int g_mgr_req;
void movelog_mgrdump(void) { __atomic_store_n(&g_mgr_req, 1, __ATOMIC_RELEASE); }

static volatile int g_scan_req;
static uint16_t g_scan_cnt, g_scan_code;  // pairscan: heap entries whose count == g_scan_cnt (and code == g_scan_code if >0)
void movelog_pairscan(uint32_t cnt, uint32_t code) {
    g_scan_cnt = (uint16_t)cnt, g_scan_code = (uint16_t)code;
    __atomic_store_n(&g_scan_req, 1, __ATOMIC_RELEASE);
}

// pairdump: same heap match as pairscan, but every hit is dumped to its own small file in the SAME game-thread
// pass (no delayed memsave, which lands on reused/free heap memory). Index goes to pairdump.idx, not the flooded log.
static volatile int g_dump_req;
static uint16_t g_dump_cnt, g_dump_code;
static uint32_t g_dump_bytes;
void movelog_pairdump(uint32_t cnt, uint32_t code, uint32_t bytes) {
    g_dump_cnt = (uint16_t)cnt, g_dump_code = (uint16_t)code;
    g_dump_bytes = bytes ? bytes : 0x40u;
    __atomic_store_n(&g_dump_req, 1, __ATOMIC_RELEASE);
}

// MHGU_QUIET_SCAN=1: suppress the passive lookup/core/scan spam so sparse probe lines are not flushed out of the log.
static int quiet_scan(void) {
    static int q = -1;
    if (q < 0) { const char *e = getenv("MHGU_QUIET_SCAN"); q = e && (*e == '1'); }
    return q;
}

static volatile int g_root_req;
static uint32_t g_root_lo, g_root_hi;  // rootscan: BFS from hunter/globals, report fields pointing into [lo,hi)
void movelog_rootscan(uint32_t lo, uint32_t hi) {
    g_root_lo = lo, g_root_hi = hi;
    __atomic_store_n(&g_root_req, 1, __ATOMIC_RELEASE);
}

// winscan: BFS hunter/gc/gch/sp 3 levels for the native 5-slot presentation cache. The visible window mirrors
// either the current pouch codes or the occupied slot k indices; an object holding >=3 of either in its halfword
// window is a hit and dumped to winscan_<i>.bin. Read-only. Baseline codes/k are read live from the manager.
static volatile int g_win_req;
void movelog_winscan(void) { __atomic_store_n(&g_win_req, 1, __ATOMIC_RELEASE); }

// icondump: on the selected-slot frame, walk pl -> +0x14 inner child -> +0x5c control array and BFS 2 levels,
// dumping every CODE-vtable small control candidate to icondump_<i>.bin for offline field/layout inspection.
// Read-only. Baseline selected slot/code are logged so the dump can be matched against the known anchor item.
static volatile int g_icon_req;
void movelog_icondump(void) { __atomic_store_n(&g_icon_req, 1, __ATOMIC_RELEASE); }

// vtgroup: heap-wide vtable grouping. Every heap word whose vtable points into the CODE segment is bucketed by
// vtable; groups with a small member count (3..24) are candidate repeated GUI control objects (the 5 visible
// slots each hold an icon control + its _a/_b variants, ~15 objects of a couple of classes). First object of
// each such group is dumped to vtgroup_<i>.bin for offline field/rect inspection. Read-only.
static volatile int g_vtg_req;
void movelog_vtgroup(void) { __atomic_store_n(&g_vtg_req, 1, __ATOMIC_RELEASE); }

// Try the likely arg layouts against the getter; log all outputs so the matching one shows up against the known
// pouch (selected: 千里眼之药 id52 x3). Read-only query: it only writes the two caller-provided u16 outputs.
// Passive decode of a slot entry: dump its u16 words so the live count/id offsets can be read off the real entry.
static void dump_entry(uint32_t e, const char *tag) {
    if (!poke_sane(e)) return;
    LOG("[%s] entry@%08x  w0=%04x w2=%04x w4=%08x w8=%04x wa=%04x wc=%04x we=%04x\n", tag, e,
        LD16(e), LD16(e + 2), LD32(e + 4), LD16(e + 8), LD16(e + 0xa), LD16(e + 0xc), LD16(e + 0xe));
}

// Wide dump: all 16 halfwords of a 32-byte entry, so the live id/count offsets can be read off a real entry.
static void dump_entry_wide(uint32_t e, const char *tag) {
    if (!poke_sane(e)) return;
    LOG("[%s] wide @%08x vt=%08x", tag, e, LD32(e));
    for (int k = 0; k < 16; k++) LOG(" %04x", LD16(e + 2 * k));
    LOG("\n");
}

// A082 corrected layout (real entry wide dump, live 千里眼): code u16 at +0x18, count u16 at +0x1a,
// third field u16 at +0x1c. Try every plausible entry stride; flag entries that look like a live consumable.
static const uint32_t P_STRIDES[6] = {4, 8, 0x10, 0x20, 0x28, 0x30};
static void scan_obj(uint32_t obj, const char *tag) {
    if (!poke_sane(obj)) { LOG("[scan] %s obj=%08x not sane\n", tag, obj); return; }
    for (int si = 0; si < 6; si++) {
        uint32_t st = P_STRIDES[si];
        int n = 0;
        for (int s = 0; s < 50; s++) {
            uint32_t e = obj + (uint32_t)s * st;
            if (!poke_sane(e)) break;
            uint16_t code = LD16(e + 0x18);
            int16_t cnt = (int16_t)LD16(e + 0x1a);
            uint16_t third = LD16(e + 0x1c);
            if (cnt >= 1 && cnt <= 99 && code >= 1 && code <= 600) {
                LOG("[scan] %s stride=%02x slot=%2d @%08x code=%3d cnt=%d third=%d\n", tag, st, s, e, code, cnt, third);
                n++;
            }
        }
        if (n) LOG("[scan] %s stride=%02x -> %d plausible\n", tag, st, n);
    }
}

// Flat halfword grid dump over 0x100 bytes so the real entry stride and field offsets can be read off runtime
// memory (this segment reads zero offline, only runtime LD16 works).
static void grid_dump(uint32_t base, const char *tag) {
    if (!poke_sane(base)) { LOG("[grid] %s base=%08x not sane\n", tag, base); return; }
    LOG("[grid] %s base=%08x\n", tag, base);
    for (int row = 0; row < 16; row++) {
        uint32_t a = base + (uint32_t)row * 16u;
        if (!poke_sane(a)) break;
        int any = 0;
        char line[256]; int lp = 0;
        for (int k = 0; k < 8; k++) {
            uint16_t w = LD16(a + 2 * k);
            if (w) any = 1;
            lp += snprintf(line + lp, sizeof(line) - lp, " %04x", w);
        }
        if (any) LOG("[grid]   +%03x:%s\n", row * 16, line);
    }
}

// Enumerate a possible pointer table: word i may be either an inline entry or a pointer to an entry object.
static void table_dump(uint32_t mgr, const char *tag) {
    if (!poke_sane(mgr)) return;
    for (int i = 0; i < 12; i++) {
        uint32_t slot = LD32(mgr + (uint32_t)i * 4u);
        LOG("[tbl] %s i=%2d @%08x word=%08x\n", tag, i, mgr + (uint32_t)i * 4u, slot);
        if (poke_sane(slot) && slot > 0x10000u && slot < 0xF0000000u) {
            dump_entry_wide(slot, "tbl.ptr");
        }
    }
}

// FN_NEXT_CORE passive: log every real navigation call (obj/slot/dir change), decode the returned entry.
static void next_core(Cpu *c) {
    uint32_t obj = c->r[0], slot = c->r[1] & 0xffff, dir = c->r[2] & 0xffff;
    g_pouch_obj = obj;
    fnhook_call_original(c, FN_NEXT_CORE);
    int32_t idx = (int32_t)c->r[0];
    static uint32_t last_obj = ~0u, last_slot = ~0u, last_dir = ~0u;
    if (obj != last_obj || slot != last_slot || dir != last_dir) {
        last_obj = obj; last_slot = slot; last_dir = dir;
        if (!quiet_scan()) {
            LOG("[core] obj=%08x slot=%u dir=%u ret=%d\n", obj, slot, dir, idx);
            if (poke_sane(obj)) {
                uint32_t es = obj + slot * 4u;
                dump_entry_wide(es, "core.slot");
                if (idx >= 0) dump_entry_wide(obj + (uint32_t)idx * 4u, "core.idx");
                scan_obj(obj, "core");
            }
        }
    }
}

// FN_LOOKUP passive: log every real call (manager/slot change), decode returned entry index -> entry.
static void lookup_hook(Cpu *c) {
    uint32_t mgr = c->r[0], slot = c->r[1] & 0xffff;
    g_lookup_obj = mgr;  // last object passed to FN_LOOKUP (may be the UI mirror)
    uint32_t vt = poke_sane(mgr) ? LD32(mgr) : 0;
    if (vt == MGR_VT) g_lookup_real = mgr;  // keep only the real inventory manager
    fnhook_call_original(c, FN_LOOKUP);
    int32_t idx = (int32_t)c->r[0];
    static uint32_t last_mgr = ~0u, last_slot = ~0u;
    if (mgr != last_mgr || slot != last_slot) {
        last_mgr = mgr; last_slot = slot;
        if (!quiet_scan()) {
            LOG("[lookup] mgr=%08x vt=%08x slot=%u ret=%d%s\n", mgr, vt, slot, idx,
                vt == MGR_VT ? " (REAL)" : "");
            if (poke_sane(mgr)) {
                if (idx >= 0) dump_entry_wide(mgr + (uint32_t)idx * 4u, "lookup.idx");
                scan_obj(mgr, "lookup");
            }
        }
    }
}

// Passive trace of the game's own FN_POUCH_GETTER calls. GT2 record: magic "GT2" | pre[7] (r0,r1,r2,r3,sp,
// stk0,stk4) | post[4] (r0..r3) | w[5]: bufA(pre r2) word, bufB(pre r3) word, entry(post r1) vt, entry+0x18,
// entry+0x1c. Reading the output buffers / returned object after the original runs shows where id/cnt actually
// land. Dedupes identical (r0,r1); caps at 128 distinct traces.
static void getter_trace(Cpu *c) {
    uint32_t sp = c->r[13];
    uint32_t pre[7] = { c->r[0], c->r[1], c->r[2], c->r[3], sp,
                        rd_sane(sp) ? LD32(sp) : 0u,
                        rd_sane(sp + 4u) ? LD32(sp + 4u) : 0u };
    fnhook_call_original(c, FN_POUCH_GETTER);
    uint32_t post[4] = { c->r[0], c->r[1], c->r[2], c->r[3] };
    uint32_t bufA = pre[2], bufB = pre[3], ent = post[1];
    uint32_t w[5] = {
        rd_sane(bufA) ? LD32(bufA) : 0u,
        rd_sane(bufB) ? LD32(bufB) : 0u,
        rd_sane(ent) ? LD32(ent) : 0u,
        rd_sane(ent) ? LD32(ent + 0x18u) : 0u,
        rd_sane(ent) ? LD32(ent + 0x1cu) : 0u,
    };
    static uint32_t lo = ~0u, l1 = ~0u;
    if (pre[0] == lo && pre[1] == l1) return;
    if (g_trace_n >= 128) return;
    lo = pre[0]; l1 = pre[1];
    if (!g_trace) g_trace = fopen("getter_trace.bin", "ab");
    if (g_trace) {
        fwrite("GT2", 1, 3, g_trace);
        fwrite(pre, 4, 7, g_trace);
        fwrite(post, 4, 4, g_trace);
        fwrite(w, 4, 5, g_trace);
        fflush(g_trace);
        g_trace_n++;
    }
}

// Passive trace of the outer bar-navigation FN_ITEM_NEXT 0x4880fc. The handler calls it as (player, slot, dir); the
// real pouch occupancy array it consults hangs off the player/wrapper in r0. NT2 record: magic "NT2" | pre[4]
// (r0..r3) | post[4] (r0..r3) | w[3] (pre r0 vt, post r0 vt, post r1). Dedupes identical (r0,r1); caps 128.
static void item_next_hook(Cpu *c) {
    uint32_t pre[4] = { c->r[0], c->r[1], c->r[2], c->r[3] };
    fnhook_call_original(c, FN_ITEM_NEXT);
    uint32_t post[4] = { c->r[0], c->r[1], c->r[2], c->r[3] };
    g_next_obj = pre[0];
    g_next_ret = post[0];
    uint32_t w[3] = {
        rd_sane(pre[0]) ? LD32(pre[0]) : 0u,
        rd_sane(post[0]) ? LD32(post[0]) : 0u,
        rd_sane(post[1]) ? LD32(post[1]) : 0u,
    };
    static uint32_t lo = ~0u, l1 = ~0u;
    if (pre[0] == lo && pre[1] == l1) return;
    if (g_next_n >= 128) return;
    lo = pre[0]; l1 = pre[1];
    if (!g_next_trace) g_next_trace = fopen("next_trace.bin", "ab");
    if (g_next_trace) {
        fwrite("NT2", 1, 3, g_next_trace);
        fwrite(pre, 4, 4, g_next_trace);
        fwrite(post, 4, 4, g_next_trace);
        fwrite(w, 4, 3, g_next_trace);
        fflush(g_next_trace);
        g_next_n++;
    }
}

static uint32_t probe_call(Cpu *c, uint32_t fn, uint32_t r0, uint32_t r1, uint32_t r2) {
    uint32_t saved[16];
    for (int i = 0; i < 16; i++) saved[i] = c->r[i];
    c->r[0] = r0, c->r[1] = r1, c->r[2] = r2;
    guest_call(c, fn);
    uint32_t v = c->r[0];
    for (int i = 0; i < 16; i++) c->r[i] = saved[i];
    return v;
}

static bool heap_sane(uint32_t a) { return a >= HEAP_LO && a < HEAP_HI && !(a & 3); }

// One-shot heap paired scan: live consumable has count == want_cnt. New-model pair (code +0x18, count +0x1a),
// old-model wrapper (count +0, vtable +4), grouped so the real cluster shows. want_code>0 filters the new-model
// code halfword too (route-C reader anchor: locate the live consumable object for a known item).
static void heap_pair_scan(uint32_t want_cnt, uint32_t want_code) {
    int found = 0;
    LOG("[pair] heap scan want_cnt=%u want_code=%u (new model code+18/cnt+1a):\n", want_cnt, want_code);
    for (uint32_t a = HEAP_LO; a < HEAP_HI; a += 4) {
        if (!heap_sane(a)) continue;
        uint16_t c = LD16(a + 0x1a);
        if (c != want_cnt) continue;
        uint16_t id = LD16(a + 0x18);
        if (!(id >= 1 && id <= 600)) continue;
        if (want_code && id != want_code) continue;
        LOG("[pair] @%08x code=%3d cnt=%d third=%04x vt=%08x\n", a, id, c, LD16(a + 0x1c), LD32(a + 4));
        if (++found >= 40) break;
    }
    LOG("[pair] new-model found=%d\n", found);
    found = 0;
    LOG("[pair] old model cnt+0/vt+4:\n");
    for (uint32_t a = HEAP_LO; a < HEAP_HI; a += 4) {
        if (!heap_sane(a)) continue;
        uint16_t c = LD16(a);
        if (c != want_cnt) continue;
        uint32_t vt = LD32(a + 4);
        if (!(vt >= CODE_LO && vt < CODE_HI && !(vt & 3))) continue;
        LOG("[pair] @%08x cnt=%d vt=%08x +8=%04x +a=%04x +c=%04x +e=%04x\n", a, c, vt,
            LD16(a + 8), LD16(a + 0xa), LD16(a + 0xc), LD16(a + 0xe));
        if (++found >= 40) break;
    }
    LOG("[pair] old-model found=%d\n", found);
}

// Same heap match as heap_pair_scan, but each hit is written to its own small file in THIS pass (delayed memsave
// lands on reused/free heap). Index goes to pairdump.idx (separate from the flooded log.txt).
static void heap_pair_dump(uint32_t want_cnt, uint32_t want_code, uint32_t nbytes) {
    if (nbytes == 0 || nbytes > 0x200u) nbytes = 0x40u;
    int idx = 0;
    FILE *ix = fopen("pairdump.idx", "a");
    LOG("[pairdump] scan cnt=%u code=%u bytes=%x\n", want_cnt, want_code, nbytes);
    // new model: code +0x18, count +0x1a, third +0x1c
    for (uint32_t a = HEAP_LO; a < HEAP_HI && idx < 64; a += 4) {
        if (!heap_sane(a)) continue;
        uint16_t c = LD16(a + 0x1a);
        if (c != want_cnt) continue;
        uint16_t id = LD16(a + 0x18);
        if (!(id >= 1 && id <= 600)) continue;
        if (want_code && id != want_code) continue;
        uint32_t vt = LD32(a + 4);
        int real = vt >= CODE_LO && vt < CODE_HI && !(vt & 3);
        char fn[32]; snprintf(fn, sizeof fn, "pairdump_%03d.bin", idx);
        FILE *o = fopen(fn, "wb");
        if (o) { fwrite(G2H(a), 1, nbytes, o); fclose(o); }
        if (ix) fprintf(ix, "%d new @%08x code=%d cnt=%d third=%04x vt=%08x real=%d file=%s\n",
                        idx, a, id, c, LD16(a + 0x1c), vt, real, fn);
        LOG("[pairdump] %d new @%08x code=%d cnt=%d third=%04x vt=%08x real=%d -> %s\n",
            idx, a, id, c, LD16(a + 0x1c), vt, real, fn);
        idx++;
    }
    // old model: count +0, vtable +4 in MAIN range
    for (uint32_t a = HEAP_LO; a < HEAP_HI && idx < 64; a += 4) {
        if (!heap_sane(a)) continue;
        uint16_t c = LD16(a);
        if (c != want_cnt) continue;
        uint32_t vt = LD32(a + 4);
        if (!(vt >= CODE_LO && vt < CODE_HI && !(vt & 3))) continue;
        char fn[32]; snprintf(fn, sizeof fn, "pairdump_%03d.bin", idx);
        FILE *o = fopen(fn, "wb");
        if (o) { fwrite(G2H(a), 1, nbytes, o); fclose(o); }
        if (ix) fprintf(ix, "%d old @%08x cnt=%d vt=%08x real=1 file=%s\n", idx, a, c, vt, fn);
        LOG("[pairdump] %d old @%08x cnt=%d vt=%08x -> %s\n", idx, a, c, vt, fn);
        idx++;
    }
    if (ix) fclose(ix);
    LOG("[pairdump] dumped=%d\n", idx);
}

// BFS from a root, up to 3 levels, logging every object whose vtable is the pouch-manager class. The live pouch
// manager is not a direct field of the hunter (hunter 32k has no pointer to it); it hangs off a control/UI object.
#define MGR_Q 1024
static void mgr_bfs(uint32_t root) {
    uint32_t q[MGR_Q], seen[MGR_Q];
    int qn = 0, sn = 0;
    if (root >= 0x08000000u && root < 0xF0000000u && !(root & 3)) q[qn++] = root;
    for (int depth = 0; depth < 3 && qn > 0; depth++) {
        int n = qn; qn = 0;
        for (int i = 0; i < n; i++) {
            uint32_t p = q[i];
            uint32_t vt = LD32(p);
            if (vt == MGR_VT) {
                LOG("[mgr] @%08x depth=%d prev=%08x next=%08x +1c=%08x\n", p, depth,
                    LD32(p + 0x14), LD32(p + 0x18), LD32(p + 0x1c));
            }
            for (int off = 0; off < 0x300 && sn < MGR_Q; off += 4) {
                uint32_t ch = LD32(p + off);
                if (!heap_sane(ch)) continue;
                int dup = 0;
                for (int k = 0; k < sn; k++) if (seen[k] == ch) { dup = 1; break; }
                if (dup) continue;
                seen[sn++] = ch;
                if (qn < MGR_Q) q[qn++] = ch;
            }
        }
    }
}

// Reverse-pointer BFS: from hunter / gamecontrol / splayer, report every heap field whose value lands in [tlo,thi).
// Used to find the object that holds the active consumable array base (pairscan located a record inside it).
static void root_bfs(uint32_t tlo, uint32_t thi) {
    uint32_t q[MGR_Q], seen[MGR_Q];
    int qn = 0, sn = 0;
    uint32_t h = resolve_hunter();
    uint32_t gc = LD32(G_GAMECONTROL), gch = LD32(gc + 0x54), sp = LD32(G_SPLAYER);
    LOG("[root] BFS target [%08x,%08x) hunter=%08x gc=%08x gch=%08x sp=%08x\n", tlo, thi, h, gc, gch, sp);
    uint32_t roots[4] = {h, gc, gch, sp};
    for (int i = 0; i < 4; i++) if (heap_sane(roots[i])) q[qn++] = roots[i];
    for (int depth = 0; depth < 3 && qn > 0; depth++) {
        int n = qn; qn = 0;
        for (int i = 0; i < n; i++) {
            uint32_t p = q[i];
            for (int off = 0; off < 0x300 && sn < MGR_Q; off += 4) {
                uint32_t ch = LD32(p + off);
                if (tlo <= ch && ch < thi) {
                    LOG("[root] @%08x +%03x -> %08x depth=%d\n", p, off, ch, depth);
                    continue;
                }
                if (!heap_sane(ch)) continue;
                int dup = 0;
                for (int k = 0; k < sn; k++) if (seen[k] == ch) { dup = 1; break; }
                if (dup) continue;
                seen[sn++] = ch;
                if (qn < MGR_Q) q[qn++] = ch;
            }
        }
    }
}

static void winscan(void) {
    uint32_t mgr = g_lookup_obj ? g_lookup_obj : g_pouch_obj;
    uint16_t wcode[POUCH_SLOTS]; int nc = 0;
    uint16_t whas[POUCH_SLOTS];
    for (int k = 0; k < POUCH_SLOTS; k++) whas[k] = 0;
    if (poke_sane(mgr)) {
        for (int k = 0; k < POUCH_SLOTS; k++) {
            uint32_t e = mgr + (uint32_t)k * 4u;
            if (!rd_sane(e)) break;
            uint16_t code = LD16(e + 0x1a), cnt = LD16(e + 0x1c);
            if (cnt >= 1 && code >= 1 && code <= 600 && nc < POUCH_SLOTS) {
                wcode[nc++] = code; whas[k] = 1;
            }
        }
    }
    LOG("[win] mgr=%08x selected=%u codes=%d\n", mgr, LD16(resolve_hunter() + PL_ITEM_SLOT), nc);

    uint32_t h = resolve_hunter();
    uint32_t gc = LD32(G_GAMECONTROL), sp = LD32(G_SPLAYER);
    uint32_t gch = poke_sane(gc) ? LD32(gc + 0x54) : 0;
    uint32_t roots[4] = { h, gc, gch, sp };
    uint32_t q[MGR_Q], seen[MGR_Q]; int qn = 0, sn = 0;
    for (int i = 0; i < 4; i++) if (heap_sane(roots[i])) { seen[sn++] = roots[i]; q[qn++] = roots[i]; }

    int hits = 0;
    for (int depth = 0; depth < 3 && qn > 0; depth++) {
        int n = qn; qn = 0;
        for (int i = 0; i < n; i++) {
            uint32_t p = q[i];
            if (p != mgr) {  // skip the manager entry table itself (it holds every code)
                int cc = 0, kk = 0;
                for (int off = 0; off < 0x300; off += 2) {
                    uint16_t v = rd_sane(p + off) ? LD16(p + off) : 0;
                    for (int t = 0; t < nc; t++) if (v == wcode[t]) { cc++; break; }
                    if (v < POUCH_SLOTS && whas[v]) kk++;
                }
                if (cc >= 3 || kk >= 3) {
                    hits++;
                    LOG("[win] HIT @%08x depth=%d vt=%08x codehits=%d khits=%d\n", p, depth, LD32(p), cc, kk);
                    for (int row = 0; row < 16; row++) {
                        uint32_t a = p + (uint32_t)row * 16u;
                        char line[256]; int lp = 0; int any = 0;
                        for (int k = 0; k < 8; k++) {
                            uint16_t w = LD16(a + 2 * k); if (w) any = 1;
                            lp += snprintf(line + lp, sizeof(line) - lp, " %04x", w);
                        }
                        if (any) LOG("[win]   +%03x:%s\n", row * 16, line);
                    }
                    char fn[64]; snprintf(fn, sizeof fn, "winscan_%d.bin", hits - 1);
                    FILE *o = fopen(fn, "wb");
                    if (o) {
                        uint32_t hdr[4] = { p, LD32(p), (uint32_t)cc, (uint32_t)kk };
                        fwrite("WIN!", 1, 4, o); fwrite(hdr, 4, 4, o);
                        fwrite(G2H(p), 1, 0x200, o); fclose(o);
                    }
                }
            }
            for (int off = 0; off < 0x300 && sn < MGR_Q; off += 4) {
                uint32_t ch = LD32(p + off);
                if (!heap_sane(ch)) continue;
                int dup = 0;
                for (int k = 0; k < sn; k++) if (seen[k] == ch) { dup = 1; break; }
                if (dup) continue;
                seen[sn++] = ch;
                if (qn < MGR_Q) q[qn++] = ch;
            }
        }
    }
    LOG("[win] done; %d object(s) hit\n", hits);
}

#define PL_CODE_CACHE 0x2520u
#define ICON_DUMP_BYTES 0x100u
#define ICON_MAX 384
#define ICON_EXTRA 128
#define ICON_EXTRA2 128
#define ICON_EXTRA3 128

static bool vt_code(uint32_t vt) { return vt >= CODE_LO && vt < CODE_HI && !(vt & 3); }

// A158 skeleton feature match (replaces the hardcoded +0x56==0x0106). The stable marker across both the
// 0104 outer variant and the 0106 inner skeleton is: +0x50=ffff, +0x52=ffff, +0x58=000f.
static bool icon_skeleton(uint32_t p) {
    if (!rd_sane(p)) return false;
    return LD16(p + 0x50) == 0xffffu && LD16(p + 0x52) == 0xffffu && LD16(p + 0x58) == 0x000fu;
}

// A157: classify the 0x100B window of a dumped resource/control object: list heap pointers,
// code/vtable pointers and nonzero plain integers separately, so the nvn texture handle /
// atlas index field can be located offline.
static void icon_log_fields(uint32_t p, const char *tag) {
    if (!rd_sane(p)) return;
    // A160 fix: 1024B buffers + room guard per field. snprintf returns the would-be length even when
    // truncated; without a guard the remaining size underflows past SSIZE_MAX and triggers FORTIFY abort.
    char lptr[1024], lcode[1024], lint[1024];
    int np = 0, nc = 0, ni = 0;
    for (int off = 0; off < (int)ICON_DUMP_BYTES; off += 4) {
        uint32_t v = LD32(p + off);
        if (v == 0) continue;
        if (heap_sane(v)) { if (np < 1024 - 24) np += snprintf(lptr + np, (size_t)(1024 - np), " +%03x:%08x", off, v); }
        else if (v >= CODE_LO && v < CODE_HI && !(v & 3)) { if (nc < 1024 - 24) nc += snprintf(lcode + nc, (size_t)(1024 - nc), " +%03x:%08x", off, v); }
        else if (v <= 0xffffu) { if (ni < 1024 - 24) ni += snprintf(lint + ni, (size_t)(1024 - ni), " +%03x:[h]%04x", off, v); }
        else { if (ni < 1024 - 24) ni += snprintf(lint + ni, (size_t)(1024 - ni), " +%03x:%08x", off, v); }
    }
    LOG("[icn2] %s heap%s\n", tag, lptr);
    LOG("[icn2] %s code%s\n", tag, lcode);
    LOG("[icn2] %s int%s\n", tag, lint);
}

static void icondump(uint32_t pl) {
    uint32_t h = resolve_hunter();
    // A058: prefer pl (the hook object that PL_ITEM_SLOT/CODE_CACHE were written to) as BFS root;
    // h kept alongside for comparison. Previously h overrode pl and h+0x2520 read 0 (different node).
    uint32_t root = (pl && poke_sane(pl)) ? pl : (h ? h : pl);
    uint16_t sel = poke_sane(root) ? LD16(root + PL_ITEM_SLOT) : 0;
    uint16_t code = poke_sane(root) ? LD16(root + PL_CODE_CACHE) : 0;
    uint16_t pl_code = (pl && poke_sane(pl)) ? LD16(pl + PL_CODE_CACHE) : 0xffffu;
    uint16_t h_code = (h && poke_sane(h)) ? LD16(h + PL_CODE_CACHE) : 0xffffu;
    LOG("[icn] pl=%08x h=%08x root=%08x sel=%u code_cache=%u (pl+2520=%u h+2520=%u)\n",
        pl, h, root, sel, code, pl_code, h_code);

    // historical path: wrapper pl -> +0x14 inner child -> +0x5c control array (not yet confirmed; dumped raw too)
    uint32_t child = poke_sane(root) ? LD32(root + 0x14) : 0;
    uint32_t arr = poke_sane(child) ? LD32(child + 0x5c) : 0;
    LOG("[icn] child+14=%08x vt=%08x  arr+5c=%08x\n", child, poke_sane(child) ? LD32(child) : 0, arr);

    uint32_t gc = LD32(G_GAMECONTROL), sp = LD32(G_SPLAYER);
    uint32_t gch = poke_sane(gc) ? LD32(gc + 0x54) : 0;
    uint32_t roots[7] = { root, h, child, arr, gc, gch, sp };

    uint32_t q[MGR_Q], seen[MGR_Q]; int qn = 0, sn = 0;
    for (int i = 0; i < 7; i++) if (heap_sane(roots[i])) { seen[sn++] = roots[i]; q[qn++] = roots[i]; }

    // icon-slot controls (bottle-icon skeleton: +0x56 u16 == 0x0106) carry resource/texture pointers at
    // +0x60/+0x64/+0x68/+0x6c; those targets are dumped unconditionally afterwards (no vtable filter).
    uint32_t extra[ICON_EXTRA]; int en = 0;

    int dumped = 0;
    for (int depth = 0; depth < 4 && qn > 0 && dumped < ICON_MAX; depth++) {
        int n = qn; qn = 0;
        for (int i = 0; i < n && dumped < ICON_MAX; i++) {
            uint32_t p = q[i];
            uint32_t vt = rd_sane(p) ? LD32(p) : 0;
            if (vt_code(vt)) {
                char fn[64]; snprintf(fn, sizeof fn, "icondump_%d.bin", dumped);
                FILE *o = fopen(fn, "wb");
                if (o) {
                    uint32_t hdr[4] = { p, vt, (uint32_t)depth, (uint32_t)code };
                    fwrite("ICND", 1, 4, o); fwrite(hdr, 4, 4, o);
                    fwrite(G2H(p), 1, ICON_DUMP_BYTES, o); fclose(o);
                }
                LOG("[icn] @%08x depth=%d vt=%08x +54=%u +56=%04x +58=%04x +5a=%04x -> %s\n",
                    p, depth, vt, LD16(p + 0x54), LD16(p + 0x56), LD16(p + 0x58), LD16(p + 0x5a), fn);
                char line[256]; int lp = 0;
                for (int k = 0; k < 16; k++) lp += snprintf(line + lp, sizeof line - lp, " %04x", LD16(p + 2 * k));
                LOG("[icn]   +000:%s\n", line);
                dumped++;
                // A159 fix: resource/handle children are collected for EVERY vt_code control, not only
                // when icon_skeleton() matches. The A054 run showed only one skeleton feeding extra;
                // the paired sub-resource pointers (+0b0/+0b4/+0b8/+0bc/+0f0/+0f4) were missed.
                int sk = icon_skeleton(p);
                if (sk) LOG("[icn]   SKEL @%08x +54=%u +56=%04x -> en=%d\n", p, LD16(p + 0x54), LD16(p + 0x56), en);
                {
                    static const uint32_t res_off[] = {0x60,0x64,0x68,0x6c,0xb0,0xb4,0xb8,0xbc,0xd0,0xd4,0xd8,0xdc,0xf0,0xf4,0xf8,0xfc};
                    for (int k2 = 0; k2 < (int)(sizeof res_off / sizeof res_off[0]); k2++) {
                        uint32_t ch = LD32(p + res_off[k2]);
                        if (!heap_sane(ch)) continue;
                        int dup = 0;
                        for (int k = 0; k < en; k++) if (extra[k] == ch) { dup = 1; break; }
                        if (!dup && en < ICON_EXTRA) extra[en++] = ch;
                    }
                    // sweep the whole 0x300 window for heap pointers to the inline slot-array body
                    // and its per-slot sub-resource pointers. Heap-range filter only: wide rd_sane lets
                    // floats (1.0f=3f800000) and code/vtable noise in as fake pointers (seen A160 crash).
                    for (int off = 0; off < 0x300; off += 4) {
                        uint32_t ch = LD32(p + off);
                        if (!heap_sane(ch)) continue;
                        int dup = 0;
                        for (int k = 0; k < en; k++) if (extra[k] == ch) { dup = 1; break; }
                        if (!dup && en < ICON_EXTRA) extra[en++] = ch;
                    }
                }
            }
            for (int off = 0; off < 0x400 && sn < MGR_Q; off += 4) {
                uint32_t ch = LD32(p + off);
                if (!heap_sane(ch)) continue;
                int dup = 0;
                for (int k = 0; k < sn; k++) if (seen[k] == ch) { dup = 1; break; }
                if (dup) continue;
                seen[sn++] = ch;
                if (qn < MGR_Q) q[qn++] = ch;
            }
        }
    }

    // unconditional raw dump of the icon-control resource children (texture handle / icon-info objects).
    // A158 fix: this stage has its own quota; it must NOT be gated on the main BFS dumped<ICON_MAX,
    // otherwise a full main pass leaves the resource/handle children undumped (seen A053: EXTRA/ARR empty).
    uint32_t extra2[ICON_EXTRA2]; int en2 = 0;
    // A057: third-level low-heap resource children (handle / tex-set objects behind the extra2 objects).
    uint32_t extra3[ICON_EXTRA3]; int en3 = 0;
    for (int i = 0; i < en; i++) {
        uint32_t p = extra[i];
        uint32_t vt = rd_sane(p) ? LD32(p) : 0;
        char fn[64]; snprintf(fn, sizeof fn, "icondump_%d.bin", dumped);
        FILE *o = fopen(fn, "wb");
        if (o) {
            uint32_t hdr[4] = { p, vt, 99u, (uint32_t)code };
            fwrite("ICND", 1, 4, o); fwrite(hdr, 4, 4, o);
            fwrite(G2H(p), 1, ICON_DUMP_BYTES, o); fclose(o);
        }
        // A158: also dump a 0x400B window for the inline slot-array body (stride ~0x110, several slots),
        // so per-slot sub-resource pointers are available offline even if they sit past the 0x100 window.
        if (rd_sane(p)) {
            char afn[64]; snprintf(afn, sizeof afn, "icnarr_%d.bin", i);
            FILE *a = fopen(afn, "wb");
            if (a) {
                uint32_t ahdr[4] = { p, vt, 97u, (uint32_t)code };
                fwrite("ICND", 1, 4, a); fwrite(ahdr, 4, 4, a);
                fwrite(G2H(p), 1, 0x400u, a); fclose(a);
            }
            LOG("[icn] ARR  @%08x vt=%08x -> %s (0x400B)\n", p, vt, afn);
        }
        LOG("[icn] EXTRA @%08x vt=%08x -> %s\n", p, vt, fn);
        icon_log_fields(p, "EXTRA");
        // second-level drill: collect child pointers held by this resource object (handle / tex-set objects).
        // A159: widen sweep to 0x300 so paired sub-resource pointers past 0x100 are captured.
        for (int off = 0; off < 0x300; off += 4) {
            uint32_t ch = LD32(p + off);
            if (!heap_sane(ch)) continue;
            int dup = 0;
            for (int k = 0; k < en; k++) if (extra[k] == ch) { dup = 1; break; }
            if (!dup) for (int k = 0; k < en2; k++) if (extra2[k] == ch) { dup = 1; break; }
            if (!dup && en2 < ICON_EXTRA2) extra2[en2++] = ch;
        }
        dumped++;
    }

    // second-level resource children: unconditional raw dump (hdr depth=98), no vtable filter, own quota.
    for (int i = 0; i < en2; i++) {
        uint32_t p = extra2[i];
        uint32_t vt = rd_sane(p) ? LD32(p) : 0;
        char fn[64]; snprintf(fn, sizeof fn, "icondump_%d.bin", dumped);
        FILE *o = fopen(fn, "wb");
        if (o) {
            uint32_t hdr[4] = { p, vt, 98u, (uint32_t)code };
            fwrite("ICND", 1, 4, o); fwrite(hdr, 4, 4, o);
            fwrite(G2H(p), 1, ICON_DUMP_BYTES, o); fclose(o);
        }
        LOG("[icn] EXTRA2 @%08x vt=%08x -> %s\n", p, vt, fn);
        icon_log_fields(p, "EXTRA2");
        // A057: collect third-level children held by this extra2 resource (the low-heap slot-part /
        // handle objects that the A161 BFS window missed), for an unconditional raw dump below.
        for (int off = 0; off < 0x300; off += 4) {
            uint32_t ch = LD32(p + off);
            if (!heap_sane(ch)) continue;
            int dup = 0;
            for (int k = 0; k < en; k++) if (extra[k] == ch) { dup = 1; break; }
            if (!dup) for (int k = 0; k < en2; k++) if (extra2[k] == ch) { dup = 1; break; }
            if (!dup) for (int k = 0; k < en3; k++) if (extra3[k] == ch) { dup = 1; break; }
            if (!dup && en3 < ICON_EXTRA3) extra3[en3++] = ch;
        }
        dumped++;
    }

    // Third-level resource children: unconditional raw dump (hdr depth=96), no vtable filter, own quota.
    for (int i = 0; i < en3; i++) {
        uint32_t p = extra3[i];
        uint32_t vt = rd_sane(p) ? LD32(p) : 0;
        char fn[64]; snprintf(fn, sizeof fn, "icondump_%d.bin", dumped);
        FILE *o = fopen(fn, "wb");
        if (o) {
            uint32_t hdr[4] = { p, vt, 96u, (uint32_t)code };
            fwrite("ICND", 1, 4, o); fwrite(hdr, 4, 4, o);
            fwrite(G2H(p), 1, ICON_DUMP_BYTES, o); fclose(o);
        }
        LOG("[icn] EXTRA3 @%08x vt=%08x -> %s\n", p, vt, fn);
        icon_log_fields(p, "EXTRA3");
        dumped++;
    }
    LOG("[icn] done; %d candidate control(s) dumped\n", dumped);
}

#define VTG_MAX 256
static void vtgroup_scan(void) {
    static uint32_t vtg_vt[VTG_MAX], vtg_first[VTG_MAX]; static int vtg_cnt[VTG_MAX], vtg_n = 0;
    for (int i = 0; i < VTG_MAX; i++) { vtg_vt[i] = 0; vtg_first[i] = 0; vtg_cnt[i] = 0; }
    vtg_n = 0;
    for (uint32_t a = HEAP_LO; a < HEAP_HI; a += 4) {
        if (!heap_sane(a)) continue;
        uint32_t v = LD32(a);
        if (v < CODE_LO || v >= CODE_HI || (v & 3)) continue;
        int g = -1;
        for (int i = 0; i < vtg_n; i++) if (vtg_vt[i] == v) { g = i; break; }
        if (g < 0) { if (vtg_n >= VTG_MAX) continue; g = vtg_n++; vtg_vt[g] = v; vtg_first[g] = a; vtg_cnt[g] = 0; }
        vtg_cnt[g]++;
    }
    // simple insertion sort, count desc
    for (int i = 1; i < vtg_n; i++) {
        uint32_t kv = vtg_vt[i], kf = vtg_first[i]; int kc = vtg_cnt[i], j = i - 1;
        while (j >= 0 && vtg_cnt[j] < kc) {
            vtg_vt[j + 1] = vtg_vt[j]; vtg_first[j + 1] = vtg_first[j]; vtg_cnt[j + 1] = vtg_cnt[j]; j--;
        }
        vtg_vt[j + 1] = kv; vtg_first[j + 1] = kf; vtg_cnt[j + 1] = kc;
    }
    int dumps = 0;
    for (int i = 0; i < vtg_n; i++) {
        LOG("[vtg] vt=%08x count=%3d first=%08x\n", vtg_vt[i], vtg_cnt[i], vtg_first[i]);
        if (vtg_cnt[i] >= 2 && vtg_cnt[i] <= 24 && dumps < 120) {
            char fn[64]; snprintf(fn, sizeof fn, "vtgroup_%d.bin", dumps++);
            FILE *o = fopen(fn, "wb");
            if (o) {
                uint32_t hdr[4] = { vtg_first[i], vtg_vt[i], (uint32_t)vtg_cnt[i], 0 };
                fwrite("VTG!", 1, 4, o); fwrite(hdr, 4, 4, o);
                fwrite(G2H(vtg_first[i]), 1, 0x100, o); fclose(o);
            }
        }
    }
    LOG("[vtg] done; %d vtable group(s), %d dumped\n", vtg_n, dumps);
}

// Polled every frame from hudbar_frame (the unconditional FN_ITEM_BAR hook), so the scan runs even when
// MHGU_LOG_MOVES=0 leaves the movelog pl_input hook unregistered.
void movelog_vtgroup_poll(void) {
    if (__atomic_load_n(&g_vtg_req, __ATOMIC_ACQUIRE)) {
        g_vtg_req = 0;
        vtgroup_scan();
    }
}

// Per-frame poll driven off hudbar_frame (unconditional FN_ITEM_BAR hook); the pl_input hook may not fire
// in town free-look, so the icon-control dump request is consumed here, not in the pl_input poll.
void movelog_icondump_poll(uint32_t pl) {
    if (__atomic_load_n(&g_icon_req, __ATOMIC_ACQUIRE)) {
        g_icon_req = 0;
        icondump(pl);
    }
}

static void pouch_probe(Cpu *c, uint32_t pl) {
    uint32_t h = resolve_hunter();
    uint32_t root = h ? h : pl;
    LOG("[pouch] hook pl=%08x vt=%08x resolved hunter=%08x (use %08x)\n", pl, LD32(pl), h, root);
    if (!g_oid) { g_oid = hle_alloc(16); g_ocnt = g_oid + 8; }
    if (!g_oid) { LOG("[pouch] hle_alloc failed\n"); return; }
    uint16_t pairs[POUCH_SLOTS][6];  // abi0 id,cnt | abi1 id,cnt | abi2 id,cnt, for the PDMP bin
    for (int k = 0; k < POUCH_SLOTS; k++) {
        uint32_t slot = POUCH_SLOT0 + (uint32_t)k;
        uint32_t saved[16];
        for (int i = 0; i < 16; i++) saved[i] = c->r[i];
        // abi 0: r0=hunter, r1=slot, r2=out_id, r3=out_count
        c->r[0] = root, c->r[1] = slot, c->r[2] = g_oid, c->r[3] = g_ocnt;
        guest_call(c, FN_POUCH_GETTER);
        uint32_t a0 = LD16(g_oid), b0 = LD16(g_ocnt);
        for (int i = 0; i < 16; i++) c->r[i] = saved[i];
        // abi 1: r0=hunter, r1=out_id, r2=out_count, r3=0, slot on the first outgoing stack word
        uint32_t sp = c->r[13], nsp = (sp - 16) & ~7u;
        c->r[13] = nsp, ST32(nsp, slot);
        c->r[0] = root, c->r[1] = g_oid, c->r[2] = g_ocnt, c->r[3] = 0;
        guest_call(c, FN_POUCH_GETTER);
        uint32_t a1 = LD16(g_oid), b1 = LD16(g_ocnt);
        for (int i = 0; i < 16; i++) c->r[i] = saved[i];
        // abi 2: same, but slot on the second outgoing stack word ([sp+4]) — the getter's r5 = [sp+0x2c]
        nsp = (sp - 16) & ~7u;
        c->r[13] = nsp, ST32(nsp + 4, slot);
        c->r[0] = root, c->r[1] = g_oid, c->r[2] = g_ocnt, c->r[3] = 0;
        guest_call(c, FN_POUCH_GETTER);
        uint32_t a2 = LD16(g_oid), b2 = LD16(g_ocnt);
        for (int i = 0; i < 16; i++) c->r[i] = saved[i];
        pairs[k][0] = (uint16_t)a0; pairs[k][1] = (uint16_t)b0;
        pairs[k][2] = (uint16_t)a1; pairs[k][3] = (uint16_t)b1;
        pairs[k][4] = (uint16_t)a2; pairs[k][5] = (uint16_t)b2;
        LOG("[pouch] slot %2d abi0 id=%3d cnt=%3d | abi1 id=%3d cnt=%3d | abi2 id=%3d cnt=%3d\n", slot,
            a0 & 0xffff, b0 & 0xffff, a1 & 0xffff, b1 & 0xffff, a2 & 0xffff, b2 & 0xffff);
    }
    // slotmap: hunter slot -> internal entry index (pass0 root), captured for the PDMP bin.
    int16_t sm[49];
    for (int s = 0; s < 49; s++) sm[s] = -1;
    for (int s = 0; s < 49; s++) {
        int32_t idx = (int32_t)probe_call(c, FN_SLOTMAP, root, (uint32_t)s, 0);
        sm[s] = (int16_t)idx;
        if (idx >= 0) LOG("[pouch]   slot %2d -> index %d\n", s, idx);
    }
    // pass1 on the raw wrapper, log only.
    LOG("[pouch] slotmap pass1 who=%08x\n", pl);
    for (int s = 0; s < 49; s++) {
        int32_t idx = (int32_t)probe_call(c, FN_SLOTMAP, pl, (uint32_t)s, 0);
        if (idx >= 0) LOG("[pouch]   slot %2d -> index %d (wrap)\n", s, idx);
    }
    // Reachability fallback: write the getter slot pairs, slotmap indices and captured hook objects straight to a
    // bin (the LOG mirror is unreliable on-device). PDMP header: magic, root, pl, lookup_any, lookup_real,
    // core_obj (5 u32), sel u16, slots u16, 6*slots u16 pairs, 49 i16 slotmap indices, then 4 objects
    // (lookup_any, lookup_real, pouch, hunter_root), each addr u32 + len u16 + raw 0x200 bytes (len 0 = absent).
    {
        FILE *o = fopen("pouch_dump.bin", "wb");
        if (o) {
            uint32_t hdr[5] = { root, pl, g_lookup_obj, g_lookup_real, g_pouch_obj };
            uint16_t sel = LD16(root + PL_ITEM_SLOT), ns = POUCH_SLOTS;
            fwrite("PDMP", 1, 4, o);
            fwrite(hdr, 4, 5, o);
            fwrite(&sel, 2, 1, o);
            fwrite(&ns, 2, 1, o);
            for (int k = 0; k < POUCH_SLOTS; k++) fwrite(pairs[k], 2, 6, o);
            fwrite(sm, 2, 49, o);
            uint32_t objs[4] = { g_lookup_obj, g_lookup_real, g_pouch_obj, root };
            for (int t = 0; t < 4; t++) {
                uint32_t ob = objs[t];
                if (poke_sane(ob)) {
                    uint16_t len = 0x200;
                    fwrite(&ob, 4, 1, o); fwrite(&len, 2, 1, o);
                    fwrite(G2H(ob), 1, len, o);
                } else {
                    uint32_t zero32 = 0; uint16_t zero16 = 0;
                    fwrite(&zero32, 4, 1, o); fwrite(&zero16, 2, 1, o);
                }
            }
            fclose(o);
        }
    }
    // Multi-stride scan of the captured lookup manager object.
    uint32_t lo = g_lookup_obj;
    if (poke_sane(lo)) {
        LOG("[pouch] lookup obj=%08x multi-stride scan:\n", lo);
        scan_obj(lo, "pouch.lookup");
        grid_dump(lo, "lookup");
        table_dump(lo, "lookup");
    } else {
        LOG("[pouch] lookup obj not captured (obj=%08x)\n", lo);
    }
    // Multi-stride scan of the captured core object (code +0x18, count +0x1a, third +0x1c).
    uint32_t obj = g_pouch_obj;
    if (poke_sane(obj)) {
        LOG("[pouch] core obj=%08x selected=%u; multi-stride scan:\n", obj, LD16(root + PL_ITEM_SLOT));
        scan_obj(obj, "pouch.core");
        grid_dump(obj, "core");
        table_dump(obj, "core");
    } else {
        LOG("[pouch] core obj not captured yet (obj=%08x)\n", obj);
    }
    // Live heap paired scan against the known single-item count (千里眼之药 x3).
    heap_pair_scan(3, 0);
    // BFS the hunter and the game-control live object for the pouch-manager class (vtable 0196c620).
    LOG("[pouch] mgr BFS from hunter=%08x\n", root);
    mgr_bfs(root);
    uint32_t gc = LD32(G_GAMECONTROL);
    if (poke_sane(gc)) {
        uint32_t gcl = LD32(gc), gch = LD32(gc + 0x54);
        LOG("[pouch] mgr BFS gamecontrol=%08x vtable=%08x child+54=%08x\n", gc, gcl, gch);
        mgr_bfs(gc);       // BFS the control object itself (its fields hold the heap child)
        if (heap_sane(gch)) mgr_bfs(gch);
    }
    LOG("[pouch] done; selected +0x3298 = %u\n", LD16(root + PL_ITEM_SLOT));
}

// A097 dedicated manager dump. The outer bar-nav functions resolve the inventory manager via a global
// triple-deref; passive hooks may not fire (dispatch fast path), so this reads the global chain directly both
// ways the disassembly allows (absolute pool slot vs PC-relative), collects every sane candidate object, and
// writes mgr_dump.bin: header "MGRD" + 10 u32, then per candidate addr u32 / len u16 / raw 0x200 bytes,
// followed by 49 entries on stride 4 and stride 8 (code +0x18, count +0x1a, state +0x1c), 3 u16 each.
static void mgr_dump(Cpu *c, uint32_t pl) {
    (void)c;
    uint32_t h = resolve_hunter();
    uint32_t root = h ? h : pl;
    // absolute variant: the pool word names the global slot directly.
    uint32_t a1 = LIT_NEXT, a2 = LIT_SLOTMAP;
    uint32_t g1a = rd_sane(a1) ? LD32(a1) : 0, g2a = rd_sane(g1a) ? LD32(g1a) : 0, g3a = rd_sane(g2a) ? LD32(g2a) : 0;
    uint32_t g1b = rd_sane(a2) ? LD32(a2) : 0, g2b = rd_sane(g1b) ? LD32(g1b) : 0, g3b = rd_sane(g2b) ? LD32(g2b) : 0;
    // PC-relative variant: slot = (PC aligned) + pool word.
    uint32_t p1 = PC_NEXT + LIT_NEXT, p2 = PC_SLOTMAP + LIT_SLOTMAP;
    uint32_t h1a = rd_sane(p1) ? LD32(p1) : 0, h2a = rd_sane(h1a) ? LD32(h1a) : 0, h3a = rd_sane(h2a) ? LD32(h2a) : 0;
    uint32_t h1b = rd_sane(p2) ? LD32(p2) : 0, h2b = rd_sane(h1b) ? LD32(h1b) : 0, h3b = rd_sane(h2b) ? LD32(h2b) : 0;
    LOG("[mgr] next   abs %08x->%08x->%08x->%08x | pc-rel %08x->%08x->%08x->%08x\n",
        a1, g1a, g2a, g3a, p1, h1a, h2a, h3a);
    LOG("[mgr] slotmap abs %08x->%08x->%08x->%08x | pc-rel %08x->%08x->%08x->%08x\n",
        a2, g1b, g2b, g3b, p2, h1b, h2b, h3b);

    uint32_t cand[10]; int cn = 0;
    uint32_t raw[10] = { root, g_lookup_obj, g_lookup_real, g_pouch_obj, g_next_obj, g3a, g3b, h3a, h3b, 0 };
    for (int i = 0; i < 10; i++) {
        if (!poke_sane(raw[i])) continue;
        int dup = 0;
        for (int k = 0; k < cn; k++) if (cand[k] == raw[i]) { dup = 1; break; }
        if (!dup) cand[cn++] = raw[i];
    }

    FILE *o = fopen("mgr_dump.bin", "wb");
    if (o) {
        uint32_t hdr[10] = { root, pl, g_lookup_obj, g_lookup_real, g_pouch_obj, g_next_obj, g3a, g3b, h3a, h3b };
        fwrite("MGRD", 1, 4, o);
        fwrite(hdr, 4, 10, o);
        for (int t = 0; t < cn; t++) {
            uint32_t ob = cand[t];
            uint16_t len = 0x200;
            fwrite(&ob, 4, 1, o); fwrite(&len, 2, 1, o);
            fwrite(G2H(ob), 1, len, o);
            // parsed table, two strides
            for (int si = 0; si < 2; si++) {
                uint32_t st = si == 0 ? 4u : 8u;
                for (int s = 0; s < 49; s++) {
                    uint32_t e = ob + (uint32_t)s * st;
                    uint16_t code = rd_sane(e) ? LD16(e + 0x18) : 0xffff;
                    uint16_t cnt  = rd_sane(e) ? LD16(e + 0x1a) : 0xffff;
                    uint16_t stt  = rd_sane(e) ? LD16(e + 0x1c) : 0xffff;
                    fwrite(&code, 2, 1, o); fwrite(&cnt, 2, 1, o); fwrite(&stt, 2, 1, o);
                }
            }
        }
        fclose(o);
    }
    LOG("[mgr] dumped %d candidates to mgr_dump.bin (root=%08x)\n", cn, root);
}

static void start_action(Cpu *c, uint32_t pl, uint32_t st, uint32_t no, uint32_t param) {
    uint32_t saved[16];
    for (int i = 0; i < 16; i++) saved[i] = c->r[i];
    c->r[0] = pl, c->r[1] = st, c->r[2] = no, c->r[3] = param;
    guest_call(c, FN_DO_ACTION);
    for (int i = 0; i < 16; i++) c->r[i] = saved[i];
}

static void pl_input(Cpu *c) {
    uint32_t pl = c->r[0];
    uint64_t now = plat_now_ns();
    uint16_t k4fe = 0, k4fd = 0; uint32_t k511 = 0;
    if (g_log_input && poke_sane(pl)) {
        k4fe = LD16(pl + 0x4fe); k4fd = LD16(pl + 0x4fd); k511 = LD32(pl + 0x511);
    }
    static uint32_t last_act = ~0u;
    uint32_t act = (uint32_t)LD16(pl + PL_ACT_ST) << 16 | LD16(pl + PL_ACT_NO);
    if (act != last_act) {
        LOG("[moves] %llu pl %08x is %04x:%03u (%.3f s)\n", (unsigned long long)g_present_count, pl, act >> 16,
            act & 0xffff, now / 1e9);
        last_act = act;
    }
    static uint32_t last_rounds = ~0u;  // the stun (0x40:026): its rounds left (byte 7 of +4; runtime/hle/mashrate.c)
    uint32_t rounds = act == 0x40001au ? LD8(pl + 7) : ~0u;
    if (rounds != last_rounds && rounds != ~0u)
        LOG("[moves] %llu pl %08x stun: %u round(s) left (%.3f s)\n", (unsigned long long)g_present_count, pl, rounds,
            now / 1e9);
    last_rounds = rounds;
    int req = __atomic_exchange_n(&g_snap_req, 0, __ATOMIC_ACQ_REL);
    if (req && g_snap && g_snap_left <= 0) {
        g_snap_left = req;
        LOG("[moves] %llu pl %08x: %d snapshots\n", (unsigned long long)g_present_count, pl, req);
    }
    if (g_snap && g_snap_left > 0) {
        uint32_t sys = LD32(G_SYSTEM), frame = (uint32_t)g_present_count;
        float step = sys ? LDF(sys + 0x68) : 0;
        fwrite("PSNP", 1, 4, g_snap), fwrite(&frame, 4, 1, g_snap), fwrite(&step, 4, 1, g_snap), fwrite(&pl, 4, 1, g_snap);
        fwrite(G2H(pl), 1, PLSNAP_BYTES, g_snap);
        if (--g_snap_left == 0) fflush(g_snap);
    }
    if (__atomic_load_n(&g_sweep, __ATOMIC_ACQUIRE)) {
        uint32_t st = LD16(pl + PL_ACT_ST), no = LD16(pl + PL_ACT_NO);
        if (g_sweep_cur != ~0u && (st != g_sweep_st || no != g_sweep_cur || now - g_sweep_start_ns > 15000000000ull)) {
            LOG("[moves] sweep %04x:%03u lasted %.2f s%s\n", g_sweep_st, g_sweep_cur, (now - g_sweep_start_ns) / 1e9,
                st == g_sweep_st && no == g_sweep_cur ? " (still in it)" : "");
            g_sweep_cur = ~0u;
            g_sweep_wait_ns = now + 1500000000ull;
        } else if (g_sweep_cur == ~0u && now >= g_sweep_wait_ns) {
            if (g_sweep_next > g_sweep_last) {
                g_sweep = 0;
                LOG("[moves] sweep done\n");
            } else {
                g_sweep_cur = g_sweep_next++;
                g_sweep_start_ns = now;
                start_action(c, pl, g_sweep_st, g_sweep_cur, 0);
            }
        }
    }
    if (__atomic_load_n(&g_req, __ATOMIC_ACQUIRE)) {
        g_req = 0;
        LOG("[moves] plact %08x %04x:%03u param %u\n", pl, g_req_st, g_req_no, g_req_param);
        start_action(c, pl, g_req_st, g_req_no, g_req_param);
    }
    if (__atomic_load_n(&g_pouch_req, __ATOMIC_ACQUIRE)) {
        g_pouch_req = 0;
        pouch_probe(c, pl);
    }
    if (__atomic_load_n(&g_mgr_req, __ATOMIC_ACQUIRE)) {
        g_mgr_req = 0;
        mgr_dump(c, pl);
    }
    if (__atomic_load_n(&g_scan_req, __ATOMIC_ACQUIRE)) {
        g_scan_req = 0;
        heap_pair_scan(g_scan_cnt, g_scan_code);
    }
    if (__atomic_load_n(&g_dump_req, __ATOMIC_ACQUIRE)) {
        g_dump_req = 0;
        heap_pair_dump(g_dump_cnt, g_dump_code, g_dump_bytes);
    }
    if (__atomic_load_n(&g_root_req, __ATOMIC_ACQUIRE)) {
        g_root_req = 0;
        root_bfs(g_root_lo, g_root_hi);
    }
    if (__atomic_load_n(&g_win_req, __ATOMIC_ACQUIRE)) {
        g_win_req = 0;
        winscan();
    }
    if (__atomic_load_n(&g_vtg_req, __ATOMIC_ACQUIRE)) {
        g_vtg_req = 0;
        vtgroup_scan();
    }
    fnhook_call_original(c, FN_PL_INPUT);
    if (g_log_input && poke_sane(pl)) {
        // slot-switch and neighbouring submitted actions: 0x43/9 left, 0x44/10 right (see decomp_itembar2 PL_INPUT).
        static const uint32_t in_acts[] = {3, 7, 0x43, 0x54, 9, 0x28, 0x40, 0x44, 10, 0xb, 0x57};
        static const char *in_names[] = {"3", "7", "43", "54", "9", "28", "40", "44", "10", "b", "57"};
        uint32_t bits[11], mask = 0;
        for (int k = 0; k < 11; k++) { bits[k] = act_bit(pl, in_acts[k]); if (bits[k]) mask |= 1u << k; }
        static uint16_t l4fe = 0xffff, l4fd = 0xffff; static uint32_t l511 = ~0u, lmask = ~0u;
        if (k4fe != l4fe || k4fd != l4fd || k511 != l511 || mask != lmask) {
            l4fe = k4fe; l4fd = k4fd; l511 = k511; lmask = mask;
            LOG("[inpk] f%llu pl=%08x 4fe=%04x 4fd=%04x 511=%08x |", (unsigned long long)g_present_count, pl, k4fe, k4fd, k511);
            for (int k = 0; k < 11; k++) LOG(" %s=%u", in_names[k], bits[k]);
            LOG("\n");
        }
    }
    if(config_live_touch_hud()!=HUD_WHEEL)hudbar_frame(c, pl); // standalone wheel runs in item_bar
}

static void log_table(uint32_t pl, uint32_t id, uint32_t frame) {
    static uint32_t last_pl, last_id = ~0u;
    if (pl == last_pl && id == last_id) return;
    last_pl = pl, last_id = id;
    if (id >= 2000 && id != 9999) LOG("[moves] %llu pl %08x weapon table %u (frame %u)\n", (unsigned long long)g_present_count, pl, id - 2000, frame);
    else if (id >= 1000 && id != 9999) LOG("[moves] %llu pl %08x common table %u (frame %u)\n", (unsigned long long)g_present_count, pl, id - 1000, frame);
    else LOG("[moves] %llu pl %08x no table (%u)\n", (unsigned long long)g_present_count, pl, id);
}

static void set_cmdtbl(Cpu *c) {
    log_table(c->r[0], c->r[1], c->r[2]);
    fnhook_call_original(c, FN_SET_CMDTBL);
}

static void log_action(Cpu *c, const char *how) {
    LOG("[moves] %llu pl %08x %s %04x:%03u param %u (from %08x)\n", (unsigned long long)g_present_count, c->r[0], how,
        c->r[1] & 0xffff, c->r[2] & 0xffff, c->r[3] & 0xffff, c->r[14]);
}

static void set_action(Cpu *c) {
    log_action(c, "set");
    if ((c->r[1] & 0xffff) == 1 && ((c->r[2] & 0xffff) == 85 || (c->r[2] & 0xffff) == 86))
        LOG("[moves] set 085/086 lr=%08x\n", c->r[14]);
    fnhook_call_original(c, FN_SET_ACTION);
}

static void do_action(Cpu *c) {
    log_action(c, "do");
    if ((c->r[1] & 0xffff) == 1 && ((c->r[2] & 0xffff) == 85 || (c->r[2] & 0xffff) == 86)) {
        uint32_t sp = c->r[13];
        LOG("[moves] do 085/086 lr=%08x [sp]=%08x [sp+4]=%08x\n", c->r[14], LD32(sp), LD32(sp + 4));
        movelog_snap(0);
    }
    fnhook_call_original(c, FN_DO_ACTION);
}

static void set_cmdtbl2(Cpu *c) {
    log_table(c->r[0], c->r[1], c->r[2]);
    fnhook_call_original(c, FN_SET_CMDTBL2);
}

static bool hook_reg(uint32_t addr, uint32_t det, const char *name) {
    bool ok = fnhook_set(addr, det);
    LOG("[moves] hook %-20s @%08x %s\n", name, addr, ok ? "OK" : "FAIL");
    return ok;
}

void movelog_init(void) {
    const char *e = getenv("MHGU_LOG_MOVES");
    g_log_moves = e && *e && *e != '0';
    const char *ei = getenv("MHGU_LOG_INPUT");
    g_log_input = ei && *ei && *ei != '0';
    if (!g_log_moves && !g_log_input) return;
    if (g_log_moves) {
        hook_reg(FN_SET_CMDTBL, hle_register("movelog:set_cmdtbl", set_cmdtbl), "set_cmdtbl");
        hook_reg(FN_SET_CMDTBL2, hle_register("movelog:set_cmdtbl2", set_cmdtbl2), "set_cmdtbl2");
        hook_reg(FN_SET_ACTION, hle_register("movelog:set_action", set_action), "set_action");
        hook_reg(FN_DO_ACTION, hle_register("movelog:do_action", do_action), "do_action");
        hook_reg(FN_NEXT_CORE, hle_register("movelog:next_core", next_core), "next_core");
        hook_reg(FN_LOOKUP, hle_register("movelog:lookup", lookup_hook), "lookup");
        hook_reg(FN_POUCH_GETTER, hle_register("movelog:getter_trace", getter_trace), "getter_trace");
        hook_reg(FN_ITEM_NEXT, hle_register("movelog:item_next", item_next_hook), "item_next");
    }
    if (g_log_moves || g_log_input)
        hook_reg(FN_PL_INPUT, hle_register("movelog:pl_input", pl_input), "pl_input");
    const char *snap = getenv("MHGU_PLSNAP");
    if (snap && *snap && !(g_snap = fopen(snap, "ab"))) LOG("[moves] can't open %s\n", snap);
    LOG("[moves] logging moves=%d input=%d\n", g_log_moves, g_log_input);
}
