#include "repeat_a656.h"
// Touch controls for phones, in the Monster Hunter style: bronze-rimmed dark discs with cream glyphs and the game's
// button letter on a small badge.
//   - left thumb: floating mode hides the idle stick and places it at the initial touch; fixed mode uses the saved
//     layout position. The knob follows the thumb inside the rim; a light tilt walks, and sliding past the rim runs
//     [Touch] AutoR optionally holds the native R there, only with the weapon sheathed; it never sends camera input
//   - one common layout in town, quests and every weapon: A / X attack buttons, R aim, B dodge,
//     Y sheathe, optional shoulders and six named combo buttons; no layout-cycle control
//   - while a menu of the game's is open (the pause menu, the item pouch, a shop, a yes / no: its windows are drawn
//     on layer 97, nvn/vulkan/exec.c touch_hud_menu), the left stick keeps the selected mode and moves the hunter. A
//     screen drag outside the controls moves the cursor with d-pad taps; the stick does not select menu entries
//     The visible buttons keep their layout and positions when menus open or close. A screen drag elsewhere also
//     moves the cursor, a step every so far, as a list on a phone
//     A tap on a recognized menu cell outside visible controls selects and confirms it; game buttons keep their presses.
//   - the game's own HUD, moved out of the thumbs' way (nvn/vulkan/exec.c): a tap on the item bar (bottom middle)
//     uses the item, a swipe on it turns the bar; a tap on a Hunter Art's panel (top right) performs it; a tap on the
//     target camera's icon toggles lock-on; holding it cycles the target (the camera keeps turning to the selected monster;
//     a controller's right stick click does the same, runtime/host_input.c)
//   - a bow's charge button (X for Type 1, R for Type 2) retains its native charge-and-drag aiming gesture
//   - hold a game button and drag to turn the camera while keeping that button pressed; bow charge, sticks,
//     d-pad and item selection keep their own gestures
//   - anywhere else: dragging turns the camera by the angle moved, as in a phone game (the hunt camera's own angles,
//     runtime/hle/mousecam.c; elsewhere as the right stick); a double tap centres it (L)
// Every control can be moved and resized (the layout editor: a long press on the settings button, or the settings
// menu's Controls page), kept in touch_layout_common.txt; named templates also store all six combo definitions.
// Fingers come from the host's main thread (touch_event, touch_input: runtime/host_input.c); the game thread draws
// (touch_draw, from runtime/overlay.cpp's frame); the render thread says where the moved HUD parts are
// (touch_hud_piece / touch_hud_frame). While the port's settings menu is open, fingers are its mouse.
// Shown while no controller is connected ([Touch] Controls = Auto), always (On) or never (Off).
#include <SDL3/SDL.h>
#ifdef __ANDROID__
#include <jni.h>
#endif

#include <algorithm>
#include <atomic>
#include <cfloat>
#include <cmath>
#include <cstdio>
#include <sys/stat.h>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <memory>
#include <vector>

#include "xth_ui.h"
#include "icon_dock597.h"
#include "hle/aim611.h"

#include "config.h"
#include "app_actions.h"
#include "settings_panel.h"
#include "ordered_combo.h"
#include "auto_run.h"
extern "C" {
#include "romfs.h"
extern volatile uint64_t g_present_count;
#include "../updater/updater.h"
uint64_t plat_now_ns(void);
extern volatile uint64_t g_town_ns;  // (hle/quickhunt.c: a town's walking-around update)
bool weapon_auto_run_allowed(void);
bool weapon_prowler_run_allowed(void);
bool weapon_auto_run_stamina(bool *rest);
int weapon_valor_sheathing552(void);
int swipe_drawn601(void);
uint32_t xa_poll604(void);
void slash_set606(uint32_t,int);
int weapon_followups569(uint32_t);
void trace_y573(void);
float weapon_command_frame714(uint32_t h);
bool weapon_chord_pending720(void);
unsigned swipe_window583(uint32_t,int,float*);
bool preinput_blocked721(uint32_t,int,int);
unsigned preinput_table721(uint32_t);
unsigned slash_window582(uint32_t,int,float*);
int slash_held582(uint32_t);
void slash_axes579(uint32_t,int,int*,int*);
int valor_gate575(uint32_t,int,int);
int weapon_drawn(void);  // (hle/weapon.c: 1 the weapon out, 0 sheathed, -1 not known)
#include "hle/input.h"
#include "hle/itembar.h"
#include "hle/hudbar.h"
#include "hle/menuptr.h"
#include "hle/reward_receipt.h"
#include "reward_names.h"
#include "hle/mousecam.h"
#include "hunter_touch548.h"
#include "hle/se_sound.h"
SDL_Window *ui_window(void);
bool host_input_press(const char *button, unsigned frames);
bool host_input_press_after(const char *button,unsigned delay,unsigned frames);
}
#include "haptics.h"  // (a short tick on the phone when a control is pressed)
#include "overlay.h"
#include "settings_locale.h"
#include "touch.h"
#include "primary_touch525.h"
#include "palico_touch527.h"
#include "outside_guard529.h"
#include "hub_detail571.h"
extern "C" bool prompt_active529(void);
extern "C" unsigned prompt_epoch529(void);
extern "C" int prompt_hit529(float,float);
extern "C" void prompt_choose529(int,unsigned);
extern "C" bool palico_three_pages711(void);
extern "C" bool palico_active527(void);
extern "C" bool palico_color527(void);
extern "C" unsigned palico_epoch_get527(void);
extern "C" uint32_t palico_hit527(float,float,int *,int *);
extern "C" bool palico_commit527(uint32_t,unsigned,int,int,float,float);
extern "C" bool host_input_mouse_free(void);
#include "village_touch512.h"
#include "delivery_prompt770.h"
extern "C" bool delivery_active770(void);
extern "C" unsigned delivery_epoch771(void);
extern "C" void delivery_choose771(int,unsigned);
#include "smith_layout550.h"
extern "C" bool smith_active550(void);
extern "C" bool menuptr_town_modal512(void);
extern "C" bool menuptr_dialogue518(void);
extern "C" unsigned menuptr_list518(void);
extern "C" int quantity_panel520(void);
extern "C" bool meld_ready524(void);
extern "C" int meld_stage526_get(void);
extern "C" void meld_pick524(int);
extern "C" void meld_cancel524(void);
extern "C" int visible_choice522(void);
extern "C" unsigned choice_epoch522(void);
extern "C" void choose522(int,unsigned);
extern "C" bool menuptr_choice513(void);
#include "touch_hud_mesh.h"
#include "adaptive_slide.h"
#include "perfstats.h"

#include "hud_names.h"
#include "hud_itm_map.h"
extern int g_icon_id, g_icon_w, g_icon_h;
extern const short *g_hud_rect;
extern const short *g_hud_cell;
extern const unsigned char *g_hud_rgb;
extern int g_hud_id_max;
extern int g_wheel_icon_id, g_wheel_icon_w, g_wheel_icon_h;
extern const unsigned char *g_wheel_item_index, *g_wheel_item_color;
extern const uint32_t *g_wheel_item_palette;
extern int g_wheel_item_id_count, g_wheel_item_palette_count;
extern int g_prowler_icon_id,g_prowler_icon_w,g_prowler_icon_h;
extern const unsigned char *g_prowler_action_color;
extern const uint32_t *g_prowler_action_palette;
extern const char *const *g_prowler_action_name;
extern int g_corner_id, g_corner_w, g_corner_h;
extern const short *g_corner_rect;
extern ImFont *g_hud_font;
extern "C" volatile int g_hudoff;

extern "C" int presence_in_quest(void);
extern "C" uint32_t combowin_input_updates(void);

// Only the outer 30 percent of the radius is shaded. The inner disk is untouched.
static void range481_gradient(ImDrawList *dl,ImVec2 c,float radius,bool selected,float width,int style){
    const unsigned rgb=style>0?unsigned(style-1):0x56e0ffu;
    const int red=rgb>>16, green=(rgb>>8)&255, blue=rgb&255;
    const int sectors=96,rings=24;
    const ImVec2 uv=ImGui::GetFontTexUvWhitePixel();
    const unsigned base=dl->_VtxCurrentIdx;
    dl->PrimReserve(rings*sectors*6,(rings+1)*sectors);
    for(int ring=0;ring<=rings;ring++){
        float t=float(ring)/rings;
        float distance=.70f+.30f*t;
        float strength=t*t*(3.f-2.f*t);
        int alpha=int((selected?1.f:.65f)*strength*76.f);
        ImU32 col=style>0?IM_COL32(red,green,blue,alpha):
            IM_COL32(int(208-122*strength),int(246-22*strength),255,alpha);
        for(int j=0;j<sectors;j++){
            float a=6.28318530718f*j/sectors;
            dl->PrimWriteVtx(ImVec2(c.x+cosf(a)*radius*distance,c.y+sinf(a)*radius*distance),uv,col);
        }
    }
    for(int ring=0;ring<rings;ring++)for(int j=0;j<sectors;j++){
        unsigned a=base+ring*sectors+j,b=base+ring*sectors+(j+1)%sectors;
        unsigned d=a+sectors,e=b+sectors;
        dl->PrimWriteIdx(a);dl->PrimWriteIdx(b);dl->PrimWriteIdx(d);
        dl->PrimWriteIdx(b);dl->PrimWriteIdx(e);dl->PrimWriteIdx(d);
    }
    dl->AddCircle(c,radius,IM_COL32(red,green,blue,selected?235:150),96,width);
}
static bool draw_wheel_item_icon(ImDrawList *draw, ImTextureRef texture, const ImFontAtlasRect &atlas,
                                int item_id, ImVec2 min, ImVec2 max, unsigned char alpha) {
    if (item_id < 0 || (item_id & 1)) return false;
    const int wheel_item_id = item_id / 2;
    if (g_wheel_icon_id < 0 || !g_wheel_item_index || !g_wheel_item_color || !g_wheel_item_palette ||
        wheel_item_id >= g_wheel_item_id_count || (item_id != 492 && g_wheel_item_index[wheel_item_id] >= 100)) return false;
    unsigned color = g_wheel_item_color[wheel_item_id];
    if (color >= g_wheel_item_palette_count) color = 0;
    // MOD 0.51 maps the alchemy item to missing sprite 105; its matching barrel artwork is sprite 99.
    unsigned sprite = item_id == 492 ? 99 : item_id >= 200 && item_id <= 408 ? g_wheel_item_index[100]
                                                      : g_wheel_item_index[wheel_item_id];
    float u0 = atlas.uv0.x + (sprite % 10) * 96.0f / g_wheel_icon_w * (atlas.uv1.x - atlas.uv0.x);
    float v0 = atlas.uv0.y + (sprite / 10) * 96.0f / g_wheel_icon_h * (atlas.uv1.y - atlas.uv0.y);
    float u1 = atlas.uv0.x + (sprite % 10 * 96 + 96) / (float)g_wheel_icon_w * (atlas.uv1.x - atlas.uv0.x);
    float v1 = atlas.uv0.y + (sprite / 10 * 96 + 96) / (float)g_wheel_icon_h * (atlas.uv1.y - atlas.uv0.y);
    unsigned tint = g_wheel_item_palette[color];
    // The MOD stores AARRGGBB values and passes them directly as ImGui packed colors.
    // On little-endian ImGui this displays the low byte as red and the high color byte as blue.
    draw->AddImage(texture, min, max, ImVec2(u0, v0), ImVec2(u1, v1),
                   IM_COL32(tint & 255, (tint >> 8) & 255, (tint >> 16) & 255, alpha));
    return true;
}

static bool draw_prowler_action_icon(ImDrawList *draw, ImTextureRef texture,
                                     const ImFontAtlasRect &atlas, int action,
                                     ImVec2 center, float size, unsigned char alpha = 255) {
    if(g_prowler_icon_id<0||!g_prowler_action_color||!g_prowler_action_palette||action<=0||action>=58)return false;
    unsigned color=g_prowler_action_color[action];if(color>=17)color=0;
    unsigned tint=g_prowler_action_palette[color];
    const int x=(action%7)*96,y=(action/7)*96;
    float uw=atlas.uv1.x-atlas.uv0.x,vh=atlas.uv1.y-atlas.uv0.y;
    ImVec2 uv0(atlas.uv0.x+x/(float)g_prowler_icon_w*uw,atlas.uv0.y+y/(float)g_prowler_icon_h*vh);
    ImVec2 uv1(atlas.uv0.x+(x+96)/(float)g_prowler_icon_w*uw,atlas.uv0.y+(y+96)/(float)g_prowler_icon_h*vh);
    draw->AddImage(texture,{center.x-size*.5f,center.y-size*.5f},
                   {center.x+size*.5f,center.y+size*.5f},uv0,uv1,
                   IM_COL32(tint&255,(tint>>8)&255,(tint>>16)&255,alpha));
    return true;
}

volatile int g_touch_hud;
volatile int g_touch_bar;
volatile int g_touch_ammo617;
volatile int g_bow_bar549;
volatile int g_touch_cat_bar;
volatile float g_touch_zone_dx[TZ_COUNT], g_touch_zone_dy[TZ_COUNT], g_touch_zone_scale[TZ_COUNT];
static std::atomic<int> g_layout_touch_show[TB_COUNT];
static std::atomic<bool> g_layout_touch_show_ready;
static std::atomic<bool> g_editor_visible;
static bool editor_show_draft_active;

namespace {
struct HudAlias { int supply, base; };
static const HudAlias hud_alias[] = {
    {3432, 18},   // 应急药        <- 回复药
    {3434, 20},   // 应急药G      <- 回复药G
    {3436, 100},  // 随身食物      <- 烤熟的肉
    {3438, 88},   // 随身烤肉组合  <- 烤肉组合
    {3440, 112},  // 随身砥石      <- 砥石
    {3442, 168},  // 随身麻痹陷阱  <- 麻痹陷阱
    {3444, 142},  // 补给闪光球    <- 闪光球
    {3446, 144},  // 补给音爆弹    <- 音爆弹
    {3448, 56},   // 补给秘药      <- 秘药
    {3450, 62},   // 补给生命粉尘  <- 生命粉尘
    {3452, 64},   // 补给大粉尘    <- 大生命粉尘
    {3454, 166},  // 补给地洞      <- 地洞
    {3456, 178},  // 补给大桶爆弹  <- 大桶爆弹
    {3458, 66},   // 狩技饮料补给  <- 狩技饮料
    {3470, 154},  // 补给回归球    <- 回归球
};
static inline int hud_icon_base(int iid) {
    for (const auto &a : hud_alias) if (a.supply == iid) return a.base;
    return iid;
}



const float PI = 3.14159265f;
#define B(x) (1ull << (x))

// ------------------------------------------------------------------ the controls and their default places
enum Ctl {
    C_ATTACK, C_DODGE, C_R, C_ZR, C_ZL, C_L, C_MENU, C_MAP, C_SETTINGS, C_SHEATHE, C_RUN, C_HEAVY, C_LIGHT, C_CORNER,
    C_HMINUS, C_R3, C_HDPAD, C_COMBO, C_COMBO_END = C_COMBO + TOUCH_COMBOS - 1,
    C_RFIRE, C_RSECOND, C_RAIM, C_RSPECIAL, C_RDODGE, C_RSHEATHE, C_AMMO_UP, C_AMMO_DOWN,  // (a bow's or a bowgun's)
    C_RX, C_RA, C_RB, C_RY,
    C_LAYOUT, C_DPAD_TOGGLE, C_STICK, C_RSTICK, C_RSTICK_TOGGLE, C_LOCK, C_WHEEL, C_RSTICK_R,
    C_DPAD, C_MPILL, C_FX, C_FY, C_MINUS, C_ML, C_MR,  // (the menu layout's: saved d-pad and fixed face buttons)
    C_MZL, C_MZR,                                       // (and ZL / ZR beside L / R, when [Touch] ShowMenuZL / ZR say so)
    C_COUNT
};
const int C_LAID = C_RY + 1;
enum Icon { I_ATTACK, I_DODGE, I_SHIELD, I_BURST, I_TARGET_SELECT, I_CAMERA, I_MENU, I_MAP, I_GEAR, I_SHEATHE, I_RUN, I_STICK, I_DPAD,
            I_LETTER, I_MINUS, I_COMBO, I_SHOT, I_BOW, I_RELOAD, I_SCOPE, I_CROUCH, I_COATING, I_MELEE, I_GATHER, I_UP, I_DOWN, I_LOCK };

struct Def {
    const char *key, *name;  // in touch_layout.txt; in the layout editor
    Icon icon;
    const char *letter;      // the game's button, on the badge
    uint64_t buttons;
    bool right;              // placed from the screen's right edge (else from the left)
    float x, y, r;           // the default centre (screen heights from that edge and from the bottom) and radius (the
                             // attack pill: half its thickness; the stick: its base)
};
// The attack pill lies along the right thumb's arc (rising to the right, 40 degrees), both halves as far from the
// screen's corner; R (aim) by its lower end, beside the light attack; B (dodge) below it, in the corner; the small
// buttons on an arc above it; the menus in a column at the left edge, below the status
const Def DEFS[C_COUNT] = {
    {"attack", "Attack  A / X", I_ATTACK, "", 0, true, .255f, .27f, .085f},
    {"dodge", "Dodge  B", I_DODGE, "B", B(BTN_B), true, .10f, .12f, .056f},
    {"guard", "Aim  R", I_SCOPE, "R", B(BTN_R), true, .505f, .095f, .058f},
    {"zr", "Special  ZR", I_BURST, "ZR", B(BTN_ZR), true, .075f, .68f, .045f},
    {"target", "Target  ZL", I_TARGET_SELECT, "ZL", B(BTN_ZL), true, .19f, .70f, .045f},
    {"camera", "Camera  L", I_CAMERA, "L", B(BTN_L), true, .31f, .64f, .045f},
    {"menu", "Menu  +", I_MENU, "+", B(BTN_PLUS), false, .065f, .55f, .046f},
    {"map", "Left stick click", I_MAP, "L3", B(BTN_LSTICK), false, .065f, .43f, .046f},  // (the minimap on / off; the whole map:
                                                                                  // the game's menu, Y)
    {"settings", "Settings", I_GEAR, "", 0, false, .065f, .67f, .040f},
    // sheathe: Y with the weapon out (sheathed, Y uses the item: the item bar's tap); left of the pill's upper half
    {"sheathe", "Sheathe  Y", I_SHEATHE, "Y", B(BTN_Y), true, .44f, .44f, .046f},
    {"run", "Run", I_RUN, "", 0, false, .29f, .52f, .044f},  // (not shown: the stick's rim runs; kept for the file's order)
    // the attack buttons as three of their own (STYLE_SEPARATE), and as one band round the screen's corner (STYLE_CORNER:
    // x, y the band's outer edge from the screen's edges, r the radius of its middle line at the bend)
    {"heavy", "Heavy attack  A", I_ATTACK, "A", B(BTN_A), true, .16f, .33f, .078f},
    {"light", "Light attack  X", I_ATTACK, "X", B(BTN_X), true, .34f, .17f, .078f},
    {"corner", "Attack and guard", I_ATTACK, "", 0, true, .03f, .03f, .26f},
    // off by default, like ZL, ZR, L and L3 ([Touch] Show*): the game's buttons a hunt can do without
    {"minus_hunt", "Minus  -", I_MINUS, "-", B(BTN_MINUS), false, .18f, .67f, .046f},
    {"r3", "Right stick click", I_LETTER, "R3", B(BTN_RSTICK), true, .075f, .56f, .045f},
    {"dpad_hunt", "D-pad", I_DPAD, "", 0, false, .33f, .60f, .105f},
    // the player's own ([Touch] Combo1..): what they press and their label are in the settings
    {"combo1", "", I_COMBO, "", 0, true, .60f, .30f, .052f},
    {"combo2", "", I_COMBO, "", 0, true, .60f, .44f, .052f},
    {"combo3", "", I_COMBO, "", 0, true, .60f, .58f, .052f},
    {"combo4", "", I_COMBO, "", 0, true, .73f, .30f, .052f},
    {"combo5", "", I_COMBO, "", 0, true, .73f, .44f, .052f},
    {"combo6", "", I_COMBO, "", 0, true, .73f, .58f, .052f},
    // a bow's or a bowgun's (their buttons: ranged_buttons): the shot large under the thumb, the rest in an arc round it,
    // the dodge in the corner, the ammo arrows beside the item bar
    {"fire", "Fire / shoot", I_SHOT, "", 0, true, .215f, .26f, .115f},
    {"second", "Reload / melee", I_RELOAD, "", 0, true, .365f, .13f, .07f},
    {"aim", "R", I_SCOPE, "R", B(BTN_R), true, .415f, .29f, .07f},
    {"rspecial", "Crouching fire / coating", I_CROUCH, "", 0, true, .33f, .445f, .058f},
    {"rdodge", "Dodge  B", I_DODGE, "B", B(BTN_B), true, .085f, .10f, .056f},
    {"rsheathe", "Sheathe  Y", I_SHEATHE, "Y", B(BTN_Y), true, .175f, .47f, .046f},
    {"ammo_up", "Next ammo", I_UP, "", 0, true, .94f, .44f, .05f},
    {"ammo_down", "Previous ammo", I_DOWN, "", 0, true, .94f, .28f, .05f},
    {"ranged_x", "X", I_LETTER, "X", B(BTN_X), true, .12f, .73f, .047f},
    {"ranged_a", "A", I_LETTER, "A", B(BTN_A), true, .12f, .60f, .047f},
    {"ranged_b", "B", I_LETTER, "B", B(BTN_B), true, .12f, .46f, .047f},
    {"ranged_y", "Y", I_LETTER, "Y", B(BTN_Y), true, .12f, .32f, .047f},
    {"weapon_layout", "Weapon layout", I_LETTER, "GS", 0, false, .08f, .12f, .046f},
    {"dpad_toggle", "D-pad visibility", I_DPAD, "", 0, false, .18f, .79f, .043f},
    {"stick", "Movement", I_STICK, "", 0, false, .29f, .27f, .115f},
    {"right_stick", "Right stick", I_STICK, "", 0, true, .29f, .22f, .115f},
    {"right_stick_toggle", "Right stick visibility", I_STICK, "", 0, false, .52f, .90f, .043f},
    {"lock", "", I_LOCK, "", 0, true, .20f, .50f, .048f},
    {"item_wheel", "Item wheel", I_COMBO, "", 0, false, 1.5131f, .4082f, .048f},
    {"right_stick_r", "Right stick + hold R", I_STICK, "R", B(BTN_R), false, .80f, .45f, .105f},
    // the menu layout's (the d-pad uses dpad_hunt's saved position)
    {"dpad", "D-pad", I_DPAD, "", 0, false, 0, 0, .145f},
    {"menu_pill", "Confirm and back", I_ATTACK, "", 0, true, 0, 0, .085f},
    {"x", "X", I_LETTER, "X", B(BTN_X), true, 0, 0, .05f},
    {"y", "Y", I_LETTER, "Y", B(BTN_Y), true, 0, 0, .05f},
    {"minus", "Minus  -", I_MINUS, "-", B(BTN_MINUS), false, 0, 0, .046f},
    {"ml", "L", I_LETTER, "L", B(BTN_L), true, 0, 0, .044f},  // (the shoulders: tabs in the item box, the shops)
    {"mr", "R", I_LETTER, "R", B(BTN_R), true, 0, 0, .044f},
    {"mzl", "ZL", I_LETTER, "ZL", B(BTN_ZL), true, 0, 0, .044f},  // (sections and more information: the item box, the smithy)
    {"mzr", "ZR", I_LETTER, "ZR", B(BTN_ZR), true, 0, 0, .044f},
};
// which layout a control belongs to: the hunt's (the pill, B, the map, the stick), the menus' (the d-pad, the diamond,
// Minus), or both
enum { STYLE_PILL, STYLE_SEPARATE, STYLE_CORNER, STYLE_COUNT };  // how the attacks and the guard are laid out
const int STYLE_CLASSIC = STYLE_COUNT;  // separate from the four legacy layouts' three attack styles
std::atomic<int> g_style{STYLE_PILL};                            // (Layout.style, for every thread)

std::atomic<bool> g_virtual_right_stick_active{false};
std::atomic<int> g_ranged{0};     // the active profile's ranged controls: weapon profile in a quest, preset outside it
std::atomic<int> g_bow_type{0};   // the game's Bow Controls: 0 X draws, 1 R draws
const int PROFILE_WEAPON[TOUCH_WEAPON_LAYOUTS] = {0, 1, 2, 3, 4, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15};
const int UNIVERSAL_LAYOUT = TOUCH_UNIVERSAL_PROFILE;
const int RESERVED_LAYOUT_BASE = UNIVERSAL_LAYOUT + 1, RESERVED_LAYOUT_COUNT = 4;
const int LAYOUT_SLOTS = RESERVED_LAYOUT_BASE + RESERVED_LAYOUT_COUNT;
bool reserved_layout(int slot) { return slot >= RESERVED_LAYOUT_BASE && slot < LAYOUT_SLOTS; }
extern "C" int touch_profile_for_weapon(int weapon) {
    for (int profile = 0; profile < TOUCH_WEAPON_LAYOUTS; ++profile)
        if (PROFILE_WEAPON[profile] == weapon) return profile;
    return UNIVERSAL_LAYOUT;
}
extern "C" bool touch_weapon_layout_load_fallback(int has_saved_layout, int has_common_layout) {
    return !has_saved_layout && has_common_layout;
}
bool fixed_quest_attack_style(int profile) {
    return profile >= 0 && profile < TOUCH_WEAPON_LAYOUTS;
}
int ranged_profile(int profile) {
    int weapon = profile >= 0 && profile < TOUCH_WEAPON_LAYOUTS ? PROFILE_WEAPON[profile] : 0;
    return weapon == 10 ? WEAPON_BOW : weapon == 4 || weapon == 6 ? WEAPON_BOWGUN : 0;
}
int legacy_ranged_profile(int mode) { return mode == 3 ? WEAPON_BOWGUN : 0; }
int legacy_style(int mode) { return mode < STYLE_COUNT ? mode : STYLE_PILL; }
int ranged_layout_profile(int profile) {
    (void)profile;
    return 0;
}
bool is_ranged(int i) { return i >= C_RFIRE && i <= C_RY; }
bool is_ammo(int i) { return i == C_AMMO_UP || i == C_AMMO_DOWN; }
int touch_show_setting(int setting) {
    if (setting < 0 || setting >= TB_COUNT || !g_layout_touch_show_ready.load(std::memory_order_acquire))
        return config_live_touch_show(setting);
    const int value = g_layout_touch_show[setting].load(std::memory_order_relaxed);
    return value < 0 ? config_live_touch_show(setting) : value;
}
int show_setting(int i) {  // the [Touch] Show* a control follows (the settings button has none: it is the way back to them)
    switch (i) {
    case C_ATTACK: case C_HEAVY: case C_LIGHT: case C_CORNER: case C_MPILL: case C_FX: return TB_ATTACKS;
    case C_DODGE: case C_RDODGE: return TB_DODGE;
    case C_RFIRE: return TB_FIRE;
    case C_RSECOND: return TB_SECOND;
    case C_RAIM: return TB_GUARD;
    case C_RSPECIAL: return TB_RSPECIAL;
    case C_AMMO_UP: case C_AMMO_DOWN: return TB_AMMO;
    case C_RX: case C_RA: case C_RB: case C_RY: return TB_RANGED;
    case C_RSHEATHE: case C_FY: return TB_SHEATHE;
    case C_R: case C_MR: return TB_GUARD;
    case C_SHEATHE: return TB_SHEATHE;
    case C_MENU: return TB_PLUS;
    case C_HMINUS: case C_MINUS: return TB_MINUS;
    case C_HDPAD: case C_DPAD: return TB_DPAD;
    case C_L: case C_ML: return TB_L;
    case C_ZL: return TB_ZL;
    case C_ZR: return TB_ZR;
    case C_MZL: return TB_MENU_ZL;
    case C_MZR: return TB_MENU_ZR;
    case C_MAP: return TB_L3;
    case C_R3: return TB_R3;
    case C_STICK: return TB_STICK;
    default: return -1;
    }
}
bool is_combo(int i) { return i >= C_COMBO && i <= C_COMBO_END; }
bool is_tab(int i) { return i == C_ML || i == C_MR || i == C_MZL || i == C_MZR; }  // (the menu's shoulders, drawn as tabs)
bool is_dpad(int i) { return i == C_DPAD || i == C_HDPAD; }
bool classic_control(int i) {
    return i == C_HEAVY || i == C_LIGHT || i == C_DODGE || i == C_SHEATHE || i == C_R || i == C_L ||
           i == C_ZL || i == C_ZR || i == C_MENU || i == C_HMINUS || i == C_MAP || i == C_R3 ||
           i == C_HDPAD || i == C_DPAD_TOGGLE || i == C_STICK || i == C_RSTICK_TOGGLE || i == C_RSTICK_R || i == C_SETTINGS || is_combo(i);
}
static std::atomic<bool> hideGear434;
bool in_mode(int i, bool menu, bool in_quest, int ranged = -1) {
    if(i==C_SETTINGS && hideGear434)return false;
    if (i == C_WHEEL) return in_quest && !menu && hud_has_wheel(config_live_touch_hud());
    if (is_ammo(i)) return hud_ammo_arrows615(config_live_touch_hud()) && in_quest && !menu && touch_show_setting(TB_AMMO) && weapon_ranged(weapon_hunter());
    if (i == C_LAYOUT) return false;
    if (is_ranged(i)) return false;
    if (i == C_LOCK) return false; // reserved for existing layout files
    // Preserve legacy layout indices without exposing retired controls.
    if (i == C_RSTICK_TOGGLE || i == C_DPAD_TOGGLE) return false;
    if (i == C_RSTICK) return touch_show_setting(TB_RSTICK);
    if (i == C_RSTICK_R) {
        const int setting = touch_show_setting(TB_RSTICK_R);
        return in_quest && !menu && setting == 1;
    }
    int show = show_setting(i);
    if (show >= 0 && !touch_show_setting(show) && !(i == C_R && ranged)) return false;
    if (is_combo(i)) return config_live_touch_combo(config_live_touch_profile(), i - C_COMBO) != 0;
    if (g_style.load() == STYLE_CLASSIC) return classic_control(i);
    if (ranged < 0) ranged = g_ranged.load();
    // Menu detection still controls cursor gestures and lock-on, never the visible buttons or their positions.
    menu = false;
    // (no run button: the thumb past the stick's rim runs; what a hunt can do without is off until asked for: [Touch] Show*)
    if (i == C_RUN) return false;

    if (i == C_HDPAD) return !menu;
    if (i == C_DPAD) return menu;
    if (i == C_MPILL) return menu && touch_show_setting(TB_DODGE);
    if (i == C_MZL || i == C_MZR) return menu && touch_show_setting(show_setting(i));  // (asked for only)
    if (i == C_MINUS) return menu && touch_show_setting(TB_MINUS);
    if (i > C_DPAD) return menu;
    if (menu) return i == C_MENU || i == C_SETTINGS || i == C_STICK ||
                     (i == C_HEAVY && !touch_show_setting(TB_DODGE)) ||
                     (i == C_DODGE && !touch_show_setting(TB_ATTACKS));
    if (ranged && (i == C_ATTACK || i == C_HEAVY || i == C_LIGHT || i == C_CORNER ||
                   i == C_DODGE || i == C_SHEATHE))
        return false;
    int style = g_style.load();
    if (i == C_ATTACK) return style == STYLE_PILL || (style == STYLE_CORNER && !touch_show_setting(TB_GUARD));
    if (i == C_HEAVY || i == C_LIGHT) return style == STYLE_SEPARATE;
    if (i == C_CORNER) return style == STYLE_CORNER && touch_show_setting(TB_GUARD);
    if (i == C_R) return style != STYLE_CORNER || !touch_show_setting(TB_ATTACKS);
    return true;
}
bool in_editor(int i, bool in_quest, int profile) {
    if (profile < 0) return false;
    if (i == C_WHEEL) return true;
    if (i == C_STICK) return true;
    if (i == C_LOCK) return false;
    if (i == C_DPAD_TOGGLE || i == C_RSTICK_TOGGLE) return false;
    if (i == C_RSTICK) return touch_show_setting(TB_RSTICK);
    if (i == C_RSTICK_R) return true;
    if (i == C_HDPAD) return config_live_touch_controls() != TOUCH_OFF && touch_show_setting(TB_DPAD);
    if (is_combo(i)) return config_live_touch_combo(profile, i - C_COMBO) != 0;
    if (g_style.load() == STYLE_CLASSIC) return in_mode(i, false, in_quest, 0);
    return in_mode(i, false, in_quest, ranged_layout_profile(profile));
}
const ImVec2 PILL_U(.766f, -.643f);  // the pill's axis on the screen (y down): up and to the right
const float PILL_HALF = 1.9f;        // its half length, in its radii
const float PILL_SEAM = .17f;        // the seam's half width (both buttons), in half lengths
const float TAB_W = 1.75f, TAB_H = .85f;  // the menu's L and R tabs: half their width and height, in their radius
const uint64_t PILL_BUTTONS[4] = {B(BTN_A), B(BTN_X), B(BTN_X) | B(BTN_A), B(BTN_R)};  // the upper half (heavy), the
                                                                 // lower (light), the seam (both); the corner's guard
// The corner band, from its left end along the bottom, round the bend, up the right edge; in its bend's radius r:
const float BAND_T = .365f;     // its half thickness
const float BAND_LEFT = 1.15f;  // the straight part along the bottom
const float BAND_UP = .96f;     // the straight part up the side
const float BAND_LEN = BAND_LEFT + PI * .5f + BAND_UP;
// where its buttons end, in parts of its length: the guard, the light attack, the seam (both attacks), the heavy attack
const float BAND_GUARD = .30f, BAND_SEAM0 = .63f, BAND_SEAM1 = .69f;
const float KNOB = .45f;             // the stick's knob, in its base's radius
const float CAMERA_COUNTS = 1150.0f; // mouse counts for a drag the screen's height (hle/mousecam.c: 0.08 degrees each)
const uint64_t MS = 1000000ull;
// What a control of the ranged layout presses. Out, a bowgun: A fires, X reloads, R aims (a tap the scope, held the quick
// aim), X + A crouching fire; a bow: the game's Bow Controls say which of X and R draws (held, let go it shoots).
// The separate R control stays the native R in every state; A is bow melee, X + A its coating. Sheathed the large button brings the weapon out (X: R
// would run) and the smaller one does what A does then: gather, carve, talk
uint64_t ranged_buttons(int c, int drawn, int ranged) {
    bool bow = ranged == WEAPON_BOW, type2 = g_bow_type.load() != 0, out = drawn == 1;
    switch (c) {
    case C_RFIRE: return !out ? B(BTN_X) : !bow ? B(BTN_A) : type2 ? B(BTN_R) : B(BTN_X);
    case C_RSECOND: return !out || bow ? B(BTN_A) : B(BTN_X);
    case C_RAIM: return B(BTN_R);
    case C_RSPECIAL: return B(BTN_X) | B(BTN_A);
    default: return DEFS[c].buttons;
    }
}

const int ICON_CONTROLS[TOUCH_ICON_BUTTON_COUNT] = {
    C_HEAVY, C_LIGHT, C_DODGE, C_SHEATHE, C_R, C_L, C_ZL, C_ZR, C_MENU, C_HMINUS, C_MAP, C_R3,
    C_HDPAD, C_DPAD_TOGGLE, C_STICK, C_SETTINGS, C_COMBO, C_COMBO+1, C_COMBO+2, C_COMBO+3, C_COMBO+4, C_COMBO+5,
    C_AMMO_UP, C_AMMO_DOWN
};
const struct { Icon icon; const char *name; } BUILTIN_ICONS[] = {
    {I_ATTACK, "Sword"}, {I_DODGE, "Dodge"}, {I_SHIELD, "Shield"}, {I_BURST, "Burst"},
    {I_TARGET_SELECT, "Target"}, {I_CAMERA, "Camera"}, {I_MENU, "Menu"}, {I_MAP, "Map"},
    {I_GEAR, "Settings"}, {I_SHEATHE, "Sheathe"}, {I_RUN, "Run"}, {I_SCOPE, "Crosshair"},
    {I_SHOT, "Shot"}, {I_BOW, "Bow"}, {I_LOCK, "Lock"}
};
const int BUILTIN_ICON_COUNT = sizeof BUILTIN_ICONS / sizeof BUILTIN_ICONS[0];
struct IconChoice { int choice; char hash[TOUCH_ICON_HASH_SIZE]; };
bool icon_hash_valid(const char *hash) {
    if (!hash || strlen(hash) != 64) return false;
    for (int i = 0; i < 64; ++i)
        if (!((hash[i] >= '0' && hash[i] <= '9') || (hash[i] >= 'a' && hash[i] <= 'f'))) return false;
    return true;
}
// Only this bounded, decoded format crosses into native rendering. Paths never come from a template.
bool load_icon_pixels(const char *hash, std::vector<unsigned char> &pixels, int *width, int *height) {
    if (!icon_hash_valid(hash)) return false;
    char path[96];
    snprintf(path, sizeof path, "touch_icons/%s.rgba", hash);
    FILE *f = fopen(path, "rb");
    if (!f) return false;
    unsigned char header[8];
    bool ok = fread(header, 1, sizeof header, f) == sizeof header && !memcmp(header, "TICO", 4);
    int w = ok ? header[4] | header[5] << 8 : 0, h = ok ? header[6] | header[7] << 8 : 0;
    ok = ok && w >= 1 && w <= 128 && h >= 1 && h <= 128;
    if (ok) {
        pixels.resize((size_t)w * h * 4);
        ok = fread(pixels.data(), 1, pixels.size(), f) == pixels.size() && fgetc(f) == EOF && !ferror(f);
    }
    fclose(f);
    if (ok) {
        Sha256 sha;
        char digest[65];
        sha256_init(&sha);
        sha256_update(&sha, header, sizeof header);
        sha256_update(&sha, pixels.data(), pixels.size());
        sha256_hex(&sha, digest);
        ok = !strcmp(hash, digest);
    }
    if (ok) *width = w, *height = h;
    else pixels.clear();
    return ok;
}

struct Swipe560 {
    int action[14],right,button,width,left,leftButton,leftWidth;
    char names[TOUCH_COMBOS][TOUCH_COMBO_NAME_MAX];
    bool present;
    void capture(const Config &c){
        memcpy(action,c.gesture556,sizeof action);
        right=c.edge_swipe;button=c.edge_button;width=c.edge_width;
        left=c.left_edge_swipe;leftButton=c.left_edge_button;leftWidth=c.left_edge_width;
        memcpy(names,c.touch_combo_name,sizeof names);
        present=true;
    }
    void apply(Config &c) const {
        if(!present)return;
        memcpy(c.gesture556,action,sizeof action);
        c.edge_swipe=right;c.edge_button=button;c.edge_width=width;
        c.left_edge_swipe=left;c.left_edge_button=leftButton;c.left_edge_width=leftWidth;
        memcpy(c.touch_combo_name,names,sizeof names);
    }
    bool valid() const {
        for(int i=0;i<14;i++)if(!swipe_allowed569(i,action[i]))return false;
        return (unsigned)right<=1 && (unsigned)left<=1 && swipe_allowed569(-1,button) &&
            swipe_allowed569(-1,leftButton) && width>=3 && width<=1000 && leftWidth>=3 && leftWidth<=1000;
    }
};
struct Layout {
    dock597::Dock padDock{dock597::Top,.5f}, gearDock{};
    Swipe560 swipe{};
    float bar_dx,bar_dy,ammo_dx,ammo_dy,shortcut_dx,shortcut_dy;
    float ammoScale615=1.f;
    float x[C_COUNT], y[C_COUNT], scale[C_COUNT];
    float opacity[C_COUNT];
    int touch_show[TB_COUNT];  // per-layout button visibility; -1 uses the global setting
    int wheelPct565=100, ranged_three565=0;
    int arcPct543,arcDeg543;
    int range_pct[3]; // X, A, Y: relative to each control radius
    int combo_window, touch_floating, touch_combo_simultaneous, touch_auto_r, touch_button_camera;
    int lock_on, persistent_lock_on, button_icons;
    int point612=-1,gyro612=-1,reverse613=0,reverseY614=0;
    int vol614[2]={-1,-1};
    float gain612=1.f;
    float scope_speed_x = 1.f, scope_speed_y = 1.f;
    float touch_camera;
    float zx[TZ_COUNT], zy[TZ_COUNT], zscale[TZ_COUNT];  // moved HUD offsets and per-zone scale
    float editor_x, editor_y;         // toolbar position within the available screen travel (0..1)
    int style;                         // STYLE_*
    int editor_grid;                   // 0 off, 1 dense, 2 loose
    int weapon_profile = -1;         // reserved slots bind to one of the original 15 weapons
    int inherit_common_geometry = -1; // -1: legacy file without provenance
    bool attack_seam = false;
    float seam_dx = 0, seam_dy = 0;
    // Icon customization covers virtual controls outside C_LAID as well,
    // including the d-pad, sticks, settings and lock controls.
    IconChoice icons[C_COUNT];
    IconChoice ring598{};
};
// Geometry inheritance is independent from per-weapon visibility/behavior.
void copy_layout_geometry(Layout &to, const Layout &from) {
    to.wheelPct565=from.wheelPct565;
    to.arcPct543=from.arcPct543; to.arcDeg543=from.arcDeg543;
    memcpy(to.range_pct,from.range_pct,sizeof to.range_pct);
    memcpy(to.x, from.x, sizeof to.x); memcpy(to.y, from.y, sizeof to.y);
    memcpy(to.scale, from.scale, sizeof to.scale); memcpy(to.opacity, from.opacity, sizeof to.opacity);
    memcpy(to.zx, from.zx, sizeof to.zx); memcpy(to.zy, from.zy, sizeof to.zy);
    memcpy(to.zscale, from.zscale, sizeof to.zscale);
    to.bar_dx=from.bar_dx; to.bar_dy=from.bar_dy; to.ammo_dx=from.ammo_dx; to.ammo_dy=from.ammo_dy;to.ammoScale615=from.ammoScale615;
    to.shortcut_dx=from.shortcut_dx; to.shortcut_dy=from.shortcut_dy;
    to.seam_dx=from.seam_dx; to.seam_dy=from.seam_dy;
}
bool same_layout_geometry(const Layout &a, const Layout &b) {
    Layout left={}, right={}; copy_layout_geometry(left,a);copy_layout_geometry(right,b);
    return memcmp(&left,&right,sizeof left)==0;
}
static Layout editor_show_original[TOUCH_WEAPON_LAYOUTS + 1];
static bool editor_show_original_used[TOUCH_WEAPON_LAYOUTS + 1];
static Layout editor_show_original_active;
static bool editor_show_original_active_used;
bool from_right(const Layout &l, int i) {
    return DEFS[i].right && !(l.style == STYLE_CLASSIC && (i == C_L || i == C_ZL));
}
void migrate_ranged_guard(Layout &l, int profile) {
    if (l.style == STYLE_CLASSIC || (!ranged_profile(l.weapon_profile) && profile != TOUCH_WEAPON_LAYOUTS + 3)) return;
    // R was hidden in ranged layouts; its old default overlaps the lower ammo arrow.
    if (l.x[C_R] == DEFS[C_R].x && l.y[C_R] == DEFS[C_R].y && l.scale[C_R] == 1.0f)
        l.x[C_R] = .58f, l.y[C_R] = .78f;
}
const char *const ZONE_KEY[TZ_COUNT] = {"hud_items", "hud_arts", "hud_target", "hud_map", "hud_status", "hud_roster", "hud_hp", "hud_stamina", "hud_gauge"};
const char *const ZONE_SCALE_KEY[TZ_COUNT] = {"hud_scale_items", "hud_scale_arts", "hud_scale_target", "hud_scale_map", "hud_scale_status", "hud_scale_roster", "hud_scale_hp", "hud_scale_stamina", "hud_scale_gauge"};
void migrate_common_ammo(Layout &l) {
    // Previously hidden common arrows used positions occupied by the combo grid and R.
    // Move only the untouched old defaults; saved custom placements remain independent.
    for (int c : {C_AMMO_UP, C_AMMO_DOWN})
        if (l.x[c] == .56f && l.y[c] == (c == C_AMMO_UP ? .30f : .13f) && l.scale[c] == 1.0f)
            l.x[c] = DEFS[c].x, l.y[c] = DEFS[c].y;
}
const int COMMON_BASE = TOUCH_WEAPON_LAYOUTS + 1;
// Village defaults from the supplied layout v18. Resolve by key to tolerate
// new controls and preserve the old serialization order.
constexpr int DEFAULT_ATTACK_RANGE = 440;
static void village_defaults(Layout &l) {
    static const struct { const char *key; float x,y,scale,opacity; } preset[] = {
    {"attack", 0.2550f, 0.2700f, 1.000f, 1.000f},
    {"dodge", 0.4750f, 0.1500f, 1.300f, 1.000f},
    {"guard", 0.3306f, 0.2989f, 2.200f, 1.000f},
    {"zr", 0.0750f, 0.6800f, 1.000f, 1.000f},
    {"target", 0.1900f, 0.7000f, 1.000f, 1.000f},
    {"camera", 0.3100f, 0.6400f, 1.000f, 1.000f},
    {"menu", 0.3918f, 0.8948f, 0.800f, 1.000f},
    {"map", 0.0650f, 0.4300f, 1.000f, 1.000f},
    {"settings", 1.1851f, 0.9514f, 1.000f, 1.000f},
    {"sheathe", 0.4750f, 0.3250f, 1.600f, 1.000f},
    {"run", 0.2900f, 0.5200f, 1.000f, 1.000f},
    {"heavy", 0.3000f, 0.3250f, 1.000f, 1.000f},
    {"light", 0.4750f, 0.5000f, 1.000f, 1.000f},
    {"corner", 0.0300f, 0.0300f, 1.000f, 1.000f},
    {"minus_hunt", 0.1800f, 0.6700f, 1.000f, 1.000f},
    {"r3", 0.0750f, 0.5600f, 1.000f, 1.000f},
    {"dpad_hunt", 0.3000f, 0.6250f, 1.000f, 1.000f},
    {"combo1", 0.5533f, 0.6798f, 1.000f, 1.000f},
    {"combo2", 0.6000f, 0.4400f, 1.000f, 1.000f},
    {"combo3", 0.6000f, 0.5800f, 1.000f, 1.000f},
    {"combo4", 0.7300f, 0.3000f, 1.000f, 1.000f},
    {"combo5", 0.7300f, 0.4400f, 1.000f, 1.000f},
    {"combo6", 0.7300f, 0.5800f, 1.000f, 1.000f},
    {"fire", 0.2150f, 0.2600f, 1.000f, 1.000f},
    {"second", 0.3650f, 0.1300f, 1.000f, 1.000f},
    {"aim", 0.4150f, 0.2900f, 1.000f, 1.000f},
    {"rspecial", 0.3300f, 0.4450f, 1.000f, 1.000f},
    {"rdodge", 0.0850f, 0.1000f, 1.000f, 1.000f},
    {"rsheathe", 0.1750f, 0.4700f, 1.000f, 1.000f},
    {"ammo_up", 0.9400f, 0.4400f, 1.000f, 1.000f},
    {"ammo_down", 0.9400f, 0.2800f, 1.000f, 1.000f},
    {"ranged_x", 0.1200f, 0.7300f, 1.000f, 1.000f},
    {"ranged_a", 0.1200f, 0.6000f, 1.000f, 1.000f},
    {"ranged_b", 0.1200f, 0.4600f, 1.000f, 1.000f},
    {"ranged_y", 0.1200f, 0.3200f, 1.000f, 1.000f},
    {"weapon_layout", 0.0800f, 0.1200f, 1.000f, 1.000f},
    {"dpad_toggle", 1.4250f, 0.8500f, 1.000f, 1.000f},
    {"stick", 0.3000f, 0.3250f, 1.000f, 0.800f},
    {"right_stick", 0.4750f, 0.3250f, 1.000f, 1.000f},
    {"right_stick_toggle", 1.3250f, 0.8500f, 1.000f, 1.000f},
    {"item_wheel", 1.5250f, 0.5500f, 1.000f, 1.000f},
    {"right_stick_r", 0.6750f, 0.4000f, 1.000f, 1.000f},
    {"dpad", 0.0000f, 0.0000f, 1.000f, 1.000f},
    {"menu_pill", 0.0000f, 0.0000f, 1.000f, 1.000f},
    {"x", 0.0000f, 0.0000f, 1.000f, 1.000f},
    {"y", 0.0000f, 0.0000f, 1.000f, 1.000f},
    {"minus", 0.0000f, 0.0000f, 1.000f, 1.000f},
    {"ml", 0.0000f, 0.0000f, 1.000f, 1.000f},
    {"mr", 0.0000f, 0.0000f, 1.000f, 1.000f},
    {"mzl", 0.0000f, 0.0000f, 1.000f, 1.000f},
    {"mzr", 0.0000f, 0.0000f, 1.000f, 1.000f},
    };
    for(const auto &v:preset) for(int i=0;i<C_COUNT;i++) if(!strcmp(v.key,DEFS[i].key)){
        l.x[i]=v.x; l.y[i]=v.y; l.scale[i]=v.scale; l.opacity[i]=v.opacity;
        break;
    }
    static const int visible[]={1,1,0,1,1,0,0,0,0,0,0,0,1,1,1,1,1,1,1,0,0,0,0,1,1,1,0};
    static_assert(sizeof visible==sizeof l.touch_show);
    memcpy(l.touch_show,visible,sizeof visible);
    l.range_pct[0]=l.range_pct[1]=l.range_pct[2]=DEFAULT_ATTACK_RANGE;
    l.style=STYLE_SEPARATE;
    l.attack_seam=false;
    l.editor_grid=0;
    l.editor_x=.0489f; l.editor_y=.8364f;
    l.ammo_dx=-.225f; l.ammo_dy=-.025f;
    l.zx[TZ_ARTS]=-54.f; l.zy[TZ_ARTS]=-18.f;
    l.zx[TZ_TARGET]=-54.f;
    l.zx[TZ_MAP]=198.f; l.zy[TZ_MAP]=72.f; l.zscale[TZ_MAP]=.9f;
}

Layout defaults(int profile) {
    Layout l = {};
    const Config config = config_defaults();
    l.arcPct543=380; l.arcDeg543=90;
    l.range_pct[0]=l.range_pct[1]=l.range_pct[2]=DEFAULT_ATTACK_RANGE;
    l.combo_window = config.combo_window;
    l.touch_floating = config.touch_floating;
    l.touch_combo_simultaneous = config.touch_combo_simultaneous;
    l.touch_auto_r = config.touch_auto_r;
    l.touch_button_camera = config.touch_button_camera;
    l.lock_on = config.lock_on;
    l.persistent_lock_on = config.persistent_lock_on;
    l.touch_camera = config.touch_camera;
    l.scope_speed_x = config.scope_speed_x; l.scope_speed_y = config.scope_speed_y;
    l.button_icons = config.button_icons;
    l.editor_x = .5f;
    for (float &scale : l.zscale) scale = 1.0f;
    for (int &show : l.touch_show) show = -1;
    l.weapon_profile = profile < TOUCH_WEAPON_LAYOUTS ? profile : -1;
    for (int i = 0; i < C_COUNT; i++) l.x[i] = DEFS[i].x, l.y[i] = DEFS[i].y, l.scale[i] = 1.0f, l.opacity[i] = 1.0f;  // (the menu layout's: unused)
    if (fixed_quest_attack_style(profile)) l.style = STYLE_SEPARATE;
    if (profile >= TOUCH_WEAPON_LAYOUTS && profile < TOUCH_WEAPON_LAYOUTS + STYLE_COUNT)
        l.style = profile - TOUCH_WEAPON_LAYOUTS;
    if (profile == UNIVERSAL_LAYOUT) {
        l.style = STYLE_CLASSIC;
        static const struct { int ctl; float x, y; } positions[] = {
            {C_HEAVY, .13f, .54f}, {C_LIGHT, .27f, .69f}, {C_DODGE, .27f, .40f}, {C_SHEATHE, .41f, .54f},
            {C_L, .12f, .84f}, {C_ZL, .30f, .84f}, {C_R, .12f, .84f}, {C_ZR, .30f, .84f},
            {C_HMINUS, .58f, .89f}, {C_MENU, .74f, .89f}, {C_MAP, .12f, .42f}, {C_R3, .56f, .22f},
            {C_HDPAD, .43f, .60f}, {C_DPAD_TOGGLE, .18f, .70f}, {C_STICK, .29f, .22f}, {C_RSTICK, .29f, .22f}
        };
        for (const auto &p : positions) l.x[p.ctl] = p.x, l.y[p.ctl] = p.y;
        l.scale[C_HEAVY] = l.scale[C_LIGHT] = .78f;
    }
    migrate_ranged_guard(l, profile);
    if(profile==COMMON_BASE) village_defaults(l);
    return l;
}
const Layout MENU_LAYOUT = defaults(0);
// Layout files store distances in screen heights. Keep horizontal travel
// proportional to available width on screens narrower than the game canvas.
static float travel586(float w,float h){return fminf(h,w*9.f/16.f);}
static float mapOffset586(float dx,float aspect,float anchor){
    if(aspect<=0 || aspect>=2.15f || anchor<=0 || dx<=0)return dx;
    float spare=640.f*fmaxf(0.f,aspect-anchor)/fminf(aspect,16.f/9.f);
    return fminf(dx,spare+fmaxf(0.f,aspect-16.f/9.f)*180.f);
}
static float zoneX586(const Layout &l,int k){
    return k==TZ_MAP?mapOffset586(l.zx[k],g_render_aspect,g_ui_anchor_aspect):l.zx[k];
}
static std::atomic<float> ammoX615,ammoY615,ammoScale615{1.f};
void publish_zones(const Layout &l) {
    ammoX615.store(l.ammo_dx);ammoY615.store(l.ammo_dy);ammoScale615.store(l.ammoScale615);  // (to the render thread)
    for (int k = 0; k < TZ_COUNT; k++)
        g_touch_zone_dx[k] = zoneX586(l,k), g_touch_zone_dy[k] = l.zy[k], g_touch_zone_scale[k] = l.zscale[k];
}
void layout_path(int profile, char *path, size_t size) {
    if (profile == UNIVERSAL_LAYOUT) snprintf(path, size, "touch_layouts/village/layout.txt");
    else if (profile >= 0 && profile < TOUCH_WEAPON_LAYOUTS)
        snprintf(path, size, "touch_layouts/weapon_%02d/layout.txt", profile);
    else snprintf(path, size, "touch_layout_%02d.txt", profile);
}
void legacy_layout_path(int profile, char *path, size_t size) {
    if (profile == UNIVERSAL_LAYOUT) snprintf(path, size, "touch_layout_universal.txt");
    else if (profile == 0) snprintf(path, size, "touch_layout.txt");
    else snprintf(path, size, "touch_layout_%02d.txt", profile);
}
bool ensure_layout_directory(const char *path) {
    char directory[128];
    SDL_strlcpy(directory, path, sizeof directory);
    char *last = strrchr(directory, '/');
    if (!last) last = strrchr(directory, '\\');
    if (!last) return true;
    *last = 0;
    const bool absolute = directory[0] == '/' || directory[0] == '\\' ||
                          (SDL_isalpha((unsigned char)directory[0]) && directory[1] == ':');
    char *cwd = absolute ? nullptr : SDL_GetCurrentDirectory();
    if (!absolute && !cwd) {
        fprintf(stderr, "[touch] cannot resolve layout directory %s: %s\n", directory, SDL_GetError());
        return false;
    }
    const size_t size = SDL_strlen(directory) + (cwd ? SDL_strlen(cwd) + 1 : 0) + 2;
    char *target = (char *)SDL_malloc(size);
    if (!target) { SDL_free(cwd); return false; }
    if (cwd) SDL_snprintf(target, size, "%s/%s", cwd, directory);
    else SDL_strlcpy(target, directory, size);
    const bool ok = SDL_CreateDirectory(target);
    if (!ok) fprintf(stderr, "[touch] cannot create layout directory %s: %s\n", target, SDL_GetError());
    SDL_free(target);
    SDL_free(cwd);
    return ok;
}
bool layout_path_is_absolute(const char *path) {
    return path && (path[0] == '/' || path[0] == '\\' ||
                    (SDL_isalpha((unsigned char)path[0]) && path[1] == ':'));
}
char *layout_absolute_path(const char *path) {
    if (layout_path_is_absolute(path)) return SDL_strdup(path);
    char *cwd = SDL_GetCurrentDirectory();
    if (!cwd) return nullptr;
    const size_t size = SDL_strlen(cwd) + SDL_strlen(path) + 2;
    char *absolute = (char *)SDL_malloc(size);
    if (absolute) SDL_snprintf(absolute, size, "%s/%s", cwd, path);
    SDL_free(cwd);
    return absolute;
}
bool layout_fs_rename(const char *oldpath, const char *newpath) {
    char *oldabs = layout_absolute_path(oldpath);
    char *newabs = layout_absolute_path(newpath);
    const bool ok = oldabs && newabs && SDL_RenamePath(oldabs, newabs);
    if (!ok) fprintf(stderr, "[touch] rename failed (%s -> %s): %s\n", oldpath, newpath, SDL_GetError());
    SDL_free(oldabs); SDL_free(newabs);
    return ok;
}
bool layout_fs_remove(const char *path) {
    char *absolute = layout_absolute_path(path);
    const bool ok = absolute && SDL_RemovePath(absolute);
    if (!ok) fprintf(stderr, "[touch] remove failed (%s): %s\n", path, SDL_GetError());
    SDL_free(absolute);
    return ok;
}
bool layout_fs_copy(const char *oldpath, const char *newpath) {
    char *oldabs = layout_absolute_path(oldpath);
    char *newabs = layout_absolute_path(newpath);
    const bool ok = oldabs && newabs && SDL_CopyFile(oldabs, newabs);
    if (!ok) fprintf(stderr, "[touch] copy failed (%s -> %s): %s\n", oldpath, newpath, SDL_GetError());
    SDL_free(oldabs); SDL_free(newabs);
    return ok;
}
bool layout_file_exists(const char *path) {
    FILE *file = fopen(path, "rb");
    if (!file) return false;
    fclose(file);
    return true;
}

bool load_layout(Layout *l, int profile) {
    *l = defaults(profile);
    char path[96];
    layout_path(profile, path, sizeof path);
    FILE *f = fopen(path, "r");
    if (!f && profile >= 0 && profile < TOUCH_WEAPON_LAYOUTS) {
        legacy_layout_path(profile, path, sizeof path);
        f = fopen(path, "r");
    }
    if (!f) return false;
    char line[160], key[32];
    float x, y, s;
    while (fgets(line, sizeof line, f))
        if (sscanf(line, "%31s %f %f %f", key, &x, &y, &s) == 4)
        {
            if (!strncmp(key, "opacity_", 8) && x >= 0.0f && x <= 1.0f)
            for (int i = 0; i < C_COUNT; ++i) if (!strcmp(key + 8, DEFS[i].key)) l->opacity[i] = x;
            for (int i = 0; i < C_COUNT; i++)
                if (!strcmp(key, DEFS[i].key) && x > 0 && x < 4 && y > 0 && y < 1 && s >= .4f && s <= 2.5f)
                    l->x[i] = x, l->y[i] = y, l->scale[i] = s;
            for (int k = 0; k < TZ_COUNT; k++)
                if (!strcmp(key, ZONE_KEY[k]) && fabsf(x) <= 1400 && fabsf(y) <= 800) l->zx[k] = x, l->zy[k] = y;
            if (!strcmp(key, "attack_style") && x >= 0 && x <= STYLE_CLASSIC && x == (int)x) l->style = (int)x;
            if (!strcmp(key, "attack_seam")) l->attack_seam = x != 0;
            if (!strcmp(key, "attack_seam_offset")) l->seam_dx=x,l->seam_dy=y;
            if (!strcmp(key, "editor_grid") && x >= 0 && x <= 2 && x == (int)x) l->editor_grid = (int)x;
            if (reserved_layout(profile) && !strcmp(key, "weapon_profile") && x >= 0 && x < TOUCH_WEAPON_LAYOUTS && x == (int)x)
                l->weapon_profile = (int)x;
        }
    fclose(f);
    if (profile == UNIVERSAL_LAYOUT) l->style = STYLE_CLASSIC;
    else if (fixed_quest_attack_style(profile) && (!reserved_layout(profile) || l->style != STYLE_CLASSIC))
        l->style = STYLE_SEPARATE;
    migrate_ranged_guard(*l, profile);
    // The formerly hidden shortcut's old default overlaps L in classic layouts; keep custom placements.
    if (l->style == STYLE_CLASSIC && l->x[C_DPAD_TOGGLE] == DEFS[C_DPAD_TOGGLE].x &&
        l->y[C_DPAD_TOGGLE] == DEFS[C_DPAD_TOGGLE].y && l->scale[C_DPAD_TOGGLE] == 1.0f)
        l->y[C_DPAD_TOGGLE] = .70f;
    return true;
}

bool commit_layout_file(const char *temp, const char *path) {
#ifdef _WIN32
    return layout_fs_rename(temp, path);
#else
    // Android SDL prefixes relative paths with internal storage; fopen uses the game's working directory.
    return rename(temp, path) == 0;
#endif
}

bool save_layout_file(const Layout &l, const char *path, const char *name = nullptr, const Config *combos = nullptr) {
    if (!ensure_layout_directory(path)) return false;
    char temp[64];
    snprintf(temp, sizeof temp, "%s.tmp", path);
    FILE *f = fopen(temp, "w");
    if (!f) { fprintf(stderr, "[touch] could not save %s\n", path); return false; }
    Swipe560 sw=l.swipe;
    if(!sw.present && combos)sw.capture(*combos);
    fprintf(f,"layout_version %d\n",sw.present?18:16);
    if(sw.present){
        fprintf(f,"gesture_map");
        for(int i=0;i<10;i++)fprintf(f," %d",sw.action[i]);
        fprintf(f,"\ny_swipe %d %d %d %d %d",l.range_pct[2],sw.action[10],sw.action[11],sw.action[12],sw.action[13]);
        fprintf(f,"\nedge_behavior %d %d %d %d %d %d\n",sw.right,sw.button,sw.width,sw.left,sw.leftButton,sw.leftWidth);
    }
    if(l.gearDock.edge || l.padDock.edge!=dock597::Top || l.padDock.along!=.5f)
        fprintf(f,"icon_edges597 %d %.7f %d %.7f\n",l.padDock.edge,l.padDock.along,l.gearDock.edge,l.gearDock.along);
    fprintf(f, "inherit_common_geometry %d\n", l.inherit_common_geometry == 1 ? 1 : 0);
    if (name) fprintf(f, "template_name %s\n", name);
    fprintf(f, "# touch controls: name, centre (screen heights from its edge and the bottom), size\n");
    for (int i = 0; i < C_COUNT; i++) fprintf(f, "%s %.4f %.4f %.3f\n", DEFS[i].key, l.x[i], l.y[i], l.scale[i]);
    for (int i = 0; i < C_COUNT; i++) fprintf(f, "opacity_%s %.3f 0 1\n", DEFS[i].key, l.opacity[i]);
    for (int i = 0; i < TB_COUNT; ++i) fprintf(f, "show_button %d %d\n", i, l.touch_show[i]);
    fprintf(f,"r_arc543 %d %d\n",l.arcPct543,l.arcDeg543);
    fprintf(f,"wheel_aim565 %d %d\n",l.wheelPct565,l.ranged_three565);
    fprintf(f,"attack_range %d %d\n",l.range_pct[0],l.range_pct[1]);
    fprintf(f, "button_behavior %d %d %d %d %d %d %d %.4f %d\n",
            l.combo_window, l.touch_floating, l.touch_combo_simultaneous, l.touch_auto_r,
            l.touch_button_camera, l.lock_on, l.persistent_lock_on, l.touch_camera, l.button_icons);
    fprintf(f,"keys614 %d %d %d\n",l.reverseY614,l.vol614[0],l.vol614[1]);
    fprintf(f,"gyro_reverse613 %d\n",l.reverse613);
    if(l.point612>=0 && l.gyro612>=0)fprintf(f,"aim_tools612 %d %d %.4f\n",l.point612,l.gyro612,l.gain612);
    fprintf(f, "ranged_aim_speed %.4f %.4f\n", l.scope_speed_x, l.scope_speed_y);
    fprintf(f,"icon lock 0 -\n"); // compatibility with older v16 readers
    if(l.ring598.choice)
        fprintf(f,"range_style598 %d %s\n",l.ring598.choice,l.ring598.choice==-1?l.ring598.hash:"-");
    for (int i : ICON_CONTROLS)
        fprintf(f, "icon %s %d %s\n", DEFS[i].key, l.icons[i].choice,
                l.icons[i].choice == -1 ? l.icons[i].hash : "-");
    fprintf(f, "# the game's HUD parts moved for touch: name, offset from their place (the game's 1280x720 units), 1\n");
    for (int k = 0; k < TZ_COUNT; k++) fprintf(f, "%s %.1f %.1f 1\n", ZONE_KEY[k], l.zx[k], l.zy[k]);
    for (int k = 0; k < TZ_COUNT; k++) fprintf(f, "%s %.3f 0 1\n", ZONE_SCALE_KEY[k], l.zscale[k]);
    fprintf(f, "editor_panel %.4f %.4f 1\n", l.editor_x, l.editor_y);
    fprintf(f,"ammo_scale615 %.5f\n",l.ammoScale615);
    fprintf(f,"custom_bar %.5f %.5f 1\nammo_strip %.5f %.5f 1\nshortcut_item %.5f %.5f 1\n",
            l.bar_dx,l.bar_dy,l.ammo_dx,l.ammo_dy,l.shortcut_dx,l.shortcut_dy);
    fprintf(f, "attack_style %d 0 1\n", l.style);
    fprintf(f, "attack_seam %d 0 1\n", l.attack_seam ? 1 : 0);
    fprintf(f, "attack_seam_offset %.5f %.5f 1\n",l.seam_dx,l.seam_dy);
    fprintf(f, "editor_grid %d 0 1\n", l.editor_grid);
    if (combos) for (int i = 0; i < TOUCH_COMBOS; ++i) {
        const int profile = l.weapon_profile >= 0 && l.weapon_profile < TOUCH_WEAPON_LAYOUTS
            ? l.weapon_profile : UNIVERSAL_LAYOUT;
        fprintf(f, "combo_mask %d %u\n", i + 1, config_combo_mask(combos->touch_weapon_combo[profile][i]));
        fprintf(f, "combo_order %d %s\n", i+1, combos->touch_weapon_combo[profile][i]);
        fprintf(f, "combo_pad %d %d\n", i + 1, combos->touch_weapon_combo_pad[profile][i]);
        fprintf(f, "combo_name %d %s\n", i + 1, sw.names[i]);
    }
    bool ok = fflush(f) == 0 && !ferror(f);
    if (fclose(f)) ok = false;
    if (ok) ok = commit_layout_file(temp, path);
    if (!ok) { remove(temp); fprintf(stderr, "[touch] could not save %s; previous file kept\n", path); return false; }
    fprintf(stderr, "[touch] layout saved (%s)\n", path);
    return true;
}


const char *const COMMON_PATH = "touch_layouts/village/layout.txt";

bool template_name_valid(const char *name) {
    if (!name || !*name || strlen(name) >= TOUCH_TEMPLATE_NAME_MAX) return false;
    bool visible = false;
    for (const unsigned char *p = (const unsigned char *)name; *p; ++p) {
        if (*p < 32 || *p == 127) return false;
        if (*p != ' ') visible = true;
    }
    return visible;
}

bool load_layout_file(Layout *out, const char *path, char *name = nullptr, Config *combos = nullptr,
                      int profile = UNIVERSAL_LAYOUT, const char *embedded657 = nullptr) {
    FILE *f = embedded657 ? nullptr : fopen(path, "r");
    if (!f && !embedded657) return false;
    auto close657=[&](){if(f){fclose(f);f=nullptr;}};
    auto line657=[&](char *line,size_t capacity)->bool {
        if(f)return fgets(line,(int)capacity,f)!=nullptr;
        if(!embedded657 || !*embedded657)return false;
        size_t n=0;
        while(*embedded657 && n+1<capacity){char ch=*embedded657++;line[n++]=ch;if(ch=='\n')break;}
        line[n]=0;return true;
    };
    Layout layout = defaults(profile);
    const int combo_profile = profile >= 0 && profile < TOUCH_WEAPON_LAYOUTS ? profile : UNIVERSAL_LAYOUT;
    bool controls[C_COUNT] = {}, zones[TZ_COUNT] = {}, zone_scales[TZ_COUNT] = {},
         show_buttons[TB_COUNT] = {}, icons[C_COUNT] = {}, named = false, invalid_icon = false;
    bool editor_present = false, invalid_editor = false;
    bool behavior_present = false, invalid_behavior = false;
    char order560[TOUCH_COMBOS][32]={};bool ordered560[TOUCH_COMBOS]={};
    bool ySwipe=false,gestures=false,edges=false,arc=false,ranges=false,aim=false;
    int version = 0;
    bool masks[TOUCH_COMBOS] = {}, pads[TOUCH_COMBOS] = {}, names[TOUCH_COMBOS] = {};
    char line[512], key[32], stored_name[TOUCH_TEMPLATE_NAME_MAX] = {};
    while (line657(line, sizeof line)) {
        line[strcspn(line, "\r\n")] = 0;
        if(!strncmp(line,"range_style598 ",15)){
            int mode=0; char token[65]={}, tail;
            if(sscanf(line,"range_style598 %9d %64s %c",&mode,token,&tail)==2){
                if(mode==-1 && icon_hash_valid(token)){
                    layout.ring598.choice=-1;
                    SDL_strlcpy(layout.ring598.hash,token,sizeof layout.ring598.hash);
                } else if(mode>0 && mode<=0x1000000 && !strcmp(token,"-"))
                    layout.ring598.choice=mode;
            }
            continue;
        }
        int inherit;
        dock597::Dock padEdge,gear;
        if(sscanf(line,"icon_edges597 %2d %f %2d %f",&padEdge.edge,&padEdge.along,&gear.edge,&gear.along)==4){
            if(padEdge.edge>=1 && padEdge.edge<=4 && gear.edge>=0 && gear.edge<=4 &&
               padEdge.along>=0 && padEdge.along<=1 && gear.along>=0 && gear.along<=1){
                layout.padDock=padEdge; layout.gearDock=gear;
            }
            continue;
        }
        if (sscanf(line, "inherit_common_geometry %d", &inherit) == 1 && (inherit == 0 || inherit == 1)) {
            layout.inherit_common_geometry = inherit != 0; continue;
        }
        if (!strcmp(line, "layout_version 1")) { version = 1; continue; }
        if (!strcmp(line, "layout_version 2")) { version = 2; continue; }
        if (!strcmp(line, "layout_version 3")) { version = 3; continue; }
        if (!strcmp(line, "layout_version 4")) { version = 4; continue; }
        if (!strcmp(line, "layout_version 5")) { version = 5; continue; }
        if (!strcmp(line, "layout_version 6")) { version = 6; continue; }
        if (!strcmp(line, "layout_version 7")) { version = 7; continue; }
        if (!strcmp(line, "layout_version 8")) { version = 8; continue; }
        if (!strcmp(line, "layout_version 9")) { version = 9; continue; }
        if (!strcmp(line, "layout_version 10")) { version = 10; continue; }
        if (!strcmp(line, "layout_version 11")) { version = 11; continue; }
        if (!strcmp(line, "layout_version 12")) { version = 12; continue; }
        if (!strcmp(line, "layout_version 13")) { version = 13; continue; }
        if (!strcmp(line, "layout_version 14")) { version = 14; continue; }
        if (!strcmp(line, "layout_version 15")) { version = 15; continue; }
        if (!strcmp(line, "layout_version 18")) {version=18;continue;}
        if (!strcmp(line, "layout_version 17")) {version=17;continue;}
        if (!strcmp(line, "layout_version 16")) { version = 16; continue; }
        if (!strncmp(line, "icon lock ", 10)) continue; // retired v16 icon
        if (!strncmp(line, "icon ", 5)) {
            int choice;
            char hash[65], extra;
            bool matched = false;
            if (sscanf(line, "icon %31s %d %64s %c", key, &choice, hash, &extra) == 3 &&
                ((choice == -1 && icon_hash_valid(hash)) || (choice >= 0 && choice <= BUILTIN_ICON_COUNT && !strcmp(hash, "-")))) {
                for (int i : ICON_CONTROLS) if (!strcmp(key, DEFS[i].key) && !icons[i]) {
                    layout.icons[i].choice = choice;
                    if (choice == -1) SDL_strlcpy(layout.icons[i].hash, hash, sizeof layout.icons[i].hash);
                    icons[i] = matched = true;
                }
            }
            // Versions 2 and 3 persisted icon rows for controls no longer
            // present in the current icon selector. Ignore only those legacy
            // rows while retaining strict validation for current layouts.
            if (!matched && version >= 4) invalid_icon = true;
            continue;
        }
        if (!strncmp(line, "template_name ", 14)) {
            named = template_name_valid(line + 14);
            if (named) SDL_utf8strlcpy(stored_name, line + 14, sizeof stored_name);
            continue;
        }
        int index, at = 0, pad;
        unsigned mask;
        char extra;
        auto &sw=layout.swipe;
        if(!strncmp(line,"y_swipe ",8)){
            int *v=sw.action+10;
            if(ySwipe || sscanf(line,"y_swipe %4d %4d %4d %4d %4d %c",&layout.range_pct[2],v,v+1,v+2,v+3,&extra)!=5 ||
               layout.range_pct[2]<110 || layout.range_pct[2]>800){close657();return false;}
            ySwipe=true;continue;
        }
        if(!strncmp(line,"gesture_map ",12)){
            int *v=sw.action;
            if(gestures || sscanf(line,"gesture_map %4d %4d %4d %4d %4d %4d %4d %4d %4d %4d %c",
                v,v+1,v+2,v+3,v+4,v+5,v+6,v+7,v+8,v+9,&extra)!=10){close657();return false;}
            gestures=true;continue;
        }
        if(!strncmp(line,"edge_behavior ",14)){
            if(edges || sscanf(line,"edge_behavior %4d %4d %4d %4d %4d %4d %c",
                &sw.right,&sw.button,&sw.width,&sw.left,&sw.leftButton,&sw.leftWidth,&extra)!=6){close657();return false;}
            edges=true;continue;
        }
        int shown;
        if (sscanf(line, "show_button %d %d %c", &index, &shown, &extra) == 2 &&
            index >= 0 && index < TB_COUNT && shown >= -1 && shown <= (index == TB_RSTICK_R ? 2 : 1)) {
            layout.touch_show[index] = shown;
            show_buttons[index] = true;
            continue;
        }
        int ry614,vu614,vd614;
        float as615;
        if(sscanf(line,"ammo_scale615 %f",&as615)==1){
            if(!std::isfinite(as615) || as615<.5f || as615>2.5f){close657();return false;}
            layout.ammoScale615=as615;continue;
        }
        if(sscanf(line,"keys614 %2d %4d %4d %c",&ry614,&vu614,&vd614,&extra)==3){
            if((unsigned)ry614>1 || vu614< -1 || vd614< -1 ||
               (vu614>=0 && !swipe_allowed569(-1,vu614)) || (vd614>=0 && !swipe_allowed569(-1,vd614))){close657();return false;}
            layout.reverseY614=ry614;layout.vol614[0]=vu614;layout.vol614[1]=vd614;continue;
        }
        int reverse613;
        if(sscanf(line,"gyro_reverse613 %2d %c",&reverse613,&extra)==1){
            if((unsigned)reverse613>1){close657();return false;}
            layout.reverse613=reverse613;continue;
        }
        int point612,gyro612;float gain612;
        if(sscanf(line,"aim_tools612 %2d %2d %f %c",&point612,&gyro612,&gain612,&extra)==3){
            if((unsigned)point612>1 || (unsigned)gyro612>1 || !(gain612>=.1f && gain612<=5.f)){close657();return false;}
            layout.point612=point612;layout.gyro612=gyro612;layout.gain612=gain612;continue;
        }
        float scope_x, scope_y;
        if (sscanf(line, "ranged_aim_speed %f %f %c", &scope_x, &scope_y, &extra) == 2) {
            if (!std::isfinite(scope_x) || !std::isfinite(scope_y) || scope_x < .1f || scope_x > 5.f || scope_y < .1f || scope_y > 5.f) { close657(); return false; }
            aim=true;layout.scope_speed_x = scope_x; layout.scope_speed_y = scope_y;
            continue;
        }
        int xr,ar;
        if(sscanf(line,"wheel_aim565 %4d %2d %c",&xr,&ar,&extra)==2){
            if(xr<60 || xr>200 || ar<0 || ar>1){close657();return false;}
            layout.wheelPct565=xr; layout.ranged_three565=ar; continue;
        }
        if(sscanf(line,"r_arc543 %d %d %c",&xr,&ar,&extra)==2){
            arc=true;layout.arcPct543=std::clamp(xr,150,800);
            layout.arcDeg543=std::clamp(ar,30,180);
            continue;
        }
        if (sscanf(line,"attack_range %d %d %c",&xr,&ar,&extra)==2) {
            ranges=true;layout.range_pct[0]=std::clamp(xr,110,800);
            layout.range_pct[1]=std::clamp(ar,110,500);
            continue;
        }
        int combo_window, floating, simultaneous, auto_run, button_camera, lock_on, persistent_lock, icon_style;
        float camera_speed;
        if (sscanf(line, "button_behavior %d %d %d %d %d %d %d %f %d %c", &combo_window, &floating,
                   &simultaneous, &auto_run, &button_camera, &lock_on, &persistent_lock,
                   &camera_speed, &icon_style, &extra) == 9) {
            const bool valid = (combo_window == COMBO_LENIENT || combo_window == COMBO_STRICT) &&
                (floating == 0 || floating == 1) && (simultaneous == 0 || simultaneous == 1) &&
                (auto_run == 0 || auto_run == 1) &&
                (button_camera >= TOUCH_DRAG_COMBO_WINDOW && button_camera <= TOUCH_DRAG_RADIUS) &&
                (lock_on >= 0 && lock_on <= 2) && (persistent_lock == 0 || persistent_lock == 1) &&
                std::isfinite(camera_speed) && camera_speed >= .2f && camera_speed <= 5.0f &&
                icon_style >= 0 && icon_style <= 2 && !behavior_present;
            if (valid) {
                // layout v14 stored the former On/Off switch: Off used the
                // hold-and-slide combo behavior, On dragged the camera.
                if (version == 14) button_camera = button_camera ? TOUCH_DRAG_CAMERA : TOUCH_DRAG_HOLD_COMBO;
                layout.combo_window = combo_window; layout.touch_floating = floating;
                layout.touch_combo_simultaneous = simultaneous; layout.touch_auto_r = auto_run;
                layout.touch_button_camera = button_camera; layout.lock_on = lock_on;
                layout.persistent_lock_on = persistent_lock; layout.touch_camera = camera_speed;
                layout.button_icons = icon_style; behavior_present = true;
            } else invalid_behavior = true;
            continue;
        }
        if (combos && sscanf(line, "combo_mask %d %u %c", &index, &mask, &extra) == 2 &&
                index >= 1 && index <= TOUCH_COMBOS && mask <= 0xffff) {
            char binding[128];
            config_combo_text(mask, binding, sizeof binding);
            if (strlen(binding) < sizeof combos->touch_weapon_combo[0][0]) {
                SDL_strlcpy(combos->touch_weapon_combo[combo_profile][index - 1], binding,
                            sizeof combos->touch_weapon_combo[0][0]);
                masks[index - 1] = true;
            }
            continue;
        }
        if(combos && version>=17 && !strncmp(line,"combo_order ",12)){
            if(sscanf(line,"combo_order %d%n",&index,&at)!=1 || index<1 || index>TOUCH_COMBOS ||
               ordered560[index-1] || line[at]!=' ' || strlen(line+at+1)>=sizeof order560[0]){
                close657();return false;
            }
            ordered560[index-1]=true;
            SDL_strlcpy(order560[index-1],line+at+1,sizeof order560[0]);
            continue;
        }
        if (combos && sscanf(line, "combo_pad %d %d %c", &index, &pad, &extra) == 2 &&
                index >= 1 && index <= TOUCH_COMBOS) {
            combos->touch_weapon_combo_pad[combo_profile][index - 1] = pad;
            pads[index - 1] = true;
            continue;
        }
        // Consume the writer's one separator; all remaining spaces belong to the name.
        if (sscanf(line, "combo_name %d%n", &index, &at) == 1 && at > 0 && line[at] == ' ' &&
                index >= 1 && index <= TOUCH_COMBOS && strlen(line + at + 1) < TOUCH_COMBO_NAME_MAX) {
            SDL_utf8strlcpy(layout.swipe.names[index-1],line+at+1,TOUCH_COMBO_NAME_MAX);
            if(combos) SDL_utf8strlcpy(combos->touch_combo_name[index - 1], line + at + 1, TOUCH_COMBO_NAME_MAX);
            names[index - 1] = true;
            continue;
        }
        float x, y, scale;
        if (sscanf(line, "%31s", key) != 1) continue;
        if (!strcmp(key, "hud_map") || !strcmp(key, "editor_panel")) {
            bool panel = !strcmp(key, "editor_panel");
            bool valid = sscanf(line, "%31s %f %f %f %c", key, &x, &y, &scale, &extra) == 4 &&
                         std::isfinite(x) && std::isfinite(y) && scale == 1.0f;
            if (panel) {
                valid = valid && !editor_present && x >= 0 && x <= 1 && y >= 0 && y <= 1;
                if (valid) layout.editor_x = x, layout.editor_y = y, editor_present = true;
            } else {
                valid = valid && !zones[TZ_MAP] && fabsf(x) <= 1400 && fabsf(y) <= 800;
                if (valid) layout.zx[TZ_MAP] = x, layout.zy[TZ_MAP] = y, zones[TZ_MAP] = true;
            }
            invalid_editor |= !valid;
            continue;
        }
        if (sscanf(line, "%31s %f %f %f", key, &x, &y, &scale) != 4) continue;
        if (!strcmp(key,"attack_style") && x>=0 && x<=STYLE_CLASSIC && x==(int)x)layout.style=(int)x;
        if (!strcmp(key, "editor_grid") && x >= 0 && x <= 2 && x == (int)x) layout.editor_grid = (int)x;
        if (!strcmp(key, "attack_seam") && (x == 0 || x == 1) && y == 0 && scale == 1)
            layout.attack_seam = x != 0;
        if (!strcmp(key, "attack_seam_offset") && std::isfinite(x) && std::isfinite(y) &&
            fabsf(x) <= 1.5f && fabsf(y) <= .8f && scale == 1)
            layout.seam_dx = x, layout.seam_dy = y;
        if (!strncmp(key, "opacity_", 8) && x >= 0.0f && x <= 1.0f) {
            for (int i = 0; i < C_COUNT; ++i)
                if (!strcmp(key + 8, DEFS[i].key)) layout.opacity[i] = x;
        }
        if (fabsf(x)<=4 && fabsf(y)<=2) {
            if (!strcmp(key,"custom_bar")) layout.bar_dx=x,layout.bar_dy=y;
            if (!strcmp(key,"ammo_strip")) layout.ammo_dx=x,layout.ammo_dy=y;
            if (!strcmp(key,"shortcut_item")) layout.shortcut_dx=x,layout.shortcut_dy=y;
        }
        for (int i = 0; i < C_COUNT; ++i)
            if (!strcmp(key, DEFS[i].key) && x > 0 && x < 4 && y > 0 && y < 1 && scale >= .4f && scale <= 2.5f) {
                layout.x[i] = x, layout.y[i] = y, layout.scale[i] = scale;
                controls[i] = true;
            }
        for (int i = 0; i < TZ_COUNT; ++i)
            if (!strcmp(key, ZONE_SCALE_KEY[i]) && x >= .5f && x <= 2.5f && y == 0 && scale == 1) {
                layout.zscale[i] = x;
                zone_scales[i] = true;
            }
        for (int i = 0; i < TZ_COUNT; ++i)
            if (!strcmp(key, ZONE_KEY[i]) && fabsf(x) <= 1400 && fabsf(y) <= 800) {
                layout.zx[i] = x, layout.zy[i] = y;
                zones[i] = true;
            }
    }
    bool ok = (!f || !ferror(f)) && version && !invalid_icon && !invalid_editor && !invalid_behavior && (!name || named);
    close657();
    if (!ok) return false;
    for (int i = 0; i < C_LAID; ++i) {
        bool added_face_key = i >= C_RX && i <= C_RY && version < 10;
        if (!added_face_key && ((version >= 5 && i != C_WHEEL && (i != C_RSTICK_R || version >= 8)) || i < C_RSTICK_TOGGLE))
            ok = ok && controls[i];
    }
    for (int k = 0; k < TZ_MAP; ++k) ok = ok && zones[k];
    if (version >= 4) ok = ok && zones[TZ_MAP] && editor_present;
    if (version >= 9) ok = ok && zones[TZ_STATUS];
    if (version >= 11) for (int k=0;k<(version>=16?TZ_HP:TZ_ROSTER);++k) ok = ok && zone_scales[k];
    if(version>=16) ok=ok && zones[TZ_ROSTER];
    for(int i=TZ_HP;i<TZ_COUNT;i++){
        if(!zones[i]){layout.zx[i]=layout.zx[TZ_STATUS];layout.zy[i]=layout.zy[TZ_STATUS];}
        if(!zone_scales[i])layout.zscale[i]=layout.zscale[TZ_STATUS];
    }
    if(version<=16){
        for(int k=TB_PAD_ICON;k<TB_COUNT;++k)if(!show_buttons[k]){
            layout.touch_show[k]=(k==TB_PAD_ICON || k==TB_ARTS_PANEL);
            show_buttons[k]=true;
        }
    }
    if (version >= 12) for (bool present : show_buttons) ok = ok && present;
    if (version >= 14) ok = ok && behavior_present;
    if (version >= 5) for (int i : ICON_CONTROLS) {
        if (version >= 3 || !is_ammo(i)) ok = ok && icons[i];
    }
    if(version>=18 && !ySwipe)return false;
    if(version<18){
        const int defaults561[]=SW_DEFAULTS556;
        for(int k=10;k<14;k++)layout.swipe.action[k]=combos?combos->gesture556[k]:defaults561[k];
        if(version>=17 && combos)layout.range_pct[2]=440;
    }
    if(version>=17){
        if(!gestures || !edges || !arc || !ranges || !aim || !layout.swipe.valid())return false;
        layout.swipe.present=true;
        if(combos){
            layout.swipe.apply(*combos);
            for(int k=0;k<TOUCH_COMBOS;k++){
                auto &binding=combos->touch_weapon_combo[combo_profile][k];
                const auto mask=config_combo_mask(order560[k]);
                if(!ordered560[k] || (order560[k][0] && !mask) || mask!=config_combo_mask(binding))return false;
                SDL_strlcpy(binding,order560[k],sizeof binding);
            }
        }
    }
    if (combos) {
        for (int i = 0; i < TOUCH_COMBOS; ++i) ok = ok && masks[i] && pads[i] && names[i];
        char error[192];
        ok = ok && config_validate(combos, error, sizeof error);
    }
    if(!ok)return false;
    if (version < 3) migrate_common_ammo(layout);
    *out = layout;
    if (name) SDL_utf8strlcpy(name, stored_name, TOUCH_TEMPLATE_NAME_MAX);
    return true;
}

void load_common_layout(Layout *layout) {
    *layout = defaults(COMMON_BASE);
    if (!load_layout_file(layout, COMMON_PATH) &&
        !load_layout_file(layout, "touch_layout_common.txt") &&
        !load_layout(layout, COMMON_BASE)) *layout = defaults(COMMON_BASE);
    migrate_common_ammo(*layout);
    layout->style = STYLE_SEPARATE;
    layout->weapon_profile = -1;
}

void template_path(int slot, char *path, size_t size) {
    snprintf(path, size, "touch_template_%02d.txt", slot + 1);
}

struct Geo {
    ImVec2 c;
    float r;
};
// The animated position is never written into a saved layout.
static std::atomic<float> gearSlide562{0.f};
static std::atomic<uint64_t> gearTap562{0};
static float gearStep562(float slide,bool enabled,uint64_t now,uint64_t tap,uint64_t &since,uint64_t &prev){
    if(!enabled){since=prev=0;return 0;}
    if(!since || now<since)since=now;
    uint64_t start=std::max(since,tap);
    uint64_t elapsed=prev && now>prev?now-prev:0;
    prev=now;
    bool retract=now>=start && now-start>=10000*MS;
    if(retract)elapsed=std::min(elapsed,now-start-10000*MS);
    else if(now>=start)elapsed=std::min(elapsed,now-start);
    float step=float(elapsed)/float(200*MS);
    return std::clamp(slide+(retract?step:-step),0.f,1.f);
}
static Geo gearPosition562(Geo g,float slide){
    g.c.y+=(-.6f*g.r-g.c.y)*slide;
    return g;
}
Geo place(const Layout &l, int i, float w, float h) {
    const float travel=travel586(w,h);
    const Def &d = DEFS[i];
    if (i == C_DPAD) return place(l, C_HDPAD, w, h);
    if(i==C_SETTINGS){
        auto pad=dock597::position(l.padDock,.041f*h,w,h,0);
        bool editing=g_editor_visible.load();
        if(l.gearDock.edge){
            float r=d.r*l.scale[i]*h;
            auto c=dock597::position(l.gearDock,r,w,h,editing?0.f:gearSlide562.load(),
                                     touch_show_setting(TB_PAD_ICON)?&pad:nullptr);
            return {ImVec2(c.x,c.y),r};
        }
        if(!editing){
            Geo gear{ImVec2(l.x[i]*travel,h-l.y[i]*h),d.r*l.scale[i]*h};
            float margin=std::min(gear.r,w*.49f);
            gear.c.x=std::clamp(gear.c.x,margin,w-margin);
            gear.c.y=std::clamp(gear.c.y,gear.r,h-gear.r);
            auto edge=dock597::nearest(gear.c.x,gear.c.y,w,h);
            auto dest=dock597::position(edge,gear.r,w,h,1,touch_show_setting(TB_PAD_ICON)?&pad:nullptr);
            float gap=gear.r+.073f*h;
            bool v=dock597::vertical(edge.edge);
            if(touch_show_setting(TB_PAD_ICON) && hypotf(gear.c.x-pad.x,gear.c.y-pad.y)<gap){
                float &a=v?gear.c.y:gear.c.x;
                float other=v?pad.y:pad.x, length=v?h:w;
                a=(a<other && other-gap>=gear.r) || other+gap>length-gear.r?other-gap:other+gap;
            }
            float slide=gearSlide562.load();
            if(edge.edge==dock597::Top && dest.x==gear.c.x)return gearPosition562(gear,slide);
            gear.c.x+=(dest.x-gear.c.x)*slide;
            gear.c.y+=(dest.y-gear.c.y)*slide;
            return gear;
        }
    }
    if (i == C_WHEEL) {
        const float radius = d.r * l.scale[i] * h;
        const float margin = std::min(.231f*h*(l.wheelPct565*.01f),.49f*w);
        const float x = from_right(l, i) ? w - l.x[i] * travel : l.x[i] * travel;
        const float y = h - l.y[i] * h;
        return {ImVec2(std::clamp(x, margin, w-margin), std::clamp(y, margin, h-margin)), radius};
    }
    if (i == C_MINUS) return {place(MENU_LAYOUT, C_MAP, w, h).c, d.r * MENU_LAYOUT.scale[C_MAP] * h};
    if (i == C_CORNER) {  // (c: the centre of its bend; a larger band stays against the edges)
        float r = d.r * l.scale[i] * h, in = r * (1 + BAND_T);
        return {ImVec2(w - l.x[i] * travel - in, h - l.y[i] * h - in), r};
    }
    if (i == C_MPILL) return place(MENU_LAYOUT, C_ATTACK, w, h);
    if (i == C_FX || i == C_FY || i == C_ML || i == C_MR || i == C_MZL || i == C_MZR) {  // round the pill, where dodge and
        Geo g = place(MENU_LAYOUT, C_ATTACK, w, h);  // guard are in a hunt, and tabs above it, below the game's windows at the top right
        float k = MENU_LAYOUT.scale[C_ATTACK], r = d.r * MENU_LAYOUT.scale[i] * h;
        int n = i == C_FX ? 0 : i == C_FY ? 1 : i == C_ML ? 2 : i == C_MR ? 3 : i == C_MZL ? 4 : 5;
        // (ZL a tab's width left of L; ZR right above R, as on the controller: ZL / ZR beyond L / R)
        static const float ox[6] = {.155f, -.25f, -.215f, .16f, -.37f, .16f}, oy[6] = {.15f, .175f, -.13f, -.25f, -.13f, -.355f};
        float mx = n >= 2 ? r * 1.8f : r * 1.1f, my = r * 1.1f;  // (a pill moved to an edge: they stay on the screen)
        return {ImVec2(std::clamp(g.c.x + ox[n] * k * h, mx, w - mx), std::clamp(g.c.y + oy[n] * k * h, my, h - my)), r};
    }
    float r=d.r*l.scale[i]*h,px=l.x[i]*travel;
    if(travel<h){
        float margin=fminf(r,w*.49f);
        px=std::clamp(px,margin,w-margin);
    }
    return {ImVec2(from_right(l,i)?w-px:px,h-l.y[i]*h),r};
}

// the d-pad's direction under a finger, from its centre: one at a time (a menu's cursor goes one way: a thumb between
// two arms pressing both makes it jump), and the one held stays until the thumb is clearly nearer another
const uint64_t DPAD_UP = B(BTN_UP), DPAD_DOWN = B(BTN_DOWN), DPAD_LEFT = B(BTN_LEFT), DPAD_RIGHT = B(BTN_RIGHT);
int dpad_part(Geo g, float x, float y, int held = 0) {
    float dx = x - g.c.x, dy = y - g.c.y, ax = fabsf(dx), ay = fabsf(dy);
    if (hypotf(dx, dy) < g.r * (held ? .12f : .17f)) return 0;  // (the middle: none)
    const float STICKY = 1.35f;
    bool across = held & 3 ? ax * STICKY >= ay : held & 12 ? ax >= ay * STICKY : ax >= ay;
    return across ? (dx > 0 ? 1 : 2) : (dy < 0 ? 4 : 8);  // (right, left; up, down)
}
uint64_t dpad_buttons(int part) {
    return (part & 1 ? DPAD_RIGHT : 0) | (part & 2 ? DPAD_LEFT : 0) | (part & 4 ? DPAD_UP : 0) | (part & 8 ? DPAD_DOWN : 0);
}

// The band's middle line: the point s along it (0 its left end, BAND_LEN * r its top), off it by e (> 0 toward the outside)
ImVec2 band_point(Geo g, float s, float e) {
    float r = g.r, left = BAND_LEFT * r, bend = PI * .5f * r;
    if (s <= left) return ImVec2(g.c.x - left + s, g.c.y + r + e);
    if (s >= left + bend) return ImVec2(g.c.x + r + e, g.c.y - (s - left - bend));
    float an = PI * .5f - (s - left) / r;
    return ImVec2(g.c.x + cosf(an) * (r + e), g.c.y + sinf(an) * (r + e));
}
// How far a point is from the middle line, and how far along it (ends included: their round caps)
float band_distance(Geo g, float x, float y, float *along) {
    float r = g.r, left = BAND_LEFT * r, bend = PI * .5f * r, up = BAND_UP * r, px = x - g.c.x, py = y - g.c.y, s, d;
    if (px <= 0 && py >= 0) {  // (the straight part along the bottom)
        float t = std::clamp(px + left, 0.0f, left);
        s = t, d = hypotf(px + left - t, py - r);
    } else if (px >= 0 && py <= 0) {  // (the one up the side)
        float t = std::clamp(-py, 0.0f, up);
        s = left + bend + t, d = hypotf(px - r, -py - t);
    } else if (px > 0 && py > 0) {  // (the bend)
        float an = atan2f(py, px);
        s = left + (PI * .5f - an) * r, d = fabsf(hypotf(px, py) - r);
    } else {  // (inside the band's open side: the nearer end of the two straight parts)
        float a = hypotf(px + std::min(left, -px), py - r), b = hypotf(px - r, py + std::min(up, -py));
        s = a < b ? left + std::max(px, -left) : left + bend + std::min(up, -py), d = std::min(a, b);
    }
    if (along) *along = s;
    return d;
}
int band_part(Geo g, float x, float y) {  // PILL_BUTTONS' index
    float s = 0;
    band_distance(g, x, y, &s);
    s /= g.r * BAND_LEN;
    return s < BAND_GUARD ? 3 : s < BAND_SEAM0 ? 1 : s < BAND_SEAM1 ? 2 : 0;
}

float pill_distance(Geo g, float x, float y) {  // from the pill's axis
    float half = g.r * PILL_HALF, px = x - g.c.x, py = y - g.c.y;
    float t = std::clamp(px * PILL_U.x + py * PILL_U.y, -half, half);
    float qx = px - PILL_U.x * t, qy = py - PILL_U.y * t;
    return sqrtf(qx * qx + qy * qy);
}
int pill_part(Geo g, float x, float y) {  // 0 the upper half (A, heavy), 1 the lower (X, light), 2 the seam (both)
    float t = ((x - g.c.x) * PILL_U.x + (y - g.c.y) * PILL_U.y) / (g.r * PILL_HALF);
    return t > PILL_SEAM ? 0 : t < -PILL_SEAM ? 1 : 2;
}

// the point between the separate attack buttons that presses both (not when they are moved far apart)
bool separate_seam(const Layout &l, float w, float h, ImVec2 *at, float *size) {
    if (!l.attack_seam) return false;
    Geo a = place(l, C_HEAVY, w, h), b = place(l, C_LIGHT, w, h);
    *at = ImVec2((a.c.x + b.c.x) * .5f + h*l.seam_dx, (a.c.y + b.c.y) * .5f + h*l.seam_dy);
    *size = a.r * .3f;
    return true;
}
bool attack_seam_place(const Layout &l, float w, float h, Geo *g) {
    ImVec2 at;
    float size;
    if (!separate_seam(l,w,h,&at,&size)) return false;
    *g={at,size};
    return true;
}

// the control under a finger (a little larger than its art: a thumb is wider), and the attack pill's part
int hit(const Layout &l, float x, float y, float w, float h, int *part, float slop, bool stick, bool menu,
        bool in_quest, bool editing, int profile = -1) {
    int best = -1;
    float bd = 1e30f;
    int ranged = profile >= 0 ? ranged_layout_profile(profile) : -1;
    for (int i = 0; i < C_COUNT; i++) {
        if (!(editing ? in_editor(i, in_quest, profile) : in_mode(i, menu, in_quest, ranged)) ||
            (i == C_STICK && !stick)) continue;
        Geo g = place(l, i, w, h);
        float d = i == C_ATTACK || i == C_MPILL ? pill_distance(g, x, y) / (g.r * (slop - .07f))
                : i == C_CORNER ? band_distance(g, x, y, nullptr) / (g.r * BAND_T * (slop - .07f))
                : is_tab(i) ? std::max(fabsf(x - g.c.x) / (g.r * TAB_W * slop), fabsf(y - g.c.y) / (g.r * TAB_H * slop))
                                : hypotf(x - g.c.x, y - g.c.y) / (g.r * slop);
        if (d < 1 && d < bd) bd = d, best = i;
    }
    if (best == C_ATTACK && part) *part = pill_part(place(l, C_ATTACK, w, h), x, y);
    if (best == C_MPILL && part) {  // (no seam: nothing presses both in a menu)
        Geo g = place(l, C_MPILL, w, h);
        *part = (x - g.c.x) * PILL_U.x + (y - g.c.y) * PILL_U.y > 0 ? 0 : 1;
    }
    if (best == C_CORNER && part) *part = band_part(place(l, C_CORNER, w, h), x, y);
    if (part && !(menu && in_quest) && g_style.load() == STYLE_SEPARATE &&
        (editing ? in_editor(C_LIGHT, in_quest, profile) : in_mode(C_LIGHT, menu, in_quest, ranged))) {  // (the separate attacks' seam)
        ImVec2 at;
        float size;
        if (separate_seam(l, w, h, &at, &size) && hypotf(x - at.x, y - at.y) < size * 1.5f) best = C_LIGHT, *part = 1;
    }
    if (best >= 0 && is_dpad(best) && part) *part = dpad_part(place(l, best, w, h), x, y);
    return best;
}

// ------------------------------------------------------------------ the moved HUD parts (render thread -> others)
struct ArtRow {
    float game_y0, game_y1, canvas_y0, canvas_y1;
};
struct Zones {
    int n[TZ_COUNT];
    float gy[TZ_COUNT][128], cx[TZ_COUNT][128], cy[TZ_COUNT][128];  // the game's y; where on the canvas
    uint64_t ns[TZ_COUNT];
    int art_count;
    ArtRow art_rows[3];
    unsigned art_slot_mask;
    float art_slot_y[3];  // native direction or X / A / B icons identify slots even when empty rows are absent
    uint64_t art_slot_ns;
};
std::mutex g_zone_lock;
Zones g_zones, g_build;  // (g_build: the render thread's alone)
struct ArtPiece { float game_y, x, y; };
std::vector<ArtPiece> g_build_arts;
constexpr float ART_ROW_GAP = 22.0f;
bool g_build_menu;       // (render thread) a menu window of the game's in this frame
std::atomic<uint64_t> g_menu_ns;  // when one was last drawn
// how far each part's art reaches past its pieces' positions, in the game's units (left, top, right, bottom)
const float MARGIN[TZ_COUNT][4] = {{61, 17, 85, 23}, {17, 13, 115, 11}, {30, 26, 30, 13}, {0, 0, 0, 0}, {18, 14, 18, 14}, {24, 20, 180, 26},{8,7,18,6},{8,6,18,6},{10,9,32,9}};
const float ZONE_SLOP = 10.0f;

// The parts are gone (a menu over the hunt, a cutscene) once no frame has drawn them for three frames' time (at
// least 250 ms, at most 1.5 s: a slow frame now and then must not take them away under a finger)
std::atomic<uint64_t> g_frame_ns{16 * 1000000ull};  // the time between presented frames, smoothed
uint64_t stale_limit(void) { return std::clamp<uint64_t>(3 * g_frame_ns.load(), 250 * 1000000ull, 1500 * 1000000ull); }
bool stale(const Zones &z, int k) { return SDL_GetTicksNS() - z.ns[k] > stale_limit(); }
// The menu layout: while a menu window of the game's is open (drawn just now), and while the hunter is not being
// played (the title, the main menu, the character creation, a cutscene: no hunt camera and no town walked for a few
// seconds - a few, so carving or a short animation in a hunt, when the camera handler does not run, keeps the layout)
// A window on that layer that comes up by itself while the hunter is being played, a chat bubble, is no menu: the game's
// menus open at a press. Nothing shows which of the two it is: not the hunter, not the game's globals, and the hunt camera
// runs under a menu too. A real one taken for a bubble can still be answered: the hunt's layout has A and B
std::atomic<uint64_t> g_play_ns;  // (plat_now_ns) when the hunter was last played
std::atomic<uint64_t> g_press_ns;  // (SDL_GetTicksNS) when a button that can open a menu was last pressed
bool g_window_open, g_window_asked;
std::atomic<bool> g_resume_menu;
const uint64_t PLAY_HOLD = 4000 * 1000000ull, WINDOW_PRESS = 1500 * 1000000ull, PLAY_NOW = 400 * 1000000ull;
bool game_menu(void) {
    uint64_t m = g_menu_ns.load(), p = g_play_ns.load(), now = plat_now_ns(), ticks = SDL_GetTicksNS();
    if (m && ticks - m < stale_limit() && g_resume_menu.exchange(false)) {
        g_window_open = g_window_asked = true;
        return true;  // the native menu survived app suspension; its old timing cannot classify the first resumed frame
    }
    if (m && ticks - m < stale_limit()) {
        if (!g_window_open) g_window_asked = !p || now - p > PLAY_NOW || ticks - g_press_ns.load() < WINDOW_PRESS;
        g_window_open = true;
        if (g_window_asked) return true;
    } else {
        g_window_open = false;
    }
    return !p || now - p > PLAY_HOLD;
}
// (a bow drawn or a gun aimed has a camera of its own: the hunt camera's handler doesn't run then)
void play_seen(uint32_t hunter) {  // (the SDL main thread, each input update)
    uint64_t now = plat_now_ns(), town = g_town_ns;
    // The arts can be ready before the hunt camera has run. A fresh native HUD is also gameplay evidence,
    // but a cached art panel underneath a menu must not make that menu disappear from the touch controls.
    uint64_t ticks = SDL_GetTicksNS(), menu = g_menu_ns.load();
    bool arts = false;
    if (hunter && presence_in_quest() && (!menu || ticks - menu >= stale_limit())) {
        std::lock_guard<std::mutex> l(g_zone_lock);
        arts = g_zones.n[TZ_ARTS] && !stale(g_zones, TZ_ARTS);
    }
    if (mousecam_active() || (town && now - town < 400 * 1000000ull) || weapon_moving(hunter) || weapon_aiming(hunter) || arts) g_play_ns = now;
}

// The game's picture in the window: as wide as it fits in its own shape (g_render_aspect), centred (device.c
// backend_present), with bars when the shapes differ; the HUD's 1280x720 canvas covers the picture
struct Pic {
    float x0, y0, w, h;
};
Pic picture(float w, float h) {
    float a = g_render_aspect > 0 ? g_render_aspect : w / h, pw = w, ph = w / a;
    if (ph > h) ph = h, pw = h * a;
    return {(w - pw) * .5f, (h - ph) * .5f, pw, ph};
}
float squeeze(void) {  // (exec.c: the HUD keeps its 16:9 shape on a wider picture)
    float a = g_render_aspect;
    return a > 16.0f / 9.0f ? (16.0f / 9.0f) / a : 1.0f;
}
float squeeze_y(void) {
    float a = g_render_aspect;
    return a > 0 && a < 16.0f / 9.0f ? a / (16.0f / 9.0f) : 1.0f;
}

struct Rect {
    float x0, y0, x1, y1;
    bool ok;
    bool in(float x, float y) const { return ok && x >= x0 && x <= x1 && y >= y0 && y <= y1; }
};
Pic mix_picture(float w, float h) {
    const float aspect = g_render_aspect > 0 ? g_render_aspect : 16.0f / 9.0f;
    if (!std::isfinite(w) || !std::isfinite(h) || w <= 0 || h <= 0 || !std::isfinite(aspect)) return {};
    const float pw = std::min(w, h * aspect), ph = pw / aspect;
    return {(w - pw) * .5f, (h - ph) * .5f, pw, ph};
}
bool mix_pause_point(float u, float v, float w, float h, float *x, float *y) {
    if (!std::isfinite(u) || !std::isfinite(v) || u < 0 || u >= 1 || v < 0 || v >= 1) return false;
    const Pic p = mix_picture(w, h);
    const float mx = u * w, my = v * h;
    if (p.w <= 0 || p.h <= 0 || mx < p.x0 || mx >= p.x0 + p.w || my < p.y0 || my >= p.y0 + p.h) return false;
    *x = (mx - p.x0) * 1280 / p.w, *y = (my - p.y0) * 720 / p.h;
    return std::isfinite(*x) && std::isfinite(*y);
}
Rect mix_pause_rect(const MenuGeom &g, float w, float h) {
    const Pic p = mix_picture(w, h);
    if (p.w <= 0 || p.h <= 0) return {};
    // The native session froze this picture-space row when Combine was first touched; later menus cannot move it.
    Rect r{p.x0 + g.x * p.w / 1280, p.y0 + g.y * p.h / 720,
           p.x0 + (g.x + g.w) * p.w / 1280, p.y0 + (g.y + g.h) * p.h / 720, false};
    r.ok = std::isfinite(r.x0) && std::isfinite(r.y0) && std::isfinite(r.x1) && std::isfinite(r.y1) && r.x1 > r.x0 && r.y1 > r.y0;
    return r;
}
// The native panel may stack or place its two monster icons side by side.
static int target_hit530(const Zones &z,const Rect &r,float x,float y){
    if(!r.in(x,y))return -1;
    unsigned mask=mousecam_target_slots530();
    if(mask==1)return 0;
    if(mask==2)return 1;
    if(mask!=3)return -1;
    float xmin=1e9f,xmax=-1e9f,ymin=1e9f,ymax=-1e9f;
    for(int i=0;i<z.n[TZ_TARGET];i++){
        xmin=std::min(xmin,z.cx[TZ_TARGET][i]);xmax=std::max(xmax,z.cx[TZ_TARGET][i]);
        ymin=std::min(ymin,z.cy[TZ_TARGET][i]);ymax=std::max(ymax,z.cy[TZ_TARGET][i]);
    }
    return ymax-ymin>xmax-xmin ? (y>(r.y0+r.y1)*.5f) : (x>(r.x0+r.x1)*.5f);
}

struct EditorZone {
    Rect bounds{};  // canvas bounds before the saved manual offset
    float aspect{}, anchor{};
    bool moved{};
};
EditorZone g_editor_zones[TZ_COUNT], g_build_editor[TZ_COUNT];

Rect editor_zone_rect(const Layout &layout, int k, float w, float h, bool in_quest) {
    (void)in_quest;  // the minimap handle is also editable in town now
    if (k < 0 || k >= TZ_COUNT) return {};
    EditorZone z;
    {
        std::lock_guard<std::mutex> l(g_zone_lock);
        z = g_editor_zones[k];
    }
    const float sx = squeeze(), sy = squeeze_y();
    const bool moved = config_live_touch_hud() != 0;
    Rect r = z.bounds;
    if (!r.ok || z.aspect != g_render_aspect || z.anchor != g_ui_anchor_aspect || z.moved != moved) {
        // Keep an editable handle even before this HUD part has appeared in the current scene.
        const float aspect = g_render_aspect > 0 ? g_render_aspect : w / h;
        const float right = 640.0f * (1.0f + std::min(g_ui_anchor_aspect, aspect) / aspect);
        if (k == TZ_ITEM) {
            float x = moved ? 640.0f - 25.0f * sx : right - 190.0f * sx;
            r = {x, 720.0f - 80.0f * sy, x, 720.0f - 80.0f * sy, true};
        } else if (k == TZ_ARTS) {
            r = moved ? Rect{1280.0f - 243.0f * sx, 41.0f * sy, 1280.0f - 127.0f * sx, 107.0f * sy, true}
                      : Rect{right - 554.0f * sx, 720.0f - 89.0f * sy, right - 438.0f * sx, 720.0f - 23.0f * sy, true};
        } else if (k == TZ_TARGET) {
            float x = moved ? 1280.0f - 330.0f * sx : right - 80.0f * sx;
            r = {x, 55.0f * sy, x, 82.0f * sy, true};
        } else if (k == TZ_STATUS) {
            r = {0.0f, 0.0f, 70.f*sx, 90.f*sy, true};
        } else if(k>=TZ_HP) {
            float y=k==TZ_HP?20.f:k==TZ_STAMINA?33.f:63.f;
            r={85.f*sx,y*sy,(k==TZ_GAUGE?230.f:420.f)*sx,y*sy,true};
        } else if (k == TZ_ROSTER) {
            r = {18.f*sx, 105.f*sy, 240.f*sx, 250.f*sy, true};
        } else {  // the minimap: a compact handle, not the whole touch zone around it
            r = {right - 260.0f * sx, 0.0f, right, 260.0f * sy, true};
        }
    }
    float baseX=(r.x0+r.x1)*.5f,baseY=(r.y0+r.y1)*.5f;
    Pic p = picture(w, h);
    r.x0 = p.x0 + (r.x0 + (zoneX586(layout,k) - MARGIN[k][0] - ZONE_SLOP) * sx) * p.w / 1280.0f;
    r.x1 = p.x0 + (r.x1 + (zoneX586(layout,k) + MARGIN[k][2] + ZONE_SLOP) * sx) * p.w / 1280.0f;
    r.y0 = p.y0 + (r.y0 + (layout.zy[k] - MARGIN[k][1] - ZONE_SLOP) * sy) * p.h / 720.0f;
    r.y1 = p.y0 + (r.y1 + (layout.zy[k] + MARGIN[k][3] + ZONE_SLOP) * sy) * p.h / 720.0f;
    const float cx = p.x0 + (baseX + zoneX586(layout,k)*sx) * p.w / 1280.0f;
    const float cy = p.y0 + (baseY + layout.zy[k]*sy) * p.h / 720.0f;
    r.x0 = cx + (r.x0 - cx) * layout.zscale[k];
    r.x1 = cx + (r.x1 - cx) * layout.zscale[k];
    r.y0 = cy + (r.y0 - cy) * layout.zscale[k];
    r.y1 = cy + (r.y1 - cy) * layout.zscale[k];
    return r;
}

Rect zone_rect(const Zones &z, int k, float w, float h) {
    Rect r = {1e30f, 1e30f, -1e30f, -1e30f, false};
    if (!z.n[k] || stale(z, k)) return r;
    for (int i = 0; i < z.n[k]; i++) {
        r.x0 = std::min(r.x0, z.cx[k][i]), r.x1 = std::max(r.x1, z.cx[k][i]);
        r.y0 = std::min(r.y0, z.cy[k][i]), r.y1 = std::max(r.y1, z.cy[k][i]);
    }
    float s = squeeze();
    Pic p = picture(w, h);
    r.x0 = p.x0 + (r.x0 - (MARGIN[k][0] + ZONE_SLOP) * s) * p.w / 1280.0f, r.x1 = p.x0 + (r.x1 + (MARGIN[k][2] + ZONE_SLOP) * s) * p.w / 1280.0f;
    r.y0 = p.y0 + (r.y0 - MARGIN[k][1] - ZONE_SLOP) * p.h / 720.0f, r.y1 = p.y0 + (r.y1 + MARGIN[k][3] + ZONE_SLOP) * p.h / 720.0f;
    r.ok = true;
    return r;
}
// the Hunter Arts' rows (their pieces grouped by the game's y), top to bottom: screen y ranges
int arts_rows(const Zones &z, float w, float h, float rows[3][2], int slots[3] = nullptr) {
    int k = TZ_ARTS, nr = z.art_count;
    if (!nr || stale(z, k)) return 0;
    if (slots) {
        std::fill(slots, slots + 3, -1);
        if (SDL_GetTicksNS() - z.art_slot_ns <= stale_limit()) {
            for (int slot = 0; slot < 3; slot++) {
                if (!(z.art_slot_mask & (1u << slot))) continue;
                int row = -1;
                float best = 1e30f;
                for (int i = 0; i < nr; i++) {
                    float y = z.art_slot_y[slot];
                    const ArtRow &r = z.art_rows[i];
                    float d = y < r.game_y0 ? r.game_y0 - y : y > r.game_y1 ? y - r.game_y1 : 0;
                    if (d <= ART_ROW_GAP && d < best) best = d, row = i;
                }
                if (row >= 0) slots[row] = slots[row] == -1 ? slot : -2;
            }
        }
        unsigned identified = 0;
        bool complete = true;
        for (int i = 0; i < nr; i++) {
            if (slots[i] < 0 || (identified & (1u << slots[i]))) complete = false;
            else identified |= 1u << slots[i];
        }
        // v0.1.6 taps the visible row directly; partial icon metadata must not disable or alias those inputs.
        if (!complete) for (int i = 0; i < nr; i++) slots[i] = i;
    }
    Pic p = picture(w, h);
    for (int i = 0; i < nr; i++) {
        const ArtRow &r = z.art_rows[i];
        rows[i][0] = p.y0 + (r.canvas_y0 - MARGIN[k][1] - 4) * p.h / 720.0f;
        rows[i][1] = p.y0 + (r.canvas_y1 + MARGIN[k][3] + 4) * p.h / 720.0f;
    }
    return nr;
}
Zones zones(void) {
    std::lock_guard<std::mutex> l(g_zone_lock);
    return g_zones;
}

// ------------------------------------------------------------------ fingers (host main thread)
enum Kind { F_NONE, F_ARC543, F_BUTTON, F_STICK, F_RSTICK, F_RSTICK_R, F_CAMERA, F_MENU, F_ITEM, F_ARTS, F_TARGET, F_EDIT, F_GAME_MENU, F_EDIT_PANEL, F_QBACK, F_EQUIP434, F_CUSTOM_ITEM, F_BOMB, F_AMMO_GESTURE, F_WHEEL, F_SIMPLE, F_EDGE, F_APPEAR445, F_TOWN504, F_TAP504, F_LANG567, F_PAD567, F_KEEP585, F_DOCK597, F_CONFIRM700 };
#include "swipe604.h"
#include "hold_x617.h"
struct Finger {
    HoldX617 holdX617;
    int arcDirection569;
    char combo_order[32];
    bool combo_simultaneous;
    float item_cx, item_cw;
    float item_cy;
    float wheel_angle, wheel_turn;
    bool wheel_rotated;
    SDL_FingerID id;
    Kind kind;
    int ctl, part;       // the control / pill part; item gestures: 0 undecided, 1 horizontal items, 2 vertical ammo
    float x, y, x0, y0;  // pixels: now, where it landed
    uint64_t t0, step_at;
    float swipe, swipe_y;  // the item bar, a menu's cursor: pixels swiped since the last step
    bool outside463;
    bool quantity_sent518, moved, done, bar_open, bow_drag_blocked, camera_drag_blocked, item_arrow, shortcut_pick, slide_active;
    int simple_mode;
    uint64_t btn;          // ranged buttons at landing; F_GAME_MENU: the menu's identity at landing
    uint64_t slide_buttons;
    uint32_t slide_start_update;
    bool slide_committed;
    bool radial;
    int radial_stage;
    int customSlot, customAction, swipeSign;
    float swipePeak;
    // Input geometry frozen at contact. Drawing consumes a copy of raw coordinates.
    float radial_cx,radial_cy,radial_inner,radial_outer,radial_w,radial_h;
    bool drawn544,artSent544;
    bool holdInner558;
    bool yStarted574;
    bool longYBeforeSwipe761;
    bool resumedValor769, initialDrawn769, sawValor769;

    uint64_t radial_sent;
    int adaptive_choice;
    uint64_t adaptive_down_ns;
    uint64_t outside_epoch529;
    uint32_t aim_down_update;
    Outer604 outer604;
    int rapidSlot656; // Arc binding slot + 1, zero when inactive.
};
static void quantity476_motion(Finger &f,float y,float height){
    float delta=y-f.swipe_y;
    if(fabsf(delta)>=height*.018f){
        f.simple_mode=delta<0?1:-1;
        f.swipe_y=y;f.moved=true;
    }
}
static bool quantity476_valid(const Finger &f,int mode,uint64_t id){
    return f.kind==F_QBACK && f.ctl==19 && !f.done &&
        (f.slide_buttons ? id==f.slide_buttons : mode==23 && f.part==23);
}
struct Pulse {
    uint64_t buttons, from, until;  // (held from .. until: a sequence starts some later)
    bool dpad, art, radial;  // native HUD taps remain available when virtual controls are hidden
    int lx561,ly561;
    bool arc569;
    bool slash579;
    unsigned step580; // 0 ordinary pulse, 1 pending, 2 R, 3 R+stick, 4 R+stick+face
    uint32_t poll580;
    uint32_t hunter582,window582;
    int side582;
    bool pending582;
    bool wait583,released583;
    int family583,slot583;
    uint32_t action583,hunter583,poll583;
    uint64_t duration583,held583,release583;
    bool drawnDirection601;
    Sequence604 seq604; bool local606,primed606;
};
enum { E_SMALLER, E_BIGGER, E_OPACITY_DOWN, E_OPACITY_UP, E_WEAPON,
       E_GRID, E_FUNCTIONS, E_SCREEN_BUTTONS, E_SPACER_1, E_SPACER_2,
#ifdef __ANDROID__
       E_EXPORT_LAYOUT, E_IMPORT_LAYOUT,
#else
       E_SPACER_3, E_SPACER_4,
#endif
       E_RESET, E_CANCEL, E_SAVE, E_COUNT };
struct GestureOutput {
    int action = 0;
    int x = 0, y = 0;
    bool pending = false, latched = false, pressed = false, started = false;
    uint64_t until = 0, deadline = 0, afterSource = 0;
    uint32_t queuedHunter=0, preSample=0;
    uint32_t sourceAction=0, sourceTable=0, settleSample=0;
    bool settleSource=false;
    bool waiting=false;
    uint64_t source = 0, sourceReleaseTime = 0;
    uint32_t sourceSample = 0;
    bool sourceReleased = false;
    uint64_t releaseChord = 0;
    bool valorEntered=false, valorReleased=false;
    bool valorImmediate761=false;
    uint32_t valorSample=0;
    uint64_t valorReleaseTime=0;
    RepeatA656 repeat;
    uint32_t repeatSample = 0;
    uint64_t repeatChanged = 0;
};

struct GesturePreInputWindow {
    uint32_t hunter=0, action=0, table=0;
    float frame=0;
    bool blocked=false, delivered=false;
};
struct State {
    GestureOutput outputs[18];
    uint32_t releasedYHunter769 = 0;
    uint64_t releasedYUntil769 = 0;
    bool releasedYValor769 = false;
    GesturePreInputWindow preInput[64];
    uint64_t edge_until[2], edge_mask[2];
    uint16_t shortcut_item = 176;  // Small Barrel Bomb until the player binds another item.
    bool shortcut_binding = false;
    bool toggleR566=false, toggleZL570=false;
    int side579=2; // 2 leaves the stick alone, 0 explicitly centers it
    uint64_t pending569=0, deadline569=0, arcNext569=0;
    uint32_t update569=0, hunter569=0;
    bool prefix574=false, neutral574=false, extending575=false;
    uint64_t phase574=0;
    bool wheel_open = false;
    bool pad_wheel = false;
    int pad_wheel_slot = -1;
    uint64_t pad_l_since = 0;
    bool pad_l_chord = false;
    float pad_wheel_angle = 0, pad_wheel_turn = 0;
    bool pad_wheel_tracking = false;
    uint64_t pad_wheel_slot_since = 0;
    uint64_t pad_hud_held = 0;
    uint64_t pad_item_latched = 0;
    int wheel_binding = -1;
    uint16_t wheel_items[2][3][8] = {};
    int wheel_page[2] = {};
    int wheel_mode=0;
    uint64_t wheel_tap=0;
    bool wheel_cat = false;
    float wheel_x = 0, wheel_y = 0;
    uint16_t cat_shortcut = 0;
    int item_win = 0;
    uint64_t item_anim_ns = 0;
    Finger f[10];
    bool stick_on;
    float bx, by, kx, ky;    // the stick's base and knob, pixels
    float aim_slide_speed = 0;
    uint64_t aim_slide_poll = 0, aim_slide_last = 0, bow_exit_deadline = 0;
    bool bow_exit_requested = false;
    float cam_dx, cam_dy;    // pixels dragged since the last touch_input
    int bow_drag_finger = -1;
    uint32_t bow_drag_hunter;
    int bow_drag_type;
    float bow_drag_x, bow_drag_y;
    bool bow_drag_moved;
    uint64_t previous583=0;
    uint64_t quick_rearm_mask;
    uint32_t quick_rearm_update;
    uint64_t held;           // buttons held by fingers
    uint64_t last_ns;        // the last touch
    uint64_t cam_ns;         // the last camera drag
    int art_rx, art_ry;      // axes the Hunter Art pulses added this call (not manual camera input)
    uint64_t tap_ns;         // the last short tap on the camera's part (a second one soon after centres it)
    uint64_t step_ns;        // when a drag may move a menu's cursor again
    float tap_x, tap_y;
    uint64_t radial_run_pause;
    Pulse pulse[128];
    Pulse ammo_pulse;        // one touch-owned ammo press; sliding never fills the generic pulse queue
    bool ammo_arrow_source, item_arrow_source;  // retain pending ownership after the finger lifts
    bool run;                // the thumb is past the stick's rim: request running
    bool run_rest;           // low stamina: wait for full recovery, even after stick release
    uint64_t run_idle;
    float fx, fy;            // the stick's thumb where it is (the knob stops at the rim)
    bool lock;               // the hunt camera follows the selected monster
    uint64_t hunt_ns;
    uint64_t item_flash, art_flash;
    int item_dir, art_row;
    uint64_t arcStart543; int arcDir543;
    int drawn;               // weapon_drawn, at the last touch_input
    uint64_t ammo_ready, ammo_hold;  // the next press of the ammo may start then; L held for it until then
    uint64_t bar_since;      // when touch began holding L, including a long item-bar press
    float w, h;              // the screen, pixels
    Layout layout, saved;
    Layout editor_draft[TOUCH_WEAPON_LAYOUTS + 1];
    bool editor_draft_used[TOUCH_WEAPON_LAYOUTS + 1] = {};
    Layout editor_session_draft_backup[TOUCH_WEAPON_LAYOUTS + 1];
    bool editor_session_used_backup[TOUCH_WEAPON_LAYOUTS + 1] = {};
    Layout editor_session_active_backup;
    int editor_session_profile_backup = -1;
    Config editor_session_combo_backup;
    bool editor_session_backup_valid = false;
    bool editor_session_file_touched[TOUCH_WEAPON_LAYOUTS + 1] = {};
    bool editor_session_file_existed[TOUCH_WEAPON_LAYOUTS + 1] = {};
    int layout_profile;
    int editor_profile = -1;
    unsigned readyArts553;
    bool gestureDrawn760;
    int detected_weapon;
    bool save_failed;
    bool loaded, touched, auto_wait, typing, simple_r_held, simple_previous_hold;
    int simple_active_mode = -1;
    uint64_t simple_last_tap_ns;
    bool menu;  // the menu layout is shown (game_menu, at the last touch_input)  // (auto_wait: a desktop's Auto, waiting for the first finger)
    bool in_quest;
    RepeatA656 rapidA656;
    bool edit, edit_request;  // the layout editor
    bool show_screen_buttons = false;
    bool grid_open = false;
    bool weapon_menu_open = false;
    bool screen_was_off[TB_COUNT] = {};
    char screen_error[192] = {};
    int sel;
    bool pinch;
    float pinch_d0, pinch_s0;
};
int control_profile(const State &s) { return s.layout_profile; }
int display_ranged(const State &) { return 0; }
std::mutex g_lock;
State g_s;
Config editor_combo_draft;
bool editor_combo_draft_active;
void copy_touch_combo_fields(Config &to, const Config &from) {
    memcpy(to.gesture556,from.gesture556,sizeof to.gesture556);
    to.edge_swipe = from.edge_swipe;
    to.edge_button = from.edge_button;
    to.edge_width = from.edge_width;
    to.left_edge_swipe = from.left_edge_swipe;
    to.left_edge_button = from.left_edge_button;
    to.left_edge_width = from.left_edge_width;
    memcpy(to.touch_weapon_combo, from.touch_weapon_combo, sizeof to.touch_weapon_combo);
    memcpy(to.touch_weapon_combo_pad, from.touch_weapon_combo_pad, sizeof to.touch_weapon_combo_pad);
    memcpy(to.touch_combo_name, from.touch_combo_name, sizeof to.touch_combo_name);
}
bool touch_combo_fields_equal(const Config &a, const Config &b) {
    return !memcmp(a.gesture556,b.gesture556,sizeof a.gesture556) && a.left_edge_width == b.left_edge_width && a.left_edge_swipe == b.left_edge_swipe && a.left_edge_button == b.left_edge_button &&
           a.edge_width == b.edge_width && a.edge_swipe == b.edge_swipe && a.edge_button == b.edge_button &&
           !memcmp(a.touch_weapon_combo, b.touch_weapon_combo, sizeof a.touch_weapon_combo) &&
           !memcmp(a.touch_weapon_combo_pad, b.touch_weapon_combo_pad, sizeof a.touch_weapon_combo_pad) &&
           !memcmp(a.touch_combo_name, b.touch_combo_name, sizeof a.touch_combo_name);
}
uint64_t g_layout_generation;
void active_layout_path(const State &s, char *path, size_t size) {
    if (s.layout_profile >= 0 && s.layout_profile < TOUCH_WEAPON_LAYOUTS)
        layout_path(s.layout_profile, path, size);
    else
        SDL_strlcpy(path, COMMON_PATH, size);
}
extern "C" bool touch_arts_visible554(void) { return touch_show_setting(TB_ARTS_PANEL)!=0; }
bool art_touch_enabled(const State &s, const Zones &z) {
    if (!touch_arts_visible554()) return false;
    if (s.detected_weapon==15 && hud_has_bar(config_live_touch_hud())) return false;
    return s.in_quest && presence_in_quest() && !s.menu && !s.typing && !s.edit && !overlay_menu_open() &&
           z.n[TZ_ARTS] && !stale(z, TZ_ARTS);
}
std::atomic<bool> g_visible;
#include "pause.h"
static std::atomic<unsigned> volumeEvent614[2];
static std::atomic<bool> volumeReady614;
#ifdef __ANDROID__
extern "C" JNIEXPORT jboolean JNICALL Java_com_mhgu_xth_GameActivity_nativeVolumeEnabled616(JNIEnv*,jclass,jint i){
    if((unsigned)i>1)return JNI_FALSE;
    int action=config_volume614(i);
    return swipe_allowed569(-1,action) && action!=SW_OFF556 ? JNI_TRUE:JNI_FALSE;
}
extern "C" JNIEXPORT jboolean JNICALL Java_com_mhgu_xth_GameActivity_nativeVolume614(JNIEnv*,jclass,jint i,jboolean down){
    if((unsigned)i>1)return JNI_FALSE;
    if(!down){volumeEvent614[i].fetch_and(~1u);return JNI_TRUE;}
    int action=config_volume614(i);
    if(!swipe_allowed569(-1,action) || action==SW_OFF556)return JNI_FALSE;
    // Mapping owns the physical key even while menus suspend gameplay input.
    if(swipe_key(action)==SW_PAUSE664 && pause_resume())return JNI_TRUE;
    if(volumeReady614.load())volumeEvent614[i].store((unsigned(action)<<2)|3u);
    return JNI_TRUE;
}
#endif

static std::atomic<bool> padHud588{false};
static bool keepHud588(bool connected,int mode,bool visible,bool active,bool menu){
    return connected && (mode==TOUCH_AUTO || mode==TOUCH_OFF) && !visible && active && !menu;
}
void cancel_art_input(State &s) {
    for (Finger &f : s.f) if (f.kind == F_ARTS) f.kind = F_MENU, f.part = 0;
    for (Pulse &p : s.pulse) if (p.art) {
        // Radial arts use native slots even when their HUD rows are hidden.
        if(p.radial && s.in_quest && presence_in_quest() && !s.menu && !s.typing &&
           !s.edit && !s.wheel_open && !overlay_menu_open() && g_visible) continue;
        p = {};
    }
    s.art_flash = 0;
}
bool art_touch_begin(State &s, Finger &f, const Zones &z, float x, float y) {
    if (!art_touch_enabled(s, z) || !zone_rect(z, TZ_ARTS, s.w, s.h).in(x, y)) return false;
    float rows[3][2], best = 1e30f;
    int slots[3], nr = arts_rows(z, s.w, s.h, rows, slots), row = -1;
    for (int i = 0; i < nr; i++) {
        float d = y < rows[i][0] ? rows[i][0] - y : y > rows[i][1] ? y - rows[i][1] : 0;
        if (d < best) best = d, row = i;
    }
    if (row < 0) return false;
    f.kind = F_ARTS, f.ctl = row, f.part = slots[row];
    return true;
}
std::atomic<bool> g_lock_follow;  // (touch_lock_buttons -> the hunt camera: follow the monster now)
std::atomic<bool> g_lock_shots;   // (the lock-on is on, in a hunt: hle/mousecam.c turns a bow's or a gun's shots)
// a click on the phone's vibrator, asked for under g_lock and made once it is released (a JNI / binder call: the
// game thread's touch_draw waits on that lock); the SDL main thread's alone
static bool hud_touch_active(const State &s) {
    return s.in_quest && !s.typing && !s.edit && !s.menu && !overlay_menu_open() &&
           (hud_has_bar(config_live_touch_hud()) || hud_has_wheel(config_live_touch_hud()));
}
static uint64_t gesture_key(int kind,int part) {
    return (1ULL<<62) | (uint64_t(uint32_t(kind))<<32) | uint32_t(part);
}
static uint64_t control_key(int ctl,int part) {
    return (1ULL<<63) | (uint64_t(uint32_t(ctl))<<32) | uint32_t(part);
}
// Keep pending feedback local to the SDL event/update, including early returns.
struct TapAfterUnlock;
static thread_local TapAfterUnlock *pending_taps;
struct TapAfterUnlock {
    TapAfterUnlock *previous = pending_taps;
    uint64_t keys[32];
    unsigned count = 0;
    int strong=0;
    bool soft=false;
    TapAfterUnlock() { pending_taps = this; }
    ~TapAfterUnlock() {
        pending_taps = previous;
        if(!strong)for (unsigned i=0;i<count;++i) haptics_tap(keys[i]);
        haptics_swipe561(soft,strong);
    }
};
void tap_due(uint64_t key) {
    auto q=pending_taps;
    if (q && q->count < 32) q->keys[q->count++]=key;
}

static void rangeFeedback() {
    if (pending_taps) pending_taps->strong=HAPTIC_RANGE;
}
static void arcFeedback680() {
    if (pending_taps) pending_taps->strong=HAPTIC_ARC;
}
static bool face561(const Finger &f){
    return f.kind==F_BUTTON && !f.done && (f.radial || f.ctl==C_DODGE);
}
static bool long561(const Finger &f,uint64_t now){
    uint64_t down=f.adaptive_down_ns?f.adaptive_down_ns:f.t0;
    return now>down && now-down>400*MS;
}
// Snapshot all fingers while locked, then run the motor after unlock.
struct Feedback561{
    State &s;TapAfterUnlock &out;
    ~Feedback561(){
        if(s.edit || s.typing || s.menu || s.wheel_open || !g_visible || overlay_menu_open() ||
           config_live_touch_button_camera()!=TOUCH_DRAG_RADIUS)return;
        uint64_t now=SDL_GetTicksNS();
        for(const auto &f:s.f)if(face561(f) && f.radial_stage!=2 && (f.radial_stage==1 || long561(f,now))){
            out.soft=true;break;
        }
    }
};
std::atomic<bool> g_gear_only;  // (the controls hidden: only the settings button shows, and answers)
const uint64_t LOCK_AFTER_DRAG = 400 * MS, MIN_PRESS = 70 * MS;
constexpr uint64_t COMBO_STEP = 30 * MS;
void recompute_held(State &s);
void reset_bow_drag(State &s, bool resume = false);
bool item_gesture(const Finger &f) {
    return f.kind == F_AMMO_GESTURE || f.kind == F_ITEM || (f.kind == F_BUTTON && is_ammo(f.ctl));
}
bool bar_held(const State &s) {
    for (const Finger &f : s.f) if (item_gesture(f) && !f.done && f.bar_open) return true;
    return false;
}
void open_bar(State &s, Finger &f, uint64_t now) {
    if (!bar_held(s) && now >= s.ammo_hold) s.bar_since = now;
    f.bar_open = true;
}
void cancel_item_gestures(State &s) {
    itembar_touch_cancel();
    for (Finger &f : s.f) if (item_gesture(f)) f = {};
    s.ammo_pulse = {};
    s.bar_since = s.ammo_ready = s.ammo_hold = 0;
    s.ammo_arrow_source = s.item_arrow_source = false;
    recompute_held(s);
}

void clear_layout_input(State &s) {
    s.releasedYHunter769=0;
    s.rapidA656={};
    for (auto &out : s.outputs) out = GestureOutput{};
    s.toggleR566=s.toggleZL570=false;
    s.pending569=s.arcNext569=0;
    s.shortcut_binding = false;
    s.wheel_open = false;
    s.wheel_binding = -1;
    menuptr_mix_cancel();
    reset_bow_drag(s);
    itembar_touch_cancel();
    s.held = 0, s.stick_on = false, s.run = false;
    s.cam_dx = s.cam_dy = 0;
    s.tap_ns = s.step_ns = 0;
    s.ammo_ready = s.ammo_hold = s.bar_since = 0;
    s.ammo_pulse = {};
    s.ammo_arrow_source = s.item_arrow_source = false;
    for (Finger &f : s.f) f = {};
    for (Pulse &p : s.pulse) p = {};
}

// Launcher entrance positions are global, separate from weapon layout geometry.
static constexpr const char *icon_positions = "touch_icon_docks699.txt";

static bool read_icon_positions(const char *path, Layout &layout) {
    FILE *file = fopen(path, "r");
    if (!file) return false;
    dock597::Dock pad, gear;
    float x, y;
    int fields = fscanf(file, "%d %f %d %f %f %f", &pad.edge, &pad.along, &gear.edge, &gear.along, &x, &y);
    fclose(file);
    if (fields != 6 || !std::isfinite(x) || !std::isfinite(y) || fabsf(x)>2 || fabsf(y)>2 ||
        pad.edge<1 || pad.edge>4 || gear.edge<0 || gear.edge>4 ||
        !std::isfinite(pad.along) || !std::isfinite(gear.along) ||
        pad.along<0 || pad.along>1 || gear.along<0 || gear.along>1) return false;
    layout.padDock = pad;
    layout.gearDock = gear;
    layout.x[C_SETTINGS] = x;
    layout.y[C_SETTINGS] = y;
    return true;
}

static bool save_icon_docks655(const Layout &l) {
    const char *tmp = "touch_icon_docks699.tmp";
    const char *path = icon_positions;
    FILE *f=fopen(tmp,"w");if(!f)return false;
    int n=fprintf(f,"%d %.9g %d %.9g %.9g %.9g\n",l.padDock.edge,l.padDock.along,l.gearDock.edge,l.gearDock.along,l.x[C_SETTINGS],l.y[C_SETTINGS]);
    bool ok=fclose(f)==0 && n>0;
    if (ok) ok = layout_fs_rename(tmp, path);
    if(!ok)remove(tmp);
    return ok;
}
static void load_icon_docks655(Layout &layout) {
    if (read_icon_positions(icon_positions, layout)) return;
    // Both legacy profiles could contain factory defaults. Prefer a moved
    // icon over a default, and the newer file when both have moved it.
    const char *older = "touch_icon_docks655.txt";
    const char *newer = "touch_icon_docks_hbg657.txt";
    struct stat common{}, heavy{};
    if (stat(older,&common)==0 && stat(newer,&heavy)==0 && common.st_mtime>heavy.st_mtime)
        std::swap(older,newer);
    bool first = read_icon_positions(older,layout);
    auto pad = layout.padDock;
    auto gear = layout.gearDock;
    float gx = layout.x[C_SETTINGS], gy = layout.y[C_SETTINGS];
    if (read_icon_positions(newer,layout)) {
        if (first && layout.padDock.edge==dock597::Top && layout.padDock.along==.5f)
            layout.padDock = pad;
        if (first && !layout.gearDock.edge && gear.edge) {
            layout.gearDock = gear;
            layout.x[C_SETTINGS] = gx;
            layout.y[C_SETTINGS] = gy;
        }
    } else if (!first) return;
    if (!save_icon_docks655(layout)) fprintf(stderr,"[touch] icon position migration failed\n");
}
void install_layout(State &s, const Layout &layout, int profile) {
    ++g_layout_generation;
    clear_layout_input(s);
    s.layout = layout;
    load_icon_docks655(s.layout);
    if(!s.layout.swipe.present)s.layout.swipe.capture(config_editable());
    if(s.edit && editor_combo_draft_active)s.layout.swipe.apply(editor_combo_draft);
    const Swipe560 &sw=s.layout.swipe;
    config_set_swipe560(sw.action,sw.right?sw.button:SW_OFF556,sw.width,sw.left?sw.leftButton:SW_OFF556,sw.leftWidth);
    s.layout_profile = profile;
    s.saved = s.layout;
    s.save_failed = false;
    config_set_touch_profile(profile);
    config_set_touch_preset_behavior(profile, s.layout.combo_window, s.layout.touch_floating,
                                     s.layout.touch_combo_simultaneous, s.layout.touch_auto_r,
                                     s.layout.touch_button_camera, s.layout.lock_on,
                                     s.layout.persistent_lock_on, s.layout.touch_camera);
    config_set_scope_speeds(s.layout.scope_speed_x, s.layout.scope_speed_y);
    config_preset612(s.layout.point612,s.layout.gyro612,s.layout.gain612,s.layout.reverse613,s.layout.reverseY614,s.layout.vol614[0],s.layout.vol614[1]);
    publish_zones(s.layout);
    for (int i = 0; i < TB_COUNT; ++i) g_layout_touch_show[i].store(s.layout.touch_show[i], std::memory_order_relaxed);
    g_layout_touch_show_ready.store(true, std::memory_order_release);
    g_style = s.layout.style;
    g_ranged = 0;
}

void resolve_layout_visibility_defaults(Layout &layout) {
    const Config defaults = config_defaults();
    for (int i = 0; i < TB_COUNT; ++i)
        if (layout.touch_show[i] < 0) layout.touch_show[i] = defaults.touch_show[i];
}

void install_common_layout(State &s, const Layout &layout) {
    Layout common = layout;
    resolve_layout_visibility_defaults(common);
    common.style = STYLE_SEPARATE;
    common.weapon_profile = -1;
    install_layout(s, common, UNIVERSAL_LAYOUT);
}

static const struct { int profile, action[14]; } presets568[] = {
    {0, {17, 22, 23, 24, 27, 22, 23, 24, 0, 0, 17, 0, 16, 16}}, // 大剑
    {1, {17, 22, 23, 24, 18, 22, 23, 24, 19, 20, 32, 16, 16, 16}}, // 片手剑
    {2, {4, 22, 23, 24, 27, 22, 23, 24, 34, 34, 17, 0, 16, 16}}, // 大锤
    {3, {11, 22, 23, 24, 18, 22, 23, 24, 19, 20, 31, 34, 16, 16}}, // 长枪
    {6, {45, 22, 23, 24, 18, 22, 23, 24, 0, 0, 44, 35, 16, 16}}, // 太刀
    {7, {17, 22, 23, 24, 18, 22, 23, 24, 0, 0, 17, 0, 16, 16}}, // 斩击斧
    {8, {17, 22, 23, 24, 18, 22, 23, 24, 0, 0, 17, 0, 16, 16}}, // 铳枪
    {10, {11, 22, 23, 24, 18, 22, 23, 24, 17, 0, 16, 16, 16, 16}}, // 双剑
    {12, {21, 22, 23, 24, 18, 22, 23, 24, 42, 41, 16, 16, 16, 16}}, // 虫棍
    {13, {17, 22, 20, 22, 18, 22, 16, 16, 0, 19, 33, 16, 16, 16}}, // 盾斧
};

#include "weapon_defaults766.inc"
static Layout factory568(int profile) {
    if (const char *payload = weaponDefault766(profile)) {
        Layout layout;
        if (load_layout_file(&layout, nullptr, nullptr, nullptr, profile, payload)) return layout;
        fprintf(stderr, "[touch] built-in weapon layout rejected profile=%d\n", profile);
    }
    Layout l = defaults(COMMON_BASE);
    l.weapon_profile = profile;
    l.inherit_common_geometry = 0;
    l.swipe.capture(config_defaults());
    for (const auto &preset : presets568)
        if (preset.profile == profile) memcpy(l.swipe.action, preset.action, sizeof preset.action);
    return l;
}

static int equipped568(int weapon, int fallback) {
    const int p = touch_profile_for_weapon(weapon);
    if (p >= 0 && p < TOUCH_WEAPON_LAYOUTS) return p;
    return fallback >= 0 && fallback < TOUCH_WEAPON_LAYOUTS ? fallback : 0;
}

void install_weapon_layout(State &s, int profile) {
    char path[96];
    layout_path(profile, path, sizeof path);
    Layout layout;
    bool has_saved_layout = load_layout_file(&layout, path, nullptr, nullptr, profile);
    if (!has_saved_layout) {
        char old_path[48];
        legacy_layout_path(profile, old_path, sizeof old_path);
        has_saved_layout = load_layout_file(&layout, old_path, nullptr, nullptr, profile);
    }
    if (!has_saved_layout) layout = factory568(profile);
    if (has_saved_layout && layout.inherit_common_geometry < 0) {
        Layout common;load_common_layout(&common);
        const Layout factory=defaults(profile);
        layout.inherit_common_geometry = same_layout_geometry(layout,common) || same_layout_geometry(layout,factory);
    }
    if (layout.inherit_common_geometry == 1) {
        Layout common; load_common_layout(&common);
        if (s.edit && s.editor_draft_used[TOUCH_WEAPON_LAYOUTS]) common=s.editor_draft[TOUCH_WEAPON_LAYOUTS];
        copy_layout_geometry(layout,common);
    }
    resolve_layout_visibility_defaults(layout);
    // Ranged weapon profiles use the same separate X/A attack controls as
    // melee. Keep that style when loading older files saved with a pill style.
    layout.style = STYLE_SEPARATE;
    layout.weapon_profile = profile;
    fprintf(stderr, "[touch] weapon layout loaded profile=%d path=%s seam=%d found=%d\n",
            profile, path, (int)layout.attack_seam, (int)has_saved_layout);
    install_layout(s, layout, profile);
}

const int EDITOR_WEAPON_IDS[15] = {0, 7, 1, 11, 2, 12, 3, 9, 8, 14, 13, 10, 6, 4, 15};
const char *const EDITOR_WEAPON_NAMES[15] = {
    "大剑", "太刀", "片手剑", "双剑", "大锤", "狩猎笛", "长枪", "铳枪", "斩击斧", "盾斧", "操虫棍", "弓", "轻弩", "重弩", "猎猫"};
const char *editor_weapon_name(int profile) {
    if (profile < 0 || profile >= TOUCH_WEAPON_LAYOUTS) return EDITOR_WEAPON_NAMES[0];
    const int weapon = PROFILE_WEAPON[profile];
    for (int i = 0; i < 15; ++i) if (EDITOR_WEAPON_IDS[i] == weapon) return EDITOR_WEAPON_NAMES[i];
    return "村镇";
}

int editor_draft_slot(int profile) {
    return profile >= 0 && profile < TOUCH_WEAPON_LAYOUTS ? profile : TOUCH_WEAPON_LAYOUTS;
}
void layout_transaction_paths(int slot, char *path, size_t size, char *pending, size_t pending_size,
                              char *backup, size_t backup_size) {
    if (slot == TOUCH_WEAPON_LAYOUTS) SDL_strlcpy(path, COMMON_PATH, size);
    else layout_path(slot, path, size);
    SDL_snprintf(pending, pending_size, "%s.pending", path);
    SDL_snprintf(backup, backup_size, "%s.backup", path);
}
bool editor_stage_profile(State &s, int slot, const Layout &layout, const Config &combos) {
    char path[96], pending[112], backup[112];
    layout_transaction_paths(slot, path, sizeof path, pending, sizeof pending, backup, sizeof backup);
    if (!s.editor_session_file_touched[slot]) {
        const bool existed = layout_file_exists(path);
        layout_fs_remove(backup);
        if (existed) {
            if (!layout_fs_copy(path, backup)) return false;
        } else {
            Layout original;
            if (s.editor_session_used_backup[slot]) original = s.editor_session_draft_backup[slot];
            else if (slot == editor_draft_slot(s.editor_session_profile_backup)) original = s.editor_session_active_backup;
            else if (slot == TOUCH_WEAPON_LAYOUTS) load_common_layout(&original);
            else {
                char legacy[48];
                legacy_layout_path(slot, legacy, sizeof legacy);
                if (!load_layout_file(&original, legacy, nullptr, nullptr, slot)) {
                    load_common_layout(&original);
                    original.weapon_profile = slot;
                    original.style = STYLE_SEPARATE;
                }
            }
            if (!save_layout_file(original, backup, nullptr, &s.editor_session_combo_backup)) return false;
        }
        s.editor_session_file_existed[slot] = existed;
        s.editor_session_file_touched[slot] = true;
    }
    return save_layout_file(layout, pending, nullptr, &combos);
}
void editor_discard_staged_profiles(State &s) {
    for (int slot = 0; slot <= TOUCH_WEAPON_LAYOUTS; ++slot) {
        if (!s.editor_session_file_touched[slot]) continue;
        char path[96], pending[112], backup[112];
        layout_transaction_paths(slot, path, sizeof path, pending, sizeof pending, backup, sizeof backup);
        if (s.editor_session_file_existed[slot] && layout_file_exists(backup)) {
            if (layout_file_exists(path)) layout_fs_remove(path);
            layout_fs_rename(backup, path);
        } else {
            // No committed preset existed when this editing session began.
            if (layout_file_exists(path)) layout_fs_remove(path);
            layout_fs_remove(backup);
        }
        layout_fs_remove(pending);
        s.editor_session_file_touched[slot] = false;
        s.editor_session_file_existed[slot] = false;
    }
}
bool editor_store_visibility_draft(State &s);

void editor_stash_layout(State &s) {
    const int slot = editor_draft_slot(s.layout_profile);
    if (s.layout_profile >= 0 && s.layout.inherit_common_geometry == 1 &&
        !same_layout_geometry(s.layout,s.saved)) s.layout.inherit_common_geometry=false;
    if(s.edit && editor_combo_draft_active)s.layout.swipe.capture(editor_combo_draft);
    s.editor_draft[slot] = s.layout;
    s.editor_draft_used[slot] = true;
    if (s.edit) {
        Config combos = editor_combo_draft_active ? editor_combo_draft : config_editable();
        if (!editor_stage_profile(s, slot, s.layout, combos))
            fprintf(stderr, "[touch] could not stage weapon layout profile %d\n", slot);
    }
}

void editor_select_profile(State &s, int profile) {
    if(editor_combo_draft_active)s.layout.swipe.capture(editor_combo_draft);
    const int current_slot = editor_draft_slot(s.layout_profile);
    if (memcmp(&s.layout, &s.saved, sizeof s.layout) != 0 || s.editor_draft_used[current_slot])
        editor_stash_layout(s);
    if (editor_show_draft_active) editor_store_visibility_draft(s);
    if (profile < 0 || profile >= TOUCH_WEAPON_LAYOUTS) {
        profile = -1;
        if (s.editor_draft_used[TOUCH_WEAPON_LAYOUTS])
            install_common_layout(s, s.editor_draft[TOUCH_WEAPON_LAYOUTS]);
        else {
            Layout common;
            load_common_layout(&common);
            install_common_layout(s, common);
        }
    } else if (s.editor_draft_used[profile]) {
        Layout draft=s.editor_draft[profile];
        if (draft.inherit_common_geometry == 1) {
            Layout common;load_common_layout(&common);
            if (s.editor_draft_used[TOUCH_WEAPON_LAYOUTS]) common=s.editor_draft[TOUCH_WEAPON_LAYOUTS];
            copy_layout_geometry(draft,common);
        }
        install_layout(s, draft, profile);
    } else {
        install_weapon_layout(s, profile);
    }
    s.editor_profile = profile;
    if (editor_combo_draft_active) {
        editor_combo_draft.combo_window = s.layout.combo_window;
        editor_combo_draft.touch_floating = s.layout.touch_floating;
        editor_combo_draft.touch_combo_simultaneous = s.layout.touch_combo_simultaneous;
        editor_combo_draft.touch_auto_r = s.layout.touch_auto_r;
    editor_combo_draft.ranged_three565 = s.layout.ranged_three565;
        editor_combo_draft.touch_button_camera = s.layout.touch_button_camera;
        editor_combo_draft.lock_on = s.layout.lock_on;
        editor_combo_draft.persistent_lock_on = s.layout.persistent_lock_on;
        editor_combo_draft.touch_camera = s.layout.touch_camera;
        editor_combo_draft.scope_speed_x = s.layout.scope_speed_x; editor_combo_draft.scope_speed_y = s.layout.scope_speed_y;
        editor_combo_draft.button_icons = s.layout.button_icons;
    }
    s.saved = s.layout;
    s.sel = -1;
    s.pinch = false;
}

bool editor_save_drafts(State &s) {
    if (editor_show_draft_active) editor_store_visibility_draft(s);
    if(editor_combo_draft_active)s.layout.swipe.capture(editor_combo_draft);
    const int active_slot = editor_draft_slot(s.layout_profile);
    if (memcmp(&s.layout, &s.saved, sizeof s.layout) != 0 || s.editor_draft_used[active_slot])
        editor_stash_layout(s);
    Config combos = config_editable();
    if (editor_combo_draft_active){
        // Gesture choices and labels belong to each layout. Keep legacy global defaults intact.
        memcpy(combos.touch_weapon_combo,editor_combo_draft.touch_weapon_combo,sizeof combos.touch_weapon_combo);
        memcpy(combos.touch_weapon_combo_pad,editor_combo_draft.touch_weapon_combo_pad,sizeof combos.touch_weapon_combo_pad);
    }
    char error[512] = {};
    if (!config_validate(&combos, error, sizeof error)) {
        fprintf(stderr, "[touch] invalid editor subpage settings: %s\n", error);
        return false;
    }
    struct PendingLayout { char path[64], staged[64], backup[64], displaced[64]; bool had_original, displaced_original, committed; int profile; bool seam; } pending[TOUCH_WEAPON_LAYOUTS + 1] = {};
    Config current = config_editable();
    int count = 0;
    for (int slot = 0; slot <= TOUCH_WEAPON_LAYOUTS; ++slot) {
        if (!s.editor_draft_used[slot]) continue;
        Layout layout = s.editor_draft[slot];
        if (slot < TOUCH_WEAPON_LAYOUTS && layout.inherit_common_geometry == 1) {
            Layout common;load_common_layout(&common);
            if (s.editor_draft_used[TOUCH_WEAPON_LAYOUTS]) common=s.editor_draft[TOUCH_WEAPON_LAYOUTS];
            copy_layout_geometry(layout,common);
        }
        PendingLayout &file = pending[count];
        file.profile = slot;
        file.seam = layout.attack_seam;
        if (slot == TOUCH_WEAPON_LAYOUTS) SDL_strlcpy(file.path, COMMON_PATH, sizeof file.path);
        else layout_path(slot, file.path, sizeof file.path);
        SDL_snprintf(file.staged, sizeof file.staged, "%s.txn-new", file.path);
        SDL_snprintf(file.backup, sizeof file.backup, "%s.txn-old", file.path);
        SDL_snprintf(file.displaced, sizeof file.displaced, "%s.txn-live", file.path);
        layout_fs_remove(file.staged);
        layout_fs_remove(file.backup);
        layout_fs_remove(file.displaced);
        if (!save_layout_file(layout, file.staged, nullptr, &combos)) goto stage_failed;
        fprintf(stderr, "[touch] editor transaction staged profile=%d seam=%d path=%s\n",
                slot, (int)layout.attack_seam, file.staged);
        file.had_original = s.editor_session_file_existed[slot] || layout_file_exists(file.path);
        if (file.had_original && !layout_file_exists(file.backup) && !layout_fs_copy(file.path, file.backup)) goto stage_failed;
        ++count;
    }
    if (editor_combo_draft_active && !touch_combo_fields_equal(current, combos)) {
        copy_touch_combo_fields(current, combos);
    }
    for (int i = 0; i < count; ++i) {
        PendingLayout &file = pending[i];
        if (file.had_original) {
            if (!layout_fs_rename(file.path, file.displaced)) goto commit_failed;
            file.displaced_original = true;
        }
        if (!layout_fs_rename(file.staged, file.path)) {
            if (file.displaced_original && layout_fs_rename(file.displaced, file.path)) file.displaced_original = false;
            goto commit_failed;
        }
        file.committed = true;
        fprintf(stderr, "[touch] editor transaction committed profile=%d seam=%d path=%s\n",
                file.profile, (int)file.seam, file.path);
    }
    if (editor_combo_draft_active && !touch_combo_fields_equal(config_editable(), combos)) {
        if (!config_save(&current, error, sizeof error)) {
            fprintf(stderr, "[touch] could not save editor subpage settings: %s\n", error);
            goto commit_failed;
        }
    }
    if (!save_icon_docks655(s.layout)) goto commit_failed;
    for (int i = 0; i < count; ++i) {
        layout_fs_remove(pending[i].backup);
        layout_fs_remove(pending[i].displaced);
        layout_fs_remove(pending[i].staged);
    }
    for (int slot = 0; slot <= TOUCH_WEAPON_LAYOUTS; ++slot)
        if (s.editor_session_file_touched[slot]) {
            char path[96], pending_path[112], backup_path[112];
            layout_transaction_paths(slot, path, sizeof path, pending_path, sizeof pending_path,
                                     backup_path, sizeof backup_path);
            layout_fs_remove(pending_path);
            layout_fs_remove(backup_path);
            s.editor_session_file_touched[slot] = false;
            s.editor_session_file_existed[slot] = false;
        }
    return true;

stage_failed:
    for (int i = 0; i <= count && i < TOUCH_WEAPON_LAYOUTS + 1; ++i) {
        layout_fs_remove(pending[i].staged);
        if (pending[i].had_original && layout_file_exists(pending[i].backup)) layout_fs_remove(pending[i].backup);
    }
    return false;

commit_failed:
    for (int i = count - 1; i >= 0; --i) {
        PendingLayout &file = pending[i];
        if (file.committed) {
            layout_fs_remove(file.path);
            if (file.displaced_original && layout_fs_rename(file.displaced, file.path)) file.displaced_original = false;
            else if (file.had_original && layout_file_exists(file.backup)) layout_fs_copy(file.backup, file.path);
        } else if (file.had_original && layout_file_exists(file.backup)) {
            // The original was moved aside immediately before a failed staged rename.
            if (file.displaced_original && layout_fs_rename(file.displaced, file.path)) file.displaced_original = false;
            else if (!layout_file_exists(file.path)) layout_fs_copy(file.backup, file.path);
        }
        layout_fs_remove(file.staged);
        layout_fs_remove(file.displaced);
        layout_fs_remove(file.backup);
    }
    return false;
}

bool editor_store_visibility_draft(State &s) {
    if (!editor_show_draft_active) return true;
    editor_stash_layout(s);
    editor_show_draft_active = false;
    return true;
}

bool save_active_layout(State &s) {
    char path[96];
    active_layout_path(s, path, sizeof path);
    Config combos = config_editable();
    return save_layout_file(s.layout, path, nullptr, &combos);
}

void ensure_loaded(State &s) {
    if (s.loaded) return;
    s.loaded = true, s.sel = -1;
    s.in_quest = presence_in_quest();
    s.detected_weapon = -1;
    if (FILE *file = fopen("touch_shortcut.txt", "r")) {
        unsigned item;
        if (fscanf(file, "%u", &item) == 1 && item > 0 && item <= UINT16_MAX)
            s.shortcut_item = static_cast<uint16_t>(item);
        fclose(file);
    }
    if (FILE *file = fopen("touch_wheel.txt", "r")) {
        unsigned action[8];
        bool valid=true;
        for(unsigned &id:action) if(fscanf(file,"%u",&id)!=1||id>UINT16_MAX) valid=false;
        if(valid)for(int i=0;i<8;i++)s.wheel_items[0][0][i]=static_cast<uint16_t>(action[i]);
        fclose(file);
    }
    if (FILE *file = fopen("touch_wheel_presets.txt", "r")) {
        uint16_t items[2][3][8] = {};
        int page[2];
        bool valid = fscanf(file,"%d%d",&page[0],&page[1])==2 &&
                     page[0]>=0 && page[0]<3 && page[1]>=0 && page[1]<3;
        for (auto &mode : items) for (auto &preset : mode) for (auto &item : preset) {
            unsigned id;
            if (fscanf(file,"%u",&id)!=1 || id>UINT16_MAX) valid=false;
            else item=static_cast<uint16_t>(id);
        }
        if (valid) {
            memcpy(s.wheel_items,items,sizeof items);
            memcpy(s.wheel_page,page,sizeof page);
        }
        fclose(file);
    }
    if (FILE *file = fopen("touch_cat_shortcut.txt", "r")) {
        unsigned id;
        if (fscanf(file,"%u",&id)==1 && id<=56) s.cat_shortcut=static_cast<uint16_t>(id);
        fclose(file);
    }
    install_weapon_layout(s, 0);
}

#include "swipe_buffer583.h"
void pulse(State &s, uint64_t buttons, uint64_t ns, uint64_t after = 0, bool dpad = false, bool art = false, bool radial = false, bool arc569 = false, bool swipe=false, int slot=-1, uint64_t held=0, bool pre=false) {
    uint64_t now = SDL_GetTicksNS();
    for (Pulse &p : s.pulse)
        if (p.until <= now) { p = {buttons, now + after, now + after + ns, dpad, art, radial,0,0,arc569};
            if(swipe && s.in_quest)arm583(p,slot,held,pre);
            return; }
}
// A step of the ammo or the coating: L held, X the next one, B the one before, and L let go confirms it (the game's own).
// The game takes L only after a while: X 220 ms after it reloaded or did nothing, 310 ms after it changed the ammo (a
// Motorola g06). More steps while L is held need no wait
bool ammo_step(State &s, int dir, bool from_arrow = false) {
    uint64_t now = SDL_GetTicksNS();
    uint64_t buttons = dir > 0 ? B(BTN_X) : B(BTN_B);
    if (s.ammo_pulse.until > now) {
        if (now >= s.ammo_pulse.from) return false;
        s.ammo_pulse.buttons = buttons;  // a reversal replaces an unsent step, never queues behind it
        s.ammo_arrow_source = from_arrow;
        return true;
    }
    if (now < s.ammo_ready) return false;
    uint64_t at = std::max(now + 20 * MS, s.bar_since + 380 * MS);
    s.ammo_pulse = {buttons, at, at + 80 * MS, false, false};
    s.ammo_arrow_source = from_arrow;
    s.ammo_ready = at + 170 * MS;
    s.ammo_hold = at + 320 * MS;
    return true;
}
// The item bar's arrows ([Touch] ShowItemArrows): beside the bar, wherever it has been moved to
Geo item_arrow(const Rect &item, int d, float h) {
    float r = .052f * h;
    return {ImVec2(d < 0 ? item.x0 - r * 1.15f : item.x1 + r * 1.15f, (item.y0 + item.y1) * .5f), r};
}

struct BarGeom { float sw, pitch, cx, cy0, fh, fx0, fx1, fy0, fy1; };
static BarGeom item_bar_geom(const Layout &layout,float w, float h) {
    BarGeom g;
    g.sw = h * .092f;
    g.pitch = g.sw * 1.1f;
    g.cx = w * .5f + layout.bar_dx*h;
    g.cy0 = h * (.818f+layout.bar_dy);
    g.fh = g.sw * 1.12f;                 // [#127] shorter frame: tighter overall, icon + name packed inside
    float inset=fminf(w*.49f,g.pitch*2.5f+g.sw*.16f);
    g.cx=std::clamp(g.cx,inset,w-inset);
    g.cy0=std::clamp(g.cy0,0.f,h-g.fh);
    g.fx0 = g.cx - g.pitch * 2.5f - g.sw * .16f;  // [#125] wider end slack so the unclamped end badges stay inside
    g.fx1 = g.cx + g.pitch * 2.5f + g.sw * .16f;
    g.fy0 = g.cy0;
    g.fy1 = g.cy0 + g.fh;
    return g;
}

ImU32 fade(ImU32 col,float a);
static ImVec2 wheel_slot(int i, ImVec2 center, float h) {
    float angle = i * .785398163f - 1.570796327f;
    return {center.x + cosf(angle)*h*.17f, center.y + sinf(angle)*h*.17f};
}
static void save_wheel(const State &s) {
    if (FILE *file=fopen("touch_wheel_presets.txt.tmp","w")) {
        bool ok=fprintf(file,"%d %d\n",s.wheel_page[0],s.wheel_page[1])>0;
        for (const auto &mode:s.wheel_items) for (const auto &preset:mode) for (uint16_t id:preset)
            if (fprintf(file,"%u\n",unsigned(id))<0) ok=false;
        if (fclose(file)!=0) ok=false;
        if (!ok || !commit_layout_file("touch_wheel_presets.txt.tmp","touch_wheel_presets.txt"))
            remove("touch_wheel_presets.txt.tmp");
    }
}
static void bind_wheel(State &s,uint16_t id) {
    s.wheel_items[s.wheel_cat][s.wheel_page[s.wheel_cat]][s.wheel_binding]=id;
    save_wheel(s);
    s.wheel_binding=-1;
    s.wheel_open=false;
}
static int cat_slots(const uint16_t actions[8], int slots[8]) {
    int n=0;
    for (int i=0;i<8;i++) if (actions[i]) slots[n++]=i;
    return n;
}
static int bar_snapshot(const State &s, HudSlot items[HUDBAR_SLOTS], int window[5]) {
    if (s.detected_weapon!=15) {
        return hudbar_snapshot(items, HUDBAR_SLOTS, window);
    }
    uint16_t actions[8], native_window[5];
    int slots[8];
    std::fill(window,window+5,-1);
    if (!hudbar_prowler_window(actions,native_window)) return 0;
    const int count=cat_slots(actions,slots)+1;
    items[0]={0,0,0,0}; // native slot 0 is empty; skills occupy native slots 1..8
    for(int i=1;i<count;i++)
        items[i]={actions[slots[i-1]],0,0,static_cast<uint16_t>(slots[i-1]+1)};
    constexpr int positions[]={2,3,1,4,0};
    bool used[9]={};
    for(int position:positions) for(int i=0;i<count;i++) {
        if(items[i].mgr_slot==native_window[position] && !used[i]) {
            window[position]=i; used[i]=true; break;
        }
    }
    return count;
}
static void wheel_rings(ImDrawList *draw, ImVec2 center, float radius, uint64_t now, ImU32 color, float thickness) {
    constexpr uint64_t interval = 160 * MS;
    const uint64_t phase = now % (1200 * MS);
    for (int ring = 0; ring < 6; ++ring) {
        const uint64_t start = ring * interval;
        if (phase >= start && phase < start + 2 * interval)
            draw->AddCircle(center, radius * (1.f + .14f * ring),
                            fade(color, 1.f - float(phase-start)/(2*interval)), 48, thickness);
    }
}
struct AmmoGeom { Rect row,hit; float half_line; float line_left,line_right,line_y; };
static AmmoGeom ammo_geom(const State &s,const Zones &z) {
    if(hud_has_bar(config_live_touch_hud()) && weapon_ranged(weapon_hunter())==WEAPON_BOWGUN){
        float cx=s.w*(3055.f/3200)+s.h*s.layout.ammo_dx;
        float cy=s.h*(465.f/1440+s.layout.ammo_dy),k=s.layout.ammoScale615;
        Rect row={cx-s.h*.13f*k,cy-s.h*.105f*k,cx+s.h*.13f*k,cy+s.h*.105f*k,true};
        return {row,row,s.h*.035f*k,row.x0,row.x1,cy};
    }
    // Selected-ammo row is above the native item selector. Follow its published canvas position.
    Rect row={s.w*.51f-s.h*.18f,s.h*.741f,s.w*.51f+s.h*.18f,s.h*.781f,true};
    Pic pic=picture(s.w,s.h);float x0=1e30f,x1=-1e30f,y0=1e30f,y1=-1e30f;
    bool found=false;
    if(!stale(z,TZ_ITEM))for(int i=0;i<z.n[TZ_ITEM];i++) {
        if(z.gy[TZ_ITEM][i]<550 || z.gy[TZ_ITEM][i]>=600)continue;
        float x=pic.x0+z.cx[TZ_ITEM][i]*pic.w/1280.f;
        float y=pic.y0+z.cy[TZ_ITEM][i]*pic.h/720.f;
        if(!std::isfinite(x)||!std::isfinite(y)||x<0||x>s.w||y<0||y>s.h)continue;
        x0=std::min(x0,x);x1=std::max(x1,x);y0=std::min(y0,y);y1=std::max(y1,y);found=true;
    }
    if(found) {
        float cx=(x0+x1)*.5f,cy=(y0+y1)*.5f;
        float hw=std::max((x1-x0)*.5f+s.h*.025f,s.h*.18f);
        row={cx-hw,cy-s.h*.021f,cx+hw,cy+s.h*.021f,true};
    }
    return {row,row,(row.y1-row.y0)*.5f,row.x0,row.x1,(row.y0+row.y1)*.5f};
}

#include "ammo_name617.h"
static void draw_ammo617(ImDrawList *dl,ImFont *font,const State &s,float w,float h,float a){
    AmmoSlot617 slots[3]{};hudbar_ammo617(slots);
    AmmoGeom geom=ammo_geom(s,zones());
    float x0=geom.row.x0,x1=geom.row.x1,top=geom.row.y0;
    float cell=(geom.row.y1-top)/3.f;
    const float k=s.layout.ammoScale615;
    const float line=std::max(.8f,h*.00095f*k);
    const float inset=line*3.f;
    // One clipped-corner bronze frame, matching the settings menu plates.
    // Dim the complete shared frame as well as the row content with HUD opacity.
    const int frame_begin=dl->VtxBuffer.Size;
    xth_ui::hunter_frame(dl,ImRect(x0,top,x1,geom.row.y1),line,
                         IM_COL32(26,22,17,207),false,true);
    // Mirror the same square spiral into each inside corner of the ammo plate.
    const float ornament=cell*.28f,margin=std::max(line*4.f,cell*.06f);
    const ImVec2 fret[]={{0,8},{0,0},{8,0},{8,8},{2,8},{2,2},{6,2},{6,6},{4,6},{4,4}};
    for(int corner=0;corner<4;corner++){
        const float sx=(corner&1)?-1.f:1.f,sy=(corner&2)?-1.f:1.f;
        const float ox=(corner&1)?x1-margin:x0+margin;
        const float oy=(corner&2)?geom.row.y1-margin:top+margin;
        ImVec2 points[10];
        for(int i=0;i<10;i++)points[i]={ox+sx*fret[i].x*ornament/8.f,
                                      oy+sy*fret[i].y*ornament/8.f};
        dl->AddPolyline(points,10,IM_COL32(237,199,107,235),ImDrawFlags_None,line*1.1f);
    }
    for(int v=frame_begin;v<dl->VtxBuffer.Size;v++)
        dl->VtxBuffer[v].col=fade(dl->VtxBuffer[v].col,a);
    dl->AddRectFilled({x0+inset,top+cell},{x1-inset,top+cell*2.f},
                      fade(IM_COL32(117,79,43,235),a));
    for(int divider=1;divider<=2;divider++){
        float y=top+cell*divider;
        dl->AddLine({x0+inset,y},{x1-inset,y},fade(IM_COL32(237,199,107,215),a),line);
    }
    for(int i=0;i<3;i++){
        const float rowTop=top+cell*i;
        const ImVec2 rowMin{x0+inset,rowTop+line},rowMax{x1-inset,rowTop+cell-line};
        if(slots[i].internal || slots[i].siege){
            const float middle=(rowMin.x+rowMax.x)*.5f;
            if(slots[i].internal)
                dl->AddRectFilled(rowMin,{slots[i].siege?middle:rowMax.x,rowMax.y},
                                  fade(IM_COL32(28,76,129,242),a));
            if(slots[i].siege)
                dl->AddRectFilled({slots[i].internal?middle:rowMin.x,rowMin.y},rowMax,
                                  fade(IM_COL32(31,102,58,242),a));
        }
        if(slots[i].loaded)
            dl->AddRect(rowMin,rowMax,fade(IM_COL32(255,220,69,255),a),line,0,1.8f*line);
        std::string label=slots[i].id?ammo_name617(hud_name_lookup(slots[i].id),slots[i].count):"—";
        float size=cell*(i==1?.58f:.50f);
        const float available=std::max(1.f,x1-x0-cell*.18f-inset*2.f);
        float width=font->CalcTextSizeA(size,FLT_MAX,0,label.c_str()).x;
        if(width>available)size*=available/width;
        ImVec2 extent=font->CalcTextSizeA(size,FLT_MAX,0,label.c_str());
        ImVec2 at((x0+x1-extent.x)*.5f,top+(i+.5f)*cell-extent.y*.5f);
        dl->AddText(font,size,{at.x+1,at.y+1},fade(IM_COL32(0,0,0,255),a),label.c_str());
        dl->AddText(font,size,at,fade(i==1?IM_COL32(255,240,180,255):IM_COL32(248,236,209,255),a),label.c_str());
    }
}
static bool ammo_enabled(const State &s) {
    return s.in_quest && !s.menu && !s.edit && touch_show_setting(TB_AMMO) &&
           weapon_ranged(weapon_hunter());
}


bool floating_stick_enabled(const State &s) {
    return config_live_touch_floating() && (s.layout.style != STYLE_CLASSIC || s.layout_profile == UNIVERSAL_LAYOUT);
}
int simple_touch_mode(const State &s) {
    const int type = s.detected_weapon;
    const int mode = type == 4 ? 0 : type == 6 ? 1 : type == 10 ? 2 : type == 15 ? 3 : -1;
    if (mode < 0 || !s.in_quest || (mode != 3 && s.drawn != 1) || s.menu || s.edit || overlay_menu_open() ||
        !config_live_simple_touch_enabled(mode)) return -1;
    return mode;
}
void simple_touch_activate(State &s, Finger &f, uint64_t now) {
    const uint64_t interval = (uint64_t)config_live_simple_touch_delay(f.simple_mode) * MS;
    if (s.simple_last_tap_ns && now - s.simple_last_tap_ns <= interval && f.simple_mode != 3) {
        s.simple_r_held = s.simple_previous_hold;
        pulse(s, B(BTN_R), MIN_PRESS);
        s.simple_last_tap_ns = 0;
    } else {
        s.simple_previous_hold = s.simple_r_held;
        s.simple_r_held = !s.simple_r_held;
        s.simple_last_tap_ns = now;
    }
    f.done = true;
    tap_due(B(BTN_R));
}
bool in_stick_zone(const State &s, float x, float y, const Rect &item) {
    Geo g = place(s.layout, C_STICK, s.w, s.h);
    // A second touch on the active stick stays movement-owned, including its protruding knob.
    if (s.stick_on && (hypotf(x - s.bx, y - s.by) < g.r * 1.22f ||
                       hypotf(x - s.kx, y - s.ky) < g.r * KNOB * 1.25f)) return true;
    if (s.layout.style == STYLE_CLASSIC && !floating_stick_enabled(s)) {
        return hypotf(x - g.c.x, y - g.c.y) < g.r * 1.22f;
    }
    if (!hud_has_bar(config_live_touch_hud()) && !s.menu && item.in(x, y)) return false;
    if (floating_stick_enabled(s)) return x < s.w * .45f && y > s.h * .35f;
    return hypotf(x - g.c.x, y - g.c.y) < std::max(1.45f * g.r, .17f * s.h);
}

void stick_to(State &s, float x, float y) {  // (the knob under the thumb, kept inside the rim)
    s.fx = x, s.fy = y;
    float dx = x - s.bx, dy = y - s.by, d = sqrtf(dx * dx + dy * dy);
    float r = DEFS[C_STICK].r * s.layout.scale[C_STICK] * s.h;
    if (d > r) x = s.bx + dx / d * r, y = s.by + dy / d * r;
    s.kx = x, s.ky = y;
}

Finger *finger(State &s, SDL_FingerID id) {
    for (Finger &f : s.f)
        if (f.kind != F_NONE && f.id == id) return &f;
    return nullptr;
}

uint64_t finger_buttons(const Finger &f) {
    return f.ctl == C_ATTACK || f.ctl == C_CORNER ? PILL_BUTTONS[f.part]
         : f.ctl == C_MPILL ? (f.part ? B(BTN_B) : B(BTN_A))
         : is_dpad(f.ctl) ? dpad_buttons(f.part)
         : is_combo(f.ctl) ? f.btn
         : f.ctl == C_LIGHT && f.part ? PILL_BUTTONS[2]
         : f.btn ? f.btn
                 : DEFS[f.ctl].buttons;
}

// Sliding consumes the whole configured chord, independent of click ordering.
uint64_t slide_key_mask(const Finger &f) {
    return is_combo(f.ctl)
        ? config_live_touch_combo(config_live_touch_profile(),f.ctl-C_COMBO)
        : finger_buttons(f);
}
uint64_t slide_target_mask(const State &s, int target, int part) {
    if(target<0 || is_ammo(target)) return 0;
    if(is_combo(target)) return config_live_touch_combo(config_live_touch_profile(),target-C_COMBO);
    Finger next{};next.kind=F_BUTTON;next.ctl=target;next.part=part;
    if(is_ranged(target)) next.btn=ranged_buttons(target,s.drawn,ranged_layout_profile(control_profile(s)));
    return finger_buttons(next);
}
// Host UI controls never participate in deferred game-button gestures.
// Outside radius mode, keep Y held for Valor sheathing.
bool scoped_r_control(const Finger &f) {
    return f.kind == F_BUTTON && (f.ctl == C_R || f.ctl == C_RAIM) &&
           finger_buttons(f) == B(BTN_R) && (weapon_ranged(weapon_hunter()) || weapon_type()==15);
}

static int base_drag_mode() {
    int mode=config_live_touch_button_camera();
    return mode==TOUCH_DRAG_RADIUS ? TOUCH_DRAG_ADAPTIVE : mode;
}
static float outer_radius(const Layout &layout,int ctl,float radius) {
    return radius*layout.range_pct[ctl==C_SHEATHE?2:ctl==C_HEAVY]/100.f;
}
static bool arcHit543(float dx,float dy,float radius,int pct,int deg) {
    const float d=hypotf(dx,dy), outer=radius*pct*.01f;
    // The artwork is a narrow band. Capture the whole sector above the
    // physical X disc, including the space below the faded inner edge.
    return radius>0 && d>radius && d<=outer*1.15f &&
           fabsf(atan2f(dx,-dy))<=deg*.00872664626f;
}
static bool arcAt543(const Layout &l,float w,float h,float x,float y) {
    Geo g=place(l,C_LIGHT,w,h);
    return arcHit543(x-g.c.x,y-g.c.y,g.r,l.arcPct543,l.arcDeg543);
}
static void drawArc543(ImDrawList *dl,const Layout &l,float w,float h,float fraction,int dir,bool editor=false) {
    if(fraction<=0) return;
    Geo g=place(l,C_LIGHT,w,h);
    float half=l.arcDeg543*.00872664626f;
    float start=-1.570796327f-dir*half;
    float end=start+dir*2*half*fraction;
    // Alpha sampled from the center column of the supplied 583px reference.
    constexpr int alpha[]={244,235,214,191,168,146,127,109,93,80,69,60,50,43,33,26,21,16,11,8,7,4,2,1,1,0};
    constexpr int rings=25, segments=64;
    const float outer=g.r*l.arcPct543*.01f;
    const ImVec2 uv=ImGui::GetFontTexUvWhitePixel();
    dl->PrimReserve(rings*segments*6,(rings+1)*(segments+1));
    const unsigned base=dl->_VtxCurrentIdx;
    for(int k=0;k<=segments;k++) {
        float angle=std::min(start,end)+fabsf(end-start)*k/segments;
        float dx=cosf(angle)*outer,dy=sinf(angle)*outer;
        for(int i=0;i<=rings;i++) {
            float ratio=1.f-.435f*i/rings;
            dl->PrimWriteVtx(ImVec2(g.c.x+dx*ratio,g.c.y+dy*ratio),uv,editor?IM_COL32(80,113,206,alpha[i]):IM_COL32(86,224,255,alpha[i]));
            if(k && i) {
                unsigned d=base+k*(rings+1)+i,b=d-1,c=d-rings-1,a=c-1;
                dl->PrimWriteIdx(a); dl->PrimWriteIdx(b); dl->PrimWriteIdx(c);
                dl->PrimWriteIdx(c); dl->PrimWriteIdx(b); dl->PrimWriteIdx(d);
            }
        }
    }
}
static bool arcEnabled543(const State &s) {
    if(config_live_gesture556(8)==SW_OFF556 && config_live_gesture556(9)==SW_OFF556)
        return false;
    return s.in_quest && swipe_drawn601() && !s.menu && !s.edit && !s.typing && !s.wheel_open &&
           g_visible && !overlay_menu_open() && config_live_touch_button_camera()==TOUCH_DRAG_RADIUS &&
           in_mode(C_LIGHT,false,true,ranged_layout_profile(control_profile(s)));
}
static bool boxGrid460(){
    MenuGeom g;
    return menuptr_cols()==10 && menuptr_geometry(&g) &&
           fabsf(g.x-880)<3 && fabsf(g.y-100)<3;
}
static void page460(int dir,bool tap){
    if(boxGrid460())host_input_press(dir>0?"R":"L",2);
    else if(tap)menuptr_page_turn(dir);
    else host_input_press(dir>0?"RIGHT":"LEFT",2);
}
static int swipe434(float dx,float dy,float height){
    float x=dx<0?-dx:dx,y=dy<0?-dy:dy;
    return x>=height*.038f && x>1.25f*y ? (dx>0?1:-1):0;
}
static void toggle_gyro615(State &s){
    config_toggle_gyro615();s.layout.gyro612=config_gyro611();
    if(s.layout.point612<0)s.layout.point612=config_point611();
    s.layout.gain612=config_gain611();s.layout.reverse613=config_reverse613();
    s.layout.reverseY614=config_reverse_y614();
    config_preset612(s.layout.point612,s.layout.gyro612,s.layout.gain612,s.layout.reverse613,
        s.layout.reverseY614,s.layout.vol614[0],s.layout.vol614[1]);
    save_active_layout(s);
}
static bool toggle570(State &s,int action){
    if(action==SW_PAUSE664){pause_toggle();return true;}
    if(action==SW_GYRO615){toggle_gyro615(s);return true;}
    if (action == KEY_NORMAL_GYRO) { config_toggle_normal_gyro(); return true; }
    if(action==SW_TOGGLE_R566){s.toggleR566=!s.toggleR566;return true;}
    if(action==SW_TOGGLE_ZL570){s.toggleZL570=!s.toggleZL570;return true;}
    return false;
}
static bool longAttack558(const Finger &f,uint64_t now){
    const uint64_t down=f.adaptive_down_ns?f.adaptive_down_ns:f.t0;
    return (f.ctl==C_LIGHT || f.ctl==C_HEAVY || f.ctl==C_SHEATHE) && now>down && now-down>400*MS;
}
static int range_stage(int prior,float d,float radius,float outer) {
    if(prior==2 || d>=outer) return 2;
    return prior==1 || d>radius ? 1 : 0;
}
static uint64_t gestureMask556(int action) {
    static constexpr int keys[]={BTN_R,BTN_L,BTN_ZR,BTN_ZL,BTN_A,BTN_B,BTN_X,BTN_Y,
        BTN_LSTICK,BTN_RSTICK,BTN_PLUS,BTN_MINUS,BTN_UP,BTN_DOWN,BTN_LEFT,BTN_RIGHT};
    if((unsigned)action<16) return B(keys[action]);
    switch(action){
        case SW_XA556:return B(BTN_X)|B(BTN_A);
        case SW_RXA556:return B(BTN_R)|B(BTN_X)|B(BTN_A);
        case SW_RX556:return B(BTN_R)|B(BTN_X);
        case SW_RA556:return B(BTN_R)|B(BTN_A);
        case SW_RAB559:return B(BTN_R)|B(BTN_A)|B(BTN_B);
        case SW_RY559:return B(BTN_R)|B(BTN_Y);
        case SW_RB556:return B(BTN_R)|B(BTN_B);
        default:return 0;
    }
}
static int radialBase723(int control, bool drawn) {
    if (control == C_SHEATHE) return drawn ? 10 : 12;
    return (drawn ? 0 : 4) + (control == C_HEAVY ? 2 : 0);
}
static int radialBase723(const Finger &f) {
    return radialBase723(f.ctl, f.drawn544);
}
static int radialBinding723(int slot){
    const int action=config_live_gesture556(slot);
    if(slot<0 || slot>=14 || slot==9 || !(slot&1))return action;
    if(action>=SW_PRE_R569 && action<=SW_PRE_RX569){
        static const int keys[]={0,6,4,SW_XA556,SW_RB556,SW_RX556};
        return swipe_encode(OP_NOW,keys[action-SW_PRE_R569],TR_VALOR);
    }
    if(action==SW_PRE_STICK579)return swipe_encode(OP_NOW,SW_XA556,TR_VALOR_AXIS);
    return action;
}
static int radialChoice556(const Finger &f){
    return radialBinding723(radialBase723(f)+(f.radial_stage==2));
}
static bool outerImmediate723(const Finger &f){
    const int action=radialBinding723(radialBase723(f)+1);
    return swipe_custom(action) && swipe_operation(action)==OP_NOW;
}
static bool reserveOuter723(const Finger &f){
    const int action=radialBinding723(radialBase723(f)+1);
    return swipe_custom(action) && (swipe_operation(action)==OP_NOW ||
        swipe_trigger(action)==TR_VALOR || swipe_trigger(action)==TR_VALOR_AXIS);
}
static bool gestureArt556(State &s,int action,bool radial,uint64_t held=0,bool arc=false){
    const int slot=action-SW_ART1556;
    if((unsigned)slot>=3 || !s.in_quest || !presence_in_quest() || s.menu || s.edit ||
       s.typing || s.wheel_open || overlay_menu_open() || s.detected_weapon==15 || !weapon_art_ready545(slot))return false;
    const uint64_t keys=weapon_art_buttons(slot);
    if(!keys)return false;
    pulse(s,keys|held,120*MS,0,false,true,radial,arc,radial||arc,slot,held);
    tap_due(keys);
    return true;
}
static bool queueGuardDirection765(State &s, int key, int lx, int ly, bool drawn, uint64_t now);
#include "gesture_output676.inc"

static bool valorMotion769(uint32_t hunter) {
    const unsigned action = weapon_action(hunter);
    return action == 0x10114u || action == 0x10115u;
}

static bool drawnValorSlot769(int stage) {
    return valorTrigger716(immediateYValorBinding762(radialBinding723(stage == 2 ? 11 : 10)));
}

// A second Y contact can arrive after weapon_drawn() has already switched to sheathed.
static bool resumeValor769(State &s, uint64_t now) {
    const uint32_t hunter = weapon_hunter();
    const bool resume = hunter && hunter == s.releasedYHunter769 && now <= s.releasedYUntil769 &&
                        (s.releasedYValor769 || valorMotion769(hunter));
    s.releasedYHunter769 = 0;
    return resume && (drawnValorSlot769(1) || drawnValorSlot769(2));
}
static bool preY579(int a){
    return (a>=SW_PRE_R569 && a<=SW_PRE_RX569) || a==SW_PRE_STICK579;
}
static int slashSide579(const Finger &f){
    const float dx=f.x-f.x0,dy=f.y-f.y0;
    return fabsf(dx)<.001f || fabsf(dx)<fabsf(dy) ? 0 : dx<0 ? -1 : 1;
}
// Advance at most once per input sample. Start the timer when each step
// reaches the input stream so a delayed first sample cannot collapse steps.
static uint64_t orderedDirection580(Pulse &p,uint64_t now,uint64_t blocked){
    if(p.wait583 || p.pending582 || (p.slash579 && (p.buttons&blocked)))return 0;
    if(!p.step580)return p.buttons & ~blocked;
    if(p.buttons & blocked)return 0;
    const uint32_t poll=combowin_input_updates();
    if(p.step580==1 || (p.step580<4 && now-p.from>=COMBO_STEP &&
       (poll!=p.poll580 || now-p.from>=2*COMBO_STEP))){
        ++p.step580;
        p.from=now;
        p.poll580=poll;
        p.until=now+(p.step580==4 ? MIN_PRESS : 500*MS);
    }
    return p.step580==4 ? p.buttons : B(BTN_R);
}
static bool directionAxis580(const Pulse &p){
    return !p.wait583 && !p.pending582 && (!p.step580 || p.step580>=3);
}
// Inner X+A waits for native release before sending a direction.
static bool slash581(State &s,int side,uint64_t now,bool arc,bool inner604=false){
    uint64_t start=arc?std::max(now,s.arcNext569):now;
    for(auto &p:s.pulse)if(p.until<=now){
        int ax,ay;
        slash_axes579(weapon_hunter(),side,&ax,&ay);
        const uint64_t keys=B(BTN_X)|B(BTN_A);
        p={keys,start,start+110*MS,false,false,!arc,ax,ay,arc,true,0,0};
        if(inner604 && side && s.in_quest)p.seq604.phase=Sequence604::Queued;
        if(arc)s.arcNext569=start+150*MS;
        if(s.in_quest && weapon_type()==7 && (p.hunter582=weapon_hunter())){
            p.pending582=true;
            if(!arc){p.local606=true;p.seq604={};}
            p.side582=side;
            p.until=start+900*MS;
            float remaining;
            p.window582=slash_window582(p.hunter582,side,&remaining);
            if(remaining<=0 || remaining>48)p.window582=0;
            fprintf(stderr,"[Xth] XA582 queued side=%d table=%u remaining=%.1f\n",side,p.window582&65535,(double)remaining);
        }else if(s.in_quest)arm583(p);
        tap_due(keys);
        fprintf(stderr,"[Xth] X+A581 side=%d lx=%d ly=%d arc=%d\n",side,ax,ay,int(arc));
        return true;
    }
    return false;
}
static void prepareSlash582(Pulse &p,uint32_t hunter,uint64_t now){
    if(!p.pending582 || now<p.from)return;
    if(now>=p.until || hunter!=p.hunter582){p={};return;}
    if(p.window582){
        float remaining;
        if(slash_window582(hunter,p.side582,&remaining)!=p.window582){
            fprintf(stderr,"[Xth] XA582 cancelled action change\n");
            p={};return;
        }
        if(remaining>0)return;
    }
    if(slash_held582(hunter)){
        return;
    }
    slash_axes579(hunter,p.side582,&p.lx561,&p.ly561);
    fprintf(stderr,"[Xth] XA582 send wait=%llu ms side=%d\n",(unsigned long long)((now-p.from)/MS),p.side582);
    p.pending582=false;
    p.from=now;p.until=now+110*MS;
    trace_y573();
}
static bool queueGuardDirection765(State &s, int key, int lx, int ly, bool drawn, uint64_t now) {
    if (!lx && !ly) return false;
    const uint64_t face[]={B(BTN_X),B(BTN_A),B(BTN_B)};
    const uint64_t keys = B(BTN_R) | face[key - KEY_LANCE];
    for(auto &p:s.pulse)if(p.until<=now){
        p={keys,now,now+500*MS,false,false,true,lx,ly,false,false,1,0};
        p.drawnDirection601=drawn;
        if(s.in_quest)arm583(p);
        fprintf(stderr, "[Xth] guard765 queued key=%d lx=%d ly=%d family=%d table=%u\n",
                key, lx, ly, p.family583, p.action583);
        return true;
    }
    return false;
}
static void direction561(State &s, Finger &f, int action, uint64_t now) {
    const float dx = f.x - f.x0, dy = f.y0 - f.y;
    const float magnitude = hypotf(dx, dy);
    if (magnitude < .001f) return;
    if (queueGuardDirection765(s, KEY_LANCE + (action - SW_DX561) % 3,
                               int(roundf(dx * 32767.f / magnitude)),
                               int(roundf(dy * 32767.f / magnitude)), f.drawn544, now))
        f.artSent544 = true;
}
// Normal inner gestures wait for release. Held chords follow the finger. Outer gestures commit exactly once even if charge changes.
static uint64_t radial_input(State &s,Finger &f,uint64_t now,bool release) {
    if(!release){
        if (f.ctl == C_SHEATHE && s.in_quest && f.drawn544 && !f.radial_stage &&
            f.radial_sent && !f.sawValor769)
            f.sawValor769 = valorMotion769(weapon_hunter());
        if (f.resumedValor769 && f.customSlot && s.outputs[f.customSlot-1].valorImmediate761)
            return 0;
        const int base=f.ctl==C_SHEATHE ? (f.drawn544?10:12) :
                       (f.drawn544?0:4)+(f.ctl==C_HEAVY?2:0);
        const auto holdOnRelease=[](int action){
            return swipe_custom(action) && swipe_operation(action)==OP_HOLD_RELEASE;
        };
        const bool keepHeld=f.customSlot ? holdOnRelease(f.customAction) :
            f.radial_stage ? holdOnRelease(radialChoice556(f)) :
            holdOnRelease(config_live_gesture556(base)) || holdOnRelease(config_live_gesture556(base+1));
        if(keepHeld){
            if(!f.radial_sent){f.radial_sent=now;tap_due(finger_buttons(f));}
            return finger_buttons(f);
        }
    }
    if(!release && f.radial_stage==1 && reserveOuter723(f))return 0;
    if (f.customSlot || (f.radial_stage && swipe_custom(radialChoice556(f)))) return 0;
    const int holdChoice617=f.radial_stage?radialChoice556(f):SW_OFF556;
    if(holdChoice617==SW_RAPID_A656){if(release)f.artSent544=true;return 0;}
    if(f.ctl==C_SHEATHE && f.radial_stage &&
       (holdChoice617==SW_PRE_HOLD_X617 || holdChoice617==SW_HOLD_X617)){
        bool valid=s.in_quest && !s.menu && !s.edit && !s.typing && !s.wheel_open &&
                   g_visible && !overlay_menu_open();
        int out=f.holdX617.update(holdChoice617,weapon_hunter(),combowin_input_updates(),now,
            valor_gate575(weapon_hunter(),0,0),release || !valid,holdChoice617==SW_PRE_HOLD_X617);
        if(release)f.artSent544=true;
        return out==1?B(BTN_Y):out==2?B(BTN_X):0;
    }
    f.holdX617={};
    if(f.ctl!=C_SHEATHE && f.radial_stage && s.in_quest && !f.artSent544)f.drawn544=swipe_drawn601()!=0;
    if(f.radial_stage) {
        // Keep the source continuously down until UP. Crossing the outer
        // boundary cancels this hold before any inner binding is submitted.
        if(f.artSent544)return 0;
        const uint64_t held=f.radial_stage==1 && f.holdInner558 ? finger_buttons(f) : 0;
        const int choice=radialChoice556(f);
        if (choice >= SW_DX561 && choice <= SW_UPB561) {
            if (release || choice < SW_UPX561) direction561(s,f,choice,now);
            return 0;
        }
        if(f.radial_stage==1 && radialChoice556(f)==SW_HOLDXA559){
            const uint64_t chord=B(BTN_X)|B(BTN_A);
            if(release && f.radial_sent){f.artSent544=true;return 0;}
            if(!f.radial_sent){f.radial_sent=now;}
            if(release)f.artSent544=true;
            return chord;
        }
        if(!release && f.radial_stage==1){
            const int a=radialChoice556(f);
            if(f.ctl==C_SHEATHE && f.drawn544 && s.in_quest && preY579(a)){
                if(!f.yStarted574 && !longAttack558(f,now))return 0;
                if(!f.yStarted574)tap_due(B(BTN_Y));
                f.yStarted574=true;
                return B(BTN_Y);
            }
            return held;
        }
        f.artSent544=true;
        const int action=radialChoice556(f);
        if(action==SW_STICK_XA581){
            if(s.in_quest && !swipe_drawn601()){
                const uint64_t keys=B(BTN_X)|B(BTN_A);
                if(f.radial_stage==2){pulse(s,keys,MIN_PRESS,0,false,false,true,false,true);return 0;}
                f.radial_sent=now;tap_due(keys);return keys;
            }
            slash581(s,slashSide579(f),now,false,f.radial_stage==1);
            return 0;
        }
        const bool pre=preY579(action);
        if(f.ctl==C_SHEATHE && f.drawn544 && s.in_quest && pre){
            static const int mapping[]={0,6,4,SW_XA556,SW_RB556,SW_RX556};
            s.side579=action==SW_PRE_STICK579 ? slashSide579(f) : 2;
            s.pending569=gestureMask556(action==SW_PRE_STICK579 ? SW_XA556 : mapping[action-SW_PRE_R569]);
            s.hunter569=weapon_hunter();
            // A fast swipe may reach its endpoint before the first Y sample.
            s.prefix574=!f.yStarted574;
            s.neutral574=false;
            s.phase574=0;
            s.extending575=false;
            s.deadline569=now+2500*MS;
            fprintf(stderr,"[Xth] Y579 queue stage=%d action=%d prefix=%d\n",f.radial_stage,action,int(s.prefix574));
            return 0;
        }
        if(toggle570(s,action)){if(action==SW_PAUSE664)return 0;tap_due(action==SW_TOGGLE_R566?B(BTN_R):B(BTN_ZL));return 0;}
        if(action>=SW_ART1556 && action<=SW_ART3556){gestureArt556(s,action,true,held);return 0;}
        const uint64_t keys=gestureMask556(action);
        if(!keys)return 0;
        if(held && !(keys & ~held))return 0;
        if(f.ctl==C_SHEATHE && s.in_quest){
            trace_y573();
            fprintf(stderr,"[Xth] Y579 direct stage=%d action=%d keys=%llx\n",
                    f.radial_stage,action,(unsigned long long)keys);
        }
        tap_due(keys|held);
        f.radial_sent=now;
        if(f.radial_stage==2){pulse(s,keys,MIN_PRESS,0,false,false,true,false,true);return 0;}
        return keys|held;
    }
    const uint64_t start=f.adaptive_down_ns ? f.adaptive_down_ns : f.t0;
    // A slow swipe can still be inside the key when the hold timer expires.
    if(!release && f.ctl!=C_SHEATHE && !f.radial_sent && f.moved && !longAttack558(f,now) &&
       hypotf(f.x-f.x0,f.y-f.y0)>.012f*f.radial_h) return 0;
    if(!release && adaptive_slide_decision(0,now>=start?now-start:0,false)!=1) return 0;
    if(f.ctl==C_SHEATHE)f.yStarted574=true;
    if(!f.radial_sent) { f.radial_sent=now; tap_due(finger_buttons(f)); }
    return finger_buttons(f);
}
bool combo_gesture_button(const Finger &f) {
    return f.kind == F_BUTTON && f.ctl != C_SETTINGS && f.ctl != C_LOCK &&
           f.ctl != C_DPAD_TOGGLE && f.ctl != C_RSTICK_TOGGLE &&
           !is_dpad(f.ctl) && !item_gesture(f) &&
           finger_buttons(f) != 0 && finger_buttons(f) != B(BTN_Y) && !scoped_r_control(f);
}

void cancel_button_camera(State &s) {
    for (Finger &f : s.f)
        if (f.kind == F_BUTTON) f.camera_drag_blocked = true;
    s.cam_dx = s.cam_dy = 0;
}

constexpr uint64_t SLIDE_RELEASE_IDLE_NS = 180 * MS;
constexpr unsigned SLIDE_WINDOW_UPDATES = 2;

// Use the original control's actual shape, not overlap hit priority or enlarged touch slop.
bool adaptive_inside(const State &s, const Finger &f, float x, float y) {
    Geo g = place(s.layout, f.ctl, s.w, s.h);
    if (f.ctl == C_ATTACK || f.ctl == C_MPILL) return pill_distance(g,x,y) <= g.r;
    if (f.ctl == C_CORNER) return band_distance(g,x,y,nullptr) <= g.r * BAND_T;
    if (is_tab(f.ctl)) return fabsf(x-g.c.x) <= g.r*TAB_W && fabsf(y-g.c.y) <= g.r*TAB_H;
    return hypotf(x-g.c.x,y-g.c.y) <= g.r;
}
void adaptive_resolve(State &s, Finger &f, float x, float y, uint64_t now, bool source_event = false) {
    if (base_drag_mode() != TOUCH_DRAG_ADAPTIVE || !combo_gesture_button(f)) return;
    const uint64_t down = f.adaptive_down_ns ? f.adaptive_down_ns : f.t0;
    const uint64_t elapsed = now >= down ? now-down : 0;
    uint64_t second_buttons = 0;
    // Only an actual touch event can establish contact with another game key.
    // Blank space and host UI controls do not select quick-combination mode.
    if (source_event && !f.camera_drag_blocked) {
        int part=0;
        const int target=hit(s.layout,x,y,s.w,s.h,&part,1.f,false,
                             s.menu,s.in_quest,false,control_profile(s));
        if (target>=0 && (target!=f.ctl || part!=f.part))
            second_buttons=slide_target_mask(s,target,part) & ~slide_key_mask(f);
    }
    int prior_choice = f.adaptive_choice;
    f.adaptive_choice = source_event
        ? adaptive_slide_event_decision(f.adaptive_choice,elapsed,second_buttons!=0)
        : adaptive_slide_decision(f.adaptive_choice,elapsed,false);
    if (!prior_choice && f.adaptive_choice==1 && !is_combo(f.ctl))
        tap_due(control_key(f.ctl,f.part));
    if (source_event && f.adaptive_choice == 2 && second_buttons) {
        if (second_buttons & ~f.slide_buttons) tap_due(f.slide_buttons | slide_key_mask(f) | second_buttons);
        // Retain the complete combination from first contact, rather than
        // reconstructing its first key from a later mutable control/part.
        const bool first_commit = !f.slide_committed;
        f.slide_buttons |= slide_key_mask(f) | second_buttons;
        f.slide_committed = true;
        if (first_commit) {
            s.quick_rearm_mask |= f.slide_buttons;
            s.quick_rearm_update = combowin_input_updates();
        }
    }
    f.moved = adaptive_slide_has_moved(f.moved, base_drag_mode(),
                                     TOUCH_DRAG_ADAPTIVE, f.adaptive_choice);
}
int finger_slide_mode(const Finger &f) {
    int mode = base_drag_mode();
    if (mode != TOUCH_DRAG_ADAPTIVE) return mode;
    return f.adaptive_choice == 1 ? TOUCH_DRAG_HOLD_COMBO : TOUCH_DRAG_COMBO_WINDOW;
}

bool hold_sliding_buttons(const State &s) {
    (void)s;
    return base_drag_mode() == TOUCH_DRAG_HOLD_COMBO;
}

bool fix85_defer_slide_start(const State &s, const Finger &f, uint64_t now) {
    return s.in_quest && !s.menu && !f.camera_drag_blocked && !is_dpad(f.ctl) && !is_combo(f.ctl) &&
           !item_gesture(f) && f.moved && base_drag_mode() == TOUCH_DRAG_COMBO_WINDOW &&
           config_live_combo_window() != COMBO_STRICT && !f.slide_committed &&
           combowin_input_updates() - f.slide_start_update < SLIDE_WINDOW_UPDATES;
}
bool defer_slide_start(const State &s, const Finger &f, uint64_t now) {
    return base_drag_mode() == TOUCH_DRAG_COMBO_WINDOW && fix85_defer_slide_start(s, f, now);
}

bool move_button_camera(State &s, const Finger &f, float x, float y, bool was_moved, uint64_t now) {
    if (base_drag_mode() == TOUCH_DRAG_DISABLED) return true;
    if (f.kind != F_BUTTON || f.done || is_dpad(f.ctl) || item_gesture(f) || !finger_buttons(f) ||
        s.edit || s.menu || overlay_menu_open() || config_live_touch_controls() == TOUCH_OFF ||
        !(g_visible || s.auto_wait) || !in_mode(f.ctl, s.menu, s.in_quest, ranged_layout_profile(control_profile(s)))) return false;
    // Own even subthreshold motion so sliding cannot change the originally pressed attack or combo.
    if (f.moved && !f.camera_drag_blocked && base_drag_mode() == TOUCH_DRAG_CAMERA) {
        s.cam_dx += x - (was_moved ? f.x : f.x0);
        s.cam_dy += y - (was_moved ? f.y : f.y0);
        s.cam_ns = now;
    }
    return true;
}

void reset_bow_drag(State &s, bool resume) {
    mousecam_bow_drag_reset();
    if (s.bow_drag_finger >= 0 && !resume) s.f[s.bow_drag_finger].bow_drag_blocked = true;
    s.bow_drag_finger = -1;
    s.bow_drag_hunter = 0;
    s.bow_drag_moved = false;
}

bool bow_drag_control(const State &s, const Finger &f, int type) {
    if (f.kind != F_BUTTON || f.done || f.bow_drag_blocked) return false;
    if (f.ctl != (type ? C_R : C_LIGHT)) return false;
    return finger_buttons(f) == B(type ? BTN_R : BTN_X) &&
           in_mode(f.ctl, s.menu, s.in_quest, ranged_layout_profile(control_profile(s)));
}

bool bow_drag_context(const State &s, uint32_t hunter, bool allow_aim = false) {
    return hunter && s.in_quest && !s.edit && !s.menu && !overlay_menu_open() &&
           config_live_touch_controls() != TOUCH_OFF && (g_visible || s.auto_wait) && weapon_ranged(hunter) == WEAPON_BOW &&
           weapon_drawn() == 1 && (allow_aim || !weapon_aiming(hunter));
}

void validate_bow_drag(State &s) {
    if (!s.bow_drag_hunter) return;
    uint32_t hunter = weapon_hunter();
    int type = weapon_bow_type();
    if (!bow_drag_context(s, hunter, true) || hunter != s.bow_drag_hunter || type != s.bow_drag_type ||
        (s.bow_drag_finger >= 0 && !bow_drag_control(s, s.f[s.bow_drag_finger], type))) reset_bow_drag(s);
    else if (weapon_aiming(hunter)) reset_bow_drag(s, true);
}

bool begin_bow_drag(State &s, Finger &f, float x, float y) {
    if (scoped_r_control(f)) return false;  // R scope dragging owns its independent input channel.
    if (base_drag_mode() == TOUCH_DRAG_COMBO_WINDOW ||
        base_drag_mode() == TOUCH_DRAG_DISABLED ||
        base_drag_mode() == TOUCH_DRAG_ADAPTIVE) return false;
    if (base_drag_mode() == TOUCH_DRAG_CAMERA && f.ctl == C_R &&
        (weapon_ranged(weapon_hunter()) || ranged_layout_profile(control_profile(s)))) return false;
    uint32_t hunter = weapon_hunter();
    int type = weapon_bow_type();
    if (!bow_drag_context(s, hunter) || !bow_drag_control(s, f, type)) return false;
    if (s.bow_drag_finger < 0) {
        s.bow_drag_finger = (int)(&f - s.f);
        s.bow_drag_hunter = hunter, s.bow_drag_type = type;
        s.bow_drag_x = x, s.bow_drag_y = y, s.bow_drag_moved = false;
        mousecam_bow_drag_begin(hunter, type);
    }
    return true;
}

bool move_bow_drag(State &s, Finger &f, float x, float y, uint64_t now) {
    if (!begin_bow_drag(s, f, f.x, f.y)) return false;
    if (s.bow_drag_finger != &f - s.f) return true;  // only the owning finger steers this charge
    float dx = x - (s.bow_drag_moved ? f.x : s.bow_drag_x);
    float dy = y - (s.bow_drag_moved ? f.y : s.bow_drag_y);
    if (!s.bow_drag_moved && hypotf(dx, dy) <= .025f * s.h) return true;
    s.bow_drag_moved = true;
    if (s.h > 0 && (dx != 0 || dy != 0)) {
        float k = CAMERA_COUNTS * config_live_touch_camera() / s.h;
        mousecam_bow_drag_add(dx * k, dy * k);
        s.cam_ns = now;
    }
    return true;
}

void fix85_recompute_held(State &s) {
    s.held = 0;
    for (Finger &f : s.f)
        if (!f.done) {
            if (f.kind == F_BUTTON && !fix85_defer_slide_start(s, f, SDL_GetTicksNS()))
                s.held |= finger_buttons(f) | f.slide_buttons;
            if (item_gesture(f) && f.bar_open) s.held |= B(BTN_L);
        }
}
void recompute_held(State &s) {
    if (base_drag_mode() == TOUCH_DRAG_ADAPTIVE) {
        s.held = 0;
        const uint64_t now = SDL_GetTicksNS();
        for (Finger &f : s.f) if (!f.done) {
            if(f.kind==F_BUTTON && f.radial) {
                if(s.edit || s.wheel_open || s.typing || overlay_menu_open() || !g_visible ||
                   config_live_touch_button_camera()!=TOUCH_DRAG_RADIUS) f.done=true;
                else s.held |= radial_input(s,f,now,false);
                continue;
            }
            adaptive_resolve(s, f, f.x, f.y, now);
            if (f.kind == F_BUTTON && finger_slide_mode(f) == TOUCH_DRAG_HOLD_COMBO &&
                f.slide_active && now - f.step_at >= SLIDE_RELEASE_IDLE_NS) {
                f.slide_active = false; f.slide_buttons = 0; f.done = true;
            }
            if (!f.done && f.kind == F_BUTTON && (!combo_gesture_button(f) || is_combo(f.ctl) ||
                f.adaptive_choice == 1 || f.slide_committed)) s.held |= finger_buttons(f) | f.slide_buttons;
            if (item_gesture(f) && f.bar_open) s.held |= B(BTN_L);
        }
        return;
    }
    if (base_drag_mode() == TOUCH_DRAG_COMBO_WINDOW) {
        s.held = 0;
        for (Finger &f : s.f) if (!f.done) {
            const bool gesture = combo_gesture_button(f) && !is_combo(f.ctl);
            if (f.kind == F_BUTTON && (!gesture || f.slide_committed))
                s.held |= finger_buttons(f) | f.slide_buttons;
            if (item_gesture(f) && f.bar_open) s.held |= B(BTN_L);
        }
        return;
    }
    s.held = 0;
    const uint64_t now = SDL_GetTicksNS();
    for (Finger &f : s.f) {
        if (!f.done) {
            if (f.kind == F_BUTTON && hold_sliding_buttons(s) && f.slide_active && now - f.step_at >= SLIDE_RELEASE_IDLE_NS) {
                f.slide_active = false;
                f.slide_buttons = 0;
                f.done = true;
            }
            if (!f.done && f.kind == F_BUTTON &&
                (hold_sliding_buttons(s) || !defer_slide_start(s, f, now)))
                s.held |= finger_buttons(f) | f.slide_buttons;
        }
        if (!f.done && item_gesture(f) && f.bar_open) s.held |= B(BTN_L);
    }
}

void fix85_update_button_slide(State &s, Finger *f, float x, float y, uint64_t now) {
    if (scoped_r_control(*f)) return;
    if (!f->moved || f->camera_drag_blocked || finger_slide_mode(*f) != TOUCH_DRAG_COMBO_WINDOW) return;
    int part = 0;
    int target = hit(s.layout, x, y, s.w, s.h, &part, 1.0f, false,
                     s.menu, s.in_quest, false, control_profile(s));
    uint64_t buttons = 0;
    if (target >= 0 && (target != f->ctl || part != f->part))
        buttons = slide_target_mask(s,target,part) & ~slide_key_mask(*f);
    if (buttons) {
        const uint64_t accumulated = f->slide_buttons | slide_key_mask(*f) | buttons;
        if (accumulated != f->slide_buttons) {
            f->slide_buttons = accumulated;
            f->slide_committed = true;
            tap_due(accumulated);
        }
    }
    if (buttons != 0) {
        recompute_held(s);
    }
}
void update_button_slide(State &s, Finger *f, float x, float y, uint64_t now) {
    if (base_drag_mode() == TOUCH_DRAG_ADAPTIVE && combo_gesture_button(*f) && !f->adaptive_choice) return;
    if (scoped_r_control(*f)) return;
    if (finger_slide_mode(*f) == TOUCH_DRAG_COMBO_WINDOW) {
        fix85_update_button_slide(s, f, x, y, now);
        return;
    }
    if (!f->moved || f->camera_drag_blocked || base_drag_mode() == TOUCH_DRAG_CAMERA ||
        base_drag_mode() == TOUCH_DRAG_DISABLED) return;
    int part = 0;
    int target = hit(s.layout, x, y, s.w, s.h, &part, 1.0f, false,
                     s.menu, s.in_quest, false, control_profile(s));
    uint64_t buttons = 0;
    if (target >= 0 && (target != f->ctl || part != f->part))
        buttons = slide_target_mask(s,target,part) & ~slide_key_mask(*f);
    if (finger_slide_mode(*f) == TOUCH_DRAG_HOLD_COMBO) {
        if (buttons) {
            const uint64_t accumulated = f->slide_buttons | slide_key_mask(*f) | buttons;
            if (!f->slide_active || accumulated != (f->slide_buttons | finger_buttons(*f))) {
                f->slide_active = true;
                f->slide_buttons = accumulated & ~finger_buttons(*f);
                tap_due(accumulated);
            }
            f->step_at = now;
            recompute_held(s);
        }
    } else {
        const bool inside_window = combowin_input_updates() - f->slide_start_update < SLIDE_WINDOW_UPDATES;
        if (inside_window && buttons) {
            const uint64_t accumulated = f->slide_buttons | slide_key_mask(*f) | buttons;
            if (accumulated != f->slide_buttons) {
                f->slide_buttons = accumulated;
                f->slide_committed = true;
                tap_due(accumulated);
            }
        }
        if (buttons) recompute_held(s);
    }
}

void release_dpad(State &s) {
    for (Finger &f : s.f)
        if (f.kind == F_BUTTON && is_dpad(f.ctl)) f.done = true;
    for (Pulse &p : s.pulse)
        if (p.dpad) p = {};
    recompute_held(s);
}

void item_swipe(State &s, Finger &f, uint64_t now) {
    if (f.done) return;
    float step = .055f * s.h, ax = fabsf(f.swipe), ay = fabsf(f.swipe_y);
    if (!f.part) {
        if (s.in_quest && weapon_ranged(weapon_hunter()) && ay >= step * 1.3f && ay > ax) f.part = 2;
        else if (ax >= step && ax >= ay) f.part = 1;
        else return;
    }
    float &distance = f.part == 2 ? f.swipe_y : f.swipe;
    step *= f.part == 2 ? 1.3f : 1;
    if(f.kind==F_AMMO_GESTURE && f.item_cw>0)step=f.item_cw*.75f;
    distance = std::clamp(distance, -2 * step, 2 * step);  // at most one further step while the finger stays down
    if (fabsf(distance) < step) return;
    if(f.kind==F_AMMO_GESTURE && hud_has_bar(config_live_touch_hud()) &&
       weapon_ranged(weapon_hunter())==WEAPON_BOWGUN){
        if(now<f.step_at)return;
        if(!hudbar_ammo_step619(distance<0?1:-1))return;
        f.step_at=now+120*MS;
        distance-=copysignf(step,distance);
        f.moved=true;
        return;
    }
    open_bar(s, f, now);
    if (f.part == 2) {
        if (!ammo_step(s, distance < 0 ? 1 : -1, (f.kind == F_BUTTON && is_ammo(f.ctl)))) return;
    } else {
        if (now < f.step_at) return;
        s.item_dir = f.swipe > 0 ? 1 : -1;
        itembar_touch_scroll(s.item_dir);
        s.item_arrow_source = f.item_arrow;
        s.item_flash = now + 200 * MS;
        f.step_at = now + 70 * MS;
    }
    const bool negative = distance < 0;
    distance = fmodf(distance, step);  // discard a large flick's excess instead of leaving delayed actions
    if (f.part == 2) f.swipe = 0; else f.swipe_y = 0;
    tap_due(gesture_key(F_ITEM,2*f.part+negative));
}

void item_motion(State &s, Finger &f, float dx, float dy, uint64_t now) {
    // A reversal follows the new movement immediately, including when a step was waiting for its cooldown.
    if (dx * f.swipe < 0) f.swipe = 0;
    if (dy * f.swipe_y < 0) f.swipe_y = 0;
    f.swipe += dx, f.swipe_y += dy;
    item_swipe(s, f, now);
}

enum { MENU_TOUCH_SLIDER = -4, MENU_TOUCH_PANEL = -5 };
int menu_touch_hit(const SDL_Event *e, float *x, float *y) {
    if (!host_input_menu_point(e->tfinger.x, e->tfinger.y, x, y)) return MENUPTR_NONE;
    if (menuptr_slider_open())
        return menuptr_slider_hit(*x, *y) ? MENU_TOUCH_SLIDER : menuptr_slider_panel(*x, *y) ? MENU_TOUCH_PANEL : MENUPTR_NONE;
    if(!menuptr_list518() && !menuptr_dialogue518())menuptr_focus_point494(*x,*y);
    return menuptr_hit(*x, *y);
}
// Footer glyphs are supplied by the renderer, so labels and button assignments stay native.
struct PalicoFooter528 {float x,y,w,h;int button;unsigned epoch;uint64_t seen;};
static std::mutex palicoFooter528Mutex;
static PalicoFooter528 palicoFooter528[16];
extern "C" void touch_palico_footer528(float x,float y,float w,float h,int button){
    if(button<=0 || button>=65536 || !palico_active527())return;
    std::lock_guard<std::mutex> lock(palicoFooter528Mutex);
    unsigned epoch=palico_epoch_get527();int slot=0;
    for(int i=0;i<16;i++){
        if(palicoFooter528[i].epoch==epoch && fabsf(palicoFooter528[i].y-y)<8 &&
           palicoFooter528[i].button==button){slot=i;break;}
        if(palicoFooter528[i].seen<palicoFooter528[slot].seen)slot=i;
    }
    palicoFooter528[slot]={x,y,w,h,button,epoch,plat_now_ns()};
}
static int palico_footer_hit528(float x,float y,float w,float h){
    if(!palico_active527())return -1;
    float a=g_render_aspect>0?g_render_aspect:w/h;
    float pw=fminf(w,h*a),ph=fminf(h,w/a);
    if(pw<=0 || ph<=0)return -1;
    float gx=(x-(w-pw)*.5f)*1280/pw,gy=(y-(h-ph)*.5f)*720/ph;
    std::lock_guard<std::mutex> lock(palicoFooter528Mutex);
    uint64_t now=plat_now_ns();unsigned epoch=palico_epoch_get527();
    int result=-1;float best=100000;
    for(const auto &v:palicoFooter528){
        if(!v.seen || v.epoch!=epoch || now-v.seen>=150*MS)continue;
        if(gx>=v.x && gx<v.x+v.w && gy>=v.y && gy<v.y+v.h){
            float d=fabsf(gy-(v.y+v.h*.5f));if(d<best){
                best=d;result=v.button;
                if(result==((1<<12)|(1<<14)))result=1<<(gx-v.x<v.h*.5f?12:14);
                if(result==((1<<13)|(1<<15)))result=1<<(gy-v.y<v.h*.5f?13:15);
            }
        }
    }
    return result;
}
// Footer glyphs are supplied by the renderer, so labels and button assignments stay native.
struct MenuFooter533 {float x,y,w,h;int button;unsigned epoch;uint64_t seen;};
static std::mutex menuFooter533Mutex;
static MenuFooter533 menuFooter533[16];
extern "C" void touch_menu_footer533(float x,float y,float w,float h,int button){
    if(button<=0 || button>=65536)return;
    std::lock_guard<std::mutex> lock(menuFooter533Mutex);
    unsigned epoch=0u;int slot=0;
    for(int i=0;i<16;i++){
        if(menuFooter533[i].epoch==epoch && fabsf(menuFooter533[i].y-y)<8 &&
           menuFooter533[i].button==button){slot=i;break;}
        if(menuFooter533[i].seen<menuFooter533[slot].seen)slot=i;
    }
    menuFooter533[slot]={x,y,w,h,button,epoch,plat_now_ns()};
}
static int menu_footer_hit533(float x,float y,float w,float h){
    float a=g_render_aspect>0?g_render_aspect:w/h;
    float pw=fminf(w,h*a),ph=fminf(h,w/a);
    if(pw<=0 || ph<=0)return -1;
    float gx=(x-(w-pw)*.5f)*1280/pw,gy=(y-(h-ph)*.5f)*720/ph;
    std::lock_guard<std::mutex> lock(menuFooter533Mutex);
    uint64_t now=plat_now_ns();unsigned epoch=0u;
    int result=-1;float best=100000;
    for(const auto &v:menuFooter533){
        if(!v.seen || v.epoch!=epoch || now-v.seen>=150*MS)continue;
        if(gx>=v.x && gx<v.x+v.w && gy>=v.y && gy<v.y+v.h){
            float d=fabsf(gy-(v.y+v.h*.5f));if(d<best){
                best=d;result=v.button;
                if(result==((1<<12)|(1<<14)))result=1<<(gx-v.x<v.h*.5f?12:14);
                if(result==((1<<13)|(1<<15)))result=1<<(gy-v.y<v.h*.5f?13:15);
            }
        }
    }
    return result;
}
struct Footer444 { float y; int button; uint64_t seen; };
static std::mutex footer444_mutex;
static Footer444 footer444[8];
struct Guide512 {float y;int button;uint64_t seen;};
struct LeftGuide516 {float y;unsigned buttons;uint64_t seen;};
static LeftGuide516 left516[8];
static std::mutex guide512_mutex;
static Guide512 guide512[8];
extern "C" void touch_left_guide516(float y,int button){
    if(button<0 || button>=16 || y<0 || y>=190)return;
    std::lock_guard<std::mutex> lock(guide512_mutex);
    int slot=0;uint64_t now=plat_now_ns();
    for(int i=0;i<8;i++){
        if(left516[i].seen && fabsf(left516[i].y-y)<12){slot=i;break;}
        if(left516[i].seen<left516[slot].seen)slot=i;
    }
    unsigned buttons=fabsf(left516[slot].y-y)<12 && now-left516[slot].seen<150*MS?left516[slot].buttons:0;
    left516[slot]={y,buttons|(1u<<button),now};
}
static int left_guide_hit516(float x,float y,float w,float h){
    float gx,gy;village_point512(x,y,w,h,g_render_aspect,&gx,&gy);
    gx/=VILLAGE_GUIDE_SCALE512;gy/=VILLAGE_GUIDE_SCALE512;
    if(gx<0 || gx>300)return -1;
    std::lock_guard<std::mutex> lock(guide512_mutex);
    uint64_t now=plat_now_ns();
    for(const auto &g:left516)if(g.seen && now-g.seen<200*MS && fabsf(gy-(g.y+12))<21){
        if((g.buttons&((1u<<BTN_L)|(1u<<BTN_R)))==((1u<<BTN_L)|(1u<<BTN_R)))
            return gx<64?BTN_L:BTN_R;
        for(int b=0;b<16;b++)if(g.buttons&(1u<<b))return b;
    }
    return -1;
}
extern "C" void touch_guide512(float y,int button){
    if(button<0 || button>=16 || y<0 || y>=190)return;
    std::lock_guard<std::mutex> lock(guide512_mutex);
    int slot=0;
    for(int i=0;i<8;i++){
        if(guide512[i].seen && fabsf(guide512[i].y-y)<12){slot=i;break;}
        if(guide512[i].seen<guide512[slot].seen)slot=i;
    }
    if(!guide512[slot].seen || guide512[slot].button!=button)
        fprintf(stderr,"[guide512] visible button=%d y=%.1f\n",button,y);
    guide512[slot]={y,button,plat_now_ns()};
}
static unsigned guide_mask512(){
    std::lock_guard<std::mutex> lock(guide512_mutex);
    unsigned mask=0;uint64_t now=plat_now_ns();
    for(const auto &g:guide512)if(g.seen && now-g.seen<200*MS)mask|=1u<<g.button;
    return mask;
}
static bool guide_info512(){
    unsigned m=guide_mask512();
    return (m&((1u<<BTN_L)|(1u<<BTN_Y)))==((1u<<BTN_L)|(1u<<BTN_Y)) &&
        !(m&((1u<<BTN_ZL)|(1u<<BTN_X)));
}
extern "C" bool touch_guide_info516(void){return guide_info512();}
static int guide_hit512(float x,float y,float w,float h){
    float gx,gy;village_point512(x,y,w,h,g_render_aspect,&gx,&gy);
    gx=1280+(gx-1280)/VILLAGE_GUIDE_SCALE512;gy/=VILLAGE_GUIDE_SCALE512;
    if(gx<988 || gx>1272)return -1;
    std::lock_guard<std::mutex> lock(guide512_mutex);
    uint64_t now=plat_now_ns();
    int button=-1;float nearest=19.f;
    for(const auto &g:guide512){
        float distance=fabsf(gy-(g.y+12.f));
        if(g.seen && now-g.seen<200*MS && distance<nearest){nearest=distance;button=g.button;}
    }
    return button;
}
static bool info_outside512(float x,float y,float w,float h){
    float gx,gy;village_point512(x,y,w,h,g_render_aspect,&gx,&gy);
    return !((gx>=498 && gx<=1265 && gy>=275 && gy<=485) ||
             (gx>=16 && gx<=610 && gy>=595 && gy<=710));
}
static bool outside_menu518(float x,float y,float w,float h,unsigned lr){
    float gx,gy;
    if(!host_input_menu_point(x/w,y/h,&gx,&gy))return true;
    if(smith_active550() && lr==0x92ea4c){
        float a=g_render_aspect>0?g_render_aspect:w/h;
        float main[4],t[4];smith_map550(a,1,main);
        float px=gx*main[0]+main[1],py=gy*main[2]+main[3];
        for(int region:{0,2}){
            smith_map550(a,region,t);
            float u=(px-t[1])/t[0],v=(py-t[3])/t[2];
            if(region==0 && u>=14 && u<=440 && v>=40 && v<=532)return false;
            if(region==2 && u>=8 && u<=620 && v>=590 && v<=710)return false;
        }
        return !(gx>=452 && gx<=1270 && gy>=12 && gy<=505);
    }
    return outside518(lr,gx,gy);
}
static bool modal_outside512(float x,float y,float w,float h){
    float gx,gy;village_point512(x,y,w,h,g_render_aspect,&gx,&gy);
    return gx<350 || gx>930 || gy<190 || gy>530;
}
static std::atomic<uint64_t> skip507;
extern "C" void touch_footer_button(float y,int button){
    if(button==BTN_B && y>=600 && !presence_in_quest())skip507=plat_now_ns();
    std::lock_guard<std::mutex> lock(footer444_mutex);
    int slot=0;
    for(int i=0;i<8;i++){
        if(footer444[i].seen && fabsf(footer444[i].y-y)<12){slot=i;break;}
        if(footer444[i].seen<footer444[slot].seen)slot=i;
    }
    footer444[slot]={y,button,plat_now_ns()};
}
static int footer444_hit(float x,float y,int w,int h){
    if(smith_active550())return -1; // actual transformed prompts are handled by menu_footer_hit533
    float a=g_render_aspect>0?g_render_aspect:float(w)/h;
    float pw=fminf(w,h*a),ph=fminf(h,w/a),m[4];
    if(pw<=0||ph<=0)return -1;
    menu433_map(9,false,m);
    int mode=quest428_mode();
    if(mode==1 || mode==3 || mode==4 || mode==8 || (mode==0 && !presence_in_quest())){
        m[0]=fminf(1,(16.f/9)/a);m[1]=640*(1-m[0]);
        m[2]=fminf(1,a/(16.f/9));m[3]=360*(1-m[2]);
    }
    float gx=(640+(x-w*.5f)*1280/pw-m[1])/m[0];
    float gy=(360+(y-h*.5f)*720/ph-m[3])/m[2];
    if(gx<1036||gx>1266)return -1;
    std::lock_guard<std::mutex> lock(footer444_mutex);
    uint64_t now=plat_now_ns();
    for(const auto &f:footer444)if(f.seen && now-f.seen<150*MS && gy>=f.y-5 && gy<f.y+26)return f.button;
    return -1;
}
// All gesture regions use the centred native 1280x720 canvas.
static int equipmentHit434(int mode,float x,float y,int w,int h){
    float a=g_render_aspect>0?g_render_aspect:float(w)/h;
    if(!menuptr_footer_mode(mode))return 0;
    float pw=fminf(w,h*a),ph=fminf(h,w/a);
    if(pw<=0||ph<=0)return 0;
    float px=640+(x-w*.5f)*1280/pw,py=360+(y-h*.5f)*720/ph;
    float m[4];menu433_map(9,false,m);
    float hx=(px-m[1])/m[0],hy=(py-m[3])/m[2];
    if(hx>=(mode==7?1038:1098) && hx<=1266 && hy>=603 && hy<=704){
        int row=hy<637?1:hy<671?2:3;
        if(mode==15)return row==3?row:0;
        if(mode>=12 && row==1)return 0;
        return row;
    }
    if(mode!=6 && mode!=7)return 0;
    menu433_map(mode,true,m);
    float gx=(px-m[1])/m[0],gy=(py-m[3])/m[2];
    if(gy<40 || gy>505)return 0;
    if(gx>=12 && gx<=(mode==7?380:414))return 4;
    if(gx>(mode==7?380:414)){
        menu433_map(mode,false,m);
        if((px-m[1])/m[0]<(mode==7?865:856))return 5;
    }
    return 0;
}
// Model-only gestures keep menu list touches independent.
static std::atomic<uint64_t> plus457,stick457;
extern "C" void touch_view457(int button){
    if(button==BTN_PLUS)plus457=SDL_GetTicksNS();
    if(button==BTN_LSTICK)stick457=SDL_GetTicksNS();
}
static int appearance445_phase;
static bool appearance_model_mode(int mode){
    // Armor part selection and its color picker share mode 16.
    return mode==14 || mode==16 || appearance445_phase;
}
static bool appearance_model_area(float x,float y){
    return x>=320 && x<850 && y>=60 && y<580;
}
static int appearance445_zoom;
static constexpr int appearanceFrames=2;
static int zoomFrames,rotateFrames;
static float appearance445_distance;
static float appearance446_center;
static int appearance446_vertical;
static int verticalFrames;
static int appearance446_axis;
static uint64_t appearance445_frame=UINT64_MAX;
static uint64_t appearance445_buttons;
static int appearance445_axis;
static int appearance445_count(State &s, Finger **one=nullptr, Finger **two=nullptr){
    int n=0;
    for(auto &f:s.f)if(f.kind==F_APPEAR445){
        if(n==0 && one)*one=&f;
        if(n==1 && two)*two=&f;
        n++;
    }
    return n;
}
static void appearance445_event(State &s,Finger &f,const SDL_Event *e,float x,float y){
    float dx=x-f.x; f.x=x;f.y=y;
    f.swipe+=dx;
    if(e->type==SDL_EVENT_FINGER_UP || e->type==SDL_EVENT_FINGER_CANCELED){
        f.kind=F_NONE;
        if(appearance445_phase==1)appearance445_phase=0; // PLUS has not been sent yet.
        else if(appearance445_phase==2 || appearance445_phase==3)appearance445_phase=4;
        zoomFrames=verticalFrames=rotateFrames=0;
        appearance445_axis=appearance446_axis=0;appearance445_buttons&=~(B(BTN_R)|B(BTN_L));
        appearance445_distance=0;appearance445_zoom=0;appearance446_vertical=0;
        return;
    }
    Finger *a=nullptr,*b=nullptr;
    int n=appearance445_count(s,&a,&b);
    if(n>=2){
        a->swipe=b->swipe=0;
        float d=hypotf(a->x-b->x,a->y-b->y);
        if(!appearance445_distance)appearance445_distance=d;
        float center=(a->y+b->y)*.5f;
        float vertical=center-appearance446_center;
        if(fabsf(vertical)>s.h*.004f){
            if(!appearance445_phase)appearance445_phase=1;
            if(appearance445_phase<=3){
                appearance446_vertical=vertical>0?1:-1;
                verticalFrames=appearanceFrames;
            }
            appearance446_center=center;
        }
        float change=d-appearance445_distance;
        if(fabsf(change)>s.h*.008f){
            if(!appearance445_phase)appearance445_phase=1;
            if(appearance445_phase<=3){appearance445_zoom=change>0?1:-1;zoomFrames=appearanceFrames;}
            appearance445_distance=d;
        }
    }else if((!appearance445_phase || (f.part==6 && appearance445_phase<=3)) && fabsf(f.swipe)>1){
        dx=f.swipe;f.swipe=0;
        if(f.part==6 && !appearance445_phase)appearance445_phase=1;
        f.btn=dx>0?1:2;rotateFrames=appearanceFrames;
    }
}
static void appearance445_input(State &s,uint64_t *buttons,int *lx,int *ly){
    uint64_t frame=g_present_count;
    if(frame!=appearance445_frame){
        appearance445_frame=frame;appearance445_buttons=0;appearance445_axis=0;appearance446_axis=0;
        Finger *a=nullptr,*b=nullptr;int n=appearance445_count(s,&a,&b);
        bool rotateEquipment=n==1 && a->part==6;
        if(n<2 && !rotateEquipment && appearance445_phase>0 && appearance445_phase<4)
            appearance445_phase=appearance445_phase==1?0:4;
        if(appearance445_phase==1){appearance445_buttons=B(BTN_PLUS);appearance445_phase=2;}
        else if(appearance445_phase==2)appearance445_phase=3;
        else if(appearance445_phase==3 && n>=2){
            if(zoomFrames>0){--zoomFrames;appearance445_buttons=B(appearance445_zoom>0?BTN_R:BTN_L);}
            if(verticalFrames>0){--verticalFrames;appearance446_axis=appearance446_vertical*28000;}
        }else if(appearance445_phase==4)appearance445_phase=5;
        else if(appearance445_phase==5){appearance445_buttons=B(BTN_PLUS);appearance445_phase=6;}
        else if(appearance445_phase==6)appearance445_phase=0;
        else if(n==1 && a->btn && rotateFrames>0 && (!rotateEquipment || appearance445_phase==3)){
            appearance445_axis=a->btn==1?28000:-28000;
            if(!--rotateFrames)a->btn=0;
        }
    }
    *buttons|=appearance445_buttons;
    if(appearance445_axis){*lx=appearance445_axis;*ly=0;}
    if(appearance446_axis){*lx=0;*ly=appearance446_axis;}
}
static std::atomic<int> rotation434;
static int phase434;
static void equipmentEvent434(Finger &f,const SDL_Event *e,float x,float y,int w,int h){
    bool up=e->type==SDL_EVENT_FINGER_UP;
    bool motion=e->type==SDL_EVENT_FINGER_MOTION;
    int dir=swipe434(x-f.x0,y-f.y0,h);
    if(hypotf(x-f.x0,y-f.y0)>.025f*h)f.moved=true;
    if(f.ctl==5 && motion && (f.done || (dir && quest428_mode()==f.part))){
        if(!f.done && !rotation434){rotation434=f.part;phase434=0;f.done=true;}
        if(f.done && fabsf(x-f.x)>1)f.btn=x>f.x?1:2;
        f.x=x;f.y=y;
    }
    if(motion)return;
    if(up && f.part==quest428_mode() && !overlay_menu_open()){
        if(f.ctl==4){
            if(dir)host_input_press(f.part==7?(dir<0?"LEFT":"RIGHT"):(dir<0?"STICK_LEFT":"STICK_RIGHT"),3);
            else if(!f.moved && f.part==7 && f.btn && f.btn==menuptr_menu_id()){
                float gx,gy;
                if(host_input_menu_point(e->tfinger.x,e->tfinger.y,&gx,&gy)){
                    int cell=menuptr_hit(gx,gy);
                    if(cell>=0)menuptr_touch_select_at(cell,true,gx,gy);
                }
            }
        }else if(f.ctl<=3 && !f.moved && equipmentHit434(f.part,x,y,w,h)==f.ctl)
            host_input_press(f.ctl==3?"MINUS":f.part==12 || f.ctl==1?"X":
                             f.part==7 || f.part==13?"PLUS":"Y",2);
    }
    f.kind=F_NONE;
}
static int detail433(int mode,float x,float y){
    if(mode==3 && y>=140 && y<=187){
        if(fabsf(x-504)<=32)return 1;
        if(fabsf(x-616)<=32)return 2;
    }
    if((mode==6 || mode==21) && y>=58 && y<=99){
        if(fabsf(x-1124)<=30)return 1;
        if(fabsf(x-1236)<=30)return 2;
    }
    return 0;
}
static int page435(int mode,float x,float mx,float my,float w,float h){
    if(mode!=3)return detail433(mode,mx,my);
    float aspect=g_render_aspect>0?g_render_aspect:w/h;
    float u=fminf(fminf(w,h*aspect)/1280.f,fminf(h,w/aspect)/720.f);
    float span=fminf(aspect,fmaxf(16.f/9,g_ui_anchor_aspect))*fminf(h,w/aspect);
    return detail433(mode,(x-(w-span)*.5f)/u,my);
}
// Item sets: both panels share the left-anchored zoom. Coordinates are unscaled.
static int presetPane463(float x,float y){
    if(x>=16 && x<394 && y>=46 && y<=398)return 1;
    if(x>=394 && x<=800 && y>=46 && y<=500)return 2;
    return 0;
}
static bool outside432(int mode,float x,float y){
    if(mode>=11)return !((x>=854 && x<=1266 && y>=40 && y<=512) ||
                          (x>=12 && x<=650 && y>=40 && y<=512) ||
                          (x>=1098 && x<=1266 && y>=603));
    if(mode==7)return x<12 || x>380 || y<40 || y>405;
    if(mode==8)return x<720 || x>1320 || y<135 || y>540;
    if(mode==4)return x<956 || x>1265 || y<44 || y>366;
    if(mode==5)return x<14 || x>578 || y<44 || y>512;
    if(mode==6)return x<858 || x>1265 || y<44 || y>501;
    if(mode==2 || mode==10)return x<6 || x>618 || y<594 || y>708;
    return !(x>=714 && x<=1328 && y>=132 && y<=540) &&
           !(mode==3 && x>=12 && x<=648 && y>=132 && y<=540) &&
           !(x>=6 && x<=618 && y>=594 && y<=708);
}
static bool is_quest_counter(int mode) {
    return mode==1 || mode==3 || mode==8;
}

static bool counter_outside(int mode, float screen_x, float x, float y, float w, float h) {
    if (!is_quest_counter(mode)) return outside432(mode,x,y);
    float aspect=g_render_aspect>0?g_render_aspect:w/h;
    float height=fminf(h,w/aspect);
    float span=fminf(aspect,fmaxf(16.f/9,g_ui_anchor_aspect))*height;
    float left=(screen_x-(w-span)*.5f)/(height/720.f);
    bool right_panel=x>=714 && x<=1328 && y>=132 && y<=540;
    bool title=left>=12 && left<=430 && y>=15 && y<=90;
    bool help=left>=6 && left<=618 && y>=594 && y<=708;
    bool details=mode==3 && left>=12 && left<=648 && y>=132 && y<=540;
    bool action=mode==3 && x>=1085 && x<=1270 && y>=669 && y<=708;
    return !(right_panel || title || help || details || action);
}

// Title bars are fixed in the centred 720p canvas. The help box alone
// can populate the generic panel bounds, so never use them for this menu.
static int title497_hit(float x,float y,float w,float h,float aspect){
    if(w<=0 || h<=0)return -1;
    if(aspect<=0)aspect=w/h;
    float scale=fminf(fminf(w,h*aspect)/1280.f,fminf(h,w/aspect)/720.f);
    float gx=640+(x-w*.5f)/scale,gy=360+(y-h*.5f)/scale;
    if(gx<170 || gx>1110 || gy<152 || gy>=554)return -1;
    int row=int((gy-152)/84);
    return gy-152-row*84<66 ? row : -1;
}
bool menu_touch_begin(State &s, Finger &f, const SDL_Event *e) {
    if (s.typing || !menuptr_open()) return false;
    float x, y;
    int target = menu_touch_hit(e, &x, &y);
    if (target == MENUPTR_NONE) return false;
    f.kind = F_GAME_MENU, f.ctl = target, f.btn = menuptr_menu_id();
    // One menu gesture at a time; a second finger must not confirm or inherit the first one's press.
    for (const Finger &other : s.f)
        if (&other != &f && other.kind == F_GAME_MENU) f.done = true;
    if (!f.done) {
        if (target >= 0) menuptr_touch_select_at(target, false, x, y);
        else if (target == MENU_TOUCH_SLIDER) menuptr_slider_set(x, false);
        tap_due(gesture_key(F_GAME_MENU,target));
    }
    return true;
}
void menu_touch_event(State &s, Finger &f, const SDL_Event *e, float x, float y) {
    if (overlay_menu_open() || s.edit || s.typing || !menuptr_open() || f.btn != menuptr_menu_id() ||
        ((f.ctl == MENU_TOUCH_SLIDER || f.ctl == MENU_TOUCH_PANEL) != menuptr_slider_open()))
        f.done = true;
    if (hypotf(x-f.x0, y-f.y0) > .025f*s.h) f.moved = true;
    if (!f.done && e->type != SDL_EVENT_FINGER_CANCELED) {
        float gx, gy;
        int dir=swipe434(x-f.x0,y-f.y0,s.h);
        if(dir && menuptr_pages()>1 && !menuptr_slider_open()){
            if(e->type==SDL_EVENT_FINGER_UP){page460(dir,false);f.kind=F_NONE;}
            return;
        }
        int target = menu_touch_hit(e, &gx, &gy);
        if (f.ctl == MENU_TOUCH_SLIDER) {
            if (host_input_menu_point(e->tfinger.x, e->tfinger.y, &gx, &gy)) menuptr_slider_set(gx, false);
        } else if (e->type == SDL_EVENT_FINGER_UP && !f.moved && target == f.ctl) {
            if (target >= 0) menuptr_touch_select_at(target, true, gx, gy);
            else if (target == MENUPTR_PAGE_LEFT || target == MENUPTR_PAGE_RIGHT)
                page460(target == MENUPTR_PAGE_LEFT ? -1 : 1,true);
            else if (target == MENU_TOUCH_PANEL) host_input_press("A", 12);
        } else if (e->type == SDL_EVENT_FINGER_MOTION && target >= 0) {
            menuptr_touch_select_at(target, false, gx, gy);
        }
    }
    f.x = x, f.y = y;
    if (e->type != SDL_EVENT_FINGER_MOTION) f.kind = F_NONE;
}

// the port's settings menu takes the fingers as its mouse (overlay.cpp)
void to_menu(const SDL_Event *e) {
    SDL_Window *win = ui_window();
    int pw = 0, ph = 0;
    if (win) SDL_GetWindowSize(win, &pw, &ph);
    SDL_Event m;
    SDL_zero(m);
    float x = e->tfinger.x * pw, y = e->tfinger.y * ph;
    m.motion.type = SDL_EVENT_MOUSE_MOTION, m.motion.x = x, m.motion.y = y;
    overlay_event(&m);
    if (e->type == SDL_EVENT_FINGER_CANCELED) {  // (taken by the system: released away from everything, no click)
        m.motion.x = m.motion.y = -10000.0f;
        overlay_event(&m);
        x = y = -10000.0f;
    }
    if (e->type != SDL_EVENT_FINGER_MOTION) {
        SDL_zero(m);
        bool down = e->type == SDL_EVENT_FINGER_DOWN;
        m.button.type = down ? SDL_EVENT_MOUSE_BUTTON_DOWN : SDL_EVENT_MOUSE_BUTTON_UP;
        m.button.button = SDL_BUTTON_LEFT, m.button.down = down, m.button.clicks = 1;
        m.button.x = x, m.button.y = y;
        overlay_event(&m);
    }
}

// ---- the layout editor: a movable panel (smaller, bigger, defaults, cancel, save); drag a control to move it,
// pinch (a second finger anywhere) or the panel's - / + to size it
void editor_panel(const Layout &layout, float w, float h, Rect *panel, Rect btn[E_COUNT]) {
    float pw = std::min(w * .94f, 1.5f * h), gap = .006f * h;
    float header = std::max(.06f * h, 28.0f), bh = std::max(.072f * h, 36.0f);
    const int columns = 5;
    const int rows = (E_COUNT + columns - 1) / columns;
    float ph = header + rows * bh + gap * (rows + 1);
    float x0 = std::max(0.0f, w - pw) * layout.editor_x, y0 = std::max(0.0f, h - ph) * layout.editor_y;
    *panel = {x0, y0, x0 + pw, y0 + ph, true};
    float bw = (pw - gap * (columns + 1)) / columns;
    for (int i = 0; i < E_COUNT; i++) {
        const int row = i / columns, column = i % columns;
        float bx = x0 + gap + column * (bw + gap), by = y0 + header + gap + row * (bh + gap);
        btn[i] = {bx, by, bx + bw, by + bh, true};
    }
}

const char *const SCREEN_BUTTON_NAMES[TB_COUNT] = {
    "攻击键", "闪避键", "瞄准 R", "收刀 Y", "菜单 +", "减号 -", "方向键", "L", "ZL", "ZR",
    "左摇杆按键 L3", "右摇杆按键 R3", "左摇杆", "远程武器布局", "射击", "装填 / 近战", "远程瞄准",
    "远程特殊动作", "弹药切换", "道具切换", "菜单 ZL", "菜单 ZR", "右摇杆 + 长按R", "齿轮触控按钮在手柄连接后显示", "显示隐藏所有触控按键（手柄图标）", "狩技", "右摇杆"
};
void reset_button_layout(Layout &layout, int setting) {
    const Layout d = defaults(COMMON_BASE);
    auto reset = [&](int control) {
        layout.x[control] = d.x[control]; layout.y[control] = d.y[control];
        layout.scale[control] = d.scale[control]; layout.opacity[control] = d.opacity[control];
    };
    switch (setting) {
    case TB_ATTACKS: reset(C_ATTACK); reset(C_HEAVY); reset(C_LIGHT); reset(C_CORNER); break;
    case TB_DODGE: reset(C_DODGE); break;
    case TB_GUARD: reset(C_R); reset(C_RAIM); break;
    case TB_SHEATHE: reset(C_SHEATHE); reset(C_RSHEATHE); break;
    case TB_PLUS: reset(C_MENU); break;
    case TB_MINUS: reset(C_HMINUS); break;
    case TB_DPAD: reset(C_HDPAD); reset(C_DPAD); break;
    case TB_L: reset(C_L); break;
    case TB_ZL: reset(C_ZL); break;
    case TB_ZR: reset(C_ZR); break;
    case TB_L3: reset(C_MAP); break;
    case TB_R3: reset(C_R3); break;
    case TB_STICK: reset(C_STICK); break;
    case TB_RANGED: reset(C_LAYOUT); reset(C_RX); reset(C_RA); reset(C_RB); reset(C_RY); break;
    case TB_FIRE: reset(C_RFIRE); break;
    case TB_SECOND: reset(C_RSECOND); break;
    case TB_AIM: reset(C_RAIM); break;
    case TB_RSPECIAL: reset(C_RSPECIAL); break;
    case TB_AMMO: reset(C_AMMO_UP); reset(C_AMMO_DOWN); break;
    case TB_RSTICK: reset(C_RSTICK); break;
    case TB_RSTICK_R: reset(C_RSTICK_R); break;
    default: break;
    }
}
Rect screen_button_rect(int index, float w, float h) {
    const int row = index % 12, column = index / 12;
    const float x0 = .045f * w + column * .49f * w, y0 = .145f * h + row * .064f * h;
    return {x0, y0, x0 + .455f * w, y0 + .056f * h, true};
}
int screen_button_count(void) { return TB_COUNT - (TB_AMMO - TB_RANGED + 1); }
int screen_button_setting(int slot) {
    return slot < TB_RANGED ? slot : slot + (TB_AMMO - TB_RANGED + 1);
}
void editor_screen_button_tap(State &s, int index) {
    const int previous = touch_show_setting(index);
    const int current = index == TB_RSTICK_R ? (previous == 2 ? 0 : previous == 0 ? 1 : 2) : !previous;
    s.layout.touch_show[index] = current;
    g_layout_touch_show[index].store(current, std::memory_order_relaxed);
    if ((index != TB_RSTICK_R && current && s.screen_was_off[index]) ||
        (index == TB_RSTICK_R && previous != 1 && current == 1)) {
        reset_button_layout(s.layout, index);
        s.screen_was_off[index] = false;
    } else if (index != TB_RSTICK_R && !current) s.screen_was_off[index] = true;
    editor_stash_layout(s);
}
Rect editor_grid_popup(const Rect &panel, float h) {
    const float width = .64f * h, height = .30f * h;
    float x = std::max(0.0f, panel.x1 - width), y = std::min(h - height, panel.y1 + .01f * h);
    return {x, y, x + width, y + height, true};
}
Rect editor_weapon_popup(float w, float h) {
    const float width = std::min(w * .86f, 1.25f * h), height = std::min(h * .70f, .06f * h + 8 * .072f * h);
    const float x = (w - width) * .5f, y = (h - height) * .5f;
    return {x, y, x + width, y + height, true};
}
int editor_weapon_choice(const Rect &popup, float x, float y) {
    if (!popup.in(x, y)) return -1;
    const float cw = (popup.x1 - popup.x0) * .5f, rh = (popup.y1 - popup.y0) / 8;
    const int col = std::clamp((int)((x - popup.x0) / cw), 0, 1);
    const int row = std::clamp((int)((y - popup.y0) / rh), 0, 7);
    return col * 8 + row < TOUCH_WEAPON_LAYOUTS ? col * 8 + row : -1;
}

void edit_begin(State &s) {
    if (s.edit) { s.edit_request = false; return; }
    // Town and quest use the equipped weapon profile.
    s.editor_profile = s.layout_profile >= 0 && s.layout_profile < TOUCH_WEAPON_LAYOUTS
        ? s.layout_profile : -1;
    if (s.editor_profile >= 0 && s.editor_draft_used[s.editor_profile])
        install_layout(s, s.editor_draft[s.editor_profile], s.editor_profile);
    else if (s.editor_profile >= 0) install_weapon_layout(s, s.editor_profile);
    else if (s.editor_draft_used[TOUCH_WEAPON_LAYOUTS])
        install_common_layout(s, s.editor_draft[TOUCH_WEAPON_LAYOUTS]);
    else {
        Layout common;
        load_common_layout(&common);
        install_common_layout(s, common);
    }
    memcpy(s.editor_session_draft_backup, s.editor_draft, sizeof s.editor_draft);
    memcpy(s.editor_session_used_backup, s.editor_draft_used, sizeof s.editor_draft_used);
    s.editor_session_active_backup = s.layout;
    s.editor_session_profile_backup = s.layout_profile;
    s.editor_session_combo_backup = config_editable();
    s.editor_session_backup_valid = true;
    std::fill(std::begin(s.editor_session_file_touched), std::end(s.editor_session_file_touched), false);
    std::fill(std::begin(s.editor_session_file_existed), std::end(s.editor_session_file_existed), false);
    ++g_layout_generation;
    menuptr_mix_cancel();
    reset_bow_drag(s);
    cancel_item_gestures(s);
    gearSlide562.store(0.f);
    s.edit = true, s.edit_request = false, s.sel = -1, s.pinch = false;
    editor_combo_draft = config_editable();
    s.layout.swipe.apply(editor_combo_draft);
    editor_combo_draft_active = true;
    g_editor_visible.store(true, std::memory_order_release);
    editor_show_draft_active = false;
    s.save_failed = false;
    s.saved = s.layout;
    for (Finger &f : s.f) f.kind = F_NONE;
    s.stick_on = false, s.run = false, s.held = 0;
    fprintf(stderr, "[touch] layout editor\n");
}
void edit_end(State &s, bool keep, bool = true) {
    if (keep && !editor_store_visibility_draft(s)) {
        s.save_failed = true;
        return;
    }
    if (keep && !editor_save_drafts(s)) {
        s.save_failed = true;
        return;
    }
    if (keep) {
        // The committed files are now the source of truth for the next edit
        // session. Discard in-memory drafts so a later save cannot overwrite
        // them with an older snapshot.
        std::fill(std::begin(s.editor_draft_used), std::end(s.editor_draft_used), false);
        s.editor_profile = -1;
        editor_combo_draft_active = false;
        s.editor_session_backup_valid = false;
    }
    if (!keep) {
        editor_discard_staged_profiles(s);
        if (s.editor_session_backup_valid) {
            memcpy(s.editor_draft, s.editor_session_draft_backup, sizeof s.editor_draft);
            memcpy(s.editor_draft_used, s.editor_session_used_backup, sizeof s.editor_draft_used);
            editor_combo_draft = s.editor_session_combo_backup;
            for (int profile = 0; profile < TOUCH_LAYOUT_PROFILES; ++profile)
                config_set_touch_combo_profile(profile, &editor_combo_draft);
            s.layout = s.editor_session_active_backup;
            s.layout_profile = s.editor_session_profile_backup;
            s.editor_profile = s.editor_session_profile_backup >= 0 &&
                               s.editor_session_profile_backup < TOUCH_WEAPON_LAYOUTS
                ? s.editor_session_profile_backup : -1;
        }
        editor_combo_draft_active = false;
        s.editor_session_backup_valid = false;
        install_layout(s, s.layout, s.layout_profile);
    }
    const int active_profile = equipped568(s.detected_weapon, s.editor_session_profile_backup);
    s.edit = false, s.sel = -1, s.pinch = false;
    gearTap562.store(SDL_GetTicksNS());
    g_editor_visible.store(false, std::memory_order_release);
    install_weapon_layout(s, active_profile);
    settings_panel_touch_editor_finished();
}
const int ZONE_SEL = 100;  // (s.sel / a finger's ctl: a HUD part, ZONE_SEL + its TZ_*)
const int EDIT_BAR=ZONE_SEL+TZ_COUNT, EDIT_AMMO=EDIT_BAR+1, EDIT_SHORTCUT=EDIT_AMMO+1, EDIT_STATS=EDIT_SHORTCUT+1, EDIT_EDGE=EDIT_STATS+1, EDIT_LEFT=EDIT_EDGE+1;
const int EDIT_X_RANGE=EDIT_LEFT+1, EDIT_A_RANGE=EDIT_LEFT+2, EDIT_ARC543=EDIT_LEFT+3, EDIT_Y_RANGE=EDIT_LEFT+4, EDIT_WHEEL565=EDIT_LEFT+5;
static bool editing_range(int sel) {return sel==EDIT_Y_RANGE || sel==EDIT_ARC543 || sel==EDIT_X_RANGE || sel==EDIT_A_RANGE;}
static int range_control(int sel) {return sel==EDIT_Y_RANGE?C_SHEATHE:sel==EDIT_X_RANGE ? C_LIGHT : C_HEAVY;}
static bool is_edge(int sel) { return sel==EDIT_EDGE || sel==EDIT_LEFT; }
static int &edit_width(int sel) { return sel==EDIT_LEFT ? editor_combo_draft.left_edge_width : editor_combo_draft.edge_width; }
static int edge_max(float w,float h) {
    if (h<=0) return 3;
    int n=int(w*50.f/h);
    return std::clamp(n+(n*h<w*50.f),3,1000);
}
static Rect edge_rect(float w, float h, int percent, bool left=false) {
    float width = h * std::clamp(percent, 3, 1000) / 100.f;
    if(width>w*.5f) width=w*.5f;
    if(left) return {0,.10f*h,width,.90f*h,true};
    return {w-width, .10f*h, w, .90f*h, true};
}
static bool edit_edge_visible(int sel) {
    return editor_combo_draft_active && (sel==EDIT_LEFT ? editor_combo_draft.left_edge_swipe : sel==EDIT_EDGE && editor_combo_draft.edge_swipe);
}
static int change_edge_width(int width, float delta, int cap) {
    return std::clamp(std::clamp(width,3,cap) + (delta > 0 ? 1 : -1), 3, cap);
}
static Rect fixed_hud_edit_rect(const State &s,int target,float w,float h) {
    if (target==EDIT_BAR) {
        const BarGeom b=item_bar_geom(s.layout,w,h);
        return {b.fx0,b.fy0,b.fx1,b.fy1,true};
    }
    if (target==EDIT_AMMO && hud_has_bar(config_live_touch_hud())){
        float cx=w*(3055.f/3200)+h*s.layout.ammo_dx,cy=h*(465.f/1440+s.layout.ammo_dy),k=s.layout.ammoScale615;
        return {cx-h*.18f*k,cy-h*.105f*k,cx+h*.18f*k,cy+h*.105f*k,true};
    }
    if (target==EDIT_AMMO) return ammo_geom(s,zones()).row;
    const BarGeom bar=item_bar_geom(s.layout,w,h);
    const float sw=bar.sw,cx=bar.fx1+bar.pitch*.35f+sw*.5f+h*s.layout.shortcut_dx;
    const float dy=h*s.layout.shortcut_dy;
    return {cx-sw*.5f,bar.fy0+dy,cx+sw*.5f,bar.fy1+dy,true};
}

void clamp_place(State &s, int i) {
    float wmax = s.w / travel586(s.w,s.h);
    s.layout.x[i] = std::clamp(s.layout.x[i], .03f, wmax - .03f);
    s.layout.y[i] = std::clamp(s.layout.y[i], .03f, .97f);
    s.layout.scale[i] = std::clamp(s.layout.scale[i], i == C_CORNER ? .7f : .5f, i == C_CORNER ? 1.3f : 2.2f);
}
void editor_adjust_scale(State &s, float delta) {
    if(s.sel==EDIT_AMMO && hud_has_bar(config_live_touch_hud())){s.layout.ammoScale615=std::clamp(s.layout.ammoScale615+delta,.5f,2.5f);publish_zones(s.layout);return;}
    if(s.sel==EDIT_WHEEL565){s.layout.wheelPct565=std::clamp(s.layout.wheelPct565+(delta>0?5:-5),60,200);return;}
    if(editing_range(s.sel)) {
        if(s.sel==EDIT_ARC543) {
            s.layout.arcPct543=std::clamp(s.layout.arcPct543+(delta>0?10:-10),150,800);
            return;
        }
        int &v=s.layout.range_pct[s.sel==EDIT_Y_RANGE?2:s.sel==EDIT_A_RANGE];
        v=std::clamp(v+(delta>0?10:-10),110,s.sel==EDIT_A_RANGE?500:800);
        return;
    }
    if (is_edge(s.sel)) {
        if (edit_edge_visible(s.sel)) edit_width(s.sel) = change_edge_width(edit_width(s.sel),delta,edge_max(s.w,s.h));
        return;
    }
    if (s.sel >= 0 && s.sel < C_COUNT) {
        s.layout.scale[s.sel] += delta;
        clamp_place(s, s.sel);
    } else if (s.sel >= ZONE_SEL && s.sel < ZONE_SEL + TZ_COUNT) {
        const int zone = s.sel - ZONE_SEL;
        s.layout.zscale[zone] = std::clamp(s.layout.zscale[zone] + delta, .5f, 2.5f);
        publish_zones(s.layout);
    } else {
        for (int control = 0; control < C_COUNT; ++control)
            s.layout.scale[control] = std::clamp(s.layout.scale[control] + delta,
                control == C_CORNER ? .7f : .5f, control == C_CORNER ? 1.3f : 2.2f);
    }
}
void editor_adjust_opacity(State &s, float delta) {
    if (is_edge(s.sel)||editing_range(s.sel)) return;
    if (s.sel >= 0 && s.sel < C_COUNT) {
        s.layout.opacity[s.sel] = std::clamp(s.layout.opacity[s.sel] + delta, 0.0f, 1.0f);
    } else {
        for (int control = 0; control < C_COUNT; ++control)
            s.layout.opacity[control] = std::clamp(s.layout.opacity[control] + delta, 0.0f, 1.0f);
    }
}
// Drag in screen space without rounding intermediate samples. Snap the
// visible anchor once, including the final UP coordinate, on the drawn grid.
static float grid_delta(float pixel,float height,int mode) {
    if(!mode || height<=0) return 0;
    const float step=(mode==1?18.f:54.f)*height/720.f;
    return roundf(pixel/step)*step-pixel;
}
static void finish_grid_drag(State &s,int c) {
    const float h=s.h;
    auto snap=[&](float p){return grid_delta(p,h,s.layout.editor_grid);};
    if(c>=0 && c<C_COUNT) {
        Geo g=place(s.layout,c,s.w,h);
        s.layout.x[c]+=(from_right(s.layout,c)?-1.f:1.f)*snap(g.c.x)/travel586(s.w,h);
        s.layout.y[c]-=snap(g.c.y)/h;
        clamp_place(s,c);
    } else if(c==EDIT_BAR || c==EDIT_AMMO || c==EDIT_SHORTCUT) {
        Rect r=fixed_hud_edit_rect(s,c,s.w,h);
        float &ox=c==EDIT_BAR?s.layout.bar_dx:c==EDIT_AMMO?s.layout.ammo_dx:s.layout.shortcut_dx;
        float &oy=c==EDIT_BAR?s.layout.bar_dy:c==EDIT_AMMO?s.layout.ammo_dy:s.layout.shortcut_dy;
        ox+=std::clamp(snap(ox*h),-r.x0,std::max(-r.x0,s.w-r.x1))/h;
        oy+=std::clamp(snap(oy*h),-r.y0,std::max(-r.y0,h-r.y1))/h;
    } else if(c>=ZONE_SEL && c<ZONE_SEL+TZ_COUNT) {
        int k=c-ZONE_SEL;
        float step=s.layout.editor_grid==1?18.f:54.f;
        auto &zx=s.layout.zx[k];auto &zy=s.layout.zy[k];
        zx=std::clamp(roundf(zx/step)*step,-1400.f,1400.f);
        zy=std::clamp(roundf(zy/step)*step,-800.f,800.f);
        publish_zones(s.layout);
    }
}

void edit_event(State &s, const SDL_Event *e, float x, float y) {
    const bool editor_quest = s.in_quest || (s.layout_profile >= 0 && s.layout_profile < TOUCH_WEAPON_LAYOUTS);
    if (e->type == SDL_EVENT_FINGER_DOWN) {
        Finger *f = nullptr;
        for (Finger &g : s.f)
            if (g.kind == F_NONE) { f = &g; break; }
        if (!f) return;
        *f = {};
        f->id = e->tfinger.fingerID, f->x = f->x0 = x, f->y = f->y0 = y, f->ctl = -1;
        if (perfstats_visible()) {
            float x0, y0, x1, y1;
            if (perfstats_panel_rect(&x0, &y0, &x1, &y1) && x >= x0 && x <= x1 && y >= y0 && y <= y1) {
                f->item_cx = x - x0, f->item_cy = y - y0;
                f->kind = F_EDIT, f->ctl = EDIT_STATS;
                s.sel = EDIT_STATS;
                return;
            }
        }
        for (const Finger &g : s.f)
            if (&g != f && g.kind == F_EDIT_PANEL) { f->kind = F_MENU; return; }
        if (s.show_screen_buttons) {
            const Rect back{0, 0, s.w, .12f * s.h, true};
            if (back.in(x, y)) { s.show_screen_buttons = false; f->kind = F_MENU; return; }
            for (int slot = 0; slot < screen_button_count(); ++slot) {
                if (!screen_button_rect(slot, s.w, s.h).in(x, y)) continue;
                editor_screen_button_tap(s, screen_button_setting(slot));
                f->kind = F_MENU;
                return;
            }
            f->kind = F_MENU;
            return;
        }
        Rect panel, btn[E_COUNT];
        editor_panel(s.layout, s.w, s.h, &panel, btn);
        if (s.weapon_menu_open) {
            const Rect popup = editor_weapon_popup(s.w, s.h);
            const int choice = editor_weapon_choice(popup, x, y);
            if (choice >= 0) {
                editor_select_profile(s, touch_profile_for_weapon(EDITOR_WEAPON_IDS[choice]));
                s.weapon_menu_open = false;

            } else {
                s.weapon_menu_open = false;
            }
            f->kind = F_MENU;
            return;
        }
        if (s.grid_open) {
            const Rect popup = editor_grid_popup(panel, s.h);
            if (popup.in(x, y)) {
                const float row = (popup.y1 - popup.y0) / 3;
                const int choice = std::clamp((int)((y - popup.y0) / row), 0, 2);
                s.layout.editor_grid = choice == 0 ? 1 : choice == 1 ? 2 : 0;
            }
            s.grid_open = false;
            f->kind = F_MENU;
            return;
        }
        for (int i = 0; i < E_COUNT; i++)
            if (btn[i].in(x, y)) {
                f->kind = F_MENU;  // (held until it lifts: nothing under it moves)
                if(i==E_SPACER_1 || i==E_SPACER_2) {
                    int sel=i==E_SPACER_1 ? EDIT_X_RANGE : EDIT_A_RANGE;
                    if(s.layout.touch_button_camera==TOUCH_DRAG_RADIUS && in_editor(range_control(sel),editor_quest,control_profile(s))) s.sel=sel;
                    return;
                }
                if (i == E_SMALLER || i == E_BIGGER) {
                    editor_adjust_scale(s, i == E_BIGGER ? .1f : -.1f);
                } else if (i == E_OPACITY_DOWN || i == E_OPACITY_UP) {
                    if(s.sel==EDIT_ARC543) s.layout.arcDeg543=std::clamp(s.layout.arcDeg543+(i==E_OPACITY_UP?5:-5),30,180);
                    else if((s.sel==EDIT_X_RANGE || s.sel==EDIT_A_RANGE) && i==E_OPACITY_UP &&
                            in_editor(C_SHEATHE,editor_quest,control_profile(s)))s.sel=EDIT_Y_RANGE;
                    else if(s.sel==EDIT_X_RANGE && i==E_OPACITY_DOWN) s.sel=EDIT_ARC543;
                    else editor_adjust_opacity(s, i == E_OPACITY_UP ? .05f : -.05f);
                } else if (i == E_WEAPON) {
                    s.weapon_menu_open = true;
                } else if (i == E_RESET) {
                    if(s.sel==EDIT_WHEEL565){s.layout.wheelPct565=100;return;}
                    if(s.sel==EDIT_ARC543) {s.layout.arcPct543=380; s.layout.arcDeg543=90; return;}
                    if(editing_range(s.sel)) { s.layout.range_pct[s.sel==EDIT_Y_RANGE?2:s.sel==EDIT_A_RANGE]=DEFAULT_ATTACK_RANGE; return; }
                    if (edit_edge_visible(s.sel)) {
                        edit_width(s.sel) = config_defaults().edge_width;
                        return;
                    }
                    if (s.layout_profile >= 0 && s.layout_profile < TOUCH_WEAPON_LAYOUTS) {
                        s.layout = factory568(s.layout_profile);
                        s.saved = s.layout;
                    } else s.layout = defaults(COMMON_BASE);
                    load_icon_docks655(s.layout);
                    resolve_layout_visibility_defaults(s.layout);
                    // Combo definitions are a separate editor draft, not Layout
                    // visibility flags. Reset only the selected weapon's row.
                    if (editor_combo_draft_active) {
                        const Config factory = config_defaults();

                        s.layout.swipe.apply(editor_combo_draft);
                        const int profile = s.layout_profile >= 0 && s.layout_profile < TOUCH_WEAPON_LAYOUTS
                            ? s.layout_profile : TOUCH_UNIVERSAL_PROFILE;
                        memcpy(editor_combo_draft.touch_weapon_combo[profile], factory.touch_weapon_combo[profile],
                               sizeof editor_combo_draft.touch_weapon_combo[profile]);
                        memcpy(editor_combo_draft.touch_weapon_combo_pad[profile], factory.touch_weapon_combo_pad[profile],
                               sizeof editor_combo_draft.touch_weapon_combo_pad[profile]);
                        config_set_touch_combo_profile(profile, &editor_combo_draft);
                    }
                    editor_stash_layout(s);
                    publish_zones(s.layout);
                    for (int setting = 0; setting < TB_COUNT; ++setting)
                        g_layout_touch_show[setting].store(s.layout.touch_show[setting], std::memory_order_relaxed);
                    g_style = s.layout.style;
                } else if (i == E_GRID) {
                    s.grid_open = true;
                } else if (i == E_FUNCTIONS) {
                    settings_panel_request_touch_functions();
                    overlay_toggle_settings();
                } else if (i == E_SCREEN_BUTTONS) {
                    settings_panel_request_touch_buttons();
                    overlay_toggle_settings();
#ifdef __ANDROID__
                } else if (i == E_EXPORT_LAYOUT || i == E_IMPORT_LAYOUT) {
                    s.screen_error[0] = 0;
                    if (!ui_request_touch_layout(i == E_IMPORT_LAYOUT))
                        SDL_strlcpy(s.screen_error, "已有按键配置文件操作正在进行", sizeof s.screen_error);
#endif
                } else {
                    edit_end(s, i == E_SAVE);
                    f->kind = F_NONE;
                }
                return;
            }
        if (panel.in(x, y)) { f->kind = F_EDIT_PANEL; return; }
        Finger *drag = nullptr;
        for (Finger &g : s.f)
            if (&g != f && g.kind == F_EDIT && g.ctl >= 0) drag = &g;
        const bool draggable_hud = drag && drag->ctl >= ZONE_SEL && drag->ctl < ZONE_SEL + TZ_COUNT;
        if (s.pinch || (drag && drag->ctl >= C_COUNT && drag->ctl != C_COUNT && !draggable_hud)) { f->kind = F_MENU; return; }
        if (drag) {  // a second finger: pinch the control being dragged
            if(s.layout.editor_grid) {drag->moved=false; drag->x0=drag->x; drag->y0=drag->y;}
            s.pinch = true;
            s.pinch_d0 = std::max(1.0f, hypotf(x - drag->x, y - drag->y));
            Geo dragged_seam;
            const bool seam_drag=drag->ctl==C_COUNT && attack_seam_place(s.layout,s.w,s.h,&dragged_seam);
            s.pinch_s0 = drag->ctl < C_COUNT ? s.layout.scale[drag->ctl] : seam_drag ? dragged_seam.r : drag->ctl >= ZONE_SEL && drag->ctl < ZONE_SEL + TZ_COUNT ? s.layout.zscale[drag->ctl - ZONE_SEL] : 1.f;
            f->kind = F_EDIT;
            return;
        }
        
        int c = hit(s.layout, x, y, s.w, s.h, nullptr, 1.0f, true, false, editor_quest, true, control_profile(s));
        if(c<0 && in_editor(C_WHEEL,editor_quest,control_profile(s))){
            Geo wheel=place(s.layout,C_WHEEL,s.w,s.h);
            if(fabsf(hypotf(x-wheel.c.x,y-wheel.c.y)-.231f*s.h*(s.layout.wheelPct565*.01f))<.022f*s.h){
                s.sel=EDIT_WHEEL565;f->kind=F_MENU;return;
            }
        }
        Geo seam;
        if (c<0 && attack_seam_place(s.layout,s.w,s.h,&seam) && hypotf(x-seam.c.x,y-seam.c.y)<seam.r*1.8f)
            c=C_COUNT;
        for (int target : {EDIT_BAR,EDIT_AMMO,EDIT_SHORTCUT})
            if (c<0 && (target==EDIT_AMMO || hud_has_bar(config_live_touch_hud())) &&
                fixed_hud_edit_rect(s,target,s.w,s.h).in(x,y)) c=target;
        if (c < 0 && control_profile(s) >= 0) {  // Visible buttons stay editable; HUD handles beat only their enlarged touch areas.
            float nearest600=1e9f;
            for(int k=0;k<TZ_COUNT;k++){
                Rect r=editor_zone_rect(s.layout,k,s.w,s.h,s.in_quest);
                if(!r.ok)continue;
                float dy=fabsf(y-(r.y0+r.y1)*.5f);
                if(!r.in(x,y) && !(k>=TZ_HP && x>=r.x0 && x<=r.x1 && dy<s.h*.022f))continue;
                float score=dy+.02f*fabsf(x-(r.x0+r.x1)*.5f);
                if(score<nearest600){nearest600=score;c=ZONE_SEL+k;}
            }
        }
        if(c<0 && s.layout.touch_button_camera==TOUCH_DRAG_RADIUS) {
            Geo arcKey546=place(s.layout,C_LIGHT,s.w,s.h);
            if(in_editor(C_LIGHT,editor_quest,control_profile(s)) && arcAt543(s.layout,s.w,s.h,x,y) &&
               hypotf(x-arcKey546.c.x,y-arcKey546.c.y)>=arcKey546.r*s.layout.arcPct543*.01f*.565f*.85f) {
                s.sel=EDIT_ARC543; f->kind=F_MENU; return;
            }
            float best=.022f*s.h;
            int picked=-1;
            for(int sel:{EDIT_X_RANGE,EDIT_A_RANGE,EDIT_Y_RANGE}) {
                int k=range_control(sel);
                if(!in_editor(k,editor_quest,control_profile(s))) continue;
                Geo g=place(s.layout,k,s.w,s.h);
                float diff=fabsf(hypotf(x-g.c.x,y-g.c.y)-outer_radius(s.layout,k,g.r));
                if(diff<best) {best=diff; picked=sel;}
            }
            if(picked>=0) {s.sel=picked; f->kind=F_MENU; return;}
        }
        if(c<0 && in_editor(C_STICK,editor_quest,control_profile(s))){
            Geo move621=place(s.layout,C_STICK,s.w,s.h);
            if(hypotf(x-move621.c.x,y-move621.c.y)<=move621.r*1.22f)c=C_STICK;
        }
        // Select without entering F_EDIT: a drag can neither translate the strip nor start a pinch.
        int side = x<s.w*.5f ? EDIT_LEFT : EDIT_EDGE;
        if (c < 0 && edit_edge_visible(side) && edge_rect(s.w,s.h,edit_width(side),side==EDIT_LEFT).in(x,y)) {
            s.sel = side;
            f->kind = F_MENU;
            return;
        }
        if (c < 0) c = hit(s.layout, x, y, s.w, s.h, nullptr, 1.5f, true, false, editor_quest, true, control_profile(s));
        f->kind = F_EDIT, f->ctl = c;
        s.sel = c;
        return;
    }
    Finger *f = finger(s, e->tfinger.fingerID);
    if (!f) return;
    const bool final_drag=e->type==SDL_EVENT_FINGER_UP && s.layout.editor_grid &&
        f->kind==F_EDIT && !s.pinch && f->ctl>=0 && f->ctl!=EDIT_STATS && f->ctl!=C_COUNT &&
        (f->moved || hypotf(x-f->x0,y-f->y0)>.004f*s.h);
    if (e->type == SDL_EVENT_FINGER_MOTION || final_drag) {
        float dx = x - f->x, dy = y - f->y;
        if ((!s.layout.editor_grid || f->ctl==EDIT_STATS) && hypotf(x - f->x0, y - f->y0) > .025f * s.h) f->moved = true;
        f->x = x, f->y = y;
        if (f->kind == F_EDIT_PANEL) {
            Rect panel, btn[E_COUNT];
            editor_panel(s.layout, s.w, s.h, &panel, btn);
            float tx = s.w - (panel.x1 - panel.x0), ty = s.h - (panel.y1 - panel.y0);
            s.layout.editor_x = tx > 0 ? std::clamp(s.layout.editor_x + dx / tx, 0.0f, 1.0f) : 0;
            s.layout.editor_y = ty > 0 ? std::clamp(s.layout.editor_y + dy / ty, 0.0f, 1.0f) : 0;
            return;
        }
        if (f->kind != F_EDIT) return;
        if (s.pinch) {
            Finger *a = nullptr, *b = nullptr;
            for (Finger &g : s.f)
                if (g.kind == F_EDIT) (a ? b : a) = &g;
            int c = a && a->ctl >= 0 ? a->ctl : b && b->ctl >= 0 ? b->ctl : -1;
            if (a && b && c >= 0 && c < C_COUNT) {
                s.layout.scale[c] = s.pinch_s0 * hypotf(a->x - b->x, a->y - b->y) / s.pinch_d0;
                clamp_place(s, c);
            } else if (a && b && c == C_COUNT) {
                const float scale=std::clamp(hypotf(a->x-b->x,a->y-b->y)/s.pinch_d0,.5f,2.f);
                s.layout.seam_dx=std::clamp(s.layout.seam_dx+(scale-1.f)*.12f,-1.5f,1.5f);
                s.layout.seam_dy=std::clamp(s.layout.seam_dy+(scale-1.f)*.08f,-.8f,.8f);
            } else if (a && b && c >= ZONE_SEL && c < ZONE_SEL + TZ_COUNT) {
                const int zone = c - ZONE_SEL;
                s.layout.zscale[zone] = std::clamp(s.pinch_s0 * hypotf(a->x - b->x, a->y - b->y) / s.pinch_d0, .5f, 2.5f);
                publish_zones(s.layout);
            }
        } else if (f->ctl == EDIT_STATS) {
            float x0, y0, x1, y1;
            if (perfstats_panel_rect(&x0, &y0, &x1, &y1))
                perfstats_set_pos(x - f->item_cx + (x1 - x0) * .5f,
                                  y - f->item_cy + (y1 - y0) * .5f, s.w, s.h);
        } else if (s.layout.editor_grid && f->ctl>=0 && f->ctl!=C_COUNT && !f->moved) {
            if(hypotf(x-f->x0,y-f->y0)<=.004f*s.h) return;
            f->moved=true;
            dx=x-f->x0; dy=y-f->y0;
        }
        if(s.pinch) { f->x0=x; f->y0=y; return; }
        if(f->ctl==EDIT_STATS) return;
        if (f->ctl==C_COUNT) {
            s.layout.seam_dx=std::clamp(s.layout.seam_dx+dx/s.h,-1.5f,1.5f);
            s.layout.seam_dy=std::clamp(s.layout.seam_dy-dy/s.h,-.8f,.8f);
        } else if (f->ctl==EDIT_BAR || f->ctl==EDIT_AMMO || f->ctl==EDIT_SHORTCUT) {
            const Rect r=fixed_hud_edit_rect(s,f->ctl,s.w,s.h);
            dx=std::clamp(dx,-r.x0,std::max(-r.x0,s.w-r.x1));
            dy=std::clamp(dy,-r.y0,std::max(-r.y0,s.h-r.y1));
            float &ox=f->ctl==EDIT_BAR?s.layout.bar_dx:f->ctl==EDIT_AMMO?s.layout.ammo_dx:s.layout.shortcut_dx;
            float &oy=f->ctl==EDIT_BAR?s.layout.bar_dy:f->ctl==EDIT_AMMO?s.layout.ammo_dy:s.layout.shortcut_dy;
            ox+=dx/s.h;
            oy+=dy/s.h;publish_zones(s.layout);

        } else if (f->ctl >= ZONE_SEL) {
            int k = f->ctl - ZONE_SEL;
            if (k < 0 || k >= TZ_COUNT) return;
            Pic pic = picture(s.w, s.h);
            s.layout.zx[k] = std::clamp(zoneX586(s.layout,k) + dx * 1280.0f / pic.w / squeeze(), -1400.0f, 1400.0f);
            s.layout.zy[k] = std::clamp(s.layout.zy[k] + dy * 720.0f / pic.h / squeeze_y(), -800.0f, 800.0f);

            publish_zones(s.layout);
        } else if (f->ctl >= 0) {
            if(f->ctl==C_SETTINGS && s.layout.gearDock.edge){
                Geo g=place(s.layout,C_SETTINGS,s.w,s.h);
                s.layout.gearDock={};
                s.layout.x[C_SETTINGS]=g.c.x/travel586(s.w,s.h);
                s.layout.y[C_SETTINGS]=1.f-g.c.y/s.h;
            }
            s.layout.x[f->ctl] += (from_right(s.layout, f->ctl) ? -dx : dx) / travel586(s.w,s.h);
            s.layout.y[f->ctl] -= dy / s.h;
            clamp_place(s, f->ctl);
        }
        if(!final_drag) return;
        finish_grid_drag(s,f->ctl);
    }
    if(f->kind==F_EDIT && f->ctl==C_SETTINGS && f->moved && !s.pinch && e->type==SDL_EVENT_FINGER_UP){
        Geo g=place(s.layout,C_SETTINGS,s.w,s.h);
        float edge=std::min({g.c.x,s.w-g.c.x,g.c.y,s.h-g.c.y});
        if(edge<=g.r+.035f*s.h)
            s.layout.gearDock=dock597::nearest(g.c.x,g.c.y,s.w,s.h);
    }
    if (f->kind == F_EDIT && f->ctl == EDIT_STATS && f->moved) perfstats_save_pos();
    if (f->kind == F_EDIT) s.pinch = false;
    f->kind = F_NONE;
}

}  // namespace

// A shared submission policy for touch and controller wheels.
static void submit_wheel_item(uint16_t id,int mode){
    if(mode)hudbar_craft_item(id,mode==2);
    else hudbar_queue_item_action_aware(id);
}
// This gesture owns only free space. Button, stick, menu, item and wheel hits run first.
static uint64_t edge_key(int choice) { return gestureMask556(choice-1); }

static bool edge_start(float x, float y, float w, float h) {
    return h > 0 && edge_rect(w,h,x<w*.5f ? config_live_left_edge_width() : config_live_edge_width(),x<w*.5f).in(x, y);
}

// X/A owns the contact until UP. Remove a previous edge tap's minimum
// duration tail on the crossed side only. A separate live finger keeps its key.
static int radial_edge_side(int stage,float x,float y,float w,float h) {
    if(!stage || !edge_start(x,y,w,h)) return -1;
    return x<w*.5f ? 1 : 0;
}

// 0 pending, -1 abandon to the camera, 1 fire immediately, once per contact.
static bool edge_step(float inward,float vertical,float height) {
    return inward>=.035f*height && inward>=vertical*.85f;
}
static bool arcStep544(float dx,float dy,float height) {
    return fabsf(dx)>=.020f*height && fabsf(dx)>=.70f*fabsf(dy);
}

// Continue the original press without a release/repress when motion events stop.
// Track the end of the swipe, then lock the resting point until lift or a deliberate drag.
static void edge_motion(Finger &f, float x, float y, float height, uint64_t now) {
    if (!f.done) {
        f.done = true;
        f.moved = false;
        f.x = x; f.y = y; f.step_at = now;
        return;
    }
    float dx = x-f.x, dy = y-f.y;
    if (now-f.step_at >= 65*MS) f.moved = true;
    float radius = height * (f.moved ? .05f : .012f);
    if (dx*dx+dy*dy <= radius*radius) return;
    if (f.moved) {
        f.btn = 0; // consume the rest of this contact, never fire again
    } else {
        f.x = x; f.y = y; f.step_at = now;
    }
}

static void set_edge_exclusion(int right,int left) {
    int width = right | (left<<16);
#ifdef __ANDROID__
    static int active;
    if (active == width) return;
    JNIEnv *env = (JNIEnv *)SDL_GetAndroidJNIEnv();
    if (!env) return;
    jobject activity = (jobject)SDL_GetAndroidActivity();
    if (!activity) return;
    jclass cls = env->GetObjectClass(activity);
    jmethodID method = cls ? env->GetMethodID(cls, "setRightEdgeInput", "(I)V") : nullptr;
    if (method) env->CallVoidMethod(activity, method, (jint)width);
    if (env->ExceptionCheck()) env->ExceptionClear();
    if (cls) env->DeleteLocalRef(cls);
    env->DeleteLocalRef(activity);
    active = width;
#endif
}

static std::atomic<bool> reveal465, hidePlay567;
// Panels 1 and 2 share both a call site and a row count. Invert the
// housekeeper zoom only for those panels. The pack list uses the base canvas.
static int cart587(float x,float y,float w,float h,float aspect){
    float m[4];menu433_map(24,false,m);
    if(aspect<=0)aspect=w/h;
    float pw=fminf(w,h*aspect),ph=pw/aspect;
    float gx=((x-w*.5f)*1280/pw+640-m[1])/m[0];
    float gy=((y-h*.5f)*720/ph+360-m[3])/m[2];
    if(gx<836 || gx>=880 || gy<88 || gy>=454)return -1;
    return gy<208?0:gy<332?1:2;
}
static int box587(int stage,float x,float y,float w,float h){
    float k=fminf(w/1280.f,h/720.f);
    float gx=640+(x-w*.5f)/k,gy=360+(y-h*.5f)/k;
    if(gx<870 || gx>=1260 || gy<48 || gy>=493)return -1;
    if(stage==0)return -4;
    if(stage==3 || (stage==4 && gy<100))return -2;
    return -1;
}
static int keeperHit585(int panel,float x,float y,float w,float h,float aspect){
    if(!panel || w<=0 || h<=0)return -1;
    if(aspect<=0)aspect=w/h;
    float scale=fminf(fminf(w,h*aspect)/1280.f,fminf(h,w/aspect)/720.f);
    float gx=640+(x-w*.5f)/scale,gy=360+(y-h*.5f)/scale;
    if(panel==4){
        if(gx<888 || gx>=1260 || gy<48 || gy>=470)return -1;
        if(gy<99)return gx>=1195?101:gx>=1096 && gx<1155?100:102;
        return gy<459?int((gy-99)/36):102;
    }
    float k=fminf(1.075f,(1280*fmaxf(1,aspect*9/16)-4)/1252);
    gx=640+(gx-640)/k;gy=140+(gy-140)/k;
    if(panel==1){
        if(gx<720 || gx>=953 || gy<123 || gy>=220)return -1;
        return gy<171?0:1;
    }
    if(gx<960 || gx>=1260 || gy<48 || gy>=181)return -1;
    if(gy<100)return 102;
    return (panel==3?1:0)+(gy>=136);
}
static int languageHit567(float x,float y,float w,float h,float aspect){
    if(w<=0 || h<=0)return 0;
    if(aspect<=0)aspect=w/h;
    float k=fminf(fminf(w,h*aspect)/1280.f,fminf(h,w/aspect)/720.f);
    float gx=640+(x-w*.5f)/k,gy=360+(y-h*.5f)/k;
    if(gx>=18 && gx<124 && gy>=16 && gy<84)return -1;
    if(gy<152 || gy>=554)return 0;
    int row=int((gy-152)/84);
    if(gy-152-row*84>=66)return 0;
    if(gx>=100 && gx<620)return row+1;
    if(gx>=660 && gx<1180 && row<2)return row+7;
    return 0;
}
static std::atomic<uint64_t> padTap554{0};
static std::atomic<float> padOffset559{0.f};
static bool padDraw554(bool enabled, uint64_t now, uint64_t tap, uint64_t &since) {
    if (!enabled) { since=0; return false; }
    if (!since || now<since) since=now;
    const uint64_t start=std::max(since,tap);
    return now<start || now-start<10000*MS;
}
extern "C" bool title_touch504(void);
extern "C" bool hubak_touch510(int*,int*,int*);
static bool title_screen506(void){
    // The title's own update can stop while its static PRESS A screen is shown.
    // Before the first village/hunt, absence of a selectable menu is startup.
    return title_touch504() || (!g_town_ns && !presence_in_quest() && !menuptr_open());
}

extern "C" bool town_touch504(void){
    int page,row,editing;
    if(hubak_touch510(&page,&row,&editing) || menuptr_choice513() ||
       menuptr_cursor_ran(200*MS) || menuptr_quantity476())return false;
    uint64_t t=g_town_ns,now=plat_now_ns();
    return t && now>=t && now-t<400000000ull && !presence_in_quest() &&
           !menuptr_open() && !quest428_mode();
}
static int town_icon504(float x,float y,float w,float h){
    float unit=fminf(w/1280.f,h/720.f);
    float gx=640+(x-w*.5f)/unit,gy=y/unit;
    if(gx<1280-(1280-975)*1.25f || gx>1280)return -1;
    if(gy>=15*1.25f && gy<56*1.25f)return BTN_ZL;
    if(gy>=57*1.25f && gy<99*1.25f)return BTN_X;
    if(gy>=100*1.25f && gy<141*1.25f)return BTN_Y;
    return -1;
}
extern "C" bool hubak_touch510(int*,int*,int*);
extern "C" void hubak_pick510(int);
extern "C" void hubak_page510(int);
static int hub_target509=-1,hub_steps509;
static uint64_t hub_next509;
static bool hub_hidden514(){int page,row,editing;return hubak_touch510(&page,&row,&editing);}
extern "C" bool prompt_window_visible537(void);
static bool town_hidden520(){
    // The walking callback stops while an NPC owns the camera. Keep the same
    // controller policy across the whole village, including cursor-free frames.
    if(!g_town_ns || presence_in_quest())return false;
    uint64_t now=plat_now_ns(),walk=g_town_ns;
    static std::atomic<uint64_t> last520{0};
    // Bridge the bed animation between confirmation and filesystem writes.
    // Only arm this grace period while a village prompt is actually present.
    static std::atomic<uint64_t> dialog538{0};
    if(prompt_window_visible537() || prompt_active529() || visible_choice522()>=0)
        dialog538=now;
    uint64_t grace=dialog538.load();
    if(grace && now>=grace && now-grace<15000*MS)return true;
    if((now>=walk && now-walk<600*MS) || menuptr_open() || menuptr_cursor_ran(200*MS) ||
       menuptr_quantity476() || quest428_mode() || menuptr_dialogue518()){
        last520=now;return true;
    }
    uint64_t last=last520.load();
    return last && (now<last || now-last<450*MS);
}
extern "C" bool fs_writing(void);
extern "C" uint64_t fs_save_activity536(void);
static bool saving533(){
    uint64_t seen=fs_save_activity536(),now=plat_now_ns();
    return fs_writing() || (seen && now>=seen && now-seen<2000*MS);
}
extern "C" uint64_t reward_last538(void);
extern "C" unsigned reward_page538(void);
extern "C" void reward_start538(unsigned);
static bool results538(){
    uint64_t seen=reward_last538(),now=plat_now_ns();
    return seen && now>=seen && (now-seen<2000*MS ||
        (g_town_ns<seen && (presence_in_quest() || now-seen<240000*MS)));
}
static bool reward_hit538(float x,float y,float w,float h){
    float gx,gy;village_point512(x,y,w,h,g_render_aspect,&gx,&gy);
    return gx>=870 && gx<=1255 && gy>=55 && gy<=550;
}
extern "C" unsigned reward_empty539(void);
static bool finish_hit539(float x,float y,float w,float h){
    float gx,gy;village_point512(x,y,w,h,g_render_aspect,&gx,&gy);
    return gx>=28 && gx<=365 && gy>=167 && gy<=202;
}
static bool advance539(){
    static std::atomic<uint64_t> stopped{0};
    uint64_t seen=reward_last538(),now=plat_now_ns();
    if(!seen || now<seen || now-seen<200*MS)return false;
    if(prompt_active529() || visible_choice522()>=0 || menuptr_choice513() ||
       saving533() || g_town_ns>=seen)stopped=seen;
    return seen>stopped.load() && now-seen<240000*MS &&
        !prompt_window_visible537() && !menuptr_open() && results538();
}
// Remember which shortcut opened the sheet even if the native cursor stops.
static std::atomic<int> shortcut539{-1};
static std::atomic<uint64_t> shortcutTime539;
static void remember539(int key){
    shortcutTime539=plat_now_ns();shortcut539=key;
}
extern "C" bool shortcut_return539(void){
    uint64_t now=plat_now_ns(),walk=g_town_ns;
    return (walk && now>=walk && now-walk<400*MS) ||
        (shortcut539.load()>=0 && now-shortcutTime539.load()<180000*MS);
}
static int sheet539(){
    int key=shortcut539.load();
    if(key<0)return -1;
    uint64_t age=plat_now_ns()-shortcutTime539.load();
    unsigned mask=guide_mask512();
    if(presence_in_quest() || age>180000*MS ||
       (age>350*MS && (mask&((1u<<BTN_ZL)|(1u<<BTN_X))) && town_touch504())){
        shortcut539=-1;return -1;
    }
    return key;
}
static std::atomic<uint64_t> connectSeen538;
extern "C" void connection_frame538(void){connectSeen538=plat_now_ns();}
extern "C" bool connection_live540(void);
static std::atomic<uint64_t> huntSeen540;
extern "C" void hunter_frame540(void){huntSeen540=plat_now_ns();}
static bool connection538(){
    if(presence_in_quest() || prompt_active529() || visible_choice522()>=0)return false;
    uint64_t seen=connectSeen538.load();
    return connection_live540() || (seen && plat_now_ns()-seen<180*MS);
}
static bool hunter540(){
    if(presence_in_quest() || prompt_active529() || visible_choice522()>=0 || connection538())return false;
    uint64_t seen=huntSeen540.load(),now=plat_now_ns();
    if(seen && now-seen<180*MS)return true;
    // The search overlay has Y and Minus on adjacent footer rows.
    if(sheet539()!=BTN_Y && !g_town_ns)return false;
    unsigned mask=0;
    std::lock_guard<std::mutex> lock(menuFooter533Mutex);
    for(const auto &v:menuFooter533)if(v.seen && now-v.seen<180*MS && v.y>605 && v.x>900)mask|=v.button;
    return (sheet539()==BTN_Y || (!menuptr_open() && !quest428_mode())) &&
           (mask&(1u<<BTN_Y)) && (mask&(1u<<BTN_MINUS));
}
static bool hunter_out540(float x,float y,float w,float h){
    float gx,gy;village_point512(x,y,w,h,g_render_aspect,&gx,&gy);
    return !(gx>=565 && gx<=1264 && gy>=44 && gy<=376) &&
           !(gx>=1055 && gx<=1264 && gy>=612 && gy<=708);
}
static bool connection_out538(float x,float y,float w,float h){
    float gx,gy;village_point512(x,y,w,h,g_render_aspect,&gx,&gy);
    if(gx>=959 && gx<=1263 && gy>=47 && gy<=183)return false;
    return true;
}
static std::atomic<uint64_t> hubSeen571;
extern "C" void hub_frame571(void){hubSeen571=plat_now_ns();}
static bool hubDetail571(){
    uint64_t seen=hubSeen571.load();
    return seen && plat_now_ns()-seen<150*MS && !presence_in_quest() &&
        !prompt_window_visible537() && !prompt_active529() && visible_choice522()<0;
}
static bool hubOutside571(float x,float y,float w,float h){
    float gx,gy;village_point512(x,y,w,h,g_render_aspect,&gx,&gy);
    return hub_out571(gx,gy);
}
static bool hidden465(){return hubDetail571() || language567_active() || options567_active() || hunter540() || town_hidden520() || results538() || connection538() || prompt_window_visible537() || saving533() || prompt_active529() || hub_hidden514() || title_screen506() || town_touch504() || quest428_mode() || rotation434 || appearance445_phase || menuptr_open();}
static bool padHit465(float x,float y,float w,float h){
    if(!touch_show_setting(TB_PAD_ICON))return false;
    float slide=padOffset559.load();
    auto c=dock597::position(g_s.layout.padDock,.041f*h,w,h,slide);
    return hypotf(x-c.x,y-c.y)<=h*(.047f+.02f*slide);
}
static int keeperPage465(float x,float y){
    if(y<42 || y>558)return 0;
    if(x>=410 && x<820)return 1;
    if((x>=10 && x<410) || (x>=820 && x<1270))return 2;
    return 0;
}
// 1 shoulder buttons, 2 D-pad, 3 left stick for the nested skills page.

static int slot472(float x,float y){
    if(x<422 || x>=808)return -1;
    if(y>=234 && y<342)return (int)(y-234)/36;
    if(y>=380 && y<488)return 3+(int)(y-380)/36;
    return -1;
}
static int keeper468_action(unsigned lr,bool quantity,float x,float y){
    if(quantity && x>=530 && x<=852 && y>=242 && y<=332)return 1;
    if((lr==0x964b48 || lr==0x966238 || lr==0x96650c) && x>=422 && x<=810 && y>=48 && y<=515)return 2;
    if(lr==0x967514 && x>=422 && x<=810){
        if(y>=158 && y<206)return 3;
        if(y>=206 && y<248)return 4;
        if(y>=308 && y<=368)return 5;
    }
    return 0;
}
static int swipeZone466(unsigned lr,float x,float y){
    if(lr>=0x911b70 && lr<0x912494 && x>=210 && x<855 && y>=45 && y<500)return 1;
    int zone=keeperPage465(x,y);
    if(zone!=1)return zone;
    switch(lr){
    case 0x963710:case 0x96b6e8:case 0x962b1c:case 0x96b9c4:
    case 0x96bc7c:case 0x967514:case 0x9693a0:case 0x96af8c:
        return 2;
    case 0x964918:case 0x966068:case 0x96a86c:
        if(y>=190 && y<=482)return 3;
        break;
    }
    return 1;
}
static bool outside494(float x,float y,float w,float h){
    float m[4];menu433_map(24,false,m);
    int mode=quest428_mode();
    float aspect=g_render_aspect>0?g_render_aspect:w/h;
    float pw=fminf(w,h*aspect),ph=pw/aspect;
    float gx=(x-(w-pw)*.5f)*1280/pw,gy=(y-(h-ph)*.5f)*720/ph;
    if(mode==24){gx=(gx-m[1])/m[0];gy=(gy-m[3])/m[2];}
    else if(!host_input_menu_point(x/w,y/h,&gx,&gy))return false;
    return menuptr_outside494(gx,gy);
}
static bool finish486_hit(float x,float y,float w,float h){
    // Invert the renderer directly, independent of whichever cursor owns input.
    float m[4];menu433_map(24,true,m);
    float aspect=g_render_aspect>0?g_render_aspect:w/h;
    float pw=fminf(w,h*aspect),ph=pw/aspect;
    float gx=((x-(w-pw)*.5f)*1280.f/pw-m[1])/m[0];
    float gy=((y-(h-ph)*.5f)*720.f/ph-m[3])/m[2];
    return gx>=27 && gx<363 && gy>=168 && gy<204;
}
static std::atomic<uint64_t> loading_seen_ns;

extern "C" void touch_loading_seen(void) {
    uint64_t now = plat_now_ns();
    loading_seen_ns.store(now, std::memory_order_relaxed);
    romfs_trace_loading_seen(now);
}

extern "C" bool touch_loading_active(void) {
    if(menuptr_world614())return false;
    uint64_t seen = loading_seen_ns.load(std::memory_order_relaxed);
    return seen && plat_now_ns() - seen < 150000000ull;
}

static void reset_touch_input(State &s);

// The loading screen is visual only for the movement stick.
static void movementAxes557(const State &s,int *lx,int *ly) {
    if(!s.stick_on || s.h<=0)return;
    const float r=DEFS[C_STICK].r*s.layout.scale[C_STICK]*s.h;
    if(r<=0)return;
    float dx=(s.kx-s.bx)/r,dy=(s.by-s.ky)/r;
    if(s.layout.style!=STYLE_CLASSIC && s.layout_profile!=UNIVERSAL_LAYOUT){
        const float m=sqrtf(dx*dx+dy*dy);
        if(m<=.04f)return;
        const float scale=(.28f+.72f*std::min(1.f,(m-.04f)/.86f))/m;
        dx*=scale;dy*=scale;
    }
    *lx+=int(dx*32767);*ly+=int(dy*32767);
}
static bool zoneStick557(const State &s){
    return s.loaded && s.in_quest && g_visible && !s.edit && !s.typing && !overlay_menu_open() &&
           s.w>0 && s.h>0 && touch_show_setting(TB_STICK);
}
// Reserve the visible movement control before town shortcuts, HUD and edge gestures.
// This only reserves the control itself, not the floating stick's blank activation area.
static bool stick_begin621(State &s,Finger &f,float x,float y){
    if(!g_visible || s.edit || s.typing || s.menu || s.wheel_open ||
       overlay_menu_open() || prompt_active529() || visible_choice522()>=0 ||
       menuptr_open() || quest428_mode() || !touch_show_setting(TB_STICK) ||
       !in_mode(C_STICK,s.menu,s.in_quest,ranged_layout_profile(control_profile(s))))return false;
    Geo g=place(s.layout,C_STICK,s.w,s.h);
    bool hit=hypotf(x-g.c.x,y-g.c.y)<=g.r*1.22f ||
        (s.stick_on && (hypotf(x-s.bx,y-s.by)<=g.r*1.22f ||
                        hypotf(x-s.kx,y-s.ky)<=g.r*KNOB*1.25f));
    if(!hit)return false;
    f.kind=s.stick_on?F_MENU:F_STICK;f.ctl=C_STICK;
    if(!s.stick_on){
        s.stick_on=true;
        s.bx=floating_stick_enabled(s)?x:g.c.x;
        s.by=floating_stick_enabled(s)?y:g.c.y;
        stick_to(s,x,y);
    }
    return true;
}
// The visible R face keeps the same owner above gameplay HUD hit regions.
// Native menus, modal dialogs and the movement stick keep their prior priority.
static bool guard_begin622(State &s,Finger &f,float x,float y){
    if(!g_visible || !s.in_quest || s.edit || s.typing || s.menu || s.wheel_open ||
       overlay_menu_open() || prompt_active529() || visible_choice522()>=0 ||
       menuptr_open() || quest428_mode() ||
       !in_mode(C_R,s.menu,s.in_quest,ranged_layout_profile(control_profile(s))))return false;
    Geo g=place(s.layout,C_R,s.w,s.h);
    if(g.r<=0 || hypotf(x-g.c.x,y-g.c.y)>g.r)return false;
    int part=0;
    // Preserve the normal nearest-control choice when two visible buttons overlap.
    if(hit(s.layout,x,y,s.w,s.h,&part,1.f,false,s.menu,s.in_quest,false,control_profile(s))!=C_R)return false;
    f.kind=F_BUTTON;f.ctl=C_R;f.part=0;
    if(!(combo_gesture_button(f) && finger_slide_mode(f)==TOUCH_DRAG_COMBO_WINDOW))
        tap_due(control_key(C_R,0));
    if(scoped_r_control(f))s.bow_exit_requested=false;
    begin_bow_drag(s,f,x,y);
    recompute_held(s);
    fprintf(stderr,"[Xth] R622 down weapon=%d profile=%d held=%d\n",s.detected_weapon,control_profile(s),int((s.held&B(BTN_R))!=0));
    return true;
}
static void zoneEvent557(State &s,const SDL_Event *e){
    if(!zoneStick557(s))return;
    Finger *f=finger(s,e->tfinger.fingerID);
    const float x=e->tfinger.x*s.w,y=e->tfinger.y*s.h;
    if(e->type==SDL_EVENT_FINGER_DOWN && !s.stick_on && !f && in_stick_zone(s,x,y,Rect{})){
        for(Finger &slot:s.f)if(slot.kind==F_NONE){f=&slot;break;}
        if(!f)return;
        *f={};f->kind=F_STICK;f->ctl=C_STICK;f->id=e->tfinger.fingerID;
        f->x0=x;f->y0=y;f->t0=SDL_GetTicksNS();
        const Geo g=place(s.layout,C_STICK,s.w,s.h);
        s.bx=floating_stick_enabled(s)?x:g.c.x;
        s.by=floating_stick_enabled(s)?y:g.c.y;
        s.stick_on=true;
    }
    if(!f || f->kind!=F_STICK)return;
    if(e->type==SDL_EVENT_FINGER_UP || e->type==SDL_EVENT_FINGER_CANCELED){
        *f={};s.stick_on=false;s.run=false;return;
    }
    f->x=x;f->y=y;stick_to(s,x,y);
}
static void zoneInput557(State &s,int *lx,int *ly){
    Finger keep{};
    const bool running=s.run;
    if(s.stick_on)for(const Finger &f:s.f)if(f.kind==F_STICK){keep=f;break;}
    reset_touch_input(s);
    if(keep.kind==F_STICK){
        s.f[0]=keep;s.stick_on=true;s.run=running;
        movementAxes557(s,lx,ly);
    }
}

// The guard and Finger::t0 use SDL time, never the platform clock epoch.
extern "C" int detail_live541(void);
extern "C" void detail_swipe541(int,int);
static bool detail_hit541(int kind,float x,float y,float w,float h){
    float gx,gy;village_point512(x,y,w,h,g_render_aspect,&gx,&gy);
    if(kind==1)return gx>=20 && gx<=455 && gy>=303 && gy<=539;
    if(kind==2)return gx>=20 && gx<=443 && gy>=49 && gy<=285;
    return kind==3 && (gx<317 || gx>965 || gy<164 || gy>536);
}
extern "C" bool event_camera542(void);
extern "C" bool save_shape542(void);
extern "C" bool weapon_guide559(void);
extern "C" int hunter_mode548(void);
extern "C" unsigned hunter_epoch_get548(void);
extern "C" void hunter_change548(int,int);
static int hunter_hit548(int mode,float x,float y,float w,float h) {
    float gx,gy;
    village_point512(x,y,w,h,g_render_aspect,&gx,&gy);
    return hunter_row548(mode,gx,gy);
}
extern "C" bool meal519(void);
extern "C" unsigned ingredients542(void);
static bool meal_blank549(float gx,float gy,int count) {
    // The meal panel has eight physical rows even when the last page is short.
    return count>0 && count<8 && gx>=910 && gx<1256 &&
           gy>=98+36*count && gy<386;
}
static bool meal_skip542(){
    if(!g_town_ns || presence_in_quest() || !event_camera542() || prompt_active529() ||
       prompt_window_visible537() || visible_choice522()>=0 || menuptr_open())return false;
    uint64_t now=plat_now_ns(),seen=skip507.load();
    if(seen && now-seen<150*MS)return true;
    std::lock_guard<std::mutex> lock(menuFooter533Mutex);
    for(const auto &v:menuFooter533)
        if(v.seen && now-v.seen<150*MS && v.button==(1<<BTN_B) && v.y>600)return true;
    return false;
}
static int ingredient_hit542(float x,float y,float w,float h){
    float gx,gy;ingredient_point589(x,y,w,h,g_render_aspect,&gx,&gy);
    if(gx<907 || gx>1259 || gy<50 || gy>391)return -1;
    if(gy<98)return gx>=1108 && gx<=1146?8:gx>=1215?9:10;
    return gy<386?int((gy-98)/36):10;
}
static OutsideGuard529 outsideGuard529;
static void outside_update529(){
    int mode=quest428_mode(),page,row,editing;
    bool active=menuptr_open() || mode || prompt_active529() || visible_choice522()>=0 ||
        guide_info512() || hubak_touch510(&page,&row,&editing);
    uint64_t token=active?(menuptr_menu_id() ^ ((uint64_t)(mode+1)<<48)):0;
    if(prompt_active529())token^=0x4000000000000000ull|prompt_epoch529();
    if(visible_choice522()>=0)token^=0x2000000000000000ull|choice_epoch522();
    if(connection538()){active=true;token=0x5380000000000001ull;}
    if(hunter540()){
        active=true;token=0x5390000000000002ull;
    }
    if(detail_live541()==3 && !prompt_active529() && visible_choice522()<0){
        active=true;token=0x5410000000000003ull;
    }
    if(hubDetail571()){active=true;token=0x5710000000000001ull;}
    if(gender701() && !prompt_active529() && visible_choice522()<0 && !menuptr_choice513()){active=true;token=0x7010000000000001ull;}
    outsideGuard529.update(active?(token?token:1):0,SDL_GetTicksNS());
}
static bool outside_press529(const Finger &f,const char *key,unsigned frames){
    outside_update529();
    return outsideGuard529.permits(f.outside_epoch529,f.t0,SDL_GetTicksNS()) && host_input_press(key,frames);
}
static std::mutex primary525_lock;
static PrimaryTouch525 primary525;
extern "C" bool touch_primary_finger(float *u,float *v){
    if(!u || !v)return false;
    std::lock_guard<std::mutex> lock(primary525_lock);
    return primary525.sample(u,v);
}
static void record_primary525(const SDL_Event *e){
    std::lock_guard<std::mutex> lock(primary525_lock);
    if(e->type==SDL_EVENT_WINDOW_FOCUS_LOST || e->type==SDL_EVENT_WILL_ENTER_BACKGROUND){primary525.reset();return;}
    int kind=e->type==SDL_EVENT_FINGER_DOWN?PrimaryTouch525::DOWN:
        e->type==SDL_EVENT_FINGER_MOTION?PrimaryTouch525::MOVE:
        e->type==SDL_EVENT_FINGER_UP?PrimaryTouch525::UP:
        e->type==SDL_EVENT_FINGER_CANCELED?PrimaryTouch525::CANCEL:-1;
    if(kind>=0)primary525.event(kind,e->tfinger.touchID,e->tfinger.fingerID,e->tfinger.x,e->tfinger.y);
}
extern "C" bool departure_shape571(void);
extern "C" bool ldn_net_up(void);
// Resolve the actual user layout before interpreting an off-dialog contact as Back.
extern "C" uint64_t online_board_epoch715(void);
static bool online_board_detail715(float x,float y,float w,float h){
    float gx,gy;
    village_point512(x,y,w,h,g_render_aspect,&gx,&gy);
    return gx>=20 && gx<644 && gy>=144 && gy<533;
}
static int modalKey571(State &s,float x,float y){
    if(!reveal465 || !g_visible)return -1;
    Finger key{};
    key.ctl=hit(s.layout,x,y,s.w,s.h,&key.part,1.15f,false,s.menu,s.in_quest,false,control_profile(s));
    if(key.ctl<0)return -1;
    uint64_t mask=finger_buttons(key);
    return mask==B(BTN_A)?BTN_A:mask==B(BTN_B)?BTN_B:-1;
}
static bool outside_gender701(float x,float y,float w,float h){
    float gx,gy;
    village_point512(x,y,w,h,g_render_aspect,&gx,&gy);
    return !(gx>=8 && gx<=678 && gy>=144 && gy<=569) &&
           !(gx>=1040 && gx<=1270 && gy>=612 && gy<=704);
}
static bool gender_ready701(){
    return gender701() && !prompt_active529() && !menuptr_choice513() && visible_choice522()<0;
}
extern "C" unsigned return_map717(void);

extern "C" unsigned expedition_page703(void);
extern "C" void expedition_start703(unsigned);
extern "C" unsigned expedition_finish704(void);
extern "C" void expedition_end704(unsigned);
static bool expedition_hit703(float x,float y,float w,float h,bool finish=false){
    float gx,gy,m[4];menu433_map(24,false,m);
    gx=(1280*x/w-m[1])/m[0];gy=(720*y/h-m[3])/m[2];
    if(finish)return gx>=27 && gx<=365 && gy>=166 && gy<=201;
    return gx>=866 && gx<=1252 && gy>=50 && gy<=548;
}
static unsigned reward_tap702(float x,float y,float w,float h){
    unsigned page=reward_page538();
    if(!page || !reward_hit538(x,y,w,h) || prompt_window_visible537() ||
       prompt_active529() || visible_choice522()>=0 || menuptr_choice513() || saving533())return 0;
    return page;
}
static uint64_t confirmation700(){
    if(menuptr_choice513() || visible_choice522()>=0 || saving533())return 0;
    uint64_t id=settlement_epoch700();
    if(id)return id | (1ull<<63);
    return recruit_result_epoch();
}
extern "C" bool touch_event(const SDL_Event *e) {
    record_primary525(e);
    if (e->type != SDL_EVENT_FINGER_DOWN && e->type != SDL_EVENT_FINGER_MOTION && e->type != SDL_EVENT_FINGER_UP &&
        e->type != SDL_EVENT_FINGER_CANCELED)
        return false;
    TapAfterUnlock tap_after;  // (declared first: it runs after the lock is released)
    std::lock_guard<std::mutex> l(g_lock);
    State &s = g_s;
    Feedback561 feedback{s,tap_after};
    RewardReceipt receipt;
    if(reward_receipt_snapshot(&receipt)){
        if(e->type==SDL_EVENT_FINGER_UP){
            reward_receipt_snapshot(nullptr);
            reset_touch_input(s);
        }
        return true;
    }
    outside_update529();
    if(host_input_mouse_free()){
        reset_touch_input(s);
        return false; // Raw finger events continue to overlay_event, without synthetic duplicates.
    }
    // Consume the whole tap even if B closes the map before finger-up.
    static SDL_FingerID mapFinger744;
    static bool mapDown744;
    if(mapDown744 && mapFinger744==e->tfinger.fingerID && e->type!=SDL_EVENT_FINGER_DOWN){
        if(e->type!=SDL_EVENT_FINGER_MOTION)mapDown744=false;
        return true;
    }
    if(e->type==SDL_EVENT_FINGER_DOWN && !s.edit && !s.typing && !overlay_menu_open() &&
       !prompt_active529() && return_map717()){
        mapDown744=true;
        mapFinger744=e->tfinger.fingerID;
        host_input_press("B",3);
        fprintf(stderr, "[return744] map tap B\n");
        return true;
    }
    if (touch_loading_active() && !overlay_menu_open() && !prompt_active529() && !return_map717()) {
        zoneEvent557(s,e);
        return true;
    }
    ensure_loaded(s);
    bool classic = s.layout.style == STYLE_CLASSIC;
    uint64_t now = SDL_GetTicksNS();
    const uint64_t event_ns = e->tfinger.timestamp && e->tfinger.timestamp <= now
        ? e->tfinger.timestamp : now;
    s.last_ns = now, s.touched = true;
    SDL_Window *win = ui_window();
    int pw = 0, ph = 0;
    if (win) SDL_GetWindowSizeInPixels(win, &pw, &ph);
    if (pw <= 0 || ph <= 0) return true;
    s.w = (float)pw, s.h = (float)ph;
    float x = e->tfinger.x * s.w, y = e->tfinger.y * s.h;
    validate_bow_drag(s);
    Zones z = zones();
    if (!art_touch_enabled(s, z)) cancel_art_input(s);
    if (s.edit && !overlay_menu_open()) { edit_event(s, e, x, y); return true; }
    if (overlay_menu_open()) release_dpad(s), cancel_button_camera(s);
    if (overlay_menu_open() || s.menu || (!g_visible && !s.auto_wait && !hud_touch_active(s))) cancel_item_gestures(s);
    if (e->type == SDL_EVENT_FINGER_DOWN) {
        // Do not reclassify an ongoing radial swipe on a repeated DOWN.
        if(Finger *active=finger(s,e->tfinger.fingerID); active && (active->radial || active->kind==F_EDGE || active->kind==F_ARC543)) return true;
        Finger *f = nullptr;
        for (Finger &g : s.f)
            if (g.kind == F_NONE) { f = &g; break; }
        if (!f) return true;
        *f = {};
        f->id = e->tfinger.fingerID, f->x = f->x0 = x, f->y = f->y0 = y, f->t0 = now;
        f->adaptive_down_ns = event_ns;
        f->outside_epoch529=outsideGuard529.epoch;
        f->slide_start_update = combowin_input_updates();
        f->aim_down_update = f->slide_start_update;
        if (overlay_menu_open()) {
            f->kind = F_MENU;
            bool other = false;
            for (Finger &g : s.f)
                if (&g != f && g.kind == F_MENU && g.part) other = true;
            f->part = !other;  // (the menu's mouse: the first finger only)
            if (f->part) to_menu(e);
            return true;
        }
        if (!s.edit && !s.typing && delivery_active770()) {
            float gx,gy;
            village_point512(x,y,s.w,s.h,g_render_aspect,&gx,&gy);
            int row = delivery_hit770(gx,gy);
            fprintf(stderr,"[Xth] delivery771 down %.1f %.1f row=%d\n",gx,gy,row);
            if (row >= 0) {
                f->kind = F_QBACK;
                f->ctl = 771;
                f->simple_mode = row;
                f->btn = delivery_epoch771();
                for (const auto &other:s.f)
                    if (&other != f && other.kind == F_QBACK && other.ctl == 771) f->done=true;
                return true;
            }
            if (row == -1) return true;
        }
        if(!s.edit && !s.typing && !padHit465(x,y,s.w,s.h) && !prompt_active529() && visible_choice522()<0){
            unsigned end=expedition_finish704();
            unsigned page=end?end:expedition_page703();
            if(page && expedition_hit703(x,y,s.w,s.h,end!=0)){
                Geo gear=place(s.layout,C_SETTINGS,s.w,s.h);
                if(hideGear434 || !(g_visible || g_gear_only || hidePlay567) ||
                   hypotf(x-gear.c.x,y-gear.c.y)>std::max(gear.r,gear.r*.6f+.04f*s.h)){
                    f->kind=F_QBACK;f->ctl=end?704:703;f->btn=page;return true;
                }
            }
        }
        // A live reward grid takes precedence over a lingering settlement cursor.
        if(!s.edit && !s.typing && !reveal465 && !padHit465(x,y,s.w,s.h)){
            unsigned page=reward_tap702(x,y,s.w,s.h);
            if(page){
                Geo gear=place(s.layout,C_SETTINGS,s.w,s.h);
                bool onGear=!hideGear434 && (g_visible || g_gear_only || hidePlay567) &&
                    hypotf(x-gear.c.x,y-gear.c.y)<=std::max(gear.r,gear.r*.6f+.04f*s.h);
                if(!onGear){
                    f->kind=F_QBACK;f->ctl=36;f->btn=page;return true;
                }
            }
        }
        uint64_t result = confirmation700();
        if (result && !s.edit && !s.typing && !menuptr_choice513()) {
            f->kind = F_CONFIRM700;
            f->btn = result;
            // A tap anywhere advances. Preserve the two icon drag handles.
            if (padHit465(x,y,s.w,s.h)) f->part = 1;
            else if (!hideGear434 && (g_visible || g_gear_only || hidePlay567)) {
                Geo gear = place(s.layout,C_SETTINGS,s.w,s.h);
                if (hypotf(x-gear.c.x,y-gear.c.y) <= std::max(gear.r,gear.r*.6f+.04f*s.h))
                    f->part = 2;
            }
            return true;
        }
        // Own special gestures before generic outside/back and virtual buttons.
        if(!s.edit && !s.typing && !prompt_active529() && visible_choice522()<0 &&
           !menuptr_choice513() && !padHit465(x,y,s.w,s.h)){
            int mode587=quest428_mode();
            if(mode587==25){
                f->kind=F_QBACK;f->part=25;f->ctl=15;
                f->btn=y*720/s.h>=565 && 640+(x-s.w*.5f)*720/s.h<445?1:2;
                f->simple_mode=0;f->swipe=x;return true;
            }
            if(keeper480_ready()){
                int group=cart587(x,y,s.w,s.h,g_render_aspect);
                if(group>=0){
                    f->kind=F_QBACK;f->part=24;f->ctl=20;f->simple_mode=group;return true;
                }
            }
            if(meld_ready524()){
                int stage=meld_stage526_get(),hit=box587(stage,x,y,s.w,s.h);
                if(hit!=-1){
                    f->kind=F_QBACK;f->ctl=29;f->part=587;f->btn=stage;f->simple_mode=hit;return true;
                }
            }
        }
        if(!s.edit && !s.typing && !prompt_active529() && !padHit465(x,y,s.w,s.h)){
            int panel=keeper_panel585();
            int hit=keeperHit585(panel,x,y,s.w,s.h,g_render_aspect);
            if(hit>=0){
                f->kind=F_KEEP585;f->ctl=hit;f->part=panel;f->btn=menuptr_menu_id();
                return true;
            }
        }
        if(!s.edit && !s.typing && language567_active()){
            f->kind=F_LANG567;
            f->ctl=languageHit567(x,y,s.w,s.h,g_render_aspect);
            return true;
        }
        if(!s.edit && !s.typing && options567_active() && !prompt_active529() && !menuptr_choice513()){
            if(menu_touch_begin(s,*f,e))return true;
            f->kind=F_MENU;f->part=0;
            float gx,gy;
            if(host_input_menu_point(e->tfinger.x,e->tfinger.y,&gx,&gy) && (gx<820 || gx>1260 || gy>399 || gy<45)){
                f->kind=F_TAP504;f->ctl=BTN_B;f->part=567;
            }
            return true;
        }
        if(!s.edit && !s.typing && !options567_active() && touch_show_setting(TB_PAD_ICON) && padHit465(x,y,s.w,s.h)){
            f->kind=F_PAD567;f->part=hidden465();return true;
        }
        if(!s.edit && !s.typing && (!hidden465() || reveal465 || (s.in_quest && padTap554.load() && !prompt_active529())) && !hideGear434 && (g_visible || g_gear_only || hidePlay567)){
            Geo gear=place(s.layout,C_SETTINGS,s.w,s.h);
            if(hypotf(x-gear.c.x,y-gear.c.y)<=std::max(gear.r,gear.r*.6f+.04f*s.h)){
                gearTap562.store(now);
                f->kind=gearSlide562.load()>0.f?F_MENU:F_BUTTON;f->ctl=C_SETTINGS;return true;
            }
        }
        if(!s.edit && !s.typing && !hideGear434 && (g_visible || g_gear_only) &&
           (reveal465 || (!hidden465() && g_visible)) && gearSlide562.load()>0.f){
            Geo gear=place(s.layout,C_SETTINGS,s.w,s.h);
            float slop=std::max(1.22f*gear.r,gear.r*.6f+.04f*s.h);
            if(hypotf(x-gear.c.x,y-gear.c.y)<=slop &&
               !padHit465(x,y,s.w,s.h)){
                gearTap562.store(now);
                f->kind=F_MENU;f->part=0;
                return true;
            }
        }
        if(!s.edit && !s.typing && (prompt_active529() || visible_choice522()>=0)){
            const bool prompt=prompt_active529();
            float gx,gy;village_point512(x,y,s.w,s.h,g_render_aspect,&gx,&gy);
            int row=prompt?prompt_hit529(gx,gy):choice_hit522(x,y,s.w,s.h,g_render_aspect);
            int key=modalKey571(s,x,y);
            if(row>=0 || key>=0){
                f->kind=F_QBACK;f->btn=prompt?prompt_epoch529():choice_epoch522();
                if(row>=0){f->ctl=prompt?33:28;f->simple_mode=row;}
                else {
                    f->ctl=47;f->part=prompt;f->simple_mode=key;
                    tap_due(B(key));
                }
                for(const auto &other:s.f)if(&other!=f && other.kind==F_QBACK &&
                    (other.ctl==28 || other.ctl==33 || other.ctl==47))f->done=true;
                return true;
            }
        }
        if(stick_begin621(s,*f,x,y))return true;
        if(guard_begin622(s,*f,x,y))return true;
        if(!s.edit && !s.typing && hubDetail571() && hubOutside571(x,y,s.w,s.h)){
            int part=0;
            if(!reveal465 || hit(s.layout,x,y,s.w,s.h,&part,1.15f,false,s.menu,s.in_quest,false,control_profile(s))<0){
                f->kind=F_QBACK;f->ctl=48;return true;
            }
        }
        if(!s.edit && !s.typing && prompt_active529() &&
           (touch_loading_active() || save_shape542() || results538())){
            float gx,gy;village_point512(x,y,s.w,s.h,g_render_aspect,&gx,&gy);
            f->kind=F_QBACK;f->ctl=33;f->part=542;f->btn=prompt_epoch529();
            f->simple_mode=prompt_hit529(gx,gy);return true;
        }
        if(!s.edit && !s.typing && !reveal465 && !padHit465(x,y,s.w,s.h) &&
           !prompt_active529() && visible_choice522()<0){
            if(weapon_guide559() && !prompt_window_visible537()){
                float gx,gy;
                if(host_input_menu_point(e->tfinger.x,e->tfinger.y,&gx,&gy) &&
                   gx>=0 && gx<915 && gy>=0 && gy<=576){
                    f->kind=F_QBACK;f->ctl=46;return true;
                }
            }
            if(meal_skip542()){f->kind=F_QBACK;f->ctl=42;return true;}
            if(meal519() && detail_live541()!=3 && menuptr_pages()>1 && !prompt_window_visible537()) {
                float gx,gy;
                if(host_input_menu_point(e->tfinger.x,e->tfinger.y,&gx,&gy) &&
                   meal_blank549(gx,gy,menuptr_rows())) {
                    f->kind=F_QBACK;f->ctl=45;f->btn=menuptr_menu_id();
                    for(const Finger &other:s.f)if(&other!=f &&
                       (other.kind==F_GAME_MENU || (other.kind==F_QBACK && other.ctl==45)))f->done=true;
                    return true;
                }
            }
            unsigned lr=ingredients542();
            if(lr && detail_live541()!=3){
                int row=ingredient_hit542(x,y,s.w,s.h);
                if(row>=0){
                    f->kind=F_QBACK;f->ctl=43;f->btn=lr;f->simple_mode=row;
                    f->slide_buttons=menuptr_menu_id();return true;
                }
            }
        }
        if(!s.edit && !s.typing && g_visible && !hideGear434 &&
           (reveal465 || !hidden465()) && !padHit465(x,y,s.w,s.h)){
            Geo gear=place(s.layout,C_SETTINGS,s.w,s.h);
            if(hypotf(x-gear.c.x,y-gear.c.y)<=gear.r){
                gearTap562.store(now);f->kind=F_BUTTON;f->ctl=C_SETTINGS;return true;
            }
        }
        if(!s.edit && !s.typing && !reveal465 && !rotation434 && !prompt_active529() &&
           visible_choice522()<0 && !padHit465(x,y,s.w,s.h)){
            int kind=detail_live541();
            if(kind && detail_hit541(kind,x,y,s.w,s.h)){
                f->kind=F_QBACK;f->ctl=41;f->part=kind;return true;
            }
        }
        if(!s.edit && !s.typing && !reveal465 && !prompt_window_visible537() &&
           !prompt_active529() && visible_choice522()<0){
            unsigned empty=reward_empty539();
            if(empty && finish_hit539(x,y,s.w,s.h)){
                f->kind=F_QBACK;f->ctl=38;f->btn=empty;return true;
            }
            if(!padHit465(x,y,s.w,s.h) && advance539()){
                f->kind=F_QBACK;f->ctl=39;f->slide_buttons=reward_last538();return true;
            }

        }
        if(!s.edit && !s.typing && !reveal465){
            int footer=menu_footer_hit533(x,y,s.w,s.h);
            if(footer>=0){f->kind=F_QBACK;f->ctl=34;f->btn=footer;f->slide_buttons=menuptr_menu_id();return true;}
        }
        if(!s.edit && !s.typing && !reveal465 && !prompt_active529() &&
           !prompt_window_visible537() && visible_choice522()<0 && detail_live541()!=3 &&
           !padHit465(x,y,s.w,s.h)) {
            int mode=hunter_mode548();
            int hit=mode?hunter_hit548(mode,x,y,s.w,s.h):-1;
            if(hit!=-1) {
                f->kind=F_QBACK;f->ctl=44;f->part=mode;f->simple_mode=hit;
                f->btn=hunter_epoch_get548();return true;
            }
        }
        if(!s.edit && !s.typing && prompt_active529() && !padHit465(x,y,s.w,s.h) && !reveal465){
            float gx,gy;village_point512(x,y,s.w,s.h,g_render_aspect,&gx,&gy);
            f->kind=F_QBACK;f->ctl=33;f->btn=prompt_epoch529();f->simple_mode=prompt_hit529(gx,gy);
            return true;
        }
        if(!s.edit && !s.typing && !reveal465 && !padHit465(x,y,s.w,s.h)){
            int ctl=connection538() && connection_out538(x,y,s.w,s.h)?37:
                    hunter540() && hunter_out540(x,y,s.w,s.h)?40:0;
            if(ctl){
                f->kind=F_QBACK;f->ctl=ctl;return true;
            }
        }
        if(!s.edit && !s.typing && !reveal465 && outsideGuard529.token &&
           !outsideGuard529.permits(f->outside_epoch529,f->t0,now) &&
           !padHit465(x,y,s.w,s.h) && outside494(x,y,s.w,s.h)){
            f->kind=F_MENU;return true;
        }
        if(!s.edit && !s.typing && visible_choice522()>=0 && !reveal465 && !padHit465(x,y,s.w,s.h)){
            f->kind=F_QBACK;f->ctl=28;f->btn=choice_epoch522();
            f->simple_mode=choice_hit522(x,y,s.w,s.h,g_render_aspect);
            for(const auto &other:s.f)if(&other!=f && other.kind==F_QBACK && other.ctl==28)f->done=true;
            return true;
        }
        if(!s.edit && !s.typing && !reveal465 && palico_active527()){
            int footer=palico_footer_hit528(x,y,s.w,s.h);
            if(footer>=0){f->kind=F_QBACK;f->ctl=32;f->btn=footer;f->part=palico_epoch_get527();return true;}

            float gx,gy;
            if(host_input_menu_point(e->tfinger.x,e->tfinger.y,&gx,&gy)){
                int cell=-1,arrow=0;
                uint32_t lr=palico_hit527(gx,gy,&cell,&arrow);
                int swatch=palico_color527()?menuptr_pigment_cell(gx,gy):-1;
                if(swatch>=0){
                    f->kind=F_QBACK;f->ctl=31;f->btn=palico_epoch_get527();f->simple_mode=swatch;
                    return true;
                }
                const auto pane=palico_three_pages711()?palico_paging_pane711(gx,gy):PALICO_PAGING_NONE;
                if(lr || pane!=PALICO_PAGING_NONE){
                    f->kind=F_QBACK;f->ctl=30;f->btn=lr;f->part=palico_epoch_get527();
                    f->slide_buttons=pane;
                    f->simple_mode=cell;f->step_at=arrow;return true;
                }
            }
        }
        if(!s.edit && !s.typing && !reveal465 && meld_ready524() && !padHit465(x,y,s.w,s.h)){
            float gx,gy;
            f->kind=F_QBACK;f->ctl=29;f->btn=meld_stage526_get();
            f->simple_mode=host_input_menu_point(e->tfinger.x,e->tfinger.y,&gx,&gy)?meld_hit526((int)f->btn,gx,gy):-1;
            return true;
        }
        if(!s.edit && !s.typing && !presence_in_quest()){
            int quantityMode524=quest428_mode();
            int panel520=(quantityMode524==11 || quantityMode524==21)?3:quantity_panel520();
            uint64_t quantity=menuptr_quantity476();
            float qx,qy;
            if(quantity && !reveal465 && !menuptr_choice513() && !menuptr_dialogue518() && host_input_menu_point(e->tfinger.x,e->tfinger.y,&qx,&qy) &&
               count_hit520(panel520,qx,qy)){
                f->kind=F_QBACK;f->ctl=19;f->part=quest428_mode();f->swipe_y=y;
                f->simple_mode=0;f->slide_buttons=quantity;return true;
            }
            if(panel520 && quantity && !reveal465 && !padHit465(x,y,s.w,s.h)){
                int button=footer444_hit(x,y,s.w,s.h);
                if(button>=0){f->kind=F_QBACK;f->ctl=8;f->btn=button;return true;}
                f->kind=F_QBACK;f->ctl=26;f->slide_buttons=quantity;return true;
            }
            unsigned list=menuptr_list518();
            bool dialogue=menuptr_dialogue518();
            if((list || dialogue) && !padHit465(x,y,s.w,s.h) && !reveal465){
                int footer=footer444_hit(x,y,s.w,s.h);
                if(footer>=0){f->kind=F_QBACK;f->ctl=8;f->btn=footer;return true;}
                if(menu_touch_begin(s,*f,e))return true;
                if(swipe_blank520(list,menuptr_pages(),dialogue,outside_menu518(x,y,s.w,s.h,list))){
                    f->kind=F_QBACK;f->ctl=27;f->btn=menuptr_menu_id();return true;
                }
                if(outside_menu518(x,y,s.w,s.h,list)){
                    f->kind=F_QBACK;f->ctl=25;f->btn=list;f->slide_buttons=menuptr_menu_id();
                }else f->kind=F_MENU;
                return true;
            }
            int left=left_guide_hit516(x,y,s.w,s.h);
            if(left>=0){f->kind=F_QBACK;f->ctl=24;f->btn=left;f->part=3;return true;}
            if(menuptr_town_modal512()){
                if(menu_touch_begin(s,*f,e))return true;
                if(modal_outside512(x,y,s.w,s.h)){
                    f->kind=F_QBACK;f->ctl=24;f->btn=BTN_B;f->part=2;
                }else f->kind=F_MENU;
                return true;
            }
            int button=guide_hit512(x,y,s.w,s.h);
            if(button>=0 && !connection538()){f->kind=F_QBACK;f->ctl=24;f->btn=button;return true;}
            if(guide_info512()){
                if(info_outside512(x,y,s.w,s.h)){
                    f->kind=F_QBACK;f->ctl=24;f->btn=BTN_B;f->part=1;
                }else if(!menu_touch_begin(s,*f,e))f->kind=F_MENU;
                return true;
            }
        }
        if(!s.edit && !s.typing && gender_ready701() && !padHit465(x,y,s.w,s.h) && outside_gender701(x,y,s.w,s.h)){
            f->kind=F_APPEAR445;f->part=701;
            for(auto &g:s.f)if(&g!=f && g.kind!=F_NONE){f->done=true;if(g.kind==F_APPEAR445)g.done=true;}
            return true;
        }
        if(!s.edit && !s.typing && !reveal465 && title_screen506()){
            f->kind=F_TAP504;f->ctl=BTN_A;return true;
        }
        if(!s.edit && !s.typing && !reveal465 && town_touch504()){
            // Guide buttons are matched to their visible native glyph above.
            if(x<s.w*.5f){f->kind=F_TOWN504;return true;}
            if(menu_touch_begin(s,*f,e))return true;
            f->kind=F_TAP504;f->ctl=BTN_A;return true;
        }
        bool auto465=!s.typing && hidden465();
        int part465=0;
        bool usePad465=(auto465 && reveal465 || menuptr_world614() && g_visible) && hit(s.layout,x,y,s.w,s.h,&part465,1.22f,
            classic && !floating_stick_enabled(s),s.menu,s.in_quest,false,control_profile(s))>=0;
        int hp512,hr512,he512;
        if(!usePad465 && !s.edit && !s.typing && hubak_touch510(&hp512,&hr512,&he512)){
            float gx,gy;village_point512(x,y,s.w,s.h,g_render_aspect,&gx,&gy);
            if(gx>=775 && gx<=1260 && gy>=50 && gy<=540 && (!he512 || (hr512==0 && gy>=101 && gy<137))){
                f->kind=F_QBACK;f->ctl=23;
                f->simple_mode=he512?-3:village_hub_hit512(gx,gy,hp512);
                f->swipe=x;
                return true;
            }
        }
        // Style help and style list have independent panel placement. Capture
        // their visible regions before generic outside cancellation.
        if(!usePad465 && !s.edit && !s.typing && menuptr_style462()){
            float unit=fminf(s.w/1280.f,s.h/720.f);
            float gy=y/unit;
            float right=(x-s.w)/unit;
            float left=(x-s.w*.5f)/unit;
            if(right>=-522 && right<=-126 && gy>=48 && gy<=341){
                f->kind=F_GAME_MENU;f->part=499;f->btn=menuptr_menu_id();
                f->ctl=gy>=98 && gy<330 ? int((gy-98)/38.5f) : -1;
                return true;
            }
            if(left>=-450 && left<=238 && gy>=48 && gy<=387){
                f->kind=F_QBACK;f->part=15;f->ctl=10;
                f->btn=gy<101 && left>=45 ? (left<126?0:1):2;
                return true;
            }
        }
        bool title497=!s.edit && !s.typing && menuptr_title_menu();
        if(title497 && !usePad465){
            f->kind=F_GAME_MENU;
            f->part=497;
            f->btn=menuptr_menu_id();
            f->ctl=title497_hit(x,y,s.w,s.h,g_render_aspect);
            for(const Finger &other:s.f)
                if(&other!=f && other.kind==F_GAME_MENU)f->done=true;
            return true;
        }
        if(!usePad465 && !s.edit && !s.typing && !reveal465 && !prompt_window_visible537() &&
           !menuptr_choice513() && visible_choice522()<0 && online_board_detail715(x,y,s.w,s.h)){
            if(uint64_t page=online_board_epoch715()){
                f->kind=F_QBACK;f->ctl=715;f->btn=page;return true;
            }
        }
        // All known menu targets win over the generic outside-panel handler.
        // Frontend empty space is swallowed as well, since it has no panel frame.
        if(!usePad465 && !s.edit && !s.typing && menuptr_frontend()){
            if(menu_touch_begin(s,*f,e))return true;
            if(menuptr_frontend()){f->kind=menuptr_back507()?F_TAP504:F_MENU;f->ctl=BTN_B;return true;}
        }
        if(!title497 && !s.edit && !s.typing && keeper483_finish_ready() && finish486_hit(x,y,s.w,s.h)){
            f->kind=F_QBACK;f->part=24;f->ctl=21;return true;
        }
        // Resolve live menu targets before considering outside-panel dismissal.
        // An unrecognised point must never become B before the page handlers run.
        if(!usePad465 && !s.edit && !s.typing){
            float gx,gy;
            if(host_input_menu_point(e->tfinger.x,e->tfinger.y,&gx,&gy)){
                menuptr_focus_point494(gx,gy);
                if(menuptr_hit(gx,gy)>=0 && menu_touch_begin(s,*f,e))return true;
            }
        }
        if(!usePad465 && !s.edit && !s.typing && menuptr_rename_done501()){
            float gx,gy;
            if(host_input_menu_point(e->tfinger.x,e->tfinger.y,&gx,&gy) &&
               !(gx>=22 && gx<=406 && gy>=40 && gy<=358)){
                f->kind=F_QBACK;f->ctl=22;f->part=501;return true;
            }
        }
        if(!usePad465 && !s.edit && !s.typing && !menuptr_frontend() &&
           hidden465() && outside494(x,y,s.w,s.h)){
            f->kind=F_QBACK;f->ctl=22;f->slide_buttons=menuptr_menu_id();
            f->part=menuptr_rename_done501()?501:0;
            return true;
        }
        if(!usePad465){
        float model_x,model_y;
        // Equipment uses PLUS even for rotation. Keep both fingers in the
        // same session when the equipment cursor disappears in camera view.
        int modelMode=quest428_mode();
        for(const auto &other:s.f)
            if(other.kind==F_APPEAR445 && other.part==6)modelMode=6;
        bool equipmentModel=modelMode==6 && equipmentHit434(6,x,y,s.w,s.h)==5;
        // Charms have an unscaled list. On the box menu, stay to the
        // right of the expanded submenu so its rows remain clickable.
        uint64_t now457=SDL_GetTicksNS();
        bool plusHint=plus457 && now457-plus457.load()<180*MS;
        bool stickHint=stick457 && now457-stick457.load()<180*MS;
        float logicalX=640+(x-s.w*.5f)*720.f/s.h,logicalY=y*720.f/s.h;
        uint64_t quantity476=menuptr_quantity476();
        float quantityX476=0,quantityY476=0;
        bool quantityPoint476=host_input_menu_point(e->tfinger.x,e->tfinger.y,&quantityX476,&quantityY476);
        if(!s.edit && !s.typing &&
           ((modelMode==23 && logicalX>=0 && logicalX<640) ||
            (quantity476 && quantityPoint476 && quantityX476>=420 && quantityX476<=910 &&
             quantityY476>=175 && quantityY476<=380))){
            f->kind=F_QBACK;f->ctl=19;f->part=modelMode;f->swipe_y=y;
            f->simple_mode=0;f->slide_buttons=quantity476;return true;
        }
        float pageX459=0,pageY459=0;
        if(!s.edit && !s.typing && modelMode==13){
            int pane=host_input_menu_point(e->tfinger.x,e->tfinger.y,&pageX459,&pageY459)?
                presetPane463(pageX459,pageY459):0;
            if(pane){
                f->kind=F_QBACK;f->part=13;f->ctl=pane==2?3:4;
                f->btn=menuptr_menu_id();return true;
            }
            f->outside463=true;
            for(auto &g:s.f)if(&g!=f && g.kind!=F_NONE){
                g.outside463=false;f->outside463=false;
            }
        }
        // The style description has L/R pages even when the style list has one page.
        if(!s.edit && !s.typing && modelMode==15 && menuptr_style462() &&
           host_input_menu_point(e->tfinger.x,e->tfinger.y,&pageX459,&pageY459) &&
           pageX459>=14 && pageX459<=654 && pageY459>=54 && pageY459<=370){
            f->kind=F_QBACK;f->part=15;f->ctl=10;
            f->btn=pageY459<103 && pageX459>=468 && pageX459<=625 ? (pageX459<550?0:1):2;
            return true;
        }
        bool leftPage459=!s.edit && !s.typing && menuptr_pages()>1 &&
            (modelMode==15 || modelMode==11 || modelMode==21) &&
            host_input_menu_point(e->tfinger.x,e->tfinger.y,&pageX459,&pageY459) &&
            pageX459>=10 && pageX459<=418 && pageY459>=48 && pageY459<535;
        if(leftPage459){
            f->kind=F_QBACK;f->ctl=4;f->part=modelMode;f->btn=menuptr_menu_id();return true;
        }
        bool central457=logicalX>=424 && logicalX<850 && logicalY>=54 && logicalY<580;
        bool hintModel=(plusHint || stickHint) && central457 && modelMode!=5 && modelMode!=6 &&
            modelMode!=7 && modelMode!=15 && modelMode!=10 && modelMode!=22 && modelMode!=24 && modelMode!=25 && !is_quest_counter(modelMode) && !s.in_quest;
        bool artModel=modelMode==15 && central457 && !(logicalY<104 && logicalX<620);
        bool boxDirect=(modelMode==11 || modelMode==12 || modelMode==21 || modelMode==18) && central457;
        bool recipeModel=modelMode==21 && menuptr_box_recipe() &&
            host_input_menu_point(e->tfinger.x,e->tfinger.y,&model_x,&model_y) &&
            model_x>=420 && model_x<856 && model_y>=48 && model_y<580;
        if(!s.edit && !s.typing && !plusHint && (recipeModel || (hintModel && stickHint && !artModel && !boxDirect && modelMode!=14 && modelMode!=16))){
            // Left-stick X only. A second touch must not toggle PLUS here.
            f->kind=appearance445_count(s)?F_MENU:F_APPEAR445;
            f->part=0;
            return true;
        }
        bool charmModel=modelMode==19 && host_input_menu_point(e->tfinger.x,e->tfinger.y,&model_x,&model_y)
            && model_x>=420 && model_x<850 && model_y>=50 && model_y<526;
        bool boxModel=modelMode==5 && host_input_menu_point(e->tfinger.x,e->tfinger.y,&model_x,&model_y)
            && model_x>=315 && model_x<890 && model_y>=50 && model_y<510 &&
            !(model_x<580 && model_y>=190 && menuptr_hit(model_x,model_y)>=0);
        if(!s.edit && !s.typing && !rotation434 && (equipmentModel || charmModel || boxModel || artModel || boxDirect || hintModel ||
           (modelMode!=6 && appearance_model_mode(modelMode) &&
           host_input_menu_point(e->tfinger.x,e->tfinger.y,&model_x,&model_y) &&
           appearance_model_area(model_x,model_y)))){
            f->kind=F_APPEAR445;f->part=(charmModel || (hintModel && plusHint && !stickHint && !artModel && !boxDirect && modelMode!=14 && modelMode!=16))?6:modelMode;
            Finger *a=nullptr,*b=nullptr;
            if(appearance445_count(s,&a,&b)>=2){appearance445_distance=hypotf(a->x-b->x,a->y-b->y);appearance446_center=(a->y+b->y)*.5f;zoomFrames=verticalFrames=rotateFrames=0;appearance446_vertical=0;a->btn=0;b->btn=0;a->swipe=b->swipe=0;}
            return true;
        }
        if(!s.typing && modelMode==25){
            f->kind=F_QBACK;f->part=25;f->ctl=15;
            f->btn=logicalY>=565 && logicalX<445?1:2;
            f->simple_mode=0;f->swipe=x;
            return true;
        }
        int footer_button=(!s.edit && !s.typing)?footer444_hit(x,y,s.w,s.h):-1;
        if(footer_button>=0){f->kind=F_QBACK;f->ctl=8;f->btn=footer_button;return true;}
        float gx, gy;
        if (!s.typing && mix_pause_point(e->tfinger.x, e->tfinger.y, s.w, s.h, &gx, &gy) && menuptr_mix_pause_at(gx, gy)) {
            f->kind = F_MENU, f->part = 0;  // Stop on DOWN; consume this whole finger without native A/B or a release tap.
            return true;
        }
        if (!s.edit && !s.typing && (quest428_mode() || rotation434)) {
            int mode=quest428_mode();
            float mx,my;
            bool mapped=host_input_menu_point(e->tfinger.x,e->tfinger.y,&mx,&my);
            if(mapped && mode==24)menuptr_focus_point494(mx,my);
            if(mode==24){
                if(keeper483_finish_ready() && mapped && mx>=27 && mx<363 && my>=168 && my<200){
                    f->kind=F_QBACK;f->part=24;f->ctl=21;return true;
                }
                if(keeper480_ready() && mapped && mx>=836 && mx<880 && my>=88 && my<454){
                    f->kind=F_QBACK;f->part=24;f->ctl=20;
                    f->simple_mode=my<208?0:my<332?1:2;
                    return true;
                }
                if(keeper480_ready())keeper480_cancel();
                if(mapped && keeper472_kind()>=0 && mx>=422 && mx<808 && my>=48 && my<515){
                    f->kind=F_QBACK;f->part=24;f->ctl=18;f->simple_mode=slot472(mx,my);
                    return true;
                }
                unsigned active470=keeper470_training()?0x967514:keeper470_transfer()?0x966238:keeper466_cursor();
                int special=mapped?keeper468_action(active470,keeper468_quantity(),mx,my):0;
                if(special){
                    f->kind=F_QBACK;f->part=24;f->ctl=special==1?19:16;f->btn=special;
                    if(special==1){f->simple_mode=0;f->slide_buttons=menuptr_quantity476();}
                    f->swipe_y=y;return true;
                }
                f->kind=F_QBACK;f->part=24;f->ctl=15;
                f->btn=mapped?swipeZone466(keeper466_cursor(),mx,my):0;
                f->slide_buttons=menuptr_menu_id();
                f->simple_mode=mapped?menuptr_hit(mx,my):MENUPTR_NONE;
                return true;
            }
            if(mode==13){
                int button=equipmentHit434(mode,x,y,s.w,s.h);
                if(button){f->kind=F_EQUIP434;f->ctl=button;f->part=13;return true;}
                f->kind=F_QBACK;f->ctl=12;f->part=13;return true;
            }
            if(mode==17){
                f->kind=F_QBACK; f->part=mode; f->ctl=6;
                for(const auto &other:s.f)
                    if(&other!=f && other.kind==F_QBACK && other.ctl==6) f->part=0;
                return true;
            }
            if(mode==15 && mapped && my>=54 && my<103 && mx>=468 && mx<=625){
                f->kind=F_QBACK;f->part=mode;f->ctl=10;f->btn=mx<550?0:1;return true;
            }
            int decor=mode==14 && mapped?decoration454_hit(mx,my):-1;
            if(decor>=0){
                f->kind=F_QBACK;f->ctl=9;f->part=mode;f->btn=decor;return true;
            }
            int swatch = (mode==16 || mode==18) && mapped ? menuptr_pigment_cell(mx,my) : -1;
            if(swatch>=0){
                f->btn=swatch;
                f->kind=F_QBACK; f->part=mode; f->ctl=7;
                return true;
            }
            // The left comparison panel can change geometry while the same box stays open.
            if(mode==6 && mapped && mx>=856 && mx<1266 && my>=48 && my<501){
                f->kind=F_QBACK;f->ctl=17;f->part=6;f->btn=menuptr_menu_id();
                f->step_at=detail433(6,mx,my);
                return true;
            }
            // On 16:9 the last grid column extends into the edge strip.
            bool grid455=mapped && (mode==12 || mode==6 || mode==21) &&
                mx>=880 && mx<1240 && my>=100 && my<460 && menuptr_cols()==10;
            bool paged458=mapped && mx>=850 && mx<1266 && my>=52 && my<535 &&
                mode!=23 && mode!=2 && mode!=10 && menuptr_pages()>1 && !menuptr_slider_open();
            if(grid455 || paged458){
                f->kind=F_QBACK;f->ctl=4;f->part=mode;f->btn=menuptr_menu_id();
                return true;
            }
            if(x>=s.w*.95f){
                f->kind=F_QBACK;f->ctl=5;f->part=mode;
                return true;
            }
            int area=equipmentHit434(mode,x,y,s.w,s.h);
            if(area || rotation434){
                for(auto &g:s.f)if(g.kind==F_EQUIP434){f->kind=F_MENU;return true;}
                if(rotation434){f->kind=F_MENU;return true;}
                f->kind=F_EQUIP434;f->part=mode;f->ctl=area;
                f->btn=area==4?menuptr_menu_id():0;
                tap_due(gesture_key(F_EQUIP434,area));return true;
            }
            int page=mapped?page435(mode,x,mx,my,s.w,s.h):0;
            if(page){f->kind=F_QBACK;f->ctl=page;f->part=mode;return true;}
            bool outside=mapped ? counter_outside(mode,x,mx,my,s.w,s.h) : is_quest_counter(mode);
            if(mapped && (mode==3 || mode==8) && my>=132 && my<=540){
                float aspect=g_render_aspect>0?g_render_aspect:float(s.w)/s.h;
                float height=fminf(s.h,s.w/aspect);
                float span=fminf(aspect,fmaxf(16.f/9,g_ui_anchor_aspect))*height;
                float left=(x-(s.w-span)*.5f)/(height/720.f);
                if((mode==3 && left>=12 && left<=648) || (mx>=714 && mx<=1328)){
                    f->kind=F_QBACK;f->part=mode;
                    f->ctl=(mode==3 && left>=12 && left<=648)?3:4;
                    f->btn=menuptr_menu_id();
                    return true;
                }
            }
            if((outside && (is_quest_counter(mode) || mode==2 || mode==10)) || !menu_touch_begin(s,*f,e)){
                f->kind=F_QBACK; f->part=outside?mode:0;
                for(Finger &other:s.f) if(&other!=f && other.kind!=F_NONE){
                    f->part=0;
                    if(other.kind==F_QBACK)other.part=0;
                }
            }
            return true;
        }
        }
        if (!g_visible && !s.auto_wait && !hud_touch_active(s)) {
            int part = 0;
            if (g_gear_only && hit(s.layout, x, y, s.w, s.h, &part, 1.22f, false, s.menu, s.in_quest, false) == C_SETTINGS) {
                f->kind = F_BUTTON, f->ctl = C_SETTINGS, f->part = part;  // (a tap opens the menu, as when they show)
                gearTap562.store(now);tap_due(control_key(C_SETTINGS,part));
                return true;
            }
            if (menu_touch_begin(s, *f, e)) return true;
            if (art_touch_begin(s, *f, z, x, y)) return true;
            f->kind = F_CAMERA;  // (hidden: a drag still turns the camera)
            return true;
        }
        // Give a visible native menu cell its touch before overlapping HUD controls.
        // Revealing the virtual pad explicitly keeps the pad's own priority.
        if(!usePad465 && !s.edit && !s.typing && menu_touch_begin(s,*f,e))return true;
        // Binding the native selection takes priority over enlarged attack hitboxes.
        if(config_live_touch_hud()==HUD_WHEEL && hud_touch_active(s) && s.wheel_binding>=0 &&
           !s.pad_wheel && zone_rect(z,TZ_ITEM,s.w,s.h).in(x,y)){
            itembar_touch_cancel();s.item_arrow_source=false;
            f->kind=F_ITEM;return true;
        }
        // Reserve the arc before HUD rows, enlarged button hits, sticks and camera.
        // Preserve a direct hit on the attack keys if a small custom arc overlaps them.
        if(arcEnabled543(s) && arcAt543(s.layout,s.w,s.h,x,y)) {
            int part545=0;
            int key545=hit(s.layout,x,y,s.w,s.h,&part545,1.f,false,false,true,false,control_profile(s));
            if(key545!=C_SETTINGS && key545!=C_LIGHT && key545!=C_HEAVY && key545!=C_WHEEL) {
                f->kind=F_ARC543;
                f->camera_drag_blocked=true;
                fprintf(stderr,"[Xth] arc546 down pct=%d deg=%d\n",s.layout.arcPct543,s.layout.arcDeg543);
                return true;
            }
        }
        AmmoGeom ammo=ammo_geom(s,z);
        // A published native HUD rectangle may contain offscreen hidden vertices.
        // The movement thumb always retains ownership of its actual control area.
        Geo move619=place(s.layout,C_STICK,s.w,s.h);
        bool moveHit619=hypotf(x-move619.c.x,y-move619.c.y)<=move619.r*1.4f;
        if(ammo_enabled(s) && !moveHit619 && (ammo.hit.in(x,y)||ammo.row.in(x,y))) {
            f->kind=F_AMMO_GESTURE;f->part=2;f->item_cw=.07f*s.h*s.layout.ammoScale615;
            f->shortcut_pick = s.wheel_binding >= 0 && !s.wheel_cat;
            itembar_touch_cancel();tap_due(gesture_key(F_AMMO_GESTURE,0));return true;
        }
        const bool cat_mode=s.detected_weapon==15;
        if (hud_has_bar(config_live_touch_hud()) && s.in_quest && !s.menu) {
            BarGeom bg = item_bar_geom(s.layout,s.w,s.h);
            bool row = y > bg.fy0 - .01f*s.h && y < bg.fy1 + .01f*s.h;
            if (row && x > bg.fx0 && x < bg.fx1) {
                f->kind = F_CUSTOM_ITEM;
                f->ctl = cat_mode;
                f->shortcut_pick = s.shortcut_binding || s.wheel_binding >= 0;
                f->item_cx = bg.cx; f->item_cw = bg.pitch;
                tap_due(gesture_key(F_CUSTOM_ITEM,0)); return true;
            }
            if (row && x > bg.fx1 + bg.pitch*.35f && x < bg.fx1 + bg.pitch*.35f + bg.sw) {
                f->kind = F_BOMB; f->ctl=cat_mode; tap_due(gesture_key(F_BOMB,0)); return true;
            }
        }
        Rect item = zone_rect(z, TZ_ITEM, s.w, s.h), arts = zone_rect(z, TZ_ARTS, s.w, s.h),
             target = zone_rect(z, TZ_TARGET, s.w, s.h);
        int part = 0, c = hit(s.layout, x, y, s.w, s.h, &part, 1.22f, classic && !floating_stick_enabled(s), s.menu, s.in_quest, false, control_profile(s));
        if (!classic && (c == C_R || c == C_DODGE || c == C_CORNER || c == C_RSECOND || c == C_AMMO_UP || c == C_AMMO_DOWN) && item.in(x, y))
            c = -1;  // (narrow screens: their default places, and B's in layouts saved before, reach the item bar)
        int arrow = 0;
        // These arrows are drawn above normal controls: give their entire gesture the same ownership.
        if (!hud_has_bar(config_live_touch_hud()) && item.ok && !s.menu && touch_show_setting(TB_ITEM_ARROWS))
            for (int d = -1; d <= 1; d += 2) {
                Geo g = item_arrow(item, d, s.h);
                if (hypotf(x - g.c.x, y - g.c.y) < g.r * 1.2f) arrow = d;
            }
        if (!g_visible && !s.auto_wait) {
            if (c != C_WHEEL && c != C_SETTINGS) c = -1;
            arrow = 0;
        }
        if (arrow) c = -1;
        Geo stick = place(s.layout, C_STICK, s.w, s.h);
        // Only the visible stick owns a menu overlap, not the floating stick's whole activation area.
        bool on_stick = in_mode(C_STICK, s.menu, s.in_quest, ranged_layout_profile(control_profile(s))) &&
                        ((!floating_stick_enabled(s) && hypotf(x-stick.c.x, y-stick.c.y) < stick.r*1.22f) ||
                         (s.stick_on && (hypotf(x-s.bx, y-s.by) < stick.r*1.22f ||
                                        hypotf(x-s.kx, y-s.ky) < stick.r*KNOB*1.25f)));
        if (classic && c == C_STICK) {
            f->kind = s.stick_on ? F_MENU : F_STICK;
            f->ctl = c;
            if (!s.stick_on) {
                Geo g = place(s.layout, C_STICK, s.w, s.h);
                s.stick_on = true, s.bx = g.c.x, s.by = g.c.y;
                stick_to(s, x, y);
            }
        } else if (c == C_RSTICK) {
            bool held = false;
            for (const Finger &g : s.f) if (g.kind == F_RSTICK) held = true;
            f->kind = held ? F_MENU : F_RSTICK, f->ctl = c;
        } else if (c == C_RSTICK_R) {
            bool held = false;
            for (const Finger &g : s.f) if (g.kind == F_RSTICK_R) held = true;
            f->kind = held ? F_MENU : F_RSTICK_R, f->ctl = c;
        } else if (c == C_WHEEL) {
            if (s.pad_wheel) return true;
            if (std::any_of(std::begin(s.f),std::end(s.f),[](const Finger &other){return other.kind==F_WHEEL;}))
                return true;
            Geo g = place(s.layout, C_WHEEL, s.w, s.h);
            f->kind = F_WHEEL;
            f->part = -1;
            f->item_cx = f->x0 = s.wheel_x = g.c.x;
            f->item_cy = f->y0 = s.wheel_y = g.c.y;
            s.wheel_open = true;
            s.wheel_cat = cat_mode;
            s.wheel_binding = -1;
            tap_due(control_key(c,0));
        } else if (c >= 0) {
            if(c==C_SETTINGS)gearTap562.store(now);
            f->kind = F_BUTTON, f->ctl = c, f->part = part;
            f->radial = (c==C_LIGHT || c==C_HEAVY || c==C_SHEATHE) && !part && !s.menu && !s.typing &&
                        config_live_touch_button_camera()==TOUCH_DRAG_RADIUS;
            if(f->radial) {
                const Geo key=place(s.layout,c,s.w,s.h);
                f->radial_cx=key.c.x; f->radial_cy=key.c.y;
                f->radial_w=s.w; f->radial_h=s.h;
                f->radial_inner=key.r;
                f->drawn544 = c == C_SHEATHE && s.in_quest ? weapon_drawn() == 1 :
                            s.in_quest ? swipe_drawn601() != 0 : s.drawn == 1;
                if(c==C_SHEATHE){
                    f->initialDrawn769 = f->drawn544;
                    f->resumedValor769 = s.in_quest && resumeValor769(s, now);
                    if (f->resumedValor769) fprintf(stderr, "[Xth] Y769 resumed Valor after release\n");
                    s.pending569=0;
                }
                f->radial_outer=outer_radius(s.layout,c,key.r);
            }
            if(is_combo(c)) config_live_touch_combo_text(config_live_touch_profile(),c-C_COMBO,f->combo_order,sizeof f->combo_order);
            f->combo_simultaneous = is_combo(c) && config_live_touch_combo_simultaneous();
            f->btn = is_combo(c) ? ordered_combo_prefix(f->combo_order, f->combo_simultaneous ? 16 : 1)
                                 : is_ranged(c) ? ranged_buttons(c, s.drawn, ranged_layout_profile(control_profile(s))) : 0;
            if (is_ammo(c)) {
                itembar_touch_cancel();
                s.item_arrow_source = false;
                f->part = 2;
                if (s.menu) f->done = true;
                else { open_bar(s, *f, now); ammo_step(s, c == C_AMMO_UP ? 1 : -1, true); }
            }
            // Match recompute_held: pending gestures have no input yet.
            if (!f->radial && !(combo_gesture_button(*f) && !is_combo(c) &&
                finger_slide_mode(*f)==TOUCH_DRAG_COMBO_WINDOW))
                tap_due(control_key(c,f->part));
        } else if (arrow) {
            itembar_touch_cancel();
            f->kind = F_ITEM, f->part = 1;
            f->item_arrow = true;
            open_bar(s, *f, now);
            itembar_touch_scroll(arrow), s.item_dir = arrow, s.item_flash = now + 200 * MS, tap_due(gesture_key(F_ITEM,arrow<0?3:2));
            s.item_arrow_source = true;
            f->step_at = now + 70 * MS;
        } else if (!hud_has_bar(config_live_touch_hud()) && !s.menu && item.in(x, y)) {
            itembar_touch_cancel();
            s.item_arrow_source = false;
            f->kind = F_ITEM;
        } else if (!s.menu && target.in(x, y)) {
            f->kind = F_TARGET;
            f->part = target_hit530(z,target,x,y);
        } else if (art_touch_begin(s, *f, z, x, y)) {
            return true;
        } else if (!usePad465 && !on_stick && menu_touch_begin(s, *f, e)) {
            return true;
        } else if (in_mode(C_STICK, s.menu, s.in_quest, ranged_layout_profile(control_profile(s))) && in_stick_zone(s, x, y, item)) {
            f->kind = s.stick_on ? F_MENU : F_STICK;
            f->ctl = C_STICK;
            if (!s.stick_on) {
                s.stick_on = true;
                Geo g = place(s.layout, C_STICK, s.w, s.h);
                s.bx = floating_stick_enabled(s) ? x : g.c.x;
                s.by = floating_stick_enabled(s) ? y : g.c.y;
                stick_to(s, x, y);
            }
        } else {
            if (!s.menu && !s.typing && !s.wheel_open && g_visible && edge_start(x,y,s.w,s.h)) {
                f->part = x<s.w*.5f;
                f->btn = edge_key(f->part ? config_live_left_edge_button() : config_live_edge_button());
                f->ctl=(f->part ? config_live_left_edge_button() : config_live_edge_button())-1;
                if (swipe_custom(f->ctl) || f->btn || f->ctl==SW_TOGGLE_R566 || f->ctl==SW_TOGGLE_ZL570 || f->ctl==SW_GYRO615 || f->ctl==SW_PAUSE664 || f->ctl==SW_RAPID_A656 || (f->ctl>=SW_ART1556 && f->ctl<=SW_ART3556)) { f->kind = F_EDGE; return true; }
            }
            const int simple_mode = simple_touch_mode(s);
            if (simple_mode >= 0) {
                f->kind = F_SIMPLE;
                f->simple_mode = simple_mode;
            } else f->kind = F_CAMERA;
        }
        if (scoped_r_control(*f)) s.bow_exit_requested = false;
        if(!f->radial) begin_bow_drag(s, *f, x, y);
        recompute_held(s);
        return true;
    }
    Finger *f = finger(s, e->tfinger.fingerID);
    if (!f) return true;
    if (f->kind==F_QBACK && f->ctl==771) {
        if (hypotf(x-f->x0,y-f->y0)>.025f*s.h || overlay_menu_open() || s.edit || s.typing)
            f->done=true;
        if (e->type==SDL_EVENT_FINGER_UP && !f->done) {
            float gx,gy;
            village_point512(x,y,s.w,s.h,g_render_aspect,&gx,&gy);
            if (delivery_hit770(gx,gy)==f->simple_mode)
                delivery_choose771(f->simple_mode,(unsigned)f->btn);
        }
        if (e->type!=SDL_EVENT_FINGER_MOTION) *f={};
        return true;
    }
    if(f->kind==F_QBACK && f->ctl==715){
        if(overlay_menu_open() || s.edit || s.typing || reveal465 || prompt_window_visible537() ||
           menuptr_choice513() || visible_choice522()>=0 || f->btn!=online_board_epoch715())f->done=true;
        if(e->type==SDL_EVENT_FINGER_UP && !f->done){
            int direction=swipe434(x-f->x0,y-f->y0,s.h);
            if(direction)host_input_press(direction<0?"L":"R",2);
        }
        if(e->type!=SDL_EVENT_FINGER_MOTION)*f={};
        return true;
    }
    if(f->kind==F_QBACK && (f->ctl==703 || f->ctl==704)){
        bool finish=f->ctl==704;
        if(hypotf(x-f->x0,y-f->y0)>.025f*s.h || overlay_menu_open() || s.edit || s.typing ||
           prompt_active529() || visible_choice522()>=0 || f->btn!=(finish?expedition_finish704():expedition_page703()))f->done=true;
        if(e->type==SDL_EVENT_FINGER_UP && !f->done && now-f->t0<450*MS && expedition_hit703(x,y,s.w,s.h,finish)){
            if(finish)expedition_end704((unsigned)f->btn);
            else expedition_start703((unsigned)f->btn);
        }
        if(e->type!=SDL_EVENT_FINGER_MOTION)*f={};
        return true;
    }
    if (f->kind == F_CONFIRM700) {
        if (e->type == SDL_EVENT_FINGER_CANCELED || s.typing || s.edit || overlay_menu_open() ||
            f->btn != confirmation700() || menuptr_choice513()) {
            *f = {};
            return true;
        }
        if (hypotf(x-f->x0,y-f->y0) > .025f*s.h) f->moved = true;
        if (f->moved && f->part) {
            f->kind = F_DOCK597;
            f->part = f->part == 1;
        } else {
            if (e->type == SDL_EVENT_FINGER_UP) {
                if (!f->moved && now-f->t0 < 450*MS) host_input_press("A",2);
                *f = {};
            }
            return true;
        }
    }
    // Capture drags before the normal tap and long-press handlers. Only commit on release.
    if(f->kind==F_DOCK597 || f->kind==F_PAD567 ||
       (f->kind==F_BUTTON && f->ctl==C_SETTINGS && !f->done)){
        if(e->type==SDL_EVENT_FINGER_CANCELED || s.typing || overlay_menu_open()){
            *f={};return true;
        }
        if(f->kind!=F_DOCK597 && hypotf(x-f->x0,y-f->y0)>.025f*s.h){
            bool pad=f->kind==F_PAD567;
            f->kind=F_DOCK597;f->part=pad;
            if(pad)padOffset559.store(0.f);else gearSlide562.store(0.f);
        }
        if(f->kind==F_DOCK597){
            f->x=x;f->y=y;
            if(f->part)padTap554.store(now);else gearTap562.store(now);
            if(e->type==SDL_EVENT_FINGER_UP){
                auto &slot=f->part?s.layout.padDock:s.layout.gearDock;
                auto previous=slot;
                slot=dock597::nearest(x,y,s.w,s.h);
                if(!save_icon_docks655(s.layout)){
                    slot=previous;
                    fprintf(stderr,"[Xth] failed to save icon edge\n");
                }else if(f->part)s.saved.padDock=slot;
                else s.saved.gearDock=slot;
                *f={};
            }
            return true;
        }
    }
    if(e->type==SDL_EVENT_FINGER_UP && face561(*f) && !f->radial && long561(*f,event_ns) &&
       !s.menu && !s.edit && !s.typing && !overlay_menu_open() && g_visible &&
       config_live_touch_button_camera()==TOUCH_DRAG_RADIUS)rangeFeedback();
    if(f->kind==F_ARC543) {
        f->x=x;f->y=y;
        const bool up=e->type==SDL_EVENT_FINGER_UP;
        if(e->type==SDL_EVENT_FINGER_CANCELED) { *f={}; return true; }
        if (f->customSlot) {
            if (arcEnabled543(s) && arcAt543(s.layout,s.w,s.h,x,y))
                trackGesture(s,*f,x,y,up,now);
            else f->customSlot=0, f->done=true;
            if (up) *f={};
            return true;
        }
        if(!arcEnabled543(s)) f->done=true; // Keep consuming until UP even across a state change.
        if(f->arcDirection569 && !arcAt543(s.layout,s.w,s.h,x,y))f->done=true;
        // Track the furthest point so the threshold measures reversal, not total travel.
        if(f->arcDirection569*(x-f->x0)>0){f->x0=x;f->y0=y;}
        float dx=x-f->x0,dy=y-f->y0;
        if(!f->done && arcStep544(dx,dy,s.h)) {
            const int action=currentBinding(dx>0?9:8);
            if (swipe_custom(action)) {
                beginGesture(s,*f,dx>0?9:8,action,x,y,up,now);
                s.arcStart543=now;
                s.arcDir543=dx>0?1:-1;
                arcFeedback680();
                if (up) *f={};
                return true;
            }
            if(action==SW_RAPID_A656){
                arcFeedback680();
                f->done=true;f->rapidSlot656=dx>0?10:9;
                if(up)*f={};return true;
            }
            const bool repeat=action==SW_ARC_RX569 || action==SW_ARC_RA569;
            const uint64_t keys=action==SW_STICK_XA581?0:gestureMask556(repeat?(action==SW_ARC_RX569?SW_RX556:SW_RA556):action);
            if(repeat && !arcAt543(s.layout,s.w,s.h,x,y)){
                if(up)*f={};else f->done=true;
                return true;
            }
            f->done=!repeat;
            if(repeat){f->arcDirection569=dx>0?1:-1;f->x0=x;f->y0=y;}
            if(keys){
                if(repeat || f->arcDirection569){
                    const uint64_t start=std::max(now,s.arcNext569);
                    pulse(s,keys,MIN_PRESS,start-now,false,false,false,true,true);
                    s.arcNext569=start+MIN_PRESS+40*MS;
                }else pulse(s,keys,MIN_PRESS,0,false,false,false,true,true);
                tap_due(keys);
            }
            if((action==SW_STICK_XA581 && slash581(s,dx>0?1:-1,now,true)) ||
               toggle570(s,action) || keys || gestureArt556(s,action,false,0,true)){
                arcFeedback680();s.arcStart543=now; s.arcDir543=dx>0?1:-1;
            }
        }
        if(up) *f={};
        return true;
    }
    if (f->kind==F_BUTTON && f->radial) {
        if(f->done || e->type==SDL_EVENT_FINGER_CANCELED || overlay_menu_open() || s.edit || s.menu ||
           s.typing || s.wheel_open || !g_visible || config_live_touch_button_camera()!=TOUCH_DRAG_RADIUS) {
            *f={}; recompute_held(s); return true;
        }
        if(f->ctl!=C_SHEATHE && s.in_quest && f->radial_stage<2 && !f->customSlot && !f->holdX617.phase)
            f->drawn544=swipe_drawn601()!=0;
        const bool longY = s.in_quest && f->ctl == C_SHEATHE &&
                           (f->resumedValor769 || (f->radial_stage ? f->longYBeforeSwipe761 : longAttack558(*f, event_ns)));
        const bool longYOuter = longY && (f->resumedValor769 ? drawnValorSlot769(2) :
            valorTrigger716(immediateYValorBinding762(radialBinding723(radialBase723(*f) + 1))));
        const bool immediateOuter = longYOuter || outerImmediate723(*f);
        // Use the last tracked motion for guarded outer bindings.
        float ex604=e->tfinger.x*f->radial_w,ey604=e->tfinger.y*f->radial_h;
        if(e->type!=SDL_EVENT_FINGER_UP || f->radial_stage==2 || immediateOuter ||
           hypotf(ex604-f->radial_cx,ey604-f->radial_cy)<f->radial_outer){
            f->x=ex604;f->y=ey604;
        }else fprintf(stderr,"[Xth] swipe604 lift outside ignored stage=%d\n",f->radial_stage);
        const float d=hypotf(f->x-f->radial_cx,f->y-f->radial_cy);
        if(hypotf(f->x-f->x0,f->y-f->y0)>.003f*f->radial_h) f->moved=true;
        if(s.in_quest && f->radial_stage && f->customSlot && f->ctl!=C_SHEATHE &&
           !valorTrigger716(f->customAction) && !preTrigger719(f->customAction) && f->drawn544 && !swipe_drawn601() &&
           (swipe_operation(f->customAction)==OP_UP || s.outputs[f->customSlot-1].pending)){
            s.outputs[f->customSlot-1]={};
            f->customSlot=0;
            f->drawn544=false;
        }
        if (f->customSlot && swipe_operation(f->customAction)!=OP_UP &&
            swipe_operation(f->customAction)!=OP_HOLD_RELEASE) {
            bool lift=e->type==SDL_EVENT_FINGER_UP;
            trackGesture(s,*f,f->x,f->y,lift,now);
            if (lift) *f={};
            recompute_held(s);
            return true;
        }
        if(f->moved) {
            int stage=range_stage(f->radial_stage,d,f->radial_inner,f->radial_outer);
            if(f->radial_stage!=2){
                bool up=e->type==SDL_EVENT_FINGER_UP;
                bool outer=immediateOuter ? d>=f->radial_outer :
                    f->outer604.accept(d,f->radial_outer,f->radial_h,event_ns,up);
                if(stage==2 && !outer){
                    if(up)fprintf(stderr,"[Xth] swipe604 ignored UP outside d=%.1f outer=%.1f\n",d,f->radial_outer);
                    stage=up ? f->radial_stage : 1;
                }
            }
            const int crossed=radial_edge_side(stage,x,y,s.w,s.h);
            if(crossed>=0) s.edge_until[crossed]=0;
            if(stage!=f->radial_stage) {
                if (stage && !f->radial_stage && f->ctl == C_SHEATHE)
                    f->longYBeforeSwipe761 = longY;
                if (f->resumedValor769)
                    f->drawn544 = f->initialDrawn769 || drawnValorSlot769(stage);
                if(f->ctl!=C_SHEATHE && s.in_quest && !f->holdX617.phase)f->drawn544=swipe_drawn601()!=0;
                const int innerY574=f->ctl==C_SHEATHE ? config_live_gesture556(10) : -1;
                const bool keepY574=stage==1 && s.in_quest && f->drawn544 &&
                    preY579(innerY574);
                const int sourceBase=f->drawn544?10:12;
                const int nextY=f->ctl==C_SHEATHE ? config_live_gesture556(sourceBase+(stage==2)) : -1;
                const bool holdY=swipe_custom(nextY) && swipe_operation(nextY)==OP_HOLD_RELEASE;
                if(!keepY574 && !holdY && f->ctl==C_SHEATHE && f->radial_stage==0 && f->radial_sent && longAttack558(*f,event_ns)){
                    s.quick_rearm_mask|=B(BTN_Y);
                    s.quick_rearm_update=combowin_input_updates();
                }
                f->holdInner558=stage==1 && f->ctl!=C_SHEATHE && !f->radial_stage && longAttack558(*f,event_ns);
                if(stage==2 && f->radial_stage==1)f->artSent544=false;
                if(f->customSlot && valorTrigger716(f->customAction))
                    s.outputs[f->customSlot-1]={};
                f->customSlot=0;
                f->radial_stage=stage;
                
                if(f->ctl==C_SHEATHE)
                    fprintf(stderr,"[Xth] Y579 cross stage=%d drawn=%d long=%d action=%d\n",
                        stage,int(f->drawn544),int(f->yStarted574),radialChoice556(*f));
                // Retire only a previous synthetic radial chord. Physical R,
                // edge swipes and dedicated touch buttons remain independent.
                for(Pulse &prev:s.pulse) if(prev.radial && !prev.art && prev.until>now) {
                    if(prev.pending582 || prev.wait583){prev={};continue;}
                    s.quick_rearm_mask |= prev.buttons & ~(f->holdInner558 ? finger_buttons(*f) : 0ULL);
                    s.quick_rearm_update=combowin_input_updates();
                    prev={};
                }
                if(stage==1 && radialChoice556(*f)==SW_HOLDXA559) s.quick_rearm_mask &= ~(B(BTN_X)|B(BTN_A));
                if(f->holdInner558) s.quick_rearm_mask &= ~finger_buttons(*f);
                f->radial_sent=0;
            }
        }
        int radialAction = f->radial_stage ? radialChoice556(*f) : SW_OFF556;
        if (longY) radialAction = immediateYValorBinding762(radialAction);
        const bool immediateValor = !f->customSlot && swipe_custom(radialAction) &&
                                    longYValor761(s, *f, radialAction);
        if (f->radial_stage == 1 && (longYOuter || (!immediateValor && reserveOuter723(*f))) &&
            e->type != SDL_EVENT_FINGER_UP) {
            recompute_held(s);
            return true;
        }
        if (f->radial_stage && (f->customSlot || swipe_custom(radialAction))) {
            bool lift=e->type==SDL_EVENT_FINGER_UP;
            if (f->customSlot) trackGesture(s,*f,f->x,f->y,lift,now);
            else {
                beginGesture(s,*f,radialBase723(*f)+(f->radial_stage==2),radialAction,f->x,f->y,lift,now,immediateValor);
            }
            if (lift) { rangeFeedback(); *f={}; }
            recompute_held(s);
            return true;
        }
        if(e->type==SDL_EVENT_FINGER_UP) {
            // A second finger can enter Valor after the attack went down.
            if(f->ctl!=C_SHEATHE && f->radial_stage && s.in_quest)f->drawn544=swipe_drawn601()!=0;
            if(f->radial_stage==1 || long561(*f,event_ns))rangeFeedback();
            if (s.in_quest && f->ctl == C_SHEATHE && !f->radial_stage && f->drawn544 &&
                !f->resumedValor769) {
                s.releasedYHunter769 = weapon_hunter();
                s.releasedYUntil769 = now + 650*MS;
                s.releasedYValor769 = f->sawValor769 || valorMotion769(s.releasedYHunter769);
            }
            uint64_t mask=radial_input(s,*f,now,true);
            uint64_t elapsed=now-f->radial_sent;
            if(mask && elapsed<MIN_PRESS) {
                if(f->radial_stage==1 && radialChoice556(*f)!=SW_HOLDXA559 && std::any_of(std::begin(s.pulse),std::end(s.pulse),
                    [&](const Pulse &p){return p.until>now && (p.buttons & mask);})) {
                    s.quick_rearm_mask|=mask & ~(f->holdInner558 ? finger_buttons(*f) : 0ULL);
                    s.quick_rearm_update=combowin_input_updates();
                }
                pulse(s,mask,MIN_PRESS-elapsed,0,false,false,true,false,
                      f->radial_stage==1 && radialChoice556(*f)!=SW_HOLDXA559,-1,
                      f->holdInner558?finger_buttons(*f):0);
            }
            if(f->radial_stage==1) s.radial_run_pause=now+MIN_PRESS+50*MS;
            *f={};
        }
        recompute_held(s);
        return true;
    }
    if (f->kind == F_EDGE) {
        bool up = e->type == SDL_EVENT_FINGER_UP;
        if (e->type == SDL_EVENT_FINGER_CANCELED || s.menu || s.typing || overlay_menu_open() ||
            s.wheel_open || !g_visible || (f->part ? config_live_left_edge_button() : config_live_edge_button()) != f->ctl+1) {
            *f = {};
            return true;
        }
        if (swipe_custom(f->ctl)) {
            if (f->customSlot) trackGesture(s,*f,x,y,up,now);
            else if (edge_step(f->part ? x-f->x0 : f->x0-x,fabsf(y-f->y0),s.h))
                beginGesture(s,*f,14+f->part,f->ctl,x,y,up,now);
            if (up) *f={};
            return true;
        }
        if (!f->done && edge_step(f->part ? x-f->x0 : f->x0-x,fabsf(y-f->y0),s.h)) {
            edge_motion(*f,x,y,s.h,now);
            if(f->ctl==SW_RAPID_A656){if(up)*f={};return true;}
            if(f->ctl==SW_GYRO615){toggle_gyro615(s);tap_due(gesture_key(F_EDGE,0));if(up)*f={};return true;}
            if(toggle570(s,f->ctl)){
                if(f->ctl!=SW_PAUSE664)
                tap_due(f->ctl==SW_TOGGLE_R566?B(BTN_R):B(BTN_ZL));
                if(up)*f={};
                return true;
            }
            if(f->ctl>=SW_ART1556 && f->ctl<=SW_ART3556){
                gestureArt556(s,f->ctl,false);
                if(up)*f={};
                return true;
            }
            s.edge_mask[f->part]=f->btn;
            s.edge_until[f->part]=now+MIN_PRESS;
            tap_due(f->btn);
        } else if(!up && f->done) edge_motion(*f,x,y,s.h,now);
        if(up) *f={};
        return true;
    }
    if (f->kind == F_WHEEL) {
        if (!s.wheel_open || s.wheel_cat != (s.detected_weapon==15) || s.menu || overlay_menu_open()) {
            s.wheel_open=false;
            s.wheel_binding=-1;
            f->kind=F_NONE;
            return true;
        }
        if (e->type == SDL_EVENT_FINGER_MOTION || (e->type==SDL_EVENT_FINGER_UP && !f->done)) {
            const float dx = x-f->item_cx, dy = y-f->item_cy;
            const float radius = hypotf(dx,dy);
            const int slot = radius >= s.h*.10f*(s.layout.wheelPct565*.01f) ? (int)lroundf(atan2f(dy,dx)/.785398163f + 2.f) & 7 : -1;
            const float angle=atan2f(dy,dx);
            if (slot<0) f->wheel_turn=0;
            else if (f->part>=0 && !f->done) {
                f->wheel_turn+=remainderf(angle-f->wheel_angle,2*PI);
                if (fabsf(f->wheel_turn)>=2*PI-.001f) {
                    int &page=s.wheel_page[s.wheel_cat];
                    page=(page+(f->wheel_turn>0?1:2))%3;
                    f->wheel_turn-=copysignf(2*PI,f->wheel_turn);
                    f->wheel_rotated=true;
                    save_wheel(s);
                    se_switch_trigger();
                    tap_due(gesture_key(F_WHEEL,1));
                }
            }
            f->wheel_angle=angle;
            if (slot != f->part || (slot>=0 && hypotf(x-f->x0,y-f->y0)>s.h*.008f)) {
                f->part = slot;
                f->step_at = now;
                f->x0=x;
                f->y0=y;
            }
        }
        if(e->type!=SDL_EVENT_FINGER_MOTION){
            const bool bind=e->type==SDL_EVENT_FINGER_UP && f->done && s.wheel_binding>=0;
            const uint16_t id=f->part>=0?s.wheel_items[s.wheel_cat][s.wheel_page[s.wheel_cat]][f->part]:0;
            if (e->type == SDL_EVENT_FINGER_UP && !f->done && !f->wheel_rotated && id && s.wheel_cat) {
                uint16_t actions[8];
                if (hudbar_prowler_copy(actions,nullptr))
                    for (unsigned i=0;i<8;i++) if (actions[i]==id) {
                        hudbar_prowler_use(i,id);
                        break;
                    }
            } else if (e->type == SDL_EVENT_FINGER_UP && !f->done && !f->wheel_rotated && id && s.wheel_mode) {
                submit_wheel_item(id,s.wheel_mode);
            } else if (e->type == SDL_EVENT_FINGER_UP && !f->done && !f->wheel_rotated && id) {
                submit_wheel_item(id,0);
            }
            if (e->type==SDL_EVENT_FINGER_UP && !s.wheel_cat && f->part<0 &&
                !f->step_at && now-f->t0<300*MS) {
                if (s.wheel_tap && now-s.wheel_tap<=300*MS) {
                    s.wheel_mode=(s.wheel_mode+1)%3;
                    s.wheel_tap=0;
                    tap_due(gesture_key(F_WHEEL,2));
                } else s.wheel_tap=now;
            } else s.wheel_tap=0;
            if (!bind) {
                s.wheel_open = false;
                s.wheel_binding = -1;
            }
            f->kind = F_NONE;
        }
        return true;
    }
    if(f->kind==F_AMMO_GESTURE) {
        if(!ammo_enabled(s)||(!g_visible && !hud_touch_active(s))||overlay_menu_open()) {cancel_item_gestures(s);return true;}
        if(e->type==SDL_EVENT_FINGER_MOTION) {
            float dx=x-f->x,dy=y-f->y;
            if(hypotf(x-f->x0,y-f->y0)>.012f*s.h)f->moved=true;
            f->swipe_y+=dy;
            item_swipe(s,*f,now);
        } else {
            if(e->type==SDL_EVENT_FINGER_UP&&!f->moved&&now-f->t0<300*MS) {
                if (f->shortcut_pick || (s.wheel_binding >= 0 && !s.wheel_cat)) {
                    if (uint16_t id = s.wheel_binding >= 0 && !s.wheel_cat ? weapon_selected_ammo() : 0) {
                        bind_wheel(s, id);
                        tap_due(gesture_key(F_WHEEL,3+id));
                    }
                } else if (ammo_geom(s,z).row.in(x,y)) {
                    if(hud_has_bar(config_live_touch_hud()) && weapon_ranged(weapon_hunter())==WEAPON_BOWGUN) {
                        // The game-thread ammo request selects the exact pouch slot and
                        // emits X after selection. Do not also queue a touch-thread X,
                        // which can reload the previously selected empty shell first.
                        AmmoSlot617 rows620[3]{};hudbar_ammo617(rows620);
                        AmmoGeom geom620=ammo_geom(s,z);
                        int row620=std::clamp(int((y-geom620.row.y0)/((geom620.row.y1-geom620.row.y0)/3.f)),0,2);
                        if(rows620[row620].id)hudbar_ammo_use620(rows620[row620].id);
                    } else {
                        pulse(s,B(BTN_X),80*MS);
                        tap_due(B(BTN_X));
                    }
                }
            }
            if(e->type==SDL_EVENT_FINGER_CANCELED)cancel_item_gestures(s);
            *f={};recompute_held(s);
        }
        f->x=x;f->y=y;return true;
    }
    if (f->kind == F_CUSTOM_ITEM || f->kind == F_BOMB) {
        const bool cat=s.detected_weapon==15;
        if (f->ctl!=cat || !hud_has_bar(config_live_touch_hud()) || !s.in_quest || s.menu || overlay_menu_open() || (!g_visible && !hud_touch_active(s))) {
            f->kind = F_NONE; return true;
        }
        float dx = x - f->x, dy = y - f->y;
        if (hypotf(x-f->x0,y-f->y0) > .012f*s.h) f->moved = true;
        if (e->type == SDL_EVENT_FINGER_MOTION && f->kind == F_CUSTOM_ITEM) {
            f->swipe += dx; f->swipe_y += dy;
            float step = f->item_cw * .75f;
            if (!cat && g_ranged.load() && !f->done && fabsf(f->swipe_y) >= f->item_cw*1.3f && fabsf(f->swipe_y)>fabsf(f->swipe)) {
                ammo_step(s, f->swipe_y < 0 ? 1 : -1); tap_due(gesture_key(F_ITEM,4+(f->swipe_y<0))); f->done=true;
            }
            while (!f->done && fabsf(f->swipe) >= step) {
                f->moved = true;
                int dir = f->swipe < 0 ? 1 : -1;
                if (cat) {
                    itembar_prowler_scroll(dir);
                    se_switch_trigger();
                } else itembar_scroll(dir, "custom-swipe");
                s.item_win += dir;
                f->swipe += dir*step; s.item_dir=dir; s.item_flash=now+200*MS; s.item_anim_ns=now; tap_due(gesture_key(F_ITEM,dir<0?3:2));
            }
        }
        if (e->type == SDL_EVENT_FINGER_UP && !f->moved && !f->done &&
            (now-f->t0 < 300*MS || f->shortcut_pick ||
             (f->kind == F_BOMB && now-f->t0 >= 500*MS))) {
            if (f->kind == F_BOMB && (s.shortcut_binding || now-f->t0 >= 500*MS)) {
                s.shortcut_binding = now-f->t0 >= 500*MS;
                f->kind = F_NONE;
                return true;
            }
            HudSlot slots[HUDBAR_SLOTS];
            int win[5], count=bar_snapshot(s,slots,win), idx=-1;
            uint16_t &shortcut=cat?s.cat_shortcut:s.shortcut_item;
            if (f->kind == F_BOMB) {
                for (int i=0;i<count;i++) if (slots[i].id==shortcut) { idx=i; break; }
            } else {
                int slot=std::clamp((int)roundf((x-f->item_cx)/f->item_cw),-2,2);
                idx=win[slot+2];
            }
            if (idx>=0 && idx<count && slots[idx].id) {
                if (f->kind == F_CUSTOM_ITEM && s.wheel_binding >= 0) {
                    if (s.wheel_cat==cat) bind_wheel(s,slots[idx].id);
                } else if (f->shortcut_pick) {
                    if (s.shortcut_binding) {
                        shortcut = slots[idx].id;
                        const char *path=cat?"touch_cat_shortcut.txt":"touch_shortcut.txt";
                        const char *temp=cat?"touch_cat_shortcut.txt.tmp":"touch_shortcut.txt.tmp";
                        if (FILE *file = fopen(temp, "w")) {
                            const bool written = fprintf(file, "%u\n", unsigned(shortcut)) > 0;
                            if (fclose(file) == 0 && written)
                                commit_layout_file(temp,path);
                        }
                        s.shortcut_binding = false;
                    }
                } else if (!s.shortcut_binding && !f->shortcut_pick) {
                    if (cat) hudbar_prowler_use(slots[idx].mgr_slot-1,slots[idx].id);
                    else hudbar_use_slot(idx);
                }
            }
            s.item_flash=now+300*MS; tap_due(gesture_key(f->kind,1+f->part));
        }
        f->x=x; f->y=y;
        if (e->type != SDL_EVENT_FINGER_MOTION) f->kind=F_NONE;
        return true;
    }
    if(f->outside463 && (f->kind==F_APPEAR445 || (f->kind==F_QBACK && f->ctl==12))){
        if(hypotf(x-f->x0,y-f->y0)>.025f*s.h || quest428_mode()!=13 || overlay_menu_open())
            f->outside463=false;
        float gx,gy;
        if(f->outside463 && e->type==SDL_EVENT_FINGER_UP && now-f->t0<450*MS &&
           (!host_input_menu_point(e->tfinger.x,e->tfinger.y,&gx,&gy) || !presetPane463(gx,gy)))
            outside_press529(*f,"B",2);
    }
    if(f->kind==F_APPEAR445 && f->part==701){
        if(hypotf(x-f->x0,y-f->y0)>.025f*s.h || !gender_ready701() || s.edit || s.typing || overlay_menu_open())f->done=true;
        if(e->type==SDL_EVENT_FINGER_UP && !f->done && !f->btn && now-f->t0<450*MS &&
           outside_gender701(x,y,s.w,s.h))outside_press529(*f,"B",2);
    }
    if(f->kind==F_APPEAR445){appearance445_event(s,*f,e,x,y);return true;}
    if(f->kind==F_EQUIP434){
        equipmentEvent434(*f,e,x,y,s.w,s.h);
        return true;
    }
    if(f->kind==F_KEEP585){
        if(hypotf(x-f->x0,y-f->y0)>.025f*s.h)f->moved=true;
        if(e->type==SDL_EVENT_FINGER_UP || e->type==SDL_EVENT_FINGER_CANCELED){
            if(e->type==SDL_EVENT_FINGER_UP && !s.edit && !s.typing && !overlay_menu_open() &&
               !prompt_active529() && keeper_panel585()==f->part && f->btn==menuptr_menu_id()){
                int dir=f->part==4?swipe434(x-f->x0,y-f->y0,s.h):0;
                if(dir)menuptr_page_turn(dir);
                else if(!f->moved && f->ctl==keeperHit585(f->part,x,y,s.w,s.h,g_render_aspect)){
                    fprintf(stderr,"[Xth] keeper585 panel=%d target=%d\n",f->part,f->ctl);
                    if(f->ctl<100)menuptr_select(f->ctl,true);
                    else if(f->ctl<102)menuptr_page_turn(f->ctl==100?-1:1);
                }
            }
            f->kind=F_NONE;
        }
        return true;
    }
    if(f->kind==F_LANG567 || f->kind==F_PAD567 || (f->kind==F_TAP504 && f->part==567)){
        if(hypotf(x-f->x0,y-f->y0)>.025f*s.h)f->moved=true;
        if(e->type==SDL_EVENT_FINGER_UP && !f->moved && !s.edit && !s.typing && !overlay_menu_open()){
            if(f->kind==F_LANG567){
                if(s.w>0 && s.h>0 && f->ctl==languageHit567(x,y,s.w,s.h,g_render_aspect))
                    language567_pick(f->ctl ? f->ctl : -1);
            }else if(f->kind==F_PAD567){
                if(padHit465(x,y,s.w,s.h) && !options567_active() && !language567_active()){
                    padTap554.store(now);gearTap562.store(now);
                    if(padOffset559.load()<=.001f){
                        if(f->part || (!g_visible && !hidePlay567))reveal465=!reveal465.load();
                        else if(reveal465){reveal465.store(false);hidePlay567=true;}
                        else {
                            hidePlay567=g_visible.load();

                        }
                    }
                }
            }else if(options567_active() && !prompt_active529() && !menuptr_choice513())outside_press529(*f,"B",2);
        }
        if(e->type!=SDL_EVENT_FINGER_MOTION)*f={};
        return true;
    }
    if(f->kind==F_TOWN504 || f->kind==F_TAP504){
        f->x=x;f->y=y;
        if(hypotf(x-f->x0,y-f->y0)>.025f*s.h)f->moved=true;
        if(e->type==SDL_EVENT_FINGER_UP && f->kind==F_TAP504 && !f->moved){
            const char *key=f->ctl==BTN_ZL?"ZL":f->ctl==BTN_X?"X":f->ctl==BTN_Y?"Y":f->ctl==BTN_B?"B":"A";
            if(title_screen506() || town_touch504() || (f->ctl==BTN_B && (menuptr_back507() || (!menuptr_open() && plat_now_ns()-skip507.load()<250*MS)))){
                if(f->ctl==BTN_B)outside_press529(*f,key,2);else host_input_press(key,2);
            }
        }
        if(e->type!=SDL_EVENT_FINGER_MOTION)f->kind=F_NONE;
        return true;
    }
    if(f->kind==F_QBACK){
        if(f->ctl==47 || f->ctl==48){
            if(hypotf(x-f->x0,y-f->y0)>.025f*s.h)f->moved=true;
            if(e->type==SDL_EVENT_FINGER_UP && !f->moved && !f->done && !s.edit && !s.typing && !overlay_menu_open()){
                if(f->ctl==48){
                    if(hubDetail571() && hubOutside571(x,y,s.w,s.h))outside_press529(*f,"B",2);
                }else if(f->simple_mode==modalKey571(s,x,y) &&
                    (f->part ? prompt_active529() && f->btn==prompt_epoch529() :
                     !prompt_active529() && visible_choice522()>=0 && f->btn==choice_epoch522())){
                    if(f->simple_mode==BTN_A && f->part && !s.in_quest && departure_shape571() && ldn_net_up() &&
                       !save_shape542() && !results538() && !touch_loading_active())
                        prompt_choose529(0,(unsigned)f->btn);
                    else host_input_press(f->simple_mode==BTN_A?"A":"B",2);
                }
            }
            if(e->type!=SDL_EVENT_FINGER_MOTION)*f={};
            return true;
        }
        if(f->ctl==46){
            if(e->type==SDL_EVENT_FINGER_UP && !f->done && !s.edit && !s.typing && !reveal465 &&
               !overlay_menu_open() && !prompt_active529() && !prompt_window_visible537() &&
               visible_choice522()<0 && weapon_guide559()){
                int dir=swipe434(x-f->x0,y-f->y0,s.h);
                if(dir)host_input_press(dir>0?"R":"L",2);
            }
            if(e->type!=SDL_EVENT_FINGER_MOTION)f->kind=F_NONE;
            return true;
        }
        if(f->ctl==45) {
            if(e->type==SDL_EVENT_FINGER_UP && !f->done && !s.edit && !s.typing && !reveal465 &&
               !overlay_menu_open() && !prompt_active529() && !prompt_window_visible537() &&
               visible_choice522()<0 && detail_live541()!=3 && meal519() &&
               menuptr_menu_id()==f->btn && menuptr_pages()>1) {
                int dir=swipe434(x-f->x0,y-f->y0,s.h);
                if(dir)page460(dir,false);
            }
            if(e->type!=SDL_EVENT_FINGER_MOTION)f->kind=F_NONE;
            return true;
        }
        if(f->ctl==44) {
            float dx=x-f->x0,dy=y-f->y0;
            if(hypotf(dx,dy)>.025f*s.h)f->moved=true;
            if(e->type==SDL_EVENT_FINGER_UP && !s.edit && !s.typing && !reveal465 &&
               !overlay_menu_open() && !prompt_active529() && !prompt_window_visible537() &&
               visible_choice522()<0 && detail_live541()!=3 && f->part==hunter_mode548() &&
               f->btn==hunter_epoch_get548()) {
                int hit=hunter_hit548(f->part,x,y,s.w,s.h),from=f->simple_mode;
                int dir=swipe434(dx,dy,s.h);
                if(f->part==3 && from==20 && dir)host_input_press(dir<0?"R":"L",3);
                else if(f->part==2 && from>=0 && from<3 && dir)hunter_change548(from,dir);
                else if(!f->moved && hit==from) {
                    if(hit==-2)outside_press529(*f,"B",2);
                    else if(hit==10)host_input_press(f->part==1?"X":"A",3);
                    else if(hit>=0 && hit<3)menuptr_select(hit,f->part==1);
                    else if(hit>=100 && hit<103)hunter_change548(hit-100,-1);
                    else if(hit>=110 && hit<113)hunter_change548(hit-110,1);
                    else if(hit==30 || hit==31)host_input_press(hit==30?"L":"R",3);
                }
            }
            if(e->type!=SDL_EVENT_FINGER_MOTION)f->kind=F_NONE;
            return true;
        }

        if(f->ctl==42 || f->ctl==43){
            float dx=x-f->x0,dy=y-f->y0;
            if(hypotf(dx,dy)>.025f*s.h)f->moved=true;
            if(e->type==SDL_EVENT_FINGER_UP && !s.edit && !s.typing && !reveal465 &&
               !overlay_menu_open() && !prompt_active529() && visible_choice522()<0){
                if(f->ctl==42 && !f->moved && meal_skip542())host_input_press("B",3);
                if(f->ctl==43 && ingredients542()==f->btn && f->slide_buttons==menuptr_menu_id() && detail_live541()!=3){
                    int dir=swipe434(dx,dy,s.h),row=f->simple_mode;
                    if(dir)host_input_press(dir<0?"LEFT":"RIGHT",3);
                    else if(!f->moved && row==ingredient_hit542(x,y,s.w,s.h)){
                        if(row==8 || row==9)host_input_press(row==8?"LEFT":"RIGHT",3);
                        else if(row>=0 && row<8)menuptr_select(row,true);
                    }
                }
            }
            if(e->type!=SDL_EVENT_FINGER_MOTION)f->kind=F_NONE;
            return true;
        }
        if(f->ctl==41){
            float dx=x-f->x0,dy=y-f->y0;
            if(hypotf(dx,dy)>.025f*s.h)f->moved=true;
            if(e->type==SDL_EVENT_FINGER_UP && !s.edit && !s.typing && !reveal465 &&
               !overlay_menu_open() && !prompt_active529() && visible_choice522()<0 &&
               f->part==detail_live541()){
                if(f->part==3){
                    if(!f->moved && detail_hit541(3,x,y,s.w,s.h))outside_press529(*f,"B",4);
                }else detail_swipe541(f->part,swipe434(dx,dy,s.h));
            }
            if(e->type!=SDL_EVENT_FINGER_MOTION)f->kind=F_NONE;
            return true;
        }
        if(f->ctl>=36 && f->ctl<=40){
            if(hypotf(x-f->x0,y-f->y0)>.025f*s.h)f->moved=true;
            if(e->type==SDL_EVENT_FINGER_UP && !f->moved && !s.edit && !s.typing &&
               !overlay_menu_open() && !reveal465 && !prompt_active529() && visible_choice522()<0){
                if(f->ctl==36 && now-f->t0<450*MS && f->btn==reward_tap702(x,y,s.w,s.h))
                    reward_start538((unsigned)f->btn);
                if((f->ctl==37 && connection538() && connection_out538(x,y,s.w,s.h)) ||
                   (f->ctl==40 && hunter540() && hunter_out540(x,y,s.w,s.h))){
                    bool sent=outside_press529(*f,"B",6);
                    if(sent)shortcut539=-1;
                    fprintf(stderr,"[back540] page=%d B=%d\n",f->ctl,(int)sent);
                }
                if(f->ctl==38 && !prompt_window_visible537() && reward_empty539()==f->btn && finish_hit539(x,y,s.w,s.h))
                    host_input_press("A",2);
                if(f->ctl==39 && advance539() && f->slide_buttons==reward_last538())
                    host_input_press("A",2);
            }
            if(e->type!=SDL_EVENT_FINGER_MOTION)f->kind=F_NONE;
            return true;
        }
        if(f->ctl==28){
            if(hypotf(x-f->x0,y-f->y0)>.025f*s.h)f->moved=true;
            if(e->type==SDL_EVENT_FINGER_UP && !f->moved && !f->done && !s.edit && !s.typing &&
               !overlay_menu_open() && f->simple_mode==choice_hit522(x,y,s.w,s.h,g_render_aspect))
                if(f->simple_mode!=-2 || outsideGuard529.permits(f->outside_epoch529,f->t0,now))
                    choose522(f->simple_mode,(unsigned)f->btn);
            if(e->type!=SDL_EVENT_FINGER_MOTION)f->kind=F_NONE;
            return true;
        }
        if(f->ctl==33){
            if(hypotf(x-f->x0,y-f->y0)>.025f*s.h)f->moved=true;
            if(e->type==SDL_EVENT_FINGER_UP && !f->moved && !f->done && !s.edit && !s.typing &&
               !overlay_menu_open() && f->btn==prompt_epoch529()){
                float gx,gy;village_point512(x,y,s.w,s.h,g_render_aspect,&gx,&gy);
                int hit=prompt_hit529(gx,gy);
                if(hit==f->simple_mode){
                    if(hit>=0)prompt_choose529(hit,(unsigned)f->btn);
                    else if(hit==-2 && f->part!=542 && !save_shape542() && !touch_loading_active() && !results538())outside_press529(*f,"B",2);
                }
            }
            if(e->type!=SDL_EVENT_FINGER_MOTION)f->kind=F_NONE;
            return true;
        }
        if(f->ctl==34){
            if(hypotf(x-f->x0,y-f->y0)>.025f*s.h)f->moved=true;
            if(e->type==SDL_EVENT_FINGER_UP && !f->moved && !overlay_menu_open() && !s.edit && !s.typing &&
               menu_footer_hit533(x,y,s.w,s.h)==(int)f->btn){
                static const char *keys[]={"A","B","X","Y","LSTICK","RSTICK","L","R","ZL","ZR","PLUS","MINUS","LEFT","UP","RIGHT","DOWN"};
                for(int b=0;b<16;b++)if(f->btn&(1u<<b))host_input_press(keys[b],2);
            }
            if(e->type!=SDL_EVENT_FINGER_MOTION)f->kind=F_NONE;
            return true;
        }
        if(f->ctl==32){
            if(hypotf(x-f->x0,y-f->y0)>.025f*s.h)f->moved=true;
            if(e->type==SDL_EVENT_FINGER_UP && !f->moved && !overlay_menu_open() && !s.edit && !s.typing &&
               (unsigned)f->part==palico_epoch_get527() && palico_footer_hit528(x,y,s.w,s.h)==(int)f->btn){
                static const char *keys[]={"A","B","X","Y","LSTICK","RSTICK","L","R","ZL","ZR","PLUS","MINUS","LEFT","UP","RIGHT","DOWN"};
                for(int b=0;b<16;b++)if(f->btn&(1u<<b))host_input_press(keys[b],2);
            }
            if(e->type!=SDL_EVENT_FINGER_MOTION)f->kind=F_NONE;
            return true;
        }
        if(f->ctl==30 || f->ctl==31){
            if(hypotf(x-f->x0,y-f->y0)>.025f*s.h)f->moved=true;
            float gx,gy;
            bool valid=!overlay_menu_open() && !s.edit && !s.typing && palico_active527() &&
                host_input_menu_point(e->tfinger.x,e->tfinger.y,&gx,&gy);
            if(f->ctl==30 && f->slide_buttons!=PALICO_PAGING_NONE &&
               e->type==SDL_EVENT_FINGER_UP && (unsigned)f->part==palico_epoch_get527() &&
               !overlay_menu_open() && !s.edit && !s.typing){
                int direction=swipe434(x-f->x0,y-f->y0,s.h);
                if(direction){
                    const auto pane=static_cast<PalicoPagingPane>(f->slide_buttons);
                    if(palico_three_pages711())
                        host_input_press(palico_paging_key711(pane,direction),pane==PALICO_PAGING_SUBPAGE?3:2);
                    f->kind=F_NONE;
                    return true;
                }
            }
            if(f->ctl==30 && e->type==SDL_EVENT_FINGER_UP && valid &&
               (unsigned)f->part==palico_epoch_get527()){
                int cell=-1,arrow=0;uint32_t lr=palico_hit527(gx,gy,&cell,&arrow);
                int dir=swipe434(x-f->x0,y-f->y0,s.h);
                if(dir)palico_commit527((uint32_t)f->btn,f->part,-1,dir,gx,gy);
                else if(!f->moved && lr==f->btn && arrow==(int)f->step_at && cell==f->simple_mode)
                    palico_commit527(lr,f->part,cell,arrow,gx,gy);
            }
            if(f->ctl==31 && valid && f->btn==palico_epoch_get527() && palico_color527() &&
               (e->type==SDL_EVENT_FINGER_MOTION || e->type==SDL_EVENT_FINGER_UP)){
                int hit=menuptr_pigment_cell(gx,gy);
                if(f->simple_mode==13 && hit==13)menuptr_pigment_tap(gx,gy);
                else if(e->type==SDL_EVENT_FINGER_UP && !f->moved && hit==f->simple_mode)menuptr_pigment_tap(gx,gy);
            }
            if(e->type!=SDL_EVENT_FINGER_MOTION)f->kind=F_NONE;
            return true;
        }
        if(f->ctl==29){
            if(hypotf(x-f->x0,y-f->y0)>.025f*s.h)f->moved=true;
            float gx,gy;
            if(e->type==SDL_EVENT_FINGER_UP && !f->moved && !overlay_menu_open() && !s.edit && !s.typing &&
               meld_ready524() && f->btn==(unsigned)meld_stage526_get() &&
               f->simple_mode!=-1 && (f->part==587 ?
                 box587((int)f->btn,x,y,s.w,s.h)==f->simple_mode :
                 (host_input_menu_point(e->tfinger.x,e->tfinger.y,&gx,&gy) &&
                  meld_hit526((int)f->btn,gx,gy)==f->simple_mode)))meld_pick524(f->simple_mode);
            if(e->type!=SDL_EVENT_FINGER_MOTION)f->kind=F_NONE;
            return true;
        }
        if(f->ctl==26 || f->ctl==27){
            if(hypotf(x-f->x0,y-f->y0)>.025f*s.h)f->moved=true;
            if(e->type==SDL_EVENT_FINGER_UP && !overlay_menu_open() && !s.edit && !s.typing){
                if(f->ctl==26 && !f->moved && quantity_panel520() && f->slide_buttons==menuptr_quantity476())
                    outside_press529(*f,"B",2);
                if(f->ctl==27 && !quantity_panel520() && f->btn==menuptr_menu_id() && menuptr_pages()>1 && !menuptr_dialogue518()){
                    int dir=swipe434(x-f->x0,y-f->y0,s.h);
                    if(dir)page460(dir,false);
                }
            }
            if(e->type!=SDL_EVENT_FINGER_MOTION)f->kind=F_NONE;
            return true;
        }
        if(f->ctl==25){
            if(hypotf(x-f->x0,y-f->y0)>.025f*s.h)f->moved=true;
            if(e->type==SDL_EVENT_FINGER_UP && !f->moved &&
               f->slide_buttons==menuptr_menu_id() && outside_menu518(x,y,s.w,s.h,f->btn))
                outside_press529(*f,"B",3);
            if(e->type!=SDL_EVENT_FINGER_MOTION)f->kind=F_NONE;
            return true;
        }
        if(f->ctl==24){
            if(hypotf(x-f->x0,y-f->y0)>.025f*s.h)f->moved=true;
            bool valid=f->part==3?left_guide_hit516(x,y,s.w,s.h)==(int)f->btn:
                f->part==2?menuptr_town_modal512() && modal_outside512(x,y,s.w,s.h):
                f->part==1?guide_info512() && info_outside512(x,y,s.w,s.h):
                guide_hit512(x,y,s.w,s.h)==(int)f->btn;
            if(e->type==SDL_EVENT_FINGER_UP && !f->moved && valid && !overlay_menu_open()){
                static const char *names[]={"A","B","X","Y","LSTICK","RSTICK","L","R","ZL","ZR","PLUS","MINUS","LEFT","UP","RIGHT","DOWN"};
                if(f->part==1 || f->part==2)outside_press529(*f,names[f->btn],3);
                else if(host_input_press(names[f->btn],3) && !f->part){
                    if(f->btn==BTN_Y && (guide_info512() || sheet539()==BTN_Y))shortcut539=-1;
                    else if(f->btn==BTN_ZL || f->btn==BTN_Y || f->btn==BTN_X)remember539(f->btn);
                }
            }
            if(e->type!=SDL_EVENT_FINGER_MOTION)f->kind=F_NONE;
            return true;
        }
        if(f->ctl==23){
            int page,row,editing;
            if(!f->done && e->type==SDL_EVENT_FINGER_MOTION && hubak_touch510(&page,&row,&editing) &&
               fabsf(x-f->swipe)>.025f*s.h && fabsf(x-f->x0)>1.25f*fabsf(y-f->y0)){
                hub_target509=-1;hubak_page510(x>f->swipe?1:-1);
                f->swipe=x;f->done=true;
            }
            if(e->type==SDL_EVENT_FINGER_UP && hubak_touch510(&page,&row,&editing)){
                int dir=swipe434(x-f->x0,y-f->y0,s.h);
                if(f->done){}
                else if(dir){hub_target509=-1;hubak_page510(dir);}
                else if(hypotf(x-f->x0,y-f->y0)<.025f*s.h && f->simple_mode==-3 && editing){
                    hub_target509=-1;host_input_press("A",3);
                }
                else if(hypotf(x-f->x0,y-f->y0)<.025f*s.h && f->simple_mode==-2){
                    hub_target509=-1;host_input_press("X",3);
                }
                else if(hypotf(x-f->x0,y-f->y0)<.025f*s.h && f->simple_mode>=0){
                    hub_target509=f->simple_mode;hub_steps509=0;hub_next509=0;
                }
            }
            if(e->type!=SDL_EVENT_FINGER_MOTION)f->kind=F_NONE;
            return true;
        }
        if(f->ctl==22){
            if(hypotf(x-f->x0,y-f->y0)>.025f*s.h)f->moved=true;
            if(f->part==501){
                if(e->type==SDL_EVENT_FINGER_UP && !f->moved && !overlay_menu_open() &&
                   menuptr_rename_done501()){
                    if(host_input_press("A",2))host_input_press_after("B",6,2);
                    menuptr_rename_clear501();
                }
                if(e->type!=SDL_EVENT_FINGER_MOTION)f->kind=F_NONE;
                return true;
            }
            if(e->type==SDL_EVENT_FINGER_UP && !f->moved && !s.edit && !s.typing &&
               !overlay_menu_open() && hidden465() && outside494(x,y,s.w,s.h) &&
               f->slide_buttons==menuptr_menu_id()){
                if(f->part==501 && menuptr_rename_done501()){
                    if(host_input_press("A",2))host_input_press_after("B",6,2);
                    menuptr_rename_clear501();
                }else outside_press529(*f,"B",2);
            }
            if(e->type!=SDL_EVENT_FINGER_MOTION)f->kind=F_NONE;
            return true;
        }
        if(f->ctl==21){
            if(hypotf(x-f->x0,y-f->y0)>.025f*s.h)f->moved=true;
            if(e->type==SDL_EVENT_FINGER_UP && !f->moved && !s.edit && !s.typing &&
               !overlay_menu_open() && keeper483_finish_ready() && finish486_hit(x,y,s.w,s.h)){
                keeper480_cancel();host_input_press("A",2);
                fprintf(stderr,"[finish486] tap -> A\n");
            }
            if(e->type!=SDL_EVENT_FINGER_MOTION)f->kind=F_NONE;
            return true;
        }
        if(f->ctl==20){
            if(hypotf(x-f->x0,y-f->y0)>.025f*s.h)f->moved=true;
            if(e->type==SDL_EVENT_FINGER_UP && !f->moved && !s.edit && !s.typing &&
               !overlay_menu_open() && !prompt_active529() && keeper480_ready() &&
               cart587(x,y,s.w,s.h,g_render_aspect)==f->simple_mode)keeper480_collect(f->simple_mode);
            if(e->type!=SDL_EVENT_FINGER_MOTION)f->kind=F_NONE;
            return true;
        }
        if(f->ctl==19){
            bool valid=quantity476_valid(*f,quest428_mode(),menuptr_quantity476()) &&
                !overlay_menu_open() && !s.edit && !s.typing;
            if(!valid){f->done=true;f->simple_mode=0;}
            if(valid && (e->type==SDL_EVENT_FINGER_MOTION || e->type==SDL_EVENT_FINGER_UP))
                quantity476_motion(*f,y,s.h);
            if(valid && e->type==SDL_EVENT_FINGER_UP && f->moved && !f->quantity_sent518 && f->simple_mode)
                host_input_press(f->simple_mode>0?"UP":"DOWN",2);
            if(hypotf(x-f->x0,y-f->y0)>.025f*s.h)f->moved=true;
            if(e->type==SDL_EVENT_FINGER_UP && valid && !f->moved && now-f->t0<450*MS)
                host_input_press("A",2);
            if(e->type!=SDL_EVENT_FINGER_MOTION){f->simple_mode=0;f->kind=F_NONE;}
            return true;
        }
        if(f->ctl==18){
            if(hypotf(x-f->x0,y-f->y0)>.025f*s.h)f->moved=true;
            float gx,gy;
            if(e->type==SDL_EVENT_FINGER_UP && !f->moved && !s.edit && !s.typing &&
               !overlay_menu_open() && quest428_mode()==24 && f->part==24 &&
               host_input_menu_point(e->tfinger.x,e->tfinger.y,&gx,&gy)){
                int slot=slot472(gx,gy);
                if(slot>=0 && slot==f->simple_mode && slot/3==keeper472_kind())keeper472_pick(slot);
            }
            if(e->type!=SDL_EVENT_FINGER_MOTION)f->kind=F_NONE;
            return true;
        }
        if(f->ctl==17){
            float dx=x-f->x0,dy=y-f->y0;
            if(hypotf(dx,dy)>.025f*s.h)f->moved=true;
            if(e->type==SDL_EVENT_FINGER_UP && f->part==6 && quest428_mode()==6 &&
               !overlay_menu_open() && !s.edit && !s.typing){
                int dir=swipe434(dx,dy,s.h);
                float gx,gy;
                if(dir)host_input_press(dir>0?"R":"L",2);
                else if(!f->moved && host_input_menu_point(e->tfinger.x,e->tfinger.y,&gx,&gy)){
                    int arrow=detail433(6,gx,gy);
                    if(arrow && arrow==(int)f->step_at)host_input_press(arrow==1?"L":"R",2);
                    else if(!arrow && !f->step_at && f->btn && f->btn==menuptr_menu_id()){
                        int cell=menuptr_hit(gx,gy);
                        if(cell>=0)menuptr_touch_select_at(cell,true,gx,gy);
                    }
                }
            }
            if(e->type!=SDL_EVENT_FINGER_MOTION)f->kind=F_NONE;
            return true;
        }
        if(f->ctl==16){
            if(hypotf(x-f->x0,y-f->y0)>.025f*s.h)f->moved=true;
            float gx=0,gy=0;
            bool mapped=host_input_menu_point(e->tfinger.x,e->tfinger.y,&gx,&gy);
            unsigned active470=keeper470_training()?0x967514:keeper470_transfer()?0x966238:keeper466_cursor();
            int action=mapped?keeper468_action(active470,keeper468_quantity(),gx,gy):0;
            if(!overlay_menu_open() && quest428_mode()==24 && (action==(int)f->btn || ((f->btn==3 || f->btn==4) && keeper470_training()))){
                if(f->btn==1 && e->type==SDL_EVENT_FINGER_MOTION &&
                   fabsf(y-f->swipe_y)>=s.h*.035f && now>=f->step_at){
                    host_input_press(y<f->swipe_y?"UP":"DOWN",2);
                    f->swipe_y=y;f->step_at=now+100*MS;
                }
                if(e->type==SDL_EVENT_FINGER_UP){
                    int dir=swipe434(x-f->x0,y-f->y0,s.h);
                    if((f->btn==3 || f->btn==4) && dir)keeper470_adjust(f->btn==3?0:1,dir);
                    else if(!f->moved && now-f->t0<450*MS){
                        if(f->btn==3 || f->btn==4 || f->btn==5){
                            int row=f->btn==3?0:f->btn==4?1:2;
                            if(f->btn==3 || f->btn==4)keeper470_adjust(row,1);
                            else menuptr_touch_select_at(row,true,gx,gy);
                        }else host_input_press("A",2);
                    }
                }
            }
            if(e->type!=SDL_EVENT_FINGER_MOTION)f->kind=F_NONE;
            return true;
        }
        if(f->ctl==15){
            float dx=x-f->x0,dy=y-f->y0;
            if(hypotf(dx,dy)>.025f*s.h)f->moved=true;
            if(f->part==25 && f->ctl==15 && f->btn==2){
                if(quest428_mode()!=25 || overlay_menu_open() || s.typing || s.edit){
                    f->done=true;f->simple_mode=0;
                }else if(!f->done && e->type==SDL_EVENT_FINGER_MOTION &&
                         fabsf(x-f->swipe)>=s.h*.009f && (f->simple_mode || fabsf(dx)>fabsf(dy))){
                    f->simple_mode=x>f->swipe?1:-1;f->swipe=x;f->moved=true;
                }
            }
            if(e->type==SDL_EVENT_FINGER_UP && !overlay_menu_open() && !s.typing && !s.edit){
                if(f->part==25 && f->btn==2 && !f->done && !f->simple_mode && quest428_mode()==25 &&
                   fabsf(dx)>=s.h*.009f && fabsf(dx)>fabsf(dy)){
                    host_input_press(dx>0?"RIGHT":"LEFT",2);f->moved=true;
                }
                int dir=(f->part==25 && f->btn==2)?0:swipe434(dx,dy,s.h);
                bool tap=!f->moved && now-f->t0<450*MS;
                if(f->part==quest428_mode()){
                    if(dir && f->btn==3)host_input_press(dir>0?"STICK_RIGHT":"STICK_LEFT",3);
                    else if(dir && f->btn)host_input_press(f->btn==1?(dir>0?"R":"L"):(dir>0?"RIGHT":"LEFT"),2);
                    else if(tap && f->part==25){
                        float gx=640+(x-s.w*.5f)*720/s.h,gy=y*720/s.h;
                        if(gx>=1090 && gy>=610)host_input_press(gy<648?"X":gy<685?"A":"MINUS",2);
                        else if(f->btn==1)host_input_press(gx<220?"L":"R",2);
                        else if(gx>=460 && gx<=820 && gy>=545)host_input_press("A",2);
                    }else if(tap && f->slide_buttons==menuptr_menu_id()){
                        float gx=0,gy=0;
                        bool ok=host_input_menu_point(e->tfinger.x,e->tfinger.y,&gx,&gy);
                        if(ok)menuptr_focus_point494(gx,gy);
                        int cell=ok?menuptr_hit(gx,gy):MENUPTR_NONE;
                        if(cell>=0 && cell==f->simple_mode)menuptr_touch_select_at(cell,true,gx,gy);
                        else if(cell==MENUPTR_PAGE_LEFT || cell==MENUPTR_PAGE_RIGHT)page460(cell==MENUPTR_PAGE_LEFT?-1:1,true);
                        else if(cell==MENUPTR_NONE && (!ok || gx<10 || gx>1270 || gy>580 || gy<12))
                            outside_press529(*f,"B",2);
                    }
                }
            }
            if(e->type!=SDL_EVENT_FINGER_MOTION)f->kind=F_NONE;
            return true;
        }
        if(f->ctl==11){
            if(quest428_mode()!=23 || overlay_menu_open() || s.edit || s.typing)f->done=true;
            if(hypotf(x-f->x0,y-f->y0)>.023f*s.h)f->moved=true;
            if(!f->done && e->type!=SDL_EVENT_FINGER_CANCELED){
                float delta=y-f->swipe_y;
                if(fabsf(delta)>=.032f*s.h && now>=f->step_at){
                    host_input_press(delta<0?"UP":"DOWN",2);
                    f->step_at=now+110*MS;f->swipe_y=y;f->moved=true;
                }else if(e->type==SDL_EVENT_FINGER_UP && !f->moved && now-f->t0<450*MS)
                    host_input_press("A",2);
            }
            if(e->type!=SDL_EVENT_FINGER_MOTION)f->kind=F_NONE;
            return true;
        }
        if(f->ctl==10){
            if(hypotf(x-f->x0,y-f->y0)>.025f*s.h)f->moved=true;
            if(e->type==SDL_EVENT_FINGER_UP && quest428_mode()==15 && !overlay_menu_open()){
                int dir=swipe434(x-f->x0,y-f->y0,s.h);
                if(dir)host_input_press(dir>0?"R":"L",2);
                else if(!f->moved && f->btn<2)host_input_press(f->btn?"R":"L",2);
            }
            if(e->type!=SDL_EVENT_FINGER_MOTION)f->kind=F_NONE;
            return true;
        }
        if(f->ctl==9){
            if(hypotf(x-f->x0,y-f->y0)>.025f*s.h)f->moved=true;
            if(e->type==SDL_EVENT_FINGER_UP && quest428_mode()==14 && !overlay_menu_open()){
                float mx,my;
                int dir=swipe434(x-f->x0,y-f->y0,s.h);
                if(dir && f->btn>=10 && f->btn<17)host_input_press(dir<0?"RIGHT":"LEFT",2);
                else if(!f->moved && host_input_menu_point(e->tfinger.x,e->tfinger.y,&mx,&my)
                        && decoration454_hit(mx,my)==(int)f->btn)decoration454_press(f->btn);
            }
            if(e->type!=SDL_EVENT_FINGER_MOTION)f->kind=F_NONE;
            return true;
        }
        if(f->ctl==8){
            if(hypotf(x-f->x0,y-f->y0)>.025f*s.h)f->moved=true;
            if(e->type==SDL_EVENT_FINGER_UP && !f->moved && !overlay_menu_open() &&
               footer444_hit(x,y,s.w,s.h)==(int)f->btn){
                static const char *names[]={"A","B","X","Y","LSTICK","RSTICK","L","R","ZL","ZR","PLUS","MINUS","LEFT","UP","RIGHT","DOWN"};
                if(f->btn<16)host_input_press(names[f->btn],2);
            }
            if(e->type!=SDL_EVENT_FINGER_MOTION)f->kind=F_NONE;
            return true;
        }

        if(hypotf(x-f->x0,y-f->y0)>.025f*s.h)f->moved=true;
        float mx,my;
        if(e->type==SDL_EVENT_FINGER_UP && f->part && f->part==quest428_mode() && !overlay_menu_open()){
            int direction=swipe434(x-f->x0,y-f->y0,s.h);
            if(f->ctl==13 && f->part==24 && !f->moved && now-f->t0<450*MS)
                outside_press529(*f,"B",2);
            if(f->ctl==5 && (direction<0 || (!f->moved && now-f->t0<450*MS &&
               ((!is_quest_counter(f->part) && x>=s.w*.95f && y>=s.h*.3f && y<=s.h*.7f) ||
                (is_quest_counter(f->part) && (!host_input_menu_point(e->tfinger.x,e->tfinger.y,&mx,&my) ||
                 counter_outside(f->part,x,mx,my,s.w,s.h)))))))outside_press529(*f,"B",2);
            if(f->ctl==3 && direction)host_input_press(direction<0?"L":"R",2);
            if(f->ctl==4 && f->btn && f->btn==menuptr_menu_id()){
                if(direction)page460(direction,false);
                else if(!f->moved && host_input_menu_point(e->tfinger.x,e->tfinger.y,&mx,&my)){
                    int target=menuptr_hit(mx,my);
                    if(target>=0)menuptr_touch_select_at(target,true,mx,my);
                    else if(target==MENUPTR_PAGE_LEFT || target==MENUPTR_PAGE_RIGHT)
                        page460(target==MENUPTR_PAGE_LEFT?-1:1,true);
                }
            }
            if(f->ctl==6 && !f->moved && !menuptr_cursor_ran(200*MS) && !menuptr_open())host_input_press("A",2);
            if(f->ctl==7 && !f->moved && host_input_menu_point(e->tfinger.x,e->tfinger.y,&mx,&my)
               && menuptr_pigment_cell(mx,my)==(int)f->btn)
                menuptr_pigment_tap(mx,my);
        }
        if(e->type==SDL_EVENT_FINGER_UP && f->part && f->ctl<=2 && !f->moved && now-f->t0<450*MS &&
           f->part==quest428_mode() && !overlay_menu_open()){
            bool mapped=host_input_menu_point(e->tfinger.x,e->tfinger.y,&mx,&my);
            if(f->ctl && mapped && f->ctl==page435(f->part,x,mx,my,s.w,s.h))
                host_input_press(f->ctl==1?"L":"R",2);
            else if(!f->ctl && (mapped ? counter_outside(f->part,x,mx,my,s.w,s.h) : is_quest_counter(f->part)))
                outside_press529(*f,"B",2);
        }
        if(e->type!=SDL_EVENT_FINGER_MOTION) f->kind=F_NONE;
        return true;
    }
    if(f->kind==F_GAME_MENU && f->part==499){
        if(hypotf(x-f->x0,y-f->y0)>.025f*s.h)f->moved=true;
        if(e->type==SDL_EVENT_FINGER_UP && !f->moved && f->ctl>=0 &&
           menuptr_style462() && f->btn==menuptr_menu_id() && !overlay_menu_open()){
            float unit=fminf(s.w/1280.f,s.h/720.f);
            int row=int((y/unit-98)/38.5f);
            if(row==f->ctl && row<6)menuptr_touch_select_at(row,true,1074,118+36*row);
        }
        if(e->type!=SDL_EVENT_FINGER_MOTION)f->kind=F_NONE;
        return true;
    }
    if(f->kind==F_GAME_MENU && f->part==497){
        if(hypotf(x-f->x0,y-f->y0)>.025f*s.h)f->moved=true;
        if(e->type==SDL_EVENT_FINGER_UP && !f->done && !f->moved && f->ctl>=0 &&
           !overlay_menu_open() && !s.edit && !s.typing && menuptr_title_menu() &&
           f->btn==menuptr_menu_id() && f->ctl==title497_hit(x,y,s.w,s.h,g_render_aspect)){
            menuptr_touch_select_at(f->ctl,true,640,185+84*f->ctl);
            tap_due(gesture_key(F_GAME_MENU,f->ctl));
        }
        if(e->type!=SDL_EVENT_FINGER_MOTION)f->kind=F_NONE;
        return true;
    }
    if (f->kind == F_GAME_MENU) {
        menu_touch_event(s, *f, e, x, y);
        return true;
    }
    if (f->kind == F_MENU) {
        if (overlay_menu_open() && f->part) to_menu(e);
        if (e->type != SDL_EVENT_FINGER_MOTION) f->kind = F_NONE;
        return true;
    }
    // Keep the R contact anchored through release, including a final UP without MOTION.
    // Other contacts retain their own positions and the normal F_CAMERA aiming path.
    if(s.layout.ranged_three565 && s.in_quest && !s.menu && !s.edit &&
       scoped_r_control(*f) && weapon_ranged(weapon_hunter())){
        x=f->x0; y=f->y0;
    }
    if (e->type == SDL_EVENT_FINGER_MOTION) {
        float dx = x - f->x, dy = y - f->y;
        adaptive_resolve(s, *f, x, y, event_ns, true);
        bool was_moved = f->moved;
        const float simple_distance = f->kind == F_SIMPLE
            ? s.h * config_live_simple_touch_distance(f->simple_mode) * .01f : .025f * s.h;
        if (hypotf(x - f->x0, y - f->y0) > simple_distance) f->moved = true;
        const bool sliding_button = f->kind == F_BUTTON && finger_slide_mode(*f) == TOUCH_DRAG_HOLD_COMBO &&
                                    !f->camera_drag_blocked && !is_dpad(f->ctl) && !is_combo(f->ctl) &&
                                    !item_gesture(*f);
        if (sliding_button && hypotf(dx, dy) >= .006f * s.h) {
            if (finger_slide_mode(*f) == TOUCH_DRAG_HOLD_COMBO && f->slide_active && now - f->step_at >= SLIDE_RELEASE_IDLE_NS) {
                f->slide_active = false;
                f->slide_buttons = 0;
            }
            f->step_at = now;
        }
        if (f->kind == F_SIMPLE && f->moved) {
            f->kind = F_CAMERA;
            s.cam_dx += x - f->x0, s.cam_dy += y - f->y0, s.cam_ns = now;
            f->x = x, f->y = y;
            return true;
        }
        if (f->kind == F_ARTS && f->moved) f->kind = F_CAMERA, dx = x - f->x0, dy = y - f->y0;  // (a drag: the camera)
        if (f->kind == F_CAMERA && s.menu) {  // a drag moves the cursor, following the finger, a step every so far
            f->swipe += dx, f->swipe_y += dy;
            float ax = fabsf(f->swipe), ay = fabsf(f->swipe_y), step = .075f * s.h;
            if (now >= s.step_ns && std::max(ax, ay) >= step) {
                bool across = ax > ay;
                pulse(s, across ? (f->swipe > 0 ? DPAD_RIGHT : DPAD_LEFT) : (f->swipe_y > 0 ? DPAD_DOWN : DPAD_UP), 70 * MS);
                s.step_ns = now + 130 * MS;  // (time to let go between steps: the game reads a press, not a hold)
                f->swipe = across ? f->swipe - copysignf(step, f->swipe) : 0;
                f->swipe_y = across ? 0 : f->swipe_y - copysignf(step, f->swipe_y);
                tap_due(gesture_key(F_CAMERA,2*across+((across?dx:dy)>0)));
            }
        } else if (f->kind==F_BUTTON && !f->done && !f->radial && !s.menu && !s.edit && !s.typing &&
                   s.in_quest && s.h>0 && finger_buttons(*f)==B(BTN_X) && weapon_drawn()==1 &&
                   weapon_ranged(weapon_hunter())==WEAPON_BOW && weapon_bow_type() &&
                   base_drag_mode()==TOUCH_DRAG_CAMERA) {
            if(f->moved){
                bow_screen607(weapon_hunter(),dx/s.h,dy/s.h,true);
                s.cam_ns=now;
            }
        } else if (scoped_r_control(*f) && !f->done && !s.menu && !s.edit) {
            if (f->moved && s.h > 0 && s.detected_weapon==15) {
                s.cam_dx += dx;s.cam_dy += dy;
            } else if (f->moved && s.h > 0) {
                // Use event-to-event displacement; crossing the threshold does not
                // retroactively replay movement that occurred before recognition.
                s.cam_ns = now;
                if(weapon_ranged(weapon_hunter())!=0)
                    drag606(weapon_hunter(),-dx*(230.f/s.h)*config_live_touch_camera()*config_live_scope_x()*config_live_mouse_sensitivity(),
                                         -dy*(92.f/s.h)*config_live_touch_camera()*config_live_scope_y());
                else {
                    s.cam_dx += dx;
                    reticle_lift_add(-dy * (92.f / s.h) * config_live_touch_camera() * config_live_scope_y());
                }
            }
        } else if (!(base_drag_mode() == TOUCH_DRAG_CAMERA && f->kind == F_BUTTON && f->ctl == C_R &&
                     weapon_ranged(weapon_hunter())) && move_bow_drag(s, *f, x, y, now)) {
            // Charge direction has its own channel; ordinary camera/aim drags stay below.
        } else if (move_button_camera(s, *f, x, y, was_moved, now)) {
            update_button_slide(s, f, x, y, now);
        } else if (f->kind == F_CAMERA) {
            // A second finger on blank space uses the same elevation channel as
            // dragging R itself; never send that vertical movement twice.
            uint64_t held = 0; int32_t axes[4];
            input_get(&held, axes);
            bool scoped = s.in_quest && !s.menu && !s.edit && s.h > 0 && weapon_drawn() == 1 &&
                weapon_ranged(weapon_hunter()) && ((held | s.held) & B(BTN_R));
            uint32_t bow607=weapon_hunter();
            bool x607=((held|s.held)&B(BTN_X))!=0;
            if(s.in_quest && !s.menu && !s.typing && !s.edit && s.h>0 && !overlay_menu_open() &&
               weapon_ranged(bow607)==WEAPON_BOW && weapon_drawn()==1 &&
               (!scoped || (weapon_bow_type() && x607))){
                bow_screen607(bow607,dx/s.h,dy/s.h,x607 || weapon_aiming(bow607));
            }else if(scoped)
                drag606(weapon_hunter(),-dx*(230.f/s.h)*config_live_touch_camera()*config_live_scope_x()*config_live_mouse_sensitivity(),
                                     -dy*(92.f/s.h)*config_live_touch_camera()*config_live_scope_y());
            else {
                s.cam_dx += dx;
                s.cam_dy += dy;
            }
            s.cam_ns = now;
        } else if (f->kind == F_STICK) stick_to(s, x, y);
        else if (item_gesture(*f)) {  // Keep the same finger for continuous selection and reversals.
            item_motion(s, *f, dx, dy, now);
        } else if (f->kind == F_BUTTON && is_dpad(f->ctl)) {  // the d-pad: the direction the thumb is in now
            int part = dpad_part(place(s.layout, f->ctl, s.w, s.h), x, y, f->part);
            if (part != f->part) f->part = part, recompute_held(s), tap_due(control_key(f->ctl,part));
        } else if (!classic && f->kind == F_BUTTON && (f->ctl == C_ATTACK || f->ctl == C_CORNER)) {  // sliding along it: another part
            int part = 0, c = hit(s.layout, x, y, s.w, s.h, &part, 1.22f, false, false, s.in_quest, false, control_profile(s));
            if (c == f->ctl && part != f->part) f->part = part, recompute_held(s), tap_due(control_key(f->ctl,part));
        } else if (!classic && f->kind == F_BUTTON && (f->ctl == C_HEAVY || f->ctl == C_LIGHT)) {  // from one attack to the other
            int part = 0, c = hit(s.layout, x, y, s.w, s.h, &part, 1.22f, false, false, s.in_quest, false, control_profile(s));
            if ((c == C_HEAVY || c == C_LIGHT) && (c != f->ctl || part != f->part)) f->ctl = c, f->part = part, recompute_held(s), tap_due(control_key(f->ctl,part));
        } else if (!classic && f->kind == F_BUTTON && (f->ctl == C_DODGE || f->ctl == C_R)) {  // a thumb sliding onto the attacks
            int part = 0, c = hit(s.layout, x, y, s.w, s.h, &part, 1.22f, false, false, s.in_quest, false, control_profile(s));
            if (c == C_ATTACK || c == C_CORNER || c == C_HEAVY || c == C_LIGHT) f->ctl = c, f->part = part, recompute_held(s);
        }
        f->x = x, f->y = y;
        if (sliding_button && hypotf(dx, dy) >= .006f * s.h) recompute_held(s);
        return true;
    }
    // up / cancelled. (Where the finger lifted counts too: a quick flick can come with no motion between its down and
    // its up, and on the item bar that was a tap: the item used instead of the bar turned)
    if (e->type == SDL_EVENT_FINGER_UP) adaptive_resolve(s, *f, x, y, event_ns, true);
    bool was_moved = f->moved;
    const float release_distance = f->kind == F_SIMPLE
        ? s.h * config_live_simple_touch_distance(f->simple_mode) * .01f : .025f * s.h;
    if (hypotf(x - f->x0, y - f->y0) > release_distance) f->moved = true;
    const bool sliding_button = f->kind == F_BUTTON && finger_slide_mode(*f) == TOUCH_DRAG_HOLD_COMBO &&
                                !f->camera_drag_blocked && !is_dpad(f->ctl) && !is_combo(f->ctl) &&
                                !item_gesture(*f);
    if (sliding_button && hypotf(x - f->x, y - f->y) >= .006f * s.h) f->step_at = now;
    if (e->type == SDL_EVENT_FINGER_UP &&
        ((base_drag_mode() == TOUCH_DRAG_CAMERA && f->kind == F_BUTTON && f->ctl == C_R &&
          weapon_ranged(weapon_hunter())) || !move_bow_drag(s, *f, x, y, now)) &&
        move_button_camera(s, *f, x, y, was_moved, now)) {
        const uint64_t previous = f->slide_buttons;
        update_button_slide(s, f, x, y, now);

    }
    if (s.bow_drag_finger == f - s.f) {
        bool cancel = e->type == SDL_EVENT_FINGER_CANCELED;
        mousecam_bow_drag_end(cancel);
        s.bow_drag_finger = -1;
        if (cancel) s.bow_drag_hunter = 0;
    }
    if (item_gesture(*f) && e->type == SDL_EVENT_FINGER_UP && !f->done)
        item_motion(s, *f, x - f->x, y - f->y, now);
    bool tap = !f->moved && now - f->t0 < 300 * MS && e->type == SDL_EVENT_FINGER_UP;
    bool cancel = e->type == SDL_EVENT_FINGER_CANCELED;
    if (scoped_r_control(*f) && !cancel && s.drawn == 1 && (f->moved || now-f->t0 >= 180*MS)) {
        if (weapon_ranged(weapon_hunter()) == WEAPON_BOWGUN) {
            uint32_t updates = combowin_input_updates() - f->aim_down_update;
            uint64_t tick = updates ? (now-f->t0)/updates : 16666667ull;
            uint64_t minimum = 250*MS + 3*std::clamp<uint64_t>(tick, 4*MS, 100*MS);
            if (now-f->t0 < minimum) pulse(s, B(BTN_R), minimum-(now-f->t0));
        } else {
            s.bow_exit_requested = true;
            s.bow_exit_deadline = now + 1500*MS;
        }
    }
    const bool resolved_gesture = finger_slide_mode(*f) == TOUCH_DRAG_COMBO_WINDOW &&
        combo_gesture_button(*f) && !f->done && (!is_combo(f->ctl) || f->slide_committed);
    if (resolved_gesture) {
        if (!cancel && !f->slide_committed) tap_due(control_key(f->ctl,f->part));
        if (!cancel) pulse(s, finger_buttons(*f) | f->slide_buttons, MIN_PRESS);
        f->done = true;
        recompute_held(s);
    }
    const bool slid_button = finger_slide_mode(*f) == TOUCH_DRAG_HOLD_COMBO && f->kind == F_BUTTON && f->slide_active;
    if (slid_button) {
        f->slide_active = false;
        f->slide_buttons = 0;
        f->done = true;
        recompute_held(s);
    }
    if (f->kind == F_SIMPLE && tap && !cancel && !f->done && simple_touch_mode(s) == f->simple_mode) {
        if (s.simple_last_tap_ns && now - s.simple_last_tap_ns <= 300 * MS) {
            s.simple_r_held = s.simple_previous_hold;
            pulse(s, B(BTN_R), MIN_PRESS);
            s.simple_last_tap_ns = 0;
        } else {
            s.simple_previous_hold = s.simple_r_held;
            s.simple_r_held = !s.simple_r_held;
            s.simple_last_tap_ns = now;
        }
        tap_due(B(BTN_R));
    }
    if (f->kind == F_BUTTON && !slid_button && !is_combo(f->ctl) && !f->done && !cancel && now - f->t0 < MIN_PRESS) {  // (a quick tap is held long enough for the game,
        uint64_t b = finger_buttons(*f);                                                 // which reads the buttons at
        if (b) pulse(s, b, MIN_PRESS - (now - f->t0), 0, is_dpad(f->ctl));              // its own update rate)
    }
    if (f->kind == F_BUTTON && is_combo(f->ctl) && !f->done && !cancel &&
        f->combo_simultaneous) {
        const uint64_t elapsed = now - f->t0;
        if (elapsed < MIN_PRESS && f->btn) pulse(s, f->btn, MIN_PRESS - elapsed);
    } else if(f->kind==F_BUTTON && is_combo(f->ctl) && !f->done && !cancel) {
        unsigned count=1;for(const char *q=f->combo_order;*q;q++)if(*q=='+')count++;
        uint64_t elapsed=now-f->t0;
        for(unsigned k=0;k<count;k++) {
            uint64_t at=k*COMBO_STEP;
            if(k+1<count && at+COMBO_STEP<=elapsed)continue;
            uint64_t delay=at>elapsed?at-elapsed:0;
            uint64_t finish=at+(k+1==count?MIN_PRESS:COMBO_STEP);
            if(elapsed>=finish)continue;
            uint64_t duration=finish-elapsed-delay;
            pulse(s,ordered_combo_prefix(f->combo_order,k+1),duration,delay);
        }
    }
    if (f->kind == F_STICK) s.stick_on = false, s.run = false;
    if (f->kind == F_EDIT) s.pinch = false;
    if (item_gesture(*f) && cancel) cancel_item_gestures(s);
    if (f->kind == F_ITEM && tap && !f->done && !f->bar_open && !f->part && now - f->t0 < 220 * MS &&
        fabsf(f->swipe) < .02f * s.h && fabsf(f->swipe_y) < .02f * s.h) {
        if(s.wheel_binding>=0 && s.wheel_cat){
            uint16_t actions[8],slot=0;
            if(hudbar_prowler_copy(actions,&slot) && slot>=1 && slot<=8 && actions[slot-1]){
                bind_wheel(s,actions[slot-1]);
                tap_due(gesture_key(F_WHEEL,3+actions[slot-1]));
            }
        } else if (s.wheel_binding >= 0 && !s.wheel_cat) {
            HudSlot items[HUDBAR_SLOTS];
            const int count = hudbar_copy(items, HUDBAR_SLOTS);
            const auto selected = hudbar_selected_mgr();
            for (int i = 0; i < count; ++i) {
                if (items[i].mgr_slot == selected && items[i].id) {
                    bind_wheel(s, items[i].id);
                    tap_due(gesture_key(F_WHEEL,3+items[i].id));
                    break;
                }
            }
        } else {
            pulse(s, B(BTN_Y), 80 * MS), tap_due(B(BTN_Y));
        }
    }
    if (f->kind == F_ARTS && tap && !f->done && f->part >= 0 && f->part < 3) {
        uint64_t buttons = weapon_art_buttons(f->part);
        if (buttons) {
            pulse(s, buttons, 120 * MS, 0, false, true),
                s.art_row = f->ctl, s.art_flash = now + 250 * MS, tap_due(buttons);
            fprintf(stderr, "[touch] Hunter Art tap: row %d slot %d buttons %llx\n", f->ctl + 1, f->part + 1,
                    (unsigned long long)buttons);
        }
    }
    if (f->kind == F_TARGET && !f->done && !cancel && e->type==SDL_EVENT_FINGER_UP &&
        !s.menu && !overlay_menu_open() && !s.typing) {
        const int dir=swipe434(x-f->x0,y-f->y0,s.h);
        if(config_live_lock_on()) {
            if(dir){
                tap_due(gesture_key(F_TARGET,10+dir));s.lock=true;s.hunt_ns=now;mousecam_target_cycle(dir);
            }else if(!f->moved && now-f->t0<500*MS){
                Zones tz=zones();Rect tr=zone_rect(tz,TZ_TARGET,s.w,s.h);
                if(f->part>=0 && target_hit530(tz,tr,x,y)==f->part){
                    tap_due(gesture_key(F_TARGET,f->part));s.lock=mousecam_target_tap530(f->part);s.hunt_ns=now;
                }
            }
        } else if(tap) {
            tap_due(gesture_key(F_TARGET,20));
            pulse(s,B(BTN_L),60*MS);
        }
    }
    // the settings button: a tap opens the port's menu (a long press opened the editor: touch_input)
    if (f->kind == F_BUTTON && f->ctl == C_SETTINGS && !f->done && e->type == SDL_EVENT_FINGER_UP) overlay_toggle_settings();
    if (s.menu || s.edit || s.typing || overlay_menu_open()) s.tap_ns = 0;  // (in the game's menus L turns pages: no double tap there)
    else if(f->kind==F_CAMERA && tap && !f->done && !s.edit && !s.typing && s.in_quest &&
            !overlay_menu_open() && s.w>0 && s.h>0 && config_point611() && scope611(weapon_hunter())){
        point611_add(weapon_hunter(),x/s.w,y/s.h);s.tap_ns=0;s.cam_ns=now;
    }
    else if (f->kind == F_CAMERA && tap && !f->done && !scope611(weapon_hunter()) &&
             !weapon_aiming(weapon_hunter())) {
        const int mode = config_camera_tap_l();
        if (mode == 1 || (mode == 2 && s.tap_ns && now - s.tap_ns <= 300 * MS)) {
            pulse(s, B(BTN_L), MIN_PRESS);
            s.tap_ns = 0;
        } else s.tap_ns = mode == 2 ? now : 0;
    }
    f->kind = F_NONE;
    recompute_held(s);
    return true;
}



extern "C" bool touch_prowler_center_use(void) {
    std::lock_guard<std::mutex> lock(g_lock);
    if (!g_touch_cat_bar || !hud_touch_active(g_s)) return false;
    HudSlot items[HUDBAR_SLOTS]; int window[5];
    int count=bar_snapshot(g_s,items,window), center=window[2];
    if (center>=0 && center<count && items[center].id)
        hudbar_prowler_use(items[center].mgr_slot-1,items[center].id);
    return true; // Empty centre must not leak Y to a stale native selection.
}

extern "C" void touch_pad_hud(bool connected, uint64_t physical, uint64_t *buttons, int stick_x, int stick_y, int *rx, int *ry) {
    std::lock_guard<std::mutex> lock(g_lock);
    State &s = g_s;
    const uint64_t previous = s.pad_hud_held, pressed = physical & ~previous;
    s.pad_hud_held = physical;
    s.pad_item_latched &= physical;
    const bool active = connected && hud_touch_active(s);
    const bool eligible = active && hud_has_wheel(config_live_touch_hud());
    const bool bar_shortcuts = active && hud_has_bar(config_live_touch_hud());
    const bool cat = s.detected_weapon == 15;
    const bool shoulder = physical & B(BTN_L);
    // L by itself remains a native hold (ammo pouch/camera). Only an owned
    // shortcut or wheel may suppress it, never the entire six-slot HUD mode.
    const bool ammo_chord = (s.detected_weapon == 4 || s.detected_weapon == 6) &&
                            shoulder && !s.pad_wheel && (physical & (B(BTN_X)|B(BTN_B)));
    if (ammo_chord && !hudbar_controller_use_pending()) {
        s.pad_l_chord = true;
        *buttons |= physical & (B(BTN_L)|B(BTN_X)|B(BTN_B));
        return;
    }
    if (shoulder && (s.pad_wheel || hudbar_controller_use_pending())) *buttons &= ~B(BTN_L);
    const uint64_t now = SDL_GetTicksNS();
    if (!active) { s.pad_l_since = 0; s.pad_l_chord = false; s.pad_wheel = false; return; }
    if (shoulder && !(previous & B(BTN_L))) { s.pad_l_since = now; s.pad_l_chord = false; }
    constexpr int directions[] = {BTN_LEFT, BTN_UP, BTN_DOWN, BTN_RIGHT};
    const uint64_t bar_keys = B(BTN_LEFT)|B(BTN_UP)|B(BTN_DOWN)|B(BTN_RIGHT)|B(BTN_Y)|B(BTN_A);
    if (shoulder) {
        if (bar_shortcuts) {
            *buttons &= ~(physical & bar_keys);
            if (physical & bar_keys) *buttons &= ~B(BTN_L);
        }
        if (eligible) *buttons &= ~(physical & B(BTN_LSTICK));
        if (pressed & (bar_keys | B(BTN_LSTICK))) s.pad_l_chord = true;
        if (eligible && (pressed & B(BTN_LSTICK))) {
            if (s.pad_wheel) {
                s.pad_wheel = s.wheel_open = false;
                s.wheel_binding = s.pad_wheel_slot = -1;
                s.pad_wheel_tracking = false;
                s.pad_wheel_turn = 0;
                s.pad_wheel_slot_since = 0;
                return;
            }
            for (Finger &f : s.f) if (f.kind == F_WHEEL) f = {};
            s.pad_wheel = s.wheel_open = true;
            s.wheel_cat = cat;
            s.wheel_binding = s.pad_wheel_slot = -1;
            s.pad_wheel_tracking = false; s.pad_wheel_turn = 0; s.pad_wheel_slot_since = 0;
        }
        if (bar_shortcuts && !s.pad_wheel) {
            const int direction = (pressed & B(BTN_Y)) ? -1 : (pressed & B(BTN_A)) ? 1 : 0;
            if (direction) {
                if (cat) {
                    itembar_prowler_scroll(direction);
                } else itembar_scroll(direction, "controller-L");
                s.item_dir = direction; s.item_flash = now + 200 * MS; s.item_anim_ns = now;
            }
            for (int i = 0; i < 4; ++i) {
                if (!(pressed & B(directions[i])) || (s.pad_item_latched & B(directions[i]))) continue;
                // One physical press owns exactly one request, until this direction is released.
                s.pad_item_latched |= B(directions[i]);
                HudSlot items[HUDBAR_SLOTS]; int window[5];
                const int count = bar_snapshot(s, items, window);
                constexpr int slot_for_direction[] = {0,1,3,4};
                const int index = window[slot_for_direction[i]];
                if (index >= 0 && index < count && items[index].id) {
                    if (cat) hudbar_prowler_use(items[index].mgr_slot-1, items[index].id);
                    else hudbar_queue_controller_item(items[index].id);
                }
                break;
            }
        }
    }
    if (!s.pad_wheel) return;
    *rx = *ry = 0;
    *buttons &= ~B(BTN_L);
    if (!eligible || !shoulder || s.wheel_cat != cat) {
        s.pad_wheel = s.wheel_open = false; s.pad_wheel_slot = -1;
        s.pad_wheel_tracking = false; s.wheel_binding = -1; return;
    }
    if (s.wheel_binding >= 0) {
        // Binding remains latched after the stick returns to centre. These
        // presses record the item and never dispatch use/navigation actions.
        *buttons &= ~(physical & bar_keys);
        constexpr int bind_buttons[] = {BTN_LEFT, BTN_UP, BTN_Y, BTN_DOWN, BTN_RIGHT};
        for (int position=0; position<5; ++position) {
            if (!(pressed & B(bind_buttons[position]))) continue;
            HudSlot items[HUDBAR_SLOTS]; int window[5];
            const int count = bar_snapshot(s,items,window);
            const int index = window[position];
            if (index >= 0 && index < count && items[index].id) {
                bind_wheel(s,items[index].id);
                s.pad_wheel = false; s.pad_wheel_slot = -1;
                s.pad_wheel_tracking = false; s.pad_wheel_slot_since = 0;
                se_switch_trigger();
            }
            return;
        }
        return;
    }
    if (hypotf(stick_x,stick_y) >= 10500.f) {
        const float angle = atan2f(-stick_y,stick_x);
        if (s.pad_wheel_tracking) {
            s.pad_wheel_turn += remainderf(angle-s.pad_wheel_angle,2*PI);
            if (fabsf(s.pad_wheel_turn) >= 2*PI-.001f) {
                int &page = s.wheel_page[cat];
                page = (page + (s.pad_wheel_turn > 0 ? 1 : 2)) % 3;
                s.pad_wheel_turn -= copysignf(2*PI,s.pad_wheel_turn);
                s.pad_wheel_slot_since = now;
                save_wheel(s);
            }
        }
        s.pad_wheel_angle = angle; s.pad_wheel_tracking = true;
        const int slot = (int)lroundf(angle/.785398163f+2.f)&7;
        if (slot != s.pad_wheel_slot) {
            se_switch_trigger(); s.pad_wheel_slot_since = now;
        }
        if (s.pad_wheel_slot_since && now-s.pad_wheel_slot_since >= 1500*MS)
            s.wheel_binding = slot;
        s.pad_wheel_slot = slot;
        return;
    }
    const int slot = s.pad_wheel_slot;
    if (slot >= 0) { s.pad_l_chord=true; *buttons &= ~B(BTN_L); }
    if (slot < 0) return; // Opening with a centred stick never uses an item.
    s.pad_wheel_slot = -1; s.pad_wheel = s.wheel_open = false;
    s.pad_wheel_tracking = false;
    const uint16_t id = s.wheel_items[cat][s.wheel_page[cat]][slot];
    if (!id) return;
    if (cat) {
        uint16_t actions[8];
        if (hudbar_prowler_copy(actions,nullptr)) for (unsigned i=0;i<8;++i)
            if (actions[i]==id) { hudbar_prowler_use(i,id); break; }
    } else hudbar_queue_controller_wheel(id, s.wheel_mode);
}

extern "C" uint64_t touch_input(bool pad_connected, bool typing, uint64_t *buttons, int *lx, int *ly, int *rx, int *ry,
                                float *cam_dx, float *cam_dy) {
    TapAfterUnlock tap_after;  // (declared first: it runs after the lock is released)
    g_virtual_right_stick_active.store(false, std::memory_order_release);
    std::lock_guard<std::mutex> l(g_lock);
    State &s = g_s;
    Feedback561 feedback{s,tap_after};
    (void)advance539();
    outside_update529();
    if ((touch_loading_active() && !prompt_active529()) || host_input_mouse_free()) {
        s.releasedYHunter769=0;
        s.rapidA656={};
        for (auto &out : s.outputs) out = GestureOutput{};
        for (auto &window : s.preInput) window = {};
        for(auto &v:volumeEvent614)v.store(0);
        const bool restoreR566=s.toggleR566 && s.in_quest && !host_input_mouse_free() && !typing;
        const bool restoreZL570=s.toggleZL570 && s.in_quest && !host_input_mouse_free() && !typing;
        if (!host_input_mouse_free() && !typing && zoneStick557(s)) zoneInput557(s,lx,ly);
        else reset_touch_input(s);
        s.toggleR566=restoreR566;s.toggleZL570=restoreZL570;
        return 0;
    }
    ensure_loaded(s);
    s.typing = typing;
    s.art_rx = s.art_ry = 0;
    uint64_t now = SDL_GetTicksNS();
    bool menu = overlay_menu_open();
    if (menu || typing || s.edit) {menuptr_mix_cancel();keeper480_cancel();meld_cancel524();}
    uint32_t hunter = weapon_hunter();
    play_seen(hunter);
    bool quest = presence_in_quest();
    int weapon = weapon_type();
    if (quest != s.in_quest) {
        clear_layout_input(s);
        s.sel = -1, s.pinch = false;
    }
    if ((s.detected_weapon==15)!=(weapon==15)) {
        s.shortcut_binding=false;
    }
    static uint32_t chargeOwner615;static unsigned chargeMask615;
    int level615=!menu && !typing && !s.edit && quest ? weapon_charge615():0;
    if(chargeOwner615!=hunter){chargeOwner615=hunter;chargeMask615=0;}
    if(!level615)chargeMask615=0;
    if(level615>0 && !(chargeMask615&(1u<<level615))){if(config_live_weapon_extra_vibration())tap_after.strong=HAPTIC_WEAPON_STAGE;chargeMask615|=1u<<level615;}
    if (int effect=weapon_feedback672(!menu && !typing && !s.edit && quest)) tap_after.strong=effect;
    s.detected_weapon = weapon;
    s.in_quest = quest;
    s.readyArts553 = 0;
    s.gestureDrawn760 = quest && hunter && swipe_drawn601();
    if (quest && hunter && weapon != 15 && !s.edit)
        for (int slot=0; slot<3; ++slot)
            if (weapon_art_ready545(slot)) s.readyArts553 |= 1u << slot;
    const int desired_profile = equipped568(weapon, s.layout_profile);
    if (!s.edit && desired_profile != s.layout_profile) {
        install_weapon_layout(s, desired_profile);
        s.sel = -1;
    }
    const int active_simple_mode = simple_touch_mode(s);
    if (active_simple_mode != s.simple_active_mode) {
        s.simple_r_held = false;
        s.simple_last_tap_ns = 0;
        s.simple_active_mode = active_simple_mode;
    }
    config_set_touch_profile(control_profile(s));
    if (s.bow_exit_requested) {
        unsigned action = weapon_action(weapon_hunter());
        if (now >= s.bow_exit_deadline || (action >> 16) != 16 || s.drawn != 1) s.bow_exit_requested = false;
        else if ((action & 65535u) == 12) { pulse(s, B(BTN_R), MIN_PRESS); s.bow_exit_requested = false; }
    }
    validate_bow_drag(s);
    // (a bow or a gun being aimed draws on the layer of the game's menus, and it is the hunt's controls that it needs)
    bool game = game_menu() && !weapon_aiming(hunter);
    int ranged = display_ranged(s);
    bool classic = s.layout.style == STYLE_CLASSIC;
    s.drawn = weapon_drawn();
    g_bow_type = weapon_bow_type();
    if (ranged != g_ranged.load()) {  // (a weapon in hand or gone: the other layout, under the same fingers)
        g_ranged = ranged;
    }
    if (game != s.menu) {  // Menu input changes, but the quest's controls remain in place under held fingers.
        s.menu = game;
        if (!game && !quest428_mode()) for (Finger &f : s.f) if (f.kind == F_GAME_MENU) f.done = true;
        cancel_button_camera(s);
        release_dpad(s);  // Do not turn a camera press into menu navigation, or the reverse.
        if (game) cancel_item_gestures(s);
    }
    for (Finger &f : s.f)
        if (f.kind == F_BUTTON && !f.done && !in_mode(f.ctl, game, s.in_quest, ranged)) {
            f.done = true;
            cancel_button_camera(s);
        }
    recompute_held(s);
    // the editor, asked for from the settings menu (which closes itself: settings_panel.cpp): once it has closed
    if (s.edit_request && !menu) edit_begin(s);
    // a long press on the settings button opens the editor; on L, it turns the lock-on on or off
    for (Finger &f : s.f) {
        if (f.kind != F_BUTTON || f.done) continue;
        if (f.ctl == C_SETTINGS && now - f.t0 > 700 * MS && !menu) {
            f.done = true;
            edit_begin(s);
            break;
        }
        // (no long press on L any more: the lock-on is the target icon's alone)
    }
    int mode = config_live_touch_controls();
#ifdef __ANDROID__
    bool screen = true;
#else
    bool screen = s.touched;  // (a desktop: Auto shows them once a finger has touched the screen)
#endif
    // User-owned toggle: page changes, typing and the editor never reset it.
    const bool worldMap = menuptr_world614();
    static bool worldMapWasOpen;
    static bool worldMapOpenedHidden;
    if (worldMap && !worldMapWasOpen) worldMapOpenedHidden = !g_visible.load();
    worldMapWasOpen = worldMap;
    bool minimal504=!worldMap && !s.edit && !reveal465 && (hubDetail571() || hunter540() || town_hidden520() || results538() || connection538() || prompt_window_visible537() || saving533() || prompt_active529() || ((hub_hidden514() || title_screen506() || town_touch504()) || menuptr_list518()!=0 || menuptr_dialogue518()));
    if(!touch_show_setting(TB_PAD_ICON)){hidePlay567=false;reveal465.store(false);}
    const bool suppress567=!s.edit && (language567_active() || options567_active() || (hidePlay567 && !reveal465));
    bool visible = !suppress567 && !minimal504 && (s.edit || (!typing && (reveal465 || mode == TOUCH_ON || (mode == TOUCH_AUTO && !pad_connected && screen))));
    if (worldMap && worldMapOpenedHidden && !s.edit && !reveal465) visible = false;
    s.auto_wait = !s.edit && !typing && mode == TOUCH_AUTO && !pad_connected && !screen;
    padHud588.store(keepHud588(pad_connected,mode,visible,hud_touch_active(s),menu));
    bool was_visible = g_visible.exchange(visible);
    const bool edge_enabled = visible && !menu && !s.menu && !s.edit && !typing &&
                              !s.wheel_open;
    const int edge_keys[2]={config_live_edge_button(),config_live_left_edge_button()};
    set_edge_exclusion(edge_enabled && edge_keys[0] ? config_live_edge_width() :
        (s.edit && !menu && edit_edge_visible(EDIT_EDGE) ? edit_width(EDIT_EDGE) : 0),
        edge_enabled && edge_keys[1] ? config_live_left_edge_width() :
        (s.edit && !menu && edit_edge_visible(EDIT_LEFT) ? edit_width(EDIT_LEFT) : 0));
    if (!edge_enabled) {
        s.edge_until[0] = s.edge_until[1] = 0;
        for (Finger &f : s.f) if (f.kind == F_EDGE) f = {};
    }
    if ((!visible && !hud_touch_active(s)) || menu || s.menu || s.edit) cancel_item_gestures(s);
    if (!visible || menu || s.menu || s.edit) reset_bow_drag(s);
    if (menu || s.menu || s.edit) cancel_button_camera(s);
    if (!art_touch_enabled(s, zones())) cancel_art_input(s);
    for (Finger &f : s.f)
        if (f.kind == F_GAME_MENU && (menu || typing || s.edit || !menuptr_open() || f.btn != menuptr_menu_id()))
            f.done = true;
    if (was_visible && !visible) {
        cancel_button_camera(s);
        for (Finger &f : s.f)
            if (f.kind == F_BUTTON || f.kind == F_STICK || f.kind == F_RSTICK || f.kind == F_RSTICK_R) f.kind = F_NONE;
        s.stick_on = false;
        s.held = 0;
        for (Pulse &p : s.pulse) if (!p.art) p.until = 0;
    }
    // (hidden, by a controller or by Off: the settings button alone stays, or a phone without a controller had no way
    // back to the menu but clearing the app's data)
    hideGear434=!s.edit && pad_connected && !touch_show_setting(TB_GEAR_PAD);
    g_gear_only = !visible && !typing && (screen || hidePlay567) && !hideGear434;
    {
        static int was = -1;
        if (was != (int)visible) {
            fprintf(stderr, "[touch] controls %s (setting %d, controller %d, typing %d, editor %d)\n",
                    visible ? "shown" : "hidden", mode, (int)pad_connected, (int)typing, (int)s.edit);
            was = visible;
        }
    }
    ammoX615.store(s.layout.ammo_dx);ammoY615.store(s.layout.ammo_dy);ammoScale615.store(s.layout.ammoScale615);
    g_touch_zone_dx[TZ_MAP]=zoneX586(s.layout,TZ_MAP);
    g_touch_hud = (!typing || s.edit) && config_live_touch_hud() != HUD_OFF;
    g_touch_bar = (s.in_quest || s.edit) && (!s.menu || s.edit) && hud_has_bar(config_live_touch_hud());
    g_touch_ammo617=g_touch_bar && (s.detected_weapon==4 || s.detected_weapon==6);
    g_touch_cat_bar = g_touch_bar && s.detected_weapon==15;
    g_bow_bar549 = g_touch_bar && quest && !s.edit && (weapon==10 || weapon_ranged(hunter)==WEAPON_BOW);
    bool ammo_hidden = !in_mode(C_AMMO_UP, s.menu, s.in_quest, ranged);
    bool item_hidden = !touch_show_setting(TB_ITEM_ARROWS);
    if (ammo_hidden && s.ammo_arrow_source) {
        s.ammo_pulse = {};
        s.ammo_ready = s.ammo_hold = 0;
        s.ammo_arrow_source = false;
    }
    if (item_hidden && s.item_arrow_source) {
        itembar_touch_cancel();
        s.item_arrow_source = false;
    }
    const bool shortcut_available = (visible || hud_touch_active(s)) && s.in_quest && !menu && !s.menu && !s.edit &&
                                    hud_has_bar(config_live_touch_hud());
    if (!shortcut_available) s.shortcut_binding = false;
    const bool wheel_available = hud_has_wheel(config_live_touch_hud()) && s.in_quest && !menu && !s.menu && !s.edit;
    if (!wheel_available || (!visible && !s.pad_wheel && !hud_touch_active(s)) || s.wheel_cat!=(s.detected_weapon==15)) {
        s.wheel_open = false;
        s.wheel_binding = -1;
    }
    for (Finger &f : s.f) {
        if (f.kind == F_WHEEL && s.wheel_open && f.part >= 0 && !f.done && !f.wheel_rotated && now-f.step_at >= 1000*MS) {
            s.wheel_binding = f.part;
            f.done = true;
        }
        if (f.kind == F_SIMPLE && !f.done && !f.moved &&
            now - f.t0 >= (uint64_t)config_live_simple_touch_delay(f.simple_mode) * MS) {
            s.simple_previous_hold = s.simple_r_held;
            s.simple_r_held = !s.simple_r_held;
            s.simple_last_tap_ns = now;
            f.done = true;
            tap_due(B(BTN_R));
        }
        if ((f.kind == F_CUSTOM_ITEM || f.kind == F_BOMB) && !shortcut_available) f = {};
        if (f.kind == F_BOMB && !f.done && !f.moved && now-f.t0 >= 500*MS) {
            s.shortcut_binding = true;
            f.done = true;
        }
        if (((f.kind == F_AMMO_GESTURE && !ammo_enabled(s)) || (ammo_hidden && f.kind == F_BUTTON && is_ammo(f.ctl))) ||
            (item_hidden && f.kind == F_ITEM && f.item_arrow)) f = {};
        if (f.kind == F_RSTICK && !in_mode(C_RSTICK, s.menu, s.in_quest, ranged)) f.kind = F_NONE;
        if (f.kind == F_RSTICK_R && !in_mode(C_RSTICK_R, s.menu, s.in_quest, ranged)) f.kind = F_NONE;
        if (f.kind == F_BUTTON && ((!visible && f.ctl != C_SETTINGS) ||
                                 !in_mode(f.ctl, s.menu, s.in_quest, ranged_layout_profile(control_profile(s))))) {
            f.done = true;
        }
        // The press which draws a sheathed bowgun must end before X can become its reload action.
        if (f.kind == F_BUTTON && f.ctl == C_RFIRE && ranged == WEAPON_BOWGUN && s.drawn == 1 && f.btn == B(BTN_X))
            f.done = true;
    }
    validate_bow_drag(s);
    if (visible && !menu && !s.menu && !s.edit) {
        for (Finger &f : s.f) {
            if (!item_gesture(f) || f.done) continue;
            if (f.kind == F_ITEM && !f.bar_open && now - f.t0 >= 220 * MS) open_bar(s, f, now);
            item_swipe(s, f, now);
            if (f.kind == F_BUTTON && !f.moved && now >= s.ammo_ready)
                ammo_step(s, f.ctl == C_AMMO_UP ? 1 : -1, true);
        }
    }
    if (!bar_held(s) && now >= s.ammo_hold) s.bar_since = s.ammo_ready = s.ammo_hold = 0;
    if (!touch_show_setting(TB_DPAD) || menu || s.edit) release_dpad(s);
    if (!visible || !in_mode(C_STICK, s.menu, s.in_quest, ranged_layout_profile(control_profile(s)))) s.stick_on = false;
    recompute_held(s);
    if (!visible) {
        for (Pulse &p : s.pulse) if (!p.art) p = {};
        for (Finger &f : s.f) if (f.kind == F_STICK || f.kind == F_RSTICK || f.kind == F_RSTICK_R) f.kind = F_NONE;
        s.ammo_hold = s.ammo_ready = s.bar_since = 0;
        s.ammo_pulse = {};
        s.run = false;
    }
    if (s.releasedYHunter769) {
        if (!s.in_quest || hunter != s.releasedYHunter769 || now > s.releasedYUntil769 ||
            menu || s.menu || !visible || typing || s.edit || s.wheel_open)
            s.releasedYHunter769 = 0;
        else if (!s.releasedYValor769)
            s.releasedYValor769 = valorMotion769(hunter);
    }
    if(menu || s.menu || !visible || typing || s.edit || s.wheel_open){
        s.pending569=s.arcNext569=0;
        for(auto &p:s.pulse)if(p.arc569 || p.pending582 || p.wait583 || p.local606)p={};
        s.previous583=0;
        for(auto &f:s.f)if(f.kind==F_ARC543)f.done=true;
    }
    // (while a menu is open the fingers are its mouse: nothing of theirs reaches the game or the menu's controller)
    if (menu) {
        s.releasedYHunter769=0;
        s.rapidA656={};
        for (auto &out : s.outputs) out = GestureOutput{};
        for (auto &window : s.preInput) window = {};
        s.aim_slide_speed = 0;
        for (Finger &f : s.f) if (f.kind == F_STICK || f.kind == F_RSTICK || f.kind == F_RSTICK_R) f.kind = F_NONE;
        s.stick_on = false, s.run = false;
        s.cam_dx = s.cam_dy = 0;
        return 0;
    }
    for(Finger &f:s.f) if(f.kind==F_BUTTON && is_combo(f.ctl) && !f.done &&
                         !f.combo_simultaneous)
        f.btn=ordered_combo_prefix(f.combo_order,1+(unsigned)((now-f.t0)/COMBO_STEP));
    recompute_held(s);
    uint64_t touch_b = 0;
    if(s.pending569){
        if((s.side579!=2 && !swipe_drawn601()) || !visible || menu || typing || s.menu || s.edit || s.wheel_open || !s.in_quest ||
           !hunter || hunter!=s.hunter569 || now>=s.deadline569 || overlay_menu_open()){
            fprintf(stderr,"[Xth] Y579 cancel timeout=%d\n",int(now>=s.deadline569));
            s.pending569=0;
        }else {
            const int binding577=s.pending569==(B(BTN_X)|B(BTN_A)) ? 1 : s.pending569==B(BTN_R) ? 2 : 0;
            const int gate575=s.neutral574 ? 0 : valor_gate575(hunter,binding577,0);
            // A fast swipe can finish before the game accepts the first Y sample.
            const uint64_t prefixWait578=s.prefix574 && binding577 && weapon_type()==7 ? 250*MS : MIN_PRESS;
            if(!s.neutral574 && (gate575==1 || (!gate575 && !s.extending575 &&
               s.prefix574 && (!s.phase574 || now-s.phase574<prefixWait578)))){
                if(!s.phase574){s.phase574=now;if(s.prefix574)tap_due(B(BTN_Y));}
                if(gate575 && !s.extending575){
                    valor_gate575(hunter,binding577,1);
                    s.extending575=true;
                }
                touch_b|=B(BTN_Y);
            }else if(!s.neutral574 && s.extending575 && !gate575){
                // Hit, evade or another action interrupted the hold.
                fprintf(stderr,"[Xth] Y579 interrupted\n");
                s.pending569=0;
            }else if(!s.neutral574){
                if(gate575)valor_gate575(hunter,binding577,1);
                s.neutral574=true;
                s.phase574=now;
                s.update569=combowin_input_updates();
            }else if(uint32_t(combowin_input_updates()-s.update569)>=1 || now-s.phase574>=50*MS){
                trace_y573();
                if(s.side579==2)pulse(s,s.pending569,110*MS,0,false,false,true,false,true,-1,0,true);
                else{
                    int ax,ay;
                    slash_axes579(hunter,s.side579,&ax,&ay);
                    for(auto &p:s.pulse)if(p.until<=now){
                        p={s.pending569,now,now+110*MS,false,false,true,ax,ay,false,true};
                        arm583(p,-1,0,true);
                        fprintf(stderr,"[Xth] Y579 slash side=%d lx=%d ly=%d\n",s.side579,ax,ay);
                        break;
                    }
                }
                tap_due(s.pending569);
                fprintf(stderr,"[Xth] Y579 send after Y-up keys=%llx\n",(unsigned long long)s.pending569);
                s.pending569=0;
            }
        }
    }
    if(s.toggleZL570 && visible && !menu && !typing && !s.menu && !s.edit){
        touch_b|=B(BTN_ZL); *buttons|=B(BTN_ZL);
    }
    if(s.toggleR566 && visible && !menu && !typing && !s.menu && !s.edit){
        touch_b|=B(BTN_R); *buttons|=B(BTN_R);
    }
    if(town_touch504())for(auto &f:s.f)if(f.kind==F_TOWN504){
        float radius=s.h*.10f,dx=f.x-f.x0,dy=f.y-f.y0;
        float d=hypotf(dx,dy),k=d>radius?radius/d:1;
        *lx+=int(dx*k/radius*32767);*ly-=int(dy*k/radius*32767);
        if(d>=radius*.95f)touch_b|=B(BTN_R);
        break;
    }
    if(hub_target509>=0 && g_present_count>=hub_next509){
        int page,row,editing;
        if(!hubak_touch510(&page,&row,&editing) || editing || ++hub_steps509>20)hub_target509=-1;
        else if(row==hub_target509){host_input_press("A",3);hub_target509=-1;}
        else {hubak_pick510(hub_target509);hub_next509=g_present_count+3;}
    }
    appearance445_input(s,&touch_b,lx,ly);
    *buttons|=touch_b;
    if(rotation434){
        static uint64_t last434=UINT64_MAX;
        static bool held434=false;
        uint64_t frame434=g_present_count;
        const uint64_t toggle=rotation434==7?B(BTN_Y):B(BTN_PLUS);
        const Finger *drag=nullptr;
        for(const Finger &f:s.f)if(f.kind==F_EQUIP434 && f.ctl==5 && f.done)drag=&f;
        if(last434==frame434 && phase434){
            if(held434)touch_b|=toggle;
            if(phase434==5 && drag)*lx=drag->btn==1?28000:-28000;
        }else{
        if(phase434==0 && !drag){rotation434=0;}
        else if(phase434<2){touch_b|=toggle;phase434++;}
        else if(phase434<5){phase434++;}
        else if(drag && phase434==5){*lx=drag->btn==1?28000:-28000;*ly=0;}
        else if(phase434<7){*lx=0;phase434++;}
        else if(phase434<9){touch_b|=toggle;phase434++;}
        else rotation434=0;
        held434=(touch_b&toggle)!=0;
        last434=frame434;
        }
        *buttons|=touch_b;
    }
    bool radial_pair=false;
    for(const Finger &f:s.f) if(f.kind==F_BUTTON && f.radial && !f.done && f.radial_stage==1) radial_pair=true;
    // A previous tap's minimum-duration pulse must not turn the first key of
    // a new combination into an already-held key. Gate touch sources only;
    // physical controller input is left intact.
    const bool rearming = s.quick_rearm_mask &&
        (uint32_t)(combowin_input_updates()-s.quick_rearm_update) < 2;
    const uint64_t blocked = rearming ? s.quick_rearm_mask : 0;
    if (!rearming && s.quick_rearm_mask) {
        s.quick_rearm_mask=0;
    }
    // Recheck at dispatch and during the pulse, not just at finger down.
    // Discard stale synthetic axes without touching the player's real stick.
    if(s.in_quest && !swipe_drawn601()){
        for(auto &p:s.pulse)if(p.until>now && (p.slash579 || (p.step580 && p.drawnDirection601))){
            if(p.pending582 || p.wait583 || p.arc569 || p.seq604.phase!=Sequence604::Off){p={};continue;}
            if(p.step580){p={};continue;}
            p.lx561=p.ly561=0;p.slash579=false;
        }
    }
    for(auto &p:s.pulse)if(p.wait583){
        if(!s.in_quest || overlay_menu_open() || now>=p.until){p={};continue;}
        // Two reversals can become valid on the same frame. Retain their
        // original order and separate their R edges instead of merging them.
        if(p.arc569 && now>=p.from && std::any_of(std::begin(s.pulse),std::end(s.pulse),
            [&](const Pulse &other){return &other!=&p && other.arc569 && other.until>now &&
                ((!other.wait583 && other.from<=now) || (other.wait583 && other.from<p.from));}))continue;
        prepare583(p,hunter,now,blocked,s.previous583);
    }
    for(auto &p:s.pulse)if(p.pending582 && !(p.buttons&blocked)){
        if(!s.in_quest)p={};
        else prepareSlash582(p,hunter,now);
    }
    int staged606=2;
    for(auto &p:s.pulse)if(p.local606 && p.until>now && !p.pending582 && now>=p.from){
        if(!s.in_quest || !swipe_drawn601() || weapon_type()!=7 || hunter!=p.hunter582 ||
           menu || typing || s.edit || overlay_menu_open() || (blocked&p.buttons)){p={};continue;}
        if(staged606!=2){p={};continue;}
        staged606=p.side582;
        if(!p.primed606){
            p.primed606=true;p.seq604.poll=xa_poll604()>>2;
            p.until=now+220*MS;
        }
        if(!p.seq604.since && (xa_poll604()>>2)!=p.seq604.poll){
            p.seq604.since=now;p.until=now+110*MS;
        }
    }
    slash_set606(staged606==2?0:hunter,staged606);
    for (Pulse &p : s.pulse) if(rearming && !p.wait583 && !p.pending582 && (p.buttons & blocked) && p.until>now)
        p.until=std::max(p.until,now+MIN_PRESS);
    for (Pulse &p : s.pulse)
        if (p.until > now && now >= p.from) {
            if(p.local606 && !p.seq604.since)continue;
            if(p.radial && !p.art) radial_pair=true;
            if(p.seq604.phase!=Sequence604::Off){
                if(p.wait583 || p.pending582)continue;
                auto before=p.seq604.phase;
                p.seq604.update(xa_poll604(),hunter,now,(blocked&p.buttons)!=0);
                if(before!=p.seq604.phase){
                    fprintf(stderr,"[Xth] swipe604 phase=%d action=%x\n",int(p.seq604.phase),weapon_action(hunter));
                    if(before==Sequence604::Queued)p.until=now+220*MS;
                }
                if(p.seq604.phase==Sequence604::Done){p={};continue;}
                if(p.seq604.phase!=Sequence604::Keys)continue;
            }
            const uint64_t active580=orderedDirection580(p,now,blocked);
            touch_b |= active580, *buttons |= active580;
            if (active580 && p.art && (p.buttons & ((1ull << 21) | (1ull << 22) | (1ull << 23)))) {
                // Native art selection needs axes; its control-type routing keeps these out of camera input.
                int ax = (p.buttons & (1ull << 22)) ? 32767 : 0;
                int ay = (p.buttons & (1ull << 21)) ? 32767 : (p.buttons & (1ull << 23)) ? -32767 : 0;
                *rx += ax, *ry += ay;
                s.art_rx += ax, s.art_ry += ay;
            }
        }
    if (edge_enabled) {
        uint64_t edge = 0;
        for(int i=0;i<2;++i) if(s.edge_until[i]>now && edge_key(edge_keys[i])==s.edge_mask[i]) edge |= s.edge_mask[i];
        for (const Finger &f : s.f)
            if (f.kind == F_EDGE && f.done && edge_key(edge_keys[f.part])==f.btn) edge |= f.btn;
        *buttons |= edge;
        touch_b |= edge;
    }
    bool rapidHeld656=false;
    RewardReceipt receipt;
    const bool receiptOpen=reward_receipt_snapshot(&receipt)!=0;
    const bool volumeOK614=!menu && !typing && !s.edit && !s.wheel_open && !receiptOpen;
    volumeReady614.store(volumeOK614);
    static uint64_t volumeUntil614[2];
    static int volumeAction614[2]={-1,-1};
    for(int i=0;i<2;i++){
        unsigned event=volumeEvent614[i].fetch_and(~2u);
        int action=int(event>>2);
        if(!volumeOK614 || action!=config_volume614(i)){
            if (!volumeOK614 || event) {
                unsigned expected=event & ~2u;
                volumeEvent614[i].compare_exchange_strong(expected,0u);
            }
            volumeUntil614[i]=0;
            volumeAction614[i]=-1;
            continue;
        }
        if (swipe_custom(action)) {
            auto &out=s.outputs[16+i];
            bool down=event&1u;
            bool start=event&2u;
            const int operation=swipe_operation(action);
            if ((operation==OP_UP || operation==OP_HOLD_RELEASE) ? (!down && (start || out.pressed)) : start)
                startOutput(out,action,i ? -1.f : 1.f,0,now);
            out.pressed=down;
            continue;
        }
        if(event&2u){
            volumeAction614[i]=action;volumeUntil614[i]=now+MIN_PRESS;
            if(!toggle570(s,action) && !gestureMask556(action))gestureArt556(s,action,false);
        }
        if(action==SW_RAPID_A656 && volumeAction614[i]==action && (event&1u))rapidHeld656=true;
        if(volumeAction614[i]==action && ((event&1u) || now<volumeUntil614[i])){
            uint64_t mask=gestureMask556(action);*buttons|=mask;touch_b|=mask;
        }
    }
    const bool rapidOK656=!menu && !s.menu && !typing && !s.edit && !s.wheel_open;
    if(rapidOK656 && g_visible)for(const Finger &f:s.f){
        if(f.kind==F_BUTTON && f.radial && f.radial_stage && !f.done &&
           !f.artSent544 && radialChoice556(f)==SW_RAPID_A656)rapidHeld656=true;
        if(f.kind==F_EDGE && f.done && f.ctl==SW_RAPID_A656 &&
           (f.part?config_live_left_edge_button():config_live_edge_button())==SW_RAPID_A656+1)rapidHeld656=true;
        if(f.kind==F_ARC543 && f.rapidSlot656 && arcEnabled543(s) &&
           arcAt543(s.layout,s.w,s.h,f.x,f.y) &&
           config_live_gesture556(f.rapidSlot656-1)==SW_RAPID_A656)rapidHeld656=true;
    }
    if(s.rapidA656.update(rapidHeld656 && rapidOK656,now)){
        *buttons|=B(BTN_A);touch_b|=B(BTN_A);
    }
    bool neutralPre716=false;
    uint64_t mapped=sampleGestures(s,now,rapidOK656 && !receiptOpen && !overlay_menu_open(),lx,ly,neutralPre716);
    *buttons |= mapped;
    touch_b |= mapped;
    int cannonDirection479=0;
    for(auto &f:s.f)if(f.kind==F_QBACK && f.ctl==15 && f.part==25 && f.btn==2){
        if(menu || typing || s.edit || quest428_mode()!=25){f.done=true;f.simple_mode=0;}
        else if(!f.done)cannonDirection479+=f.simple_mode;
    }
    if(cannonDirection479){
        uint64_t key=cannonDirection479>0?B(BTN_RIGHT):B(BTN_LEFT);
        touch_b|=key;*buttons|=key;
    }
    uint64_t quantityId476=menuptr_quantity476();
    int quantityMode476=quest428_mode();
    int quantityDirection476=0;
    for(auto &f:s.f)if(f.kind==F_QBACK && f.ctl==19){
        if(menu || typing || s.edit || !quantity476_valid(f,quantityMode476,quantityId476)){
            f.done=true;f.simple_mode=0;
        }else if(f.simple_mode){quantityDirection476+=f.simple_mode;f.quantity_sent518=true;}
    }
    if(quantityDirection476){
        uint64_t key=quantityDirection476>0?B(BTN_UP):B(BTN_DOWN);
        touch_b|=key;*buttons|=key;
    }
    if (s.ammo_pulse.until > now && now >= s.ammo_pulse.from)
        touch_b |= s.ammo_pulse.buttons, *buttons |= s.ammo_pulse.buttons;
    if (now < s.ammo_hold) touch_b |= B(BTN_L), *buttons |= B(BTN_L);
    const bool reticle_drag = s.in_quest && !s.edit && !typing && !menu && weapon_drawn() == 1 &&
        weapon_ranged(weapon_hunter()) && ((*buttons | s.held) & B(BTN_R));
    uint64_t cat_buttons=(*buttons|s.held);
    const bool cat_aim_drag=s.in_quest&&!s.edit&&!typing&&!menu&&s.detected_weapon==15&&
        (cat_buttons&B(BTN_A))&&(cat_buttons&B(BTN_R));
    static float cat_axis_x,cat_axis_y;
    static uint64_t cat_axis_until;
    if(cat_aim_drag&&s.h>0){
        // Keep input across the native sample interval and cross its dead zone.
        auto axis=[](float v){
            if(fabsf(v)<.0001f)return 0.f;
            return copysignf(std::clamp(fabsf(v),.45f,1.f),v)*32767.f;
        };
        if(s.cam_dx||s.cam_dy){
            cat_axis_x=axis(s.cam_dx/s.h*20.f*config_live_touch_camera()*config_live_scope_x());
            cat_axis_y=axis(-s.cam_dy/s.h*20.f*config_live_touch_camera()*config_live_scope_y());
            cat_axis_until=now+80*MS;
        }
        if(now<cat_axis_until){*lx+=(int)cat_axis_x;*ly+=(int)cat_axis_y;}
        s.cam_dx=s.cam_dy=0;
    }else{cat_axis_x=cat_axis_y=0;cat_axis_until=0;}
    if (s.h > 0 && !s.edit) {
        float gain = CAMERA_COUNTS * config_live_touch_camera() / s.h;
        // Scoped horizontal gain only; vertical and ordinary look retain their scale.
        float horizontal = s.cam_dx * gain * (reticle_drag ? 2.5f * config_live_scope_x() : 1.0f);
        if(reticle_drag && weapon_ranged(hunter)==WEAPON_BOWGUN){
            // Remaining camera deltas (e.g. a button drag) use the same angular channel.
            if(horizontal || s.cam_dy)
                drag606(weapon_hunter(),-horizontal*.08f*config_live_mouse_sensitivity(),
                                     -s.cam_dy*gain*.08f*config_live_scope_y());
            s.aim_slide_speed=0;s.aim_slide_last=0;
        }else if (reticle_drag && !mousecam_active()) {
            float dt = s.aim_slide_poll && now >= s.aim_slide_poll ? std::min(.1f, (now-s.aim_slide_poll)*1e-9f) : 0;
            if (horizontal != 0) s.aim_slide_last = now;
            if (dt > 0) {
                float remain = expf(-dt / .025f);
                s.aim_slide_speed = remain*s.aim_slide_speed + (1-remain)*horizontal/dt;
            }
            if (!s.aim_slide_last || now-s.aim_slide_last > 150*MS) s.aim_slide_speed = 0;
            float strength = s.aim_slide_speed * config_live_mouse_sensitivity() / 1500.f;
            float magnitude = fabsf(strength);
            if (magnitude >= .02f) *rx += (int)(copysignf(.4f+.6f*std::min(1.f,magnitude),strength)*32767.f);
        } else {
            *cam_dx += horizontal;
            s.aim_slide_speed = 0;
        }
        if(!(reticle_drag && weapon_ranged(hunter)==WEAPON_BOWGUN))*cam_dy += s.cam_dy * gain;
    }
    s.aim_slide_poll = now;
    s.cam_dx = s.cam_dy = 0;
    if (!visible || s.edit) return touch_b;
    touch_b |= s.held & ~blocked;
    *buttons |= s.held & ~blocked;
    if(radial_pair) s.radial_run_pause=now+50*MS;
    const bool allow_auto_r=now>=s.radial_run_pause;
    if (allow_auto_r && s.simple_r_held && simple_touch_mode(s) >= 0)
        touch_b |= B(BTN_R), *buttons |= B(BTN_R);
    bool virtual_right_stick = false;
    if (s.h > 0) {
        for (const Finger &f : s.f) if ((f.kind == F_RSTICK || f.kind == F_RSTICK_R) && !f.done) {
            int ctl = f.kind == F_RSTICK_R ? C_RSTICK_R : C_RSTICK;
            Geo g = place(s.layout, ctl, s.w, s.h);
            if (g.r <= 0) continue;
            float dx = (f.x - g.c.x) / g.r, dy = (g.c.y - f.y) / g.r;
            float scale = 32767 / std::max(1.0f, hypotf(dx, dy));
            *rx += (int)(dx * scale), *ry += (int)(dy * scale);
            virtual_right_stick = true;
            if (f.kind == F_RSTICK_R) touch_b |= B(BTN_R), *buttons |= B(BTN_R);
        }
    }
    g_virtual_right_stick_active.store(virtual_right_stick, std::memory_order_release);
    {
        static uint64_t was;
        // (with a gun out A fires, and the scope's window comes back after each shot)
        const uint64_t OPENS = ((g_ranged.load() || (quest && weapon_ranged(hunter))) && s.drawn == 1 ? 0 : B(BTN_A) | B(BTN_Y)) |
                               B(BTN_PLUS) | B(BTN_MINUS) | B(BTN_ZL) | B(BTN_ZR);
        if (*buttons & ~was & OPENS) g_press_ns = now;
        was = *buttons;
    }
    bool was_run = s.run;
    s.run = false;
    uint64_t town_now=plat_now_ns(),town_seen=g_town_ns;
    bool town=!quest && town_seen && town_now>=town_seen && town_now-town_seen<400*1000000ull;
    bool run_enabled=auto_run_enabled(config_live_touch_auto_r(),quest,town);
    bool stamina_ready=town;
    const bool prowler = weapon == 15;
    if (prowler) stamina_ready = true, s.run_rest = false;
    else if(quest && run_enabled && weapon_auto_run_allowed()) stamina_ready=weapon_auto_run_stamina(&s.run_rest);
    else s.run_rest=false;
    if (allow_auto_r && run_enabled && s.stick_on && !s.menu && s.h > 0 &&
        (town || (prowler ? weapon_prowler_run_allowed() : weapon_auto_run_allowed())) && !(*buttons & B(BTN_Y))) {
        float r = DEFS[C_STICK].r * s.layout.scale[C_STICK] * s.h;
        float m = r > 0 ? hypotf((s.kx - s.bx) / r, (s.by - s.ky) / r) : 0;
        // The thumb past the rim holds native R, as on the Android mainline. Hysteresis keeps the edge quiet.
        s.run = stamina_ready && m > .3f && auto_run_radius(was_run,hypotf(s.fx-s.bx,s.fy-s.by),r);
        if (s.run) touch_b |= B(BTN_R), *buttons |= B(BTN_R);
    }
    movementAxes557(s,lx,ly);
    for(Pulse &p:s.pulse)if(!neutralPre716 && !p.local606 && directionAxis580(p) && (p.slash579||p.lx561||p.ly561) && p.until>now && now>=p.from && !(p.buttons&blocked)){
        if(p.seq604.phase!=Sequence604::Off){
            if(p.seq604.phase!=Sequence604::Stick)continue;
            if(!s.in_quest || !swipe_drawn601() || (*buttons & (B(BTN_X)|B(BTN_A))) ||
               *lx || *ly || (weapon_type()==7 && (weapon_action(hunter)>>16)!=0x10)){
                p={};continue;
            }
        }
        if(s.in_quest && weapon_type()==7){
            const unsigned act=weapon_action(hunter);
            // The guest can leave Valor between queue and output. Never feed
            // a full stick during entry/recovery without a live cancel window.
            const bool valor=act==0x10114u || act==0x10115u;
            if(!swipe_drawn601() || (valor && valor_gate575(hunter,1,0)!=2) ||
               (act>>16==1 && (act&65535)>=0x116 && (act&65535)<=0x124)){
                p.lx561=p.ly561=0;p.slash579=false;
                fprintf(stderr,"[Xth] LS602 neutral action=%x\n",act);
                continue;
            }
        }
        *lx=p.lx561;*ly=p.ly561;
    }
    s.previous583=touch_b;
    return touch_b;
}

extern "C" bool touch_visible(void) { return g_visible; }
extern "C" void touch_art_axes(int *rx, int *ry) {
    std::lock_guard<std::mutex> l(g_lock);
    if (rx) *rx = g_s.art_rx;
    if (ry) *ry = g_s.art_ry;
}
extern "C" bool touch_drawn(void) {
    // Save confirmations use the loading backdrop. Match the input and draw gates.
    if (return_map717()) return true;
    if (touch_loading_active()) return prompt_active529();
    MenuGeom pause;
    return padHud588.load() || hidden465() || g_visible || g_touch_bar || g_gear_only || menuptr_mix_pause_region(&pause);
}

extern "C" void touch_edit_begin(void) {
    std::lock_guard<std::mutex> l(g_lock);
    editor_show_draft_active = false;
    g_s.edit_request = true;
}

extern "C" void touch_edit_cancel(void) {  // (the settings menu stayed open: "Cancel" in its unsaved-changes dialog)
    std::lock_guard<std::mutex> l(g_lock);
    g_s.edit_request = false;
    if (editor_show_draft_active) editor_store_visibility_draft(g_s);
}

extern "C" int touch_editor_show_get(int setting) {
    if (setting < 0 || setting >= TB_COUNT) return 0;
    std::lock_guard<std::mutex> l(g_lock);
    ensure_loaded(g_s);
    return touch_show_setting(setting);
}

extern "C" void touch_editor_show_begin(void) {
    std::lock_guard<std::mutex> l(g_lock);
    ensure_loaded(g_s);
    memcpy(editor_show_original, g_s.editor_draft, sizeof editor_show_original);
    memcpy(editor_show_original_used, g_s.editor_draft_used, sizeof editor_show_original_used);
    editor_show_original_active = g_s.layout;
    editor_show_original_active_used = g_s.editor_draft_used[editor_draft_slot(g_s.layout_profile)];
    editor_show_draft_active = true;
}

extern "C" void touch_editor_show_cancel(void) {
    std::lock_guard<std::mutex> l(g_lock);
    if (!editor_show_draft_active) return;
    for (int slot = 0; slot <= TOUCH_WEAPON_LAYOUTS; ++slot) {
        if (!editor_show_original_used[slot] && g_s.editor_draft_used[slot]) {
            editor_show_original[slot] = g_s.editor_draft[slot];
            editor_show_original_used[slot] = true;
        }
    }
    memcpy(g_s.editor_draft, editor_show_original, sizeof editor_show_original);
    memcpy(g_s.editor_draft_used, editor_show_original_used, sizeof editor_show_original_used);
    const int slot = editor_draft_slot(g_s.layout_profile);
    g_s.layout = editor_show_original_active;
    g_s.editor_draft[slot] = editor_show_original_active;
    g_s.editor_draft_used[slot] = editor_show_original_active_used;
    for (int i = 0; i < TB_COUNT; ++i)
        g_layout_touch_show[i].store(g_s.layout.touch_show[i], std::memory_order_relaxed);
    publish_zones(g_s.layout);
    editor_show_draft_active = false;
}

extern "C" bool touch_editor_show_set(int setting, int value) {
    if (setting < 0 || setting >= TB_COUNT || value < -1 || value > (setting == TB_RSTICK_R ? 2 : 1)) return false;
    std::lock_guard<std::mutex> l(g_lock);
    ensure_loaded(g_s);
    if (!g_s.edit) return false;
    g_s.layout.touch_show[setting] = value;
    g_layout_touch_show[setting].store(value, std::memory_order_relaxed);
    editor_stash_layout(g_s);
    return true;
}

extern "C" bool touch_editor_seam_get(void) {
    std::lock_guard<std::mutex> l(g_lock);
    return g_s.edit && g_s.layout.attack_seam;
}

extern "C" bool touch_editor_seam_set(bool shown) {
    std::lock_guard<std::mutex> l(g_lock);
    State &s = g_s;
    if (!s.edit) return false;
    s.layout.attack_seam = shown;
    if (shown) s.layout.seam_dx = s.layout.seam_dy = 0;
    editor_stash_layout(s);
    return true;
}

extern "C" bool touch_editor_show_commit(void) {
    std::lock_guard<std::mutex> l(g_lock);
    State &s = g_s;
    if (!s.edit) return false;
    // Back/Close may retry after visibility was already staged. That is a valid
    // editor state, not a failed transaction; the parent still owns final Save/Cancel.
    if (editor_show_draft_active && !editor_store_visibility_draft(s)) return false;
    const int slot = editor_draft_slot(s.layout_profile);
    return editor_stage_profile(s, slot, s.layout, editor_combo_draft_active ? editor_combo_draft : config_editable());
}

extern "C" bool touch_editor_config_get(Config *draft) {
    if (!draft) return false;
    std::lock_guard<std::mutex> l(g_lock);
    if (!g_s.edit || !editor_combo_draft_active) return false;
    copy_touch_combo_fields(*draft, editor_combo_draft);
    draft->combo_window = g_s.layout.combo_window;
    draft->touch_floating = g_s.layout.touch_floating;
    draft->touch_combo_simultaneous = g_s.layout.touch_combo_simultaneous;
    draft->gyro_y614=config_reverse_y614();
    draft->volume614[0]=config_volume614(0);draft->volume614[1]=config_volume614(1);
    draft->gyro_reverse613=config_reverse613();
    draft->point611=config_point611();
    draft->gyro611=config_gyro611();
    draft->gyro_gain611=config_gain611();
    draft->touch_auto_r = g_s.layout.touch_auto_r;
    draft->ranged_three565 = g_s.layout.ranged_three565;
    draft->touch_button_camera = g_s.layout.touch_button_camera;
    draft->lock_on = g_s.layout.lock_on;
    draft->persistent_lock_on = g_s.layout.persistent_lock_on;
    draft->touch_camera = g_s.layout.touch_camera;
    draft->scope_speed_x = g_s.layout.scope_speed_x; draft->scope_speed_y = g_s.layout.scope_speed_y;
    draft->button_icons = g_s.layout.button_icons;
    return true;
}

extern "C" bool touch_editor_config_stage(const Config *draft) {
    if (!draft) return false;
    std::lock_guard<std::mutex> l(g_lock);
    if (!g_s.edit || !editor_combo_draft_active) return false;
    copy_touch_combo_fields(editor_combo_draft, *draft);
    if ((!draft->edge_swipe && g_s.sel == EDIT_EDGE) || (!draft->left_edge_swipe && g_s.sel == EDIT_LEFT)) g_s.sel = -1;
    g_s.layout.combo_window = draft->combo_window;
    g_s.layout.touch_floating = draft->touch_floating;
    g_s.layout.touch_combo_simultaneous = draft->touch_combo_simultaneous;
    for(int i=0;i<2;i++)if(draft->volume614[i]!=config_volume614(i))
        g_s.layout.vol614[i]=swipe_allowed569(-1,draft->volume614[i])?draft->volume614[i]:SW_OFF556;
    if(draft->gyro_y614!=config_reverse_y614() || draft->gyro_reverse613!=config_reverse613() || draft->point611!=config_point611() || draft->gyro611!=config_gyro611() ||
       fabsf(draft->gyro_gain611-config_gain611())>.0001f){
        g_s.layout.reverseY614=draft->gyro_y614;
        g_s.layout.reverse613=draft->gyro_reverse613;
        g_s.layout.point612=draft->point611;
        g_s.layout.gyro612=draft->gyro611;
        g_s.layout.gain612=std::clamp(draft->gyro_gain611,.1f,5.f);
    }
    g_s.layout.touch_auto_r = draft->touch_auto_r;
    g_s.layout.ranged_three565 = draft->ranged_three565;
    g_s.layout.touch_button_camera = draft->touch_button_camera;
    if(editing_range(g_s.sel) && draft->touch_button_camera!=TOUCH_DRAG_RADIUS) g_s.sel=-1;
    g_s.layout.lock_on = draft->lock_on;
    g_s.layout.persistent_lock_on = draft->persistent_lock_on;
    g_s.layout.touch_camera = draft->touch_camera;
    g_s.layout.scope_speed_x = draft->scope_speed_x; g_s.layout.scope_speed_y = draft->scope_speed_y;
    g_s.layout.button_icons = draft->button_icons;
    config_set_touch_preset_behavior(g_s.layout_profile, g_s.layout.combo_window, g_s.layout.touch_floating,
                                     g_s.layout.touch_combo_simultaneous, g_s.layout.touch_auto_r,
                                     g_s.layout.touch_button_camera, g_s.layout.lock_on,
                                     g_s.layout.persistent_lock_on, g_s.layout.touch_camera);
    config_set_scope_speeds(g_s.layout.scope_speed_x, g_s.layout.scope_speed_y);
    config_preset612(g_s.layout.point612,g_s.layout.gyro612,g_s.layout.gain612,g_s.layout.reverse613,g_s.layout.reverseY614,g_s.layout.vol614[0],g_s.layout.vol614[1]);
    editor_stash_layout(g_s);
    for (int slot = 0; slot <= TOUCH_WEAPON_LAYOUTS; ++slot)
        if (g_s.editor_draft_used[slot] && slot != editor_draft_slot(g_s.layout_profile) &&
            !editor_stage_profile(g_s, slot, g_s.editor_draft[slot], editor_combo_draft))
            return false;
    return true;
}

extern "C" int touch_editor_config_profile(void) {
    std::lock_guard<std::mutex> l(g_lock);
    ensure_loaded(g_s);
    if (g_s.layout_profile < 0 || g_s.layout_profile >= TOUCH_WEAPON_LAYOUTS)
        return TOUCH_UNIVERSAL_PROFILE;
    return g_s.layout_profile;
}

extern "C" bool touch_virtual_right_stick_active(void) {
    return g_virtual_right_stick_active.load(std::memory_order_acquire);
}

extern "C" const char *touch_icon_button_name(int button) {
    if (button < 0 || button >= TOUCH_ICON_BUTTON_COUNT) return "";
    static const char *const combo_names[] = {"Combined button 1", "Combined button 2", "Combined button 3",
        "Combined button 4", "Combined button 5", "Combined button 6"};
    return button >= 16 && button < 16 + TOUCH_COMBOS ? combo_names[button - 16] : DEFS[ICON_CONTROLS[button]].name;
}
extern "C" int touch_icon_builtin_count(void) { return BUILTIN_ICON_COUNT; }
extern "C" const char *touch_icon_builtin_name(int choice) {
    return choice >= 1 && choice <= BUILTIN_ICON_COUNT ? BUILTIN_ICONS[choice - 1].name : "";
}
extern "C" uint64_t touch_layout_generation(void) {
    std::lock_guard<std::mutex> l(g_lock);
    ensure_loaded(g_s);
    return g_layout_generation;
}
extern "C" bool touch_icon_get(int button, int *choice, char hash[TOUCH_ICON_HASH_SIZE]) {
    if (button != TOUCH_RANGE_ICON598 && (button < 0 || button >= TOUCH_ICON_BUTTON_COUNT)) return false;
    std::lock_guard<std::mutex> l(g_lock);
    ensure_loaded(g_s);
    const IconChoice &ic = button==TOUCH_RANGE_ICON598 ? g_s.layout.ring598 : g_s.layout.icons[ICON_CONTROLS[button]];
    if (choice) *choice = ic.choice;
    if (hash) SDL_strlcpy(hash, ic.hash, TOUCH_ICON_HASH_SIZE);
    return true;
}
extern "C" bool touch_icon_set(int button, int choice, const char *hash, uint64_t expected_generation) {
    const bool ring=button==TOUCH_RANGE_ICON598;
    if ((!ring && (button<0 || button>=TOUCH_ICON_BUTTON_COUNT)) ||
        choice < -1 || choice > (ring ? 0x1000000 : BUILTIN_ICON_COUNT)) return false;
    std::lock_guard<std::mutex> l(g_lock);
    ensure_loaded(g_s);
    if (expected_generation != g_layout_generation) return false;
    if (choice == -1) {
        std::vector<unsigned char> pixels;
        int w, h;
        if (!load_icon_pixels(hash, pixels, &w, &h)) return false;
    }
    Layout layout = g_s.layout;
    IconChoice &ic = ring ? layout.ring598 : layout.icons[ICON_CONTROLS[button]];
    const IconChoice previous = ic;
    ic = {};
    ic.choice = choice;
    if (choice == -1) SDL_strlcpy(ic.hash, hash, sizeof ic.hash);
    if (g_s.edit) {
        const int slot = editor_draft_slot(g_s.layout_profile);
        g_s.layout = layout;
        g_s.editor_draft[slot] = layout;
        g_s.editor_draft_used[slot] = true;
        Config combos = editor_combo_draft_active ? editor_combo_draft : config_editable();
        if (!editor_stage_profile(g_s, slot, layout, combos)) {
            (ring ? g_s.layout.ring598 : g_s.layout.icons[ICON_CONTROLS[button]]) = previous;
            g_s.editor_draft[slot] = g_s.layout;
            return false;
        }
        return true;
    }
    char path[96];
    active_layout_path(g_s, path, sizeof path);
    Config combos = config_editable();
    if (!save_layout_file(layout, path, nullptr, &combos)) return false;
    install_layout(g_s, layout, g_s.layout_profile);
    return true;
}

extern "C" bool touch_template_info(int slot, char *name, int name_size) {
    if (name && name_size > 0) name[0] = 0;
    if (slot < 0 || slot >= TOUCH_TEMPLATE_COUNT) return false;
    std::lock_guard<std::mutex> l(g_lock);
    char path[96], stored_name[TOUCH_TEMPLATE_NAME_MAX];
    template_path(slot, path, sizeof path);
    Layout layout;
    Config combos = config_editable();
    if (!load_layout_file(&layout, path, stored_name, &combos, g_s.layout_profile)) return false;
    if (name && name_size > 0) SDL_utf8strlcpy(name, stored_name, name_size);
    return true;
}

extern "C" bool touch_template_save(int slot, const char *name) {
    if (slot < 0 || slot >= TOUCH_TEMPLATE_COUNT || !template_name_valid(name)) return false;
    std::lock_guard<std::mutex> l(g_lock);
    ensure_loaded(g_s);
    char path[96];
    template_path(slot, path, sizeof path);
    Config combos = config_editable();
    char error[192];
    return config_validate(&combos, error, sizeof error) && save_layout_file(g_s.layout, path, name, &combos);
}

extern "C" bool touch_template_use(int slot) {
    if (slot < 0 || slot >= TOUCH_TEMPLATE_COUNT) return false;
    std::lock_guard<std::mutex> l(g_lock);
    State &s = g_s;
    ensure_loaded(s);
    if (s.edit) return false;
    char path[96], name[TOUCH_TEMPLATE_NAME_MAX];
    template_path(slot, path, sizeof path);
    Layout layout;
    Config combos = config_editable();
    const char *staged = "touch_layout_apply.tmp";
    if (!load_layout_file(&layout, path, name, &combos, s.layout_profile) ||
        !save_layout_file(layout, staged, nullptr, &combos)) return false;
    char error[192];
    char active_path[96];
    active_layout_path(s, active_path, sizeof active_path);
    if (!config_save_with_companion(&combos, staged, active_path, error, sizeof error)) {
        remove(staged);
        fprintf(stderr, "[touch] template not applied: %s\n", error);
        return false;
    }
    install_layout(s, layout, s.layout_profile);
    return true;
}

extern "C" bool touch_layout_export(char *out, size_t capacity, size_t *written) {
    if (written) *written = 0;
    if (!out || !capacity || !written) return false;
    std::lock_guard<std::mutex> l(g_lock);
    ensure_loaded(g_s);
    const char *path = "touch_layout_export.tmp";
    Layout snapshot=g_s.layout;
    Config combos=editor_combo_draft_active?editor_combo_draft:config_editable();
    if(editor_combo_draft_active)snapshot.swipe.capture(combos);
    snapshot.weapon_profile=g_s.layout_profile;
    snapshot.inherit_common_geometry=0;
    if (!config_validate(&combos, nullptr, 0) || !save_layout_file(snapshot, path, nullptr, &combos)) {
        remove(path);
        return false;
    }
    FILE *f = fopen(path, "rb");
    if (!f) { remove(path); return false; }
    size_t n = fread(out, 1, capacity, f);
    bool ok = !ferror(f);
    if (ok && n == capacity) ok = fgetc(f) == EOF && !ferror(f);
    else if (ok) ok = feof(f);
    if (fclose(f)) ok = false;
    remove(path);
    if (!ok) return false;
    *written = n;
    return n > 0;
}

extern "C" bool touch_layout_import(const char *data, size_t size) {
    constexpr size_t MAX_LAYOUT_FILE = 65536;
    if (!data || !size || size > MAX_LAYOUT_FILE || memchr(data, '\0', size)) return false;
    std::lock_guard<std::mutex> l(g_lock);
    State &s = g_s;
    ensure_loaded(s);
    const char *input = "touch_layout_import.tmp";
    const char *staged = "touch_layout_common.txt.apply";
    FILE *f = fopen(input, "wb");
    if (!f) return false;
    bool ok = fwrite(data, 1, size, f) == size && fflush(f) == 0 && !ferror(f);
    if (fclose(f)) ok = false;
    Layout layout;
    Config combos=editor_combo_draft_active?editor_combo_draft:config_editable();
    if(!editor_combo_draft_active)s.layout.swipe.apply(combos);
    char error[192];
    const int target=s.layout_profile;
    if(ok)ok=load_layout_file(&layout,input,nullptr,&combos,target);
    remove(input);
    if(!ok)return false;
    layout.weapon_profile=target>=0 && target<TOUCH_WEAPON_LAYOUTS?target:-1;
    layout.inherit_common_geometry=0;
    layout.style=STYLE_SEPARATE;
    layout.swipe.capture(combos);
    resolve_layout_visibility_defaults(layout);
    if(s.edit && editor_combo_draft_active){
        int slot=editor_draft_slot(target);
        if(!editor_stage_profile(s,slot,layout,combos))return false;
        editor_combo_draft=combos;
        s.editor_draft[slot]=layout;
        s.editor_draft_used[slot]=true;
        editor_show_draft_active=false;
        install_layout(s,layout,target);
        config_set_touch_combo_profile(target,&editor_combo_draft);
        s.sel=-1;s.pinch=false;
        return true;
    }
    if(!save_layout_file(layout,staged,nullptr,&combos))return false;
    Swipe560 original{};original.capture(config_editable());original.apply(combos);
    char active_path[96];
    active_layout_path(s, active_path, sizeof active_path);
    if (!config_save_with_companion(&combos, staged, active_path, error, sizeof error)) {
        remove(staged);
        return false;
    }
    install_layout(s, layout, s.layout_profile);
    return true;
}

extern "C" void touch_lock_toggle(void) {
    std::lock_guard<std::mutex> l(g_lock);
    g_s.lock = mousecam_target_toggle530(), g_s.hunt_ns = SDL_GetTicksNS();
    fprintf(stderr, "[touch] lock-on %s (controller)\n", g_s.lock ? "on" : "off");
}

// Deadlock follows the selected native target. Native mode emits a single L at
// each movement stop, never a held key or continuous camera/weapon correction.
static std::atomic<bool> scopeHeld602{false};
extern "C" bool hbg_scope_held602(void){return scopeHeld602.load();}
static std::atomic<uint64_t> scopeStart611{0};
extern "C" bool scope611(uint32_t h){
    uint64_t start=scopeStart611.load(),now=SDL_GetTicksNS();
    return start && now>=start && now-start>=250*MS && h && h==weapon_hunter() &&
        weapon_drawn()==1 && weapon_ranged(h) && hbg_scope_held602();
}
extern "C" void normal_gyro_add(uint32_t h, float yaw, float pitch);
static void gyro_update611(uint32_t h,uint64_t now,int mode){
    static SDL_Sensor *sensor=nullptr;
    static uint64_t last=0,retry=0;
    if(!mode){
        if(sensor){SDL_CloseSensor(sensor);sensor=nullptr;}
        last=0;return;
    }
    if(!sensor){
        if(now<retry)return;
        retry=now+3000*MS;
        if(!SDL_WasInit(SDL_INIT_SENSOR) && !SDL_InitSubSystem(SDL_INIT_SENSOR))return;
        int count=0;SDL_SensorID *ids=SDL_GetSensors(&count);
        for(int i=0;ids && i<count && !sensor;i++)
            if(SDL_GetSensorTypeForID(ids[i])==SDL_SENSOR_GYRO)sensor=SDL_OpenSensor(ids[i]);
        SDL_free(ids);
        if(!sensor){fprintf(stderr,"[Xth] gyro611 unavailable\n");return;}
        retry=0;last=now;return;
    }
    if(now<=last)return;
    float dt=(now-last)*1e-9f;last=now;
    float v[3]={};
    if(dt>.08f || !SDL_GetSensorData(sensor,v,3))return;
    SDL_DisplayID display=SDL_GetPrimaryDisplay();
    auto rot=SDL_GetCurrentDisplayOrientation(display);
    float yaw=v[1],pitch=v[0];
    if(SDL_GetNaturalDisplayOrientation(display)==SDL_ORIENTATION_PORTRAIT){
        yaw=-v[0];pitch=v[1];
    }
    if(rot==SDL_ORIENTATION_LANDSCAPE_FLIPPED){yaw=-yaw;pitch=-pitch;}
    if(rate611(&yaw,&pitch,dt,mode == 1 ? config_gain611() : config_normal_gyro_gain())){
        if(mode == 1 ? config_reverse613() : config_normal_gyro_x())yaw=-yaw;
        if(mode == 1 ? config_reverse_y614() : config_normal_gyro_y())pitch=-pitch;
        if(mode == 1) gyro611_add(h,yaw,pitch);
        else normal_gyro_add(h,yaw,pitch);
    }
}
extern "C" uint64_t touch_lock_buttons(uint64_t buttons, bool cam_input) {
    std::lock_guard<std::mutex> l(g_lock);
    State &s = g_s;
    uint64_t now = SDL_GetTicksNS();
    uint32_t hunter = weapon_hunter();
    // Ignore short touch pulses extended to satisfy the native R timer.
    bool physicalR602=(buttons&B(BTN_R))!=0;
    bool finger602=false;
    for(const Finger &f:s.f)if(!f.done && scoped_r_control(f)){finger602=true;break;}
    if(!finger602)for(const Pulse &p:s.pulse)
        if(p.buttons==B(BTN_R) && p.from<=now && now<p.until){physicalR602=false;break;}
    scopeHeld602.store((physicalR602 || finger602) && !s.menu && !s.typing && !s.edit && !overlay_menu_open());
    static uint32_t owner611;
    bool down611=scopeHeld602.load() && s.in_quest && hunter && weapon_ranged(hunter) && weapon_drawn()==1 &&
        !(buttons&B(BTN_B)) && (weapon_ranged(hunter)!=WEAPON_BOW || !weapon_bow_type() || weapon_aiming(hunter));
    if(!down611 || hunter!=owner611)scopeStart611.store(0);
    owner611=hunter;
    if(down611 && !scopeStart611.load())scopeStart611.store(now);
    bool aiming = scope611(hunter) || weapon_aiming(hunter);
    bool normal = hunter && s.in_quest && !aiming && !s.menu && !s.typing && !s.edit && !overlay_menu_open();
    gyro_update611(hunter, now, config_gyro611() && scope611(hunter) ? 1 : normal && config_normal_gyro() ? 2 : 0);
    bool hunt = mousecam_active() || g_ranged.load() || weapon_ranged(hunter) || weapon_aiming(hunter);
    if (hunt) s.hunt_ns = now;
    s.lock = config_live_lock_on() && mousecam_target_locked530();
    if (s.lock && now - s.hunt_ns > 10000 * MS) {
        s.lock = false;
        fprintf(stderr, "[touch] lock-on off (no hunt camera)\n");
    }
    if (cam_input) s.cam_ns = now;
    const uint64_t others = B(BTN_A) | B(BTN_B) | B(BTN_X) | B(BTN_Y) | B(BTN_R) | B(BTN_ZR) | B(BTN_ZL) | B(BTN_L);
    (void)buttons, (void)others;
    if (s.lock && !config_live_lock_on()) s.lock = false;  // (turned off in the settings)
    bool on = s.lock && !s.edit && hunt && !overlay_menu_open() && !s.menu;
    const int mode=config_live_lock_on();
    g_lock_shots = on && mode==1;
    g_lock_follow = on && mode==1 && now - s.cam_ns > LOCK_AFTER_DRAG;
    const bool ready=mode==2 && on && !s.typing && !cam_input &&
        now-s.cam_ns>LOCK_AFTER_DRAG && !(buttons & others);
    // Two presented frames are one native press; a single host-loop poll can
    // otherwise disappear before the game reads it. Busy attack keys get a
    // short retry window, while leaving the hunt/menu context discards it.
    bool center=mousecam_target_center530(ready || !on || mode!=2);
    if(ready && center)host_input_press("L",2);
    return 0;
}

// (the hunt camera's thread, hle/mousecam.c) the lock-on is on and the player is not turning the camera
extern "C" bool touch_lock_active(void) { return g_lock_follow.load(); }
extern "C" bool touch_lock_on(void) { return g_lock_shots.load(); }

// The app goes to the background (Android): every finger is gone (their ups will not come)
static void reset_touch_input(State &s) {
    for (auto &window : s.preInput) window = {};
    s.releasedYHunter769=0;
    s.rapidA656={};
    for (auto &out : s.outputs) out = GestureOutput{};
    for(auto &v:volumeEvent614)v.store(0);
    volumeReady614.store(false);
    scopeStart611.store(0);scopeHeld602.store(false);
    gyro_update611(0,0,false);
    s.toggleR566=s.toggleZL570=false;
    s.pending569=s.arcNext569=0;
    s.edge_until[0] = s.edge_until[1] = 0;
    s.shortcut_binding = false;
    menuptr_mix_cancel();
    reset_bow_drag(s);
    itembar_touch_cancel();
    for (Finger &f : s.f) f.kind = F_NONE;
    for (Pulse &p : s.pulse) p.until = 0;
    s.radial_run_pause=0;
    s.stick_on = false, s.run = false, s.held = 0, s.cam_dx = s.cam_dy = 0, s.pinch = false;
    s.art_rx = s.art_ry = 0;
    s.ammo_hold = s.ammo_ready = s.bar_since = 0;
    s.ammo_pulse = {};
    s.ammo_arrow_source = s.item_arrow_source = false;
}

extern "C" void touch_reset(void) {
    std::lock_guard<std::mutex> l(g_lock);
    reset_touch_input(g_s);
}

extern "C" void touch_background(void) {
    {std::lock_guard<std::mutex> lock(primary525_lock);primary525.reset();}
    std::lock_guard<std::mutex> l(g_lock);
    g_resume_menu = g_resume_menu.load() || g_s.menu;
    reset_touch_input(g_s);
}

extern "C" void touch_hud_piece(int zone, float game_x, float game_y, float canvas_x, float canvas_y,
                                 float offset_x, float offset_y) {
    (void)game_x;
    if (zone < 0 || zone >= TZ_COUNT) return;
    if (zone == TZ_ARTS && !(std::isfinite(game_y) && std::isfinite(canvas_x) && std::isfinite(canvas_y))) return;
    EditorZone &z = g_build_editor[zone];
    float center_x, center_y;
    const float scale = touch_hud_zone_transform(zone, &center_x, &center_y);
    float x = center_x + (canvas_x - offset_x - center_x) / scale;
    float y = center_y + (canvas_y - offset_y - center_y) / scale;
    if (!z.bounds.ok || z.aspect != g_render_aspect || z.anchor != g_ui_anchor_aspect || z.moved != (g_touch_hud != 0)) {
        z = {{x, y, x, y, true}, g_render_aspect, g_ui_anchor_aspect, g_touch_hud != 0};
    } else {
        z.bounds.x0 = std::min(z.bounds.x0, x), z.bounds.x1 = std::max(z.bounds.x1, x);
        z.bounds.y0 = std::min(z.bounds.y0, y), z.bounds.y1 = std::max(z.bounds.y1, y);
    }
    if (zone == TZ_ARTS) {
        g_build_arts.push_back({game_y, canvas_x, canvas_y});
        return;
    }
    if (g_build.n[zone] >= 128) return;
    int i = g_build.n[zone]++;
    g_build.gy[zone][i] = game_y, g_build.cx[zone][i] = canvas_x, g_build.cy[zone][i] = canvas_y;
}

extern "C" float touch_hud_zone_transform(int zone, float *center_x, float *center_y) {
    if (zone < 0 || zone >= TZ_COUNT) {
        if (center_x) *center_x = 640.0f;
        if (center_y) *center_y = 360.0f;
        return 1.0f;
    }
    float x = 640.0f, y = 360.0f;
    {
        std::lock_guard<std::mutex> l(g_zone_lock);
        const EditorZone &z = g_editor_zones[zone];
        if (z.bounds.ok) x = (z.bounds.x0 + z.bounds.x1) * .5f, y = (z.bounds.y0 + z.bounds.y1) * .5f;
    }
    if (center_x) *center_x = x;
    if (center_y) *center_y = y;
    const float scale = g_touch_zone_scale[zone];
    return std::isfinite(scale) ? std::clamp(scale, .5f, 2.5f) : 1.0f;
}

extern "C" void touch_hud_menu(void) { g_build_menu = true; }

extern "C" void touch_hud_art_slot(float game_y, int slot) {
    if (slot < 0 || slot >= 3 || !std::isfinite(game_y)) return;
    g_build.art_slot_mask |= 1u << slot;
    g_build.art_slot_y[slot] = game_y;
}

static void finish_art_frame(void) {
    if (g_build_arts.empty()) return;
    // Compact the whole frame so the number of pieces in the first rows cannot hide the last row.
    std::sort(g_build_arts.begin(), g_build_arts.end(), [](const ArtPiece &a, const ArtPiece &b) { return a.game_y < b.game_y; });
    float *x = g_build.cx[TZ_ARTS], *y = g_build.cy[TZ_ARTS];
    x[0] = x[1] = g_build_arts.front().x, y[0] = y[1] = g_build_arts.front().y;
    g_build.n[TZ_ARTS] = 2;  // the two corners of the whole panel, for zone_rect
    int &n = g_build.art_count;
    n = 0;
    for (const ArtPiece &p : g_build_arts) {
        x[0] = std::min(x[0], p.x), x[1] = std::max(x[1], p.x);
        y[0] = std::min(y[0], p.y), y[1] = std::max(y[1], p.y);
        if (!n || p.game_y - g_build.art_rows[n - 1].game_y1 > ART_ROW_GAP) {
            if (n < 3) g_build.art_rows[n++] = {p.game_y, p.game_y, p.y, p.y};
        } else {
            ArtRow &r = g_build.art_rows[n - 1];
            r.game_y1 = p.game_y;
            r.canvas_y0 = std::min(r.canvas_y0, p.y), r.canvas_y1 = std::max(r.canvas_y1, p.y);
        }
    }
}

extern "C" void touch_hud_frame(void) {
    if (g_build_menu) g_menu_ns = SDL_GetTicksNS();
    g_build_menu = false;
    finish_art_frame();
    // Each part keeps its last observed frame until it ages out. An item-only frame must not erase a ready art
    // or refresh an absent target; a frame now and then without a part must not turn its tap into a camera drag.
    bool any = false;
    for (int k = 0; k < TZ_COUNT; k++) any |= g_build.n[k] != 0;
    static uint64_t last;
    uint64_t t = SDL_GetTicksNS();
    if (last && t - last < 2000 * MS) g_frame_ns = (g_frame_ns * 7 + (t - last)) / 8;
    last = t;
    if (any || g_build.art_slot_mask) {
        std::lock_guard<std::mutex> l(g_zone_lock);
        if (g_build.n[TZ_ARTS]) {
            g_zones.art_count = g_build.art_count;
            std::copy_n(g_build.art_rows, g_build.art_count, g_zones.art_rows);
        }
        if (g_build.art_slot_mask) {
            g_zones.art_slot_mask = g_build.art_slot_mask;
            memcpy(g_zones.art_slot_y, g_build.art_slot_y, sizeof g_zones.art_slot_y);
            g_zones.art_slot_ns = t;
        }
        for (int k = 0; k < TZ_COUNT; k++) {
            int n = g_build.n[k];
            if (!n) continue;
            g_zones.n[k] = n;
            memcpy(g_zones.gy[k], g_build.gy[k], n * sizeof(float));
            memcpy(g_zones.cx[k], g_build.cx[k], n * sizeof(float));
            memcpy(g_zones.cy[k], g_build.cy[k], n * sizeof(float));
            g_zones.ns[k] = t;
            // Editing keeps each part independently; gameplay still expires its live hit regions.
            if (g_build_editor[k].bounds.ok) g_editor_zones[k] = g_build_editor[k];
        }
    }
    g_build_arts.clear();
    memset(g_build.n, 0, sizeof g_build.n);
    g_build.art_slot_mask = 0;
    for (EditorZone &z : g_build_editor) z = {};
}

// ------------------------------------------------------------------ drawing (game thread)
namespace {

const ImU32 INK = IM_COL32(244, 232, 200, 255), GOLD = IM_COL32(222, 186, 96, 255), BRONZE = IM_COL32(112, 76, 34, 255),
            DEEP = IM_COL32(28, 20, 15, 255), GLOW = IM_COL32(255, 214, 92, 255), RED = IM_COL32(176, 34, 30, 255),
            MOSS = IM_COL32(80, 142, 54, 255), WINE = IM_COL32(50, 25, 24, 255);

ImU32 fade(ImU32 c, float a) {
    return (c & 0x00ffffffu) | ((ImU32)std::clamp(((c >> 24) & 0xff) * a, 0.0f, 255.0f) << 24);
}
ImVec2 P(ImVec2 c, float s, float x, float y) { return ImVec2(c.x + x * s, c.y + y * s); }
ImVec2 add(ImVec2 a, ImVec2 b, float k) { return ImVec2(a.x + b.x * k, a.y + b.y * k); }

void sword(ImDrawList *dl, ImVec2 c, float s, float dx, float dy, ImU32 col) {
    float n = sqrtf(dx * dx + dy * dy);
    dx /= n, dy /= n;
    float px = -dy, py = dx;
    ImVec2 b0(c.x - dx * .25f * s, c.y - dy * .25f * s), tip(c.x + dx * .9f * s, c.y + dy * .9f * s);
    ImVec2 sh(tip.x - dx * .22f * s, tip.y - dy * .22f * s);
    float w = .12f * s;
    ImVec2 blade[5] = {ImVec2(b0.x + px * w, b0.y + py * w), ImVec2(sh.x + px * w, sh.y + py * w), tip,
                       ImVec2(sh.x - px * w, sh.y - py * w), ImVec2(b0.x - px * w, b0.y - py * w)};
    dl->AddConvexPolyFilled(blade, 5, col);
    dl->AddLine(ImVec2(b0.x + px * .4f * s, b0.y + py * .4f * s), ImVec2(b0.x - px * .4f * s, b0.y - py * .4f * s), col,
                .14f * s);
    ImVec2 hilt(b0.x - dx * .42f * s, b0.y - dy * .42f * s);
    dl->AddLine(b0, hilt, col, .12f * s);
    dl->AddCircleFilled(ImVec2(hilt.x - dx * .06f * s, hilt.y - dy * .06f * s), .11f * s, col);
}

// the heavy attack: a great sword, point up (a broad blade with its fuller, a wide guard, the grip and pommel)
// a sword along u, its point toward +u, centred on c: the blade (and its fuller), the guard across, the grip, the pommel
void sword_along(ImDrawList *dl, ImVec2 c, ImVec2 u, float len, float bw, float guard, ImU32 col, ImU32 deep, bool fuller) {
    ImVec2 n(-u.y, u.x), base = add(c, u, -.18f * len), tip = add(c, u, .62f * len), sh = add(tip, u, -bw * 1.1f);
    ImVec2 blade[5] = {add(base, n, bw * .5f), add(sh, n, bw * .5f), tip, add(sh, n, -bw * .5f), add(base, n, -bw * .5f)};
    dl->AddConvexPolyFilled(blade, 5, col);
    if (fuller) dl->AddLine(add(base, u, bw * .3f), add(sh, u, -bw * .2f), deep, bw * .22f);
    dl->AddLine(add(base, n, guard * .5f), add(base, n, -guard * .5f), col, bw * .55f);
    ImVec2 grip = add(base, u, -.2f * len);
    dl->AddLine(base, grip, col, bw * .42f);
    dl->AddCircleFilled(add(grip, u, -bw * .2f), bw * .38f, col, 16);
}

void heavy_blade(ImDrawList *dl, ImVec2 c, float s, ImU32 col, ImU32 deep) {
    ImVec2 b[5] = {P(c, s, -.25f, .28f), P(c, s, -.25f, -.5f), P(c, s, 0, -.9f), P(c, s, .25f, -.5f), P(c, s, .25f, .28f)};
    dl->AddConvexPolyFilled(b, 5, col);
    dl->AddLine(P(c, s, 0, .18f), P(c, s, 0, -.55f), deep, .075f * s);         // (the fuller)
    dl->AddRectFilled(P(c, s, -.5f, .28f), P(c, s, .5f, .42f), col, .04f * s);  // (the guard)
    dl->AddRectFilled(P(c, s, -.075f, .42f), P(c, s, .075f, .76f), col);       // (the grip)
    dl->AddCircleFilled(P(c, s, 0, .83f), .105f * s, col, 16);                 // (the pommel)
}

// a crescent: the trail of a slash (thickest in its middle, tapering to points), from angle a0 to a1 round c
void crescent(ImDrawList *dl, ImVec2 c, float r, float width, float a0, float a1, ImU32 col) {
    const int N = 18;
    ImVec2 pts[2 * (N + 1)];
    for (int i = 0; i <= N; i++) {
        float t = (float)i / N, a = a0 + (a1 - a0) * t, ri = r - width * sinf(PI * t);
        pts[i] = ImVec2(c.x + cosf(a) * r, c.y + sinf(a) * r);
        pts[2 * N + 1 - i] = ImVec2(c.x + cosf(a) * ri, c.y + sinf(a) * ri);
    }
    dl->AddConcavePolyFilled(pts, 2 * (N + 1), col);
}

// the light attack: a slim blade pointing up and right, quick: three speed streaks along it on the side it comes from
void light_blade(ImDrawList *dl, ImVec2 c, float s, ImU32 col) {
    const float dx = .7071f, dy = -.7071f, nx = -.7071f, ny = -.7071f;  // (the blade's way; the side behind it)
    ImVec2 m = P(c, s, -nx * .16f, -ny * .16f);
    static const float off[3] = {.36f, .56f, .76f}, len[3] = {.62f, .46f, .3f}, alpha[3] = {.85f, .6f, .38f};
    for (int i = 0; i < 3; i++) {
        ImVec2 o(m.x + nx * off[i] * s + dx * .06f * s, m.y + ny * off[i] * s + dy * .06f * s);
        dl->AddLine(ImVec2(o.x - dx * len[i] * s, o.y - dy * len[i] * s), ImVec2(o.x + dx * len[i] * s * .7f, o.y + dy * len[i] * s * .7f),
                    fade(col, alpha[i]), .085f * s);
    }
    sword(dl, m, s * .9f, 1, -1, col);
}

void padlock(ImDrawList *dl, ImVec2 c, float s, bool closed, ImU32 col, ImU32 deep) {
    float sx = closed ? 0 : .28f;  // (open: the shackle swung up and to the right)
    dl->PathArcTo(P(c, s, sx, -.18f), .34f * s, PI, 2 * PI, 16);
    dl->PathStroke(col, 0, .13f * s);
    dl->AddLine(P(c, s, sx + .34f, -.18f), P(c, s, sx + .34f, closed ? .02f : -.1f), col, .13f * s);
    dl->AddLine(P(c, s, sx - .34f, -.18f), P(c, s, sx - .34f, .02f), col, .13f * s);
    dl->AddRectFilled(P(c, s, -.5f, -.02f), P(c, s, .5f, .72f), col, .1f * s);
    dl->AddCircleFilled(P(c, s, 0, .3f), .11f * s, deep, 12);
    dl->AddLine(P(c, s, 0, .3f), P(c, s, 0, .52f), deep, .08f * s);
}

void icon(ImDrawList *dl, Icon ic, ImVec2 c, float r, ImU32 col, ImU32 deep) {
    float s = r * .62f;
    switch (ic) {
    case I_ATTACK:
        sword_along(dl, c, PILL_U, r * 1.45f, r * .3f, r * .6f, col, deep, true);
        break;
    case I_DODGE: {  // a roll: a curled arrow with motion lines
        float ar = .5f * s;
        dl->PathArcTo(ImVec2(c.x + .08f * s, c.y), ar, PI * .85f, PI * 2.35f, 24);
        dl->PathStroke(col, 0, .16f * s);
        float a = PI * 2.35f;
        ImVec2 e(c.x + .08f * s + cosf(a) * ar, c.y + sinf(a) * ar);
        dl->AddTriangleFilled(ImVec2(e.x - .26f * s, e.y - .16f * s), ImVec2(e.x + .12f * s, e.y - .3f * s),
                              ImVec2(e.x + .08f * s, e.y + .12f * s), col);
        for (int i = 0; i < 3; i++)
            dl->AddLine(P(c, s, -.95f, -.25f + .25f * i), P(c, s, -.62f, -.25f + .25f * i), col, .09f * s);
        break;
    }
    case I_SHIELD: {
        ImVec2 sh[5] = {P(c, s, -.55f, -.62f), P(c, s, .55f, -.62f), P(c, s, .55f, .05f), P(c, s, 0, .7f), P(c, s, -.55f, .05f)};
        dl->AddConvexPolyFilled(sh, 5, col);
        dl->AddLine(P(c, s, 0, -.45f), P(c, s, 0, .45f), deep, .1f * s);
        dl->AddLine(P(c, s, -.36f, -.12f), P(c, s, .36f, -.12f), deep, .1f * s);
        break;
    }
    case I_BURST: {  // a special move: an eight-point burst
        ImVec2 pts[16];
        for (int i = 0; i < 16; i++) {
            float a = i * PI / 8 - PI / 2, rr = (i % 2 ? .34f : .82f) * s;
            pts[i] = ImVec2(c.x + cosf(a) * rr, c.y + sinf(a) * rr);
        }
        for (int i = 0; i < 16; i += 2) {
            dl->AddTriangleFilled(c, pts[(i + 15) % 16], pts[i], col);
            dl->AddTriangleFilled(c, pts[i], pts[i + 1], col);
        }
        dl->AddCircleFilled(c, .2f * s, deep, 12);
        break;
    }
    case I_TARGET_SELECT: {  // the next target: a reticle between two arrows
        dl->AddCircle(c, .38f * s, col, 20, .11f * s);
        dl->AddCircleFilled(c, .1f * s, col);
        for (int i = 0; i < 4; i++) {
            float a = i * PI * .5f;
            dl->AddLine(ImVec2(c.x + cosf(a) * .26f * s, c.y + sinf(a) * .26f * s),
                        ImVec2(c.x + cosf(a) * .52f * s, c.y + sinf(a) * .52f * s), col, .1f * s);
        }
        for (int d = -1; d <= 1; d += 2)
            dl->AddTriangleFilled(P(c, s, .95f * d, 0), P(c, s, .68f * d, -.24f), P(c, s, .68f * d, .24f), col);
        break;
    }
    case I_LOCK:
        padlock(dl, c, s, true, col, deep);
        break;
    case I_CAMERA: {  // centre the camera: a camera
        dl->AddRectFilled(P(c, s, -.66f, -.36f), P(c, s, .66f, .44f), col, .12f * s);
        dl->AddRectFilled(P(c, s, -.24f, -.54f), P(c, s, .24f, -.3f), col, .06f * s);
        dl->AddCircleFilled(P(c, s, 0, .05f), .27f * s, deep, 18);
        dl->AddCircleFilled(P(c, s, 0, .05f), .15f * s, col, 14);
        break;
    }
    case I_MENU:
        for (int i = -1; i <= 1; i++) dl->AddRectFilled(P(c, s, -.55f, i * .38f - .08f), P(c, s, .55f, i * .38f + .08f), col, .05f * s);
        break;
    case I_MAP: {
        ImVec2 m[6] = {P(c, s, -.7f, -.45f), P(c, s, -.24f, -.6f), P(c, s, .24f, -.45f), P(c, s, .7f, -.6f),
                       P(c, s, .7f, .5f), P(c, s, -.7f, .62f)};
        dl->AddConvexPolyFilled(m, 6, col);
        dl->AddLine(P(c, s, -.24f, -.6f), P(c, s, -.24f, .52f), deep, .07f * s);
        dl->AddLine(P(c, s, .24f, -.45f), P(c, s, .24f, .62f), deep, .07f * s);
        dl->AddCircleFilled(P(c, s, .45f, -.05f), .1f * s, RED);
        break;
    }
    case I_MINUS:
        dl->AddRectFilled(P(c, s, -.58f, -.12f), P(c, s, .58f, .12f), col, .06f * s);
        break;
    case I_RUN: {  // a running boot with speed lines
        ImVec2 boot[6] = {P(c, s, -.12f, -.62f), P(c, s, .22f, -.62f), P(c, s, .22f, .2f), P(c, s, .62f, .32f),
                          P(c, s, .62f, .56f), P(c, s, -.18f, .56f)};
        dl->AddConvexPolyFilled(boot, 3, col);
        dl->AddRectFilled(P(c, s, -.18f, -.62f), P(c, s, .22f, .56f), col, .06f * s);
        dl->AddRectFilled(P(c, s, -.18f, .22f), P(c, s, .62f, .56f), col, .12f * s);
        for (int i = 0; i < 3; i++)
            dl->AddLine(P(c, s, -.88f, -.36f + .3f * i), P(c, s, -.36f, -.36f + .3f * i), col, .1f * s);
        break;
    }
    case I_SHEATHE: {  // a sword sliding down into its scabbard
        ImVec2 sc[4] = {P(c, s, -.22f, -.08f), P(c, s, .22f, -.08f), P(c, s, .16f, .82f), P(c, s, -.16f, .82f)};
        dl->AddConvexPolyFilled(sc, 4, col);  // (the scabbard)
        dl->AddLine(P(c, s, -.3f, .12f), P(c, s, .3f, .12f), deep, .07f * s);  // (its band)
        dl->AddRectFilled(P(c, s, -.42f, -.26f), P(c, s, .42f, -.14f), col, .04f * s);  // (the guard, at its mouth)
        dl->AddRectFilled(P(c, s, -.07f, -.62f), P(c, s, .07f, -.26f), col);  // (the grip)
        dl->AddCircleFilled(P(c, s, 0, -.68f), .1f * s, col, 14);  // (the pommel)
        for (int d = -1; d <= 1; d += 2)  // (down arrows beside it: in it goes)
            dl->AddTriangleFilled(P(c, s, .62f * d, .38f), P(c, s, .44f * d, .1f), P(c, s, .8f * d, .1f), col);
        break;
    }
    case I_SHOT: {  // a shell flying up and to the right, its trail behind it
        ImVec2 u(.7071f, -.7071f), n(.7071f, .7071f), b = add(c, u, -.12f * s), m = add(c, u, .3f * s), t = add(c, u, .78f * s);
        float w = .27f * s;
        ImVec2 body[5] = {add(b, n, w), add(m, n, w), t, add(m, n, -w), add(b, n, -w)};
        dl->AddConvexPolyFilled(body, 5, col);
        dl->AddLine(add(add(b, u, .17f * s), n, w), add(add(b, u, .17f * s), n, -w), deep, .07f * s);  // (its band)
        for (int k = -1; k <= 1; k++) {
            ImVec2 o = add(add(c, u, -.34f * s), n, k * .24f * s);
            dl->AddLine(o, add(o, u, -(k ? .34f : .54f) * s), fade(col, k ? .7f : 1.0f), .09f * s);
        }
        break;
    }
    case I_BOW: {  // a bow drawn, up and to the right, the arrow on its string
        const float at = -PI * .25f;
        ImVec2 u(.7071f, -.7071f), n(.7071f, .7071f), o = add(c, u, -.5f * s), nock = add(c, u, -.42f * s);
        float r0 = .95f * s, sweep = 1.0f;
        dl->PathArcTo(o, r0, at - sweep, at + sweep, 22);
        dl->PathStroke(col, 0, .13f * s);
        ImVec2 e0(o.x + cosf(at - sweep) * r0, o.y + sinf(at - sweep) * r0), e1(o.x + cosf(at + sweep) * r0, o.y + sinf(at + sweep) * r0);
        dl->AddLine(e0, nock, col, .05f * s);
        dl->AddLine(nock, e1, col, .05f * s);
        ImVec2 tip = add(c, u, .92f * s), sh = add(c, u, .56f * s);
        dl->AddLine(add(c, u, -.62f * s), sh, col, .08f * s);
        dl->AddTriangleFilled(tip, add(sh, n, .17f * s), add(sh, n, -.17f * s), col);
        dl->AddLine(add(add(c, u, -.62f * s), n, .13f * s), add(c, u, -.42f * s), col, .06f * s);  // (its fletching)
        dl->AddLine(add(add(c, u, -.62f * s), n, -.13f * s), add(c, u, -.42f * s), col, .06f * s);
        break;
    }
    case I_RELOAD: {  // a shell in a turning arrow
        float ar = .68f * s, a1 = PI * 1.55f;
        dl->PathArcTo(c, ar, -PI * .35f, a1, 28);
        dl->PathStroke(col, 0, .13f * s);
        ImVec2 e(c.x + cosf(a1) * ar, c.y + sinf(a1) * ar);
        dl->AddTriangleFilled(ImVec2(e.x + .34f * s, e.y + .02f * s), ImVec2(e.x - .1f * s, e.y - .3f * s), ImVec2(e.x - .1f * s, e.y + .3f * s), col);
        ImVec2 sh[5] = {P(c, s, -.17f, .34f), P(c, s, -.17f, -.1f), P(c, s, 0, -.38f), P(c, s, .17f, -.1f), P(c, s, .17f, .34f)};
        dl->AddConvexPolyFilled(sh, 5, col);
        break;
    }
    case I_SCOPE: {  // the view through a scope
        dl->AddCircle(c, .66f * s, col, 28, .13f * s);
        dl->AddCircleFilled(c, .09f * s, col, 12);
        for (int i = 0; i < 4; i++) {
            float a = i * PI * .5f;
            dl->AddLine(ImVec2(c.x + cosf(a) * .28f * s, c.y + sinf(a) * .28f * s), ImVec2(c.x + cosf(a) * .94f * s, c.y + sinf(a) * .94f * s), col, .1f * s);
        }
        break;
    }
    case I_CROUCH: {  // down on one knee: two chevrons over the ground
        for (int k = 0; k < 2; k++) {
            float y = -.5f + k * .42f;
            ImVec2 v[3] = {P(c, s, -.6f, y), P(c, s, 0, y + .42f), P(c, s, .6f, y)};
            dl->AddPolyline(v, 3, col, 0, .17f * s);
        }
        dl->AddRectFilled(P(c, s, -.7f, .5f), P(c, s, .7f, .63f), col, .05f * s);
        break;
    }
    case I_COATING: {  // a flask
        dl->AddRectFilled(P(c, s, -.17f, -.72f), P(c, s, .17f, -.2f), col, .03f * s);
        dl->AddRectFilled(P(c, s, -.27f, -.8f), P(c, s, .27f, -.66f), col, .04f * s);
        dl->AddCircleFilled(P(c, s, 0, .22f), .55f * s, col, 24);
        dl->AddCircleFilled(P(c, s, 0, .22f), .36f * s, deep, 20);
        dl->AddCircleFilled(P(c, s, 0, .3f), .24f * s, col, 16);
        break;
    }
    case I_MELEE:
        sword(dl, P(c, s, -.08f, .08f), s * 1.05f, 1, -1, col);
        break;
    case I_GATHER: {  // an open hand
        for (int i = 0; i < 4; i++) {
            float x = -.42f + i * .28f, top = i == 0 || i == 3 ? -.42f : -.66f;
            dl->AddLine(P(c, s, x, .1f), P(c, s, x, top), col, .2f * s);
            dl->AddCircleFilled(P(c, s, x, top), .1f * s, col, 10);
        }
        dl->AddLine(P(c, s, -.5f, .3f), P(c, s, -.84f, -.06f), col, .2f * s);
        dl->AddRectFilled(P(c, s, -.52f, 0), P(c, s, .52f, .66f), col, .18f * s);
        break;
    }
    case I_UP: case I_DOWN: {
        float d = ic == I_UP ? -1.0f : 1.0f;
        dl->AddTriangleFilled(P(c, s, 0, d * .78f), P(c, s, -.72f, -d * .3f), P(c, s, .72f, -d * .3f), col);
        dl->AddRectFilled(P(c, s, -.5f, d > 0 ? -.72f : .44f), P(c, s, .5f, d > 0 ? -.5f : .66f), fade(col, .7f), .04f * s);
        break;
    }
    case I_GEAR:
        dl->AddCircleFilled(c, .5f * s, col, 24);
        for (int i = 0; i < 8; i++) {
            float a = i * PI * .25f;
            dl->AddLine(ImVec2(c.x + cosf(a) * .4f * s, c.y + sinf(a) * .4f * s),
                        ImVec2(c.x + cosf(a) * .72f * s, c.y + sinf(a) * .72f * s), col, .24f * s);
        }
        dl->AddCircleFilled(c, .22f * s, deep, 16);
        break;
    default:
        break;
    }
}

struct IconTexture {
    char hash[65] = {};
    ImTextureData texture;
    int last_frame = 0, retry_frame = 0;
    bool registered = false;
};
std::vector<std::unique_ptr<IconTexture>> g_icon_textures;
ImGuiContext *g_icon_context;
void icon_texture_shutdown(ImGuiContext *, ImGuiContextHook *) {
    // The renderer has already released GPU resources before ImGui invokes its shutdown hooks.
    for (auto &entry : g_icon_textures)
        if (entry->registered) ImGui::UnregisterUserTexture(&entry->texture);
    g_icon_textures.clear();
    g_icon_context = nullptr;
}
void icon_textures_frame() {
    if (!g_icon_context) {
        g_icon_context = ImGui::GetCurrentContext();
        ImGuiContextHook hook = {};
        hook.Type = ImGuiContextHookType_Shutdown;
        hook.Callback = icon_texture_shutdown;
        ImGui::AddContextHook(g_icon_context, &hook);
    }
    int frame = ImGui::GetFrameCount();
    for (auto it = g_icon_textures.begin(); it != g_icon_textures.end();) {
        IconTexture &entry = **it;
        ImTextureData &tex = entry.texture;
        int age = frame - entry.last_frame;
        // Several complete snapshots must have passed before requesting destruction. Vulkan's backend
        // additionally waits ImageCount frames, so neither the previous g_snap nor in-flight draws use it.
        if (age > 8 && !tex.WantDestroyNextFrame) {
            tex.WantDestroyNextFrame = true;
            if (tex.TexID == ImTextureID_Invalid && !tex.BackendUserData) tex.SetStatus(ImTextureStatus_Destroyed);
            else tex.SetStatus(ImTextureStatus_WantDestroy);
        }
        if (tex.WantDestroyNextFrame) tex.UnusedFrames = age;
        if (tex.WantDestroyNextFrame && tex.Status == ImTextureStatus_Destroyed) {
            if (entry.registered) ImGui::UnregisterUserTexture(&tex);
            it = g_icon_textures.erase(it);
        } else ++it;
    }
}
ImTextureData *icon_texture(const char *hash) {
    int frame = ImGui::GetFrameCount();
    IconTexture *entry = nullptr;
    for (auto &candidate : g_icon_textures)
        if (!strcmp(candidate->hash, hash) && !candidate->texture.WantDestroyNextFrame) { entry = candidate.get(); break; }
    if (!entry) {
        // A rapid sequence of template changes cannot keep an unbounded number of GPU textures alive.
        if (g_icon_textures.size() >= 64) return nullptr;
        g_icon_textures.emplace_back(new IconTexture);
        entry = g_icon_textures.back().get();
        SDL_strlcpy(entry->hash, hash, sizeof entry->hash);
    }
    entry->last_frame = frame;
    if (!entry->registered && frame >= entry->retry_frame) {
        std::vector<unsigned char> pixels;
        int w, h;
        if (!load_icon_pixels(hash, pixels, &w, &h)) { entry->retry_frame = frame + 60; return nullptr; }
        entry->texture.Create(ImTextureFormat_RGBA32, w, h);
        memcpy(entry->texture.Pixels, pixels.data(), pixels.size());
        entry->texture.UseColors = true;
        ImGui::RegisterUserTexture(&entry->texture);
        entry->registered = true;
    }
    return entry->registered ? &entry->texture : nullptr;
}
bool custom_icon(ImDrawList *dl, const IconChoice &choice, ImVec2 c, float r, ImU32 col, float a,
                 ImU32 imageTint = IM_COL32_WHITE) {
    if (choice.choice > 0 && choice.choice <= BUILTIN_ICON_COUNT) {
        icon(dl, BUILTIN_ICONS[choice.choice - 1].icon, c, r, col, fade(DEEP, a));
        return true;
    }
    if (choice.choice != -1) return false;
    ImTextureData *tex = icon_texture(choice.hash);
    if (!tex) return false; // Missing or corrupt resource: preserve the reference but show the default face.
    float scale = r * 2.0f / std::max(tex->Width, tex->Height);
    ImVec2 half(tex->Width * scale * .5f, tex->Height * scale * .5f);
    dl->AddImage(tex->GetTexRef(), ImVec2(c.x-half.x, c.y-half.y), ImVec2(c.x+half.x, c.y+half.y),
                 ImVec2(0, 0), ImVec2(1, 1), fade(imageTint, a));
    return true;
}

static void draw_range598(ImDrawList *dl,const Layout &layout,ImVec2 center,float radius,bool selected,float width){
    const auto &style=layout.ring598;
    if(style.choice==-1 && custom_icon(dl,style,center,radius,IM_COL32_WHITE,selected?1.f:.65f))return;
    range481_gradient(dl,center,radius,selected,width,style.choice);
}

// a disc: a soft shadow, the bronze ring with a gold rule and four studs, the dark face; pressed, it lights up
// Only include the slots visible on this control in its cached mesh.
static unsigned artBits553(const State &s, int i) {
    if (s.edit || s.menu || s.typing || !s.in_quest || s.detected_weapon == 15 ||
        config_live_touch_button_camera() != TOUCH_DRAG_RADIUS) return 0;
    if (!s.readyArts553 || (i != C_HEAVY && i != C_LIGHT && i != C_SHEATHE)) return 0;
    const int base = radialBase723(i, i == C_SHEATHE ? s.drawn == 1 : s.gestureDrawn760);
    unsigned readyRegions = 0;
    for (unsigned region = 0; region < 2; ++region) {
        const unsigned art = static_cast<unsigned>(swipe_key(radialBinding723(base + region)) - SW_ART1556);
        if (art < 3 && (s.readyArts553 & (1u << art))) readyRegions |= 1u << region;
    }
    return readyRegions;
}
static const ImU32 ART_RED553 = IM_COL32(255, 54, 54, 255);
static ImU32 artRing553(unsigned bits) { return bits & 2u ? ART_RED553 : GOLD; }
static ImU32 artCenter553(unsigned bits, bool pressed) {
    return bits & 1u ? ART_RED553 : (pressed ? GLOW : INK);
}
void disc(ImDrawList *dl, ImVec2 c, float r, bool pressed, float a, ImU32 ring=GOLD) {
    dl->AddCircleFilled(ImVec2(c.x, c.y + r * .07f), r * 1.05f, fade(IM_COL32(0, 0, 0, 120), a), 40);
    dl->AddCircleFilled(c, r, fade(BRONZE, a * .95f), 40);
    dl->AddCircle(c, r * .91f, fade(ring, a), 40, r * .06f);
    dl->AddCircleFilled(c, r * .84f, fade(pressed ? IM_COL32(92, 62, 22, 255) : DEEP, a * (pressed ? .92f : .72f)), 40);
    dl->AddCircleFilled(ImVec2(c.x, c.y - r * .2f), r * .6f, fade(IM_COL32(255, 240, 210, 255), a * .05f), 32);
    for (int i = 0; i < 4; i++) {  // (studs on the ring)
        float an = PI * .25f + i * PI * .5f, sr = r * .955f;
        ImVec2 p(c.x + cosf(an) * sr, c.y + sinf(an) * sr);
        float d = r * .07f;
        ImVec2 q[4] = {ImVec2(p.x, p.y - d), ImVec2(p.x + d, p.y), ImVec2(p.x, p.y + d), ImVec2(p.x - d, p.y)};
        dl->AddConvexPolyFilled(q, 4, fade(ring, a));
    }
    if (pressed) {
        dl->AddCircle(c, r * 1.1f, fade(GLOW, a * .7f), 40, r * .08f);
        dl->AddCircle(c, r * 1.2f, fade(GLOW, a * .25f), 40, r * .06f);
    }
}

void badge(ImDrawList *dl, ImFont *font, ImVec2 b, float br, const char *letter, float a) {
    if (!letter[0]) return;
    dl->AddCircleFilled(b, br, fade(IM_COL32(18, 12, 9, 255), a), 20);
    dl->AddCircle(b, br, fade(GOLD, a), 20, br * .14f);
    float fs = br * (strlen(letter) > 1 ? 1.0f : 1.3f);
    ImVec2 ts = font->CalcTextSizeA(fs, FLT_MAX, 0, letter);
    dl->AddText(font, fs, ImVec2(b.x - ts.x * .5f, b.y - ts.y * .52f), fade(INK, a), letter);
}

// the attack pill's outline (a capsule along PILL_U), as the current path
void capsule_path(ImDrawList *dl, ImVec2 c, float half, float r) {
    float an = atan2f(PILL_U.y, PILL_U.x);
    dl->PathArcTo(add(c, PILL_U, half), r, an - PI / 2, an + PI / 2, 20);
    dl->PathArcTo(add(c, PILL_U, -half), r, an + PI / 2, an + 3 * PI / 2, 20);
}
// one half (0 upper, 1 lower) of its face, from the seam out, as the current path
void half_path(ImDrawList *dl, ImVec2 c, float half, float r, int which, float seam) {
    float an = atan2f(PILL_U.y, PILL_U.x), d = which ? -1.0f : 1.0f;
    ImVec2 n(-PILL_U.y, PILL_U.x), s0 = add(c, PILL_U, d * seam);
    dl->PathLineTo(add(s0, n, which ? r : -r));
    dl->PathArcTo(add(c, PILL_U, d * half), r, an + (which ? PI / 2 : -PI / 2), an + (which ? 3 * PI / 2 : PI / 2), 20);
    dl->PathLineTo(add(s0, n, which ? -r : r));
}

void pill_body(ImDrawList *dl, Geo g, int pressed_mask, float a) {
    float r = g.r, half = r * PILL_HALF, seam = half * PILL_SEAM;
    ImVec2 c = g.c, n(-PILL_U.y, PILL_U.x);
    capsule_path(dl, ImVec2(c.x, c.y + r * .07f), half, r * 1.05f);
    dl->PathFillConvex(fade(IM_COL32(0, 0, 0, 120), a));
    capsule_path(dl, c, half, r);
    dl->PathFillConvex(fade(BRONZE, a * .95f));
    capsule_path(dl, c, half, r * .91f);
    dl->PathStroke(fade(GOLD, a), ImDrawFlags_Closed, r * .06f);
    for (int h = 0; h < 2; h++) {
        bool on = pressed_mask & (1 << h);
        half_path(dl, c, half, r * .84f, h, seam);
        dl->PathFillConvex(fade(on ? IM_COL32(92, 62, 22, 255) : DEEP, a * (on ? .92f : .72f)));
    }
    // the seam: both buttons; a gold rule each side and a stud in the middle
    bool both = (pressed_mask & 3) == 3;
    ImVec2 q[4] = {add(add(c, PILL_U, seam), n, r * .84f), add(add(c, PILL_U, seam), n, -r * .84f),
                   add(add(c, PILL_U, -seam), n, -r * .84f), add(add(c, PILL_U, -seam), n, r * .84f)};
    dl->AddConvexPolyFilled(q, 4, fade(both ? IM_COL32(120, 84, 28, 255) : IM_COL32(52, 36, 22, 255), a * .85f));
    dl->AddLine(add(add(c, PILL_U, seam), n, r * .86f), add(add(c, PILL_U, seam), n, -r * .86f), fade(GOLD, a), r * .045f);
    dl->AddLine(add(add(c, PILL_U, -seam), n, r * .86f), add(add(c, PILL_U, -seam), n, -r * .86f), fade(GOLD, a), r * .045f);
    float d = r * .13f;
    ImVec2 st[4] = {ImVec2(c.x, c.y - d), ImVec2(c.x + d, c.y), ImVec2(c.x, c.y + d), ImVec2(c.x - d, c.y)};
    dl->AddConvexPolyFilled(st, 4, fade(both ? GLOW : GOLD, a));
    if (pressed_mask & 3) {
        capsule_path(dl, c, half, r * 1.1f);
        dl->PathStroke(fade(GLOW, a * .6f), ImDrawFlags_Closed, r * .08f);
    }
}

void pill_letters(ImDrawList *dl, ImFont *font, Geo g, const char *upper, const char *lower, float a) {
    float r = g.r, fs = r * .38f;
    ImVec2 n(-PILL_U.y, PILL_U.x);
    for (int h = 0; h < 2; h++) {
        const char *t = h ? lower : upper;
        float sgn = h ? -1.0f : 1.0f;
        ImVec2 at = add(add(g.c, PILL_U, sgn * r * 2.3f), n, sgn * r * .5f), ts = font->CalcTextSizeA(fs, FLT_MAX, 0, t);
        dl->AddText(font, fs, ImVec2(at.x - ts.x * .5f + fs * .05f, at.y - ts.y * .5f + fs * .06f), fade(IM_COL32(0, 0, 0, 255), a * .8f), t);
        dl->AddText(font, fs, ImVec2(at.x - ts.x * .5f, at.y - ts.y * .5f), fade(GOLD, a), t);
    }
}

void pill(ImDrawList *dl, ImFont *font, Geo g, int pressed_mask, float a) {
    float r = g.r;
    ImVec2 c = g.c;
    pill_body(dl, g, pressed_mask, a);
    // the icons in the middle of each half (between the seam and the round end: 1.5 radii from the centre), along the
    // pill: a great sword for the heavy attack on the upper half, a small sword for the light one on the lower; the
    // game's letter engraved by the outer end of each half, on the side away from the guard
    ImU32 cu = fade(pressed_mask & 1 ? GLOW : INK, a), cl = fade(pressed_mask & 2 ? GLOW : INK, a);
    sword_along(dl, add(c, PILL_U, r * 1.5f), PILL_U, r * 2.05f, r * .46f, r * .95f, cu, fade(DEEP, a), true);
    sword_along(dl, add(c, PILL_U, -r * 1.5f), PILL_U, r * 1.25f, r * .24f, r * .6f, cl, fade(DEEP, a), false);
    pill_letters(dl, font, g, "A", "X", a);
}

// The menu layout's: the same pill, a tick to confirm on its upper half and an arrow turning back on the lower
void check_mark(ImDrawList *dl, ImVec2 c, float s, ImU32 col, ImU32 deep) {
    ImVec2 p[3] = {P(c, s, -.56f, .02f), P(c, s, -.14f, .44f), P(c, s, .62f, -.46f)};
    dl->AddPolyline(p, 3, deep, 0, s * .38f);
    dl->AddPolyline(p, 3, col, 0, s * .23f);
}

void back_arrow(ImDrawList *dl, ImVec2 c, float s, ImU32 col, ImU32 deep) {
    for (int pass = 0; pass < 2; pass++) {
        float t = pass ? s * .19f : s * .34f;
        ImU32 ink = pass ? col : deep;
        dl->PathLineTo(P(c, s, -.36f, -.3f));
        dl->PathArcTo(P(c, s, .16f, .05f), s * .35f, -PI * .5f, PI * .5f, 14);
        dl->PathLineTo(P(c, s, -.3f, .4f));
        dl->PathStroke(ink, 0, t);
        float e = pass ? 0 : s * .08f;
        dl->AddTriangleFilled(ImVec2(c.x - s * .74f - e, c.y - s * .3f), ImVec2(c.x - s * .3f + e * .4f, c.y - s * .62f - e),
                              ImVec2(c.x - s * .3f + e * .4f, c.y + s * .02f + e), ink);
    }
}

void menu_pill(ImDrawList *dl, ImFont *font, Geo g, int mask, float a) {
    float r = g.r;
    pill_body(dl, g, mask, a);
    check_mark(dl, add(g.c, PILL_U, r * 1.45f), r * .72f, fade(mask & 1 ? GLOW : INK, a), fade(DEEP, a));
    back_arrow(dl, add(g.c, PILL_U, -r * 1.45f), r * .66f, fade(mask & 2 ? GLOW : INK, a), fade(DEEP, a));
    pill_letters(dl, font, g, "A", "B", a);
}

// L and R: tabs, as the game's own pages, an arrow to their side
void tab(ImDrawList *dl, ImFont *font, Geo g, bool left, const char *t, bool pressed, float a) {
    float w = g.r * TAB_W, h = g.r * TAB_H, rd = h * .55f;
    ImVec2 p0(g.c.x - w, g.c.y - h), p1(g.c.x + w, g.c.y + h), in(g.r * .13f, g.r * .13f);
    dl->AddRectFilled(ImVec2(p0.x, p0.y + g.r * .08f), ImVec2(p1.x, p1.y + g.r * .1f), fade(IM_COL32(0, 0, 0, 120), a), rd);
    dl->AddRectFilled(p0, p1, fade(BRONZE, a * .95f), rd);
    dl->AddRect(ImVec2(p0.x + in.x * .45f, p0.y + in.y * .45f), ImVec2(p1.x - in.x * .45f, p1.y - in.y * .45f), fade(pressed ? GLOW : GOLD, a), rd * .85f, 0, g.r * .06f);
    dl->AddRectFilled(ImVec2(p0.x + in.x, p0.y + in.y), ImVec2(p1.x - in.x, p1.y - in.y),
                      fade(pressed ? IM_COL32(92, 62, 22, 255) : DEEP, a * (pressed ? .92f : .72f)), rd * .7f);
    float d = left ? -1.0f : 1.0f, ax = g.c.x + d * w * .62f, ch = g.r * .34f;
    dl->AddTriangleFilled(ImVec2(ax + d * ch * .8f, g.c.y), ImVec2(ax - d * ch * .3f, g.c.y - ch), ImVec2(ax - d * ch * .3f, g.c.y + ch),
                          fade(pressed ? GLOW : GOLD, a));
    float fs = g.r * (t[1] ? .8f : .95f);  // (ZL / ZR: two letters in the same tab)
    ImVec2 ts = font->CalcTextSizeA(fs, FLT_MAX, 0, t), at(g.c.x - d * g.r * .28f - ts.x * .5f, g.c.y - ts.y * .52f);
    dl->AddText(font, fs, ImVec2(at.x + fs * .04f, at.y + fs * .05f), fade(IM_COL32(0, 0, 0, 255), a * .7f), t);
    dl->AddText(font, fs, at, fade(pressed ? GLOW : INK, a), t);
}

// The band's outline between two points along it, f off its middle line both ways, as the current path; a round end
// where it is one of the band's own
void band_path(ImDrawList *dl, Geo g, float s0, float s1, float f, bool cap0, bool cap1) {
    const int N = 44;
    for (int i = 0; i <= N; i++) { ImVec2 p = band_point(g, s0 + (s1 - s0) * i / N, f); dl->PathLineTo(p); }
    if (cap1) dl->PathArcTo(band_point(g, s1, 0), f, 0, -PI, 14);
    for (int i = N; i >= 0; i--) { ImVec2 p = band_point(g, s0 + (s1 - s0) * i / N, -f); dl->PathLineTo(p); }
    if (cap0) dl->PathArcTo(band_point(g, s0, 0), f, -PI * .5f, -PI * 1.5f, 14);
}
// Filled as a strip of quads (no triangulation of a shape so bent, which took in its inside; no edge smoothing between
// them, which would show as lines) with round ends
void band_fill(ImDrawList *dl, Geo g, float s0, float s1, float f, ImU32 col, bool cap0, bool cap1) {
    const int N = 44;
    ImDrawListFlags keep = dl->Flags;
    dl->Flags &= ~ImDrawListFlags_AntiAliasedFill;
    for (int i = 0; i < N; i++) {
        float a = s0 + (s1 - s0) * i / N, b = s0 + (s1 - s0) * (i + 1) / N;
        dl->AddQuadFilled(band_point(g, a, f), band_point(g, b, f), band_point(g, b, -f), band_point(g, a, -f), col);
    }
    if (cap1) { dl->PathArcTo(band_point(g, s1, 0), f, 0, -PI, 16); dl->PathFillConvex(col); }
    if (cap0) { dl->PathArcTo(band_point(g, s0, 0), f, -PI * .5f, -PI * 1.5f, 16); dl->PathFillConvex(col); }
    dl->Flags = keep;
}
ImVec2 band_along(Geo g, float s) {  // its direction at s
    ImVec2 a = band_point(g, s - g.r * .02f, 0), b = band_point(g, s + g.r * .02f, 0);
    float dx = b.x - a.x, dy = b.y - a.y, n = std::max(1e-3f, hypotf(dx, dy));
    return ImVec2(dx / n, dy / n);
}
// All three in one band round the corner: the guard along the bottom, the light attack at the bend, the heavy one up the
// side, the seam between the attacks pressing both; bits of mask: 1 heavy, 2 light, 4 guard
void corner_band(ImDrawList *dl, ImFont *font, Geo g, int mask, float a) {
    float t = g.r * BAND_T, len = g.r * BAND_LEN, s0 = len * BAND_GUARD, s1 = len * BAND_SEAM0, s2 = len * BAND_SEAM1, e = .84f * t;
    ImU32 lit = IM_COL32(92, 62, 22, 255);
    band_fill(dl, {ImVec2(g.c.x, g.c.y + t * .08f), g.r}, 0, len, t * 1.04f, fade(IM_COL32(0, 0, 0, 120), a), true, true);
    band_fill(dl, g, 0, len, t, fade(BRONZE, a * .95f), true, true);
    band_path(dl, g, 0, len, t, true, true);
    dl->PathStroke(fade(BRONZE, a * .95f), ImDrawFlags_Closed, 1.2f);  // (its outer edges smooth)
    band_path(dl, g, 0, len, t * .91f, true, true);
    dl->PathStroke(fade(GOLD, a), ImDrawFlags_Closed, t * .06f);
    auto face = [&](float from, float to, bool c0, bool c1, bool on) {
        band_fill(dl, g, from, to, e, fade(on ? lit : DEEP, a * (on ? .92f : .72f)), c0, c1);
    };
    face(0, s0, true, false, mask & 4);
    face(s0, s1, false, false, mask & 2);
    face(s2, len, false, true, mask & 1);
    bool both = (mask & 3) == 3;
    band_fill(dl, g, s1, s2, e, fade(both ? IM_COL32(120, 84, 28, 255) : IM_COL32(52, 36, 22, 255), a * .85f), false, false);
    for (float at : {s0, s1, s2}) dl->AddLine(band_point(g, at, t * .86f), band_point(g, at, -t * .86f), fade(GOLD, a), t * .045f);
    ImVec2 m = band_point(g, (s1 + s2) * .5f, 0);
    float d = t * .13f;
    ImVec2 st[4] = {ImVec2(m.x, m.y - d), ImVec2(m.x + d, m.y), ImVec2(m.x, m.y + d), ImVec2(m.x - d, m.y)};
    dl->AddConvexPolyFilled(st, 4, fade(both ? GLOW : GOLD, a));
    if (mask) {
        band_path(dl, g, 0, len, t * 1.1f, true, true);
        dl->PathStroke(fade(GLOW, a * .6f), ImDrawFlags_Closed, t * .08f);
    }
    ImU32 ch = fade(mask & 1 ? GLOW : INK, a), cl = fade(mask & 2 ? GLOW : INK, a), cg = fade(mask & 4 ? GLOW : INK, a);
    float sh = (s2 + len) * .5f, sl = (s0 + s1) * .5f, sg = s0 * .52f;
    sword_along(dl, band_point(g, sh, 0), band_along(g, sh), t * 2.05f, t * .46f, t * .95f, ch, fade(DEEP, a), true);
    sword_along(dl, band_point(g, sl, 0), band_along(g, sl), t * 1.25f, t * .24f, t * .6f, cl, fade(DEEP, a), false);
    icon(dl, I_SHIELD, band_point(g, sg, 0), t * .95f, cg, fade(DEEP, a));
    float fs = t * .38f;
    const struct { const char *t; ImVec2 at; } letters[3] = {
        {"A", band_point(g, sh + t * 1.0f, -t * .52f)}, {"X", band_point(g, sl - t * .95f, -t * .52f)}, {"R", band_point(g, sg - t * .95f, -t * .52f)}};
    for (const auto &l : letters) {
        ImVec2 ts = font->CalcTextSizeA(fs, FLT_MAX, 0, l.t);
        dl->AddText(font, fs, ImVec2(l.at.x - ts.x * .5f + fs * .05f, l.at.y - ts.y * .5f + fs * .06f), fade(IM_COL32(0, 0, 0, 255), a * .8f), l.t);
        dl->AddText(font, fs, ImVec2(l.at.x - ts.x * .5f, l.at.y - ts.y * .5f), fade(GOLD, a), l.t);
    }
}

// the d-pad: a round bronze well like the other buttons, a long cross on it with a cream arrow near each tip; the
// direction pressed lights its quarter of the well, and a gold arc outside the rim, which shows round the thumb
void dpad(ImDrawList *dl, Geo g, int part, float a) {
    ImVec2 c = g.c;
    float r = g.r, hw = r * .3f, len = r * .8f, edge = r * .045f;  // (an arm's half width and length, its bronze edge)
    static const float dir[4][2] = {{1, 0}, {-1, 0}, {0, -1}, {0, 1}};  // (right, left, up, down: the part's bits)
    disc(dl, c, r, false, a);
    auto lit = [&](int i) { return (part & (1 << i)) != 0; };
    for (int i = 0; i < 4; i++) {
        if (!lit(i)) continue;
        float an = atan2f(dir[i][1], dir[i][0]);
        dl->PathLineTo(c);
        dl->PathArcTo(c, r * .84f, an - PI * .25f, an + PI * .25f, 14);
        dl->PathFillConvex(fade(IM_COL32(92, 62, 22, 255), a * .9f));
        dl->PathArcTo(c, r * 1.1f, an - PI * .23f, an + PI * .23f, 14);
        dl->PathStroke(fade(GLOW, a * .85f), ImDrawFlags_None, r * .07f);
        dl->PathArcTo(c, r * 1.2f, an - PI * .18f, an + PI * .18f, 12);
        dl->PathStroke(fade(GLOW, a * .3f), ImDrawFlags_None, r * .05f);
    }
    // (the arms out from a square in the middle, one piece: drawn from the centre they would overlap there, and show)
    auto arm = [&](const float *d, float from, float to, float w, ImU32 col) {
        ImVec2 p0(c.x + d[0] * from - (d[1] != 0 ? w : 0), c.y + d[1] * from - (d[0] != 0 ? w : 0));
        ImVec2 p1(c.x + d[0] * to + (d[1] != 0 ? w : 0), c.y + d[1] * to + (d[0] != 0 ? w : 0));
        ImDrawFlags tip = d[0] > 0 ? ImDrawFlags_RoundCornersRight : d[0] < 0 ? ImDrawFlags_RoundCornersLeft
                        : d[1] < 0 ? ImDrawFlags_RoundCornersTop : ImDrawFlags_RoundCornersBottom;
        dl->AddRectFilled(ImVec2(std::min(p0.x, p1.x), std::min(p0.y, p1.y)), ImVec2(std::max(p0.x, p1.x), std::max(p0.y, p1.y)), col, w * .3f, tip);
    };
    const ImU32 face = fade(IM_COL32(60, 43, 28, 255), a * .95f), pressed = fade(IM_COL32(128, 88, 32, 255), a);
    float out = hw + edge;
    for (int i = 0; i < 4; i++) arm(dir[i], out, len + edge, out, fade(BRONZE, a));
    dl->AddRectFilled(ImVec2(c.x - out, c.y - out), ImVec2(c.x + out, c.y + out), fade(BRONZE, a));
    for (int i = 0; i < 4; i++) arm(dir[i], hw, len, hw, lit(i) ? pressed : face);
    dl->AddRectFilled(ImVec2(c.x - hw, c.y - hw), ImVec2(c.x + hw, c.y + hw), face);
    dl->AddCircleFilled(c, hw * .68f, fade(DEEP, a), 20);
    float d = hw * .36f;
    ImVec2 q[4] = {ImVec2(c.x, c.y - d), ImVec2(c.x + d, c.y), ImVec2(c.x, c.y + d), ImVec2(c.x - d, c.y)};
    dl->AddConvexPolyFilled(q, 4, fade(GOLD, a));
    for (int i = 0; i < 4; i++) {  // (the arrows; pressed, a little farther out)
        float dx = dir[i][0], dy = dir[i][1], px = -dy, py = dx, s = hw * .62f, at = r * (lit(i) ? .75f : .72f);
        ImVec2 tip(c.x + dx * at, c.y + dy * at), b0(tip.x - dx * s * 1.25f + px * s, tip.y - dy * s * 1.25f + py * s),
            b1(tip.x - dx * s * 1.25f - px * s, tip.y - dy * s * 1.25f - py * s);
        dl->AddTriangleFilled(tip, b0, b1, fade(lit(i) ? GLOW : INK, a));
    }
}

bool stick(ImDrawList *dl, ImVec2 base, ImVec2 knob, float r, float a, bool on, const IconChoice *choice = nullptr) {
    float kr = r * KNOB;
    // Imported artwork supplies the complete shape, including its transparent outline.
    if (choice && choice->choice == -1 && custom_icon(dl, *choice, knob, kr, IM_COL32_WHITE, a)) return true;
    dl->AddCircleFilled(base, r, fade(IM_COL32(10, 7, 5, 255), a * (on ? .42f : .26f)), 48);
    dl->AddCircle(base, r, fade(BRONZE, a), 48, r * .07f);
    dl->AddCircle(base, r * .955f, fade(GOLD, a * .85f), 48, r * .025f);
    for (int i = 0; i < 8; i++) {  // (eight notches: the directions)
        float an = i * PI * .25f;
        ImVec2 o(base.x + cosf(an) * r * .82f, base.y + sinf(an) * r * .82f);
        float d = r * (i % 2 ? .035f : .06f);
        ImVec2 q[4] = {ImVec2(o.x + cosf(an) * d * 1.6f, o.y + sinf(an) * d * 1.6f), ImVec2(o.x - sinf(an) * d, o.y + cosf(an) * d),
                       ImVec2(o.x - cosf(an) * d * 1.6f, o.y - sinf(an) * d * 1.6f), ImVec2(o.x + sinf(an) * d, o.y - cosf(an) * d)};
        dl->AddConvexPolyFilled(q, 4, fade(GOLD, a * .8f));
    }
    disc(dl, knob, kr, on, a);
    if (choice && custom_icon(dl, *choice, knob, kr, fade(GOLD, a), a)) return false;
    float d = kr * .32f;
    ImVec2 q[4] = {ImVec2(knob.x, knob.y - d), ImVec2(knob.x + d, knob.y), ImVec2(knob.x, knob.y + d), ImVec2(knob.x - d, knob.y)};
    dl->AddConvexPolyFilled(q, 4, fade(GOLD, a));
    return false;
}

void combo_label(int i, int profile, char *out, size_t size) {
    if (!size) return;
    config_live_touch_combo_text(profile,i-C_COMBO,out,size);
}

// What a ranged control shows: the weapon profile in a hunt or the fixed bowgun-style preset outside it, and its drawn state
void ranged_face(int i, int ranged, int drawn, Icon *ic, char *letter, size_t size) {
    bool bow = ranged == WEAPON_BOW, out = drawn == 1;
    uint64_t b = ranged_buttons(i, drawn, ranged);
    *ic = i == C_RFIRE ? (bow ? I_BOW : I_SHOT)
        : i == C_RSECOND ? (!out ? I_GATHER : bow ? I_MELEE : I_RELOAD)
        : i == C_RSPECIAL ? (bow ? I_COATING : I_CROUCH)
                          : DEFS[i].icon;
    snprintf(letter, size, "%s", i == C_AMMO_UP || i == C_AMMO_DOWN ? "" : (b & B(BTN_X)) && (b & B(BTN_A)) ? "X+A" : b & B(BTN_A) ? "A"
                                  : b & B(BTN_X) ? "X" : b & B(BTN_R) ? "R" : DEFS[i].letter);
}

void control(ImDrawList *dl, ImFont *font, const Layout &l, int i, float w, float h, const State &s, float a) {
    const unsigned arts553=artBits553(s,i);
    a *= l.opacity[i];
    Geo g = place(l, i, w, h);
    if (i == C_WHEEL) {
        const ImU32 colors[]={IM_COL32(239,191,65,255),IM_COL32(96,181,250,255),IM_COL32(104,206,113,255)};
        dl->AddCircleFilled(g.c,g.r,fade(colors[s.detected_weapon==15?0:s.wheel_mode],a),32);
        dl->AddCircle(g.c,g.r,fade(IM_COL32(57,40,14,255),a),32,g.r*.08f);
        for (int n=0;n<8;n++) {
            float angle=n*.785398163f;
            dl->AddCircleFilled({g.c.x+cosf(angle)*g.r*.52f,g.c.y+sinf(angle)*g.r*.52f},
                                g.r*.11f,fade(IM_COL32(57,40,14,255),a),12);
        }
        return;
    }
    if (i == C_RSTICK || i == C_RSTICK_R) {
        ImVec2 knob = g.c;
        bool on = false;
        if (!s.edit) for (const Finger &f : s.f)
            if (f.kind == (i == C_RSTICK_R ? F_RSTICK_R : F_RSTICK) && !f.done) {
            float dx = f.x - g.c.x, dy = f.y - g.c.y;
            float scale = g.r / std::max(g.r, hypotf(dx, dy));
            knob = ImVec2(g.c.x + dx * scale, g.c.y + dy * scale), on = true;
        }
        stick(dl, g.c, knob, g.r, a * (on ? 1.0f : .8f), on);
        if (i == C_RSTICK_R) badge(dl, font, ImVec2(g.c.x + g.r * .7f, g.c.y + g.r * .7f), g.r * .34f, "R", a);
        return;
    }
    if (i == C_STICK) {
        if (s.stick_on && !s.edit) {
            bool image = stick(dl, ImVec2(s.bx, s.by), ImVec2(s.kx, s.ky), g.r, a, true, &l.icons[i]);
            if (s.run && !image) {  // (running: a gold ring round the rim, and streaks behind the knob)
                dl->AddCircle(ImVec2(s.bx, s.by), g.r * 1.12f, fade(GLOW, a * .85f), 48, g.r * .07f);
                float dx = s.kx - s.bx, dy = s.ky - s.by, n = std::max(1.0f, hypotf(dx, dy));
                dx /= n, dy /= n;
                for (int i = -1; i <= 1; i++) {
                    ImVec2 o(s.kx - dy * i * g.r * .22f, s.ky + dx * i * g.r * .22f);
                    dl->AddLine(ImVec2(o.x - dx * g.r * .55f, o.y - dy * g.r * .55f), ImVec2(o.x - dx * g.r * .95f, o.y - dy * g.r * .95f),
                                fade(GLOW, a * (i ? .5f : .8f)), g.r * .06f);
                }
            }
        }
        else if (s.edit || !floating_stick_enabled(s)) stick(dl, g.c, g.c, g.r, a * .8f, false, &l.icons[i]);
        return;
    }
    int mask = 0;
    for (const Finger &f : s.f)
        if (f.kind == F_BUTTON && !f.done) {
            if (f.ctl == i) mask |= i == C_ATTACK || i == C_MPILL ? (f.part == 2 ? 3 : 1 << f.part)
                                  : i == C_CORNER ? (f.part == 2 ? 3 : f.part == 3 ? 4 : 1 << f.part)
                                  : is_dpad(i) ? f.part : 1;
            if (i == C_HEAVY && f.ctl == C_LIGHT && f.part) mask |= 1;  // (the seam between them: both lit)
        }
    if (i < C_LAID && l.icons[i].choice) {
        // Probe the custom asset before replacing the native face, so fallback is visually identical.
        bool available = l.icons[i].choice > 0 || icon_texture(l.icons[i].hash);
        if (available) {
            float r = mask ? g.r * .95f : g.r;
            if (l.icons[i].choice == -1 &&
                custom_icon(dl, l.icons[i], g.c, r, IM_COL32_WHITE, a,
                            arts553 & 1u ? ART_RED553 : IM_COL32_WHITE)) {
                if (arts553 & 2u) dl->AddCircle(g.c, r * .91f, fade(ART_RED553, a), 40, r * .06f);
                return;
            }
            disc(dl, g.c, r, mask != 0, a, artRing553(arts553));
            custom_icon(dl, l.icons[i], g.c, r, fade(artCenter553(arts553,mask!=0), a), a);
            if (is_combo(i)) {
                char label[TOUCH_COMBO_NAME_MAX];
                combo_label(i, control_profile(s), label, sizeof label);
                float fs = r * .38f;
                ImVec2 ts = font->CalcTextSizeA(fs, FLT_MAX, 0, label);
                if (ts.x > r * 1.7f) fs *= r * 1.7f / ts.x, ts = font->CalcTextSizeA(fs, FLT_MAX, 0, label);
                dl->AddText(font, fs, ImVec2(g.c.x-ts.x*.5f, g.c.y+r*.9f), fade(INK, a), label);
            } else badge(dl, font, ImVec2(g.c.x+r*.7f, g.c.y+r*.7f), r*.3f, DEFS[i].letter, a);
            return;
        }
    }
    if (i == C_ATTACK) { pill(dl, font, g, mask, a); return; }
    if (i == C_MPILL) { menu_pill(dl, font, g, mask, a); return; }
    if (is_tab(i)) { tab(dl, font, g, i == C_ML || i == C_MZL, DEFS[i].letter, mask != 0, a); return; }
    if (i == C_CORNER) { corner_band(dl, font, g, mask, a); return; }
    if (l.style != STYLE_CLASSIC && (i == C_HEAVY || i == C_LIGHT)) {  // (a great sword, a small one, as on the pill)
        float r = mask ? g.r * .95f : g.r;
        disc(dl, g.c, r, mask != 0, a, artRing553(arts553));
        ImU32 col = fade(artCenter553(arts553,mask!=0), a);
        if (i == C_HEAVY) sword_along(dl, ImVec2(g.c.x - PILL_U.x * r * .08f, g.c.y - PILL_U.y * r * .08f), PILL_U, r * 1.55f, r * .36f, r * .72f, col, fade(DEEP, a), true);
        else sword_along(dl, ImVec2(g.c.x - PILL_U.x * r * .05f, g.c.y - PILL_U.y * r * .05f), PILL_U, r * 1.2f, r * .2f, r * .5f, col, fade(DEEP, a), false);
        badge(dl, font, ImVec2(g.c.x + r * .7f, g.c.y + r * .7f), r * .3f, DEFS[i].letter, a);
        ImVec2 at;
        float size;
        if (i == C_LIGHT && separate_seam(l, w, h, &at, &size)) {  // (between the two: both)
            bool both = false;
            for (const Finger &f : s.f) both |= f.kind == F_BUTTON && !f.done && f.ctl == C_LIGHT && f.part;
            float d = size * .55f;
            ImVec2 q[4] = {ImVec2(at.x, at.y - d), ImVec2(at.x + d, at.y), ImVec2(at.x, at.y + d), ImVec2(at.x - d, at.y)};
            dl->AddConvexPolyFilled(q, 4, fade(both ? GLOW : GOLD, a));
        }
        return;
    }
    if (is_dpad(i)) { dpad(dl, g, mask, a); return; }
    bool scope_r = i == C_R || i == C_RAIM;
    if (!scope_r && ((l.style == STYLE_CLASSIC && DEFS[i].buttons) || DEFS[i].icon == I_LETTER || DEFS[i].icon == I_COMBO)) {
        char label[TOUCH_COMBO_NAME_MAX];
        if (is_combo(i)) combo_label(i, control_profile(s), label, sizeof label);
        else snprintf(label, sizeof label, "%s", DEFS[i].letter);
        float r = mask ? g.r * .95f : g.r, fs = r * (i >= C_ML ? .9f : 1.05f);
        disc(dl, g.c, r, mask != 0, a, artRing553(arts553));
        ImVec2 ts = font->CalcTextSizeA(fs, FLT_MAX, 0, label);
        if (ts.x > r * 1.55f) fs *= r * 1.55f / ts.x, ts = font->CalcTextSizeA(fs, FLT_MAX, 0, label);  // (inside the disc)
        dl->AddText(font, fs, ImVec2(g.c.x - ts.x * .5f + fs * .04f, g.c.y - ts.y * .5f + fs * .05f), fade(IM_COL32(0, 0, 0, 255), a * .7f), label);
        dl->AddText(font, fs, ImVec2(g.c.x - ts.x * .5f, g.c.y - ts.y * .52f), fade(artCenter553(arts553,mask!=0), a), label);
        return;
    }
    float r = mask ? g.r * .95f : g.r;
    disc(dl, g.c, r, mask != 0, a, artRing553(arts553));
    if (i == C_RUN && s.run) dl->AddCircle(g.c, g.r * 1.16f, fade(GLOW, a * (.6f + .3f * sinf(SDL_GetTicksNS() / 1e9f * 4))), 40, g.r * .09f);
    if (i == C_L && s.lock) dl->AddCircle(g.c, g.r * 1.16f, fade(GLOW, a * (.6f + .3f * sinf(SDL_GetTicksNS() / 1e9f * 4))), 40, g.r * .09f);
    Icon ic = scope_r ? I_SCOPE : DEFS[i].icon;
    char letter[8];
    snprintf(letter, sizeof letter, "%s", DEFS[i].letter);
    if (is_ranged(i)) ranged_face(i, ranged_layout_profile(control_profile(s)), s.edit ? 1 : s.drawn, &ic, letter, sizeof letter);
    icon(dl, ic, g.c, i == C_RFIRE ? r * .94f : r, fade(scope_r && !mask ? GOLD : artCenter553(arts553, mask != 0), a), fade(DEEP, a));
    float br = std::max(r * (i == C_RFIRE ? .22f : .3f), .021f * h);  // (the large one's as large as the others')
    badge(dl, font, ImVec2(g.c.x + r * .7f, g.c.y + r * .7f), br, letter, a);
}

// Static control meshes are captured from the normal draw path; no alternate artwork
// or GPU resources are introduced. Each control owns one most-recent idle fragment.
struct HudControlMeshKey {
    unsigned arts553;
    ImFont *font;
    ImTextureRef texture;
    ImVec4 clip;
    Geo geometry;
    ImVec2 seam, white_uv, uv_scale;
    float width, height, alpha, seam_size, fringe, curve_error, circle_error, font_density;
    int style, icon, profile, drawn, wheel_mode, cat, lock, dpad, right_stick, floating, flags;
    ImGuiID font_id;
    char label[TOUCH_COMBO_NAME_MAX];
};
// Compare members rather than struct bytes: alignment padding is not initialized
// consistently by every C++ compiler, and must never turn idle controls into misses.
bool control_mesh_keys_equal(const HudControlMeshKey &a, const HudControlMeshKey &b) {
    return
        a.arts553 == b.arts553 && a.font == b.font && a.texture == b.texture && a.geometry.c.x == b.geometry.c.x && a.geometry.c.y == b.geometry.c.y &&
        a.geometry.r == b.geometry.r && a.seam.x == b.seam.x && a.seam.y == b.seam.y && a.white_uv.x == b.white_uv.x &&
        a.white_uv.y == b.white_uv.y && a.uv_scale.x == b.uv_scale.x && a.uv_scale.y == b.uv_scale.y && a.clip.x == b.clip.x &&
        a.clip.y == b.clip.y && a.clip.z == b.clip.z && a.clip.w == b.clip.w && a.width == b.width &&
        a.height == b.height && a.alpha == b.alpha && a.seam_size == b.seam_size && a.fringe == b.fringe &&
        a.curve_error == b.curve_error && a.circle_error == b.circle_error && a.font_density == b.font_density && a.style == b.style &&
        a.icon == b.icon && a.profile == b.profile && a.drawn == b.drawn && a.wheel_mode == b.wheel_mode &&
        a.cat == b.cat && a.lock == b.lock && a.dpad == b.dpad && a.right_stick == b.right_stick &&
        a.floating == b.floating && a.flags == b.flags && a.font_id == b.font_id &&
        !memcmp(a.label, b.label, sizeof a.label);
}
struct HudControlMeshEntry { HudControlMeshKey key = {}; TouchHudMesh mesh; TouchHudFontUses fonts; int last_frame = -1; };
HudControlMeshEntry g_control_meshes[C_COUNT];
ImGuiContext *g_control_mesh_context;
void control_mesh_shutdown(ImGuiContext *, ImGuiContextHook *) {
    for (auto &entry : g_control_meshes) { entry.mesh.clear(); entry.fonts.clear(); entry.last_frame = -1; }
    g_control_mesh_context = nullptr;
}

bool control_mesh_idle(const State &s, int i) {
    if (s.edit || s.layout.icons[i].choice < 0 || (i == C_RUN && s.run) || (i == C_L && s.lock) ||
        (i == C_STICK && s.stick_on)) return false;
    for (const Finger &f : s.f) if (!f.done) {
        if (f.kind == F_BUTTON && (f.ctl == i || (i == C_HEAVY && f.ctl == C_LIGHT && f.part))) return false;
        if ((i == C_RSTICK && f.kind == F_RSTICK) || (i == C_RSTICK_R && f.kind == F_RSTICK_R)) return false;
    }
    return true;
}

HudControlMeshKey control_mesh_key(ImDrawList *dl, ImFont *font, const Layout &l, int i, float w, float h, const State &s, float a) {
    HudControlMeshKey key = {};
    key.font = font;
    key.font_id = font->FontId;
    key.font_density = font->CurrentRasterizerDensity;
    key.texture = dl->_CmdHeader.TexRef;
    key.clip = dl->_CmdHeader.ClipRect;
    key.geometry = place(l, i, w, h);
    key.white_uv = dl->_Data->TexUvWhitePixel;
    key.uv_scale = font->OwnerAtlas->TexUvScale;
    key.width = w; key.height = h; key.alpha = a * l.opacity[i];
    key.style = l.style; key.icon = l.icons[i].choice;
    key.profile = control_profile(s); key.drawn = s.drawn;
    key.arts553 = artBits553(s,i);
    key.wheel_mode = s.wheel_mode; key.cat = s.detected_weapon == 15;
    key.lock = s.lock; key.flags = dl->Flags; key.fringe = dl->_FringeScale;
    key.curve_error = dl->_Data->CurveTessellationTol; key.circle_error = dl->_Data->CircleSegmentMaxError;
    if (i == C_LIGHT) separate_seam(l, w, h, &key.seam, &key.seam_size);
    if (is_combo(i)) combo_label(i, key.profile, key.label, sizeof key.label);
    if (i == C_STICK) key.floating = floating_stick_enabled(s);
    return key;
}

void cached_control(ImDrawList *dl, ImFont *font, const Layout &l, int i, float w, float h, const State &s, float a) {
    if (!g_control_mesh_context) {
        g_control_mesh_context = ImGui::GetCurrentContext();
        ImGuiContextHook hook = {};
        hook.Type = ImGuiContextHookType_Shutdown;
        hook.Callback = control_mesh_shutdown;
        ImGui::AddContextHook(g_control_mesh_context, &hook);
    }
    if (!control_mesh_idle(s, i)) {

        control(dl, font, l, i, w, h, s, a);
        return;
    }
    HudControlMeshKey key = control_mesh_key(dl, font, l, i, w, h, s, a);
    HudControlMeshEntry &entry = g_control_meshes[i];
    const int frame = ImGui::GetFrameCount();
    if (entry.mesh.valid && entry.last_frame + 1 == frame && control_mesh_keys_equal(entry.key, key) &&
        entry.fonts.touch(font) && entry.mesh.append(*dl)) {
        entry.last_frame = frame;



        return;
    }
    const TouchHudMeshMark mark(*dl);
    control(dl, font, l, i, w, h, s, a);
    entry.key = key;
    entry.mesh.capture(*dl, mark);
    if (entry.mesh.valid && !entry.fonts.capture(font)) entry.mesh.valid = false;
    entry.last_frame = frame;


}


void plate(ImDrawList *dl, Rect r, float line, float a, bool lit, bool panel=false) {
    const ImU32 fill = lit ? IM_COL32(174,126,39,255) :
                       panel ? IM_COL32(65,56,45,248) : IM_COL32(32,26,20,245);
    xth_ui::hunter_frame(dl, ImRect(r.x0,r.y0,r.x1,r.y1), std::max(1.f,line*.53f),
                         fade(fill,a),panel);
}

// UI-thread-only, bounded, frame-local cache: font/atlas changes cannot leave
// stale metrics across frames. No allocation or pointer-to-temporary retention.
ImVec2 hud_text_extent(ImFont *font, float size, const char *text) {
    struct Entry { ImFont *font; float size; char text[128]; ImVec2 extent; };
    static Entry entries[64]; static int frame=-1, used=0;
    const int current=ImGui::GetFrameCount();
    if (current!=frame) { frame=current; used=0; }
    const size_t length=strlen(text);
    if (length>=sizeof entries[0].text) return font->CalcTextSizeA(size,FLT_MAX,0,text);
    for (int i=0;i<used;++i)
        if(entries[i].font==font && entries[i].size==size && !strcmp(entries[i].text,text)) return entries[i].extent;
    const ImVec2 extent=font->CalcTextSizeA(size,FLT_MAX,0,text);
    if(used<64) { Entry &e=entries[used++];e.font=font;e.size=size;memcpy(e.text,text,length+1);e.extent=extent; }
    return extent;
}
void text_center(ImDrawList *dl, ImFont *font, float size, ImVec2 c, ImU32 col, const char *t, float w = 0) {
    ImVec2 ts = hud_text_extent(font,size,t);
    if (w > 0) {
        float lo = ts.x * .5f + size * .3f, hi = w - ts.x * .5f - size * .3f;
        c.x = hi < lo ? w * .5f : std::clamp(c.x, lo, hi);  // (inside the screen; a long hint may be wider)
    }
    dl->AddText(font, size, ImVec2(c.x - ts.x * .5f + size * .05f, c.y - ts.y * .5f + size * .06f), IM_COL32(0, 0, 0, 200), t);
    dl->AddText(font, size, ImVec2(c.x - ts.x * .5f, c.y - ts.y * .5f), col, t);
}

void draw_mix_pause(ImDrawList *dl, ImFont *font, const MenuGeom &g, float w, float h) {
    const Rect r = mix_pause_rect(g, w, h);
    if (!r.ok) return;
    plate(dl, r, (r.y1 - r.y0) * .055f, 1, false);
    const char *label = settings_text(config_language(), "Pause combining");
    float fs = (r.y1 - r.y0) * .5f, room = (r.x1 - r.x0) * .9f;
    const float wide = font->CalcTextSizeA(fs, FLT_MAX, 0, label).x;
    if (wide > room) fs *= room / wide;
    text_center(dl, font, fs, ImVec2((r.x0 + r.x1) * .5f, (r.y0 + r.y1) * .5f), INK, label);
}

void dashed_rect(ImDrawList *dl, Rect r, ImU32 col, float t) {
    float seg = t * 5;
    for (float x = r.x0; x < r.x1; x += seg * 2) {
        dl->AddLine(ImVec2(x, r.y0), ImVec2(std::min(x + seg, r.x1), r.y0), col, t);
        dl->AddLine(ImVec2(x, r.y1), ImVec2(std::min(x + seg, r.x1), r.y1), col, t);
    }
    for (float y = r.y0; y < r.y1; y += seg * 2) {
        dl->AddLine(ImVec2(r.x0, y), ImVec2(r.x0, std::min(y + seg, r.y1)), col, t);
        dl->AddLine(ImVec2(r.x1, y), ImVec2(r.x1, std::min(y + seg, r.y1)), col, t);
    }
}

int g_language;  // the settings menu's (touch_draw, each frame): the editor's texts in it
const char *T(const char *english) { return settings_text(g_language, english); }

void draw_editor_grid(ImDrawList *dl, const Layout &layout, float w, float h) {
    if (!layout.editor_grid) return;
    const float step = (layout.editor_grid == 1 ? 18.0f : 54.0f) * h / 720.0f;
    const ImU32 color = IM_COL32(230, 205, 150, 42);
    for (float x = 0; x < w; x += step) dl->AddLine(ImVec2(x, 0), ImVec2(x, h), color, 1.0f);
    for (float y = 0; y < h; y += step) dl->AddLine(ImVec2(0, y), ImVec2(w, y), color, 1.0f);
}

static constexpr ImU32 ITEM_RING_GOLD=IM_COL32(221,190,68,255);
static float item_ring_width(float h) {return .006f*h;}
void draw_editor(ImDrawList *dl, ImFont *font, const State &s, float w, float h) {
    const bool editor_quest = s.in_quest || (s.layout_profile >= 0 && s.layout_profile < TOUCH_WEAPON_LAYOUTS);
    dl->AddRectFilled(ImVec2(0, 0), ImVec2(w, h), IM_COL32(0, 0, 0, 96));
    if (s.show_screen_buttons) {
        dl->AddRectFilled(ImVec2(0, 0), ImVec2(w, h), IM_COL32(12, 9, 8, 232));
        text_center(dl, font, .043f * h, ImVec2(w * .5f, .055f * h), GLOW,
                    "按键显示/隐藏 · 点击切换，顶部返回布局编辑", w);
        for (int slot = 0; slot < screen_button_count(); ++slot) {
            const int i = screen_button_setting(slot);
            Rect r = screen_button_rect(slot, w, h);
            const int value = touch_show_setting(i);
            char status[36];
            if (i == TB_RSTICK_R) {
                const char *const labels[] = {"自动（隐藏）", "开启", "关闭"};
                SDL_snprintf(status, sizeof status, "%s", labels[value >= 0 && value <= 2 ? value : 0]);
            } else SDL_snprintf(status, sizeof status, "%s", value ? "开启" : "关闭");
            const bool enabled = i == TB_RSTICK_R ? value == 1 : value != 0;
            plate(dl, r, .0035f * h, enabled ? 1.0f : .68f, false);
            float fs = .024f * h;
            const float available=r.x1-r.x0-.036f*w;
            const float needed=font->CalcTextSizeA(fs,FLT_MAX,0,SCREEN_BUTTON_NAMES[i]).x+
                               font->CalcTextSizeA(fs,FLT_MAX,0,status).x;
            if(needed>available) fs*=available/needed;
            dl->AddText(font, fs, ImVec2(r.x0 + .012f * w, (r.y0 + r.y1 - fs) * .5f), INK, SCREEN_BUTTON_NAMES[i]);
            ImVec2 ts = font->CalcTextSizeA(fs, FLT_MAX, 0, status);
            dl->AddText(font, fs, ImVec2(r.x1 - ts.x - .012f * w, (r.y0 + r.y1 - fs) * .5f), enabled ? GLOW : fade(INK, .7f), status);
        }
        if (s.screen_error[0]) text_center(dl, font, .025f * h, ImVec2(w * .5f, .95f * h), RED, s.screen_error, w);
        return;
    }
    draw_editor_grid(dl, s.layout, w, h);
    const bool ranges=s.layout.touch_button_camera==TOUCH_DRAG_RADIUS;
    const bool range_selected=s.sel==EDIT_WHEEL565 || (ranges && editing_range(s.sel));
    if(in_editor(C_WHEEL,editor_quest,control_profile(s))){
        Geo wheel=place(s.layout,C_WHEEL,w,h);
        dl->AddCircle(wheel.c,.231f*h*(s.layout.wheelPct565*.01f),IM_COL32(255,220,35,245),128,h*(s.sel==EDIT_WHEEL565?.007f:.0035f));
    }
    if(ranges) for(int sel:{EDIT_X_RANGE,EDIT_A_RANGE,EDIT_Y_RANGE}) {
        int k=range_control(sel);
        if(!in_editor(k,editor_quest,control_profile(s))) continue;
        Geo g=place(s.layout,k,w,h);
        draw_range598(dl,s.layout,g.c,outer_radius(s.layout,k,g.r),s.sel==sel,item_ring_width(h));
    }
    if(ranges && in_editor(C_LIGHT,editor_quest,control_profile(s))) drawArc543(dl,s.layout,w,h,1,1,true);
    const bool edge_selected = edit_edge_visible(s.sel);
    for(int side : {EDIT_EDGE,EDIT_LEFT}) if (edit_edge_visible(side)) {
        bool selected = s.sel==side;
        Rect band = edge_rect(w,h,edit_width(side),side==EDIT_LEFT);
        const ImU32 tint = selected ? GLOW : IM_COL32(99,226,224,245);
        dl->AddRectFilled(ImVec2(band.x0,band.y0),ImVec2(band.x1,band.y1),
                          selected ? IM_COL32(245,176,42,76) : IM_COL32(22,164,174,58));
        dashed_rect(dl, band, tint, .003f*h);
        float inner=side==EDIT_LEFT?band.x1:band.x0;
        dl->AddLine(ImVec2(inner,band.y0),ImVec2(inner,band.y1),tint,.004f*h);
        float size = std::min(.034f*h,(band.x1-band.x0)*.74f);
        const char *label[] = {side==EDIT_LEFT?"左":"右","侧","滑"};
        for (int i=0;i<3;i++)
            text_center(dl,font,size,ImVec2((band.x0+band.x1)*.5f,(.45f+.045f*i)*h),tint,label[i],w);
    }
    static const char *const ZONE_HINT[TZ_COUNT] = {"Items: tap to use, swipe to change - drag to move",
                                                   "Hunter Arts - drag to move", "Lock-on - drag to move",
                                                   "Map - drag to move", "时间 / 名称", "队伍信息", "血量", "耐力", "斩味 / 武器槽"};
    for (int k = 0; k < TZ_COUNT; k++) {
        if (k==TZ_ITEM && hud_has_bar(config_live_touch_hud())) continue;
        if (k < TZ_STATUS && control_profile(s) < 0) continue;
        Rect r = editor_zone_rect(s.layout, k, w, h, s.in_quest);
        if (!r.ok) continue;
        bool sel = s.sel == ZONE_SEL + k;
        dashed_rect(dl, r, sel ? GLOW : IM_COL32(222, 186, 96, 200), (sel ? .006f : .004f) * h);
        if(k>=TZ_HP){
            float cx=r.x0+(r.x1-r.x0)*(k==TZ_HP?.25f:k==TZ_STAMINA?.75f:.5f);
            text_center(dl,font,.021f*h,ImVec2(cx,(r.y0+r.y1)*.5f),INK,T(ZONE_HINT[k]),w);
            continue;
        }
        text_center(dl, font, .026f * h, ImVec2((r.x0 + r.x1) * .5f, k == TZ_ITEM ? r.y0 - .022f * h : r.y1 + .022f * h),
                    INK, T(ZONE_HINT[k]), w);
    }
    for (int target : {EDIT_BAR,EDIT_AMMO,EDIT_SHORTCUT}) {
        if (target!=EDIT_AMMO && !hud_has_bar(config_live_touch_hud())) continue;
        Rect r=fixed_hud_edit_rect(s,target,w,h);
        if(target==EDIT_AMMO && hud_has_bar(config_live_touch_hud()))draw_ammo617(dl,font,s,w,h,.9f);
        dashed_rect(dl,r,s.sel==target?GLOW:GOLD,.004f*h);
        text_center(dl,font,.021f*h,{(r.x0+r.x1)*.5f,r.y0-.018f*h},INK,
                    target==EDIT_BAR?"六格道具栏":target==EDIT_AMMO?(hud_has_bar(config_live_touch_hud())?"子弹栏：上下划动切换，点击装填":"弹药滑动区"):"独立道具栏",w);
    }
    Geo seam;
    if (attack_seam_place(s.layout,w,h,&seam)) {
        const bool selected=s.sel==C_COUNT;
        dl->AddCircleFilled(seam.c,seam.r,selected?GLOW:GOLD,24);
        if (selected) dl->AddCircle(seam.c,seam.r*1.6f,GLOW,32,.006f*h);
        text_center(dl,font,.022f*h,{seam.c.x,seam.c.y-seam.r-.026f*h},selected?GLOW:INK,"A+X",w);
    }
    
    for (int i = 0; i < C_COUNT; i++) {
        if (!in_editor(i, editor_quest, control_profile(s))) continue;  // (the controls no longer there stay in the file's order only)
        control(dl, font, s.layout, i, w, h, s, 1.0f);
        Geo g = place(s.layout, i, w, h);
        float rr = i == C_ATTACK ? g.r * PILL_HALF * .75f + g.r : g.r;
        if (i == s.sel) {
            float t = SDL_GetTicksNS() / 1e9f, pulse_a = .65f + .35f * sinf(t * 6);
            if (i == C_ATTACK) {
                capsule_path(dl, g.c, g.r * PILL_HALF, g.r * 1.22f);
                dl->PathStroke(fade(GLOW, pulse_a), ImDrawFlags_Closed, .006f * h);
            } else if (i == C_CORNER) {
                band_path(dl, g, 0, g.r * BAND_LEN, g.r * BAND_T * 1.2f, true, true);
                dl->PathStroke(fade(GLOW, pulse_a), ImDrawFlags_Closed, .006f * h);
            } else {
                dl->AddCircle(g.c, g.r * 1.25f, fade(GLOW, pulse_a), 48, .006f * h);
            }
        }
        if (i == C_CORNER) {  // (its name above its upright part, its size beside it)
            ImVec2 top = band_point(g, g.r * BAND_LEN, 0);
            float ny = top.y - g.r * BAND_T - .03f * h;
            text_center(dl, font, .024f * h, ImVec2(top.x - g.r * .22f, ny), i == s.sel ? GLOW : INK, T(DEFS[i].name), w);
            if (i == s.sel) {
                char pct[16];
                snprintf(pct, sizeof pct, "%d%%", (int)lroundf(s.layout.scale[i] * 100));
                text_center(dl, font, .03f * h, ImVec2(top.x - g.r * .22f, ny - .035f * h), GLOW, pct, w);
            }
            continue;
        }
        // its name below it, or above it near the bottom edge, or beside it in a column at an edge (the control below
        // would be under it); the selected one's size on the other side
        char own[TOUCH_COMBO_NAME_MAX];
        if (is_combo(i)) combo_label(i, control_profile(s), own, sizeof own);
        const char *t = is_combo(i) ? own : s.layout.style == STYLE_CLASSIC && DEFS[i].buttons ? DEFS[i].letter : T(DEFS[i].name);
        float fs = .024f * h;
        ImVec2 ts = font->CalcTextSizeA(fs, FLT_MAX, 0, t);
        float side = from_right(s.layout, i) ? -1.0f : 1.0f, tx = g.c.x + side * (g.r * 1.3f + ts.x * .5f);
        bool beside = s.layout.x[i] < .12f && i != C_ATTACK && i != C_STICK && i != C_RSTICK;
        for (int j = 0; j < C_COUNT && beside; j++) {  // (not over another control: then below or above it)
            if (j == i || !in_editor(j, editor_quest, control_profile(s))) continue;
            Geo o = place(s.layout, j, w, h);
            if (j == C_CORNER) continue;
            if (j == C_ATTACK) {  // (a thin tilted capsule: the label's corners, edges and middle against its axis)
                for (int k = 0; k < 9; k++)
                    if (pill_distance(o, tx + (k % 3 - 1) * ts.x * .5f, g.c.y + (k / 3 - 1) * fs * .6f) < o.r) beside = false;
                continue;
            }
            if (fabsf(o.c.x - tx) < ts.x * .5f + o.r && fabsf(o.c.y - g.c.y) < fs * .6f + o.r) beside = false;
        }
        if (beside) {
            text_center(dl, font, fs, ImVec2(tx, g.c.y), i == s.sel ? GLOW : INK, t, w);
            if (i == s.sel) {
                char pct[16];
                snprintf(pct, sizeof pct, "%d%%", (int)lroundf(s.layout.scale[i] * 100));
                text_center(dl, font, .03f * h, ImVec2(tx, g.c.y + .035f * h), GLOW, pct, w);
            }
            continue;
        }
        bool above = g.c.y + rr + .05f * h > h;
        float ny = above ? g.c.y - rr - .03f * h : g.c.y + rr + .03f * h, py = above ? g.c.y + rr + .035f * h : g.c.y - rr - .035f * h;
        if (py > h - .02f * h || py < .02f * h) py = g.c.y;
        text_center(dl, font, .024f * h, ImVec2(g.c.x, ny), i == s.sel ? GLOW : INK, t, w);
        if (i == s.sel) {
            char pct[16];
            snprintf(pct, sizeof pct, "%d%%", (int)lroundf(s.layout.scale[i] * 100));
            text_center(dl, font, .03f * h, ImVec2(g.c.x, py), GLOW, pct, w);
        }
    }
    Rect panel, btn[E_COUNT];
    editor_panel(s.layout, w, h, &panel, btn);
    float line = .004f * h;
    plate(dl, panel, line, 1.0f, false,true);
    char edge_title[96];
    float pixels=w-edge_rect(w,h,edit_width(s.sel)).x0;
    SDL_snprintf(edge_title,sizeof edge_title,"%s侧滑区  %.1f%% 屏宽 · %.0f px",s.sel==EDIT_LEFT?"左":"右",100.f*pixels/w,pixels);
    if(s.sel==EDIT_WHEEL565) SDL_snprintf(edge_title,sizeof edge_title,"轮盘展开范围 · %d%%",s.layout.wheelPct565);
    else if(s.sel==EDIT_AMMO && hud_has_bar(config_live_touch_hud())) SDL_snprintf(edge_title,sizeof edge_title,"子弹栏 · %.0f%%",s.layout.ammoScale615*100.f);
    else if(s.sel==EDIT_ARC543) SDL_snprintf(edge_title,sizeof edge_title,"半弧圈 %d%% · %d°",s.layout.arcPct543,s.layout.arcDeg543);
    else if(range_selected) SDL_snprintf(edge_title,sizeof edge_title,"%s 蓝圈 · 按键半径的 %d%%",s.sel==EDIT_Y_RANGE?"Y":s.sel==EDIT_X_RANGE?"X":"A",s.layout.range_pct[s.sel==EDIT_Y_RANGE?2:s.sel==EDIT_A_RANGE]);
    const char *title = (range_selected||edge_selected||s.sel==EDIT_AMMO) && !s.save_failed ? edge_title : T(s.save_failed ? "Could not save layout; please try again." : "Drag toolbar to move");
    float header = std::max(.06f * h, 28.0f), title_size = std::max(.028f * h, 16.0f);
    float title_width = font->CalcTextSizeA(title_size, FLT_MAX, 0, title).x, title_room = (panel.x1 - panel.x0) * .82f;
    if (title_width > title_room) title_size *= title_room / title_width;
    text_center(dl, font, title_size, ImVec2((panel.x0 + panel.x1) * .5f, panel.y0 + header * .5f), GLOW, title);
    for (int i = -1; i <= 1; ++i) {
        float y = panel.y0 + header * (.5f + i * .15f);
        dl->AddLine(ImVec2(panel.x0 + .015f * h, y), ImVec2(panel.x0 + .045f * h, y), INK, line);
    }
    const char *grid_label[] = {"网格 关闭", "网格 密集", "网格 宽松"};
    char weapon_label[64];
    SDL_snprintf(weapon_label, sizeof weapon_label, "武器种类：%s", editor_weapon_name(s.editor_profile));
    const char *const LABEL[E_COUNT] = {range_selected?"减范围":edge_selected ? "减宽" : "-缩放", range_selected?"加范围":edge_selected ? "加宽" : "+缩放",
                                        s.sel==EDIT_ARC543?"减弧度":s.sel==EDIT_X_RANGE?"半弧圈":(range_selected||edge_selected) ? "" : "-透明度",
                                        s.sel==EDIT_ARC543?"加弧度":((s.sel==EDIT_X_RANGE || s.sel==EDIT_A_RANGE) &&
                                        in_editor(C_SHEATHE,editor_quest,control_profile(s)))?"Y 范围":(range_selected||edge_selected) ? "" : "+透明度", weapon_label,
                                        grid_label[s.layout.editor_grid], "按键功能开/关", "按键显示/隐藏",
                                        ranges && in_editor(C_LIGHT,editor_quest,control_profile(s))?"X 范围":"",
                                        ranges && in_editor(C_HEAVY,editor_quest,control_profile(s))?"A 范围":"",
#ifdef __ANDROID__
                                        "导出按键配置", "导入按键配置",
#else
                                        "", "",
#endif
                                        range_selected?"默认范围":edge_selected ? "默认宽度" : "默认值", "取消", "保存"};
    float button_font = std::max(.038f * h, 18.0f);
    for (int i = 0; i < E_COUNT; i++) {
        if (!LABEL[i][0]) continue;
        const float room = (btn[i].x1 - btn[i].x0) * .92f;
        const float wide = font->CalcTextSizeA(button_font, FLT_MAX, 0, T(LABEL[i])).x;
        if (wide > room) button_font *= room / wide;
    }
    for (int i = 0; i < E_COUNT; i++) {
        if (!LABEL[i][0]) continue;
        bool off = false;
        bool lit = false;
        for (const Finger &f : s.f)
            if (f.kind == F_MENU && btn[i].in(f.x, f.y)) lit = true;
        plate(dl, btn[i], line * .8f, off ? .45f : 1.0f, lit || i == E_WEAPON);
        text_center(dl, font, button_font, ImVec2((btn[i].x0 + btn[i].x1) * .5f, (btn[i].y0 + btn[i].y1) * .5f),
                    fade(i == E_SAVE ? GLOW : INK, off ? .45f : 1.0f), T(LABEL[i]));
    }
    if (s.sel >= 0 && s.sel < C_COUNT) {
        char opacity[32];
        SDL_snprintf(opacity, sizeof opacity, "按键透明度 %d%%", (int)lroundf(s.layout.opacity[s.sel] * 100));
        text_center(dl, font, .025f * h, ImVec2((panel.x0 + panel.x1) * .5f, panel.y1 + .025f * h), GLOW, opacity);
    }
    if (s.grid_open) {
        const Rect popup = editor_grid_popup(panel, h);
        const char *const choices[] = {"密集", "宽松", "关闭"};
        const float rh = (popup.y1 - popup.y0) / 3;
        for (int k = 0; k < 3; ++k) {
            Rect option{popup.x0, popup.y0 + k * rh, popup.x1, popup.y0 + (k + 1) * rh, true};
            plate(dl, option, line, s.layout.editor_grid == (k == 0 ? 1 : k == 1 ? 2 : 0) ? 1.0f : .85f, false);
            text_center(dl, font, .065f * h, ImVec2((option.x0 + option.x1) * .5f, (option.y0 + option.y1) * .5f),
                        s.layout.editor_grid == (k == 0 ? 1 : k == 1 ? 2 : 0) ? GLOW : INK, choices[k]);
        }
    }
    if (s.weapon_menu_open) {
        const Rect popup = editor_weapon_popup(w, h);
        plate(dl, popup, line, 1.0f, false,true);
        const float cw = (popup.x1 - popup.x0) * .5f, rh = (popup.y1 - popup.y0) / 8;
        for (int i = 0; i < 15; ++i) {
            const int col = i / 8, row = i % 8;
            Rect option{popup.x0 + col * cw, popup.y0 + row * rh,
                        popup.x0 + (col + 1) * cw, popup.y0 + (row + 1) * rh, true};
            const int profile = EDITOR_WEAPON_IDS[i] < 0 ? -1 : touch_profile_for_weapon(EDITOR_WEAPON_IDS[i]);
            const bool selected = s.editor_profile == profile;
            plate(dl, option, line * .6f, selected ? 1.0f : .82f, selected);
            text_center(dl, font, .045f * h, ImVec2((option.x0 + option.x1) * .5f, (option.y0 + option.y1) * .5f),
                        selected ? GLOW : INK, EDITOR_WEAPON_NAMES[i]);
        }
    }
}

}  // namespace

static void poll_touch_layout_picker(void) {
    static uint8_t data[65536];
    size_t size = 0;
    int result = ui_take_touch_layout(data, sizeof data, &size);
    if (!result || result == -1) return;
    char message[192] = {};
    if (result == 1) {
        if (touch_layout_import((const char *)data, size))
            SDL_strlcpy(message, "已导入当前布局，点击保存生效，取消可撤销", sizeof message);
        else
            SDL_strlcpy(message, "配置文件无效或导入失败，当前布局未更改", sizeof message);
    } else if (result == 2) {
        SDL_strlcpy(message, "按键配置已导出", sizeof message);
    } else {
        SDL_strlcpy(message, "按键配置文件操作失败", sizeof message);
    }
    std::lock_guard<std::mutex> lock(g_lock);
    SDL_strlcpy(g_s.screen_error, message, sizeof g_s.screen_error);
}

static bool draw_reward_receipt(float w,float h){
    RewardReceipt receipt;
    if(!reward_receipt_snapshot(&receipt))return false;
    auto *dl=ImGui::GetForegroundDrawList();
    auto *font=g_hud_font?g_hud_font:ImGui::GetFont();
    int columns=std::min(5,std::max(1,((int)receipt.count+13)/14));
    int rows=((int)receipt.count+columns-1)/columns;
    float text=h*.039f,pad=h*.032f,line=h*.055f;
    float width=std::min(w*.92f,std::max(h*.55f,columns*h*.58f));
    float height=line*(rows+2)+pad*2;
    ImVec2 a{(w-width)*.5f,(h-height)*.5f},b{a.x+width,a.y+height};
    dl->AddRectFilled({0,0},{w,h},IM_COL32(0,0,0,95));
    dl->AddRectFilled(a,b,IM_COL32(35,27,22,248),pad*.6f);
    dl->AddRect(a,b,IM_COL32(189,151,91,255),pad*.6f);
    dl->AddText(font,text,{a.x+pad,a.y+pad},IM_COL32(255,219,153,255),"领取内容");
    float cell=(width-2*pad)/columns;
    for(unsigned i=0;i<receipt.count;++i){
        const auto &item=receipt.items[i];
        const char *name=item.id==REWARD_RECEIPT_TALISMAN?"护石":reward_item_name(item.id);
        char label[160];
        if(name)snprintf(label,sizeof label,"%s X%u",name,item.quantity);
        else snprintf(label,sizeof label,"道具 #%u X%u",item.id,item.quantity);
        float x=a.x+pad+cell*(i/rows),y=a.y+pad+line*(1+i%rows);
        float label_width=font->CalcTextSizeA(text,FLT_MAX,0,label).x;
        float size=text*std::min(1.f,(cell-pad*.35f)/std::max(1.f,label_width));
        dl->AddText(font,size,{x,y},IM_COL32(255,247,229,255),label);
    }
    dl->AddText(font,text*.82f,{a.x+pad,b.y-pad-line*.65f},IM_COL32(209,189,161,255),
        "点击任意位置关闭");
    return true;
}

extern "C" void touch_draw(float w, float h) {
    poll_touch_layout_picker();
    icon_textures_frame();
    if(draw_reward_receipt(w,h))return;
    if(return_map717() && !overlay_menu_open() && !host_input_mouse_free()){
        auto *dl=ImGui::GetForegroundDrawList();
        auto *font=g_hud_font?g_hud_font:ImGui::GetFont();
        const char *hint="猛喵队 · 点击任意位置按 B";
        float size=h*.034f,width=font->CalcTextSizeA(size,FLT_MAX,0,hint).x;
        dl->AddRectFilled({(w-width)*.5f-h*.026f,h*.87f},{(w+width)*.5f+h*.026f,h*.94f},
                          IM_COL32(28,19,11,220),h*.022f);
        dl->AddText(font,size,{(w-width)*.5f,h*.888f},IM_COL32(255,242,202,255),hint);
    }
    if (overlay_menu_open() || host_input_mouse_free() || (touch_loading_active() && !prompt_active529())) return;
    MenuGeom pause;
    bool pausing = menuptr_mix_pause_region(&pause);
    const bool savePrompt = save_shape542() || (touch_loading_active() && prompt_active529());
    if (!savePrompt && !hidden465() && !g_visible && !g_touch_bar && !g_gear_only && !pausing && !hud_touch_active(g_s)) return;
    State s;
    {
        std::lock_guard<std::mutex> l(g_lock);
        s = g_s;
    }
    if (!s.loaded) return;
    if (s.typing || s.edit) pausing = false;
    if (s.w > 0 && (s.w != w || s.h != h)) {  // (the fingers' pixels are the window's; the picture's may differ)
        float kx = w / s.w, ky = h / s.h;
        s.bx *= kx, s.kx *= kx, s.by *= ky, s.ky *= ky;
        for (Finger &f : s.f) if(!f.radial) { f.x *= kx; f.y *= ky; }
    }
    ImFont *font = ImGui::GetFont();
    ImFont *hfont = g_hud_font ? g_hud_font : font;
    if (s.edit) {
        g_editor_visible.store(true, std::memory_order_release);
        g_language = config_editable().language;
        draw_editor(ImGui::GetForegroundDrawList(), font, s, w, h);
        return;
    }
    
    uint64_t now = SDL_GetTicksNS();
    float idle = s.last_ns ? (now - s.last_ns) / 1e9f : 99.0f;
    float a = config_live_touch_opacity() * (idle > 5.0f ? .65f : 1.0f);  // (dimmer after a while untouched)
    ImDrawList *dl = ImGui::GetBackgroundDrawList();  // (under the port's menus and notices)
    // Project the live drag onto the nearest edge in the draw snapshot only.
    for(const Finger &f:s.f)if(f.kind==F_DOCK597){
        auto &slot=f.part?s.layout.padDock:s.layout.gearDock;
        slot=dock597::nearest(f.x,f.y,w,h);
    }
    static uint64_t padSince554;
    if(language567_active() || options567_active())return;
    const bool padPage554=!s.typing && (savePrompt || hidden465() || reveal465 || !g_visible);
    const bool play567=!s.typing && (!hidden465() || (s.in_quest && padTap554.load() && !prompt_active529()));
    static uint64_t gearSince562,gearPrev562;
    bool showGear562=!s.typing && !hideGear434 && (g_visible || g_gear_only) && (play567 || !padPage554 || reveal465);
    gearSlide562.store(gearStep562(gearSlide562.load(),showGear562,now,gearTap562.load(),gearSince562,gearPrev562));
    const bool padEnabled559=(play567 || padPage554) && touch_show_setting(TB_PAD_ICON);
    const bool expanded559=savePrompt || padDraw554(padEnabled559,now,padTap554.load(),padSince554);
    static uint64_t prev559;
    float slide559=padOffset559.load();
    float step559=prev559 && now>prev559?std::min(1.f,float(now-prev559)/(200*MS)):0.f;
    prev559=now;
    slide559=(!padEnabled559 || savePrompt)?0.f:std::clamp(slide559+(expanded559?-step559:step559),0.f,1.f);
    padOffset559.store(slide559);
    if(padEnabled559){
        ImDrawList *fg=ImGui::GetForegroundDrawList();
        float r=h*.041f;
        auto center=dock597::position(s.layout.padDock,r,w,h,slide559);
        ImVec2 c(center.x,center.y);
        disc(fg,c,r,reveal465.load(),.92f);
        auto pt=[&](float u,float v){return ImVec2(c.x+u*r,c.y+v*r);};
        ImU32 ivory=IM_COL32(249,227,177,255),dark=IM_COL32(67,42,22,255);
        fg->AddRectFilled(pt(-.62f,-.32f),pt(.62f,.24f),ivory,.22f*r);
        for(int d:{-1,1})fg->AddLine(pt(d*.40f,-.06f),pt(d*.54f,.30f),ivory,.35f*r);
        fg->AddLine(pt(-.50f,-.05f),pt(-.17f,-.05f),dark,.083f*r);
        fg->AddLine(pt(-.335f,-.21f),pt(-.335f,.11f),dark,.083f*r);
        fg->AddCircleFilled(pt(.25f,.035f),r*.074f,dark);
        fg->AddCircleFilled(pt(.42f,-.13f),r*.074f,dark);
    }
    // Controller HUD has its own visibility. Keep the virtual buttons hidden.
    const bool hudOnly588=padHud588.load() && !g_visible && hud_touch_active(s) &&
        !g_hudoff && !prompt_active529() && !results538() && !saving533();
    if(padPage554 && !hudOnly588 && !(menuptr_world614() && g_visible)){
        if(pausing && menuptr_box_recipe())draw_mix_pause(dl,font,pause,w,h);
        if(!reveal465){
            if(play567 && !hideGear434 && (g_visible || g_gear_only || hidePlay567))cached_control(dl,font,s.layout,C_SETTINGS,w,h,s,a*.9f);
            return;
        }
    }
    if (!g_visible) {  // (hidden: the settings button alone, a little fainter)
        if (g_gear_only) cached_control(dl, font, s.layout, C_SETTINGS, w, h, s, a * .75f);
        if (!g_touch_bar && !hud_touch_active(s)) {
            if (pausing) draw_mix_pause(dl, font, pause, w, h);
            return;
        }
    }
    // Draw gesture ranges before every touch control, including custom PNG controls.
    if(s.arcStart543 && g_visible && !s.menu && !s.edit) {
        uint64_t age=SDL_GetTicksNS()-s.arcStart543;
        if(age<300*MS) drawArc543(dl,s.layout,w,h,std::min(1.f,float(age)/(150*MS)),s.arcDir543);
    }
    if(g_visible) for(const Finger &f:s.f) if(f.kind==F_BUTTON && f.radial && !f.done && f.radial_stage) {
        const ImVec2 center(f.radial_cx*w/f.radial_w,f.radial_cy*h/f.radial_h);
        const float limit=f.radial_outer*h/f.radial_h;
        draw_range598(dl,s.layout,center,limit,true,item_ring_width(h));
        const float displayDistance=hypotf(f.x-f.radial_cx,f.y-f.radial_cy);
        const float radius=std::min(displayDistance,f.radial_outer);
        if(radius>f.radial_inner) dl->AddCircle(ImVec2(f.radial_cx*w/f.radial_w,f.radial_cy*h/f.radial_h),
            radius*h/f.radial_h,ITEM_RING_GOLD,64,item_ring_width(h));
    }
    int ranged = ranged_layout_profile(control_profile(s));
    if (g_visible && s.menu && in_mode(C_DPAD, s.menu, s.in_quest, ranged)) cached_control(dl, font, s.layout, C_DPAD, w, h, s, a);
    for (int i = 0; i < C_COUNT; i++)
        if ((g_visible || (i == C_WHEEL && hud_touch_active(s))) && i != C_DPAD && in_mode(i, s.menu, s.in_quest, ranged))
            cached_control(dl, font, s.layout, i, w, h, s, a * (i==C_SETTINGS?std::max(.5f,s.layout.opacity[i]):s.layout.opacity[i]));

    if(hud_has_bar(config_live_touch_hud()) && ammo_enabled(s) && !g_hudoff &&
       weapon_ranged(weapon_hunter())==WEAPON_BOWGUN)draw_ammo617(dl,hfont,s,w,h,a);
    // the HUD parts that answer a finger: the item bar's turn, the art performed, the lock-on
    Zones z = zones();
    Rect item = zone_rect(z, TZ_ITEM, w, h), target = zone_rect(z, TZ_TARGET, w, h), arts = zone_rect(z, TZ_ARTS, w, h);
    // Self-drawn 5-slot bar with icons: only in the "5-slot bar" touch mode, in a hunt (not a town / lobby),
    // with the menu closed and the debug hudoff override off.
    int bar_mode = config_live_touch_hud();
    const bool prowler_bar=hud_has_bar(bar_mode)&&s.in_quest&&s.detected_weapon==15;
    bool in_town = g_town_ns != 0 && plat_now_ns() - g_town_ns < 1000 * 1000000ull;
    if (hud_has_bar(bar_mode) && !s.menu && !g_hudoff && !in_town && s.in_quest) {
        BarGeom g = item_bar_geom(s.layout,w,h);
        float sw = g.sw, pitch = g.pitch, cx = g.cx, cy0 = g.cy0, fh = g.fh;
        float fx0 = g.fx0, fx1 = g.fx1, fy0 = g.fy0, fy1 = g.fy1;
        // [#105] Slide-in animation: after a notch the strip glides one pitch back into place with an
        // ease-out curve, instead of snapping to the new five slots. anim_off starts one pitch to the
        // entry side and eases to 0. Direction sign is calibrated on-device if it comes out reversed.
        const float BAR_ANIM_MS = 120.0f;
        float anim_off = 0.0f;
        if (s.item_anim_ns) {
            float el = (now - s.item_anim_ns) / 1e6f;
            float t = el / BAR_ANIM_MS;
            if (t < 0.0f) t = 0.0f;
            if (t > 1.0f) t = 1.0f;
            float ease = 1.0f - (1.0f - t) * (1.0f - t) * (1.0f - t);
            anim_off = -(float)s.item_dir * pitch * (1.0f - ease);
        }
        // [#122] Interior is transparent: no slate panel fill and no recessed slot fill; [#125] the frame
        // is two gold rules only. Icons, outlined names and the count badge sit over the live game scene.
        const ImU32 FRAME_GOLD = ITEM_RING_GOLD;
        const ImU32 BADGE_BG   = IM_COL32(16, 2, 7, 235);
        const ImU32 NUM_WHITE  = IM_COL32(245, 245, 245, 255);
        const ImU32 NAME_OUTLINE = IM_COL32(0, 0, 0, 255);  // [#126] opaque: no semi-transparent layering grime on the edge

        // [#139] Linear ramps, no cubic ease. The rule grows centre-outward, and the centre starts dimming
        // before the grow finishes; the translucent trail then spreads outward to the tips.
        float bt_sec = now / 1e9f;
        float ph = fmodf(bt_sec * 2.4f, 6.283185307179586f) / 6.283185307179586f;
        // [#142] Cycle split: main bar owns [0,M], bomb slot owns [M,1] (it lights only after the main
        // rules have vanished). Main: grow centre-outward → full-opacity plateau → taper out.
        // The taper keeps a thin continuous centre line (never snaps apart); only near the end does the
        // whole thin rule shrink to nothing.
        const float M = .55f;
        const float G1m = .35f, G2m = .65f;  // main local: grow-end / plateau-end
        float mp = std::clamp(ph / M, 0.f, 1.f);
        float grow, hvis, taper = 0.f;
        if (ph >= M)      { grow = 1.f; hvis = 0.f; taper = 1.f; }
        else if (mp < G1m) { grow = mp / G1m;             hvis = grow; }
        else if (mp < G2m) { grow = 1.f;                  hvis = 1.f; }
        else              { grow = 1.f; taper = (mp - G2m) / (1.f - G2m); hvis = 1.f - taper; }
        // [#134] Separator diamonds run opposite the rules.
        float vvis = 1.f - hvis;
        ImU32 rule_h = fade(FRAME_GOLD, a * hvis);
        ImU32 rule_v = fade(FRAME_GOLD, a * vvis);
        const ImU32 separator = fade(FRAME_GOLD, a * .48f);
        float head = .032f * h, thk = item_ring_width(h);
        float lx = fx0 + (1.f - grow) * (cx - fx0);
        float rx = fx1 - (1.f - grow) * (fx1 - cx);
        const int NS = 28;        // segments across the rule for the centre-outward taper
        const float BAND = .22f;  // taper transition width, in normalized half-distance
        for (int rl = 0; rl < 2; ++rl) {
            float ry = rl == 0 ? fy0 : fy1;
            if (taper <= 0.f) {
                // grow / full-opacity plateau: one rule grown centre-outward, tips at both ends.
                dl->AddLine(ImVec2(lx + head, ry), ImVec2(rx - head, ry), rule_h, thk);
                dl->AddTriangleFilled(ImVec2(lx, ry), ImVec2(lx + head, ry - thk * .35f), ImVec2(lx + head, ry + thk * .35f), rule_h);
                dl->AddTriangleFilled(ImVec2(rx, ry), ImVec2(rx - head, ry - thk * .35f), ImVec2(rx - head, ry + thk * .35f), rule_h);
            } else {
                // [#144] Taper spreads from both tips toward the centre: the ends thin first while the
                // centre keeps its thickness; only at the very end does the whole rule (centre + ends)
                // shrink to ~0 together, so the centre no longer vanishes ahead of the sides.
                float x0 = lx + head, x1 = rx - head;
                for (int i = 0; i < NS; ++i) {
                    float u0 = (float)i / NS, u1 = (float)(i + 1) / NS, um = (u0 + u1) * .5f;
                    float d = fabsf(um - .5f) * 2.f;  // 0 = centre, 1 = either tip
                    float band_t = 1.f - taper;       // thinned front retreats from the tips toward the centre
                    float prof = 1.f - .75f * std::clamp((d - band_t) / BAND, 0.f, 1.f);
                    float seg_thk = thk * (1.f - taper) * prof;
                    if (seg_thk <= thk * .03f) continue;
                    dl->AddLine(ImVec2(x0 + (x1 - x0) * u0, ry), ImVec2(x0 + (x1 - x0) * u1, ry), rule_h, seg_thk);
                }
                float tip_thk = thk * (1.f - taper);
                if (tip_thk > thk * .03f) {
                    dl->AddTriangleFilled(ImVec2(lx, ry), ImVec2(lx + head, ry - tip_thk * .35f), ImVec2(lx + head, ry + tip_thk * .35f), rule_h);
                    dl->AddTriangleFilled(ImVec2(rx, ry), ImVec2(rx - head, ry - tip_thk * .35f), ImVec2(rx - head, ry + tip_thk * .35f), rule_h);
                }
            }
        }
        // [#136] Separators are small upright slender diamonds: vertically a little stretched, sides kept narrow,
        // not too long. Opposite phase to the rules.
        float vmid = (fy0 + fy1) * .5f, vr = .006f * h;
        float vw = vr * .55f, vh = vr * 1.25f;
        for (int k = -2; k <= 1; ++k) {
            float vx = cx + (k + .5f) * pitch;
            dl->AddQuadFilled(ImVec2(vx, vmid - vh), ImVec2(vx + vw, vmid), ImVec2(vx, vmid + vh), ImVec2(vx - vw, vmid), separator);
        }

        // Get icon UV from font atlas; read the live pouch snapshot (anchor TODO: offline it is empty)
        HudSlot snap[HUDBAR_SLOTS];
        int win[5];
        int n = bar_snapshot(s,snap,win);
        ImFontAtlasRect cat_rect;
        bool have_cat_icon=prowler_bar && g_prowler_icon_id>=0 &&
                           ImGui::GetIO().Fonts->GetCustomRect(g_prowler_icon_id,&cat_rect);
        ImFontAtlasRect irect;
        bool have_icon = (g_icon_id >= 0) && g_icon_w > 0 && ImGui::GetIO().Fonts->GetCustomRect(g_icon_id, &irect);
        ImFontAtlasRect wheel_irect;
        bool have_wheel_icon = g_wheel_icon_id >= 0 && g_wheel_icon_w > 0 &&
                               ImGui::GetIO().Fonts->GetCustomRect(g_wheel_icon_id, &wheel_irect);
        ImTextureRef icon_tex = have_icon ? ImGui::GetIO().Fonts->TexRef : ImTextureRef();
        static int dbg_icon = 0;
        float fs_cnt = .024f * h, pad = sw * .10f;
        float icon_dy = sw * .08f;   // [#127] icon box and count badge nudged down inside the tighter frame
        // [#124] Badges are collected during the slot loop and drawn afterwards, on the very top layer
        // above every icon/name/neighbour slot, so the held count is never covered.
        struct BadgeSlot { float x, y, r; char txt[16]; };
        BadgeSlot badges[5]; int nb = 0;
        // [#105] Clip the sliding strip to the frame outline: animated slots/icons/names/badges must
        // not spill outside the bar while they glide in. The frame border and the Y button stay outside this clip.
        dl->PushClipRect(ImVec2(fx0, fy0), ImVec2(fx1, fy1), true);
        for (int d = -2; d <= 2; d++) {
            float sx0 = cx + d * pitch + anim_off - sw * .5f;
            float sx1 = cx + d * pitch + anim_off + sw * .5f;
            // Icon box scaled 1.5x about its slot-centre (name row and badge keep their place).
            float ibx0 = sx0 + pad, ibx1 = sx1 - pad;
            float iby0 = cy0 + pad + icon_dy, iby1 = cy0 + fh * .62f + icon_dy;
            float icx = (ibx0 + ibx1) * .5f, icy = (iby0 + iby1) * .5f;
            float ih = (iby1 - iby0) * 1.08f;
            // [#129] 1:1 square: keep the current height as the side, center horizontally; no further scale change.
            float side = ih;
            ImVec2 q0(icx - side * .5f, icy - side * .5f), q1(icx + side * .5f, icy + side * .5f);
            // [#128] Center slot no longer draws its own gold outline: its side rails duplicated the
            // neighbouring separators. No recessed slot fill (transparent) either.

            int slot = win[d + 2];
            if (slot < 0 || slot >= n || snap[slot].id == 0) continue;
            int iid = snap[slot].id;
            int bi = hud_icon_base(iid);  // [#171] supply variant -> ordinary counterpart for icon lookup
            // Icon cell/tint tables only cover ids 0..599. A real pouch item beyond the icon
            // atlas (e.g. id 606 怪力种子) still occupies the slot: draw name + count and leave
            // the icon area as the slot background. Do not continue here -- that would hide the
            // name/count and make the slot look empty.
            const int in_icon = g_hud_cell && bi >= 0 && bi <= g_hud_id_max;
            int cell = in_icon ? g_hud_cell[bi] : -1;
            if (dbg_icon < 8) {
                fprintf(stderr, "[icon] slot=%d iid=%d cell=%d have=%d id=%d w=%d h=%d irect=(%d,%d,%d,%d)\n",
                        slot, iid, cell, have_icon, g_icon_id, g_icon_w, g_icon_h, irect.x, irect.y, irect.w, irect.h);
                dbg_icon++;
            }
            bool wheel_drawn = !prowler_bar && have_wheel_icon && draw_wheel_item_icon(dl, ImGui::GetIO().Fonts->TexRef,
                                                                         wheel_irect, bi, q0, q1, 255);
            if (prowler_bar) {
                if (have_cat_icon) draw_prowler_action_icon(dl,ImGui::GetIO().Fonts->TexRef,cat_rect,iid,{icx,icy},side);
            } else if (!wheel_drawn && cell >= 0 && have_icon) {
                const short *r = g_hud_rect + cell * 4;
                float uw = irect.uv1.x - irect.uv0.x, vh = irect.uv1.y - irect.uv0.y;
                ImVec2 uv0(irect.uv0.x + r[0] / (float)g_icon_w * uw, irect.uv0.y + r[1] / (float)g_icon_h * vh);
                ImVec2 uv1(irect.uv0.x + (r[0] + r[2]) / (float)g_icon_w * uw, irect.uv0.y + (r[1] + r[3]) / (float)g_icon_h * vh);
                unsigned char rr = 255, gg = 255, bb = 255;
                if (g_hud_rgb && in_icon) { rr = g_hud_rgb[bi * 3]; gg = g_hud_rgb[bi * 3 + 1]; bb = g_hud_rgb[bi * 3 + 2]; }
                dl->AddImage(icon_tex, q0, q1, uv0, uv1,
                             IM_COL32(rr, gg, bb, 255));
            }
            else if (!wheel_drawn) {
                // Fuzzy build: silhouette not paired offline yet. Draw a placeholder box in the icon
                // area and show the itm native cell/col number so an on-device screenshot can be matched
                // back to the eng GSM block table. No guessed silhouette is bound here.
                int ic = (bi >= 0 && bi <= HUD_ITM_MAX) ? hud_itm_cell[bi] : -1;
                int kc = (bi >= 0 && bi <= HUD_ITM_MAX) ? hud_itm_col[bi] : 0;
                ImVec2 p0 = q0, p1 = q1;
                dl->AddRect(p0, p1, IM_COL32(120, 140, 150, 160), .004f * h, 0, 1.0f);
                char lab[24];
                if (ic >= 0) snprintf(lab, sizeof(lab), kc ? "c%d k%d" : "c%d", ic, kc);
                else snprintf(lab, sizeof(lab), "?");
                float fs_lab = .018f * h;
                ImVec2 lts = hud_text_extent(font,fs_lab,lab);
                dl->AddText(font, fs_lab,
                            ImVec2((p0.x + p1.x) * .5f - lts.x * .5f, (p0.y + p1.y) * .5f - lts.y * .5f),
                            IM_COL32(150, 170, 180, 220), lab);
            }
            // Item name, drawn under the icon (white) with a black outline so it reads over the
            // now-transparent interior.
            if (const char *nm = prowler_bar ? (g_prowler_action_name ? g_prowler_action_name[iid] : nullptr) : hud_name_lookup(iid)) {
                float fs_name = (prowler_bar?.0154f:.022f)*h;
                ImVec2 nts = hud_text_extent(hfont,fs_name,nm);
                float nx = sx0 + (sw - nts.x) * .5f;
                float ny = cy0 + fh * .78f;  // [#127] name row shifted to fit the shorter frame
                float ow = fs_name * .14f;  // outline half-thickness
                // [#126] Outline: 16 evenly spaced points on a circle of radius ow (not a 3x3 grid, whose
                // diagonal offset was sqrt(2)*ow and made the outline lopsided). Opaque black, so stacked
                // layers don't accumulate to a grey dirty edge.
                for (int k = 0; k < 16; ++k) {
                    float ang = k * (6.283185307179586f / 16.0f);
                    float ox = cosf(ang) * ow, oy = sinf(ang) * ow;
                    dl->AddText(hfont, fs_name, ImVec2(nx + ox, ny + oy), NAME_OUTLINE, nm);
                }
                dl->AddText(hfont, fs_name, ImVec2(nx, ny), NUM_WHITE, nm);
            }
            // [#122/#124/#125] Badge anchored to the icon's top-right corner by a fixed offset relative to
            // its own slot (same relative position on every slot, left and right alike); geometry recorded
            // here and painted after the loop on the top layer. No global edge clamp: that used to shift the
            // right-end badges inward and make the two ends disagree.
            const int amount=prowler_bar?hudbar_prowler_cost(iid):snap[slot].count;
            if (amount>=0 && (prowler_bar || amount>0) && nb < 5) {
                float br = sw * .18f;
                // [#129] Badge sits over the icon's top-right corner: center pulled left/down inside the
                // corner (~0.55r in from the right and top edges), so the circle covers the corner.
                float bcx = prowler_bar ? sx0 + sw - br : q1.x - br * .55f;
                float bcy = prowler_bar ? fy0 + br : q0.y + br * .55f;
                if (bcy - br < fy0) bcy = fy0 + br;  // keep the whole circle below the top edge (vertical only; symmetric left/right)
                badges[nb].x = bcx; badges[nb].y = bcy; badges[nb].r = br;
                snprintf(badges[nb].txt, sizeof(badges[nb].txt), "%d", amount);
                ++nb;
            }
        }
        dl->PopClipRect();
        // [#124] Paint every count badge on the top layer, above all icons, names and neighbour slots.
        for (int k = 0; k < nb; ++k) {
            ImVec2 bc(badges[k].x, badges[k].y);
            dl->AddCircleFilled(bc, badges[k].r, BADGE_BG, 24);
            ImVec2 ts = hfont->CalcTextSizeA(fs_cnt, FLT_MAX, 0, badges[k].txt);
            dl->AddText(hfont, fs_cnt, ImVec2(bc.x - ts.x * .5f, bc.y - ts.y * .5f), NUM_WHITE, badges[k].txt);
        }

        // Independent shortcut to the right of the main item bar.
        const int shortcut_id = prowler_bar?s.cat_shortcut:s.shortcut_item;
        const bool picking_shortcut = s.shortcut_binding;
        const int shortcut_alpha = picking_shortcut && (now / (180*MS)) % 2 ? 65 : 255;
        int bomb = -1; unsigned bcnt = 0;
        for (int i = 0; i < n; ++i) if (snap[i].id == shortcut_id) { bomb = i; bcnt = snap[i].count; break; }
        float gap = pitch * .35f;
        float dx0 = fx1 + gap + h*s.layout.shortcut_dx, dx1 = dx0 + sw, dw = dx1 - dx0;
        const float shortcut_dy=h*s.layout.shortcut_dy;
        cy0 += shortcut_dy;
        fy0 += shortcut_dy;
        fy1 += shortcut_dy;
        ImVec2 orbit((dx0+dx1)*.5f,(fy0+fy1)*.5f);
        float orbit_r=std::max(dw,fh)*.64f;
        if (picking_shortcut) {
            constexpr uint64_t interval = 160 * MS, cycle = 1200 * MS;
            const uint64_t phase = now % cycle;
            for (int ring = 0; ring < 6; ++ring) {
                const uint64_t start = ring * interval;
                if (phase < start || phase >= start + 2 * interval) continue;
                const float brightness = 1.f - float(phase - start) / (2 * interval);
                dl->AddCircle(orbit, orbit_r * (1.f + .14f * ring), fade(FRAME_GOLD, a * brightness), 64, thk);
            }
        } else {
            const float angle = float(now % (3200 * MS)) / (3200 * MS) * 6.2831853f;
            for (int i = 0; i < 64; ++i) {
                const float t0 = angle + i * (4.712389f / 64);
                const float t1 = angle + (i + 1) * (4.712389f / 64);
                dl->AddLine({orbit.x + cosf(t0) * orbit_r, orbit.y + sinf(t0) * orbit_r},
                            {orbit.x + cosf(t1) * orbit_r, orbit.y + sinf(t1) * orbit_r},
                            fade(FRAME_GOLD, a * (.2f + .8f * i / 63)), thk);
            }
        }
        if (bomb >= 0) {
            int iid = shortcut_id;
            const int in_icon = g_hud_cell && iid >= 0 && iid <= g_hud_id_max;
            int cell = in_icon ? g_hud_cell[iid] : -1;
            float ibx0 = dx0 + pad, ibx1 = dx1 - pad;
            float iby0 = cy0 + pad + icon_dy, iby1 = cy0 + fh * .62f + icon_dy;
            float icx = (ibx0 + ibx1) * .5f, icy = (iby0 + iby1) * .5f;
            float side = (iby1 - iby0) * 1.08f;
            ImVec2 q0(icx - side * .5f, icy - side * .5f), q1(icx + side * .5f, icy + side * .5f);
            bool wheel_drawn = !prowler_bar && have_wheel_icon && draw_wheel_item_icon(dl, ImGui::GetIO().Fonts->TexRef,
                                                                         wheel_irect, iid, q0, q1, shortcut_alpha);
            if (prowler_bar) {
                if (have_cat_icon) draw_prowler_action_icon(dl,ImGui::GetIO().Fonts->TexRef,cat_rect,iid,{icx,icy},side,shortcut_alpha);
            } else if (!wheel_drawn && cell >= 0 && have_icon) {
                const short *r = g_hud_rect + cell * 4;
                float uw = irect.uv1.x - irect.uv0.x, vh = irect.uv1.y - irect.uv0.y;
                ImVec2 uv0(irect.uv0.x + r[0] / (float)g_icon_w * uw, irect.uv0.y + r[1] / (float)g_icon_h * vh);
                ImVec2 uv1(irect.uv0.x + (r[0] + r[2]) / (float)g_icon_w * uw, irect.uv0.y + (r[1] + r[3]) / (float)g_icon_h * vh);
                unsigned char rr = 255, gg = 255, bb = 255;
                if (g_hud_rgb && in_icon) { rr = g_hud_rgb[iid * 3]; gg = g_hud_rgb[iid * 3 + 1]; bb = g_hud_rgb[iid * 3 + 2]; }
                dl->AddImage(icon_tex, q0, q1, uv0, uv1, IM_COL32(rr, gg, bb, shortcut_alpha));
            } else if (!wheel_drawn) {
                int ic = (iid >= 0 && iid <= HUD_ITM_MAX) ? hud_itm_cell[iid] : -1;
                int kc = (iid >= 0 && iid <= HUD_ITM_MAX) ? hud_itm_col[iid] : 0;
                dl->AddRect(q0, q1, IM_COL32(120, 140, 150, 160), .004f * h, 0, 1.0f);
                char lab[24];
                if (ic >= 0) snprintf(lab, sizeof(lab), kc ? "c%d k%d" : "c%d", ic, kc);
                else snprintf(lab, sizeof(lab), "?");
                float fs_lab = .018f * h;
                ImVec2 lts = hud_text_extent(font,fs_lab,lab);
                dl->AddText(font, fs_lab, ImVec2((q0.x + q1.x) * .5f - lts.x * .5f, (q0.y + q1.y) * .5f - lts.y * .5f),
                            IM_COL32(150, 170, 180, 220), lab);
            }
            const int amount=prowler_bar?hudbar_prowler_cost(iid):static_cast<int>(bcnt);
            if (amount>=0 && (prowler_bar || amount>0)) {
                float br = sw * .18f;
                float bcx = prowler_bar ? dx1 - br : q1.x - br * .55f;
                float bcy = prowler_bar ? fy0 + br : q0.y + br * .55f;
                if (bcy - br < fy0) bcy = fy0 + br;
                dl->AddCircleFilled(ImVec2(bcx, bcy), br, BADGE_BG, 24);
                char btxt[16]; snprintf(btxt, sizeof(btxt), "%d", amount);
                ImVec2 bts = hud_text_extent(hfont,fs_cnt,btxt);
                dl->AddText(hfont, fs_cnt, ImVec2(bcx - bts.x * .5f, bcy - bts.y * .5f), NUM_WHITE, btxt);
            }
            // [#138] Name under the icon, same outlined white style as the main slots.
            if (const char *nm = prowler_bar ? (g_prowler_action_name ? g_prowler_action_name[shortcut_id] : nullptr) : hud_name_lookup(shortcut_id)) {
                float fs_name = (prowler_bar?.0154f:.022f)*h;
                ImVec2 nts = hud_text_extent(hfont,fs_name,nm);
                float nx = dx0 + (sw - nts.x) * .5f;
                float ny = cy0 + fh * .78f;
                float ow = fs_name * .14f;
                for (int k = 0; k < 16; ++k) {
                    float ang = k * (6.283185307179586f / 16.0f);
                    float ox = cosf(ang) * ow, oy = sinf(ang) * ow;
                    dl->AddText(hfont, fs_name, ImVec2(nx + ox, ny + oy), NAME_OUTLINE, nm);
                }
                dl->AddText(hfont, fs_name, ImVec2(nx, ny), NUM_WHITE, nm);
            }
        }
        // Center slot: white circular Y button hanging off the bottom frame edge (clear of the name row).
        {
            ImVec2 bc(cx, fy1 + sw * .26f);
            float br = sw * .17f;
            dl->AddCircleFilled(bc, br, IM_COL32(255, 255, 255, 255), 32);
            dl->AddCircle(bc, br, IM_COL32(20, 20, 20, 255), 32, br * .10f);
            const char *yt = "Y";
            float fy = br * 1.35f;
            ImVec2 ts = hud_text_extent(font,fy,yt);
            dl->AddText(font, fy, ImVec2(bc.x - ts.x * .5f, bc.y - ts.y * .52f), IM_COL32(20, 20, 20, 255), yt);
        }

        item.x0 = fx0;
        item.x1 = fx1;
        item.y0 = fy0;
        item.y1 = fy1;
        item.ok = true;
    }
    if (s.wheel_open && hud_has_wheel(bar_mode) && !s.menu && s.in_quest && s.wheel_cat==(s.detected_weapon==15)) {
        auto *fonts=ImGui::GetIO().Fonts;
        ImFontAtlasRect icon_rect;
        const int atlas_id=s.wheel_cat?g_prowler_icon_id:g_wheel_icon_id;
        const bool have_icon=atlas_id>=0 && fonts->GetCustomRect(atlas_id,&icon_rect);
        const ImVec2 center=place(s.layout,C_WHEEL,w,h).c;
        const int page=s.wheel_page[s.wheel_cat];
        int selected=s.pad_wheel?s.pad_wheel_slot:s.wheel_binding;
        if (selected<0) for (const Finger &finger:s.f)
            if (finger.kind==F_WHEEL) selected=finger.part;
        const float wheelH=h*(s.layout.wheelPct565*.01f);
        if (selected>=0) dl->AddLine(center,wheel_slot(selected,center,wheelH),GOLD,wheelH*.0025f);
        static HudSlot held[HUDBAR_SLOTS];
        static uint32_t pouch_generation = 0;
        static int pouch_size = 0;
        const int fresh = s.wheel_cat ? -1 : hudbar_copy_if_changed(held, &pouch_generation);
        if (fresh >= 0) pouch_size = fresh;
        const int held_n = s.wheel_cat ? 0 : pouch_size;
        static ImVec2 cached_center(-FLT_MAX,-FLT_MAX), positions[8];
        static float cached_height=-1;
        if(cached_center.x!=center.x || cached_center.y!=center.y || cached_height!=wheelH) {
            cached_center=center;cached_height=wheelH;
            for(int i=0;i<8;++i) positions[i]=wheel_slot(i,center,wheelH);
        }
        // Compare current contents, not a timer: item consumption/crafting updates
        // this draw immediately, including duplicate pouch entries and page edits.
        static int previous_n=-1;
        static uint16_t previous_ids[8]; static unsigned counts[8];
        const uint16_t *ids=s.wheel_items[s.wheel_cat][page];
        bool changed=fresh>=0 || previous_n!=held_n || memcmp(previous_ids,ids,sizeof previous_ids)!=0;
        if(changed) {
            previous_n=held_n;memcpy(previous_ids,ids,sizeof previous_ids);
            memset(counts,0,sizeof counts);
            for(int k=0;k<held_n;++k) for(int i=0;i<8;++i)
                if(held[k].id==ids[i]) counts[i]+=held[k].count;
        }
        for (int i=0;i<8;i++) {
            const ImVec2 p=positions[i];
            dl->AddCircleFilled(p,wheelH*.061f,IM_COL32(35,27,20,220),32);
            dl->AddCircle(p,wheelH*.061f,i==selected?GLOW:GOLD,32,wheelH*.002f);
            if (i==s.wheel_binding) wheel_rings(dl,p,wheelH*.061f,now,GOLD,wheelH*.006f);
            const uint16_t id=s.wheel_items[s.wheel_cat][page][i];
            if (!id) continue;
            const ImVec2 icon_center(p.x,p.y-.014f*wheelH);
            if (have_icon && s.wheel_cat) draw_prowler_action_icon(dl,fonts->TexRef,icon_rect,id,icon_center,wheelH*.064f);
            if (have_icon && !s.wheel_cat) {
                const float r=wheelH*.032f;
                draw_wheel_item_icon(dl,fonts->TexRef,icon_rect,id,{p.x-r,icon_center.y-r},{p.x+r,icon_center.y+r},255);
            }
            if (!s.wheel_cat) {
                const unsigned count=counts[i];
                char value[16];
                snprintf(value,sizeof value,"%u",count);
                text_center(dl,font,.018f*wheelH,{p.x+.038f*wheelH,p.y-.013f*wheelH},INK,value,w);
            } else if (int cost=hudbar_prowler_cost(id); cost>=0) {
                char value[16];
                snprintf(value,sizeof value,"%d",cost);
                text_center(dl,font,.018f*wheelH,{p.x+.038f*wheelH,p.y-.013f*wheelH},INK,value,w);
            }
            const char *name=s.wheel_cat ? (g_prowler_action_name && id<=56 ? g_prowler_action_name[id] : nullptr)
                                         : hud_name_lookup(id);
            if (name) {
                float size=.018f*wheelH;
                const float width=hud_text_extent(font,size,name).x;
                if (width>.094f*wheelH) size*=.094f*wheelH/width;
                text_center(dl,font,size,{p.x,p.y+.028f*wheelH},INK,name,w);
            }
        }
        if(!s.pad_wheel && bar_mode==HUD_WHEEL && s.wheel_binding>=0){
            const char *hint=s.wheel_cat?"点击当前支援行动绑定":"点击当前道具绑定";
            text_center(dl,font,.025f*wheelH,{center.x,center.y>h*.5f?center.y-.26f*wheelH:center.y+.26f*wheelH},GLOW,hint,w);
        }
        const char *label=page==0?"1/3":page==1?"2/3":"3/3";
        const float size=wheelH*.020f;
        const ImVec2 ts=hud_text_extent(font,size,label);
        dl->AddText(font,size,{center.x-ts.x*.5f,center.y-ts.y*.5f},IM_COL32(35,27,20,255),label);
    }
    if(hudOnly588)return;
    if (!hud_has_bar(config_live_touch_hud()) && item.ok && !s.menu && touch_show_setting(TB_ITEM_ARROWS)) {
        for (int d = -1; d <= 1; d += 2) {
            bool lit = now < s.item_flash && s.item_dir == d;
            Geo g = item_arrow(item, d, h);
            disc(dl, g.c, g.r, lit, a);
            float ch = g.r * .42f;
            dl->AddTriangleFilled(ImVec2(g.c.x + d * ch, g.c.y), ImVec2(g.c.x - d * ch * .6f, g.c.y - ch), ImVec2(g.c.x - d * ch * .6f, g.c.y + ch),
                                  fade(lit ? GLOW : INK, a));
        }
    }
    if (touch_arts_visible554() && arts.ok && now < s.art_flash) {
        float rows[3][2];
        int nr = arts_rows(z, w, h, rows);
        if (s.art_row >= 0 && s.art_row < nr)
            dl->AddRect(ImVec2(arts.x0, rows[s.art_row][0]), ImVec2(arts.x1, rows[s.art_row][1]), fade(GLOW, a), .01f * h, 0, .005f * h);
    }
    if (target.ok && config_live_lock_on()) {  // the lock-on: a padlock by the target camera's icon, lit (and its ring) while on
        ImVec2 c((target.x0 + target.x1) * .5f, (target.y0 + target.y1) * .5f);
        float rr = std::max(target.x1 - target.x0, target.y1 - target.y0) * .52f;
        if (s.lock) dl->AddCircle(c, rr, fade(GLOW, a * (.6f + .3f * sinf(now / 1e9f * 4))), 40, .005f * h);
        ImVec2 pc(target.x0 - .02f * h, target.y1 - .02f * h);
        dl->AddCircleFilled(pc, .022f * h, fade(DEEP, a * .85f), 20);
        dl->AddCircle(pc, .022f * h, fade(GOLD, a), 20, .003f * h);
        padlock(dl, pc, .026f * h, s.lock, fade(s.lock ? GLOW : INK, a), fade(DEEP, a));
    }
    if (pausing) draw_mix_pause(dl, font, pause, w, h);
}


extern "C" float touch_ammo_transform615(float source_x,float source_y,float sx,float sy,float *x,float *y){
    if(!g_touch_bar || !hud_has_bar(config_live_touch_hud()) || !weapon_ranged(weapon_hunter()))return 1.f;
    static uint64_t frame;static float loX=1e30f,hiX=-1e30f,loY=1e30f,hiY=-1e30f,cx=640,cy=570;
    if(frame!=g_present_count){
        if(loX<=hiX){cx=(loX+hiX)*.5f;cy=(loY+hiY)*.5f;}
        loX=loY=1e30f;hiX=hiY=-1e30f;frame=g_present_count;
    }
    loX=std::min(loX,source_x);hiX=std::max(hiX,source_x);
    loY=std::min(loY,source_y);hiY=std::max(hiY,source_y);
    float k=ammoScale615.load(),dx=ammoX615.load(),dy=ammoY615.load();
    (void)sx;(void)sy;
    float aspect=g_render_aspect>0?g_render_aspect:16.f/9.f;
    *x=1280.f*(3055.f/3200.f)+dx*(1280.f/aspect)+(source_x-cx)*k;
    *y=720.f*(465.f/1440.f)+dy*720.f+(source_y-cy)*k;
    return k;
}
