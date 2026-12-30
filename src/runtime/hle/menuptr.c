// The mouse in the game's list and grid menus: the cell under the pointer is selected, a click picks it, the wheel
// turns the page.
//
// The game's menus have no pointer input (docs/GAME-ACTIONS.md, P1), but they move their selection with two cursor
// classes, both updated with the menu word's pad bits (Up 0x10, Down 0x40, Left 0x80, Right 0x20):
// - a list cursor: update 0x74ee98(cursor, pad bits), nonzero when it moved; +0xd the row
//   (u8, on the page: the real one, unlike the pause menu's own copy at +0xe4, which writing does not move), +0xe the
//   rows a page has, +0x10 / +0x12 page / pages (u16), +0x14 the items in all; Left / Right turn its page. The
//   recompiled code calls it from 408 places (a hunt's pause menu: 0x86f8ec, 13 items, 7 a page, greyed-out rows not
//   skipped). A screen in sections runs a second one of one row a page whose page is the section (a tab bar).
// - a grid cursor (vtable 0x196cb9c), updated through its vtable by 0x7530b8, which runs 0x7530d4 when +0x1e is 1 and
//   0x7536e8 otherwise (both move the same fields the same way): +0x14 the column, +0x15 the row, +0x16 / +0x17 columns
//   / rows a page, +0x18 / +0x1a page / pages, +0x1c items in all; Up / Down move the row and Left / Right the column
//   (wrapping), and the masks 0x85f8c4 (previous page) / 0x85f914 (next page) return (the cursor's paging buttons) turn
//   its page. Item Sets (one column), the Multiplayer menu (0x7536e8; rows under group headers), the item box (10 x 10,
//   23 pages: 0x9169dc).
// A menu is told apart by its call's return address. A cell is row * columns + column on the page.
//
// For another cell the cursor is put beside the target (its column set, its row one off; or in the target's row, its
// column one off) and the update gets one step bit, so the game makes a single ordinary step onto it (its highlight,
// sound and help line follow): a jump in one update.
//
// Where a menu's cells are: geometries by call (built in, and learned by runtime/menulearn.c from the HUD: the highlight
// bar that moves when the row or column changes; kept in menus_learned.txt beside the settings). A geometry carries its
// bar's signature (layer and size), so the renderer finds the bar every frame and the cells go where it is (a popup that
// opens beside the row it came from); a call shared by several screens has a geometry for each, told apart the same
// way. The host side (host_input.c) frees the mouse while such a menu is open, maps the pointer to a cell and presses
// Confirm once a clicked cell is selected.
//
// MHGU_MENUPTR_PROBE=1 logs every cursor that changes, with its call.
#include "reward_receipt.h"
#include "../delivery_prompt770.h"
#include <math.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../config.h"
#include "../hle.h"
#include "input.h"
#include "menuptr.h"
#include "menuptr_table.h"
#include "../palico_touch527.h"
#include "../hunter_touch548.h"
extern volatile uint64_t g_town_ns;

#define FN_CURSOR_UPDATE 0x74ee98u  // (cursor, pad bits) -> nonzero when it moved
#define FN_GRID_UPDATE   0x7530d4u
#define FN_GRID_UPDATE2  0x7536e8u
#define FN_GRID_PREV     0x85f8c4u  // (grid cursor) the pad bits that turn to the previous page
#define FN_GRID_NEXT     0x85f914u  // ... the next page
#define CALL_PAUSE_MENU  0x86f8ecu  // a hunt's pause menu's call of the list update (return address)
#define BIT_UP    0x10u
#define BIT_DOWN  0x40u
#define BIT_LEFT  0x80u
#define BIT_RIGHT 0x20u
static _Atomic uint64_t village_list517, bottom520, itemParent520, quantityDraw520;
static _Atomic int quantityKind520;
void menu_frame520(bool bottom,int quantity){
    if(!g_town_ns)return;
    uint64_t now=plat_now_ns();
    if(bottom)atomic_store(&bottom520,now);
    uint64_t parent=atomic_load(&itemParent520),previous=atomic_load(&quantityDraw520);
    if(quantity && ((parent && now-parent<2000000000ull) || (previous && now-previous<150000000ull))){
        atomic_store(&quantityKind520,quantity);
        atomic_store(&quantityDraw520,now);
    }
}
static _Atomic int row522=-1, pending522=-1;
static _Atomic uint64_t deadline522;
static _Atomic unsigned epoch522;
extern bool host_input_press(const char *,unsigned);
int visible_choice522(void){
    uint64_t seen=atomic_load(&bottom520);
    return seen && plat_now_ns()-seen<140000000ull?atomic_load(&row522):-1;
}
unsigned choice_epoch522(void){return atomic_load(&epoch522);}
void choice_frame522(int row){
    if(!g_town_ns)return;
    int old=atomic_exchange(&row522,row);
    if((row<0)!=(old<0))atomic_fetch_add(&epoch522,1);
    int target=atomic_load(&pending522);
    if(target<0)return;
    if(row<0 || plat_now_ns()>atomic_load(&deadline522)){
        atomic_store(&pending522,-1);return;
    }
    // Never send confirmation until the requested highlight is actually drawn.
    if(row==target && atomic_exchange(&pending522,-1)==target)host_input_press("A",2);
}
void choose522(int target,unsigned epoch){
    int row=visible_choice522();
    if(row<0 || choice_epoch522()!=epoch || atomic_load(&pending522)>=0)return;
    if(target==-2){host_input_press("B",2);return;}
    if(target<0 || target>1)return;
    if(row==target){host_input_press("A",2);return;}
    if(host_input_press(target?"RIGHT":"LEFT",2)){
        atomic_store(&deadline522,plat_now_ns()+400000000ull);
        atomic_store(&pending522,target);
    }
}
static bool bottom_active520(void){
    uint64_t seen=atomic_load(&bottom520);
    return seen && plat_now_ns()-seen<90000000ull;
}

#define OPEN_NS   150000000ull  // a cursor counts as open this long after it last ran
#define LIVE_NS   200000000ull  // a bar the renderer found counts this long
#define MAX_VARIANTS 4          // geometries one call may have (screens that share it)

// All common popup stages, including the noninteractive saving/waiting window.
static _Atomic uint64_t prompt_window537_seen;
bool prompt_window_visible537(void){
    uint64_t seen=atomic_load(&prompt_window537_seen),now=plat_now_ns();
    return seen && now>=seen && now-seen<350000000ull;
}
// Common native confirmation window, including save and quest-abandon prompts.
static _Atomic uint64_t prompt529_seen,prompt529_box_seen;
static _Atomic uint64_t delivery_seen770;
static _Atomic uint32_t prompt529_owner,prompt529_type,prompt529_request;
static _Atomic unsigned prompt529_epoch;
static _Atomic float prompt529_x0,prompt529_y0,prompt529_x1,prompt529_y1;
bool prompt_active529(void){
    uint64_t t=atomic_load(&prompt529_seen);return t && plat_now_ns()-t<150000000ull;
}
unsigned prompt_epoch529(void){return atomic_load(&prompt529_epoch);}
void prompt_frame529(float x0,float y0,float x1,float y1){
    if(!prompt_active529() || x1-x0<540 || x1-x0>650 || y1-y0<200 || y1-y0>560)return;
    atomic_store(&prompt529_x0,x0);atomic_store(&prompt529_y0,y0);
    atomic_store(&prompt529_x1,x1);atomic_store(&prompt529_y1,y1);
    atomic_store(&prompt529_box_seen,plat_now_ns());
}
static _Atomic uint32_t deliveryCursor771, deliveryOwner771, deliveryRequest771;
static _Atomic uint64_t deliveryCursorTime771, deliveryDeadline771;
static _Atomic unsigned deliveryEpoch771;
static _Atomic int deliveryMarker771 = -1;
bool delivery_active770(void) {
    uint64_t seen = atomic_load(&delivery_seen770);
    return seen && plat_now_ns() - seen < 150000000ull;
}
unsigned delivery_epoch771(void) { return atomic_load(&deliveryEpoch771); }

void delivery_frame771(unsigned bits) {
    extern int presence_in_quest(void);
    const uint64_t now = plat_now_ns();
    const uint64_t updated = atomic_load(&deliveryCursorTime771);
    const uint32_t cursor = updated && now-updated < 150000000ull ? atomic_load(&deliveryCursor771) : 0;
    const bool active = delivery_active770();
    const bool inQuest = (bits || cursor) && presence_in_quest();
    const bool match = inQuest && delivery_shape771(bits, cursor != 0);
    static uint64_t lastProbe;
    if (inQuest && !match && (cursor || (bits & 7) == 7) &&
        (!lastProbe || now-lastProbe > 5000000000ull)) {
        LOG("[Xth] delivery771 probe pieces=%x cursor=%d popup=%d\n",bits,cursor!=0,prompt_active529());
        lastProbe = now;
    }
    if (!match) {
        if (active) {
            atomic_store(&delivery_seen770,0);
            atomic_store(&deliveryRequest771,0);
        }
        return;
    }
    if (!active || cursor != atomic_load(&deliveryOwner771)) {
        atomic_fetch_add(&deliveryEpoch771,1);
        atomic_store(&deliveryRequest771,0);
        atomic_store(&deliveryOwner771,cursor);
        LOG("[Xth] delivery771 open pieces=%x cursor=%d popup=%d\n",bits,cursor!=0,prompt_active529());
    }
    int marker = (bits & DELIVERY_YES) ? 0 : (bits & DELIVERY_NO) ? 1 : -1;
    atomic_store(&deliveryMarker771,marker);
    atomic_store(&delivery_seen770,now);
    // For a visually driven prompt, confirm only after the selected marker moves.
    if (!cursor && marker >= 0 && now <= atomic_load(&deliveryDeadline771)) {
        uint32_t request = atomic_load(&deliveryRequest771);
        if (request && (request & 3) == (unsigned)marker+1 &&
            atomic_exchange(&deliveryRequest771,0) == request) host_input_press("A",2);
    }
}
void delivery_choose771(int row, unsigned epoch) {
    if (!delivery_active770() || epoch != delivery_epoch771() || (unsigned)row > 1) return;
    if (!atomic_load(&deliveryOwner771)) {
        int marker = atomic_load(&deliveryMarker771);
        if (marker < 0) return;
        if (marker == row) { host_input_press("A",2); return; }
        if (!host_input_press(row ? "RIGHT" : "LEFT",2)) return;
    }
    atomic_store(&deliveryDeadline771,plat_now_ns()+350000000ull);
    atomic_store(&deliveryRequest771,((epoch & 0x3fffffffu)<<2)|(row+1));
}
static bool delivery_input771(Cpu *c) {
    // Both choice engines take the selection byte and the two direction masks.
    if (!(c->r[2] & BIT_LEFT) || !(c->r[3] & BIT_RIGHT)) return false;
    atomic_store(&deliveryCursor771,c->r[0]);
    atomic_store(&deliveryCursorTime771,plat_now_ns());
    if (!delivery_active770() || atomic_load(&deliveryOwner771) != c->r[0]) return false;
    uint32_t request = atomic_exchange(&deliveryRequest771,0);
    if (request && (request>>2)==(delivery_epoch771() & 0x3fffffffu) &&
        plat_now_ns() <= atomic_load(&deliveryDeadline771)) {
        unsigned row = (request & 3)-1;
        ST8(c->r[0],row);
        c->r[1]=(c->r[1]&~0x60f0u)|0x2000u;
        LOG("[Xth] delivery771 confirmed row=%u\n",row);
    }
    return true;
}
int prompt_hit529(float x,float y){
    uint64_t seen=atomic_load(&prompt529_box_seen);
    if(!prompt_active529() || !seen || plat_now_ns()-seen>150000000ull)return -1;
    float x0=atomic_load(&prompt529_x0),y0=atomic_load(&prompt529_y0);
    float x1=atomic_load(&prompt529_x1),y1=atomic_load(&prompt529_y1);
    if(x<x0 || x>x1 || y<y0 || y>y1)return -2;
    float cy=y1-66,cx=(x0+x1)*.5f;
    if(fabsf(y-cy)<=28){if(fabsf(x-(cx-70))<=60)return 0;if(fabsf(x-(cx+70))<=60)return 1;}
    return -1;
}
void prompt_choose529(int row,unsigned epoch){
    if(prompt_active529() && epoch==prompt_epoch529() && row>=0 && row<=1)
        atomic_store(&prompt529_request,((epoch&0x3fffffffu)<<2)|(row+1));
}
static void prompt_update529(Cpu *c){
    uint32_t obj=c->r[0],type=LD32(obj+0x50);
    uint32_t stage537=LD32(obj+0x4c);
    if(stage537==1 || stage537==2)atomic_store(&prompt_window537_seen,plat_now_ns());
    bool live=LD32(obj+0x4c)==2 && (type==1 || type==4) && LD32(obj+0x5c)==0;
    uint64_t now=plat_now_ns();
    if(live){
        if(!prompt_active529() || atomic_load(&prompt529_owner)!=obj || atomic_load(&prompt529_type)!=type){
            atomic_fetch_add(&prompt529_epoch,1);atomic_store(&prompt529_box_seen,0);atomic_store(&prompt529_request,0);
        }
        atomic_store(&prompt529_owner,obj);atomic_store(&prompt529_type,type);atomic_store(&prompt529_seen,now);
    }else atomic_store(&prompt529_seen,0);
    fnhook_call_original(c,0x84bc40u);
    if(LD32(obj+0x4c)!=2)atomic_store(&prompt529_seen,0);
}
static void prompt_input529(Cpu *c){
    if(!prompt_active529() || c->r[0]!=atomic_load(&prompt529_owner)+0x6c)return;
    uint32_t request=atomic_exchange(&prompt529_request,0);
    if(!request ||
       (request>>2)!=(prompt_epoch529()&0x3fffffffu))return;
    unsigned value=(request&3)-1;
    if(value>1)return;
    ST8(c->r[0],value);
    c->r[1]=(c->r[1]&~0x60f0u)|0x2000u;
}

// ---- geometries
#define MAX_GEOMS 512
static MenuGeom g_geoms[MAX_GEOMS];
static int g_ngeoms;
static pthread_mutex_t g_geom_lock = PTHREAD_MUTEX_INITIALIZER;
static char g_learned_path[1200];

// Built in, measured at 1280x720: the pause menu (it also has its page arrows), and the front end's screens, whose
// highlight doesn't move - the Main Menu and Options bars are recoloured where they are (no HUD piece moves), and
// Character Select's frame is drawn at scale 1, its size unknown to the learner (2026-11-11, test save)
#define CALL_TITLE_MENU    0x87d824u  // the title's Main Menu: New Game, Continue, Options, Download, Data Transfer
#define CALL_TITLE_OPTIONS 0x880798u  // its Options: TV Brightness, Rumble, Manual, Language Settings
#define CALL_CHAR_SELECT   0x5e29a0u  // Character Select: the three save cards
#define CALL_NEW_CHAR      0x87f8a0u  // New Game: Create New Character, Reuse Data (bars as the Main Menu's)
#define CALL_GENDER        0x8874ccu  // character creation's Gender: two cards side by side (the chosen one grows)
// Banner lists whose chosen row is drawn 32 further left (no highlight of its own moves: nothing to learn), measured
// from the HUD pieces and screenshots (2026-11-11, the Soaratorium)
#define CALL_BISTRO        0x931d1cu  // the Bistro: Order a Meal, Use Voucher, Use Gourmet Voucher, Request Rife Roast
#define CALL_QUEST_RANK    0x9839b8u  // the Quest Counter: Training, Low, High, Hunt of the Day
#define CALL_QUEST_STARS   0x984314u  // ... a rank's star levels
#define CALL_QUEST_LIST    0x981f1cu  // ... a level's quests (the list widget's caller: list_widget)
#define CALL_TRAINING_LIST 0x9847ecu
#define CALL_TRAINING_TYPE 0x9846ccu
#define FN_BOX_MATERIALS   0x91693cu
#define FN_BOX_PIGMENT     0x91e780u
#define FN_BOX_SUPPLY      0x918520u
#define CALL_BOX_MATERIALS 0x9169dcu
#define CALL_BOX_KINSECT   0x921b18u
#define CALL_MIX_CONFIRM   0x38d1b0u  // Combo List's Combine / Stop (the mix helper's caller: mix_update)
#define CALL_MIX_LIST      0x38d468u
#define FN_MIX_LIST_UPDATE 0x38d018u
#define FN_MIX_POPUP_VISIBLE 0x7cf7e0u
#define CALL_MIX_POPUP_VISIBLE 0x38d608u  // the update's vfunc call; two tail calls preserve this return address
static _Atomic bool download585;
static const MenuGeom builtin[] = {
    // Online Hub quest board. The other cursor in this update is for the detail pages.
    {.lr=0x980040u,.x=708,.y=149,.w=618,.h=88,.dy=102,.cols=1,.count=4,.builtin=true},
    {.lr=0x98cde4,.x=892,.y=99,.w=364,.h=36,.dy=36,.cols=1,.builtin=true},
    {.lr=0x92e478,.x=878,.y=100,.w=382,.h=36,.dy=36,.cols=1,.builtin=true},
    {.lr=0x92de9c,.x=866,.y=52,.w=366,.h=44,.dy=48,.cols=1,.builtin=true},
    {.lr=0x92ea4c,.x=872,.y=100,.w=388,.h=36,.dy=36,.cols=1,.builtin=true},
    {.lr=0x8e46f0,.x=810,.y=144,.w=506,.h=40,.dy=50,.cols=1,.builtin=true},
    {.lr=0x8e563c,.x=810,.y=204,.w=506,.h=34,.dy=42,.cols=1,.builtin=true},
    {.lr=0x931e84,.x=306,.y=650,.w=112,.h=54,.dx=140,.cols=1,.builtin=true},
    {.lr=0x88f3b0,.x=170,.y=278,.w=940,.h=64,.dy=84,.cols=1,.builtin=true},

    {.lr=0x9756a4,.x=422,.y=134,.w=188,.h=34,.dy=36,.cols=1,.builtin=true},
    // Palico recruitment: measured native rows, shared by ability/appearance.
    {.lr=0x975130,.x=428,.y=98,.w=190,.h=34,.dy=36,.cols=1,.builtin=true},
    {.lr=0x975458,.x=28,.y=98,.w=372,.h=34,.dy=36,.cols=1,.builtin=true},
    {.lr=0x974fdc,.x=28,.y=98,.w=372,.h=34,.dy=36,.cols=1,.builtin=true},

    {CALL_BISTRO, 868, 51, 364, 45, 0, 48, 0, 0, 0, 0, 0, true},
    {CALL_QUEST_RANK, 740, 142, 540, 40, 0, 50, 0, 0, 0, 0, 0, true},
    {CALL_QUEST_STARS, 740, 142, 540, 40, 0, 50, 0, 0, 0, 0, 0, true},
    {CALL_QUEST_LIST, 740, 202, 540, 37, 0, 42, 0, 0, 0, 0, 0, true},
    {CALL_TRAINING_LIST, 740, 202, 540, 37, 0, 42, 0, 0, 0, 0, 0, true},
    {CALL_TRAINING_TYPE, 740, 202, 540, 37, 0, 42, 0, 0, 0, 0, 0, true},
    // This popup recolours two fixed rows; scope its measured layout to Combo List, not every mix helper caller.
    {.lr = CALL_MIX_CONFIRM, .x = 738, .y = 408, .w = 114, .h = 34, .dy = 36, .builtin = true, .cols = 1},
    // the Palico Intense Training setup: # of times and Items (the learned bar, 36 apart), then Begin Training, a button
    // well below whose highlight is recoloured in place - nothing moves onto it, so its row's place is measured (the
    // button's piece 590,315 210 x 34)
    {.lr = 0x967514u, .x = 428, .y = 170, .w = 372, .h = 36, .dy = 36, .z = 97, .kw = 186, .kh = 18, .builtin = true,
     .offmask = 0x7, .offy = {0, 36, 145}, .cols = 1},
    // Hunters for Hire: full hunter row, including the quest card beside it.
    {.lr=0x995a9cu,.x=315,.y=183,.w=650,.h=94,.dy=98,.cols=1,.count=3,.builtin=true},
    // Preference categories use the native selected category, not the changing value cursor.
    {.lr=0x99578cu,.x=556,.y=196,.w=372,.h=54,.dy=72,.cols=1,.count=3,.builtin=true,
     .offmask=7,.offy={0,72,152}},
    // the World Map: 2 rows of 4 destinations, picture and name (a linked pair of cursors: cursor_update_as, linked[])
    {.lr=0x8eef34,.x=910,.y=98,.w=344,.h=36,.dy=36,.cols=1,.builtin=true},
    {.lr=0x8ef13c,.x=910,.y=98,.w=344,.h=36,.dy=36,.cols=1,.builtin=true},
    {.lr = 0x993d04u, .x = 322, .y = 213, .w = 159, .h = 148, .dy = 148, .builtin = true, .cdx = 159, .cols = 4},
    // the Reward Box after a quest (Take Items and Send to the Item Box both): 8 x 6 cells whose chosen one is
    // recoloured in place - nothing moves, nothing to learn - measured from the HUD pieces (the cell's piece at 888 +
    // 44 a column, 138 + 40 a row, about 33 wide; 2026-11-14, quest 101)
    {.lr = 0x5890a8u, .x = 883, .y = 135, .w = 44, .h = 40, .dy = 40, .builtin = true, .cdx = 44, .cols = 8},
    // the Meownster Hunters' reward box (0x3b607c: its menu is the list at 0x3b6110, its grid 8 x 6, set up at
    // 0x3b6678): the same cells in the same place as the quest's, recoloured in place too (2026-11-15, a screenshot)
    {.lr = 0x3b6278u, .x = 883, .y = 135, .w = 44, .h = 40, .dy = 40, .builtin = true, .cdx = 44, .cols = 8},
    // the Meownster Hunters' setup (0x3b3fcc): the Palicos to send (left, as learned; Expedition Info's bars move as
    // they are picked, which the learner took for a second place of this menu's - built in, so it isn't kept)
    {.lr = 0x3b4420u, .x = 28, .y = 135, .w = 372, .h = 34, .dy = 36, .z = 97, .kw = 186, .kh = 17, .builtin = true,
     .cols = 1},
    // ... then Expedition Info: Locale and the four members 38 apart (as learned), then Start Expedition, a button below
    // the Cost line that is recoloured in place (240 wide: not the 210 x 34 button the learner knows), measured from a
    // screenshot (2026-11-15)
    {.lr = 0x3b8514u, .x = 896, .y = 100, .w = 356, .h = 36, .dy = 38, .z = 97, .kw = 178, .kh = 18, .builtin = true,
     .offmask = 0x3f, .offy = {0, 38, 76, 114, 152, 254}, .cols = 1},  // (every row: one not given goes by the nearest)
    {CALL_PAUSE_MENU, 970, 101, 282, 34, 0, 36, 97, 141, 17, 0, 0, true},
    {CALL_TITLE_MENU, 170, 153, 940, 64, 0, 84, 0, 0, 0, 0, 0, true},
    {CALL_TITLE_OPTIONS, 170, 195, 940, 64, 0, 84, 0, 0, 0, 0, 0, true},
    {CALL_CHAR_SELECT, 55, 146, 565, 98, 0, 116, 0, 0, 0, 0, 0, true},
    {CALL_NEW_CHAR, 170, 278, 940, 64, 0, 84, 0, 0, 0, 0, 0, true},
    {CALL_GENDER, 95, 280, 215, 215, 295, 0, 0, 0, 0, 0, 0, true},
};

static bool g_no_builtin;  // (MHGU_MENUPTR_NO_BUILTIN=1, tests: the learner finds them again)
static bool is_builtin(uint32_t lr) {
    for (unsigned i = 0; i < sizeof builtin / sizeof *builtin && !g_no_builtin; i++)
        if (builtin[i].lr == lr) return true;
    return false;
}

static bool nearf(float a, float b) { return fabsf(a - b) < 0.5f; }
// The same bar (its layer and sizes): the same menu, wherever it is now (a popup). Not its steps: a list with rows not
// one step apart (the Multiplayer menu's headers) shows other steps when the cursor jumps across a gap.
static bool same_kind(const MenuGeom *a, const MenuGeom *b) {
    if (!a->kw != !b->kw) return false;
    if (!a->kw) return true;  // (no signature: one geometry a call, the last one wins)
    return nearf(a->z, b->z) && fabsf(a->kw - b->kw) < 0.01f && fabsf(a->kh - b->kh) < 0.01f && nearf(a->w, b->w) &&
           nearf(a->h, b->h);
}

// (the lock held) a geometry like g for its call, else NULL
static MenuGeom *geom_kind(const MenuGeom *g) {
    for (int i = 0; i < g_ngeoms; i++)
        if (g_geoms[i].lr == g->lr && same_kind(&g_geoms[i], g)) return &g_geoms[i];
    return NULL;
}
// (the lock held) a geometry of g's call with g's bar (layer and size), else NULL
static MenuGeom *geom_kind_sig(const MenuGeom *g) {
    for (int i = 0; i < g_ngeoms; i++) {
        const MenuGeom *o = &g_geoms[i];
        if (o->lr == g->lr && o->kw && nearf(o->z, g->z) && fabsf(o->kw - g->kw) < 0.01f && fabsf(o->kh - g->kh) < 0.01f)
            return &g_geoms[i];
    }
    return NULL;
}
// (the lock held) keep g: a known bar seen again gets only its new place and the steps it didn't have yet (its own
// steps and rows' places stay); else added (a call's oldest goes when it has too many). Returns the geometry kept when
// it is new or got a step, else NULL.
static bool steps_differ(const MenuGeom *a, const MenuGeom *b) {
    return (a->dx || a->dy) && (b->dx || b->dy) && (!nearf(a->dx, b->dx) || !nearf(a->dy, b->dy));
}
static MenuGeom *geom_put(const MenuGeom *g) {
    MenuGeom *o = NULL;
    for (int i = 0; i < g_ngeoms && !o; i++)  // (one learned with as many cells first: a menu spaced by its count)
        if (g_geoms[i].lr == g->lr && g_geoms[i].count && g_geoms[i].count == g->count && same_kind(&g_geoms[i], g)) o = &g_geoms[i];
    if (!o) o = geom_kind(g);
    // (the same bar with another row step and another number of cells: a geometry of its own for that count, not a
    // merge - a list with rows not one step apart shows other steps with the same count, and stays one)
    if (o && o->kw && g->count && o->count != g->count && steps_differ(o, g)) o = NULL;
    if (o) {
        if (!o->kw) { *o = *g; return NULL; }
        bool more = false;
        if (!o->dx && !o->dy && (g->dx || g->dy)) o->dx = g->dx, o->dy = g->dy, more = true;
        if (!o->cdx && !o->cdy && (g->cdx || g->cdy)) o->cdx = g->cdx, o->cdy = g->cdy, more = true;
        if (!o->cols && g->cols) o->cols = g->cols, more = true;
        o->x = g->x, o->y = g->y;
        return more ? o : NULL;
    }
    MenuGeom n_g = *g;
    if (!geom_kind(g)) n_g.count = 0;  // (the count is kept only where it splits a menu)
    int n = 0, first = -1;
    for (int i = 0; i < g_ngeoms; i++)
        if (g_geoms[i].lr == g->lr) n++, first = first < 0 ? i : first;
    if (n >= MAX_VARIANTS) { g_geoms[first] = n_g; return &g_geoms[first]; }
    if (g_ngeoms >= MAX_GEOMS) return NULL;
    g_geoms[g_ngeoms] = n_g;
    return &g_geoms[g_ngeoms++];
}

static _Atomic uint32_t training434, sets434;
static _Atomic uint64_t trainUntil434;
static pthread_mutex_t auto492_lock=PTHREAD_MUTEX_INITIALIZER;
static MenuGeom auto492_geom;
static uint64_t auto492_seen;
void menuptr_observed_rows(const MenuGeom *g){
    pthread_mutex_lock(&auto492_lock);
    auto492_geom=*g;auto492_seen=plat_now_ns();
    pthread_mutex_unlock(&auto492_lock);
}
int menuptr_variants(uint32_t lr, MenuGeom *out, int max) {
    pthread_mutex_lock(&auto492_lock);
    bool temporary=auto492_seen && plat_now_ns()-auto492_seen<OPEN_NS &&
                   auto492_geom.lr==lr && max>0;
    if(temporary)*out=auto492_geom;
    pthread_mutex_unlock(&auto492_lock);
    if(temporary)return 1;

    if(lr && lr==atomic_load(&sets434) && max>0){
        out[0]=(MenuGeom){.lr=lr,.x=28,.y=101,.w=344,.h=34,.dy=36,.cols=1};
        return 1;
    }
    if(lr && lr==atomic_load(&training434) && max>0){
        out[0]=(MenuGeom){.lr=lr,.x=740,.y=202,.w=540,.h=37,.dy=42,.cols=1};
        return 1;
    }
    int n = 0;
    pthread_mutex_lock(&g_geom_lock);
    for (int i = 0; i < g_ngeoms && n < max; i++)
        if (g_geoms[i].lr == lr) out[n++] = g_geoms[i];
    pthread_mutex_unlock(&g_geom_lock);
    return n;
}
static bool box455_grid(uint32_t lr){
    switch(lr){
    case 0x920cdc: case 0x8eaedc: case 0x8f5a08: case 0x8f72fc:
    case 0x943854: case 0x94c054: case 0x94c51c: case 0x5853ec:
    case 0x91b360: case 0x91be0c: case 0x91c128:
    case 0x924e64: case 0x925568: case 0x923f60:return true;
    default:return false;
    }
}
static bool known(uint32_t lr) {
    MenuGeom g;
    return menuptr_variants(lr, &g, 1) > 0;
}

// (render thread, runtime/menulearn.c) a step seen twice: kept, and written to menus_learned.txt when it is new
static int cursor_cells(uint32_t lr);
void menuptr_learned(const MenuGeom *g0) {
    if (is_builtin(g0->lr)) return;
    MenuGeom kept, gc = *g0, *g = &gc;
    gc.count = cursor_cells(g0->lr);  // (geom_put keeps it only for a menu spaced by its count)
    pthread_mutex_lock(&g_geom_lock);
    MenuGeom *o = geom_put(g);
    if (o) kept = *o;
    pthread_mutex_unlock(&g_geom_lock);
    if (!o) return;  // (a bar known already, maybe somewhere else: the renderer follows it)
    LOG("[menuptr] learned menu %08x: first cell %.0f,%.0f %.0fx%.0f, next row %+.0f,%+.0f, next column %+.0f,%+.0f (bar: layer "
        "%.0f, %.1f x %.1f)\n", kept.lr, kept.x, kept.y, kept.w, kept.h, kept.dx, kept.dy, kept.cdx, kept.cdy, kept.z, kept.kw,
        kept.kh);
    FILE *f = g_learned_path[0] ? fopen(g_learned_path, "a") : NULL;
    if (f) {
        fprintf(f, "%08x %.1f %.1f %.1f %.1f %.1f %.1f %.1f %.2f %.2f %.1f %.1f %.1f %.1f %d %d\n", kept.lr, kept.x, kept.y,
                kept.w, kept.h, kept.dx, kept.dy, kept.z, kept.kw, kept.kh, kept.ox, kept.oy, kept.cdx, kept.cdy, kept.cols,
                kept.count);
        fclose(f);
    }
}

// One line of menus_learned.txt (or of the shipped table); false: not a geometry or a row's place
static bool geoms_line(const char *line) {
    MenuGeom g = {0};
    int row;
    if (sscanf(line, "%x off %d %f %f %f %f %f", &g.lr, &row, &g.ox, &g.oy, &g.z, &g.kw, &g.kh) == 7) {
        MenuGeom *o = geom_kind_sig(&g);  // (a row of a geometry above: its bar's signature tells which)
        if (o && row >= 0 && row < MENUPTR_ROWS) {
            if (!(o->offmask & 1)) o->offmask |= 1, o->offx[0] = o->offy[0] = 0;
            o->offmask |= 1u << row, o->offx[row] = g.ox, o->offy[row] = g.oy;
        }
        return o != NULL;
    }
    // lr x y w h dx dy [z kw kh ox oy [cdx cdy [cols [count]]]]: older lines have no bar signature (a fixed place), no
    // column step, no column count or no cell count
    int k = sscanf(line, "%x %f %f %f %f %f %f %f %f %f %f %f %f %f %d %d", &g.lr, &g.x, &g.y, &g.w, &g.h, &g.dx, &g.dy, &g.z,
                   &g.kw, &g.kh, &g.ox, &g.oy, &g.cdx, &g.cdy, &g.cols, &g.count);
    if (k != 7 && k != 12 && k != 14 && k != 15 && k != 16) return false;
    if (k < 16) g.count = 0;
    if (k < 15) g.cols = 0;
    if (k == 7) g.z = g.kw = g.kh = g.ox = g.oy = 0;
    if (k < 14) g.cdx = g.cdy = 0;
    if (is_builtin(g.lr)) return false;
    geom_put(&g);
    return true;
}

static void geoms_load(void) {
    g_no_builtin = getenv("MHGU_MENUPTR_NO_BUILTIN") != NULL;
    for (unsigned i = 0; i < sizeof builtin / sizeof *builtin && !g_no_builtin; i++) geom_put(&builtin[i]);
    // the menus the recomp ships (learned in playthroughs: menuptr_table.h), then the player's own, which add to them
    int shipped = 0;
    if (!g_no_builtin && !getenv("MHGU_MENUPTR_NO_SHIPPED"))
        for (const char *s = menuptr_shipped; *s;) {
            const char *nl = strchr(s, '\n');
            char line[256];
            snprintf(line, sizeof line, "%.*s", (int)(nl ? nl - s : (ptrdiff_t)strlen(s)), s);
            shipped += geoms_line(line);
            s = nl ? nl + 1 : s + strlen(s);
        }
    char ini[1100];
    config_path(ini, sizeof ini);
    char *slash = strrchr(ini, '/'), *bslash = strrchr(ini, '\\');
    if (bslash > slash) slash = bslash;
    snprintf(g_learned_path, sizeof g_learned_path, "%.*smenus_learned.txt", slash ? (int)(slash - ini + 1) : 0, ini);
    FILE *f = fopen(g_learned_path, "r");
    char line[256];
    int n = 0;
    while (f && fgets(line, sizeof line, f)) n += geoms_line(line);  // (later lines win: a menu learned again)
    if (f) fclose(f);
    LOG("[menuptr] %d shipped menu line(s), %d learned from %s\n", shipped, n, f ? g_learned_path : "(none yet)");
}

static void write_offset(const MenuGeom *g, int row) {
    FILE *f = g_learned_path[0] ? fopen(g_learned_path, "a") : NULL;
    if (!f) return;
    fprintf(f, "%08x off %d %.1f %.1f %.1f %.2f %.2f\n", g->lr, row, g->offx[row], g->offy[row], g->z, g->kw, g->kh);
    fclose(f);
}

// (the lock held) a row's place, from the first row's bar: kept in the geometry like g (row 0 is the origin)
static MenuGeom *set_offset(const MenuGeom *g, int row, float x, float y) {
    MenuGeom *o = geom_kind(g);
    if (!o || row < 0 || row >= MENUPTR_ROWS) return NULL;
    if (!(o->offmask & 1)) o->offmask |= 1, o->offx[0] = o->offy[0] = 0;
    o->offmask |= 1u << row, o->offx[row] = x, o->offy[row] = y;
    return o;
}

// The rows of the menu the pointer works on, where the renderer saw its bar since the menu opened: the first row's place
// is the origin; a row seen elsewhere than the geometry says (by more than a pixel) is kept and written down
static struct { uint32_t lr; uint64_t opened; bool have0; float x0, y0; } g_seen;
static uint64_t pointer_opened(uint32_t lr);
void menuptr_row_seen(const MenuGeom *g, int row, float x, float y) {
    uint64_t opened = pointer_opened(g->lr);
    if (g_seen.lr != g->lr || g_seen.opened != opened) g_seen.lr = g->lr, g_seen.opened = opened, g_seen.have0 = false;
    if (row == 0) g_seen.have0 = true, g_seen.x0 = x, g_seen.y0 = y;
    if (!g_seen.have0 || row <= 0 || row >= MENUPTR_ROWS || is_builtin(g->lr)) return;
    float ox, oy;
    menuptr_row_offset(g, row, &ox, &oy);
    float rx = x - g_seen.x0, ry = y - g_seen.y0;
    if (fabsf(rx - ox) <= 1.0f && fabsf(ry - oy) <= 1.0f) return;  // (where the geometry says)
    pthread_mutex_lock(&g_geom_lock);
    MenuGeom *o = set_offset(g, row, rx, ry), copy;
    if (o) copy = *o;
    pthread_mutex_unlock(&g_geom_lock);
    if (!o) return;
    LOG("[menuptr] menu %08x: row %d is at %+.0f,%+.0f from the first (not %+.0f,%+.0f)\n", g->lr, row, rx, ry, ox, oy);
    write_offset(&copy, row);
}

// ---- where the renderer found the bar of the menu in focus this frame
static pthread_mutex_t g_live_lock = PTHREAD_MUTEX_INITIALIZER;
static MenuGeom g_live;
static uint64_t g_live_ns;
void menuptr_live(const MenuGeom *g) {
    pthread_mutex_lock(&g_live_lock);
    if (g) g_live = *g, g_live_ns = plat_now_ns();
    else g_live_ns = 0;
    pthread_mutex_unlock(&g_live_lock);
}

// ---- the menu in focus, from the game's layout to the picture (runtime/menulearn.c map_menu): x' = ax x + bx, y' =
// ay y + by on the picture's 1280 x 720
static pthread_mutex_t g_map_lock = PTHREAD_MUTEX_INITIALIZER;
static float g_map[4];
static uint64_t g_map_ns;
void menuptr_set_screen_map(float ax, float bx, float ay, float by) {
    pthread_mutex_lock(&g_map_lock);
    g_map[0] = ax, g_map[1] = bx, g_map[2] = ay, g_map[3] = by, g_map_ns = plat_now_ns();
    pthread_mutex_unlock(&g_map_lock);
}
static _Atomic uint64_t q428_list, q428_counter, q428_prompt, q432_pick;
static bool counter461_call(uint32_t lr){
    lr &= 0x7fffffffu;
    return lr>=0x981e34u && lr<0x984e94u;
}
static bool preset461_call(uint32_t lr){
    return lr>=0x919000u && lr<0x929000u;
}
static void q432_seen(uint32_t lr, uint64_t n, bool drawn) {
    if(lr==CALL_QUEST_RANK || lr==CALL_QUEST_STARS || lr==CALL_QUEST_LIST){
        atomic_store(&q428_counter,n);
        if(lr==CALL_QUEST_LIST) atomic_store(&q428_list,n);
        else if(!drawn){ atomic_store(&q428_list,0);atomic_store(&q432_pick,0);atomic_store(&q428_prompt,0); }
    } else if(lr==0x904974u){
        uint64_t l=atomic_load(&q428_list), p=atomic_load(&q428_prompt), tap=atomic_load(&q432_pick);
        if((l && n-l<1200000000ull)||(p && n-p<350000000ull)||(tap && n-tap<2000000000ull)){
            if(!p || n-p>=350000000ull) LOG("[quest432] confirm detected via %s\n",drawn?"highlight":"cursor");
            atomic_store(&q428_prompt,n);
        }
    }
}
static _Atomic int home433,modal436;
static bool menu_recent(_Atomic uint64_t *,uint64_t);
bool menuptr_choice513(void);
static _Atomic uint64_t palico_seen527,palico_palette_seen527;
static _Atomic unsigned palico_epoch527;
static _Atomic uint64_t palico_view_since527;
bool palico_active527(void){return menu_recent(&palico_seen527,plat_now_ns());}
unsigned palico_epoch_get527(void){return atomic_load(&palico_epoch527);}
bool palico_color527(void){return menu_recent(&palico_palette_seen527,plat_now_ns());}
static void palico_board527(Cpu *c){
    uint32_t obj=c->r[0];
    static uint32_t owner,major,sub,stage;
    uint32_t a=LD32(obj+0x3c),b=LD32(obj+0x48),d=LD32(obj+0x4c);
    if(owner!=obj || major!=a || sub!=b || stage!=d){
        atomic_fetch_add(&palico_epoch527,1);
        atomic_store(&palico_view_since527,plat_now_ns());
        owner=obj;major=a;sub=b;stage=d;
    }
    atomic_store(&palico_seen527,a>=1 && a<=4?plat_now_ns():0);
    fnhook_call_original(c,0x946050u);
}

static _Atomic uint64_t equipment487_seen,recruit489_seen,instructor490_seen;
static _Atomic uint64_t appearance449_seen;
bool appearance449_transition(void){
    uint64_t seen=atomic_load(&appearance449_seen);
    return seen && plat_now_ns()-seen<350000000ull;
}
static _Atomic bool npc_dialogue;
// These item-box handlers run throughout their screen, including frames where
// the native input branch does not update a cursor.
static _Atomic uint64_t box_materials_ns, box_pigment_ns, box_supply_ns;
static _Atomic uint64_t box_submenu_ns, pigment_palette_ns, appearance_palette_ns;
static _Atomic uint64_t armor450_ns;
static _Atomic int pigment_target = -1;

static bool menu_recent(_Atomic uint64_t *seen, uint64_t now) {
    uint64_t stamp = atomic_load(seen);
    return stamp && now - stamp < OPEN_NS;
}

void menuptr_npc_dialogue(bool active) {
    atomic_store(&npc_dialogue,active);
}

bool menuptr_footer_mode(int mode) {
    return mode==6 || mode==7 || (mode>=11 && mode<=15);
}
// Read the box controller AFTER it processes A/B. The cursor can still
// describe the outgoing panel, or be absent until the next input tick.
static _Atomic int decoration454_stage,decoration454_request;
static _Atomic uint64_t decoration454_seen;
static _Atomic int box453_layout;
static _Atomic uint64_t box453_seen;
static int box453_classify(uint32_t box){
    uint32_t state=LD32(box+0x40);
    if(state==4)state=LD32(box+0xc4); // PLUS view retains the underlying panel
    if(state==1)return 5;
    if(state!=3)return 0;
    switch(LD32(box+0x74)){
    case 1:return LD32(box+0x44)==3?23:0;
    case 0:return 11; // pouch, quantity selection and destination preview
    case 2:return LD32(box+0x54)==1?5:LD32(box+0x54)==2?13:0;
    case 3:
        if(LD32(box+0x4c)==0)return 5;
        return LD32(box+0x78)==1?0:21; // recipe list has its own handler
    case 4:return LD32(box+0x60)==1?5:0;
    case 5:{
        if(LD32(box+0x58)==1)return 5;
        if(LD32(box+0x58)!=2)return 0;
        switch(LD32(box+0x84)){
        case 2:if(LD32(box+0x88)==1 || LD32(box+0x88)==2)return 14;
            return 6;
        case 0:case 3:case 4:case 5:return 6;
        case 1:return 19;
        }
        break;
    }
    case 6:return LD32(box+0x5c)==1?5:0;
    case 7:return 15; // hunter styles and arts
    case 8:return 22; // item delivery
    }
    return 0;
}
static void box453_update(Cpu *c){
    uint32_t box=c->r[0];
    bool closing=LD32(box+0x40)==2;
    fnhook_call_original(c,0x913db8u);
    int layout=closing?0:box453_classify(box);
    if(layout!=atomic_load(&box453_layout)){
        LOG("[box453] layout=%d\n",layout);
        atomic_store(&box453_layout,layout);
    }
    atomic_store(&box453_seen,layout?plat_now_ns():0);
}
static int box453_current(void){
    return menu_recent(&box453_seen,plat_now_ns())?atomic_load(&box453_layout):0;
}
static bool counter461_active(void){
    uint64_t seen=atomic_load(&q428_counter);
    return seen && plat_now_ns()-seen<350000000ull && !box453_current();
}
static _Atomic uint64_t cannon465,keeper465;
static _Atomic uint32_t keeperPage466;
static _Atomic uint64_t quantity468,transfer470,training470;
static _Atomic int training470_request;
bool keeper470_transfer(void){return menu_recent(&transfer470,plat_now_ns());}
bool keeper470_training(void){return menu_recent(&training470,plat_now_ns());}
void keeper470_adjust(int row,int direction){
    if(row>=0 && row<=1 && direction)atomic_store(&training470_request,1+row*2+(direction>0));
}
bool keeper468_quantity(void){return menu_recent(&quantity468,plat_now_ns());}
uint32_t keeper466_cursor(void){return atomic_load(&keeperPage466);}
void cannon465_seen(void){atomic_store(&cannon465,plat_now_ns());}
extern bool expedition_layout704(void);
int quest428_mode(void) {
    if(expedition_layout704())return 24;
    if(palico_active527() && !menuptr_choice513())return 26;
    if(counter461_active()){
        uint64_t p=atomic_load(&q428_prompt);
        if(p && plat_now_ns()-p<OPEN_NS)return 2;
        if(atomic_load(&home433)==8)return 8;
        return atomic_load(&q428_list)?3:1;
    }
    if(atomic_load(&modal436))return 10;
    int home=atomic_load(&home433);
    uint64_t prompt=atomic_load(&q428_prompt);
    if(prompt && plat_now_ns()-prompt<OPEN_NS)return home?10:2;
    uint64_t now=plat_now_ns();
    int layout=box453_current();
    if(menu_recent(&equipment487_seen,now))return 7;
    if(layout==23)return 23;
    if(layout==13 || layout==15 || layout==22 || layout==11 || layout==21)return layout;
    if(layout==14)return 14;
    if(layout==5)return 5;
    if(layout==6)return home==14?14:6;
    if(layout==19)return 19;
    if(menu_recent(&appearance_palette_ns,now))return 18;
    if(menu_recent(&box_pigment_ns,now))return 16;
    if(menu_recent(&box_supply_ns,now))return 15;
    if(menu_recent(&box_submenu_ns,now) && (!home || home==5))return 21;
    if(menu_recent(&box_materials_ns,now) && (!home || home==5))return 12;
    if(menu_recent(&cannon465,now))return 25;
    if(menu_recent(&recruit489_seen,now) || menu_recent(&instructor490_seen,now))return 24;
    if(home)return home;
    if(menu_recent(&keeper465,now))return 24;
    if(atomic_load(&npc_dialogue) && !menuptr_cursor_ran(200000000ull))return 17;
    uint64_t t=atomic_load(&q428_counter);
    uint64_t p=atomic_load(&q428_prompt), tap=atomic_load(&q432_pick);
    if(p && now-p<OPEN_NS)return 2;
    if(t && (now-t<350000000ull || (tap && now-tap<850000000ull)))
        return atomic_load(&q428_list)?3:1;
    return 0;
}
bool menuptr_panel_zoom(int mode){
    return mode==6 || mode==11 || mode==12 || mode==13 || mode==19 || mode==21;
}
void menu433_map(int mode,bool left,float m[4]){
    float a=g_render_aspect>0?g_render_aspect:16.f/9;
    float sx=fminf(1,(16.f/9)/a),sy=fminf(1,a/(16.f/9));
    // Fit in logical picture units, reserving the help strip and an outer margin.
    float width=1280.f/sx, height=720.f/sy;
    // Determine this before rendering so the first visible frame has its final size.
    if(mode==1 || mode==2 || mode==3 || mode==4 || mode==8 || mode==10 || mode==26){
        m[0]=sx;m[1]=640*(1-sx);m[2]=sy;m[3]=360*(1-sy);return;
    }
    if(mode==24){
        float k=fminf(1.075f,(width-4)/1252.f);
        m[0]=sx*k;m[1]=640*(1-m[0]);
        m[2]=sy*k;m[3]=360-220*sy-140*sy*k;
        return;
    }
    float zoom=mode==9?1.40f:mode==5?1.15f:mode==7?1.08f:1.12f;
    float ax=mode==7?640:((mode==13 || left)?18:1262),ay=mode==9?702:mode==7?16:48;
    float room=mode==9?150:mode==7?534:mode==6?498:534;
    float extent=mode==9?106:mode==4?322:mode==5?466:mode==7?484:457;
    float span=mode==7?1256:mode==6?418:mode==5?570:mode==4?328:174;
    zoom=fminf(zoom,fminf((width-20)/span,fminf(room,(height-24))/extent));
    m[0]=zoom*sx;m[1]=640+(ax-640)*sx-ax*m[0];
    m[2]=zoom*sy;m[3]=360+(ay-360)*sy-ay*m[2];
}
static void counter435_map(float a,float hud,float m[4]){
    if(!(a>0))a=16.f/9;
    float base=16.f/9;
    m[0]=fminf(1,base/a);
    m[1]=640*(1+fminf(a,fmaxf(base,hud))/a)-1280*m[0];
    m[2]=fminf(1,a/base);m[3]=360*(1-m[2]);
}
#include "../village_touch512.h"
#include "../smith_layout550.h"
static _Atomic uint64_t smith_seen550;
bool smith_active550(void){
    uint64_t seen=atomic_load(&smith_seen550),now=plat_now_ns();
    return seen && now>=seen && now-seen<150000000ull && g_town_ns;
}
bool menuptr_dialogue518(void);
unsigned menuptr_list518(void);
bool meal519(void);
unsigned ingredients542(void);
int quantity_panel520(void);
bool weapon_guide559(void);
bool menuptr_screen_map(float m[4]) {
    if(weapon_guide559() && !menuptr_choice513()){guide_map559(g_render_aspect,m);return true;}
    if(palico_active527() && !menuptr_choice513()){menu433_map(26,false,m);return true;}
    if(quantity_panel520()){village_map517(g_render_aspect,true,m);return true;}
    if(menuptr_dialogue518()){dialogue518(g_render_aspect,m);return true;}
    if(meal519() || ingredients542()){meal_map519(g_render_aspect,m);return true;}
    if(smith_active550() && !menuptr_choice513() && !prompt_active529()){
        smith_map550(g_render_aspect,1,m);return true;
    }
    unsigned list519=menuptr_list518();
    if(list519==0x8e563c || list519==0x8e46f0){village_map517(g_render_aspect,false,m);return true;}
    extern bool menuptr_village_panel516(void);
    if(menuptr_village_panel516()){
        village_map517(g_render_aspect,true,m);return true;
    }
    extern bool menuptr_town_modal512(void);
    if(menuptr_frontend() || menuptr_town_modal512()) {
        float a=g_render_aspect>0?g_render_aspect:16.f/9;
        m[0]=fminf(1,(16.f/9)/a);m[1]=640*(1-m[0]);
        m[2]=fminf(1,a/(16.f/9));m[3]=360*(1-m[2]);
        return true;
    }
    int mode=atomic_load(&home433);
    int q=quest428_mode();
    if(menuptr_panel_zoom(q)){
        MenuGeom g;bool left=menuptr_geometry(&g) && g.x<640;
        menu433_map(q,left,m);return true;
    }
    if(q==24){menu433_map(24,false,m);return true;}
    if(q==5){menu433_map(q,true,m);return true;}
    if(q==14){menu433_map(14,false,m);return true;}
    if(q!=24 && q!=2 && q!=10 && (q==8 || q>=11)){
        float a=g_render_aspect>0?g_render_aspect:16.f/9;
        m[0]=fminf(1,(16.f/9)/a);m[1]=640*(1-m[0]);m[2]=fminf(1,a/(16.f/9));m[3]=360*(1-m[2]);
        return true;
    }
    if(q!=1 && q!=3 && q!=2 && q!=10 && q!=24 && mode){menu433_map(mode,mode==5,m);return true;}
    if(q==1 || q==3){
        counter435_map(g_render_aspect,g_ui_anchor_aspect,m);
        return true;
    }
    if(q==2 || q==10){
        float a=g_render_aspect>0?g_render_aspect:16.f/9;
        m[0]=fminf(1, (16.f/9)/a); m[1]=640-312*m[0];
        m[2]=fminf(1, a/(16.f/9)); m[3]=360-650*m[2];
        return true;
    }
    pthread_mutex_lock(&g_map_lock);
    bool fresh = g_map_ns && plat_now_ns() - g_map_ns < LIVE_NS;
    if (fresh) memcpy(m, g_map, sizeof g_map);
    pthread_mutex_unlock(&g_map_lock);
    return fresh;
}

// ---- the cursors
// (col, cols 0: none; fixed: that many cells, no rows / page fields; masks: the step bits are the update's r2 (back) /
// r3 (on), not Up / Down)
typedef struct { uint32_t fn, row, rows, page, pages, total, col, cols; int fixed; bool masks; } Layout;
static const Layout LIST = {FN_CURSOR_UPDATE, 0xd, 0xe, 0x10, 0x12, 0x14, 0, 0, 0, false};
static const Layout GRID = {FN_GRID_UPDATE, 0x15, 0x17, 0x18, 0x1a, 0x1c, 0x14, 0x16, 0, false};
static const Layout GRID2 = {FN_GRID_UPDATE2, 0x15, 0x17, 0x18, 0x1a, 0x1c, 0x14, 0x16, 0, false};
// A two-way choice (the Yes / No of a prompt, "Create a character with these settings?"): 0x74fbb0(choice, pad bits,
// back mask, on mask) with the choice a byte (0 the first, 1 the second); A picks it (returns 1 / 2), B moves to the
// second and then cancels, the masks (Left 0x80 / Right 0x20 from the prompt's 0x84bd18) move between them
#define FN_CHOICE_UPDATE 0x74fbb0u
static _Atomic uint64_t options567_seen;
bool options567_active(void){
    uint64_t t=atomic_load(&options567_seen);
    return t && plat_now_ns()-t<OPEN_NS;
}
static _Atomic uint32_t front_choice507;
static const Layout CHOICE = {FN_CHOICE_UPDATE, 0, 0, 0, 0, 0, 0, 0, 2, true};
static const Layout CHOICE_ALT513 = {0x74fd94u, 0, 0, 0, 0, 0, 0, 0, 2, true};
static _Atomic uint64_t choice513_seen;
static _Atomic uint32_t choice513_lr;
bool menuptr_choice513(void){
    uint64_t seen=atomic_load(&choice513_seen);
    return seen && plat_now_ns()-seen<150000000ull;
}
static int page_of(uint32_t cur, const Layout *L) { return L->fixed ? 0 : LD16(cur + L->page); }
static int pages_of(uint32_t cur, const Layout *L) { return L->fixed ? 1 : LD16(cur + L->pages); }

#define MAX_CURSORS 16
// A cursor is open while its update runs. Some menus run it only when a button is pressed (character creation's grids):
// those count as open while the renderer sees their highlight where their geometry puts it (bar_ns, menulearn.c), and for
// learning for LEARN_NS after it ran; a cursor that ran within FRESH_NS of its last run is the same opening of its menu.
#define LEARN_NS  3000000000ull
#define FRESH_NS  3000000000ull
#define REOPEN_NS 100000000ull   // (a pause this long, with another menu stepping meanwhile, is a new opening too)
#define RECENT_NS 30000000000ull  // (the renderer looks for the highlights of menus seen this lately)
typedef struct {
    uint32_t lr;
    uint64_t seen_ns, appeared_ns, moved_ns, since;  // since: presented frame its cell / page last changed (or it appeared)
    uint64_t bar_ns;                                 // when the renderer last saw its highlight where it should be
    uint64_t shown_ns;                               // ... when that highlight came (back) on screen after a while away
    int row, col, cells, cols, page, pages;          // cells: on its page now
    bool known;                                      // its cells' places are known
} Cursor;
static Cursor g_cursors[MAX_CURSORS];
static pthread_mutex_t g_cur_lock = PTHREAD_MUTEX_INITIALIZER;
enum { MIX_START_RELEASE, MIX_HOLD, MIX_RESULT_RELEASE, MIX_RESULT_PRESS, MIX_EXIT_RELEASE, MIX_EXIT_PRESS };
// The result waits for A without updating a cursor. Keep it alive from its own update, not an old menu timeout.
static struct {
    uint32_t box, helper;
    int state, recipe;
    uint64_t seen_ns;
    Cursor cursor;
    MenuGeom geometry, pause_geometry;
    bool ready, confirm;
    bool repeat, started;
    int phase;
    uint64_t repeat_ns, phase_ns;
} g_mix_result;
static int cursor_cells(uint32_t lr) {  // (its cells now; 0: not seen)
    int n = 0;
    pthread_mutex_lock(&g_cur_lock);
    for (int i = 0; i < MAX_CURSORS; i++)
        if (g_cursors[i].lr == lr && g_cursors[i].seen_ns) n = g_cursors[i].cells;
    pthread_mutex_unlock(&g_cur_lock);
    return n;
}
static atomic_uint g_target_lr;    // the menu a target is for
static atomic_int g_target = -1;   // the cell asked for (-1 none)
static atomic_bool g_click;        // ... and picked: Confirm once it is selected
static atomic_bool g_confirm;      // a picked cell is selected now: the host presses Confirm
static atomic_uint g_page_lr;      // a page to turn: the menu, and which way (> 0 next)
static atomic_int g_page_dir;
static atomic_ullong g_asked_ns;   // when the last jump or page was asked for
static _Atomic float g_target_gx = -1.0f, g_target_gy = -1.0f;  // where the pointer was (layout), -1: not by the pointer
static atomic_ullong g_nudge_ns;   // when the host last nudged (pressed Down for a quiet cursor)
#define ASK_NS 400000000ull
static int g_probe = -1;

// (g_cur_lock held) the open cursor that last moved or appeared, of those whose cells are known (for the pointer: open,
// or its highlight seen; RECENT: seen lately at all, for the renderer to look for) or of those with more than one cell
// (for learning: a section bar's one row never moves)
enum { PICK_POINTER, PICK_LEARN, PICK_RECENT };
static bool counter435(uint32_t lr){
    return lr==CALL_QUEST_RANK || lr==CALL_QUEST_STARS || lr==CALL_QUEST_LIST ||
           lr==CALL_TRAINING_LIST || lr==CALL_TRAINING_TYPE || (lr && lr==atomic_load(&training434));
}
// A frame-only grid hit must not revive the box under a newer menu or prompt.
// Both replace states run a passive two-row cursor before the real grid.
static bool swapAux464(uint32_t lr){
    return lr==0x920cb0u || lr==0x924e40u || lr==0x924d78u;
}
static bool keeper464(uint32_t lr){
    switch(lr){
    case 0x911c38:case 0x911db4:case 0x912038:case 0x91204c:case 0x912240:return true;
    case 0x9756a4:case 0x974fdc:case 0x975130:case 0x975458:
    case 0x96f0d0:case 0x971328:case 0x971fcc:case 0x972084:
    case 0x972c40:case 0x972cf8:case 0x973e54:case 0x974130:return true;
    case 0x9614c8:case 0x962b1c:case 0x965528:case 0x966238:case 0x96650c:
    case 0x967b2c:case 0x967d28:case 0x969bf0:case 0x96a428:case 0x96a4ac:
    case 0x96a508:case 0x96a794:case 0x96a7f8:case 0x96b9c4:case 0x96bc7c:
    case 0x9a08a4:case 0x9a1714:case 0x9a1858:case 0x9a18a4:case 0x9a190c:
    case 0x9a29ac:case 0x9a3030:case 0x9a4bec:case 0x9a4ce0:case 0x9a4e90:
    case 0x8e0024:case 0x8df610:case 0x8df680:case 0x8dd480:case 0x95ebc0:case 0x9600e0:case 0x9607dc:
    case 0x9617a8:case 0x963710:case 0x967514:case 0x9693a0:
    case 0x96a2a4:case 0x96a86c:case 0x96af8c:case 0x96b6e8:
    case 0x99ec4c:case 0x99fb3c:case 0x9a0298:case 0x9a1134:
    case 0x9a6140:case 0x9a65b8:case 0x9a6b68:case 0x9a7304:case 0x9a7848:
    case 0x3b6278:case 0x98a85c:case 0x98b9d4:case 0x98c0cc:
    case 0x3b4420:case 0x3b6110:case 0x3b7d88:case 0x3b8514:
    case 0x8ddfb4:case 0x8de010:case 0x966068:case 0x964918:case 0x964b48:
    case 0x9a1384:case 0x9a34ec:case 0x9a36d0:return true;
    default:return false;
    }
}
static bool gridBehind436(const Cursor *grid,uint64_t now){
    if(grid->cols!=10 || grid->pages<2)return false;
    for(int j=0;j<MAX_CURSORS;j++){
        const Cursor *c=&g_cursors[j];
        if(!c->lr || c==grid || swapAux464(c->lr))continue;
        if(c->lr==0x926cf4u && c->seen_ns>grid->seen_ns)return true;
        if(c->lr==0x904974u && c->bar_ns>grid->seen_ns && now-c->bar_ns<OPEN_NS)return true;
        if(c->lr>=0x910000u && c->lr<0x930000u && c->cols==1 &&
           c->seen_ns>grid->seen_ns && now-c->seen_ns<OPEN_NS)return true;
    }
    return false;
}
// The comparison panel can reappear much later than the equipment grid.
// Only prefer a running grid, never a cached highlight behind a dialog.
static Cursor *gear474(uint64_t now){
    Cursor *grid=NULL;
    for(int i=0;i<MAX_CURSORS;i++){
        Cursor *c=&g_cursors[i];
        if(c->lr==0x904974u && ((c->bar_ns && now-c->bar_ns<OPEN_NS) ||
           (c->seen_ns && now-c->seen_ns<OPEN_NS)))return NULL;
        if(c->lr==0x920cdcu && c->known && c->cols==10 && c->pages==20 &&
           c->seen_ns && now-c->seen_ns<100000000ull)grid=c;
    }
    if(!grid)return NULL;
    for(int i=0;i<MAX_CURSORS;i++){
        Cursor *c=&g_cursors[i];
        if(c!=grid && c->lr && !swapAux464(c->lr) && c->seen_ns>grid->seen_ns &&
           (c->known || c->lr==0x926cf4u))return NULL;
    }
    return grid;
}
static pthread_mutex_t bounds494_lock=PTHREAD_MUTEX_INITIALIZER;
static float bounds494_rects[256][4];
static int bounds494_count;
static uint64_t bounds494_seen;
void menuptr_bounds494(const float *rects,int count){
    pthread_mutex_lock(&bounds494_lock);
    bounds494_count=count<256?count:256;
    memcpy(bounds494_rects,rects,bounds494_count*sizeof bounds494_rects[0]);
    bounds494_seen=plat_now_ns();
    pthread_mutex_unlock(&bounds494_lock);
}
bool menuptr_outside494(float x,float y){
    // Panel graphics can omit selectable rows (title cards, recoloured bars).
    // An actual menu target always owns the point before outside cancellation.
    if(menuptr_hit(x,y)!=MENUPTR_NONE || menuptr_slider_hit(x,y) ||
       menuptr_slider_panel(x,y))return false;

    pthread_mutex_lock(&bounds494_lock);
    bool outside=bounds494_count>0 && plat_now_ns()-bounds494_seen<OPEN_NS;
    for(int i=0;i<bounds494_count && outside;i++){
        float *r=bounds494_rects[i];
        if(x>=r[0]-8 && x<=r[2]+8 && y>=r[1]-8 && y<=r[3]+8)outside=false;
    }
    pthread_mutex_unlock(&bounds494_lock);
    return outside;
}
static uint32_t point494_lr;
static uint64_t point494_seen;
uint64_t online_board_epoch715(void){
    uint64_t now=plat_now_ns(),board=0;
    pthread_mutex_lock(&g_cur_lock);
    for(int i=0;i<MAX_CURSORS;i++){
        const Cursor *c=&g_cursors[i];
        if(!c->seen_ns || now-c->seen_ns>=150000000ull || c->cols!=1)continue;
        if(c->lr==0x980040u && c->cells==4)board=c->appeared_ns;
    }
    pthread_mutex_unlock(&g_cur_lock);
    return board;
}
void menuptr_focus_point494(float x,float y){
    pthread_mutex_lock(&g_cur_lock);
    uint64_t now=plat_now_ns(),latest=0;uint32_t chosen=0;
    for(int i=0;i<MAX_CURSORS;i++){
        Cursor *c=&g_cursors[i];
        bool family=c->known && c->cols==1 && c->cells>=2 && c->cells<=16;
        if(!family || !c->seen_ns || now-c->seen_ns>=OPEN_NS)continue;
        MenuGeom g;
        if(menuptr_variants(c->lr,&g,1)<1)continue;
        for(int row=0;row<c->cells;row++){
            float x0,y0,x1,y1;
            menuptr_row_rect(&g,row,c->cols,&x0,&y0,&x1,&y1);
            if(x>=x0 && x<x1 && y>=y0 && y<y1 && c->seen_ns>=latest){
                chosen=c->lr;latest=c->seen_ns;
            }
        }
    }
    point494_lr=chosen;point494_seen=now;
    pthread_mutex_unlock(&g_cur_lock);
}
static Cursor *pick(int how) {
    uint64_t now = plat_now_ns(), best_t = 0;
    Cursor *best = NULL;
    if(how==PICK_POINTER && menuptr_choice513())
        for(int i=0;i<MAX_CURSORS;i++)
            if(g_cursors[i].lr==atomic_load(&choice513_lr) &&
               g_cursors[i].seen_ns && now-g_cursors[i].seen_ns<150000000ull)
                return &g_cursors[i];
    if(how==PICK_POINTER && bottom_active520())
        for(int i=0;i<MAX_CURSORS;i++)
            if(g_cursors[i].lr==0x904974 && now-g_cursors[i].bar_ns<OPEN_NS)return &g_cursors[i];
    if(how==PICK_POINTER && point494_lr && now-point494_seen<OPEN_NS)
        for(int i=0;i<MAX_CURSORS;i++)
            if(g_cursors[i].lr==point494_lr && now-g_cursors[i].seen_ns<OPEN_NS)return &g_cursors[i];

    bool result = how == PICK_POINTER && g_mix_result.seen_ns && now - g_mix_result.seen_ns < OPEN_NS &&
                  g_mix_result.state >= 2 && g_mix_result.state <= 4;
    if (result && g_mix_result.ready) best = &g_mix_result.cursor, best_t = best->appeared_ns;
    if(!result && how==PICK_POINTER && quest428_mode()==6){
        Cursor *grid=gear474(now);
        if(grid)return grid;
    }
    if(!result && how==PICK_POINTER && (quest428_mode()==2 || quest428_mode()==10)){
        for(int j=0;j<MAX_CURSORS;j++){
            Cursor *p=&g_cursors[j];
            if(p->lr==0x904974u && now-p->bar_ns<OPEN_NS)return p;
        }
    }
    if(!result && how==PICK_POINTER && quest428_mode() && !atomic_load(&home433)){
        Cursor *active=NULL;
        for(int i=0;i<MAX_CURSORS;i++){
            Cursor *c=&g_cursors[i];
            if(c->lr==0x904974u && now-c->bar_ns<OPEN_NS && now-atomic_load(&q428_prompt)<OPEN_NS)return c;
            if(c->known && counter435(c->lr) &&
               (now-c->seen_ns<OPEN_NS || now-c->bar_ns<OPEN_NS) &&
               (!active || c->seen_ns>active->seen_ns))active=c;
        }
        if(active){
            bool covered=false;
            for(int i=0;i<MAX_CURSORS;i++){
                Cursor *c=&g_cursors[i];
                if(c->lr && !counter435(c->lr) && c->lr!=(CALL_QUEST_LIST|0x80000000u) &&
                   c->cells>=2 && c->seen_ns>active->seen_ns && now-c->seen_ns<OPEN_NS &&
                   c->appeared_ns>active->appeared_ns+100000000ull)covered=true;
            }
            if(!covered)return active;
        }
    }
    for (int i = 0; i < MAX_CURSORS; i++) {
        Cursor *c = &g_cursors[i];
        if (!c->lr) continue;
        if (result && (c->lr == CALL_MIX_LIST || c->lr == CALL_MIX_CONFIRM)) continue;
        bool open = how == PICK_POINTER ? now - c->seen_ns < OPEN_NS || now - c->bar_ns < OPEN_NS
                    : how == PICK_LEARN ? now - c->seen_ns < LEARN_NS
                                        : now - c->seen_ns < RECENT_NS;
        if(open && how==PICK_POINTER && (swapAux464(c->lr) || gridBehind436(c,now)))continue;
        if (!open || (how == PICK_LEARN ? c->cells < 2 : !c->known)) continue;
        // (one known only from its frame on screen, never run, comes last: a small frame's key piece can sit where
        // another screen happens to have a piece too - the Face grid's corner on the Style screen)
        uint64_t t = !c->seen_ns ? 0 : c->moved_ns > c->appeared_ns ? c->moved_ns : c->appeared_ns;
        if (result && t < g_mix_result.cursor.appeared_ns) continue;
        if (!best || t >= best_t) best = c, best_t = t;
    }
    // A screen in front that isn't known - a running cursor of several cells that appeared well after the known one (a
    // prompt over a menu) - takes the mouse back to what it was: the pointer would only miss it, and its click is no
    // button (a right click would be Cancel, while the default keyboard and mouse have Confirm on the right button).
    // (Cursors that appear together - a list and the read-only list beside it - are not in front of each other.)
    if (best && how == PICK_POINTER)
        for (int i = 0; i < MAX_CURSORS; i++) {
            const Cursor *c = &g_cursors[i];
            if (c->lr && !swapAux464(c->lr) && !c->known && c->cells >= 2 && now - c->seen_ns < OPEN_NS && c->appeared_ns > best->appeared_ns + 100000000ull)
                return NULL;
        }
    return best;
}

static bool running(uint32_t lr) {  // its update ran just now
    bool r = false;
    uint64_t now = plat_now_ns();
    pthread_mutex_lock(&g_cur_lock);
    for (int i = 0; i < MAX_CURSORS; i++)
        if (g_cursors[i].lr == lr) r = now - g_cursors[i].seen_ns < 50000000ull;
    pthread_mutex_unlock(&g_cur_lock);
    return r;
}
static bool same_frame(uint32_t a, uint32_t b) {  // the same highlight (layer and sizes)
    MenuGeom x, y;
    if (menuptr_variants(a, &x, 1) < 1 || menuptr_variants(b, &y, 1) < 1 || !x.kw || !y.kw) return false;
    return nearf(x.z, y.z) && fabsf(x.kw - y.kw) < 0.01f && fabsf(x.kh - y.kh) < 0.01f;
}
// (render thread) Of menus with the same frame (look-alikes: Style's grid and character creation's menu), the frame on
// screen is the one's whose cursor ran last: true when another with g's frame ran after g's did (or g's never did)
bool menuptr_frame_taken(const MenuGeom *g) {
    struct { uint32_t lr; uint64_t seen; } o[MAX_CURSORS];
    int n = 0;
    uint64_t own = 0;
    pthread_mutex_lock(&g_cur_lock);
    for (int i = 0; i < MAX_CURSORS; i++) {
        if (!g_cursors[i].lr || !g_cursors[i].seen_ns) continue;
        if (g_cursors[i].lr == g->lr) own = g_cursors[i].seen_ns;
        else o[n].lr = g_cursors[i].lr, o[n].seen = g_cursors[i].seen_ns, n++;
    }
    pthread_mutex_unlock(&g_cur_lock);
    for (int i = 0; i < n; i++) {
        MenuGeom x;
        if (o[i].seen > own && menuptr_variants(o[i].lr, &x, 1) > 0 && x.kw && nearf(x.z, g->z) && fabsf(x.kw - g->kw) < 0.01f &&
            fabsf(x.kh - g->kh) < 0.01f)
            return true;
    }
    return false;
}

void menuptr_bar_seen(uint32_t lr) {
    uint64_t now = plat_now_ns();
    pthread_mutex_lock(&g_cur_lock);
    for (int i = 0; i < MAX_CURSORS; i++)
        if (g_cursors[i].lr == lr) g_cursors[i].bar_ns = now;
    pthread_mutex_unlock(&g_cur_lock);
}

// (render thread) A menu of a small-scale frame shows it exactly on its cell (row, col): open there. A cursor not seen
// yet gets an entry (its cells unknown until it runs: as many as 16 rows of its columns; a cell beyond its real ones
// is given up by the update); a quiet one (not run lately) takes the cell shown.
void menuptr_bar_at(const MenuGeom *g, int row, int col) {
    if (g->cols < 1) return;
    uint64_t now = plat_now_ns();
    q432_seen(g->lr,now,true);
    pthread_mutex_lock(&g_cur_lock);
    Cursor *e = NULL, *oldest = &g_cursors[0];
    for (int i = 0; i < MAX_CURSORS && !e; i++) {
        uint64_t t = g_cursors[i].seen_ns > g_cursors[i].bar_ns ? g_cursors[i].seen_ns : g_cursors[i].bar_ns;
        uint64_t to = oldest->seen_ns > oldest->bar_ns ? oldest->seen_ns : oldest->bar_ns;
        if (g_cursors[i].lr == g->lr) e = &g_cursors[i];
        else if (t < to) oldest = &g_cursors[i];
    }
    if (!e) {
        e = oldest;
        memset(e, 0, sizeof *e);
        e->lr = g->lr, e->cols = g->cols, e->cells = g->cols * 16, e->pages = 1, e->row = row, e->col = col;
        e->appeared_ns = now, e->since = g_present_count;
    }
    bool quiet = now - e->seen_ns > 50000000ull;
    // (seen again after a while is not appearing anew: only its cursor running says that - a stray piece where the frame
    // would be, on another screen, would otherwise make it the newest menu and take the pointer)
    // (the cell shown, for a quiet cursor - not a move: that would make a menu behind a prompt newer than the prompt,
    // and take the pointer from it)
    if (quiet && (e->row != row || e->col != col)) e->row = row, e->col = col, e->since = g_present_count;
    // (quiet, its cells may be another screen's: one call runs three screens of 15, 10 and 7 items, its look-alike one of
    // 2 - the last run's count left the rest of a bigger screen dead. Unknown until it runs: any cell is offered, and the
    // update gives up one beyond the page's last)
    if(quiet && e->cols==10 && e->pages>=2){
        if(row>=10 || gridBehind436(e,now)){pthread_mutex_unlock(&g_cur_lock);return;}
        e->cells=100;
    }else if(quiet && g->lr==0x904974u)e->cells=2;
    else if(quiet && !e->seen_ns)e->cells=e->cols*16;
    if (!e->cols) e->cols = g->cols;
    if (now - e->bar_ns >= OPEN_NS) e->shown_ns = now;
    e->bar_ns = now, e->known = true;
    int cell = e->row * e->cols + e->col;
    pthread_mutex_unlock(&g_cur_lock);
    // (a cursor that doesn't run - a prompt whose own code moves its choice: the host steps it, menuptr_nudge_key - is
    // where a jump wanted it once its highlight is shown there)
    if (quiet && atomic_load(&g_target_lr) == g->lr && atomic_load(&g_target) == cell) {
        atomic_store(&g_target, -1);
        if (atomic_exchange(&g_click, false)) atomic_store(&g_confirm, true);
    }
}

int menuptr_small_geoms(MenuGeom *out, int max) {
    int n = 0;
    pthread_mutex_lock(&g_geom_lock);
    for (int i = 0; i < g_ngeoms && n < max; i++) {
        const MenuGeom *o = &g_geoms[i];
        if (o->kw && o->cols > 0 && fabsf(4.0f * o->kw * o->kh) < 100.0f) out[n++] = *o;
    }
    pthread_mutex_unlock(&g_geom_lock);
    return n;
}

// Two calls whose menus look the same (one geometry each: the same bar, place, steps and columns): character creation's
// grids are run from two calls, three screens each, so a frame on screen is both of theirs; the update that runs takes
// a jump meant for the other
static bool running(uint32_t lr);
static bool same_frame(uint32_t a, uint32_t b);
static bool same_layout(uint32_t a, uint32_t b);
// A jump for menu A while B's update runs instead: B looks like A (the same frame) and A isn't running - the Style
// screen's grid and character creation's menu share frame, place and column step, so the frame on either screen is both
// of theirs. The jump becomes B's, its cell found again from where the pointer was, by B's own geometry.
static void retarget(uint32_t lr, int cols, int cells) {
    uint32_t a = atomic_load(&g_target_lr);
    if (a==0x920cdcu || swapAux464(lr) || running(a) || !same_frame(a, lr)) return;
    float gx = atomic_load(&g_target_gx), gy = atomic_load(&g_target_gy);
    if (gx < 0) {  // (not by the pointer - the wheel: the same cell, when the two are laid out alike)
        if (same_layout(a, lr)) atomic_store(&g_target_lr, lr);
        return;
    }
    MenuGeom g;
    if (menuptr_variants(lr, &g, 1) < 1) return;
    for (int i = 0; i < cells; i++) {
        float x0, y0, x1, y1;
        menuptr_row_rect(&g, i, cols, &x0, &y0, &x1, &y1);
        if (gx >= x0 && gx < x1 && gy >= y0 && gy < y1) {
            atomic_store(&g_target, i), atomic_store(&g_target_lr, lr);
            return;
        }
    }
    atomic_store(&g_target, -1), atomic_store(&g_click, false);  // (over none of B's cells)
}
static bool same_layout(uint32_t a, uint32_t b) {
    MenuGeom x, y;
    if (menuptr_variants(a, &x, 1) < 1 || menuptr_variants(b, &y, 1) < 1 || !x.kw || !y.kw) return false;
    return nearf(x.z, y.z) && fabsf(x.kw - y.kw) < 0.01f && fabsf(x.kh - y.kh) < 0.01f && nearf(x.x, y.x) && nearf(x.y, y.y) &&
           nearf(x.dx, y.dx) && nearf(x.dy, y.dy) && nearf(x.cdx, y.cdx) && nearf(x.cdy, y.cdy) && x.cols == y.cols;
}

static int cols_of(uint32_t cur, const Layout *L) {
    int n = L->cols ? LD8(cur + L->cols) : 1;
    return n < 1 ? 1 : n;
}
static int cells_now(uint32_t cur, const Layout *L) {  // cells on the cursor's page
    if (L->fixed) return L->fixed;
    int per = LD8(cur + L->rows) * cols_of(cur, L), left = LD16(cur + L->total) - LD16(cur + L->page) * per;
    return left < 0 ? 0 : left < per ? left : per;
}

static uint32_t call1(Cpu *c, uint32_t fn, uint32_t r0) {
    uint32_t saved[16];
    memcpy(saved, c->r, sizeof saved);
    c->r[0] = r0;
    guest_call(c, fn);
    uint32_t v = c->r[0];
    memcpy(c->r, saved, sizeof saved);
    return v;
}

static void probe(Cpu *c, uint32_t cur, uint32_t bits, uint32_t lr, int row0, int col0, const Layout *L) {
    static struct { uint32_t cur, lr; int row, col, cnt, page; } last[32];  // (per call: menus run several at once)
    static int next;
    int row = LD8(cur + L->row), col = L->col ? LD8(cur + L->col) : 0, cnt = L->fixed ? L->fixed : LD8(cur + L->rows);
    int page = page_of(cur, L);
    int k = -1;
    for (int i = 0; i < 32 && k < 0; i++)
        if (last[i].lr == lr) k = i;
    if (k >= 0 && last[k].cur == cur && last[k].row == row && last[k].col == col && last[k].cnt == cnt && last[k].page == page)
        return;
    if (k < 0) k = next++ % 32, last[k].lr = lr;
    LOG("[menuptr] %s %08x from %08x row %d -> %d of %d, column %d -> %d of %d, page %d / %u, %u items, bits %08x%s\n",
        L->col ? "grid" : L->fixed ? "choice" : "cursor", cur, lr, row0, row, cnt, col0, col, cols_of(cur, L), page,
        pages_of(cur, L), L->fixed ? L->fixed : LD16(cur + L->total), bits, known(lr) ? " (known)" : "");
    last[k].cur = cur, last[k].row = row, last[k].col = col, last[k].cnt = cnt, last[k].page = page;
}

// A list widget that runs the list cursor itself: the menus built on it - the Quest Counter's quest list, and 0x8e54b4's -
// are told apart by the widget's caller, which stands for the call. It has two cursors: its list (widget+4, from
// 0x74c4ec: the caller's address) and a second one (widget+0x28, from 0x74c514: the quest's details pages, L / R), which
// gets the caller's address with the top bit set - one id for both made the pointer flip between them every frame
#define FN_LIST_WIDGET 0x74c130u
#define CALL_WIDGET_A  0x74c4ecu
#define CALL_WIDGET_B  0x74c514u
#define WIDGET_SECOND  0x80000000u
static uint32_t g_widget_lr;  // (game thread: the caller of the widget running now)
static void list_widget(Cpu *c) {
    uint32_t saved = g_widget_lr;
    g_widget_lr = c->r[14] & ~1u;
    fnhook_call_original(c, FN_LIST_WIDGET);
    g_widget_lr = saved;
}

// The same mix helper also opens other screens' prompts; only Combo List has the fixed popup above.
#define FN_MIX_UPDATE   0x38b034u
#define CALL_MIX_CURSOR 0x38b0fcu
#define FN_MIX_HELD     0x38b6b4u  // helper's original menu-held getter
static uint32_t g_mix_lr;
static void mix_update(Cpu *c) {
    uint32_t saved = g_mix_lr;
    g_mix_lr = c->r[14] & ~1u;
    fnhook_call_original(c, FN_MIX_UPDATE);
    g_mix_lr = saved;
}

// Two list cursors that make one grid: one picks the row (Up / Down), the other the column (Left / Right) - the World Map's
// 2 x 4 destinations. The row cursor's call is the menu (its cells are rows x columns, its column the other cursor's);
// the column cursor only reports its column and takes the column of a jump, and is never a menu of its own.
#define CALL_WORLD_ROWS 0x993d04u
#define CALL_WORLD_COLS 0x993d2cu
typedef struct { uint32_t row_lr, col_lr; int cols; } Linked;
static const Linked linked[] = {{CALL_WORLD_ROWS, CALL_WORLD_COLS, 4}};
#define NLINKED (sizeof linked / sizeof *linked)
static _Atomic int g_link_col[NLINKED];
static int linked_by(uint32_t lr, bool col) {
    for (unsigned i = 0; i < NLINKED; i++)
        if ((col ? linked[i].col_lr : linked[i].row_lr) == lr) return (int)i;
    return -1;
}

static _Atomic uint64_t count518_seen;
static _Atomic uint64_t g_any_cursor_ns;  // when any cursor of the four classes last ran (a menu is up)
bool menuptr_cursor_ran(uint64_t within_ns) {
    uint64_t t = atomic_load(&g_any_cursor_ns);
    return t && plat_now_ns() - t < within_ns;
}
static _Atomic uint64_t connection_cursor540;
bool connection_live540(void){
    uint64_t seen=atomic_load(&connection_cursor540),now=plat_now_ns();
    return seen && now>=seen && now-seen<180000000ull;
}
// Independent detail cursors. Deliver the direction only to this cursor:
 // the same R button at screen level sells the selected talisman.
static _Atomic uint64_t detail_seen541[4], detail_step541;
static int detail_kind541(uint32_t lr){
    switch(lr){
    case 0x921804:return 1;
    case 0x920cb0:case 0x924d78:case 0x924e40:case 0x925544:
    case 0x923f3c:case 0x921af8:return 2;
    case 0x7aaf70:return 3;
    default:return 0;
    }
}
int detail_live541(void){
    uint64_t now=plat_now_ns();
    for(int i=3;i>0;i--){
        uint64_t t=atomic_load(&detail_seen541[i]);
        if(t && now>=t && now-t<180000000ull)return i;
    }
    return 0;
}
void detail_swipe541(int kind,int dir){
    if((kind==1 || kind==2) && dir && kind==detail_live541())
        atomic_store(&detail_step541,(plat_now_ns()&~7ull)|(kind<<1)|(dir>0));
}
static void detail_update541(Cpu *c,uint32_t lr,uint32_t cur){
    int kind=detail_kind541(lr);
    if(!kind)return;
    uint64_t now=plat_now_ns();
    uint64_t last=atomic_exchange(&detail_seen541[kind],now);
    uint64_t step=atomic_load(&detail_step541);
    if(kind==3){atomic_store(&detail_step541,0);return;}
    if(!step || ((step>>1)&3)!=kind || !atomic_compare_exchange_strong(&detail_step541,&step,0))return;
    if(!last || now-last>=180000000ull || now-(step&~7ull)>=150000000ull || detail_live541()!=kind)return;
    uint32_t prev=0x80000,next=0x20000;
    palico_keys527(LD32(cur+0x18),&prev,&next);
    if(!prev || !next)return;
    c->r[1]=(c->r[1]&~(prev|next))|((step&1)?next:prev);
}
// A separate epoch keeps a touch on one hunter screen out of its successor.
static _Atomic uint64_t hunter_seen548,hunter_adjust_until548;
static _Atomic unsigned hunter_epoch548;
static _Atomic int hunter_mode_value548,hunter_row_value548,hunter_adjust548;
int hunter_mode548(void) {
    uint64_t now=plat_now_ns(),seen=atomic_load(&hunter_seen548);
    return seen && now>=seen && now-seen<180000000ull?atomic_load(&hunter_mode_value548):0;
}
unsigned hunter_epoch_get548(void) {return atomic_load(&hunter_epoch548);}
void hunter_change548(int row,int dir) {
    if(hunter_mode548()!=2 || row<0 || row>2 || !dir)return;
    menuptr_select(row,false);
    atomic_store(&hunter_adjust_until548,plat_now_ns()+400000000ull);
    atomic_store(&hunter_adjust548,1+row*2+(dir>0));
}
static void hunter_cursor548(Cpu *c,uint32_t lr,uint32_t cur) {
    uint64_t now=plat_now_ns();
    int mode=hunter_kind548(lr);
    if(mode) {
        int old=hunter_mode548();
        if(old!=mode) {
            atomic_fetch_add(&hunter_epoch548,1);
            atomic_store(&hunter_adjust548,0);
        }
        atomic_store(&hunter_mode_value548,mode);
        atomic_store(&hunter_seen548,now);
        if(mode==2)atomic_store(&hunter_row_value548,LD8(cur+0xd));
    }
    // Only the preference value cursor receives a queued Left/Right input.
    if(lr==0x996628u) {
        int request=atomic_load(&hunter_adjust548);
        if(!request)return;
        if(hunter_mode548()!=2 || now>=atomic_load(&hunter_adjust_until548)) {
            atomic_store(&hunter_adjust548,0);return;
        }
        if(atomic_load(&hunter_row_value548)!=(request-1)/2)return;
        uint32_t prev=0,next=0;
        palico_keys527(LD32(cur+0x18),&prev,&next);
        if(!prev || !next) {atomic_store(&hunter_adjust548,0);return;}
        if(atomic_compare_exchange_strong(&hunter_adjust548,&request,0))
            c->r[1]=(c->r[1]&~(prev|next))|((request-1)%2?next:prev);
    }
}
static void cursor_update_as(Cpu *c, const Layout *L) {
    uint32_t cur = c->r[0], lr = c->r[14] & ~1u;
    atomic_store(&g_any_cursor_ns, plat_now_ns());
    hunter_cursor548(c,lr,cur);
    if(lr==0x8f4598u || lr==0x8f52ccu)atomic_store(&smith_seen550,plat_now_ns());
    if(lr==0x917e50 || lr==0x76ae04 || lr==0x9238c0 || lr==0x9239cc)
        atomic_store(&appearance449_seen,plat_now_ns());
    // Known menu calls identify the layout before the render thread sees any pieces.
    switch(lr) {
    case 0x98a85c: case 0x98b9d4: atomic_store(&home433,4); break;
    case 0x914024: case 0x917904: case 0x917b60: case 0x917e50:
    case 0x9180dc: case 0x91834c: atomic_store(&home433,5); break;
    default: break;
    }

    if ((lr == CALL_WIDGET_A || lr == CALL_WIDGET_B) && g_widget_lr) lr = g_widget_lr | (lr == CALL_WIDGET_B ? WIDGET_SECOND : 0);
    if(counter461_call(lr)){
        atomic_store(&q428_counter,plat_now_ns());
        atomic_store(&home433,lr==CALL_TRAINING_LIST || lr==CALL_TRAINING_TYPE || lr==atomic_load(&training434)?8:0);
        atomic_store(&modal436,0);
    }
    if(lr==CALL_QUEST_RANK || lr==CALL_QUEST_STARS || lr==CALL_QUEST_LIST || lr==0x904974u)
        q432_seen(lr,atomic_load(&g_any_cursor_ns),false);
    if (lr == CALL_MIX_CURSOR && g_mix_lr == CALL_MIX_CONFIRM) lr = g_mix_lr;
    // (the host's nudge - a short Down that makes a quiet cursor run - never moves anything itself: a jump puts its own
    // step in, and with none, or for another menu than the one that runs, it would walk the selection down)
    if (plat_now_ns() - atomic_load(&g_nudge_ns) < 150000000ull) c->r[1] &= ~BIT_DOWN;
    int lc = L->col ? -1 : linked_by(lr, true);
    if (lc >= 0) {  // (a linked pair's column cursor: the column of a jump for its row cursor's menu, as one step)
        const Linked *k = &linked[lc];
        int col0 = LD8(cur + L->row), target = atomic_load(&g_target);
        if (atomic_load(&g_target_lr) == k->row_lr && target >= 0) {
            int tc = target % k->cols;
            c->r[1] &= ~(BIT_UP | BIT_DOWN | BIT_LEFT | BIT_RIGHT);
            if (tc != col0) {
                int from = tc > 0 ? tc - 1 : 1;
                ST8(cur + L->row, (uint8_t)from);
                c->r[1] |= tc > from ? BIT_RIGHT : BIT_LEFT;
            }
        }
        uint32_t bits = c->r[1];
        fnhook_call_original(c, L->fn);
        if (g_probe > 0) probe(c, cur, bits, lr, col0, 0, L);
        atomic_store(&g_link_col[lc], LD8(cur + L->row));
        return;
    }
    int lk = L->col ? -1 : linked_by(lr, false);
    int row0 = LD8(cur + L->row), col0 = L->col ? LD8(cur + L->col) : 0, cols = cols_of(cur, L), cells = cells_now(cur, L);
    if(lr==0x98a85c) atomic_store(&download585,cur==c->r[8]+0x88);
    if (lk >= 0) col0 = atomic_load(&g_link_col[lk]), cols = linked[lk].cols, cells *= cols;
    if(lr==0x3d3648 && cols==1 && cells<=2)
        atomic_store(&connection_cursor540,plat_now_ns());
    int early_mode=0;
        switch(lr){
        case 0x3d3648: case 0x98a85c: case 0x98b9d4:
            if(cells==7) early_mode=4;
            break;
        case 0x914024: case 0x917904: case 0x917b60: case 0x917e50:
        case 0x9180dc: case 0x91834c: early_mode=5;break;
        case 0x915fd8: case 0x916ad8: early_mode=11;break;
        case 0x91b360: case 0x91be0c: case 0x91c128:early_mode=21;break;
        case CALL_BOX_MATERIALS: if(cols==10)early_mode=12;break;
        case 0x919900: case 0x91a020: case 0x91a634: case 0x91a74c: case 0x91ad58:
            early_mode=13;break;
        case CALL_MIX_LIST: case CALL_MIX_CONFIRM: case FN_MIX_LIST_UPDATE:
            if(menu_recent(&box_submenu_ns,plat_now_ns()))early_mode=21;
            break;
        case 0x76ae04: case 0x9238c0: case 0x9239cc: early_mode=14;break;
        case 0x7f9734: early_mode=16;break;
        case 0x7494a0: case 0x749cc8: case 0x749b68: case 0x74972c: early_mode=15;break;
        case 0x9217b8: if(cols==1 && pages_of(cur,L)>1)early_mode=19;break;
        case 0x923f60: case 0x924e64: case 0x925568:
        case CALL_BOX_KINSECT: case 0x920cdc: case 0x8eaedc: case 0x8f5a08: case 0x8f72fc:
        case 0x943854: case 0x94c054: case 0x94c51c: case 0x5853ec:
            if(pages_of(cur,L)==20 && cols==10)early_mode=6;
            break;
        }

    if(preset461_call(lr) && cells==8 && cols==1 && pages_of(cur,L)==5)early_mode=7;
    if(keeper464(lr)){atomic_store(&keeperPage466,lr);early_mode=24;atomic_store(&keeper465,plat_now_ns());}
    if(early_mode)atomic_store(&home433,early_mode);

    if(cells==8 && cols==1 && pages_of(cur,L)==5 && lr>=0x919000 && lr<0x929000)
        atomic_store(&sets434,lr);
    if(lr==CALL_QUEST_RANK && row0==0)atomic_store(&trainUntil434,plat_now_ns()+1800000000ull);
    if(cells==3 && cols==1 && lr!=CALL_QUEST_RANK && lr!=CALL_QUEST_STARS && lr!=CALL_QUEST_LIST &&
       !(lr&WIDGET_SECOND) && ((lr>=0x981e34u && lr<0x984e94u) || lr==atomic_load(&training434) ||
       (lr>=0x970000u && lr<0x990000u && plat_now_ns()<atomic_load(&trainUntil434)))){
        if(atomic_exchange(&training434,lr)!=lr)LOG("[menu434] training %x\n",lr);
        atomic_store(&q428_counter,plat_now_ns());
    }
    if (atomic_load(&g_page_lr) == lr && atomic_load(&g_page_dir)) {  // (the wheel: a page)
        int dir = atomic_exchange(&g_page_dir, 0);
        atomic_store(&g_target, -1), atomic_store(&g_click, false);
        c->r[1] &= ~(BIT_UP | BIT_DOWN | BIT_LEFT | BIT_RIGHT);  // (a nudge's Down: only the page)
        if (L->col) c->r[1] |= call1(c, dir > 0 ? FN_GRID_NEXT : FN_GRID_PREV, cur);
        else if(palico_active527() && lr>=0x946000 && lr<0x958000){
            uint32_t prev=BIT_LEFT,next=BIT_RIGHT;
            palico_keys527(LD32(cur+0x1c),&prev,&next);
            c->r[1] |= dir>0?next:prev;
        }else c->r[1] |= dir > 0 ? BIT_RIGHT : BIT_LEFT;
    } else if (atomic_load(&g_target) >= 0 && atomic_load(&g_target_lr) != lr) {
        retarget(lr, cols, cells);  // (a look-alike runs instead of the menu the jump was for)
    }
    if (atomic_load(&g_target_lr) == lr && !atomic_load(&g_page_dir)) {
        static int steps;  // (updates spent on this target: a cell that can't be reached is given up)
        static int last_target = -1;
        static uint64_t last_request;
        int target = atomic_load(&g_target);
        // (a jump: the steps the pad gives meanwhile - the host's nudge for a cursor that only runs on a press - are left
        // out, also when the target is given up: a cell beyond the page's last, offered while its count was unknown)
        uint32_t back = L->masks ? c->r[2] : BIT_UP, on = L->masks ? c->r[3] : BIT_DOWN;
        if(palico_active527() && lr>=0x946000 && lr<0x958000 && !L->col && !L->masks)
            palico_keys527(LD32(cur+0x18),&back,&on);  // (a choice: its caller's masks)
        if (target >= 0) c->r[1] &= ~(BIT_UP | BIT_DOWN | BIT_LEFT | BIT_RIGHT | back | on);
        uint64_t request = atomic_load(&g_asked_ns);
        if (target != last_target || request != last_request)
            steps = 0, last_target = target, last_request = request;
        // A cursor may already have arrived between host DOWN and UP. Complete
        // that request before the retry limit can discard its confirmation.
        if (target >= 0 && target < cells && target == row0 * cols + col0) {
            pthread_mutex_lock(&g_cur_lock);
            if (atomic_load(&g_target_lr) == lr && atomic_load(&g_target) == target &&
                atomic_load(&g_asked_ns) == request) {
                atomic_store(&g_target, -1);
                if (atomic_exchange(&g_click, false)) atomic_store(&g_confirm, true);
            }
            pthread_mutex_unlock(&g_cur_lock);
            target = -1;
        }
        if (target >= cells || (target >= 0 && ++steps > 4)) {
            LOG("[menuptr] %08x: cell %d given up (cells %d, steps %d, at %d,%d)\n", lr, target, cells, steps, row0, col0);
            atomic_store(&g_target, -1), atomic_store(&g_click, false);
            target = last_target = -1;
        }
        // (the cursor is put beside the target and makes one ordinary step onto it: in a grid the row first, its column
        // left as it is, then the column on the next update - writing both at once let the Style screen's grid take its
        // column back)
        int tr = target >= 0 ? target / cols : 0, tc = target >= 0 ? target % cols : 0, rows = (cells + cols - 1) / cols;
        if (target >= 0 && tr != row0 && rows > 1) {
            MenuGeom g;
            bool across = !L->col && !L->masks && menuptr_geometry(&g) && g.dy == 0 && g.dx != 0;  // (items side by side)
            int from = tr > 0 ? tr - 1 : 1;
            ST8(cur + L->row, (uint8_t)from);
            c->r[1] |= tr > from ? (across ? BIT_RIGHT : on) : (across ? BIT_LEFT : back);
        } else if (target >= 0 && tc != col0 && cols > 1 && lk < 0) {  // (a linked pair: the column cursor's, above)
            int from = tc > 0 ? tc - 1 : 1;
            ST8(cur + L->col, (uint8_t)from);
            c->r[1] |= tc > from ? BIT_RIGHT : BIT_LEFT;
        }
    }
    detail_update541(c,lr,cur);
    uint32_t bits = c->r[1];
    fnhook_call_original(c, L->fn);
    if (g_probe > 0) probe(c, cur, bits, lr, row0, col0, L);
    uint64_t now = plat_now_ns();
    int row = LD8(cur + L->row), col = L->col ? LD8(cur + L->col) : 0, page = page_of(cur, L);
    if (lk >= 0) col = atomic_load(&g_link_col[lk]);
    if(lr==0x9331c0 || lr==0x92e478 || lr==0x92ea4c || lr==0x9336e4)
        atomic_store(&itemParent520,now);
    if(lr==0x9336e4 && cells==3)atomic_store(&count518_seen,now);
    // Missing learned rows should not turn shop tiles into field prompts.
    if(g_town_ns && cols==1 && (lr==0x92de9c || lr==0x92ea4c || lr==0x92e478 ||
        (cells==8 && pages_of(cur,L)==11)))
        atomic_store(&village_list517,plat_now_ns());
    if(lr==0x7e58ec)atomic_store(&options567_seen,now);
    bool is_known = lr==0x98a85c || known(lr) || L->fixed==2 || (!g_town_ns && lr==atomic_load(&front_choice507));
    if(!is_known && cells>0){
        static uint32_t missing491[512];
        static unsigned count491;
        bool reported=false;
        for(unsigned i=0;i<count491;i++)if(missing491[i]==lr){reported=true;break;}
        if(!reported && count491<512){
            missing491[count491++]=lr;
            LOG("[menu491] missing layout cursor=%08x rows=%d cols=%d cells=%d pages=%d row=%d col=%d\n",
                lr,LD8(cur+L->rows),cols,cells,pages_of(cur,L),row0,col0);
        }
    }
    pthread_mutex_lock(&g_cur_lock);
    Cursor *e = NULL, *oldest = &g_cursors[0];
    for (int i = 0; i < MAX_CURSORS && !e; i++) {
        if (g_cursors[i].lr == lr) e = &g_cursors[i];
        else if (g_cursors[i].seen_ns < oldest->seen_ns) oldest = &g_cursors[i];
    }
    bool fresh = !e || now - e->seen_ns >= FRESH_NS;
    // (back after a pause in which another menu that ran stepped or appeared: opened anew, in front of it - a prompt
    // asked again soon after its last answer, over the list a row was just picked in, stayed behind that list for the
    // pointer, and its Yes / No took no clicks)
    if (!fresh && now - e->seen_ns >= REOPEN_NS)
        for (int i = 0; i < MAX_CURSORS && !fresh; i++) {
            const Cursor *o = &g_cursors[i];
            fresh = o != e && o->lr && o->seen_ns && (o->moved_ns > e->seen_ns || o->appeared_ns > e->seen_ns);
        }
    if (!e) e = oldest, e->lr = lr;
    if (fresh) e->appeared_ns = now, e->moved_ns = 0, e->since = g_present_count;
    else if (e->row != row || e->col != col || e->page != page) e->moved_ns = now, e->since = g_present_count;
    e->seen_ns = now, e->row = row, e->col = col, e->page = page, e->pages = pages_of(cur, L), e->known = is_known;
    e->cols = cols_of(cur, L), e->cells = cells_now(cur, L);
    if (lk >= 0) e->cols = linked[lk].cols, e->cells *= linked[lk].cols;
    if (atomic_load(&g_target_lr) == lr && atomic_load(&g_target) == row * e->cols + col) {
        atomic_store(&g_target, -1);
        if (atomic_exchange(&g_click, false)) atomic_store(&g_confirm, true);
    }
    pthread_mutex_unlock(&g_cur_lock);
}
// The item-box subpages can display while their cursor is quiet.
#define BOX_SUBMENU_HOOK(name, address)                                      \
    static void name(Cpu *c) {                                               \
        atomic_store(&box_submenu_ns, plat_now_ns());                         \
        fnhook_call_original(c, address);                                     \
    }
BOX_SUBMENU_HOOK(box_decorations, 0x9201ccu)
// The decoration screen has two independent native lists. Never let a
// release in one list select a cell in the underlying equipment grid.
int decoration454_hit(float x,float y){
    if(!menu_recent(&decoration454_seen,plat_now_ns()))return -1;
    int stage=atomic_load(&decoration454_stage);
    if(stage!=1 && stage!=2)return -1;
    if(x<870 || x>=1262 || y<48 || y>=494)return -1;
    if(x>=1003 && y>=121 && y<211)return 1+(int)(y-121)/30;
    if(y>=262 && y<486)return 10+(int)(y-262)/32;
    if(y>=228 && y<262)return 20;
    return 0;
}
void decoration454_press(int action){
    int stage=atomic_load(&decoration454_stage);
    if(action>0 && (stage==1 || stage==2))
        atomic_store(&decoration454_request,stage*100+action);
}
static void box_kinsect(Cpu *c){
    uint32_t box=c->r[0];
    int stage=LD32(box+0x88);
    static int pending,expected,tries;
    static uint32_t owner,item;
    int req=atomic_exchange(&decoration454_request,0);
    bool same=owner==box && item==LD32(box+0x338) && menu_recent(&decoration454_seen,plat_now_ns());
    owner=box;item=LD32(box+0x338);
    if(!same || stage!=expected || tries<=0)pending=0;
    if(req && same && req/100==stage){pending=req%100;tries=12;}
    uint32_t key=0;
    if(pending && (stage==1 || stage==2)){
        --tries;
        int dest=pending<10?1:2;
        if(pending==20){key=0x1000;pending=0;}
        else if(dest!=stage){
            // A enters the selected socket, B returns to socket selection.
            key=dest==2?0x2000:0x4000;
            expected=dest;
        }else{
            uint32_t cur=box+(stage==1?0x228:0x204);
            int row=pending-(stage==1?1:10),here=LD8(cur+0xd);
            expected=stage;
            if(row<0 || row>=cells_now(cur,&LIST))pending=0;
            else if(here==row){key=0x2000;pending=0;}
            else key=here<row?BIT_DOWN:BIT_UP;
        }
    }else pending=0;
    uint32_t g=LD32(0x1a3931cu),pad=g && !(g&3)?LD32(g):0;
    if(key && pad>=0x08000000u && pad<0xf0000000u && !(pad&3)){
        uint32_t old=LD32(pad+0x6bfc);
        if(!(old&0xf0f0u)){
            ST32(pad+0x6bfc,old|key);
            fnhook_call_original(c,0x921a30u);
            ST32(pad+0x6bfc,old);
        }else{pending=0;fnhook_call_original(c,0x921a30u);}
    }else fnhook_call_original(c,0x921a30u);
    int next=LD32(box+0x88);
    if(next!=atomic_load(&decoration454_stage))
        LOG("[decor454] stage=%d slots=%d rows=%d\n",next,LD8(box+0x236),LD8(box+0x212));
    atomic_store(&decoration454_stage,next);
    atomic_store(&decoration454_seen,plat_now_ns());
}
BOX_SUBMENU_HOOK(box_charm, 0x920ff8u)
BOX_SUBMENU_HOOK(box_replace, 0x924c7cu)
BOX_SUBMENU_HOOK(box_equipment_sale, 0x9254acu)
BOX_SUBMENU_HOOK(box_sell, 0x923ea0u)
BOX_SUBMENU_HOOK(box_register_preset, 0x919a7cu)
BOX_SUBMENU_HOOK(box_move_preset, 0x91a198u)
BOX_SUBMENU_HOOK(box_remove_preset, 0x91a838u)
BOX_SUBMENU_HOOK(box_item_swap, 0x91bbe4u)
BOX_SUBMENU_HOOK(box_item_sell, 0x91c02cu)
#undef BOX_SUBMENU_HOOK

#define FN_PALETTE_UPDATE 0x768790u
#define CALL_PALETTE_PRIMARY 0x91eabcu
#define CALL_PALETTE_SECONDARY 0x91ec80u

int menuptr_pigment_cell(float x, float y) {
    if (menu_recent(&armor450_ns,plat_now_ns())) {
        if(x>=908 && x<1225 && y>=375 && y<443)return 13;
        if(x>=1052 && x<1242 && y>=317 && y<354)return 14;
    } else if (!menu_recent(&pigment_palette_ns, plat_now_ns())) return -1;
    // Presets are three per row, with only Rainbow on row five.
    if (x < 895 || x >= 1242 || y < 112 || y >= 355) return -1;
    int col = (int)(x - 895) / 117, row = (int)(y - 112) / 50;
    int cell = row * 3 + col;
    if (cell >= 13 || x - 895 - col * 117 >= 111 || y - 112 - row * 50 >= 41)
        return -1;
    return cell;
}

bool menuptr_pigment_tap(float x, float y) {
    int cell = menuptr_pigment_cell(x, y);
    if (cell < 0) return false;
    if(cell==13){
        int u=(int)(x-912),v=(int)(y-381);
        cell=1024+(u<0?0:u>313?313:u)+512*(v<0?0:v>58?58:v);
    }
    atomic_store(&pigment_target, cell);
    return true;
}

static void pigment_update(Cpu *c) {
    uint32_t caller = c->r[14] & ~1u, palette = c->r[0];
    bool appearance = caller == 0x91ccccu || caller == 0x91d620u || caller == 0x91df6cu;
    if (appearance) atomic_store(&appearance_palette_ns, plat_now_ns());
    if (appearance || caller == CALL_PALETTE_PRIMARY || caller == CALL_PALETTE_SECONDARY || palico_palette527(caller)) {
        bool cat=palico_palette527(caller);
        if(cat)atomic_store(&palico_palette_seen527,plat_now_ns());
        uint64_t now = plat_now_ns();
        bool presets = !LD8(palette + 0x138) && LD8(palette + 0x8e) == 3 &&
                       (LD32(palette + 0xc4) == 5 || LD32(palette + 0xc4) == 6 ||
                        LD32(palette + 0xc4) == 9 || LD32(palette + 0xc4) == 10 ||
                        LD32(palette + 0xc4) == 11 || LD32(palette + 0xc4) == 12 ||
                        LD32(palette + 0xc4) == 14);
        bool armor=!appearance && (LD32(palette+0xc4)==10 || cat) && LD8(palette+0x8e)==3;
        bool custom=LD8(palette+0x138)!=0;
        static uint32_t owner;
        static int pending=-1;
        if(owner!=palette || !armor || !menu_recent(&armor450_ns,now))pending=-1;
        owner=palette;
        bool active=armor && menu_recent(&armor450_ns,now);
        atomic_store(&armor450_ns,armor?now:0);
        if (active || (presets && menu_recent(&pigment_palette_ns, now))) {
            int cell = atomic_exchange(&pigment_target, -1);
            if(active){
                if(cell>=0)pending=cell;
                cell=pending;pending=-1;
                if(c->r[1]&0xe000u)cell=-1;
                if(cell>=1024 && !custom){
                    pending=cell;c->r[1]|=0x8000u; // Y opens the native picker.
                    cell=-1;
                }else if(cell>=1024){
                    int w=LD32(palette+0xb0)-LD32(palette+0xa8);
                    int h=LD32(palette+0xb4)-LD32(palette+0xac);
                    uint32_t g=LD32(0x1a3cbfcu),pad=g && !(g&3)?LD32(g):0;
                    if(w>=4 && w<=1280 && h>=2 && h<=720 && pad>=0x08000000u && pad<0xf0000000u && !(pad&3)){
                        int x=3+(((cell-1024)%512)*(w-3)+156)/313;
                        int y=2+(((cell-1024)/512)*(h-2)+29)/58;
                        // Native color sampling only runs on a direction edge. Compensate its one-pixel step.
                        uint32_t old=LD32(pad+0x6bfc),repeat=LD32(pad+0x6c34),held=LD32(pad+0x6bf4);
                        ST32(palette+0xa0,x==3?4:x-1);ST32(palette+0xa4,y);
                        ST32(pad+0x6bfc,(old&~0xf0u)|(x==3?0x80u:0x20u));
                        ST32(pad+0x6c34,repeat&~0xf0u);ST32(pad+0x6bf4,0);
                        fnhook_call_original(c,FN_PALETTE_UPDATE);
                        ST32(pad+0x6bfc,old);ST32(pad+0x6c34,repeat);ST32(pad+0x6bf4,held);
                        LOG("[armor450] sample %d,%d bounds %d,%d\n",x,y,w,h);
                        return;
                    }
                    cell=-1;
                }else if(cell==14){
                    if(custom)c->r[1]|=0x2000u;
                    cell=-1;
                }else if(cell>=0 && custom){
                    pending=cell;c->r[1]|=0x4000u;cell=-1;
                }
            }
            if (cell >= 0 && (cell < LD16(palette + 0x94) ||
                (cell == 12 && LD8(palette + 0x137)))) {
                LOG("[pigment442] apply type=%d cell=%d\n", LD32(palette + 0xc4), cell);
                ST8(palette + 0x8c, cell % 3);
                ST8(palette + 0x8d, cell / 3);
                ST16(palette + 0x90, 0);
                ST32(palette + 0xe0, cell);
                c->r[1] = (c->r[1] & ~0xe0f0u) | 0x2000u;
            }
        } else atomic_store(&pigment_target, -1);
        atomic_store(&pigment_palette_ns, presets ? now : 0);
        static int logged_type = -1;
        int type = LD32(palette + 0xc4);
        if (type != logged_type) {
            LOG("[pigment442] type=%d cols=%d count=%d custom=%d enabled=%d\n",
                type, LD8(palette + 0x8e), LD16(palette + 0x94),
                LD8(palette + 0x138), presets);
            logged_type = type;
        }
    }
    fnhook_call_original(c, FN_PALETTE_UPDATE);
}

static void box_materials_update(Cpu *c) {
    atomic_store(&box_materials_ns, plat_now_ns());
    fnhook_call_original(c, FN_BOX_MATERIALS);
}
static void box_pigment_update(Cpu *c) {
    uint64_t start = plat_now_ns();
    atomic_store(&box_pigment_ns, start);
    fnhook_call_original(c, FN_BOX_PIGMENT);
    // The part list shares the palette bounds. Drop stale state on the first list frame.
    if (atomic_load(&armor450_ns)<start)atomic_store(&armor450_ns,0);
    if (atomic_load(&pigment_palette_ns) < start && !atomic_load(&armor450_ns)) {
        atomic_store(&pigment_palette_ns, 0);
        atomic_store(&pigment_target, -1);
    }
}
static void box_supply_update(Cpu *c) {
    atomic_store(&box_supply_ns, plat_now_ns());
    fnhook_call_original(c, FN_BOX_SUPPLY);
}

static void cursor_update(Cpu *c) { cursor_update_as(c, &LIST); }
static void grid_update(Cpu *c) { cursor_update_as(c, &GRID); }
static void grid_update2(Cpu *c) { cursor_update_as(c, &GRID2); }
static void choice_update(Cpu *c) {
    if (!delivery_input771(c)) prompt_input529(c);
    atomic_store(&choice513_lr,c->r[14]&~1u);
    atomic_store(&choice513_seen,plat_now_ns());
    if(!g_town_ns)atomic_store(&front_choice507,c->r[14]&~1u);
    cursor_update_as(c, &CHOICE);
}
static void choice_alt513(Cpu *c){
    if (!delivery_input771(c)) prompt_input529(c);
    atomic_store(&choice513_lr,c->r[14]&~1u);
    atomic_store(&choice513_seen,plat_now_ns());
    cursor_update_as(c,&CHOICE_ALT513);
}

static _Atomic uint64_t box_recipe456_ns;
bool menuptr_box_recipe(void){
    return menu_recent(&box_recipe456_ns,plat_now_ns());
}
static void mix_list_update(Cpu *c) {
    atomic_store(&box_recipe456_ns,(c->r[14]&~1u)==0x917c64u?plat_now_ns():0);
    if ((c->r[14] & ~1u) == 0x917c64u)
        atomic_store(&box_submenu_ns, plat_now_ns());
    uint32_t box = c->r[0];
    fnhook_call_original(c, FN_MIX_LIST_UPDATE);
    int state = LD8(box + 0x80);
    uint32_t helper = LD32(box + 4);
    int recipe = LD16(box + 0x14 + LIST.page) * LD8(box + 0x14 + LIST.rows) + LD8(box + 0x14 + LIST.row);
    // The native helper owns availability; failed combinations may still have materials left for another attempt.
    bool can_repeat = helper && LD32(helper + 0x18) == UINT32_MAX;
    pthread_mutex_lock(&g_cur_lock);
    bool repeating = g_mix_result.repeat;
    uint64_t repeat_ns = g_mix_result.repeat_ns;
    pthread_mutex_unlock(&g_cur_lock);
    // Read the game's sampled input, not host timing: a queued tap or physical A can outlive several host polls.
    uint32_t held = repeating && helper ? call1(c, FN_MIX_HELD, helper) : 0x6000u;
    uint64_t now = plat_now_ns();
    MenuGeom geometry = {0};
    bool ready = false;
    if (state == 4) {
        float delay;
        if (helper) {
            memcpy(&delay, G2H(helper + 0x20), sizeof delay);
            ready = isfinite(delay) && delay <= 0 && menuptr_variants(CALL_MIX_LIST, &geometry, 1) > 0;
        }
        if (ready) {
            int row = LD8(box + 0x14 + LIST.row), cells = cells_now(box + 0x14, &LIST);
            ready = row >= 0 && row < cells;
            float x0, y0, x1, y1;
            menuptr_row_rect(&geometry, row, 1, &x0, &y0, &x1, &y1);
            geometry = (MenuGeom){.lr = FN_MIX_LIST_UPDATE, .x = x0, .y = y0, .w = x1-x0, .h = y1-y0,
                                  .builtin = true, .cols = 1};
        }
    }
    pthread_mutex_lock(&g_cur_lock);
    bool changed = g_mix_result.box != box || g_mix_result.state != state ||
                   !g_mix_result.seen_ns || now - g_mix_result.seen_ns >= OPEN_NS;
    if (g_mix_result.box != box || g_mix_result.helper != helper || g_mix_result.recipe != recipe ||
        !g_mix_result.seen_ns || now - g_mix_result.seen_ns >= OPEN_NS || state < 1 || state > 4)
        g_mix_result.repeat = false;
    if (g_mix_result.repeat && repeat_ns == g_mix_result.repeat_ns) {
        if (state >= 2) g_mix_result.started = true;
        if (state == 1 && !can_repeat && g_mix_result.phase != MIX_EXIT_PRESS)
            g_mix_result.phase = MIX_EXIT_RELEASE, g_mix_result.phase_ns = now;
        switch (g_mix_result.phase) {
        case MIX_START_RELEASE:
            if (state == 1 && !(held & 0x6000u) && LD8(box + 0x5c + LIST.row) == 0)
                g_mix_result.phase = MIX_HOLD, g_mix_result.phase_ns = now;
            else if (state >= 2) g_mix_result.phase = MIX_HOLD, g_mix_result.phase_ns = now;
            break;
        case MIX_HOLD:
            if (state == 4 && LD8(helper + 0x15)) g_mix_result.phase = MIX_RESULT_RELEASE, g_mix_result.phase_ns = now;
            else if (state == 1 && g_mix_result.started) g_mix_result.repeat = false;
            break;
        case MIX_RESULT_RELEASE:
            if (state == 4 && ready && !(held & 0x6000u))
                g_mix_result.phase = MIX_RESULT_PRESS, g_mix_result.phase_ns = now;
            break;
        case MIX_RESULT_PRESS:
            if (state == 1) g_mix_result.phase = MIX_START_RELEASE, g_mix_result.phase_ns = now, g_mix_result.started = false;
            // A popup that ignores the injected A must not hold it forever (the game stopped, or its input is stuck).
            else if (now - g_mix_result.phase_ns >= ASK_NS) g_mix_result.repeat = false;
            break;
        case MIX_EXIT_RELEASE:
            if (state == 1 && !(held & 0x6000u)) g_mix_result.phase = MIX_EXIT_PRESS, g_mix_result.phase_ns = now;
            break;
        case MIX_EXIT_PRESS:
            if (now - g_mix_result.phase_ns >= ASK_NS) g_mix_result.repeat = false;
            break;  // The original B returns to state 0; the guard above ends our input there.
        }
    }
    if (changed) {
        g_mix_result.confirm = false;
        g_mix_result.cursor = (Cursor){.lr = FN_MIX_LIST_UPDATE, .appeared_ns = now, .since = g_present_count,
                                      .cells = 1, .cols = 1, .pages = 1, .known = true};
        // Retire the old list/popup as the result begins; reopening either must get a new touch identity.
        if (state >= 2 && state <= 4) {
            for (int i = 0; i < MAX_CURSORS; ++i)
                if (g_cursors[i].lr == CALL_MIX_LIST || g_cursors[i].lr == CALL_MIX_CONFIRM)
                    memset(&g_cursors[i], 0, sizeof g_cursors[i]);
            uint32_t target = atomic_load(&g_target_lr), page = atomic_load(&g_page_lr);
            if (target == CALL_MIX_LIST || target == CALL_MIX_CONFIRM) {
                atomic_store(&g_target, -1), atomic_store(&g_click, false), atomic_store(&g_confirm, false);
            }
            if (page == CALL_MIX_LIST || page == CALL_MIX_CONFIRM) atomic_store(&g_page_dir, 0);
        }
    }
    g_mix_result.box = box, g_mix_result.state = state, g_mix_result.seen_ns = now;
    g_mix_result.helper = helper, g_mix_result.recipe = recipe;
    g_mix_result.ready = ready, g_mix_result.geometry = geometry, g_mix_result.cursor.seen_ns = now;
    pthread_mutex_unlock(&g_cur_lock);
    if (state >= 2 && state <= 4) atomic_store(&g_any_cursor_ns, now);
}

static uint64_t pointer_opened(uint32_t lr) {  // when that call's cursor appeared (0: not open)
    uint64_t t = 0;
    pthread_mutex_lock(&g_cur_lock);
    for (int i = 0; i < MAX_CURSORS; i++)
        if (g_cursors[i].lr == lr) t = g_cursors[i].appeared_ns;
    pthread_mutex_unlock(&g_cur_lock);
    return t;
}

// The menu the pointer works on; false when none is open
static bool pointer_menu(Cursor *out) {
    pthread_mutex_lock(&g_cur_lock);
    Cursor *c = pick(PICK_POINTER);
    if (c) *out = *c;
    pthread_mutex_unlock(&g_cur_lock);
    return c != NULL;
}

int keeper_panel585(void){
    Cursor c;
    if(!pointer_menu(&c) || c.cols!=1 || menuptr_choice513())return 0;
    if(c.lr==0x98cde4)return 4;
    if(c.lr!=0x98a85c || (c.cells!=2 && c.cells!=3))return 0;
    return atomic_load(&download585)?1:c.cells;
}

bool weapon_guide559(void){
    if(!g_town_ns)return false;
    bool found=false;
    pthread_mutex_lock(&g_cur_lock);
    uint64_t now=plat_now_ns();
    for(int i=0;i<MAX_CURSORS;i++){
        Cursor *p=&g_cursors[i];
        if(now-p->seen_ns>=OPEN_NS)continue;
        if(p->lr==0x877108 || (p->lr>=0x876a90 && p->lr<=0x8772e4 && p->cells==1 && p->pages>1)){
            found=true;break;
        }
    }
    pthread_mutex_unlock(&g_cur_lock);
    return found;
}
// Only the renderer retains the parent. Input always follows the live dialog.
static bool zoom473(int m){
    return m==5 || m==7 || m==14 || m==24 || menuptr_panel_zoom(m);
}
bool menuptr_unmapped_rows(uint32_t *lr,int *cells){
    pthread_mutex_lock(&g_cur_lock);
    Cursor *c=NULL;
    uint64_t now=plat_now_ns();
    for(int i=0;i<MAX_CURSORS;i++){
        Cursor *p=&g_cursors[i];
        if(!p->lr || p->known || p->cols!=1 || p->cells<2 || p->cells>12 ||
           now-p->seen_ns>=OPEN_NS)continue;
        if(!c || p->appeared_ns>c->appeared_ns)c=p;
    }
    if(!c)c=pick(PICK_LEARN);
    bool candidate=c && c->cols==1 && c->cells>=2 && c->cells<=12 &&
                   plat_now_ns()-c->seen_ns<OPEN_NS;
    if(candidate){
        pthread_mutex_lock(&auto492_lock);
        bool temporary=auto492_geom.lr==c->lr;
        pthread_mutex_unlock(&auto492_lock);
        if(c->known && !temporary)candidate=false;
    }
    if(candidate){*lr=c->lr;*cells=c->cells;}
    pthread_mutex_unlock(&g_cur_lock);
    return candidate;
}
bool menuptr_unmapped_grid(uint32_t *lr,int *cells,int *cols){
    pthread_mutex_lock(&g_cur_lock);
    Cursor *c=pick(PICK_LEARN);
    bool candidate=c && c->cols>1 && c->cols<=10 && c->cells>=2 && c->cells<=100 &&
                   plat_now_ns()-c->seen_ns<OPEN_NS;
    if(candidate){
        pthread_mutex_lock(&auto492_lock);
        bool temporary=auto492_geom.lr==c->lr;
        pthread_mutex_unlock(&auto492_lock);
        if(c->known && !temporary)candidate=false;
    }
    if(candidate){*lr=c->lr;*cells=c->cells;*cols=c->cols;}
    pthread_mutex_unlock(&g_cur_lock);
    return candidate;
}
int render436(int input){
    static int parent;
    static uint64_t last;
    uint64_t now=plat_now_ns();
    if(input==1 || input==3 || input==8 || counter461_active()){
        parent=0;return input;
    }
    int layout=box453_current();
    if(input==2 || input==10){
        if(parent && now-last<350000000ull){last=now;return parent;}
        int back=atomic_load(&modal436);
        parent=zoom473(back)?back:zoom473(layout)?layout:0;
        last=now;
        return parent?parent:input;
    }
    int mode=input;
    if(layout==6 && atomic_load(&home433)==14)mode=14;
    else if(layout==13 || layout==19 || layout==14 || layout==5 || layout==6)mode=layout;
    if((mode==5 || !mode) && appearance449_transition())mode=14;
    if(zoom473(mode)){parent=mode;last=now;}
    else if(mode || now-last>=350000000ull)parent=0;
    return mode;
}

void menu433_update(void){
    Cursor c={0};
    int mode=0;
    if(pointer_menu(&c)){
        if(c.lr==CALL_TRAINING_LIST || c.lr==CALL_TRAINING_TYPE || c.lr==atomic_load(&training434))mode=8;
        if(preset461_call(c.lr) && c.cells==8 && c.pages==5 && c.cols==1){
            MenuGeom g;
            if(c.lr==atomic_load(&sets434) || (menuptr_geometry(&g) && fabsf(g.x-28)<2 && fabsf(g.w-344)<2))mode=7;
        }
        switch(c.lr){
        case 0x3d3648: case 0x98a85c: case 0x98b9d4:
            if(c.cells==7) mode=4;
            break;
        case 0x914024: case 0x917904: case 0x917b60: case 0x917e50:
        case 0x9180dc: case 0x91834c: mode=5;break;
        case 0x915fd8: case 0x916ad8: mode=11;break;
        case 0x91b360: case 0x91be0c: case 0x91c128:mode=21;break;
        case CALL_BOX_MATERIALS: if(c.cols==10)mode=12;break;
        case 0x919900: case 0x91a020: case 0x91a634: case 0x91a74c: case 0x91ad58:
            mode=13;break;
        case CALL_MIX_LIST: case CALL_MIX_CONFIRM: case FN_MIX_LIST_UPDATE:
            if(menu_recent(&box_submenu_ns,plat_now_ns()))mode=21;
            break;
        case 0x76ae04: case 0x9238c0: case 0x9239cc: mode=14;break;
        case 0x7f9734: mode=16;break;
        case 0x7494a0: case 0x749cc8: case 0x749b68: case 0x74972c: mode=15;break;
        case 0x9217b8: if(c.cols==1 && c.pages>1)mode=19;break;
        case 0x923f60: case 0x924e64: case 0x925568:
        case CALL_BOX_KINSECT: case 0x920cdc: case 0x8eaedc: case 0x8f5a08: case 0x8f72fc:
        case 0x943854: case 0x94c054: case 0x94c51c: case 0x5853ec:
            if(c.pages==20 && c.cols==10)mode=6;
            break;
        }
        if(!mode && !counter461_call(c.lr) && (c.cells==7 || c.cols==10 || c.cells==9 || c.cells==6)){
            MenuGeom g;
            if(menuptr_geometry(&g) && fabsf(g.dy-36)<1){
                if(c.cells==7 && c.lr!=CALL_PAUSE_MENU && fabsf(g.x-970)<2 && fabsf(g.y-101)<2 && fabsf(g.w-282)<2)mode=4;
                if(c.cols==10 && c.pages==20 && fabsf(g.x-880)<3)mode=6;
                if((c.cells==9 && fabsf(g.x-28)<2 && fabsf(g.w-282)<2) ||
                   (c.cells==6 && fabsf(g.x-335)<2 && fabsf(g.y-281)<2))mode=5;
            }
        }
    }
    if(menu_recent(&recruit489_seen,plat_now_ns()) || menu_recent(&instructor490_seen,plat_now_ns()))mode=24;
    if(keeper464(c.lr)){mode=24;atomic_store(&keeper465,plat_now_ns());}
    else if(!mode && c.lr && c.lr!=0x904974u && menu_recent(&keeper465,plat_now_ns()) &&
            ((c.lr>=0x950000 && c.lr<0x970000)||(c.lr>=0x99e000 && c.lr<0x9b0000))){
        mode=24;atomic_store(&keeper465,plat_now_ns());
    }
    if(palico_active527() && !menuptr_choice513())mode=26;
    int layout=box453_current();
    if(layout==23)mode=23;
    if(layout==13 || layout==15 || layout==22 || layout==11 || layout==21 || layout==5 || (layout==6 && mode!=14) || layout==19)mode=layout;
    int prior=atomic_load(&home433);
    int back=c.lr==0x904974u?(atomic_load(&modal436)?atomic_load(&modal436):zoom473(prior)?prior:0):0;
    if(back!=atomic_load(&modal436))atomic_store(&modal436,back);
    static uint32_t last;
    if(last!=c.lr && c.lr && (mode || c.cells==7 || c.cols==10 || c.cells==9 || c.cells==6))
        LOG("[menu433] cursor=%x cells=%d cols=%d pages=%d mode=%d\n",c.lr,c.cells,c.cols,c.pages,mode);
    last=c.lr;
    if(mode!=atomic_load(&home433)){
        static unsigned logged;
        if(mode && logged<20){LOG("[fit436] layout=%d cursor=%x aspect=%.4f\n",mode,c.lr,g_render_aspect);logged++;}
        atomic_store(&home433,mode);
    }
}
bool menuptr_focus(uint32_t *lr, int *row, int *col, int *page, uint64_t *since, int *cols) {
    pthread_mutex_lock(&g_cur_lock);
    Cursor *c = pick(PICK_LEARN);
    if (c) *lr = c->lr, *row = c->row, *col = c->col, *page = c->page, *since = c->since, *cols = c->cols;
    pthread_mutex_unlock(&g_cur_lock);
    return c != NULL;
}
bool menuptr_pointer_focus(uint32_t *lr, int *row, int *col, uint64_t *since) {
    pthread_mutex_lock(&g_cur_lock);
    Cursor *c = pick(PICK_RECENT);  // (open or not: its highlight on screen is what makes it open, for a quiet cursor)
    if (c) *lr = c->lr, *row = c->row, *col = c->col, *since = c->since;
    pthread_mutex_unlock(&g_cur_lock);
    return c != NULL;
}

bool menuptr_slider_open(void);
static _Atomic bool rename_context503,renamed501;
void menuptr_rename_begin503(void){
    bool rename=false;uint64_t now=plat_now_ns();
    pthread_mutex_lock(&g_cur_lock);
    for(int i=0;i<MAX_CURSORS;i++)
        if(g_cursors[i].lr==0x973f10u && now-g_cursors[i].seen_ns<10000000000ull)rename=true;
    pthread_mutex_unlock(&g_cur_lock);
    atomic_store(&rename_context503,rename);
    atomic_store(&renamed501,false);
}
void menuptr_rename_enter501(void){
    atomic_store(&renamed501,atomic_load(&rename_context503));
    if(atomic_load(&renamed501))LOG("[rename503] completion armed\n");
}
void menuptr_rename_clear501(void){atomic_store(&renamed501,false);}
bool menuptr_rename_done501(void){
    return atomic_load(&renamed501) && quest428_mode()==24;
}
bool menuptr_style462(void){
    Cursor c;
    return pointer_menu(&c) && c.lr==0x74972c;
}
uint64_t settlement_epoch700(void) {
    uint64_t now=plat_now_ns(), id=0;
    pthread_mutex_lock(&g_cur_lock);
    for(int i=0;i<MAX_CURSORS;i++){
        const Cursor *c=&g_cursors[i];
        if(c->lr==0x585cbc && c->cells==1 && c->cols==1 && c->pages==1 &&
           c->seen_ns && now>=c->seen_ns && now-c->seen_ns<150000000ull)
            id=c->appeared_ns;
    }
    pthread_mutex_unlock(&g_cur_lock);
    return id;
}
bool menuptr_open(void) {
    Cursor c;
    return pointer_menu(&c) || menuptr_slider_open();  // (Skin Tone's slider: a pointer screen too)
}
bool menuptr_town_modal512(void);
int quantity_panel520(void){
    extern int presence_in_quest(void);
    if(!g_town_ns || presence_in_quest() || bottom_active520() || menuptr_choice513())return 0;
    uint64_t now=plat_now_ns();
    if(menu_recent(&count518_seen,now))return 1;
    if(menu_recent(&quantityDraw520,now))return atomic_load(&quantityKind520);
    uint64_t t=atomic_load(&itemParent520);
    return t && now-t<1500000000ull && menuptr_quantity476()?2:0;
}
bool menuptr_dialogue518(void){
    extern int presence_in_quest(void);
    if(visible_choice522()>=0)return true;
    if(!g_town_ns)return false;
    Cursor c;
    if(!pointer_menu(&c) || c.cells!=2 || c.lr==0x904974)return false;
    if(c.lr==0x931e84 || c.lr==0x920490)return true;
    MenuGeom g;
    return menuptr_variants(c.lr,&g,1)>0 && fabsf(g.x-362)<4 &&
        fabsf(g.y-669)<5 && fabsf(g.dx-140)<4;
}
// Reuse the shop hit layout only when the full native row signature matches.
static bool item_rows519(const Cursor *c){
    if(!g_town_ns || c->cols!=1 || (c->cells<2 && c->pages<2) || c->cells>8 || quest428_mode())return false;
    MenuGeom g;
    return menuptr_variants(c->lr,&g,1)>0 && g.x==872 && g.y==101 &&
        g.w==380 && g.h==34 && g.dy==36 && !g.dx && !g.cdx && !g.cdy;
}
unsigned menuptr_list518(void){
    Cursor c;
    if(!g_town_ns || !pointer_menu(&c))return 0;
    if(item_rows519(&c))return 0x92ea4c;
    return c.lr==0x92de9c || c.lr==0x92e478 || c.lr==0x92ea4c ||
        c.lr==0x8e46f0 || c.lr==0x8e563c ? c.lr:0;
}
unsigned ingredients542(void){
    Cursor c;
    return pointer_menu(&c) && (c.lr==0x8eef34 || c.lr==0x8ef13c) ? c.lr:0;
}
bool departure_shape571(void){
    return prompt_active529() && atomic_load(&prompt529_box_seen) &&
        fabsf(atomic_load(&prompt529_y0)-134)<=10 && fabsf(atomic_load(&prompt529_y1)-586)<=10;
}
bool save_shape542(void){
    if(!prompt_active529())return false;
    float top=atomic_load(&prompt529_y0),bottom=atomic_load(&prompt529_y1);
    return atomic_load(&prompt529_box_seen) && fabsf(top-198)<=12 && fabsf(bottom-522)<=12;
}
bool meal519(void){
    Cursor c;
    if(!g_town_ns || quest428_mode() || !pointer_menu(&c) || c.cols!=1)return false;
    return c.lr==0x93211c || c.lr==0x932440 || c.lr==0x93278c || c.lr==0x932c0c;
}
bool menuptr_village_panel516(void){
    extern int presence_in_quest(void);
    int page,row,editing;
    extern bool hubak_touch510(int*,int*,int*);
    if(!g_town_ns || presence_in_quest() || (quest428_mode() && quest428_mode()!=17) ||
       hubak_touch510(&page,&row,&editing))return false;
    if(quantity_panel520())return true;
    if(menuptr_dialogue518())return !bottom_active520() || menu_recent(&village_list517,plat_now_ns()) || menu_recent(&itemParent520,plat_now_ns());
    unsigned list=menuptr_list518();
    Cursor parent520;
    if(pointer_menu(&parent520) && parent520.lr==0x9331c0)return true;
    if(list)return list!=0x8e563c && list!=0x8e46f0;
    if(menuptr_choice513() || menuptr_town_modal512())return false;
    uint64_t seen=atomic_load(&village_list517);
    if(seen && plat_now_ns()-seen<OPEN_NS)return true;
    Cursor c;MenuGeom g;
    if(!pointer_menu(&c) || c.lr==0x8e563c || c.cells<2 || c.cells>8 || c.cols!=1)return false;
    if(menuptr_variants(c.lr,&g,1)<1)return false;
    return g.x>=740 && g.y>=40 && g.y<=200 && g.dy>=28 && g.dy<=80;
}
bool menuptr_town_modal512(void){
    extern int presence_in_quest(void);
    Cursor c;
    uint64_t now=plat_now_ns(),quest=atomic_load(&q428_prompt);
    return !bottom_active520() && g_town_ns && !presence_in_quest() && !(quest && now-quest<OPEN_NS) &&
        pointer_menu(&c) && (c.lr==0x904974u || c.lr==0x84bd18u ||
            c.lr==0x84be04u || c.lr==0x84c048u || c.lr==0x84c06cu);
}
static _Atomic uint64_t hub_row509_seen;
static _Atomic int hub_row509;
extern bool hubak_touch510(int*,int*,int*);
bool menuptr_hub507(void){int page,row,editing;return hubak_touch510(&page,&row,&editing) && !editing;}
void menuptr_hub_row509(float x,float y,float w,float h,float z){
    if(!menuptr_hub507() || z<96 || z>98 || x<750 || x>960 ||
       fabsf(w)<200 || fabsf(w)>250 || fabsf(h)<14 || fabsf(h)>20)return;
    int row=(int)lroundf((y-100)/34.f);
    if(row<0 || row>9)return;
    atomic_store(&hub_row509,row);atomic_store(&hub_row509_seen,plat_now_ns());
}
int menuptr_hub_selected509(void){
    return plat_now_ns()-atomic_load(&hub_row509_seen)<250000000ull?atomic_load(&hub_row509):-1;
}
static _Atomic bool gender_cards701;
void gender_frame701(bool active){atomic_store(&gender_cards701,active);}
bool gender701(void){
    Cursor c;
    if(pointer_menu(&c) && c.lr==CALL_GENDER)return true;
    return atomic_load(&gender_cards701);
}
bool menuptr_back507(void){
    Cursor c;
    return pointer_menu(&c) && (c.lr==CALL_NEW_CHAR || c.lr==CALL_TITLE_OPTIONS || c.lr==0x88f3b0);
}
bool menuptr_frontend(void) {
    Cursor c;
    if(!pointer_menu(&c)) return false;
    return ((c.lr==0x904974 || c.lr==atomic_load(&front_choice507)) && !g_town_ns) || c.lr==CALL_TITLE_MENU || c.lr==CALL_TITLE_OPTIONS ||
           c.lr==CALL_CHAR_SELECT || c.lr==CALL_NEW_CHAR || c.lr==0x88f3b0 || c.lr==CALL_GENDER;
}
bool menuptr_title_menu(void) {
    Cursor c;
    return pointer_menu(&c) && c.lr == CALL_TITLE_MENU;
}
int menuptr_row(void) {
    Cursor c;
    return pointer_menu(&c) ? c.row * c.cols + c.col : -1;
}
int menuptr_rows(void) {
    Cursor c;
    return pointer_menu(&c) ? c.cells : 0;
}
int menuptr_cols(void) {
    Cursor c;
    return pointer_menu(&c) ? c.cols : 1;
}
int menuptr_pages(void) {
    Cursor c;
    return pointer_menu(&c) ? c.pages : 0;
}
uint64_t menuptr_menu_id(void) {
    Cursor c;
    return pointer_menu(&c) ? c.appeared_ns ^ c.lr : 0;
}

bool menuptr_geometry(MenuGeom *out) {
    Cursor c;
    if (!pointer_menu(&c)) return false;
    // The housekeeper reuses the same call site for two different panels.
    if(c.lr==0x98a85c && c.cols==1 && (c.cells==3 || c.cells==2)){
        bool sub=atomic_load(&download585);
        *out=(MenuGeom){.lr=c.lr,.x=sub?724:962,.y=sub?136:(c.cells==2?100:64),
                        .w=sub?228:296,.h=36,.dy=36,.cols=1,.builtin=true};
        return true;
    }
    if(c.lr==0x8e563c || c.lr==0x8e46f0 || c.lr==0x92ea4c || c.lr==0x92e478 || c.lr==0x92de9c){
        for(unsigned i=0;i<sizeof builtin/sizeof *builtin;i++)
            if(builtin[i].lr==c.lr){*out=builtin[i];return true;}
    }
    if(c.lr==0x84be04u || c.lr==0x84bd18u || c.lr==0x84c048u || c.lr==0x84c06cu){
        *out=(MenuGeom){.lr=c.lr,.x=514,.y=439,.w=112,.h=36,.dx=140,.cols=1,.builtin=true};
        return true;
    }
    if(menuptr_town_modal512()){
        *out=(MenuGeom){.lr=c.lr,.x=514,.y=444,.w=116,.h=32,.dx=140,.cols=1,.builtin=true};
        return true;
    }
    if(menuptr_frontend()) {
        for(unsigned i=0;i<sizeof builtin/sizeof *builtin;i++)
            if(builtin[i].lr==c.lr){*out=builtin[i];if(c.lr==0x975130 && c.cells==6)out->y=134;return true;}
    }
    if(c.lr==0x9756a4 || c.lr==0x975130 || c.lr==0x975458 || c.lr==0x974fdc){
        for(unsigned i=0;i<sizeof builtin/sizeof *builtin;i++)
            if(builtin[i].lr==c.lr){*out=builtin[i];if(c.lr==0x975130 && c.cells==6)out->y=134;return true;}
    }
    if((c.lr==0x904974 || c.lr==atomic_load(&front_choice507)) && !g_town_ns){
        *out=(MenuGeom){.lr=c.lr,.x=514,.y=444,.w=116,.h=32,.dx=140,.cols=1,.builtin=true};return true;
    }
    // The home box draws the confirmation below the left materials panel.
    // Keep the portable Combo List's original popup position elsewhere.
    if(c.lr==CALL_MIX_CONFIRM && menuptr_box_recipe()){
        *out=(MenuGeom){.lr=c.lr,.x=286,.y=406,.w=114,.h=34,.dy=36,.builtin=true,.cols=1};
        return true;
    }
    if(c.lr==0x973f10 || (c.lr>=0x911b70 && c.lr<0x912494) || (c.lr>=0x96f000 && c.lr<0x974200) || c.lr==0x9a34ec || c.lr==0x9a4bec || c.lr==0x9a0298 || c.lr==0x967514 || c.lr==0x964b48 || c.lr==0x96af8c)
        return menuptr_variants(c.lr,out,1)>0;
    if(c.lr==0x98a85c && c.cells==7)
        return menuptr_variants(c.lr,out,1)>0;
    if(c.lr==0x74972c || c.lr==0x749cc8 || c.lr==0x7494a0 || c.lr==0x749b68)
        return menuptr_variants(c.lr,out,1)>0;
    if(box455_grid(c.lr) || c.lr==CALL_BOX_MATERIALS || c.lr==CALL_BOX_KINSECT || counter435(c.lr))
        return menuptr_variants(c.lr,out,1)>0;
    if (c.lr == FN_MIX_LIST_UPDATE) {
        pthread_mutex_lock(&g_cur_lock);
        bool same = c.appeared_ns == g_mix_result.cursor.appeared_ns && g_mix_result.ready;
        if (same) *out = g_mix_result.geometry;
        pthread_mutex_unlock(&g_cur_lock);
        return same;
    }
    pthread_mutex_lock(&g_live_lock);
    bool live = g_live_ns && g_live.lr == c.lr && plat_now_ns() - g_live_ns < LIVE_NS && (!g_live.count || g_live.count == c.cells);
    if (live) *out = g_live;
    pthread_mutex_unlock(&g_live_lock);
    if (live) return true;
    MenuGeom v[MAX_VARIANTS];
    int n = menuptr_variants(c.lr, v, MAX_VARIANTS), pick = -1;
    // (one learned with as many cells as it has now - a menu spaced by its count -, else the last learned for any count,
    // else the last learned)
    for (int i = 0; i < n; i++)
        if (v[i].count && v[i].count == c.cells) pick = i;
    for (int i = n - 1; i >= 0 && pick < 0; i--)
        if (!v[i].count) pick = i;
    if (n) *out = v[pick >= 0 ? pick : n - 1];
    return n > 0;
}

void menuptr_row_offset(const MenuGeom *g, int row, float *x, float *y) {
    int j = -1;  // (the nearest row whose place is known; ties: the one above)
    for (int i = 0; i < MENUPTR_ROWS; i++)
        if ((g->offmask >> i & 1) && (j < 0 || abs(i - row) < abs(j - row))) j = i;
    if (j < 0) return (void)(*x = g->dx * (float)row, *y = g->dy * (float)row);
    *x = g->offx[j] + g->dx * (float)(row - j), *y = g->offy[j] + g->dy * (float)(row - j);
}

void menuptr_row_rect(const MenuGeom *g, int cell, int cols, float *x0, float *y0, float *x1, float *y1) {
    // (the box a cell has: the highlight bar's size, grown to the steps between rows and columns)
    int row = cols > 0 ? cell / cols : cell, col = cols > 0 ? cell % cols : 0;
    float ox, oy;
    menuptr_row_offset(g, row, &ox, &oy);
    float x = g->x + ox + g->cdx * (float)col, y = g->y + oy + g->cdy * (float)col, w = g->w, h = g->h;
    float sw = fmaxf(fabsf(g->dx), fabsf(g->cdx)), sh = fmaxf(fabsf(g->dy), fabsf(g->cdy));
    if (w <= 0 && h <= 0 && sh <= 0 && sw > 0 && fabsf(g->cdx) <= 0 && fabsf(g->cdy) <= 0) {
        // (a frame of no known size in a list laid out across - a prompt's Yes / No: its frame sits on the middle of the
        // option there, so the cell is a step wide about it, and as tall)
        *x0 = x - sw / 2, *x1 = x + sw / 2, *y0 = y - sw / 2, *y1 = y + sw / 2;
        return;
    }
    if (w <= 0 && h <= 0) {  // (a frame of no known size, its corner: the cell is one step each way from it; a list's row
                             // runs on to the middle of the screen from near the left edge, as far past the middle as it
                             // starts before it from further in - a list in the middle: the World Map's destinations,
                             // 384 to 896 -, or to the edge when it starts right of the middle)
        *x0 = x, *y0 = y, *y1 = y + (sh > 0 ? sh : sw);
        *x1 = sw > 0 ? x + sw : sh > 0 ? (x >= 640.0f ? 1280.0f : x >= 200.0f ? 1280.0f - x : 640.0f) : x + sh;
        return;
    }
    if (sh > h) y -= (sh - h) / 2, h = sh;
    if (sw > w) x -= (sw - w) / 2, w = sw;
    *x0 = x, *y0 = y, *x1 = x + w, *y1 = y + h;
}

int menuptr_hit(float x, float y) {
    Cursor c;
    MenuGeom g;
    if (!pointer_menu(&c) || !menuptr_geometry(&g)) return MENUPTR_NONE;
    if(item_rows519(&c))c.lr=0x92ea4c; // local hit geometry only, retain the real cursor for input
    if(menuptr_dialogue518())
        return y>=649 && y<=706 && x>=300 && x<=564 ? (x<432?0:1):MENUPTR_NONE;
    if(c.lr==0x8e563c || c.lr==0x8e46f0 || c.lr==0x92ea4c || c.lr==0x92e478 || c.lr==0x92de9c){
        bool arena=c.lr==0x8e563c;
        if(c.lr!=0x8e46f0 && c.pages>1 && y>=(arena?140:52) && y<(arena?186:100)){
            if(x>=(arena?1140:1100) && x<(arena?1190:1155))return MENUPTR_PAGE_LEFT;
            if(x>=(arena?1230:1212) && x<(arena?1280:1266))return MENUPTR_PAGE_RIGHT;
        }
        for(unsigned i=0;i<sizeof builtin/sizeof *builtin;i++)if(builtin[i].lr==c.lr){
            const MenuGeom *b=&builtin[i];
            if(x<b->x || x>=b->x+b->w || y<b->y)return MENUPTR_NONE;
            int row=(int)((y-b->y)/b->dy);
            return row<c.cells && y-b->y-row*b->dy<b->h?row:MENUPTR_NONE;
        }
    }
    if(c.lr==0x9a4bec && x>=28 && x<400 && y>=135 && y<351){
        int row=(int)((y-135)/36);
        return row<c.cells?row:MENUPTR_NONE;
    }
    if(c.lr==0x9a0298 && x>=864 && x<=1262 && y>=52 && y<244)
        return (int)((y-52)/48);
    if(c.lr==0x98a85c && c.cols==1 && (c.cells==3 || c.cells==2)){
        if(x<g.x || x>=g.x+g.w || y<g.y || y>=g.y+36*c.cells+4)return MENUPTR_NONE;
        int row=(int)((y-g.y)/36);
        return row<c.cells?row:c.cells-1;
    }
    if(c.lr==0x98a85c && c.cells==7 && x>=950 && x<1268 && y>=98 && y<356)
        return y>=314?6:(int)(y-98)/36;
    if(c.lr==0x9a36d0 && c.cols==10 && x>=884 && x<1244 && y>=106 && y<448){
        int cell=(int)(y-106)/38*10+(int)(x-884)/36;
        return cell<c.cells?cell:MENUPTR_NONE;
    }
    if(c.lr==0x7494a0 && y>=53 && y<98 && c.pages>1){
        if(x>=1100 && x<1148)return MENUPTR_PAGE_LEFT;
        if(x>=1188 && x<1240)return MENUPTR_PAGE_RIGHT;
    }
    if(box455_grid(c.lr) && c.cols==10 && x>=880 && x<1240 && y>=100 && y<460){
        int cell=(int)(y-100)/36*10+(int)(x-880)/36;
        return cell<c.cells?cell:MENUPTR_NONE;
    }
    if(c.lr==0x904974u && g_town_ns && !menuptr_town_modal512() && y>=650 && y<=706 && x>=306 && x<=564)
        return x<432?0:1;
    if(counter435(c.lr) && x>=728 && x<1316){
        int first=(c.lr==CALL_QUEST_STARS || c.lr==CALL_QUEST_RANK)?142:202;
        int step=first==142?50:42;
        if(y>=first && y<first+step*c.cells){
            int row=(int)((y-first)/step);
            if(y-first-row*step<(first==142?42:39))return row;
        }
    }
    // The selected recipe and the visible result/message panels all dismiss the result with the game's normal A.
    if (c.lr == FN_MIX_LIST_UPDATE &&
        ((x >= 472 && x < 852 && y >= 230 && y < 386) || (x >= 18 && x < 600 && y >= 600 && y < 698))) return 0;
    static const struct { uint32_t lr; float y0, y1, lx0, lx1, rx0, rx1; } arrows[] = {  // (page arrows, 1280x720)
        {CALL_PAUSE_MENU, 64, 97, 1108, 1146, 1214, 1252},
        {CALL_QUEST_LIST, 146, 184, 1144, 1182, 1236, 1274},
        {CALL_BOX_MATERIALS, 61, 99, 1108, 1146, 1218, 1252},
    };
    for (unsigned i = 0; i < sizeof arrows / sizeof *arrows; i++)
        if ((c.lr == arrows[i].lr || (arrows[i].lr==CALL_QUEST_LIST && c.lr==CALL_TRAINING_LIST)) && y >= arrows[i].y0 && y < arrows[i].y1 && c.pages > 1) {
            if (x >= arrows[i].lx0 && x < arrows[i].lx1) return MENUPTR_PAGE_LEFT;
            if (x >= arrows[i].rx0 && x < arrows[i].rx1) return MENUPTR_PAGE_RIGHT;
        }
    int cols = c.cols > 1 && !g.cdx && !g.cdy ? 1 : c.cols;  // (columns whose step isn't known yet: only the first)
    for (int i = 0; i < c.cells; i++) {
        if (cols != c.cols && i % c.cols) continue;
        float x0, y0, x1, y1;
        menuptr_row_rect(&g, cols == c.cols ? i : i / c.cols, cols, &x0, &y0, &x1, &y1);
        if (x >= x0 && x < x1 && y >= y0 && y < y1) return i;
    }
    return MENUPTR_NONE;
}

void menuptr_row_centre(int cell, float *x, float *y) {
    MenuGeom g;
    if (!menuptr_geometry(&g)) return (void)(*x = 640, *y = 360);
    float x0, y0, x1, y1;
    menuptr_row_rect(&g, cell, menuptr_cols(), &x0, &y0, &x1, &y1);
    *x = (x0 + x1) / 2, *y = (y0 + y1) / 2;
}

static void select_cell(int cell, bool pick_it, bool touch);
void menuptr_select_at(int cell, bool pick, float gx, float gy) {
    atomic_store(&g_target_gx, gx), atomic_store(&g_target_gy, gy);
    select_cell(cell, pick, false);
}
void menuptr_touch_select_at(int cell, bool pick, float gx, float gy) {
    if(pick && menuptr_title_menu()) LOG("[title497] pick row=%d\n",cell);
    static unsigned reports;
    if(pick && reports<24 && quest428_mode()){
        Cursor c={0};pointer_menu(&c);reports++;
        LOG("[touch435] commit cursor=%x cell=%d point=%.1f,%.1f\n",c.lr,cell,gx,gy);
    }
    atomic_store(&g_target_gx, gx), atomic_store(&g_target_gy, gy);
    select_cell(cell, pick, true);
}
void menuptr_select(int cell, bool pick) {  // (not by the pointer: the wheel)
    atomic_store(&g_target_gx, -1.0f), atomic_store(&g_target_gy, -1.0f);
    select_cell(cell, pick, false);
}
void menuptr_nudged(void) { atomic_store(&g_nudge_ns, plat_now_ns()); }
static void select_cell(int cell, bool pick_it, bool touch) {
    Cursor c;
    if (cell < 0 || !pointer_menu(&c)) return;
    if(touch && pick_it && c.lr==CALL_QUEST_LIST) atomic_store(&q432_pick,plat_now_ns());
    MenuGeom pause_geometry;
    bool can_pause = touch && pick_it && c.lr == CALL_MIX_CONFIRM && cell == 0 &&
                     menuptr_geometry(&pause_geometry) && pause_geometry.lr == c.lr;
    if (can_pause) {
        float m[4], aspect = g_render_aspect > 0 ? g_render_aspect : 16.0f / 9.0f;
        if (!menuptr_screen_map(m)) {
            m[0] = aspect > 16.0f / 9.0f ? (16.0f / 9.0f) / aspect : 1, m[1] = 640 * (1 - m[0]);
            m[2] = aspect < 16.0f / 9.0f ? aspect / (16.0f / 9.0f) : 1, m[3] = 360 * (1 - m[2]);
        }
        float x0, y0, x1, y1;
        menuptr_row_rect(&pause_geometry, 0, 1, &x0, &y0, &x1, &y1);
        // Freeze the visible row, since result animations can expire or replace the menu's live transform.
        pause_geometry = (MenuGeom){.lr = CALL_MIX_CONFIRM, .x = m[0]*x0+m[1], .y = m[2]*y0+m[3],
                                    .w = m[0]*(x1-x0), .h = m[2]*(y1-y0), .builtin = true, .cols = 1};
        can_pause = isfinite(aspect) && isfinite(pause_geometry.x) && isfinite(pause_geometry.y) &&
                    isfinite(pause_geometry.w) && isfinite(pause_geometry.h) && pause_geometry.w > 0 && pause_geometry.h > 0;
    }
    pthread_mutex_lock(&g_cur_lock);
    Cursor *active = pick(PICK_POINTER);
    if (!active || active->lr != c.lr || active->appeared_ns != c.appeared_ns) {
        pthread_mutex_unlock(&g_cur_lock);
        return;
    }
    if (c.lr != CALL_MIX_CONFIRM || cell != 0) g_mix_result.repeat = false;
    if (can_pause && g_mix_result.state == 1 &&
        plat_now_ns() - g_mix_result.seen_ns < OPEN_NS) {
        g_mix_result.repeat = true, g_mix_result.started = false, g_mix_result.phase = MIX_START_RELEASE;
        g_mix_result.repeat_ns = plat_now_ns(), g_mix_result.phase_ns = g_mix_result.repeat_ns;
        g_mix_result.pause_geometry = pause_geometry;
        // A scoped hold supplies the initial press too; no queued A may survive cancellation.
        atomic_store(&g_confirm, false);
        pick_it = false;
    }
    if (c.lr == FN_MIX_LIST_UPDATE) {
        if (cell == 0 && pick_it) g_mix_result.confirm = true;
        pthread_mutex_unlock(&g_cur_lock);
        return;
    }
    if (pick_it && cell == c.row * c.cols + c.col) {
        atomic_store(&g_target_lr, c.lr);
        atomic_store(&g_target, -1), atomic_store(&g_click, false), atomic_store(&g_confirm, true);
        pthread_mutex_unlock(&g_cur_lock);
        return;
    }
    atomic_store(&g_target, -1);
    atomic_store(&g_target_lr, c.lr);
    atomic_store(&g_click, pick_it);
    atomic_store(&g_asked_ns, plat_now_ns());
    atomic_store(&g_target, cell);
    pthread_mutex_unlock(&g_cur_lock);
}

bool palico_three_pages711(void){
    if(!palico_active527() || palico_color527() || menuptr_choice513())return false;
    uint64_t now=plat_now_ns(),since=atomic_load(&palico_view_since527);
    bool list=false,details=false,subpage=false;
    pthread_mutex_lock(&g_cur_lock);
    for(int i=0;i<MAX_CURSORS;i++){
        const Cursor *cursor=&g_cursors[i];
        if(!cursor->seen_ns || cursor->seen_ns<since || now-cursor->seen_ns>=150000000ull ||
           cursor->cols!=1 || cursor->pages<2)continue;
        if(cursor->lr==0x956784)details=true;
        else if(cursor->lr==0x9567c0)subpage=true;
        else if(cursor->lr>=0x946000 && cursor->lr<0x956700 && cursor->cells==6)list=true;
    }
    pthread_mutex_unlock(&g_cur_lock);
    return list && details && subpage;
}

// Locate the live Palico cursor under this panel, independently of the other pane.
uint32_t palico_hit527(float x,float y,int *cell,int *arrow){
    *cell=-1;*arrow=0;
    if(!palico_active527() || palico_color527() || menuptr_choice513())return 0;
    uint64_t now=plat_now_ns(),since=atomic_load(&palico_view_since527),latest=0;
    uint32_t found=0;
    pthread_mutex_lock(&g_cur_lock);
    for(int i=0;i<MAX_CURSORS;i++){
        Cursor *c=&g_cursors[i];
        if(c->lr<0x946000 || c->lr>=0x958000 || c->seen_ns<since || now-c->seen_ns>=100000000ull)continue;
        int role=palico_role527(c->lr),hit=-1,turn=0;
        if(role){
            if(!palico_panel527(role,x,y))continue;
            if(role==3 && c->cells<2 && c->pages<2)continue;
            hit=palico_cell527(role,c->cells,c->cols,x,y);
            if(c->pages>1 || role==3)turn=palico_arrow527(role,x,y);
        }else{
            MenuGeom g;
            if(!c->known || c->cols!=1 || menuptr_variants(c->lr,&g,1)<1)continue;
            for(int j=0;j<c->cells;j++){
                float x0,y0,x1,y1;menuptr_row_rect(&g,j,c->cols,&x0,&y0,&x1,&y1);
                if(x>=x0 && x<x1 && y>=y0 && y<y1){hit=j;break;}
            }
            if(hit<0)continue;
        }
        if(!found || c->seen_ns>=latest){found=c->lr;latest=c->seen_ns;*cell=hit;*arrow=turn;}
    }
    pthread_mutex_unlock(&g_cur_lock);
    return found;
}
bool palico_commit527(uint32_t lr,unsigned epoch,int cell,int dir,float x,float y){
    if(!palico_active527() || palico_color527() || menuptr_choice513() || epoch!=palico_epoch_get527())return false;
    bool valid=false;int pages=0,role=palico_role527(lr);
    uint64_t now=plat_now_ns(),since=atomic_load(&palico_view_since527);
    pthread_mutex_lock(&g_cur_lock);
    for(int i=0;i<MAX_CURSORS;i++){
        Cursor *c=&g_cursors[i];
        if(c->lr==lr && c->seen_ns>=since && now-c->seen_ns<100000000ull &&
           (dir || (cell>=0 && cell<c->cells))){valid=true;pages=c->pages;break;}
    }
    if(valid){point494_lr=lr;point494_seen=now;}
    pthread_mutex_unlock(&g_cur_lock);
    if(!valid)return false;
    if(dir){
        if(role==3)return host_input_press(dir>0?"R":"L",2);
        if(pages<2)return false;
        menuptr_page_turn(dir);
    }else if(role!=3)menuptr_touch_select_at(cell,true,x,y);
    return true;
}

void menuptr_page_turn(int dir) {
    menuptr_mix_cancel();
    Cursor c;
    if (!dir || !pointer_menu(&c) || c.pages < 2) return;
    atomic_store(&g_page_lr, c.lr);
    atomic_store(&g_asked_ns, plat_now_ns());
    atomic_store(&g_page_dir, dir > 0 ? 1 : -1);
}

bool menuptr_take_confirm(void) {
    pthread_mutex_lock(&g_cur_lock);
    bool confirm = atomic_exchange(&g_confirm, false);
    bool result = g_mix_result.confirm && pick(PICK_POINTER) == &g_mix_result.cursor;
    g_mix_result.confirm = false;
    pthread_mutex_unlock(&g_cur_lock);
    return confirm || result;
}

void menuptr_mix_cancel(void) {
    pthread_mutex_lock(&g_cur_lock);
    g_mix_result.repeat = false;
    pthread_mutex_unlock(&g_cur_lock);
}

static bool mix_active_locked(uint64_t now) {
    if (!g_mix_result.seen_ns || now - g_mix_result.seen_ns >= OPEN_NS) g_mix_result.repeat = false;
    // Results have no cursor during their animation. A newer foreground still cancels the hold immediately.
    for (int i = 0; g_mix_result.repeat && i < MAX_CURSORS; ++i) {
        const Cursor *c = &g_cursors[i];
        if (!c->lr || c->lr == CALL_MIX_LIST || c->lr == CALL_MIX_CONFIRM || (!c->known && c->cells < 2)) continue;
        if ((now - c->seen_ns < OPEN_NS || now - c->bar_ns < OPEN_NS) &&
            (c->appeared_ns > g_mix_result.repeat_ns || c->moved_ns > g_mix_result.repeat_ns))
            g_mix_result.repeat = false;
    }
    return g_mix_result.repeat;
}

static void mix_popup_visible(Cpu *c) {
    pthread_mutex_lock(&g_cur_lock);
    uint32_t box = g_mix_result.box;
    if ((c->r[14] & ~1u) == CALL_MIX_POPUP_VISIBLE && c->r[1] == 1 &&
        mix_active_locked(plat_now_ns()) && c->r[0] && c->r[0] == LD32(box + 0x0c) &&
        LD8(box + 0x80) == 1 && LD32(box + 4) == g_mix_result.helper &&
        LD16(box + 0x14 + LIST.page) * LD8(box + 0x14 + LIST.rows) + LD8(box + 0x14 + LIST.row) == g_mix_result.recipe)
        c->r[1] = 0;  // Hide only the automatic confirmation bridge; native updates and result animations still run.
    pthread_mutex_unlock(&g_cur_lock);
    fnhook_call_original(c, FN_MIX_POPUP_VISIBLE);
}

bool menuptr_mix_pause_region(MenuGeom *out) {
    if (!out) return false;
    pthread_mutex_lock(&g_cur_lock);
    bool active = mix_active_locked(plat_now_ns());
    if (active) *out = g_mix_result.pause_geometry;
    pthread_mutex_unlock(&g_cur_lock);
    return active;
}

bool menuptr_mix_pause_at(float x, float y) {
    pthread_mutex_lock(&g_cur_lock);
    bool hit = false;
    if (mix_active_locked(plat_now_ns())) {
        float x0, y0, x1, y1;
        // Picture coordinates retain the original visible target while its native cursor is absent.
        menuptr_row_rect(&g_mix_result.pause_geometry, 0, 1, &x0, &y0, &x1, &y1);
        hit = x >= x0 && x < x1 && y >= y0 && y < y1;
        if(!hit && menuptr_box_recipe())
            hit=x>=x0 && x<x1 && y>=y1 && y<y1+(y1-y0);
        if (hit) g_mix_result.repeat = false;
    }
    pthread_mutex_unlock(&g_cur_lock);
    return hit;
}

uint64_t menuptr_mix_buttons(bool cancel) {
    pthread_mutex_lock(&g_cur_lock);
    uint64_t now = plat_now_ns();
    if (cancel) g_mix_result.repeat = false;
    bool active = mix_active_locked(now);
    if (active && g_mix_result.state == 1 && g_mix_result.phase < MIX_EXIT_RELEASE) {
        Cursor *c = pick(PICK_POINTER);
        // The popup has no cursor on its first returned frame (or when no further combination is possible).
        if (c && c->lr == CALL_MIX_CONFIRM && c->row != 0) {
            active = false;
            if (atomic_load(&g_target_lr) != CALL_MIX_CONFIRM || atomic_load(&g_target) != 0 ||
                now - g_mix_result.repeat_ns >= ASK_NS) g_mix_result.repeat = false;
        }
    }
    uint64_t buttons = !active ? 0 : g_mix_result.phase == MIX_HOLD || g_mix_result.phase == MIX_RESULT_PRESS ?
                       1ull << BTN_A : g_mix_result.phase == MIX_EXIT_PRESS ? 1ull << BTN_B : 0;
    pthread_mutex_unlock(&g_cur_lock);
    return buttons;
}


// ---- character creation's Skin Tone slider: a gradient of 184 tones (1..184, 0xb8) with a marker. Its update
// 0x8babe4(slider, ..., pad bits r2), every frame from 0x8ba920: Left (0x80) / Right (0x20) step the tone by 1 (10 with
// L / R held); the tone is read from its GUI object's parameter 0x10 (+0x24 the GUI: 0x745a78 gets, 0x745a40 sets it, the
// value a float in s0) and kept at +0x84 too. The marker is at x 143 + 2 * tone at 1280x720. The pointer sets the tone
// the jump's way: the parameter one tone off, then one step - the game moves the marker and colours the hunter itself.
#define FN_SLIDER_UPDATE 0x8babe4u
#define FN_GUI_SET       0x745a40u
#define SLIDER_GUI   0x24u
#define SLIDER_TONE  0x84u
#define SLIDER_MAX   184
static atomic_ullong g_slider_ns;      // when its update last ran
static atomic_int g_slider_tone;
static atomic_int g_slider_target = -1;
static atomic_bool g_slider_pick;      // Confirm once the target tone is set (B on this screen drops the change)

static void slider_update(Cpu *c) {
    uint32_t s = c->r[0];
    int target = atomic_load(&g_slider_target), tone = (int)LD32(s + SLIDER_TONE);
    if (target >= 1 && target <= SLIDER_MAX && target != tone) {
        uint32_t gui = LD32(s + SLIDER_GUI);
        int from = target > 1 ? target - 1 : 2;
        if (gui >= 0x08000000u && !(gui & 3)) {
            uint32_t saved[16], s0 = c->v.s[0];
            memcpy(saved, c->r, sizeof saved);
            c->r[0] = gui, c->r[1] = 0x10u, c->v.f[0] = (float)from;
            guest_call(c, FN_GUI_SET);
            memcpy(c->r, saved, sizeof saved);
            c->v.s[0] = s0;
            c->r[2] = (c->r[2] & ~(BIT_LEFT | BIT_RIGHT | BIT_UP | BIT_DOWN)) | (target > from ? BIT_RIGHT : BIT_LEFT);
        }
    }
    fnhook_call_original(c, FN_SLIDER_UPDATE);
    tone = (int)LD32(s + SLIDER_TONE);
    atomic_store(&g_slider_tone, tone);
    atomic_store(&g_slider_ns, plat_now_ns());
    if (tone == atomic_load(&g_slider_target)) {
        atomic_store(&g_slider_target, -1);
        if (atomic_exchange(&g_slider_pick, false)) atomic_store(&g_confirm, true);  // (a double click: then Confirm)
    }
}

bool menuptr_slider_open(void) {
    uint64_t seen = atomic_load(&g_slider_ns);
    return seen && plat_now_ns() - seen < OPEN_NS;
}
bool menuptr_slider_hit(float x, float y) { return x >= 130.0f && x < 540.0f && y >= 268.0f && y < 392.0f; }
bool menuptr_slider_panel(float x, float y) { return x >= 20.0f && x < 666.0f && y >= 214.0f && y < 558.0f; }
void menuptr_slider_set(float x, bool pick) {
    int t = (int)lroundf((x - 143.0f) / 2.0f);
    t = t < 1 ? 1 : t > SLIDER_MAX ? SLIDER_MAX : t;
    if (pick && t == atomic_load(&g_slider_tone)) return (void)atomic_store(&g_confirm, true);
    atomic_store(&g_slider_pick, pick);
    atomic_store(&g_slider_target, t);
}
void menuptr_slider_step(int d) {
    int t = atomic_load(&g_slider_tone) + d;
    atomic_store(&g_slider_target, t < 1 ? 1 : t > SLIDER_MAX ? SLIDER_MAX : t);
}

// A jump or a page waits for a cursor whose update has not run lately. One that only runs on a press (character
// creation's grids): the host presses Down briefly, so that the menu runs it (the hook gives it its own bits instead).
// One that never ran, known only from its frame - a prompt whose own code moves its choice (Equipment Sets' "Change
// equipment?"): the host presses the way to the cell, a step at a time, and the frame shown there ends the jump
// (menuptr_bar_at); a step that brought it no nearer (the end of the list, or round it) gives the jump up.
static bool needs_nudge(void);
const char *menuptr_nudge_key(bool *nudge) {
    *nudge = false;
    if (!needs_nudge()) return NULL;
    uint32_t lr = atomic_load(&g_page_dir) ? atomic_load(&g_page_lr) : atomic_load(&g_target_lr);
    int target = atomic_load(&g_target), row = 0, col = 0, cols = 1;
    bool ran = true;
    pthread_mutex_lock(&g_cur_lock);
    for (int i = 0; i < MAX_CURSORS; i++)
        if (g_cursors[i].lr == lr) ran = g_cursors[i].seen_ns != 0, row = g_cursors[i].row, col = g_cursors[i].col, cols = g_cursors[i].cols;
    pthread_mutex_unlock(&g_cur_lock);
    if (ran || atomic_load(&g_page_dir) || target < 0) return *nudge = true, "DOWN";
    if (cols < 1) cols = 1;
    int tr = target / cols, tc = target % cols, dist = abs(tr - row) + abs(tc - col);
    static uint64_t mine;  // (the jump these steps are for: the time it was asked at, as this last set it)
    static int last_dist;
    uint64_t asked = atomic_load(&g_asked_ns);
    if (asked == mine && dist >= last_dist) {
        LOG("[menuptr] %08x: cell %d not reached by steps (at %d,%d), given up\n", lr, target, row, col);
        atomic_store(&g_target, -1), atomic_store(&g_click, false);
        return NULL;
    }
    mine = plat_now_ns(), last_dist = dist;
    atomic_store(&g_asked_ns, mine);
    MenuGeom g;
    if (menuptr_variants(lr, &g, 1) < 1) return NULL;
    if (tr != row) return g.dy == 0 && g.dx != 0 ? (tr > row ? "RIGHT" : "LEFT") : (tr > row ? "DOWN" : "UP");
    return g.cdy != 0 && g.cdx == 0 ? (tc > col ? "DOWN" : "UP") : (tc > col ? "RIGHT" : "LEFT");
}

static bool needs_nudge(void) {
    // (a jump or page not done in ASK_NS is given up: its menu stopped - a message over it - and nudging on would hold
    // Down there for good, which kept the message's own Confirm from getting through)
    if ((atomic_load(&g_target) >= 0 || atomic_load(&g_page_dir)) && plat_now_ns() - atomic_load(&g_asked_ns) > ASK_NS) {
        LOG("[menuptr] %08x: cell %d not reached in time, given up\n", atomic_load(&g_target_lr), atomic_load(&g_target));
        atomic_store(&g_target, -1), atomic_store(&g_click, false), atomic_store(&g_page_dir, 0);
        return false;
    }
    uint32_t lr = 0;
    if (atomic_load(&g_page_dir)) lr = atomic_load(&g_page_lr);
    else if (atomic_load(&g_target) >= 0) lr = atomic_load(&g_target_lr);
    if (!lr) return false;
    bool quiet = false;
    uint64_t now = plat_now_ns();
    pthread_mutex_lock(&g_cur_lock);
    for (int i = 0; i < MAX_CURSORS; i++)
        if (g_cursors[i].lr == lr) quiet = now - g_cursors[i].seen_ns > 50000000ull && now - g_cursors[i].bar_ns < OPEN_NS;
    pthread_mutex_unlock(&g_cur_lock);
    return quiet;
}

// Keep the native menu active even when its cursor stops during a popup.
static void keeper_95e9a4(Cpu *c){atomic_store(&keeper465,plat_now_ns());fnhook_call_original(c,0x95e9a4u);}
// Shared numeric entry handler used by item quantities and trades.
static _Atomic uint64_t quantity476_id,quantity476_seen;
uint64_t menuptr_quantity476(void){
    if(menu_recent(&count518_seen,plat_now_ns()))return 0x9336e4;
    if(menu_recent(&quantityDraw520,plat_now_ns()))return atomic_load(&quantityKind520)==1?0x9336e4:0x92ea4c;
    uint64_t seen=atomic_load(&quantity476_seen);
    return seen && g_present_count-seen<=1?atomic_load(&quantity476_id):0;
}
static void quantity476_update(Cpu *c){
    uint64_t id=((uint64_t)c->r[14]<<32)|c->r[0];
    atomic_store(&quantity476_id,id);
    atomic_store(&quantity476_seen,g_present_count);
    fnhook_call_original(c,0x74fa74u);
}
// Use native collection one item at a time. Never invoke the sell stage automatically.
static _Atomic uint64_t meld_seen524;
static _Atomic int meld_request524, meld_stage526;
int meld_stage526_get(void){return atomic_load(&meld_stage526);}
bool meld_ready524(void){return menu_recent(&meld_seen524,plat_now_ns());}
void meld_pick524(int hit){
    if(hit>=-4 && hit<70)atomic_store(&meld_request524,(atomic_load(&meld_stage526)+1)*128+hit+5);
}
void meld_cancel524(void){atomic_store(&meld_request524,-1);}
static void meld_update524(Cpu *c){
    uint32_t obj=c->r[0];unsigned stage=LD8(obj+5);
    uint64_t now=plat_now_ns();
    bool ready=stage==0 || stage==3 || stage==4 || stage==8;
    atomic_store(&meld_stage526,stage);
    atomic_store(&meld_seen524,ready?now:0);
    atomic_store(&keeper465,now);
    static uint32_t owner;
    static int target=-1,previous=-1,attempts;
    static uint32_t previousItem,previousSlot;
    static bool collecting;
    static RewardReceipt receipt;
    int sent_talisman=-1;
    static uint64_t pending587;
    static uint64_t next;
    if(owner!=obj || !ready || (stage!=3 && stage!=4)){collecting=false;target=previous=-1;}
    if(owner!=obj || stage>4 || now>=pending587)pending587=0;
    owner=obj;
    int request=atomic_exchange(&meld_request524,0);
    if(request)pending587=0;
    if(request<0){collecting=false;target=previous=-1;}
    uint32_t g=LD32(0x1a3931cu),pad=g && !(g&3)?LD32(g):0;
    if(pad<0x08000000u || pad>=0xf0000000u || (pad&3)){
        pending587=0;collecting=false;reward_receipt_publish(&receipt);fnhook_call_original(c,0x8df3e8u);return;
    }
    uint32_t press=LD32(pad+0x6bfc),repeat=LD32(pad+0x6c34),key=0;
    if((press&0x60f0u) || (repeat&0xf0u)){pending587=0;collecting=false;target=previous=-1;}
    if(pending587 && stage==3){
        pending587=0;collecting=true;target=previous=-1;attempts=0;next=0;
    }
    if(request>0 && ready && (unsigned)(request/128-1)==stage){
        int hit=request%128-5;
        if(stage==0 || stage==8){
            // Only the box chains appraisal into collection. Never chain into sale.
            if(stage==0 && hit==-4){key=0x2000;pending587=now+15000000000ull;}
            if((stage==0 && hit==-2) || (stage==8 && hit==-3))key=0x2000;
            collecting=false;target=previous=-1;
        }else{
        collecting=hit==-2;target=hit>=0?hit:-1;previous=-1;attempts=0;next=0;
        if(hit==-1){key=0x4000;collecting=false;}
        if(hit==-3){
            // Selling remains an explicit action, only from the action menu.
            if(stage==3){ST8(obj+0xd1,1);key=0x2000;}
            collecting=false;target=-1;
        }
    }
    }
    if(!key && (stage==3 || stage==4) && (collecting || target>=0) && g_present_count>=next){
        if(stage==3){
            ST8(obj+0xd1,0);key=0x2000;
        }else{
            unsigned cols=LD8(obj+0x122),rows=LD8(obj+0x123);
            unsigned total=LD16(obj+0x128);
            if(cols!=10 || rows==0 || rows>7 || total>70){collecting=false;target=-1;}
            else{
                if(previous>=0){
                    // A rejected grant (full box, unavailable item) ends the batch.
                    if(LD32(obj+0x448+previous*60)==2 &&
                       LD32(obj+0x440+previous*60)==previousItem &&
                       LD32(obj+0x444+previous*60)==previousSlot){collecting=false;target=-1;}
                    previous=-1;
                }
                if(collecting){
                    target=-1;
                    for(unsigned i=0;i<total;i++)if(LD32(obj+0x448+i*60)==2){target=(int)i;break;}
                    if(target<0)collecting=false;
                }
                if(target>=0 && (unsigned)target<total){
                    ST16(obj+0x124,target/(cols*rows));
                    ST8(obj+0x120,target%cols);ST8(obj+0x121,(target/cols)%rows);
                    // Refresh description/highlight before the native A action.
                    if(attempts==0){
                        unsigned col=target%cols;
                        ST8(obj+0x120,col==cols-1?col-1:col+1);
                        key=col==cols-1?BIT_RIGHT:BIT_LEFT;attempts=1;
                    }else{
                        key=0x2000;previous=target;
                        if(collecting)sent_talisman=target;
                        previousItem=LD32(obj+0x440+target*60);
                        previousSlot=LD32(obj+0x444+target*60);
                        target=-1;attempts=0;
                    }
                }else target=-1;
            }
        }
        next=g_present_count+5;
    }
    if(key){ST32(pad+0x6bfc,press|key);ST32(pad+0x6c34,repeat&~0xf0u);}
    fnhook_call_original(c,0x8df3e8u);
    if(key){ST32(pad+0x6bfc,press);ST32(pad+0x6c34,repeat);}
    if(sent_talisman>=0 && LD32(obj+0x448+sent_talisman*60)==3)
        reward_receipt_record(&receipt,(1u<<16)|REWARD_RECEIPT_TALISMAN,0);
    if(!collecting)reward_receipt_publish(&receipt);
}
static void keeper_96006c(Cpu *c){atomic_store(&keeper465,plat_now_ns());fnhook_call_original(c,0x96006cu);}
static void keeper_960754(Cpu *c){atomic_store(&keeper465,plat_now_ns());fnhook_call_original(c,0x960754u);}
static void keeper_9612a4(Cpu *c){atomic_store(&keeper465,plat_now_ns());fnhook_call_original(c,0x9612a4u);}
static void keeper_961618(Cpu *c){atomic_store(&keeper465,plat_now_ns());fnhook_call_original(c,0x961618u);}
static _Atomic uint64_t slot472_seen;
static _Atomic int slot472_kind,slot472_request;
int keeper472_kind(void){
    return menu_recent(&slot472_seen,plat_now_ns())?atomic_load(&slot472_kind):-1;
}
void keeper472_pick(int slot){atomic_store(&slot472_request,slot+1);}
static void keeper_962534(Cpu *c){
    uint32_t obj=c->r[0],cur=obj+0x100;
    uint64_t now=plat_now_ns();
    atomic_store(&keeper465,now);
    int kind=LD8(obj+0x2dc);
    bool active=LD8(obj+6)==10 && kind<2;
    static uint32_t owner;
    static int target=-1,tries;
    if(!active || owner!=obj || keeper472_kind()!=kind){
        target=-1;atomic_store(&slot472_request,0);
    }
    owner=obj;
    atomic_store(&slot472_kind,kind);
    atomic_store(&slot472_seen,active?now:0);
    int req=atomic_exchange(&slot472_request,0);
    if(req){target=req-1;tries=6;}
    uint32_t press=LD32(obj+0x40),repeat=LD32(obj+0x44);
    if(active && target>=0 && target/3==kind && target%3<cells_now(cur,&LIST)
       && !(press&0x60f0) && !(repeat&0xf0) && tries-->0){
        // Let the native cursor update the slot preview before confirming.
        int row=LD8(cur+LIST.row);
        if(row==target%3){ST32(obj+0x40,press|0x2000);target=-1;}
        else ST32(obj+0x44,repeat|(row<target%3?BIT_DOWN:BIT_UP));
        fnhook_call_original(c,0x962534u);
        ST32(obj+0x40,press);ST32(obj+0x44,repeat);
    }else {target=-1;fnhook_call_original(c,0x962534u);}
}
static void keeper_964890(Cpu *c){atomic_store(&keeper465,plat_now_ns());fnhook_call_original(c,0x964890u);}
static void keeper_965fe8(Cpu *c){atomic_store(&keeper465,plat_now_ns());fnhook_call_original(c,0x965fe8u);}
static void keeper_9661e8(Cpu *c){
    atomic_store(&keeper465,plat_now_ns());atomic_store(&transfer470,plat_now_ns());
    fnhook_call_original(c,0x9661e8u);
}
static void keeper_966f48(Cpu *c){
    uint32_t obj=c->r[0];
    atomic_store(&keeper465,plat_now_ns());
    unsigned stage=(LD32(obj+4)>>16)&255;
    atomic_store(&training470,stage==8?plat_now_ns():0);
    int request=atomic_exchange(&training470_request,0);
    if(request && stage==8){
        int value=request-1,row=value/2;
        uint32_t bit=value%2?BIT_RIGHT:BIT_LEFT;
        uint32_t pressed=LD32(obj+0x40),repeat=LD32(obj+0x44);
        ST8(obj+0x179,row);
        ST32(obj+0x40,(pressed&~0xf0u)|bit);
        ST32(obj+0x44,(repeat&~0xf0u)|bit);
        fnhook_call_original(c,0x966f48u);
        ST32(obj+0x40,pressed);ST32(obj+0x44,repeat);
    }else fnhook_call_original(c,0x966f48u);
}
static void keeper_968d68(Cpu *c){atomic_store(&keeper465,plat_now_ns());fnhook_call_original(c,0x968d68u);}
static void keeper_969b30(Cpu *c){atomic_store(&keeper465,plat_now_ns());fnhook_call_original(c,0x969b30u);}
static void keeper_96a6b4(Cpu *c){atomic_store(&keeper465,plat_now_ns());fnhook_call_original(c,0x96a6b4u);}
static void keeper_99e83c(Cpu *c){atomic_store(&keeper465,plat_now_ns());fnhook_call_original(c,0x99e83cu);}
static void keeper_99faf0(Cpu *c){atomic_store(&keeper465,plat_now_ns());fnhook_call_original(c,0x99faf0u);}
static void keeper_9a0230(Cpu *c){atomic_store(&keeper465,plat_now_ns());fnhook_call_original(c,0x9a0230u);}
static void keeper_9a0858(Cpu *c){atomic_store(&keeper465,plat_now_ns());fnhook_call_original(c,0x9a0858u);}
static void keeper_9a1070(Cpu *c){atomic_store(&keeper465,plat_now_ns());fnhook_call_original(c,0x9a1070u);}
static _Atomic uint64_t finish483_seen;
static atomic_bool finish483_request;
bool keeper483_finish_ready(void){return menu_recent(&finish483_seen,plat_now_ns());}
void keeper483_finish(void){atomic_store(&finish483_request,true);}
static _Atomic int collect480_request;
static _Atomic uint64_t collect480_seen;
void keeper480_collect(int group){
    if(group>=0 && group<3)atomic_store(&collect480_request,group+1);
}
void keeper480_cancel(void){atomic_store(&collect480_request,-1);}
bool keeper480_ready(void){return menu_recent(&collect480_seen,plat_now_ns());}
static uint32_t collect480_key(int step){
    if(!(step&1))return 0x2000u;
    int cell=step/2;
    return cell==9 || cell==19?BIT_DOWN:cell<9 || cell>=20?BIT_RIGHT:BIT_LEFT;
}
static int trade_group=-1;
static RewardReceipt trade_receipt;
static void keeper_trade_update(Cpu *c){
    uint32_t obj=c->r[0],stage=LD32(obj+4)>>24;
    uint64_t now=plat_now_ns();
    atomic_store(&keeper465,now);
    atomic_store(&finish483_seen,stage<=5?now:0);
    bool ready=stage<=2;
    atomic_store(&collect480_seen,ready?now:0);
    static int step;
    static uint32_t owner;
    static uint64_t next;
    int request=atomic_exchange(&collect480_request,0);
    if(request<0 || !ready || (trade_group>=0 && owner!=obj))trade_group=-1;
    if(request>0 && ready){reward_receipt_publish(&trade_receipt);trade_group=request-1;step=stage==2?-1:stage==1?-3:-2;owner=obj;next=0;}
    uint32_t press=LD32(obj+0x80),repeat=LD32(obj+0x84);
    if((press&0x60f0u) || (repeat&0xf0u))trade_group=-1;
    if(trade_group>=0 && g_present_count>=next){
        uint32_t key;
        if(step==-3){
            // Return from pouch collection to its action menu.
            ST32(obj+0x80,press|0x4000u);step=-2;
            next=g_present_count+4;
            fnhook_call_original(c,0x9a3480u);
            ST32(obj+0x80,press);ST32(obj+0x84,repeat);return;
        }
        if(step==-2){
            if(stage!=0){trade_group=-1;fnhook_call_original(c,0x9a3480u);return;}
            // Row 1 is Send to Item Box. Let the game open that destination.
            ST8(obj+0x185,1);ST32(obj+0x80,press|0x2000u);step=-1;
            next=g_present_count+4;
            fnhook_call_original(c,0x9a3480u);
            ST32(obj+0x80,press);ST32(obj+0x84,repeat);return;
        }
        if(stage!=2){trade_group=-1;fnhook_call_original(c,0x9a3480u);return;}
        if(step<0){
            // Make an ordinary native step onto the top-left cell to refresh its preview.
            ST8(obj+0x2ad,trade_group*3);ST8(obj+0x2ac,1);
            key=BIT_LEFT;step=0;
        }else{
            key=collect480_key(step++);
            if(step==59)trade_group=-1;
        }
        if(key==0x2000u)ST32(obj+0x80,press|key);
        else ST32(obj+0x84,repeat|key);
        uint32_t slot=key==0x2000u?reward_trade_slot(LD8(obj+0x2ac),LD8(obj+0x2ad)):0;
        uint32_t before=slot?LD32(slot):0;
        next=g_present_count+4;
        fnhook_call_original(c,0x9a3480u);
        if(slot)reward_receipt_record(&trade_receipt,before,LD32(slot));
        ST32(obj+0x80,press);ST32(obj+0x84,repeat);
    }else fnhook_call_original(c,0x9a3480u);
}
static void keeper_9a3480(Cpu *c){
    keeper_trade_update(c);
    if(trade_group<0)reward_receipt_publish(&trade_receipt);
}
static void keeper_9a4b7c(Cpu *c){atomic_store(&keeper465,plat_now_ns());fnhook_call_original(c,0x9a4b7cu);}
static void keeper_9a60dc(Cpu *c){uint32_t obj=c->r[0];atomic_store(&keeper465,plat_now_ns());fnhook_call_original(c,0x9a60dcu);atomic_store(&quantity468,((LD32(obj+4)>>16)&255)==1?plat_now_ns():0);}
static void keeper_9a6554(Cpu *c){uint32_t obj=c->r[0];atomic_store(&keeper465,plat_now_ns());fnhook_call_original(c,0x9a6554u);atomic_store(&quantity468,((LD32(obj+4)>>16)&255)==1?plat_now_ns():0);}
static void keeper_9a69cc(Cpu *c){atomic_store(&keeper465,plat_now_ns());fnhook_call_original(c,0x9a69ccu);}
static void keeper_9a77e8(Cpu *c){atomic_store(&keeper465,plat_now_ns());fnhook_call_original(c,0x9a77e8u);}
static void equipment487_update(Cpu *c){
    atomic_store(&equipment487_seen,plat_now_ns());
    fnhook_call_original(c,0x926408u);
}
// After successful naming, both recruitment paths call 0x974d3c and
// display message 11. The confirmation prompt and keyboard are earlier states.
static _Atomic uint64_t recruit_result_seen;
static _Atomic unsigned recruit_result_id;
static bool recruit_result_state(uint16_t state) {
    return state == 0x0202 || state == 0x0207;
}
unsigned recruit_result_epoch(void) {
    if (!menu_recent(&recruit_result_seen, plat_now_ns())) return 0;
    return atomic_load(&recruit_result_id);
}
static void recruit489_update(Cpu *c){
    uint32_t obj = c->r[0];
    uint64_t now = plat_now_ns();
    if (recruit_result_state(LD16(obj + 4))) {
        if (!menu_recent(&recruit_result_seen, now)) atomic_fetch_add(&recruit_result_id, 1);
        atomic_store(&recruit_result_seen, now);
    } else {
        atomic_store(&recruit_result_seen, 0);
    }
    atomic_store(&recruit489_seen,plat_now_ns());
    atomic_store(&keeper465,plat_now_ns());
    fnhook_call_original(c,0x96ecb0u);
    if (!recruit_result_state(LD16(obj + 4))) atomic_store(&recruit_result_seen, 0);
}
static void instructor490_update(Cpu *c){
    atomic_store(&instructor490_seen,plat_now_ns());
    atomic_store(&keeper465,plat_now_ns());
    fnhook_call_original(c,0x911b70u);
}
// Title language selection uses its own seven-value widget, not the list cursor.
// Stage 1 consumes the pressed bits. Leave the confirmation and save dialog to the game.
static _Atomic uint64_t language567_seen;
static _Atomic int language567_target;
bool language567_active(void){
    uint64_t t=atomic_load(&language567_seen);
    return t && plat_now_ns()-t<OPEN_NS;
}
void language567_pick(int id){
    if(language567_active() && ((id>=1 && id<=5) || id==7 || id==8 || id==-1))
        atomic_store(&language567_target,id);
}
static void language567_update(Cpu *c){
    const uint32_t obj=c->r[0];
    bool active=LD8(obj+6)==1;
    int id=atomic_exchange(&language567_target,0);
    if(!active || !language567_active())id=0;
    atomic_store(&language567_seen,active?plat_now_ns():0);
    uint32_t pad=0,old=0;
    if(id){
        uint32_t list=LD32(obj+0x34), widget=list?LD32(list+8):0;
        uint32_t global=LD32(0x1a3931cu);
        pad=global?LD32(global):0;
        if(!widget || !pad || (pad&3) || (widget&3))pad=0;
        if(pad){
            old=LD32(pad+0x6bfc);
            if(old&0x60f0u)pad=0;
            else{
                if(id>0){
                    ST32(widget+0x78,id);
                    ST32(widget+0x4c,LD32(widget+0x4c)|0x400000u);
                }
                ST32(pad+0x6bfc,old|(id>0?0x2000u:0x4000u));
                LOG("[Xth] title language touch %d\n",id);
            }
        }
    }
    fnhook_call_original(c,0x88916cu);
    if(pad)ST32(pad+0x6bfc,old);
    if(LD8(obj+6)!=1 || LD8(obj+5)!=5)atomic_store(&language567_seen,0);
}
void menuptr_init(void) {
    fnhook_set(0x88916cu,hle_register("menuptr:language567",language567_update));
    fnhook_set(0x84bc40u,hle_register("menuptr:prompt529",prompt_update529));
    fnhook_set(0x946050u,hle_register("menuptr:palico527",palico_board527));
    fnhook_set(0x8df3e8u,hle_register("menuptr:meld524",meld_update524));
    fnhook_set(0x74fd94u,hle_register("menuptr:choice_alt513",choice_alt513));
    fnhook_set(0x911b70u, hle_register("menuptr:instructor490",instructor490_update));
    fnhook_set(0x96ecb0u, hle_register("menuptr:recruit489",recruit489_update));
    fnhook_set(0x926408u, hle_register("menuptr:equipment487",equipment487_update));
    fnhook_set(0x95e9a4u, hle_register("menuptr:keeper_95e9a4",keeper_95e9a4));
    fnhook_set(0x96006cu, hle_register("menuptr:keeper_96006c",keeper_96006c));
    fnhook_set(0x960754u, hle_register("menuptr:keeper_960754",keeper_960754));
    fnhook_set(0x9612a4u, hle_register("menuptr:keeper_9612a4",keeper_9612a4));
    fnhook_set(0x961618u, hle_register("menuptr:keeper_961618",keeper_961618));
    fnhook_set(0x962534u, hle_register("menuptr:keeper_962534",keeper_962534));
    fnhook_set(0x964890u, hle_register("menuptr:keeper_964890",keeper_964890));
    fnhook_set(0x965fe8u, hle_register("menuptr:keeper_965fe8",keeper_965fe8));
    fnhook_set(0x9661e8u, hle_register("menuptr:keeper_9661e8",keeper_9661e8));
    fnhook_set(0x966f48u, hle_register("menuptr:keeper_966f48",keeper_966f48));
    fnhook_set(0x968d68u, hle_register("menuptr:keeper_968d68",keeper_968d68));
    fnhook_set(0x969b30u, hle_register("menuptr:keeper_969b30",keeper_969b30));
    fnhook_set(0x96a6b4u, hle_register("menuptr:keeper_96a6b4",keeper_96a6b4));
    fnhook_set(0x99e83cu, hle_register("menuptr:keeper_99e83c",keeper_99e83c));
    fnhook_set(0x99faf0u, hle_register("menuptr:keeper_99faf0",keeper_99faf0));
    fnhook_set(0x74fa74u, hle_register("menuptr:quantity476",quantity476_update));
    fnhook_set(0x9a0230u, hle_register("menuptr:keeper_9a0230",keeper_9a0230));
    fnhook_set(0x9a0858u, hle_register("menuptr:keeper_9a0858",keeper_9a0858));
    fnhook_set(0x9a1070u, hle_register("menuptr:keeper_9a1070",keeper_9a1070));
    fnhook_set(0x9a3480u, hle_register("menuptr:keeper_9a3480",keeper_9a3480));
    fnhook_set(0x9a4b7cu, hle_register("menuptr:keeper_9a4b7c",keeper_9a4b7c));
    fnhook_set(0x9a60dcu, hle_register("menuptr:keeper_9a60dc",keeper_9a60dc));
    fnhook_set(0x9a6554u, hle_register("menuptr:keeper_9a6554",keeper_9a6554));
    fnhook_set(0x9a69ccu, hle_register("menuptr:keeper_9a69cc",keeper_9a69cc));
    fnhook_set(0x9a77e8u, hle_register("menuptr:keeper_9a77e8",keeper_9a77e8));

    g_probe = getenv("MHGU_MENUPTR_PROBE") != NULL;
    geoms_load();
    fnhook_set(FN_CURSOR_UPDATE, hle_register("menuptr:cursor_update", cursor_update));
    fnhook_set(FN_PALETTE_UPDATE, hle_register("menuptr:pigment", pigment_update));
    fnhook_set(0x9201ccu, hle_register("menuptr:box_decorations", box_decorations));
    fnhook_set(0x921a30u, hle_register("menuptr:box_kinsect", box_kinsect));
    fnhook_set(0x913db8u, hle_register("menuptr:box453", box453_update));
    fnhook_set(0x920ff8u, hle_register("menuptr:box_charm", box_charm));
    fnhook_set(0x924c7cu, hle_register("menuptr:box_replace", box_replace));
    fnhook_set(0x9254acu, hle_register("menuptr:box_equipment_sale", box_equipment_sale));
    fnhook_set(0x923ea0u, hle_register("menuptr:box_sell", box_sell));
    fnhook_set(0x919a7cu, hle_register("menuptr:box_register_preset", box_register_preset));
    fnhook_set(0x91a198u, hle_register("menuptr:box_move_preset", box_move_preset));
    fnhook_set(0x91a838u, hle_register("menuptr:box_remove_preset", box_remove_preset));
    fnhook_set(0x91bbe4u, hle_register("menuptr:box_item_swap", box_item_swap));
    fnhook_set(0x91c02cu, hle_register("menuptr:box_item_sell", box_item_sell));
    fnhook_set(FN_BOX_MATERIALS, hle_register("menuptr:box_materials", box_materials_update));
    fnhook_set(FN_BOX_PIGMENT, hle_register("menuptr:box_pigment", box_pigment_update));
    fnhook_set(FN_BOX_SUPPLY, hle_register("menuptr:box_supply", box_supply_update));
    fnhook_set(FN_GRID_UPDATE, hle_register("menuptr:grid_update", grid_update));
    fnhook_set(FN_GRID_UPDATE2, hle_register("menuptr:grid_update2", grid_update2));
    fnhook_set(FN_SLIDER_UPDATE, hle_register("menuptr:slider_update", slider_update));
    fnhook_set(FN_CHOICE_UPDATE, hle_register("menuptr:choice_update", choice_update));
    fnhook_set(FN_LIST_WIDGET, hle_register("menuptr:list_widget", list_widget));
    fnhook_set(FN_MIX_UPDATE, hle_register("menuptr:mix_update", mix_update));
    fnhook_set(FN_MIX_LIST_UPDATE, hle_register("menuptr:mix_list_update", mix_list_update));
    fnhook_set(FN_MIX_POPUP_VISIBLE, hle_register("menuptr:mix_popup_visible", mix_popup_visible));
}

bool menuptr_world614(void) { Cursor c; return pointer_menu(&c) && (c.lr==CALL_WORLD_ROWS || c.lr==CALL_WORLD_COLS); }
