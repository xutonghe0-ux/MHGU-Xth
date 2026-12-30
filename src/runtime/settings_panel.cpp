#include <fstream>
#include <iomanip>
#include <sstream>
#include <dirent.h>
#include <strings.h>
#include "encyclopedia.h"
#include "runtime_mod_ui.h"
#include "runtime_mod.h"
#ifndef __ANDROID__
#include "cloud_ui.h"
#endif
#include "pause.h"
#include "settings_panel.h"
#include "actions.h"
#include "android_files.h"
#include "binding_view.h"
#include "config.h"
#include "ordered_combo.h"
#include "menu_confirm.h"
#include "settings_locale.h"
#include "settings_icons.h"
#include "app_actions.h"
#include "format_reset.h"
#include "cheats.h"
#include "forge.h"
#include "overlay.h"
#include "padmap.h"
#include "keymap.h"
#include "modorder.h"
#include "net/net.h"
#include "net/yuzu_room.h"
#include "touch.h"
#include "textinput.h"
#include "xth_ui.h"
#include <SDL3/SDL.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <climits>
#include <cstring>
#include <ctime>
#include <deque>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <strings.h>
#include <thread>
#include <vector>

extern "C" SDL_Window *ui_window(void);  // (ui.c: the main window, global C linkage)

namespace {
enum class View { Main, RuntimeMods748, KeyboardMouse747, Keep566, Keyboard, CloseChanges, Exit, Restart, Reset, Move, Conflicts, KeyCapture, Keybinds, Actions, TouchButtons, TouchFunctions, RangedAim669, Gesture556, GesturePicker667, Group592, Pick592, DualScreen, TouchTemplates, TemplateDetail, TemplateChanges, TemplateOverwrite, ComboEdit, TouchIcons, TouchIconEdit,
                  PadList, PadMap, Format, PadBind, PadCapture, Browse, Yuzu, Room, NetworkRecomp, NetworkNative, Notice, Cloud };
enum class Command { None, Save };
struct Row {
    int *strength = nullptr;
    ImU32 swatch598=0;
    std::string id, title, value;
    std::string key, help;  // its ini key (config.c g_settings; its help: config_help), or a help text of its own
    bool enabled = true, cold = false, action = false, warn = false;
    bool header = false, current = false;  // a section title (not a row to select); the choice a dropdown has now
    bool menu = false;                     // Confirm opens a dropdown of its choices
    int tint = 0;                          // 0 default, 1 green, 2 yellow, 3 red (value text colour)
    bool dot = false;                      // draw the region colour circle at the row's far right
    int dot_tint = 0;                      // region circle colour: 1 CN, 2 LATAM, 3 other overseas, 0 default
    int toggle = -1;                       // On / Off (1 / 0; -1: not a switch): the phone draws a switch
    bool number = false;                   // a number: left / right step it (the phone: - and + buttons on the row)
    std::string second_value;
    std::function<void(int)> second_adjust;
    bool keycap = false;                   // a self-drawn keyboard character key (grid layout, 10 per line)
    bool accent_btn = false;               // a highlighted action button: filled plate in a distinct colour from the brown rows
    std::string ping;                      // latency label drawn just left of the toggle (direct-join row)
    int wide = 0;                         // >0: this action button lays out side-by-side in a n-column paired row
    int pad_action = -1;                    // >=0: a PadBind row with three tap-to-record diamond slots
    int pad_slot[PAD_SLOTS] = {-1, -1, -1};
    std::function<void(int)> adjust;
    std::function<void()> activate;
    std::function<void()> toggle_action;  // tap the switch slot itself (direct-join row); empty: the row body owns the toggle
};
struct Target {
    std::string id;
    ImVec2 center;
    bool enabled;
};
struct Origin {
    View view;
    std::string focus;
    float scroll;
};
// A row's choices, listed in a window of their own under it (or above it, near the bottom) while it is open: the
// controller moves in the list, Confirm picks, Back or a click elsewhere closes it
struct Dropdown {
    bool open = false, hovered = false, anchored = false;
    std::string row;  // the row it belongs to
    std::vector<std::string> names;
    int selected = 0;
    std::function<void(int)> set;
    ImRect anchor;  // that row on the screen, this frame (draw_rows)
    std::string title;  // (the phone's picker: its row's title over the choices)
};
struct Keyboard {
    std::string title, original, buffer;
    size_t cursor = 0, capacity = 255;
    bool upper = false, select_all = false;
    int purpose = 0;  // 0 plain text, 1 Yuzu nickname (rule hint on top, valid accept enters the room list)
    std::function<bool(const std::string &, std::string &)> commit;
};
// The phone's sizes (touch_panel, each frame), from the screen's height in its pixels: a row, a tab and a button about
// 0.09 of it, the text 0.034
struct Metrics {
    float H = 720, f = 16, row = 40, pad = 8, line = 2;
};
// A finger dragging a list (a child window: the rows, the picker's choices) and the glide after it lets go
struct Drag {
    ImGuiID window = 0;
    float from = 0, scroll = 0, last = 0, velocity = 0;  // (the finger's height and the scroll as the drag began; px / s)
    bool pressed = false, moving = false;                // (moving: past the threshold, no longer a tap)
};
struct State {
    bool gestureHelpOpen = false;
    bool gestureBoardHelp = false;
    int gestureSlot = -1, gestureAction = SW_OFF556;
    std::string gestureTitle;
    std::function<void(int)> gestureCommit;
    Config draft = {}, saved = {};
    bool editing = false, floating = false, advanced = false, focus_request = true, saved_notice = false;
    bool aspect_custom = false;  // the aspect row shows Custom (not one of the presets)
    int page = 0;
    View view = View::Main;
    Command command = Command::None;
    std::string focus, error;
    bool vibrationOpen = false;
    bool revealVibration = false;
    ImGuiID vibrationDrag = 0;
    std::string expanded598[2], optionHelp598;
    bool reveal598[2]={};
    void hideHelp598(){expanded598[0].clear();expanded598[1].clear();reveal598[0]=reveal598[1]=false;}
    std::string help_row, hovered;  // the row whose help shows (the one focused or pointed at last); the one pointed at
    bool pointing = false;          // the mouse pointer is on one of the view's rows (hovered: also the focused one)
    float help_height = 0;          // room for the longest help of the tab (last frame's)
    std::vector<Target> targets;
    std::vector<Origin> origins;
    Dropdown dropdown;
    Keyboard keyboard;
    uint64_t quest_keys[HP_QUESTS_MAX] = {}, next_quest_key = 1;
    bool restore_scroll = false;
    float scroll = 0, guide_height = 0;
    int focus_scroll_frames = 0;
    ImVec2 move_start = {}, move_position = {};
    // The mouse: dragging the top of the menu moves it, the grip at its bottom right corner sizes it (custom_size,
    // 0: as tall as its rows, as wide as it is by default); either one detaches it
    ImVec2 custom_size = {}, drag_mouse = {}, drag_from = {};
    int dragging = 0;  // 1 moving, 2 sizing
    bool dragged = false;  // (the press moved the menu: the tab under it is not chosen when it lets go)
    float header_bottom = 0;  // (the top part that moves the menu, from the window's top: last frame's)
    bool position_override = false;
    int capture_bind = -1;     // the keybind (BIND_*) a key is being chosen for; -1: the chat key
    bool capture_add = false;  // the key chosen is that keybind's second, else its only one
    int capture_pad_action = -1;  // the PAD_* action a PadBind slot is being chosen for; -1: none
    int capture_pad_slot = -1;    // which of its PAD_SLOTS; -1: none
    int capture_pad_restore = -1; // the slot's previous value, restored if the capture is cancelled
    uint64_t capture_pad_ns = 0;  // when that PadCapture view opened (4 s: a slot with no press clears)
    uint64_t pad_cooldown_until = 0;  // after a capture lands, swallow a short back-key tail so the press's release/edge doesn't pop the page
    // The phone's layout (touch_ui)
    bool touch = false;    // (not Android: the last press on the menu was a finger's - overlay.cpp marks them)
    bool touch_next = false;
    bool swallow = false;  // the press under way does nothing when it lets go (it closed the picker, began a drag)
    ImGuiID list = 0;      // the list of rows (a child window) this frame; 0: the menu itself scrolls (keyboard / mouse)
    Metrics m;
    Drag drag;
    bool yuzu_enter_list = false;  // valid nickname accept: after the keyboard pops, switch straight to the room list
    bool yuzu_session_nick = false;  // valid nickname accepted during THIS process only; reset on app restart (ini old name is NOT reused)
    std::string port_input;
    int inline_field = 0;   // 0 none, 1 direct IP, 2 Recomp port
    uint64_t inline_open_ns = 0;  // when the inline keyboard was raised (grace period before hiding it back)
    bool capture_from_actions = false;  // the keybind or chat key is being chosen from the Game actions screen (Keys)
} s;
std::atomic<bool> request_exit, request_back, is_dirty, is_confirming, is_capturing, capture_mouse, capture_wheel,
    capture_pointing, capture_pad;
std::atomic<bool> request_editor_touch_buttons;
std::atomic<bool> request_touch_editor_finished;
std::atomic<bool> request_editor_touch_functions;
bool touch_buttons_from_editor;
int editor_touch_show_global[TB_COUNT];
int touch_buttons_combo_profile = TOUCH_UNIVERSAL_PROFILE;
void copy_touch_editor_combo_fields(Config &to, const Config &from) {
    memcpy(to.touch_weapon_combo, from.touch_weapon_combo, sizeof to.touch_weapon_combo);
    memcpy(to.touch_weapon_combo_pad, from.touch_weapon_combo_pad, sizeof to.touch_weapon_combo_pad);
    memcpy(to.touch_combo_name, from.touch_combo_name, sizeof to.touch_combo_name);
}
struct TouchTemplateTab {
    std::string names[TOUCH_TEMPLATE_COUNT], name, notice;
    bool valid[TOUCH_TEMPLATE_COUNT] = {}, saving = false;
    int selected = 0;
} touch_templates;
struct TouchIconTab {
    int selected = 0, requested_button = -1;
    uint64_t generation = 0;
    bool pending = false, active = false;
    std::string notice;
} touch_icons;
// The game actions (runtime/actions.h, the [Actions*] sections of the ini): edited as a draft like the settings, saved
// with them. dev: the device whose bindings the rows show (0 the controller, 1 keyboard and mouse); weapon: 0 every
// weapon, 1..15 that class's own bindings; capture: the action an input is being chosen for (-1: none)
struct ActionTab {
    ActProfile draft, saved;
    int tab = 0;  // what the list and the drawing show: an index into tab_defs()
    int dev = 0, weapon = 0, capture = -1, capture_row = -1, layout = ACT_LAYOUT_ADVANCED;  // layout: the one shown (a profile without a Layout key is Advanced)
     // (capture_row: a merged row of the Simple layout)
    bool capture_add = false;
    Uint64 capture_start = 0;
};
ActionTab &acts() {
    static ActionTab *tab = new ActionTab();  // (two profiles: too big for the stack, and zeroed)
    return *tab;
}
// (the key pressed while a key is being chosen, or KEY_MOUSE + a mouse button; -1: none yet)
std::atomic<int> captured_key{-1};
// (the SDL gamepad button index pressed while a PadBind slot is being chosen; -1: none yet)
std::atomic<int> captured_padbtn{-1};
static void end_pad_capture();  // (defined near begin_pad_capture; ask_back / pop clear the waiting slot early)
bool forge_requested;  // the Mods tab's "Open the Forge menu" (game thread, as the rest of the panel)
const char *tr(const char *text) { return settings_text(s.draft.language, text); }
std::string fmt(const char *text, ...) {
    char buffer[512];
    va_list args;
    va_start(args, text);
    vsnprintf(buffer, sizeof buffer, tr(text), args);
    va_end(args);
    return buffer;
}
// The phone's layout (touch_panel): rows, tabs and buttons a finger hits, a header with Back / Save / Close, lists that
// a finger drags, a picker for a row's choices, - and + on a number's. On Android always (no hover, wheel or keyboard
// there; a controller still works it as before); elsewhere while fingers work the menu (a mouse click puts it back)
bool touch_ui() {
#ifdef __ANDROID__
    return true;
#else
    return s.touch;
#endif
}
// The menu's colours ([Application] Theme, applied as it is picked): Blue, the original look; Gold, a warm panel
// where rows light up with a gold bar at their left instead of a frame, and tabs that are only their names,
// underlined; and Hunter, after the game's own windows (the item pouch) - a maroon panel with a red and green rule at
// its top and bottom, gold corners, rows split by lines and the focused one filled gold.
struct Theme {
    ImU32 panel, edge, row, row_hover, row_focus, tab, tab_active, accent, accent_bright, text, text_dim, text_off,
        warn, divider, popup;
    bool bar;         // the focused row: lit with a bar at its left (else framed)
    float rounding;   // of the window, the rows and the tabs
    bool game;        // Hunter: the game's window frame (draw_frame), lines between the rows, a filled header
    ImU32 header;     // (game: the header band's colour)
};
const Theme &theme() {
    static const Theme blue = {IM_COL32(6, 10, 17, 250),     IM_COL32(110, 217, 255, 255), IM_COL32(23, 33, 48, 255),
                               IM_COL32(38, 71, 99, 255),    IM_COL32(41, 82, 117, 255),   IM_COL32(15, 23, 36, 255),
                               IM_COL32(46, 102, 143, 255),  IM_COL32(111, 216, 255, 255), IM_COL32(111, 216, 255, 255),
                               IM_COL32(244, 247, 252, 255), IM_COL32(178, 192, 208, 255), IM_COL32(132, 145, 160, 255),
                               IM_COL32(255, 184, 145, 255), IM_COL32(52, 72, 94, 255),    IM_COL32(13, 20, 31, 255),
                               false,                        3.f};
    static const Theme gold = {IM_COL32(34, 25, 19, 248),    IM_COL32(139, 97, 40, 255),   IM_COL32(251, 236, 206, 10),
                               IM_COL32(229, 195, 126, 28),  IM_COL32(213, 162, 79, 64),   IM_COL32(0, 0, 0, 0),
                               IM_COL32(0, 0, 0, 0),         IM_COL32(213, 162, 79, 255),  IM_COL32(247, 226, 162, 255),
                               IM_COL32(242, 216, 170, 255), IM_COL32(175, 150, 128, 255), IM_COL32(124, 107, 90, 255),
                               IM_COL32(210, 106, 80, 255),  IM_COL32(139, 97, 40, 90),    IM_COL32(42, 31, 23, 252),
                               true,                         6.f};
    static const Theme hunter = {IM_COL32(65, 56, 45, 236),    IM_COL32(0, 0, 0, 255),       IM_COL32(0, 0, 0, 0),
                                 IM_COL32(255, 255, 255, 20),  IM_COL32(176, 145, 24, 235),  IM_COL32(0, 0, 0, 0),
                                 IM_COL32(0, 0, 0, 0),         IM_COL32(236, 212, 44, 255),  IM_COL32(255, 232, 84, 255),
                                 IM_COL32(242, 238, 232, 255), IM_COL32(196, 176, 166, 255), IM_COL32(132, 112, 106, 255),
                                 IM_COL32(255, 96, 72, 255),   IM_COL32(96, 88, 88, 255),    IM_COL32(65, 56, 45, 250),
                                 false,                        0.f,                          true,
                                 IM_COL32(112, 80, 45, 255)};
    return s.draft.menu_theme == THEME_BLUE ? blue : s.draft.menu_theme == THEME_HUNTER ? hunter : gold;
}
ImVec4 vec(ImU32 c) { return ImGui::ColorConvertU32ToFloat4(c); }
ImU32 fade(ImU32 c, float a) {
    return (c & 0x00ffffffu) | ((ImU32)std::clamp(((c >> 24) & 0xff) * a, 0.f, 255.f) << 24);
}
// The phone's colours beside the theme's: Hunter's are the touch controls' (touch.cpp) - dark plates with a bronze edge
// and a gold rule, the picked row and tab lit ochre to gold as the game's cursor
struct Look {
    ImU32 plate, edge, rule, lit, ink, dim, glow, bar0, bar1, band;
};
Look touch_look() {
    const Theme &t = theme();
    if (t.game)
        return {IM_COL32(28, 20, 15, 235),   IM_COL32(112, 76, 34, 255),  IM_COL32(222, 186, 96, 255),
                IM_COL32(92, 62, 22, 255),   IM_COL32(244, 232, 200, 255), IM_COL32(204, 186, 160, 255),
                IM_COL32(255, 214, 92, 255), IM_COL32(206, 158, 42, 240),  IM_COL32(122, 82, 22, 225),
                IM_COL32(22, 19, 16, 250)};
    return {t.popup, t.divider | IM_COL32_A_MASK, t.accent, fade(t.accent, .35f), t.text, t.text_dim, t.accent_bright,
            fade(t.accent, .55f), fade(t.accent, .25f), t.popup};
}
using xth_ui::diamond;
using xth_ui::hunter_frame;
void hunter_clock(ImDrawList *dl, const ImRect &r, float line) {
    if (r.GetWidth() < r.GetHeight()) return;
    hunter_frame(dl,r,line,IM_COL32(19,18,16,244),false);
    const std::time_t now = std::time(nullptr);
    const std::tm *local = std::localtime(&now);
    if (!local) return;
    const float y = r.GetCenter().y;
    const float radius = std::min(r.GetHeight()*.35f,r.GetWidth()*.065f), tau = 6.2831853f;
    const ImU32 gold = IM_COL32(255,224,128,255);
    struct PixelRun { unsigned char x,y,width,r,g,b,a; };
    static constexpr PixelRun dial[] = {
#include "settings_clock_pixels.inc"
    };
    const float pixel = radius/40.f;
    for (int i=0;i<3;++i) {
    const ImVec2 center(r.Min.x+radius*(1.5f+i*2.35f),y);
    for (const auto &run : dial) {
        const ImVec2 p(center.x+(run.x-40)*pixel,center.y+(run.y-40)*pixel);
        dl->AddRectFilled(p,{p.x+run.width*pixel,p.y+pixel},IM_COL32(run.r,run.g,run.b,run.a));
    }
    auto point = [&](float turns, float distance) {
        return ImVec2(center.x+std::sin(tau*turns)*distance,center.y-std::cos(tau*turns)*distance);
    };
    dl->AddLine(center,point((local->tm_hour%12+local->tm_min/60.f)/12.f,radius*.5f),gold,line*1.7f);
    dl->AddLine(center,point(local->tm_min/60.f,radius*.73f),IM_COL32(255,248,220,255),line);
    }
    static double next_power_poll = -1;
    static int percent = -1;
    const double frame_time = ImGui::GetTime();
    if (frame_time >= next_power_poll || next_power_poll-frame_time > 15.) {
        int reading = -1;
        SDL_GetPowerInfo(nullptr,&reading);
        percent = reading;
        next_power_poll = frame_time + 15.;
    }
    char status[32];
    char clock[12];
    std::snprintf(clock,sizeof clock,"%02d:%02d",local->tm_hour,local->tm_min);
    if (percent >= 0)
        std::snprintf(status,sizeof status,"%d%%",percent);
    else
        std::snprintf(status,sizeof status,"--%%");
    const float start = r.Min.x + radius*7.6f;
    const float end = r.Max.x - line * 4.f;
    if (end <= start) return;
    ImFont *font = ImGui::GetFont();
    float text_size = std::min(ImGui::GetFontSize(),r.GetHeight()*.62f);
    const float reserved = font->CalcTextSizeA(text_size,FLT_MAX,0,"00:00   100%").x + text_size*.85f + line*3;
    const float available = end-start;
    if (reserved > available) text_size *= available/reserved;
    const ImVec2 text = font->CalcTextSizeA(text_size,FLT_MAX,0,status);
    const float icon_h = text_size*.5f, icon_w = icon_h*1.7f;
    const float text_x = end-text.x;
    const float icon_x = text_x-icon_w-line*3;
    dl->AddText(font,text_size,{text_x,y-text.y*.5f},gold,status);
    const ImVec2 clock_size = font->CalcTextSizeA(text_size,FLT_MAX,0,clock);
    const float clock_x = icon_x-line*3-clock_size.x;
    dl->AddText(font,text_size,{clock_x,y-clock_size.y*.5f},gold,clock);
    if (icon_x >= start && icon_h > 2*line) {
        const ImVec2 a(icon_x,y-icon_h*.5f), b(icon_x+icon_w,y+icon_h*.5f);
        dl->AddRect(a,b,gold,1.f,0,line*.6f);
        dl->AddRectFilled({b.x,y-icon_h*.2f},{b.x+line,y+icon_h*.2f},gold);
        if (percent > 0)
            dl->AddRectFilled({a.x+line,a.y+line},
                              {a.x+line+(icon_w-2*line)*std::min(percent,100)/100.f,b.y-line},gold);
    }
    const float middle = clock_x - radius*.55f;
    const float d = radius * .54f;
    if (middle-start < d*2.f) return;
    const ImU32 ivory = IM_COL32(212,202,174,255);
    dl->AddRectFilled({start,y-d},{middle,y+d},IM_COL32(56,48,39,255));
    for (float x=start+d*.2f; x+d*1.8f < middle; x+=d*2.f) {
        ImVec2 spiral[] = {{x,y+d*.75f},{x,y-d*.75f},{x+d*1.65f,y-d*.75f},
                          {x+d*1.65f,y+d*.75f},{x+d*.42f,y+d*.75f},
                          {x+d*.42f,y-d*.35f},{x+d*1.24f,y-d*.35f},
                          {x+d*1.24f,y+d*.32f},{x+d*.81f,y+d*.32f}};
        dl->AddPolyline(spiral,9,ivory,ImDrawFlags_None,line);
    }
}

void hunter_dashed_rule(ImDrawList *dl, float left, float right, float y, float line) {
    const float period=std::max(line*70, (right-left)/4.f), dash=period-line*4;
    dl->AddLine({left,y},{right,y},IM_COL32(18,14,10,230),line*1.8f);
    for (float x=left;x<right;x+=period) {
        const float a=std::max(x,left), b=std::min(x+dash,right);
        if (a<b) dl->AddLine({a,y},{b,y},IM_COL32(255,253,240,255),std::max(2.f,line*.85f));
    }
}
// Text with a dark shadow under it (readable on the gold of the picked row, as the game's)
void shadow_text(ImDrawList *dl, float size, ImVec2 p, ImU32 col, const char *text, float wrap = 0) {
    float o = std::max(1.f, size * .06f);
    dl->AddText(ImGui::GetFont(), size, ImVec2(p.x + o, p.y + o), fade(IM_COL32(0, 0, 0, 170), ((col >> 24) & 0xff) / 255.f),
                text, nullptr, wrap);
    dl->AddText(ImGui::GetFont(), size, p, col, text, nullptr, wrap);
}
// A finger's button: a dark square plate with an edge and a rule inside (the touch controls' discs, made square), gold
// studs on its corners (Hunter); lit while held, faded while it does nothing
void plate(ImDrawList *dl, const ImRect &r, float line, bool held, bool enabled) {
    const Look k = touch_look();
    if (theme().game) {
        hunter_frame(dl, r, std::max(1.f,line*.6f), fade(held ? k.lit : k.plate, enabled ? 1.f : .65f), false);
        return;
    }
    float a = enabled ? 1.f : .45f, in = line * 1.8f;
    dl->AddRectFilled(ImVec2(r.Min.x, r.Min.y + line), ImVec2(r.Max.x, r.Max.y + line), fade(IM_COL32(0, 0, 0, 110), a));
    dl->AddRectFilled(r.Min, r.Max, fade(held ? k.lit : k.plate, a));
    dl->AddRect(r.Min, r.Max, fade(k.edge, a), 0, 0, line);
    dl->AddRect(ImVec2(r.Min.x + in, r.Min.y + in), ImVec2(r.Max.x - in, r.Max.y - in), fade(k.rule, a * .7f), 0, 0,
                std::max(1.f, line * .45f));
    if (theme().game)
        for (ImVec2 c : {r.Min, ImVec2(r.Max.x, r.Min.y), ImVec2(r.Min.x, r.Max.y), r.Max})
            diamond(dl, c, line * 1.5f, fade(k.rule, a));
    if (held)
        dl->AddRect(ImVec2(r.Min.x - line, r.Min.y - line), ImVec2(r.Max.x + line, r.Max.y + line), fade(k.glow, .7f), 0,
                    0, line);
}
// The glyphs on the phone's buttons: an arrow (dir -1: back), a cross (close), - and +
void chevron(ImDrawList *dl, ImVec2 c, float r, int dir, ImU32 col, float thick) {
    dl->PathLineTo(ImVec2(c.x - dir * r * .5f, c.y - r));
    dl->PathLineTo(ImVec2(c.x + dir * r * .5f, c.y));
    dl->PathLineTo(ImVec2(c.x - dir * r * .5f, c.y + r));
    dl->PathStroke(col, 0, thick);
}
void cross(ImDrawList *dl, ImVec2 c, float r, ImU32 col, float thick) {
    dl->AddLine(ImVec2(c.x - r, c.y - r), ImVec2(c.x + r, c.y + r), col, thick);
    dl->AddLine(ImVec2(c.x - r, c.y + r), ImVec2(c.x + r, c.y - r), col, thick);
}
void sign(ImDrawList *dl, ImVec2 c, float r, bool plus, ImU32 col, float thick) {
    dl->AddRectFilled(ImVec2(c.x - r, c.y - thick * .5f), ImVec2(c.x + r, c.y + thick * .5f), col);
    if (plus)
        dl->AddRectFilled(ImVec2(c.x - thick * .5f, c.y - r), ImVec2(c.x + thick * .5f, c.y + r), col);
}
// State 1 is on, 0 is off, and 2 is recording.
void switch_mark(ImDrawList *dl, const ImRect &r, int state) {
    const Look k = touch_look();
    float line = s.m.line, in = line * 1.3f, side = r.GetHeight() - in * 2;
    ImU32 base = state == 1 ? IM_COL32(229, 182, 43, 255)
                : state == 2 ? IM_COL32(232, 184, 48, 255)
                             : IM_COL32(38, 38, 58, 230);
    ImU32 knob = state == 1 ? IM_COL32(255, 238, 139, 255) : state == 2 ? IM_COL32(28, 20, 15, 255)
                                                   : IM_COL32(128, 108, 92, 255);
    dl->AddRectFilled(r.Min, r.Max, base);
    dl->AddRect(r.Min, r.Max, state == 0 ? k.edge : IM_COL32(0, 0, 0, 170), 0, 0, line * .7f);
    float x = state != 0 ? r.Max.x - in - side : r.Min.x + in;
    ImRect knob_r(x, r.Min.y + in, x + side, r.Max.y - in);
    dl->AddRectFilled(knob_r.Min, knob_r.Max, knob);
    dl->AddRect(knob_r.Min, knob_r.Max, IM_COL32(0, 0, 0, 170), 0, 0, std::max(1.f, line * .4f));
    diamond(dl, knob_r.GetCenter(), side * .2f,
            state == 1 ? IM_COL32(28, 20, 15, 255) : IM_COL32(60, 48, 40, 255));
}
// The Mods tab: the mods folder's state (modorder.h), which is saved with the rest of the settings
constexpr int PAGES = 8, MODS_PAGE = 5, CHEATS_PAGE = 6, APP_PAGE = 7;
const char *const page_names[PAGES] = {"Display", "Graphics & Audio", "Controls", "Network",
                                       "Misc",    "Mods",             "Cheats",   "Menu Options"};
struct ScanResult {
    std::vector<std::string> names;  // (the order ModConflict's indexes are in)
    ModScan scan = {};
    std::atomic<bool> done{false};
    ~ScanResult() { modscan_free(&scan); }
};
struct Mods {
    std::vector<ModEntry> draft, saved, boot;
    bool boot_set = false;
    std::shared_ptr<ScanResult> scan;
} mods;
bool same_mods(const std::vector<ModEntry> &a, const std::vector<ModEntry> &b) {
    if (a.size() != b.size())
        return false;
    for (size_t i = 0; i < a.size(); ++i)
        if (a[i].on != b[i].on || strcmp(a[i].name, b[i].name))
            return false;
    return true;
}
bool mods_dirty() { return !same_mods(mods.draft, mods.saved); }
// The Cheats tab: each cheat on or off (cheats.h), applied while the game runs when the settings are saved
struct Cheats {
    std::vector<char> draft, saved;
} cheat_tab;
bool cheats_dirty() { return cheat_tab.draft != cheat_tab.saved; }
void load_cheats() {
    cheat_tab.draft.assign(cheats_count(), 0);
    for (int i = 0; i < cheats_count(); ++i)
        cheat_tab.draft[i] = cheats_on(i);
    cheat_tab.saved = cheat_tab.draft;
}
bool mods_restart() { return !same_mods(mods.saved, mods.boot); }
void load_mods() {
    ModEntry all[MODS_MAX];
    int n = mods_installed(all, MODS_MAX);
    mods.draft.assign(all, all + n);
    mods.saved = mods.draft;
    if (!mods.boot_set) {
        mods.boot = mods.draft;
        mods.boot_set = true;
    }
    mods.scan.reset();
}
void start_scan() {
    auto result = std::make_shared<ScanResult>();
    for (const auto &m : mods.draft)
        result->names.push_back(m.name);
    std::sort(result->names.begin(), result->names.end(),
              [](const std::string &a, const std::string &b) { return strcasecmp(a.c_str(), b.c_str()) < 0; });
    mods.scan = result;
    std::thread([result]() {
        std::vector<std::array<char, 128>> names;
        for (const auto &n : result->names) {
            names.emplace_back();
            snprintf(names.back().data(), 128, "%s", n.c_str());
        }
        modscan_run(reinterpret_cast<const char(*)[128]>(names.data()), (int)names.size(), &result->scan);
        result->done = true;
    }).detach();
}
int mod_index(const std::string &name) {
    for (int i = 0; i < (int)mods.draft.size(); ++i)
        if (name == mods.draft[i].name)
            return i;
    return -1;
}
bool changed592=false;
#include "group_store592.inc"
bool dirty();
// The tab that shows the build's version (MHGU_VERSION, the Makefile's VERSION) in the bottom right corner
constexpr int VERSION_PAGE = APP_PAGE;
struct GuideLayout {
    ImVec2 offset[4];
    ImVec2 version;  // where the build's version goes (VERSION_PAGE only)
    float height = 0;
};
GuideLayout guide_layout(float width) {
    GuideLayout layout;
    float f = ImGui::GetFontSize(), x = 0, y = 0;
    const char *labels[] = {"Navigation", "Confirm", "Back", "Save"};
    for (int i = 0; i < 4; i++) {
        float item_width = f * 1.4f + ImGui::CalcTextSize(tr(labels[i])).x;
        if (x && x + item_width > width) {
            x = 0;
            y += f + ImGui::GetStyle().ItemSpacing.y;
        }
        layout.offset[i] = ImVec2(x, y);
        x += item_width + f;
    }
    if (s.page == VERSION_PAGE) {  // (at the right; on a line of its own when it doesn't fit after the guides)
        float version_width = ImGui::CalcTextSize(MHGU_VERSION).x;
        if (x + version_width > width)
            y += f + ImGui::GetStyle().ItemSpacing.y;
        layout.version = ImVec2(width - version_width, y);
    }
    layout.height = y + f;
    return layout;
}
// A row's help at the bottom, wrapped as ImGui wraps it (so its height is what CalcTextSize measured), with the
// warnings in it (shout) in bright red.
void draw_help(ImDrawList *draw, ImVec2 pos, ImU32 col, const std::string &text, float wrap) {
    static const char *const shout[] = {"NOT FOR HDR400 DISPLAYS"};
    const ImU32 red = IM_COL32(255, 20, 20, 255);
    std::vector<bool> loud(text.size(), false);
    for (const char *en : shout)
        for (const char *w : {en, tr(en)})  // (English, and the menu's language)
            for (size_t at = text.find(w); at != std::string::npos; at = text.find(w, at + 1))
                for (size_t i = at; i < at + strlen(w); i++) loud[i] = true;
    ImFont *font = ImGui::GetFont();
    float size = ImGui::GetFontSize(), y = pos.y;
    const char *base = text.c_str(), *end = base + text.size();
    for (const char *line = base; line <= end;) {
        const char *nl = (const char *)memchr(line, '\n', (size_t)(end - line));
        const char *line_end = nl ? nl : end;
        const char *s = line;
        do {
            const char *eol = line_end > s ? ImFontCalcWordWrapPositionEx(font, size, s, line_end, wrap) : s;
            if (eol <= s && s < line_end) eol = s + 1;
            float x = pos.x;
            for (const char *a = s; a < eol;) {
                const char *b = a;
                bool l = loud[(size_t)(a - base)];
                while (b < eol && loud[(size_t)(b - base)] == l) b++;
                draw->AddText(font, size, ImVec2(x, y), l ? red : col, a, b);
                x += font->CalcTextSizeA(size, FLT_MAX, 0.f, a, b).x;
                a = b;
            }
            y += size;
            s = eol < line_end ? ImTextCalcWordWrapNextLineStart(eol, line_end) : line_end;
        } while (s < line_end);
        if (!nl) break;
        line = nl + 1;
    }
}

void draw_guides(ImGuiWindow *window, const GuideLayout &layout, float top) {
    auto *draw = window->DrawList;
    ImVec2 start(window->InnerRect.Min.x + ImGui::GetStyle().WindowPadding.x, top);
    ImU32 background = ImGui::GetColorU32(ImGuiCol_WindowBg) | IM_COL32_A_MASK;
    draw->AddRectFilled(ImVec2(window->InnerRect.Min.x, top - ImGui::GetStyle().ItemSpacing.y),
                        ImVec2(window->InnerRect.Max.x, top + layout.height), background);
    const int icons[] = {SettingsIcons::Dpad, SettingsIcons::Confirm, SettingsIcons::Back, SettingsIcons::Save};
    const char *labels[] = {"Navigation", "Confirm", "Back", "Save"};
    float f = ImGui::GetFontSize();
    for (int i = 0; i < 4; i++) {
        ImVec2 pos(start.x + layout.offset[i].x, start.y + layout.offset[i].y);
        // (Save: the top face button, Y / X / triangle - Ctrl+S on the keyboard - greyed while there is nothing to save)
        SettingsIcons::draw(draw, pos, f, s.draft.button_icons, icons[i],
                            i == 3 ? 3
                                   : menu_confirm_position(menu_confirm_policy_now(), overlay_face_position(0),
                                                           overlay_face_position(1), i == 2));
        draw->AddText(ImVec2(pos.x + f * 1.4f, pos.y),
                      i == 3 && !dirty() ? theme().text_off : ImGui::GetColorU32(ImGuiCol_Text), tr(labels[i]));
    }
    if (s.page == VERSION_PAGE)
        draw->AddText(ImVec2(start.x + layout.version.x, start.y + layout.version.y), theme().text_dim, MHGU_VERSION);
}
bool confirmation() {
    return s.view == View::CloseChanges || s.view == View::Exit || s.view == View::Restart ||
           s.view == View::Keep566 || s.view == View::Reset || s.view == View::Format || s.view == View::Notice || s.view == View::TemplateChanges || s.view == View::TemplateOverwrite;
}
bool equal(const Config &a, const Config &b) {
#define SAME(f)                                                                                              \
    if (a.f != b.f)                                                                                          \
    return false
    SAME(display_mode);
    SAME(width);
    SAME(height);
    SAME(render_w);
    SAME(render_h);
    SAME(render_scale);
    SAME(low_end);
    SAME(effects);
    SAME(upscale_filter);
    SAME(lsfg); SAME(custom664); SAME(material668); SAME(material_export668);
    SAME(full_textures);
    SAME(shadows);
    SAME(draw_grass);
    SAME(bloom);
    SAME(reverb);
    SAME(speech_chat);
    SAME(adreno_fix);
    SAME(fps);
    SAME(vsync);
    SAME(vk_display_timing);
    SAME(touch_weapon_layouts);
    SAME(shader_prewarm);
    SAME(draw_distance);
    SAME(smooth_gradients);
    SAME(fix_walk_cycle);
    SAME(fix_kerning);
    SAME(bold_text);
    SAME(hdr);
    SAME(hdr_peak);
    SAME(hdr_game);
    SAME(hdr_ui);
    SAME(hdr_tonemap);
    SAME(hdr_gamma);
    SAME(hdr_exposure);
    SAME(hdr_highlights);
    SAME(hdr_shadows);
    SAME(hdr_contrast);
    SAME(hdr_saturation);
    SAME(hdr_highlight_saturation);
    SAME(hdr_flare);
    SAME(hdr_bloom);
    SAME(hdr_scene);
    SAME(hdr_format);
    SAME(hdr_analysis);
    SAME(msaa);
    SAME(fxaa);
    SAME(fxaa_mode);
    SAME(face_buttons);
    SAME(kbm_prompts);
    SAME(camera_key_speed); SAME(stick_camera_smoothing); SAME(forge_scale);
    if (memcmp(a.stick_deadzone, b.stick_deadzone, sizeof a.stick_deadzone) ||
        strcmp(a.forge_key, b.forge_key) || strcmp(a.controller747, b.controller747)) return false;
    SAME(ldn_port);
    SAME(crossplay);
    SAME(ryu_host);
    SAME(ryu_port);
    SAME(room_host);
    SAME(room_port);
    SAME(sync_small_monsters);
    SAME(ldn_autokick); SAME(clean_join570);
    SAME(lag_compensation);
    SAME(allow_live_join);
    SAME(ldn_direct);
    SAME(bonus_content);
    SAME(village_in_hub);
    SAME(quest_hold_send);
    SAME(mouse_sensitivity);
    SAME(touch_controls);
    SAME(touch_hud);
    SAME(network_backend); SAME(ldn_friend_status); SAME(ldn_room_host);
    if(strcmp(a.ldn_ryu_host,b.ldn_ryu_host))return false;
    SAME(native_ldn_port);
    if(strcmp(a.native_ldn_server,b.native_ldn_server)||strcmp(a.native_ldn_key,b.native_ldn_key)||strcmp(a.native_ldn_join,b.native_ldn_join))return false;
    SAME(touch_combo_simultaneous);
    if(memcmp(a.gesture556,b.gesture556,sizeof a.gesture556))return false;
    SAME(edge_width);
    SAME(edge_swipe);
    SAME(edge_button);
    SAME(left_edge_width);
    SAME(left_edge_swipe);
    SAME(left_edge_button);
    SAME(ranged_three565);
    SAME(normal_gyro); SAME(normal_gyro_x); SAME(normal_gyro_y); SAME(normal_gyro_gain); SAME(camera_tap_l);
    SAME(gyro_y614); SAME(volume614[0]); SAME(volume614[1]); SAME(gyro_reverse613); SAME(point611); SAME(gyro611); SAME(gyro_gain611); SAME(touch_auto_r);
    SAME(touch_button_camera);
    if (memcmp(a.simple_touch_enabled, b.simple_touch_enabled, sizeof a.simple_touch_enabled) ||
        memcmp(a.simple_touch_delay, b.simple_touch_delay, sizeof a.simple_touch_delay) ||
        memcmp(a.simple_touch_distance, b.simple_touch_distance, sizeof a.simple_touch_distance)) return false;
    SAME(touch_floating);
    SAME(touch_camera); SAME(scope_speed_x); SAME(scope_speed_y);
    SAME(touch_opacity);
    SAME(mouse_sensitivity_y);
    SAME(mouse_invert_y);
    SAME(mouse_smoothing);
    SAME(mouse_capture);
    SAME(aspect_ratio);
    SAME(fov);
    SAME(ui_anchor);
    SAME(fill_screen);
    SAME(background_input);
    SAME(combo_window);
    SAME(volume);
    SAME(mute_in_background);
    SAME(audio_output);
    SAME(aniso);
    SAME(second_display); SAME(swap_screens); SAME(bottom_window);
    SAME(bottom_background);
    SAME(share_deviant);
    SAME(backups_on);
    SAME(save_backups);
    SAME(ldn_friend_requests);
    SAME(ldn_friend_online_notices);
    SAME(ldn_friend_hub_notices);
    if (strcmp(a.audio_device,b.audio_device) || strcmp(a.bottom_panels,b.bottom_panels) || strcmp(a.bottom_wallpaper,b.bottom_wallpaper) || strcmp(a.backup_location,b.backup_location)) return false;
    SAME(voice_mode);
    SAME(mic_volume);
    SAME(voice_volume);
    SAME(noise_suppression);
    SAME(touch_vibration);
    SAME(phone_rumble); SAME(monster_roar_vibration);
    SAME(vibration_strength);
    SAME(touch_vibration_strength);
    SAME(monster_vibration_strength);
    SAME(weapon_vibration_strength);
    SAME(monster_attack_vibration);
    SAME(weapon_extra_vibration);
    SAME(vibration_to_gamepad);
    SAME(show_stats);
    SAME(stats_x);
    SAME(stats_y);
    SAME(pause_background);
    SAME(button_icons);
    SAME(prompt_icons);
    SAME(menu_theme);
    SAME(discord);
    SAME(discord_hunter);
    SAME(language);
    SAME(menu_scale);
    SAME(menu_confirm);
    SAME(confirm_exit);
    SAME(show_fps);
    SAME(menu_chord);
    SAME(show_battery);
    SAME(updates);
    SAME(hp.village);
    SAME(hp.quests);
#undef SAME
    if (a.lock_on != b.lock_on || a.persistent_lock_on != b.persistent_lock_on)
        return false;
    if (memcmp(a.touch_show, b.touch_show, sizeof a.touch_show) ||
        memcmp(a.touch_weapon_combo, b.touch_weapon_combo, sizeof a.touch_weapon_combo) ||
        memcmp(a.touch_weapon_combo_pad, b.touch_weapon_combo_pad, sizeof a.touch_weapon_combo_pad) ||
        memcmp(a.touch_combo_name, b.touch_combo_name, sizeof a.touch_combo_name))
        return false;
    if (memcmp(a.binds, b.binds, sizeof a.binds))
        return false;
    if (a.yuzu_enabled != b.yuzu_enabled || strcmp(a.yuzu_nick,b.yuzu_nick) ||
        strcmp(a.yuzu_lobby,b.yuzu_lobby) || strcmp(a.yuzu_host,b.yuzu_host) ||
        strcmp(a.yuzu_port,b.yuzu_port) || strcmp(a.yuzu_password,b.yuzu_password)) return false;
    if (memcmp(a.pad_binds, b.pad_binds, sizeof a.pad_binds))
        return false;
    if (strcmp(a.ldn_join, b.ldn_join) || strcmp(a.ldn_server, b.ldn_server) || strcmp(a.ldn_key, b.ldn_key) ||
        a.ldn_direct != b.ldn_direct ||
        strcmp(a.ryu_servers, b.ryu_servers) || strcmp(a.ryu_password, b.ryu_password) ||
        strcmp(a.room_server, b.room_server) ||
        strcmp(a.room_name, b.room_name) || strcmp(a.room_password, b.room_password) ||
        strcmp(a.chat_key, b.chat_key) || strcmp(a.save_dir, b.save_dir) || strcmp(a.save_location, b.save_location) || strcmp(a.game_dir, b.game_dir))
        return false;
    for (int n = 0; n < 4; ++n)
        if (a.hp.scale[n] != b.hp.scale[n])
            return false;
    for (int i = 0; i < a.hp.quests; ++i) {
        if (a.hp.quest[i].quest != b.hp.quest[i].quest)
            return false;
        for (int n = 0; n < 4; ++n)
            if (a.hp.quest[i].scale[n] != b.hp.quest[i].scale[n])
                return false;
    }
    return true;
}
bool actions_dirty() { return memcmp(&acts().draft, &acts().saved, sizeof(ActProfile)) != 0; }
bool dirty() { return changed592 || !equal(s.draft, s.saved) || mods_dirty() || cheats_dirty() || actions_dirty() || rm_ui_dirty(); }
bool pending_text() {
    bool editing = s.view == View::Keyboard;
    for (const auto &o : s.origins)
        editing |= o.view == View::Keyboard;
    return editing && s.keyboard.buffer != s.keyboard.original;
}
std::string quest_id(int index) { return "quest." + std::to_string(s.quest_keys[index]); }
void quest_keys() {
    for (int i = 0; i < s.draft.hp.quests; ++i)
        s.quest_keys[i] = s.next_quest_key++;
}
void focus(const std::string &id) {
    s.focus = id;
    s.focus_request = true;
}
void close_dropdown() {
    if (!s.dropdown.open)
        return;
    s.expanded598[1].clear();s.reveal598[1]=false;
    s.dropdown.open = false;
    focus(s.dropdown.row);
}
// The scroll of the rows: the phone's list, or the menu itself
float list_scroll() {
    auto *w = s.list ? ImGui::FindWindowByID(s.list) : ImGui::FindWindowByName("Settings##main");
    return w ? w->Scroll.y : 0;
}
void push(View view, const std::string &first) {
    s.hideHelp598();
    if (view == View::Gesture556) s.gestureBoardHelp = false;
    if (s.view == View::TouchIconEdit) touch_icons.active = false;
    s.dropdown.open = false;
    s.drag = {};
    s.origins.push_back({s.view, s.focus, list_scroll()});
    s.view = view;
    focus(first);
    s.error.clear();
    s.restore_scroll = true;
    s.scroll = 0;
    ImGui::ClearActiveID();
}
void revert566();
void pop() {
    s.hideHelp598();
    if (s.view == View::Gesture556) s.gestureBoardHelp = false;
    if(s.view==View::Keyboard)naming592=false;
    if(s.view==View::Keep566)revert566();
    if (s.view == View::TouchIconEdit) touch_icons.active = false;
    s.dropdown.open = false;
    s.drag = {};
    if (s.view == View::PadBind && s.capture_pad_action >= 0) {  // (leaving the page: restore the waiting slot, clear the state)
        s.draft.pad_binds[s.capture_pad_action][s.capture_pad_slot] = s.capture_pad_restore;
        end_pad_capture();
    }
    if (s.origins.empty()) {
        s.view = View::Main;
        s.focus.clear();
    } else {
        auto o = s.origins.back();
        s.origins.pop_back();
        s.view = o.view;
        focus(o.focus);
        s.scroll = o.scroll;
    }
    s.restore_scroll = true;
    s.error.clear();
    ImGui::ClearActiveID();
}

static void pickerOutsideBack() {
    if (s.view != View::GesturePicker667 || s.swallow || s.dropdown.open) return;
    if (!ImGui::IsMouseClicked(ImGuiMouseButton_Left)) return;
    const ImVec2 point = ImGui::GetMousePos();
    if (!ImGui::IsMousePosValid(&point) || ImGui::GetCurrentWindow()->Rect().Contains(point)) return;
    s.gestureHelpOpen = false;
    s.swallow = true;
    pop();
}

void first_page(int page) {
    s.hideHelp598();
    s.gestureBoardHelp = false;
    touch_icons.active = false;
    s.dropdown.open = false;
    s.drag = {};
    s.page = page;
    s.view = View::Main;
    s.origins.clear();
    s.focus.clear();
    s.focus_request = true;
    s.restore_scroll = true;
    s.scroll = 0;
    s.error.clear();
}
void discard() {
    rm_ui_discard();
    s.draft = s.saved;
    s.aspect_custom = false;
    acts().draft = acts().saved;
    groups592=saved592;changed592=false;
    mods.draft = mods.saved;
    cheat_tab.draft = cheat_tab.saved;
    quest_keys();
    s.error.clear();
    s.saved_notice = false;
}
static Uint64 swapUntil566;
static int previous566;
void revert566(){
    if(!swapUntil566)return;
    swapUntil566=0;
    g_config.swap_screens=s.saved.swap_screens=s.draft.swap_screens=previous566;
    config_second_display_request();
    char error[512];
    if(!config_save(&s.saved,error,sizeof error))s.error=error;
}
bool save();
void finish_editor_touch_buttons(bool *open);
void finish_editor_touch_functions(bool *open);
void finish_editor_touch_buttons(bool *open) {
    if (touch_buttons_from_editor) {
        s.error.clear();
        // Stage combinations before visibility consumes its one-shot draft.
        if (!touch_editor_config_stage(&s.draft)) {
            s.error = tr("Could not stage this layout's combined buttons.");
            return;
        }
        for (int i = 0; i < TB_COUNT; ++i) {
            if (!touch_editor_show_set(i, s.draft.touch_show[i])) {
                s.error = tr("Could not stage this layout's button visibility.");
                return;
            }
        }
        if (!touch_editor_show_commit()) {
            s.error = tr("Could not stage this layout's button visibility.");
            return;
        }

        touch_buttons_from_editor = false;
        // These values belong to the selected layout draft, not to the global
        // settings draft. Keep the parent settings page from saving one
        // weapon's visibility as the global default before the layout editor's
        // own Save button commits its staged layouts.
        // The layout editor owns this page's preview draft until its final
        // Save/Cancel. Keep the selected preset values in the parent draft so
        // that Save cannot replace them with the settings page's global copy.
        *open = false;
        return;
    }
    if (!save()) return;
    touch_buttons_from_editor = false;
    *open = false;
}
void finish_editor_touch_functions(bool *open) {
    if (touch_buttons_from_editor) {
        if (!touch_editor_config_stage(&s.draft)) {
            s.error = tr("Could not stage button behavior settings.");
            return;
        }
        // These controls are shared by all weapon layouts. Save only their
        // global values here and let the layout editor commit preset edits.
        Config global = config_editable();
        if (global.normal_gyro != s.draft.normal_gyro ||
            global.normal_gyro_x != s.draft.normal_gyro_x ||
            global.normal_gyro_y != s.draft.normal_gyro_y ||
            global.normal_gyro_gain != s.draft.normal_gyro_gain ||
            global.camera_tap_l != s.draft.camera_tap_l) {
            global.normal_gyro = s.draft.normal_gyro;
            global.normal_gyro_x = s.draft.normal_gyro_x;
            global.normal_gyro_y = s.draft.normal_gyro_y;
            global.normal_gyro_gain = s.draft.normal_gyro_gain;
            global.camera_tap_l = s.draft.camera_tap_l;
            char error[512];
            if (!config_save(&global, error, sizeof error)) {
                SDL_Log("[panel] save camera controls: %s\n", error);
                s.error = settings_text(s.draft.language, error);
                return;
            }
        }
        touch_buttons_from_editor = false;
        *open = false;
        return;
    }
    pop();
}
void ask_back(bool *open) {
    if (s.view == View::PadBind && s.capture_pad_action >= 0) {  // (first Back/Esc cancels the waiting slot and restores it; the next one leaves the page)
        s.draft.pad_binds[s.capture_pad_action][s.capture_pad_slot] = s.capture_pad_restore;
        end_pad_capture();
        return;
    }
    if (s.dropdown.open)
        close_dropdown();
    else if (s.view == View::TouchButtons && touch_buttons_from_editor) {
        finish_editor_touch_buttons(open);
        if (s.error.empty()) *open = false;
    } else if (s.view == View::TouchFunctions && touch_buttons_from_editor) {
        finish_editor_touch_functions(open);
    } else if (s.view != View::Main) {
        if (s.view == View::Move) {
            s.move_position = s.move_start;
            s.position_override = true;
        }
        if (s.view == View::CloseChanges) touch_edit_cancel();  // (B / Esc / the chord: the menu stays, no editor)
        pop();
    } else if (dirty())
        push(View::CloseChanges, "dialog.cancel");
    else
        *open = false;
}
// The phone's Close (X), from any view: asks first when something is unsaved, as Back does from the tabs
void ask_close(bool *open) {
    if(s.view==View::Pick592 || naming592){pop();return;}
    if(s.view==View::Keep566){pop();return;}
    s.dropdown.open = false;
    if (touch_buttons_from_editor && s.view == View::ComboEdit) {
        // Edits already live in s.draft; leave this child without global save/dialog.
        pop();
        return;
    }
    if (touch_buttons_from_editor &&
        (s.view == View::TouchIcons || s.view == View::TouchIconEdit)) {
        touch_icons.active = false;
        pop();
        return;
    }
    if (touch_buttons_from_editor && s.view == View::TouchButtons) {
        finish_editor_touch_buttons(open);
        if (s.error.empty()) *open = false;
        return;
    }
    if (s.view == View::Gesture556 && s.gestureBoardHelp) {
        s.gestureBoardHelp = false;
        focus("gesture-help");
        return;
    }
    if (s.view == View::RangedAim669 || s.view == View::GesturePicker667 || (touch_buttons_from_editor && s.view == View::Gesture556)) { pop(); return; }
    if (touch_buttons_from_editor && s.view == View::TouchFunctions) {
        finish_editor_touch_functions(open);
        return;
    }
    if (dirty() || pending_text())
        push(View::CloseChanges, "dialog.cancel");
    else
        *open = false;
}
void keyboard(const std::string &title, const std::string &initial, size_t cap,
              std::function<bool(const std::string &, std::string &)> commit) {
    s.keyboard = {title, initial, initial, initial.size(), cap, false, false, 0, std::move(commit)};
    push(View::Keyboard, "key.0");
}
void insert(const std::string &text) {
    if (s.keyboard.select_all) {
        s.keyboard.buffer.clear();
        s.keyboard.cursor = 0;
        s.keyboard.select_all = false;
    }
    if (s.keyboard.buffer.size() + text.size() > s.keyboard.capacity)
        return;
    s.keyboard.buffer.insert(s.keyboard.cursor, text);
    s.keyboard.cursor += text.size();
    s.error.clear();
}
void erase_previous() {
    if (s.keyboard.select_all) {
        s.keyboard.buffer.clear();
        s.keyboard.cursor = 0;
        s.keyboard.select_all = false;
        return;
    }
    if (!s.keyboard.cursor)
        return;
    size_t begin = s.keyboard.cursor - 1;
    while (begin && (static_cast<unsigned char>(s.keyboard.buffer[begin]) & 0xc0) == 0x80)
        --begin;
    s.keyboard.buffer.erase(begin, s.keyboard.cursor - begin);
    s.keyboard.cursor = begin;
    s.error.clear();
}
bool accept_keyboard() {
    if (!s.keyboard.commit(s.keyboard.buffer, s.error))
        return false;
    pop();
    if(accepted592){accepted592=false;push(View::Pick592,"pick.0");return true;}
    if (s.yuzu_enter_list) {  // nickname accepted: straight to the Yuzu room list, no editor middle page
        s.yuzu_enter_list = false;
        s.origins.clear();
        s.view = View::Yuzu;
        focus("yuzu.refresh");
        s.restore_scroll = true;
        s.scroll = 0;
    }
    return true;
}
// True-random source (not clock-seeded): arc4random on Android, rand_s on Windows, so two taps do not produce the
// same number the way a time-seeded rand() would.
static uint32_t panel_rand(void) {
#ifdef __ANDROID__
    return arc4random();
#else
    unsigned v = 0;
    rand_s(&v);
    return v;
#endif
}

// Random nickname for the keyboard's random button: a readable prefix + random separator + a 5-char [A-Z0-9] suffix
// (36^5 ≈ 60M combos) to keep collisions low, built from panel_rand(), then checked against the server rule.
static std::string random_nickname() {
    static const char *prefixes[] = {
        "wolf", "nova", "blaze", "iron", "storm", "frost", "ruby", "tiger", "hawk", "leaf",
        "moon", "star", "ash", "bear", "fox", "oak", "wave", "cloud", "falcon", "ember",
        "ridge", "pine", "cedar", "lotus", "comet", "viper", "dune", "bronze", "silver", "aspen"
    };
    static const char seps[] = {'-', '_', ' '};
    static const char suffix[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789";
    for (int tries = 0; tries < 8; ++tries) {
        uint32_t r = panel_rand();
        const char *pre = prefixes[r % (sizeof prefixes / sizeof prefixes[0])];
        char sep = seps[(r >> 8) % 3];
        std::string out = pre;
        out.push_back(sep);
        for (int i = 0; i < 5; ++i)
            out.push_back(suffix[panel_rand() % 36]);
        if (yuzu_nick_valid(out.c_str()))
            return out;
    }
    return "Player";
}

// Yuzu nickname editing lives entirely on the self-drawn keyboard (the standalone nickname page is gone).
// Valid accept writes the nickname and enters the room list; invalid accept stacks a rule Notice over the
// keyboard (OK pops back to the keyboard, which stays open) so the player can keep typing.
static bool commit_nick(const std::string &typed, std::string &error) {
    if (!yuzu_nick_valid(typed.c_str())) {
        push(View::Notice, "notice.ok");  // (push clears s.error, so write the rule message after it)
        error = tr("Nickname must be 4-20 chars: letters, digits, space, . _ -");
        return false;
    }
    SDL_strlcpy(s.draft.yuzu_nick, typed.c_str(), sizeof s.draft.yuzu_nick);
    SDL_strlcpy(s.saved.yuzu_nick, typed.c_str(), sizeof s.saved.yuzu_nick);
    config_set_session_nick(typed.c_str());  // mirror the in-memory snapshot; reopening the panel must not wipe it
    s.yuzu_session_nick = true;  // session-scoped memory flag only; survives until the process ends, not an app restart
    s.yuzu_enter_list = true;
    return true;
}
void open_nick_keyboard() {
    // Start blank on purpose: do not pre-fill the saved nickname, so the player types a fresh one and avoids
    // reusing a name that may already be taken on the room they join. A valid accept writes it into draft.
    s.keyboard = {tr("Nickname"), "", "",
                  0, sizeof s.draft.yuzu_nick - 1, false, false, 1, commit_nick};
    push(View::Keyboard, "key.0");
}
// The row's choices in a dropdown under it; selected: the one it has now (-1: none of them)
void choices(const Row &row, std::vector<std::string> names, int selected, std::function<void(int)> set) {
    s.expanded598[1].clear();s.reveal598[1]=false;
    int first = std::clamp(selected, 0, (int)names.size() - 1);
    s.dropdown = {true, false, false, row.id, std::move(names), selected, std::move(set), {}, row.title};
    focus("choice." + std::to_string(first));
}
// What the settings table (config.c g_settings) says of a setting: does it need a restart, a number's range. ini():
// the key a row is for (its restart mark and its help)
const char *ini(const char *key) { return key; }
bool cold(const char *key) { return key && config_restart_key(key); }
float lo(const char *key) { float a = 0, b = 0; config_range(key, &a, &b); return a; }
float hi(const char *key) { float a = 0, b = 0; config_range(key, &a, &b); return b; }
void keyed(Row &r, const char *key) {
    r.key = key ? key : "";
    r.cold = cold(key);
}
void add_bool(std::vector<Row> &rows, const char *id, const char *name, int *value, const char *key = nullptr) {
    Row r;
    r.id = id;
    r.title = tr(name);
    keyed(r, key);
    r.value = tr(*value ? "On" : "Off");
    r.toggle = *value ? 1 : 0;
    r.adjust = [value](int d) { *value = d > 0 ? 1 : 0; };
    r.activate = [value]() { *value = !*value; };
    rows.push_back(std::move(r));
}
void add_choice(std::vector<Row> &rows, const char *id, const char *name, int selected,
                const std::vector<std::string> &names, std::function<void(int)> set, const char *key = nullptr) {
    Row r;
    r.id = id;
    r.title = tr(name);
    r.value = names[std::clamp(selected, 0, (int)names.size() - 1)];
    keyed(r, key);
    r.adjust = [selected, names, set](int d) { set((selected + d + (int)names.size()) % (int)names.size()); };
    Row copy = r;
    r.menu = true;
    r.activate = [copy, names, selected, set]() { choices(copy, names, selected, set); };
    rows.push_back(std::move(r));
}
void add_number(std::vector<Row> &rows, const std::string &id, const std::string &name,
                std::function<double()> get, std::function<void(double)> set, double low, double high,
                double step, bool integral, const char *key = nullptr,
                std::function<bool(double, std::string &)> check = {}) {
    char text[64];
    if (integral)
        snprintf(text, sizeof text, "%d", static_cast<int>(get()));
    else
        snprintf(text, sizeof text, "%.2f", get());
    Row r;
    r.id = id;
    r.title = name;
    r.value = text;
    r.number = true;
    keyed(r, key);
    r.adjust = [get, set, low, high, step, check](int d) {
        double v = std::clamp(get() + d * step, low, high);
        std::string error;
        for (int attempts = 0; attempts <= HP_QUESTS_MAX; ++attempts) {
            if (!check || check(v, error)) {
                set(v);
                break;
            }
            double next = std::clamp(v + d * step, low, high);
            if (next == v)
                break;
            v = next;
        }
    };
    rows.push_back(std::move(r));
}
void number(std::vector<Row> &r, const char *id, const char *name, int *p, int low, int high, int step = 1,
            const char *key = nullptr) {
    add_number(
        r, id, tr(name), [p]() { return (double)*p; }, [p](double v) { *p = (int)v; }, low, high, step, true,
        key);
}
void number(std::vector<Row> &r, const std::string &id, const std::string &name, float *p, float low,
            float high, float step, const char *key = nullptr) {
    add_number(
        r, id, name, [p]() { return (double)*p; }, [p](double v) { *p = (float)v; }, low, high, step, false,
        key);
}
// A section's title between the rows (not selectable)
void header(std::vector<Row> &rows, const std::string &id, const std::string &title) {
    Row r;
    r.id = id;
    r.title = title;
    r.header = true;
    r.enabled = false;
    rows.push_back(std::move(r));
}
void action(std::vector<Row> &rows, const std::string &id, const std::string &name, std::function<void()> fn,
            bool enabled = true) {
    Row r;
    r.id = id;
    r.title = name;
    r.action = true;
    r.activate = std::move(fn);
    r.enabled = enabled;
    rows.push_back(std::move(r));
}
void refresh_touch_templates() {
    for (int i = 0; i < TOUCH_TEMPLATE_COUNT; i++) {
        char name[TOUCH_TEMPLATE_NAME_MAX];
        touch_templates.valid[i] = touch_template_info(i, name, sizeof name);
        touch_templates.names[i] = name;
    }
}
void select_touch_template(int slot) {
    touch_templates.selected = slot;
    touch_templates.name = touch_templates.valid[slot] ? touch_templates.names[slot] : fmt("Template %d", slot + 1);
    touch_templates.notice.clear();
    s.error.clear();
    push(View::TemplateDetail, "tp.save");
}
void open_touch_templates() {
    refresh_touch_templates();
    push(View::TouchTemplates, "tp." + std::to_string(touch_templates.selected));
}
void run_touch_template() {
    int slot = touch_templates.selected;
    bool saving = touch_templates.saving;
    touch_templates.notice.clear();
    if (!(saving ? touch_template_save(slot, touch_templates.name.c_str()) : touch_template_use(slot))) {
        s.error = tr(saving ? "Could not save this template. Check that the files folder is writable and try again."
                            : "Could not apply this template. Check its file and the files folder, then try again.");
        return;
    }
    if (!saving) s.saved = s.draft = config_editable();
    refresh_touch_templates();
    s.error.clear();
    touch_templates.notice = fmt(saving ? "Saved template %d/40: %s" : "Applied template %d/40: %s",
                                 slot + 1, touch_templates.names[slot].c_str());
}
void continue_touch_template() {
    refresh_touch_templates();
    if (touch_templates.saving && touch_templates.valid[touch_templates.selected])
        push(View::TemplateOverwrite, "dialog.cancel");
    else run_touch_template();
}
void request_touch_template(bool saving) {
    touch_templates.saving = saving;
    if (dirty() || pending_text()) push(View::TemplateChanges, "dialog.cancel");
    else continue_touch_template();
}
// A text setting (a char array of the draft, size bytes) typed on the on-screen keyboard; shown: its row's value
void text(std::vector<Row> &rows, const char *id, const char *name, char *field, size_t size, const std::string &shown,
          const char *key) {
    size_t at = (size_t)(field - (char *)&s.draft);
    Row r;
    r.id = id;
    r.title = tr(name);
    r.value = shown;
    keyed(r, key);
    r.activate = [name, at, size]() {
        keyboard(tr(name), (char *)&s.draft + at, size - 1, [at, size](const std::string &typed, std::string &error) {
            Config temp = s.draft;
            SDL_utf8strlcpy((char *)&temp + at, typed.c_str(), size);
            char why[512];
            if (!config_validate(&temp, why, sizeof why)) {
                error = settings_text(s.draft.language, why);
                return false;
            }
            s.draft = temp;
            return true;
        });
    };
    rows.push_back(std::move(r));
}
// The hub server and key being edited, checked on request (runtime/net/ldn.c); the value: the server's last known
// state, from the check or from the game's own searches and hubs
void hub_check(std::vector<Row> &rows) {
    int ms = -1, hubs = -1;
    std::string state;
    switch (ldn_hub_status((s.view==View::NetworkNative?s.draft.native_ldn_server:s.draft.ldn_server), (s.view==View::NetworkNative?s.draft.native_ldn_key:s.draft.ldn_key), &ms, &hubs)) {
    case HUB_CHECKING: state = tr("Checking..."); break;
    case HUB_OFF: state = tr("Off"); break;
    case HUB_ONLINE:
        state = hubs >= 0 ? fmt("Online, %d ms, %d hub(s)", ms, hubs) : ms >= 0 ? fmt("Online, %d ms", ms) : tr("Online");
        break;
    case HUB_NOT_FOUND: state = tr("Not found"); break;
    case HUB_UNREACHABLE: state = tr("Unreachable"); break;
    case HUB_LOST: state = tr("Connection lost"); break;
    case HUB_NO_ANSWER: state = tr("No answer"); break;
    case HUB_BUSY: state = tr("Busy"); break;
    case HUB_VERSION: state = tr("Other version"); break;
    case HUB_REFUSED: state = tr("Refused"); break;
    default: state = tr("Not checked"); break;
    }
    Row r;
    r.id = "server.check";
    r.title = tr("Check hub server");
    r.help = tr("Asks the hub server above whether it answers, with the matchmaking key above: how long it takes, and how many hubs it lists.");
    r.value = state;
    r.activate = []() { ldn_hub_check((s.view==View::NetworkNative?s.draft.native_ldn_server:s.draft.ldn_server), (s.view==View::NetworkNative?s.draft.native_ldn_key:s.draft.ldn_key)); };
    rows.push_back(std::move(r));
}
// The public-room browser: a read-only list of the hubs the hub server listed. Joining still happens from the
// game's Local Wireless hub list (the panel only refreshes the list and shows it).
void browse_rows(std::vector<Row> &rows) {
    Row rh;
    rh.id = "browse.refresh";
    rh.title = tr("Refresh");
    rh.action = true;
    rh.activate = []() { ldn_browse_refresh(s.draft.ldn_server, s.draft.ldn_key); };
    rows.push_back(std::move(rh));

    const char *state_txt = "Not checked";
    switch (ldn_browse_state()) {
    case HUB_CHECKING: state_txt = "Checking..."; break;
    case HUB_ONLINE: state_txt = "Online"; break;
    case HUB_NOT_FOUND: state_txt = "Not found"; break;
    case HUB_UNREACHABLE: state_txt = "Unreachable"; break;
    case HUB_NO_ANSWER: state_txt = "No answer"; break;
    case HUB_BUSY: state_txt = "Busy"; break;
    case HUB_VERSION: state_txt = "Other version"; break;
    case HUB_REFUSED: state_txt = "Refused"; break;
    case HUB_OFF: state_txt = "Off"; break;
    default: break;
    }
    Row rs;
    rs.id = "browse.state";
    rs.title = tr("Server status");
    rs.value = tr(state_txt);
    rows.push_back(std::move(rs));

    int n = ldn_browse_count();
    if (n <= 0) {
        Row re;
        re.id = "browse.empty";
        re.title = tr("No public rooms. Check the server, or go back and search in the game's Local Wireless.");
        rows.push_back(std::move(re));
        return;
    }
    for (int i = 0; i < n; i++) {
        LdnBrowseEntry e;
        if (!ldn_browse_entry(i, &e)) continue;
        Row r;
        r.id = "browse.room." + std::to_string(i);
        r.title = e.ssid[0] ? e.ssid : tr("Unnamed room");
        r.value = fmt("%d/%d", e.count, e.max);
        r.help = tr("Select this room, then join it from the game's Local Wireless hub list.");
        rows.push_back(std::move(r));
    }
}
// The yuzu/eden public-room browser: lobby list over HTTP, join straight into an ENet room (station only).
static const uint64_t MHGU_TITLE_ID = 0x0100770008DD8000ull;  // matches kernel.c TITLE_ID / MHGU_TITLE_ID in yuzu_room.c

static int lobby_group(const YuzuLobbyEntry &e) {
    if (e.game_id == MHGU_TITLE_ID) return 0;       // MHGU room: front row
    if (e.game_id == 0) return 1;                   // any-game room: middle row
    return 2;                                       // other game: back row
}

// Parse c.yuzu_host as host[:port], validate the nickname, and start a direct ENet join. On any rejection
// it leaves s.error set and does not connect. Returns whether yuzu_join was started.
static bool direct_join(Config &c) {
    char host[64] = {0};
    uint16_t port = 0;
    std::string raw = c.yuzu_host;  // single field host[:port]; the Android keyboard can type ':' itself
    const char fw_colon[] = "\xEF\xBC\x9A";  // U+FF1A full-width colon, normalize to half-width ':'
    size_t fpos;
    while ((fpos = raw.find(fw_colon)) != std::string::npos)
        raw.replace(fpos, 3, ":");
    size_t colon = raw.find(':');
    if (colon != std::string::npos) {
        raw.copy(host, colon, 0);
        port = (uint16_t)atoi(raw.c_str() + colon + 1);
    } else {
        strncpy(host, c.yuzu_host, sizeof host - 1);
    }
    host[sizeof host - 1] = '\0';
    if (!*host) { s.error = tr("Host[:port] to join without the lobby list."); return false; }
    if (!yuzu_nick_valid(c.yuzu_nick)) {
        s.error = tr("Nickname must be 4-20 chars: letters, digits, space, . _ -");
        return false;
    }
    return yuzu_join(host, port, c.yuzu_nick, "", "", true);
}

void yuzu_rows(std::vector<Row> &rows) {
    if(network_backend()!=0) {
        action(rows,"net.activate","启用房间大厅（保存并重启）",[](){s.draft.network_backend=0;push(View::Restart,"dialog.restart");});
        return;
    }

    Config &c = s.draft;

    Row rh;
    rh.id = "yuzu.refresh";
    rh.title = tr("Refresh");
    rh.action = true;
    rh.activate = []() { yuzu_lobby_refresh(s.draft.yuzu_lobby); };
    rows.push_back(std::move(rh));

    // Single inline row for host[:port] (the Android keyboard can type ':'; no separate port row). Tapping the
    // row always opens the system soft keyboard to edit inline (repeatable); the join-state switch mirrors the
    // yuzu state. Enter commits to the ini and joins; a cleared host on Enter leaves the current room. The
    // switch follows the state each frame: a failed/timeout connect drops back to IDLE/ERROR and turns off by
    // itself, so a dead link never leaves it stuck on. While joined, the RTT ms shows just left of the switch.
    int yst = yuzu_state();
    bool direct_on = (yst == YUZU_JOINING || yst == YUZU_JOINED);
    uint32_t rtt = yuzu_rtt_ms();
    Row rd;
    rd.id = "yuzu.direct";
    rd.title = tr("Direct IP");
    rd.value = *c.yuzu_host ? c.yuzu_host : tr("Tap to set");
    rd.key = ini("YuzuHost");
    rd.help = tr("Host[:port] to join without the lobby list.");
    rd.toggle = direct_on ? 1 : 0;
    if (yst == YUZU_JOINED) {  // joined: latency sits left of the switch; RTT not sampled yet shows a placeholder
        if (rtt > 0) {
            rd.ping = fmt("%u ms", rtt);
            rd.tint = rtt < 80 ? 1 : rtt < 150 ? 2 : 3;
        } else {
            rd.ping = "-- ms";
            rd.tint = 0;
        }
    }
    // Tap the row body / address: raise or close the inline keyboard. The switch slot is its own hit target
    // (toggle_action): joined/joining leaves, otherwise it starts the direct join from the draft host.
    rd.activate = []() {
        if (s.inline_field) s.inline_field = 0;
        else { s.inline_field = 1; s.inline_open_ns = SDL_GetTicksNS(); }
    };
    rd.toggle_action = [&c]() {
        int st = yuzu_state();
        if (st == YUZU_JOINING || st == YUZU_JOINED) { yuzu_leave(); return; }
        if (*c.yuzu_host) { direct_join(c); return; }
        s.inline_field = 1;  // no host yet: open the keyboard to type one
        s.inline_open_ns = SDL_GetTicksNS();
    };
    rows.push_back(std::move(rd));

    // Latency probe: TCP connect timing over every listed room, then sort measured rooms first, unreachable last.
    bool probe_running = false; int probe_done = 0, probe_total = 0;
    yuzu_probe_state(&probe_running, &probe_done, &probe_total);
    Row rp;
    rp.id = "yuzu.probe";
    rp.title = probe_running ? std::string(tr("Probing rooms")) + " " + fmt("%d/%d", probe_done, probe_total)
                             : tr("Probe latency sort");
    rp.action = true;
    rp.activate = []() { yuzu_probe_all(); };
    rows.push_back(std::move(rp));

    // Host our own room: register it on the web hub and open the ENet server so PC eden clients can join.
    int n = yuzu_lobby_count();
    if (n <= 0) {
        Row re;
        re.id = "yuzu.empty";
        const int state = yuzu_lobby_state();
        re.title = state == HUB_CHECKING ? tr("Checking...") :
                   state == HUB_UNREACHABLE ? tr("Unreachable") :
                   tr("No rooms. Check the lobby URL, or connect directly.");
        rows.push_back(std::move(re));
        return;
    }

    // Weighted mixed sort: MHGU rooms carry coefficient 1, any/other-game rooms coefficient 2; weight =
    // latency ms x coefficient. Timeout rooms use a fixed 300 x coefficient; unprobed rooms go last. Rooms are
    // interleaved by weight (no MHGU block then all-game block).
    struct Listed { YuzuLobbyEntry e; int group; };
    std::vector<Listed> listed;
    for (int i = 0; i < n; i++) {
        YuzuLobbyEntry e;
        if (!yuzu_lobby_entry(i, &e)) continue;
        listed.push_back({e, lobby_group(e)});
    }
    auto coeff = [](const Listed &x) { return x.group == 0 ? 1 : 2; };
    auto weight = [&](const Listed &x) -> long {
        if (x.e.ping_ms == -1) return 1000000L;          // not probed yet: bottom
        if (x.e.ping_ms == -2) return 300L * coeff(x);  // unreachable / timed out: fixed 300 x coefficient
        return (long)x.e.ping_ms * coeff(x);
    };
    auto ping_rank = [](const YuzuLobbyEntry &e) {
        if (e.ping_ms == -2) return 2;  // unreachable / timed out: bottom
        if (e.ping_ms == -1) return 1;  // not probed yet: middle
        return 0;                       // measured: top, sorted by ms
    };
    // Region band: CN(1) first, LATAM(2) next, other overseas(3), unknown(0) last (tie-break only).
    auto region_order = [](const YuzuLobbyEntry &e) {
        return e.region == 1 ? 0 : e.region == 2 ? 1 : e.region == 3 ? 2 : 3;
    };
    std::stable_sort(listed.begin(), listed.end(), [&](const Listed &a, const Listed &b) {
        long wa = weight(a), wb = weight(b);
        if (wa != wb) return wa < wb;
        if (region_order(a.e) != region_order(b.e)) return region_order(a.e) < region_order(b.e);
        int ra = ping_rank(a.e), rb = ping_rank(b.e);
        if (ra != rb) return ra < rb;
        if (ra == 0) return a.e.ping_ms < b.e.ping_ms;
        return false;
    });

    for (size_t k = 0; k < listed.size(); k++) {
        Row r;
        r.id = "yuzu.room." + std::to_string(k);
        const YuzuLobbyEntry &e = listed[k].e;
        const char *base = e.name[0] ? e.name : tr("Unnamed room");
        const char *tag = listed[k].group == 0 ? tr("MHGU tag")
                        : listed[k].group == 1 ? tr("Any game tag") : "";
        // Title, all left aligned: count/max [lock] room name 【tag】.
        std::string title = fmt("%d/%u", e.count, e.max_players);
        if (e.has_password) title += " " + std::string(tr("Locked prefix"));
        title += " ";
        title += base;
        if (tag[0]) title += std::string(" ") + tag;
        r.title = title;
        r.dot = true;
        r.dot_tint = e.region;  // region circle: 1 CN, 2 LATAM, 3 other overseas, 0 default
        // Value (left of the circle): measured latency; empty when not probed.
        if (e.ping_ms >= 0) {
            r.value = fmt("%d ms", e.ping_ms);
            r.tint = e.ping_ms < 80 ? 1 : e.ping_ms < 150 ? 2 : 3;
        } else if (e.ping_ms == -2) {
            r.value = tr("Timeout");
            r.tint = 3;
        } else {
            r.value = "";
        }
        // eden card order: owner/description second line, game name third line.
        const char *who = e.owner[0] ? e.owner : (e.description[0] ? e.description : "");
        std::string sub;
        if (who[0]) sub = who;
        if (e.game_name[0]) sub = sub.empty() ? e.game_name : sub + " · " + e.game_name;
        r.help = sub;
        r.activate = [e]() {
            if (!yuzu_nick_valid(s.draft.yuzu_nick)) {
                s.error = tr("Nickname must be 4-20 chars: letters, digits, space, . _ -");
                return;
            }
            if (e.has_password) {
                // Locked room: ask for the password here, only at join time.
                keyboard(tr("Room password"), "", 64, [e](const std::string &pw, std::string &) {
                    yuzu_join(e.address, e.port, s.draft.yuzu_nick, pw.c_str(), e.external_guid, false);
                    return true;
                });
            } else {
                yuzu_join(e.address, e.port, s.draft.yuzu_nick, "", e.external_guid, false);
            }
        };
        rows.push_back(std::move(r));
    }
}

// The joined room page: member count on top, one nickname per row, leave button at the bottom.
void room_rows(std::vector<Row> &rows) {
    static YuzuRoomInfo ri;
    yuzu_room_copy(&ri);  // locked snapshot: walk a private copy instead of the live shared table

    Row rc;
    rc.id = "room.members";
    rc.title = tr("Members");
    rc.value = fmt("%d/%u", ri.n_members, ri.member_slots);
    rows.push_back(std::move(rc));

    for (int i = 0; i < ri.n_members && i < 254; i++) {
        const YuzuMember &m = ri.members[i];
        const char *nm = m.nickname[0] ? m.nickname : (m.display_name[0] ? m.display_name : m.username);
        Row rm;
        rm.id = "room.member." + std::to_string(i);
        rm.title = nm[0] ? nm : tr("Player");
        rows.push_back(std::move(rm));
    }

    // Real ENet RTT to the host, once joined; green <80ms, yellow <150ms, red above.
    uint32_t rtt = yuzu_rtt_ms();
    Row rr;
    rr.id = "room.rtt";
    rr.title = tr("Latency");
    if (rtt > 0) {
        rr.value = fmt("%d ms", rtt);
        rr.tint = rtt < 80 ? 1 : rtt < 150 ? 2 : 3;
    } else {
        rr.value = tr("Not set");
    }
    rows.push_back(std::move(rr));

    Row rl;
    rl.id = "room.leave";
    rl.title = tr("Leave room");
    rl.action = true;
    rl.activate = []() { yuzu_leave(); pop(); };
    rows.push_back(std::move(rl));
}

// The keybinds' rows (config.h BIND_*): what each is called
const char *const bind_titles[BINDS] = {"Move forward", "Move back", "Move left", "Move right", "Walk", "A", "B", "X",
                                        "Y", "L", "R", "ZL", "ZR", "Plus", "Minus", "D-pad up", "D-pad down",
                                        "D-pad left", "D-pad right", "Left stick click", "Right stick click",
                                        "Item left", "Item right"};
// PadBind: action titles and SDL source-key names, same 0..16 order as config.h PAD_*
// PadBind stores the 0..16 action index (config.h PAD_*); the printed symbol depends on the connected pad family.
// 0 = Switch/NS, 1 = Xbox, 2 = PlayStation.
static int pad_family(void) {
    static int cached = -1;
    if (cached >= 0) return cached;
    int count = 0;
    SDL_JoystickID *ids = SDL_GetGamepads(&count);
    SDL_Gamepad *g = count && ids ? SDL_OpenGamepad(ids[0]) : NULL;
    SDL_GamepadType t = g ? SDL_GetGamepadType(g) : SDL_GAMEPAD_TYPE_UNKNOWN;
    int family = 0;
    switch (t) {
    case SDL_GAMEPAD_TYPE_XBOX360: case SDL_GAMEPAD_TYPE_XBOXONE: family = 1; break;
    case SDL_GAMEPAD_TYPE_PS3: case SDL_GAMEPAD_TYPE_PS4: case SDL_GAMEPAD_TYPE_PS5: family = 2; break;
    case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_PRO: case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_LEFT:
    case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_RIGHT: case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_PAIR: family = 0; break;
    default:
        if (g) {
            SDL_GamepadButtonLabel l = SDL_GetGamepadButtonLabel(g, SDL_GAMEPAD_BUTTON_SOUTH);
            if (l == SDL_GAMEPAD_BUTTON_LABEL_CROSS || l == SDL_GAMEPAD_BUTTON_LABEL_CIRCLE ||
                l == SDL_GAMEPAD_BUTTON_LABEL_SQUARE || l == SDL_GAMEPAD_BUTTON_LABEL_TRIANGLE) family = 2;
            else if (l == SDL_GAMEPAD_BUTTON_LABEL_A) family = 1;  // standard/Xbox: south = A
            else if (l == SDL_GAMEPAD_BUTTON_LABEL_B) family = 0;  // Switch: south = B
        }
        break;
    }
    SDL_Log("[pad-family] type=%d family=%d", (int)t, family);
    cached = family;
    return family;
}
static const char *const pad_names_ns[PAD_ACTIONS] = {
    "A", "B", "X", "Y", "-", "Home", "+", "L3", "R3", "L", "R",
    "\u2191", "\u2193", "\u2190", "\u2192", "ZL", "ZR"};
static const char *const pad_names_xbox[PAD_ACTIONS] = {
    "B", "A", "Y", "X", "Back", "Guide", "Start", "LS", "RS", "LB", "RB",
    "Up", "Down", "Left", "Right", "LT", "RT"};
static const char *const pad_names_ps[PAD_ACTIONS] = {
    "\u25CB", "\u00D7", "\u25B3", "\u25A1", "Share", "PS", "Options", "L3", "R3", "L1", "R1",
    "\u2191", "\u2193", "\u2190", "\u2192", "L2", "R2"};
static const char *pad_name_for(int idx) {
    if (idx < 0 || idx >= PAD_ACTIONS) return "";
    int f = pad_family();
    return f == 1 ? pad_names_xbox[idx] : f == 2 ? pad_names_ps[idx] : pad_names_ns[idx];
}
// What else a key (or KEY_MOUSE + a mouse button) does: one of the recomp's own keys (keymap.h), a keybind other than
// skip, or (for a keybind's) the chat key; nullptr: nothing
const char *key_use(int code, int skip) {
    if (const char *use = code < KEY_MOUSE ? key_reserved(code) : nullptr)
        return tr(use);
    for (int i = 0; i < BINDS; i++)
        for (int k = 0; k < BIND_KEYS; k++)
            if (i != skip && (s.draft.binds[i][k] == code || (config_mod_bound(i) && config_live_bind(i, k) == code)))
                return tr(bind_titles[i]);
    if (skip >= 0 && code == (int)SDL_GetScancodeFromName(s.draft.chat_key))
        return tr("Chat key");
    return nullptr;
}
// Choosing a key: for a keybind (BIND_*, add: its second key) or the chat key (-1)
void capture(int bind, bool add) {
    acts().capture = -1;
    s.capture_bind = bind;
    s.capture_add = add;
    s.capture_from_actions = s.view == View::Actions;
    captured_key = -1;
    push(View::KeyCapture, "capture.cancel");
}
// Choosing a PadBind slot: record the action/slot, clear that slot (an unrecorded slot is empty), wait for a button.
static const uint64_t PAD_CAPTURE_TIMEOUT_NS = 4ull * 1000 * 1000 * 1000;  // 4 s with no press: the slot stays empty
// Clear the in-progress pad capture state (the waiting slot leaves the gold "…" state).
static void end_pad_capture() {
    s.capture_pad_action = -1;
    s.capture_pad_slot = -1;
    s.capture_pad_restore = -1;
    captured_padbtn = -1;
    capture_pad.store(false);  // clear the atomic immediately: event/polled channels see no waiting slot until report() refreshes
}
// Tap a PadBind slot: wait for a controller button right there on the PadBind page (no separate capture window).
// Tapping the waiting slot again clears it; Esc / Back restores its previous value; 4 s with no press clears it.
void begin_pad_capture(int action, int slot) {
    if (s.capture_pad_action == action && s.capture_pad_slot == slot) {
        // same slot tapped again: clear this slot and leave the waiting state (each slot is cleared on its own)
        s.draft.pad_binds[action][slot] = -1;
        end_pad_capture();
        return;
    }
    // v117: a previous pending slot that received no key is cleared (-1); its old value is not kept.
    if (s.capture_pad_action >= 0)
        s.draft.pad_binds[s.capture_pad_action][s.capture_pad_slot] = -1;
    s.capture_pad_action = action;
    s.capture_pad_slot = slot;
    s.capture_pad_restore = s.draft.pad_binds[action][slot];  // (restored if cancelled; tapping again / timeout clear it)
    captured_padbtn = -1;
    s.capture_pad_ns = SDL_GetTicksNS();
    capture_pad.store(true);  // raise the atomic immediately so the very first press goes to capture, not menu nav
}
// The PadBind submenu: one row per action, three slots each (key name; empty: a dark diamond)
void pad_bind_rows(std::vector<Row> &r) {
    Config &c = s.draft;
    action(r, "pad.auto747", "手柄设备 · 自动", [] { s.draft.controller747[0] = 0; });
    if (!*c.controller747) r.back().value = "已选";
    int count = 0;
    SDL_JoystickID *ids = SDL_GetGamepads(&count);
    for (int i = 0; i < count; ++i) {
        char guid[33];
        SDL_GUIDToString(SDL_GetGamepadGUIDForID(ids[i]), guid, sizeof guid);
        const char *name = SDL_GetGamepadNameForID(ids[i]);
        action(r, "pad.device747." + std::to_string(i), name ? name : "手柄",
               [key = std::string(guid)] { SDL_strlcpy(s.draft.controller747, key.c_str(), sizeof s.draft.controller747); });
        if (!strcmp(c.controller747, guid)) r.back().value = "已选";
    }
    SDL_free(ids);
    number(r, "pad.left747", "左摇杆死区（%）", &c.stick_deadzone[0], 0, 40);
    number(r, "pad.right747", "右摇杆死区（%）", &c.stick_deadzone[1], 0, 40);
    add_bool(r, "pad.smooth747", "右摇杆镜头平滑", &c.stick_camera_smoothing, ini("StickCameraSmoothing"));
    header(r, "padbind.hint", tr("Tap a slot, then press a controller button within 4 seconds; no press clears the slot. Save writes it, \u00d7 discards."));
    for (int a = 0; a < PAD_ACTIONS; a++) {
        Row row;
        row.id = "pad." + std::to_string(a);
        row.title = pad_name_for(a);
        row.pad_action = a;
        for (int slot = 0; slot < PAD_SLOTS; slot++) {
            int k = s.draft.pad_binds[a][slot];
            row.pad_slot[slot] = k;  // (key name is drawn per-slot below; do not fill row.value, it would overdraw the cells)
        }
        int act = a;
        row.activate = [act]() { begin_pad_capture(act, 0); };  // controller Confirm: open the first slot
        r.push_back(std::move(row));
    }
    action(r, "padbind.reset", tr("Reset controller bindings"), []() {
        Config f = config_defaults();
        memcpy(s.draft.pad_binds, f.pad_binds, sizeof f.pad_binds);
    });
    action(r, "padbind.back", tr("Back"), []() { pop(); });
}
// The key that opens a line of chat; red when something else already uses it
void chat_key_row(std::vector<Row> &rows) {
    Row r;
    r.id = "chat.key";
    r.title = tr("Chat key");
    keyed(r, ini("ChatKey"));
    SDL_Scancode key = SDL_GetScancodeFromName(s.draft.chat_key);
    r.value = key != SDL_SCANCODE_UNKNOWN ? s.draft.chat_key : tr("None");
    if (const char *use = key != SDL_SCANCODE_UNKNOWN ? key_use((int)key, -1) : nullptr) {
        r.value += std::string(" (") + tr("in use:") + " " + use + ")";
        r.warn = true;
    }
    r.activate = []() { capture(-1, false); };
    rows.push_back(std::move(r));
}
// One keybind as a row (the Keybinds submenu's, and the Keys of the Game actions screen)
Row bind_row(int i, const std::string &id) {
        Row row;
        row.id = id;
        row.title = tr(bind_titles[i]);
        for (int k = 0; k < BIND_KEYS; k++) {
            int code = s.draft.binds[i][k];
            if (!code)
                continue;
            row.value += (row.value.empty() ? "" : ", ") + std::string(config_key_name(code));
            if (const char *use = key_use(code, i)) {
                row.value += std::string(" (") + tr("in use:") + " " + use + ")";
                row.warn = true;
            }
        }
        if (row.value.empty())
            row.value = tr("None");
        if (config_mod_bound(i)) { // (these are what work for now; the row's own count again once the mod gives it back)
            int live[BIND_KEYS];
            char now[128];
            for (int k = 0; k < BIND_KEYS; k++)
                live[k] = config_live_bind(i, k);
            config_format_keys(live, now, sizeof now);
            row.value += std::string(" (") + tr("set by a mod:") + " " + now + ")";
            row.warn = true;
        }
        Row copy = row;
        row.menu = true;
        row.activate = [copy, i]() {
            bool one = s.draft.binds[i][0] && !s.draft.binds[i][1];
            std::vector<std::string> names = {tr("Set key")};
            if (one)
                names.push_back(tr("Add a second key"));
            names.push_back(tr("None"));
            choices(copy, names, -1, [i, one](int v) {
                if (v == (one ? 2 : 1))
                    s.draft.binds[i][0] = s.draft.binds[i][1] = 0;
                else
                    capture(i, v == 1);
            });
        };
    return row;
}
// The Keybinds submenu: a row per keybind (its keys; red where one does something else too), the chat key
void keybind_rows(std::vector<Row> &r) {
    for (int i = 0; i < BINDS; i++) {
        if (i == BIND_MOVE_UP)
            header(r, "bind.movement", tr("Movement"));
        if (i == BIND_A)
            header(r, "bind.buttons", tr("Buttons"));
        if (i == BIND_ITEM_LEFT)
            header(r, "bind.items", tr("Item bar"));
        r.push_back(bind_row(i, "bind." + std::to_string(i)));
    }
    header(r, "bind.other", tr("Chat"));
    chat_key_row(r);
    action(r, "bind.reset", tr("Reset keybinds"), []() {
        Config f = config_defaults();
        memcpy(s.draft.binds, f.binds, sizeof f.binds);
        SDL_strlcpy(s.draft.chat_key, f.chat_key, sizeof s.draft.chat_key);
    });
    action(r, "bind.back", tr("Back"), []() { pop(); });
}
// ---- the Game actions submenu (runtime/actions.h)
// The binding the rows edit for an action: the chosen weapon class's own, or the one for every weapon
ActBinding &action_slot(int id) {
    ActionTab &a = acts();
    ActDevice &d = a.draft.dev[a.dev];
    return a.weapon > 0 ? d.weapon[a.weapon - 1][id] : d.base[id];
}
// (after an edit: a class counts as having bindings of its own while any of its actions is set)
void action_touch() {
    for (int d = 0; d < 2; d++)
        for (int w = 0; w < ACT_WEAPONS; w++) {
            bool any = false;
            for (int i = 0; i < ACT_COUNT; i++)
                any |= acts().draft.dev[d].weapon[w][i].set;
            acts().draft.dev[d].has_weapon[w] = any;
        }
}
std::string binding_text(const ActBinding &b) {
    if (!b.n)
        return tr("None");
    std::string text;
    for (int a = 0; a < b.n; a++) {
        if (a)
            text += " / ";
        for (int k = 0; k < b.alt[a].n; k++) {
            char one[64];
            act_input_label(b.alt[a].code[k], one, sizeof one);
            text += (k ? " + " : "") + std::string(tr(one));
        }
    }
    return text;
}
bool bindings_share(const ActBinding &x, const ActBinding &y) {
    for (int a = 0; a < x.n; a++)
        for (int e = 0; e < y.n; e++)
            if (x.alt[a].n == 1 && y.alt[e].n == 1 && x.alt[a].code[0] == y.alt[e].code[0])
                return true;
    return false;
}
// Choosing an input for an action (add: one more way to press it, else its only one)
void action_capture(int id, bool add) {
    acts().capture = id;
    acts().capture_row = -1;
    acts().capture_add = add;
    acts().capture_start = SDL_GetTicks();
    captured_key = -1;
    push(View::KeyCapture, "capture.cancel");
}
int panel_sources(void *, int btn, int dev, int *out, int max);
const char *scheme_name(int dev);
void row_chosen(int row, int code, uint64_t changed);
bool bind_take(int key);
// Takes an input for the action or merged row being set (acts().capture, capture_row, capture_add). false: refused
// (s.error says why when it is worth saying)
bool action_take(int code) {
    ActionTab &a = acts();
    if (code <= 0 || act_input_device(code) != a.dev)
        return false;
    if (code >= BV_STICK_L_UP && code <= BV_STICK_R_RIGHT) {
        s.error = tr("The sticks' directions can't be bound yet: the game reads each stick as a whole.");
        return false;
    }
    const char *reserved = code < SDL_SCANCODE_COUNT ? key_reserved(code) : nullptr;
    if (reserved) {
        s.error = fmt("That key is the recomp's own (%s).", tr(reserved));
        return false;
    }
    ActBinding row_binding, &b = a.capture_row >= 0 ? row_binding : action_slot(a.capture);
    if (a.capture_row >= 0) {
        ActRowState st = act_row_state(&a.draft, a.dev, a.capture_row, &row_binding);
        if (!a.capture_add || st != ACT_ROW_BOUND)
            memset(&row_binding, 0, sizeof row_binding);
        row_binding.set = true;
    } else if (!a.capture_add || !b.set || !b.n) {
        memset(&b, 0, sizeof b);
        b.set = true;
    }
    bool have = false;
    for (int i = 0; i < b.n; i++)
        have |= b.alt[i].n == 1 && b.alt[i].code[0] == code;
    if (!have && b.n < ACT_ALTS) {
        b.alt[b.n].n = 1;
        b.alt[b.n].code[0] = code;
        b.n++;
    }
    if (!a.draft.enable) {  // (a binding chosen with the layer off would do nothing: the player means it on)
        a.draft.enable = true;
        s.error = tr("Rebind game actions was off: turned on, so this binding is used.");
    }
    if (a.capture_row >= 0) {  // Simple: the row's actions, then the other rows lose the input
        int row = a.capture_row;
        act_row_set(&a.draft, a.dev, row, &row_binding);
        uint64_t took = act_row_claim(&a.draft, a.dev, row, code, panel_sources, nullptr, input_view_dash_zr());
        row_chosen(row, code, took);
        return true;
    }
    action_touch();
    return true;
}
void action_capture_rows(std::vector<Row> &r) {
    ActionTab &a = acts();
    int code = captured_key.exchange(-1);
    bool pad = a.dev == 0;
    bool done = false;
    if (code == SDL_SCANCODE_ESCAPE || (pad && SDL_GetTicks() - a.capture_start > 8000))
        done = true;
    else if (code > 0 && action_take(code))
        done = true;
    if (done) {
        std::string note = s.error;  // (what the choice did to the other rows: pop() clears it)
        a.capture = -1;
        a.capture_row = -1;
        pop();
        if (code != SDL_SCANCODE_ESCAPE)
            s.error = note;
        return;
    }
    action(r, "capture.cancel", tr("Cancel"), []() {
        acts().capture = -1;
        acts().capture_row = -1;
        pop();
    });
}
int panel_sources(void *, int btn, int dev, int *out, int max) { return host_input_sw_sources(btn, dev, out, max); }
const char *scheme_name(int dev) { return tr(dev == 0 ? "Controller" : "Keyboard"); }
// What an action says of itself beyond its name (state-scoped actions: runtime/actions.c scopes[])
const char *action_note(int id) {
    switch (id) {
    case ACT_CROUCH:
        return "B while the hunter stands still. Give it an input of its own and it is told apart from the roll: with the weapon away it works only standing still and Dodge only while moving. It cannot share an input with Interact.";
    case ACT_DODGE:
        return "With Crouch bound, or Dodge and Interact on one input, Dodge works only while moving when the weapon is away (the roll); weapon B-actions with the weapon out are as before.";
    case ACT_INTERACT:
        return "May share an input with Dodge: standing still it only interacts, moving it rolls. Never share it with Crouch.";
    case ACT_ITEMBAR_RIGHT:
    case ACT_ITEMBAR_LEFT:
        return "While L is held and the item bar is open, A (next) and Y (previous) scroll the bar and do nothing else: only these two count then, whatever the other actions are bound to.";
    default:
        return nullptr;
    }
}
// Two actions of one context on one input by design (not a conflict): Interact with Dodge, Crouch with Dodge (the game's
// own B), AttackA with Interact; the item bar's two actions are a state of their own
bool shares_by_design(int a, int b, bool sheathed_attack) {
    auto pair = [&](int x, int y) { return (a == x && b == y) || (a == y && b == x); };
    if (pair(ACT_INTERACT, ACT_DODGE) || pair(ACT_CROUCH, ACT_DODGE) || (!sheathed_attack && pair(ACT_ATTACK_A, ACT_INTERACT)))
        return true;
    bool bar_a = a == ACT_ITEMBAR_RIGHT || a == ACT_ITEMBAR_LEFT, bar_b = b == ACT_ITEMBAR_RIGHT || b == ACT_ITEMBAR_LEFT;
    return (bar_a || bar_b) && !(bar_a && bar_b);
}
// What a merged row shows (Simple layout)
std::string row_value(int row, bool &warn) {
    ActionTab &a = acts();
    ActBinding shown;
    switch (act_row_state(&a.draft, a.dev, row, &shown)) {
    case ACT_ROW_DEFAULT: {
        std::string text = tr("Default");
        if (const ActBinding *own = act_default_binding(act_row(row)->head, a.dev))  // (a default of the device's own)
            return text + " (" + binding_text(*own) + ")";
        for (int k = 0; k < 3 && act_row(row)->members[k] >= 0; k++)
            if (const ActBinding *own = act_default_binding(act_row(row)->members[k], a.dev))
                text += std::string(" (") + tr("in town:") + " " + binding_text(*own) + ")";
        return text;
    }
    case ACT_ROW_UNSET: warn = true; return tr("Not set: choose a button");
    case ACT_ROW_CUSTOM: warn = true; return tr("Custom (differs by context: see Advanced)");
    default: break;
    }
    std::string text = binding_text(shown);
    for (int o = 0; o < act_row_count(); o++)
        if (o != row && act_rows_clash(&a.draft, a.dev, row, o)) {
            text += std::string(" (") + tr("also:") + " " + tr(act_row(o)->label) + ")";
            warn = true;
            break;
        }
    return text;
}
// Choosing an input for a merged row
void row_capture(int row, bool add) {
    action_capture(act_row(row)->head, add);
    acts().capture_row = row;
}
// What choosing an input did to the other rows: said once, in red, under the title
void row_chosen(int row, int code, uint64_t changed) {
    (void)row, (void)code;
    if (!changed)
        return;
    std::string names;
    for (int i = 0; i < act_row_count(); i++)
        if (changed >> i & 1)
            names += (names.empty() ? "" : ", ") + std::string(tr(act_row(i)->label));
    s.error = fmt("Taken from: %s. Choose a new button for it.", names.c_str());
}
// What the list and the drawing show: a context at a time (Simple merges the hunt and the town), and the keys that are not
// actions (movement, the item bar, chat) with the keyboard
enum { TAB_HUNT, TAB_TOWN, TAB_MENUS, TAB_KEYS };
struct TabDef {
    int kind;
    const char *label;
};
std::vector<TabDef> tab_defs() {
    std::vector<TabDef> t;
    if (acts().layout == ACT_LAYOUT_SIMPLE) {
        t.push_back({TAB_HUNT, "Hunt and town"});
        t.push_back({TAB_MENUS, "Menus"});
    } else {
        t.push_back({TAB_HUNT, "Hunt"});
        t.push_back({TAB_TOWN, "Town and Hub"});
        t.push_back({TAB_MENUS, "Menus"});
    }
    if (acts().dev == 1)
        t.push_back({TAB_KEYS, "Keys"});
    return t;
}
int tab_kind() {
    std::vector<TabDef> t = tab_defs();
    acts().tab = std::clamp(acts().tab, 0, (int)t.size() - 1);
    return t[acts().tab].kind;
}
int tab_view(int kind) { return kind == TAB_TOWN ? ACT_VIEW_TOWN : kind == TAB_MENUS ? ACT_VIEW_MB2 : ACT_VIEW_MB1; }
void tab_step(int d) {
    int n = (int)tab_defs().size();
    acts().tab = (acts().tab + d + n) % n;
    focus("act.tab");
}
// The keys of the Keys tab: the movement, the item bar and the chat key; Advanced also the keys of the Switch buttons
bool key_in_simple(int i) { return i <= BIND_WALK || i == BIND_ITEM_LEFT || i == BIND_ITEM_RIGHT; }
void key_rows(std::vector<Row> &r) {
    bool simple = acts().layout == ACT_LAYOUT_SIMPLE;
    header(r, "key.h.move", tr("Movement"));
    for (int i = BIND_MOVE_UP; i <= BIND_WALK; i++)
        r.push_back(bind_row(i, "key." + std::to_string(i)));
    r.back().help = tr("Walk slows the left stick's movement while it is held. The keys move the stick, so the game's own Control Type options apply.");
    header(r, "key.h.items", tr("Item bar"));
    for (int i = BIND_ITEM_LEFT; i <= BIND_ITEM_RIGHT; i++)
        r.push_back(bind_row(i, "key." + std::to_string(i)));
    header(r, "key.h.chat", tr("Chat"));
    chat_key_row(r);
    if (!simple) {
        header(r, "key.h.buttons", tr("Buttons"));
        for (int i = BIND_A; i <= BIND_RSTICK; i++)
            r.push_back(bind_row(i, "key." + std::to_string(i)));
        r.back().help = tr("What a key presses on the Switch controller. An action left on Default reads these; an action with a key of its own does not.");
    }
}
void simple_rows(std::vector<Row> &r) {
    ActionTab &a = acts();
    ActProfile &p = a.draft;
    uint64_t unset = 0;
    int n = act_rows_unset(&p, a.dev, &unset);
    if (n) {
        Row row;
        row.id = "act.unset";
        row.title = tr("Actions not set");
        row.value = std::to_string(n);
        row.warn = true;
        row.enabled = false;
        row.help = tr("Actions you have to give a button: something took theirs, or you set them to None.");
        r.push_back(std::move(row));
    }
    int last_group = -1;
    for (int i = 0; i < act_row_count(); i++) {
        const ActRow *ar = act_row(i);
        if (ar->group != (tab_kind() == TAB_MENUS ? 1 : 0))
            continue;
        if (ar->group != last_group) {
            header(r, "act.g" + std::to_string(ar->group), tr(act_row_group_name(ar->group)));
            last_group = ar->group;
        }
        Row row;
        row.id = "act.row." + std::string(ar->name);
        row.title = tr(ar->label);
        row.value = row_value(i, row.warn);
        row.help = tr("Merged with the same button of the town and the menus where it has one. Giving it a button another action of the same kind uses takes that button from it.");
        if (const char *note = action_note(ar->head))
            row.help += std::string(" ") + tr(note);
        Row copy = row;
        row.menu = true;
        row.activate = [copy, i]() {
            ActBinding shown;
            ActRowState st = act_row_state(&acts().draft, acts().dev, i, &shown);
            bool more = st == ACT_ROW_BOUND && shown.n < ACT_ALTS;
            std::vector<std::string> names = {tr("Set")};
            if (more)
                names.push_back(tr("Add another"));
            names.push_back(tr("Not set"));
            names.push_back(tr("Default"));
            choices(copy, names, -1, [i, more](int v) {
                if (v == 0 || (more && v == 1))
                    return row_capture(i, v == 1);
                ActBinding none;
                memset(&none, 0, sizeof none);
                act_row_set(&acts().draft, acts().dev, i, v == (more ? 2 : 1) ? &none : nullptr);
            });
        };
        r.push_back(std::move(row));
    }
    header(r, "act.note", tr("Every action on its own, and bindings for one weapon, are in the Advanced layout."));
}
void advanced_rows(std::vector<Row> &r) {
    ActionTab &a = acts();
    ActProfile &p = a.draft;
    int kind = tab_kind();
    if (kind == TAB_HUNT) {
        static const char *const WEAPON_LABELS[ACT_WEAPONS] = {
            "Great Sword", "Sword & Shield", "Hammer", "Lance", "Heavy Bowgun", "Light Bowgun", "Long Sword",
            "Switch Axe", "Gunlance", "Bow", "Dual Blades", "Hunting Horn", "Insect Glaive", "Charge Blade", "Prowler"};
        std::vector<std::string> weapons = {tr("All weapons")};
        for (int w = 0; w < ACT_WEAPONS; w++)
            weapons.push_back(tr(WEAPON_LABELS[w]));
        add_choice(r, "act.weapon", "For", a.weapon, weapons, [](int v) { acts().weapon = v; });
        r.back().help = tr("All weapons, or one weapon class: a binding set for a class is used instead of the general one while a hunter holds that weapon.");
    }
    int var = kind == TAB_HUNT ? a.weapon : 0;
    static const int views[] = {ACT_VIEW_MB1, ACT_VIEW_TOWN, ACT_VIEW_MB2};
    static const char *const titles[] = {"Hunt", "Town and Hub", "Menus"};
    for (int vi = 0; vi < 3; vi++) {
        if (views[vi] != tab_view(kind))
            continue;  // (one context at a time)
        header(r, "act.h" + std::to_string(vi), tr(titles[vi]));
        int ids[ACT_COUNT], n = act_order(views[vi], ids, ACT_COUNT);
        for (int k = 0; k < n; k++) {
            int id = ids[k], from = id;
            Row row;
            row.id = "act." + std::string(act_name(id));
            row.title = tr(act_label(id));
            const ActBinding *b = act_effective(&p, a.dev, id, var, &from);
            const ActBinding &own = action_slot(id);
            if (!b) {
                row.value = tr("Default");
                if (const ActBinding *own = act_default_binding(id, a.dev))
                    row.value += " (" + binding_text(*own) + ")";
            } else {
                row.value = binding_text(*b);
                if (from != id)
                    row.value += std::string(" (") + tr("same as") + " " + tr(act_label(from)) + ")";
                else if (var > 0 && !own.set)
                    row.value += std::string(" (") + tr("all weapons") + ")";
                for (int m = 0; m < n; m++) {  // another action of this context on the same input
                    int other = ids[m], ofrom = other;
                    const ActBinding *ob = other != id ? act_effective(&p, a.dev, other, var, &ofrom) : nullptr;
                    if (!ob || ofrom == from || !bindings_share(*b, *ob))
                        continue;
                    if (shares_by_design(id, other, p.sheathed_attack))
                        continue;
                    row.value += std::string(" (") + tr("also:") + " " + tr(act_label(other)) + ")";
                    row.warn = true;
                    break;
                }
            }
            row.help = fmt("Ini name: %s. Default: the button it has without rebinding. An action with no binding of its own can follow another one (shown as \"same as\").", act_name(id));
            if (const char *note = action_note(id))
                row.help += std::string(" ") + tr(note);
            Row copy = row;
            row.menu = true;
            row.activate = [copy, id]() {
                const ActBinding &own = action_slot(id);
                bool more = own.set && own.n > 0 && own.n < ACT_ALTS;
                std::vector<std::string> names = {tr("Set")};
                if (more)
                    names.push_back(tr("Add another"));
                names.push_back(tr("None"));
                names.push_back(tr("Default"));
                choices(copy, names, -1, [id, more](int v) {
                    int base = more ? 2 : 1;
                    ActBinding &b = action_slot(id);
                    if (v == 0 || (more && v == 1))
                        action_capture(id, v == 1);
                    else {
                        memset(&b, 0, sizeof b);
                        b.set = v == base;  // None: bound to nothing on purpose; Default: no binding of its own
                        action_touch();
                    }
                });
            };
            r.push_back(std::move(row));
        }
    }
}
void action_rows(std::vector<Row> &r) {
    ActionTab &a = acts();
    ActProfile &p = a.draft;
    bool simple = a.layout == ACT_LAYOUT_SIMPLE;
    auto toggle = [&r](const char *id, const char *name, bool *value, const char *help) {
        Row row;
        row.id = id;
        row.title = tr(name);
        row.value = tr(*value ? "On" : "Off");
        row.help = tr(help);
        row.adjust = [value](int d) { *value = d > 0; };
        row.activate = [value]() { *value = !*value; };
        r.push_back(std::move(row));
    };
    toggle("act.enable", "Rebind game actions", &p.enable,
           "On: the game reads the bindings below instead of the controller's buttons and the keybinds. An action left on Default keeps the button it has now. Off: nothing of the game is changed.");
    toggle("act.menus", "Also in the game's menus", &p.menus,
           "On: the Menus actions below apply (confirm, cancel, moving, tabs). Off: the game's menus read the controller and the keybinds as before.");
    add_choice(r, "act.layout", "Layout", simple ? 0 : 1, {tr("Simple"), tr("Advanced")},
               [](int v) {
                   acts().draft.layout = acts().layout = v == 0 ? ACT_LAYOUT_SIMPLE : ACT_LAYOUT_ADVANCED;
                   if (v == 0)
                       acts().weapon = 0;
               });
    r.back().help = tr("Simple: one button for what goes together (Confirm also talks in town, Cancel also backs out there), the same bindings underneath. Advanced: every action on its own, and per weapon.");
    a.dev = 1;  // Controllers use the preserved three-slot PadBind screen.
    int kind = tab_kind();
    {
        std::vector<std::string> names;
        for (const TabDef &d : tab_defs())
            names.push_back(tr(d.label));
        add_choice(r, "act.tab", "Show", a.tab, names, [](int v) { acts().tab = v; });
        r.back().help = tr("What the list and the drawing show: one part of the game at a time. L1 / R1 on a controller go through them. Keys: the keys that are not actions (movement, the item bar, chat).");
    }
    if (kind == TAB_KEYS)
        key_rows(r);
    else if (!simple) {
        if (kind == TAB_HUNT) {
            toggle("act.sheathed", "Attack A also interacts", &p.sheathed_attack,
                   "Only matters once Interact has a binding of its own. Off: with the weapon away only Interact presses the game's A (gather, carve, talk), with it out only Attack A does. On: Attack A presses it in both cases.");
            toggle("act.split", "Split Dash from weapon R-action", &p.split,
                   "On: Dash and the weapon's R-action (guard, charge, aim) are two actions you can put on two buttons. Binding Weapon R-action turns it on by itself. Off: they are one button, as in the game.");
        }
        advanced_rows(r);
    } else
        simple_rows(r);
    if (a.dev == 0 && kind == TAB_MENUS) {
        header(r, "act.h.menu", tr("Settings menu"));
        add_bool(r, "menu.chord", "Plus + Minus opens this menu", &s.draft.menu_chord, ini("MenuChord"));
        r.back().help = tr("Pressing Plus and Minus together (Start + Back on a controller) opens this menu. F1 does on a keyboard.");
    }
    action(r, "act.reset", tr("Reset game actions"), []() {
        ActProfile &p = acts().draft;
        memset(p.dev, 0, sizeof p.dev);
        p.layout = ACT_LAYOUT_AUTO;  // (the default layout too: Advanced)
        acts().layout = act_layout(&p);
    });
    r.back().help = tr("Every action of both devices and all weapons back to Default, and the Advanced layout.");
    action(r, "act.back", tr("Back"), []() { pop(); });
}
// ---- the drawing of the controller, or of the keyboard and the mouse, beside the list (runtime/binding_view.h)
// What the focused row (or the one being set) reads is lit on it with an arrow to its label; the row under the pointer is
// ringed; every input down right now glows; an input clicked on it goes to the row being set.
const int BV_KEY_CHAT = 999;  // (the chat key's id among the keys of the Keys tab)
bool g_bv_pointing;           // the pointer is on the drawing: a click there is the drawing's, not a button chosen
std::string g_bv_help;        // the help of the row focused or pointed at, under the drawing
std::string short_label(const std::string &full) {
    std::string t = full;
    size_t cut = t.find_first_of(",:");
    if (cut != std::string::npos)
        t.resize(cut);
    size_t par = t.rfind(" (");
    if (par != std::string::npos && !t.empty() && t.back() == ')')
        t.resize(par);
    while (!t.empty() && t.back() == ' ')
        t.pop_back();
    return t;
}
// The physical inputs of a device a binding reads (a sw: token is what Tier 0 gives that Switch button), and those an
// action reads while it has no binding (Tier 0's)
void binding_inputs(const ActBinding &b, int dev, std::vector<int> &out) {
    bool zr = input_view_dash_zr();
    for (int a = 0; a < b.n; a++)
        for (int k = 0; k < b.alt[a].n; k++) {
            int c = b.alt[a].code[k];
            if (c >= ACT_SW && c < ACT_SW + 0x60) {
                int d = (c - ACT_SW) / 0x20, btn = (c - ACT_SW) % 0x20;
                if (btn == ACT_KCR)
                    btn = zr ? 9 : 7;
                else if (btn == ACT_KCZR)
                    btn = zr ? 7 : 9;
                int buf[16];
                if (d == 2 || d == dev) {
                    int n = host_input_sw_sources(btn, dev, buf, 16);
                    out.insert(out.end(), buf, buf + n);
                }
            } else if (act_input_device(c) == dev)
                out.push_back(c);
        }
}
void default_inputs(int id, int dev, std::vector<int> &out) {
    if (const ActBinding *own = act_default_binding(id, dev))  // (a default of the device's own: keyboard and mouse in town)
        return binding_inputs(*own, dev, out);
    int btn = act_default_button(id, input_view_dash_zr());
    if (btn < 0)
        return;
    int buf[16];
    int n = host_input_sw_sources(btn, dev, buf, 16);
    out.insert(out.end(), buf, buf + n);
}
// What a row of the list is: an action (Advanced), a merged row (Simple), a keybind or the chat key (Keys)
struct FocusTarget {
    int kind;  // 0 none, 1 action, 2 merged row, 3 keybind, 4 chat key
    int key;
};
FocusTarget focus_target(const std::string &id) {
    if (id.rfind("act.row.", 0) == 0) {
        for (int i = 0; i < act_row_count(); i++)
            if (id.compare(8, std::string::npos, act_row(i)->name) == 0)
                return {2, i};
    } else if (id.rfind("act.", 0) == 0) {
        int a = act_find(id.c_str() + 4);
        if (a >= 0)
            return {1, a};
    } else if (id.rfind("key.", 0) == 0 && id.size() > 4 && id[4] >= '0' && id[4] <= '9')
        return {3, atoi(id.c_str() + 4)};
    else if (id == "chat.key")
        return {4, BV_KEY_CHAT};
    return {0, -1};
}
int key_of(const std::string &id, int kind) {
    FocusTarget t = focus_target(id);
    if (kind == TAB_KEYS)
        return t.kind == 3 || t.kind == 4 ? t.key : -1;
    if (acts().layout == ACT_LAYOUT_SIMPLE)
        return t.kind == 2 ? t.key : -1;
    return t.kind == 1 ? t.key : -1;
}
int selected_key(int kind) {
    ActionTab &a = acts();
    if (s.view == View::KeyCapture) {
        if (a.capture >= 0)
            return a.capture_row >= 0 ? a.capture_row : a.capture;
        return s.capture_bind >= 0 ? s.capture_bind : BV_KEY_CHAT;
    }
    return key_of(s.focus, kind);
}
std::string key_label(int key, int kind) {
    if (key < 0)
        return "";
    if (kind == TAB_KEYS)
        return key == BV_KEY_CHAT ? tr("Chat key") : tr(bind_titles[key]);
    if (acts().layout == ACT_LAYOUT_SIMPLE)
        return short_label(tr(act_row(key)->label));
    return short_label(tr(act_label(key)));
}
struct BvEntry {
    int key;
    std::string label;
    int from;
};
struct BvStore {
    std::deque<std::string> text;
    std::vector<BVAction> acts;
    std::vector<BVInput> ins;
    std::map<int, std::vector<int>> inputs_of;  // a row's key -> the inputs it reads
};
// The inputs of the shown part and what is on each, from the draft (so the drawing follows an edit at once)
void bv_collect(BvStore &st, int kind, int sel_key) {
    ActionTab &a = acts();
    const ActProfile &p = a.draft;
    int dev = a.dev;
    bool simple = a.layout == ACT_LAYOUT_SIMPLE;
    std::map<int, std::vector<BvEntry>> by_code;
    auto add = [&](int code, int key, const std::string &label, int from) {
        std::vector<BvEntry> &v = by_code[code];
        for (const BvEntry &e : v)
            if (e.key == key)
                return;
        v.push_back({key, label, from});
        st.inputs_of[key].push_back(code);
    };
    if (kind == TAB_KEYS) {
        for (int i = 0; i < BINDS; i++) {
            if (simple && !key_in_simple(i))
                continue;
            for (int k = 0; k < BIND_KEYS; k++)
                if (s.draft.binds[i][k])
                    add(s.draft.binds[i][k], i, tr(bind_titles[i]), i);
        }
        SDL_Scancode chat = SDL_GetScancodeFromName(s.draft.chat_key);
        if (chat != SDL_SCANCODE_UNKNOWN)
            add((int)chat, BV_KEY_CHAT, tr("Chat key"), BV_KEY_CHAT);
    } else {
        struct Item {
            int key, from;
            std::string label;
            bool by_default;
            std::vector<int> codes;
        };
        std::vector<Item> items;
        if (simple) {
            for (int i = 0; i < act_row_count(); i++) {
                const ActRow *ar = act_row(i);
                if (ar->group != (kind == TAB_MENUS ? 1 : 0))
                    continue;
                ActBinding shown;
                ActRowState st2 = act_row_state(&p, dev, i, &shown);
                Item it{i, i, short_label(tr(ar->label)), st2 == ACT_ROW_DEFAULT, {}};
                if (st2 == ACT_ROW_BOUND)
                    binding_inputs(shown, dev, it.codes);
                else if (st2 == ACT_ROW_DEFAULT)
                    default_inputs(ar->head, dev, it.codes);
                else if (st2 == ACT_ROW_CUSTOM) {
                    int from = ar->head;
                    const ActBinding *b = act_effective(&p, dev, ar->head, 0, &from);
                    if (b)
                        binding_inputs(*b, dev, it.codes);
                    else
                        it.by_default = true, default_inputs(ar->head, dev, it.codes);
                }
                items.push_back(it);
            }
        } else {
            int view = tab_view(kind), var = kind == TAB_HUNT ? a.weapon : 0;
            int ids[ACT_COUNT], n = act_order(view, ids, ACT_COUNT);
            for (int k = 0; k < n; k++) {
                int id = ids[k], from = id;
                const ActBinding *b = act_effective(&p, dev, id, var, &from);
                Item it{id, from, short_label(tr(act_label(id))), b == nullptr, {}};
                if (b)
                    binding_inputs(*b, dev, it.codes);
                else
                    default_inputs(id, dev, it.codes);
                items.push_back(it);
            }
        }
        // an input some action has chosen is no longer what the others read by default
        for (const Item &it : items)
            for (int code : it.codes) {
                bool taken = false;
                if (it.by_default)
                    for (const Item &o : items)
                        if (!o.by_default && o.from != it.from && std::find(o.codes.begin(), o.codes.end(), code) != o.codes.end())
                            taken = true;
                if (!taken)
                    add(code, it.key, it.label, it.from);
            }
    }
    auto conflict = [&](const std::vector<BvEntry> &e) {
        for (size_t i = 0; i < e.size(); i++)
            for (size_t j = i + 1; j < e.size(); j++) {
                if (e[i].from == e[j].from)
                    continue;
                if (kind == TAB_KEYS)
                    return true;
                if (simple ? act_rows_clash(&p, dev, e[i].key, e[j].key) : !shares_by_design(e[i].key, e[j].key, p.sheathed_attack))
                    return true;
            }
        return false;
    };
    size_t total = 0;
    for (auto &kv : by_code)
        total += kv.second.size();
    st.acts.reserve(total);
    st.ins.reserve(by_code.size());
    for (auto &kv : by_code) {
        size_t first = st.acts.size();
        for (const BvEntry &e : kv.second) {
            st.text.push_back(e.label);
            st.acts.push_back({e.key, st.text.back().c_str(), e.key == sel_key});
        }
        st.ins.push_back({kv.first, st.acts.data() + first, (int)kv.second.size(), conflict(kv.second)});
    }
}
BVColors bv_colors(const Theme &look) {
    ImU32 live = s.draft.menu_theme == THEME_BLUE ? IM_COL32(120, 240, 170, 255)
                 : s.draft.menu_theme == THEME_HUNTER ? IM_COL32(110, 220, 255, 255) : IM_COL32(150, 214, 150, 255);
    return bv_colors_from(look.panel | IM_COL32_A_MASK, look.text_dim, look.text, look.text_dim, look.accent,
                          look.accent_bright, look.warn, live);
}
// An input clicked on the drawing: while one is being chosen it is that press; else the focused row takes it
void bv_click(int code) {
    if (s.view == View::KeyCapture) {
        captured_key = code;
        return;
    }
    if (s.view != View::Actions)
        return;
    FocusTarget t = focus_target(s.focus);
    ActionTab &a = acts();
    s.error.clear();
    if (t.kind == 1 || t.kind == 2) {
        a.capture = t.kind == 1 ? t.key : act_row(t.key)->head;
        a.capture_row = t.kind == 2 ? t.key : -1;
        a.capture_add = false;
        action_take(code);
        a.capture = -1;
        a.capture_row = -1;
    } else if (t.kind == 3 || t.kind == 4) {
        s.capture_bind = t.kind == 3 ? t.key : -1;
        s.capture_add = false;
        bind_take(code);
        s.capture_bind = -1;
    } else
        s.error = tr("Select a row of the list first, then click the input for it.");
}
// The tabs over the drawing: what the list and the drawing show (L1 / R1 on a controller)
void draw_bind_tabs(float width) {
    ActionTab &a = acts();
    const Theme &look = theme();
    std::vector<TabDef> defs = tab_defs();
    tab_kind();  // (the current tab is one of them)
    float fs = ImGui::GetFontSize(), gap = fs * .4f, h = fs * 2.f;
    ImVec2 at = ImGui::GetCursorScreenPos();
    ImDrawList *dl = ImGui::GetWindowDrawList();
    float icon = fs * 1.5f, x = at.x + icon + gap * 2, room = width - 2 * (icon + gap * 2);
    std::vector<float> pw;
    float total = 0;
    for (const TabDef &d : defs) {
        pw.push_back(ImGui::CalcTextSize(tr(d.label)).x + fs * 1.6f);
        total += pw.back() + gap;
    }
    float shrink = total > room ? room / total : 1.f;
    SettingsIcons::draw(dl, ImVec2(at.x, at.y + (h - fs) * .5f), fs, s.draft.button_icons, SettingsIcons::Left, 0);
    SettingsIcons::draw(dl, ImVec2(at.x + width - icon, at.y + (h - fs) * .5f), fs, s.draft.button_icons, SettingsIcons::Right, 0);
    bool capturing = s.view == View::KeyCapture;
    for (int i = 0; i < (int)defs.size(); i++) {
        float w = pw[i] * shrink;
        ImGui::SetCursorScreenPos(ImVec2(x, at.y));
        ImGui::PushID(i);
        ImGui::PushItemFlag(ImGuiItemFlags_NoNav, true);
        bool clicked = ImGui::InvisibleButton("##tab", ImVec2(w, h));
        ImGui::PopItemFlag();
        bool hovered = ImGui::IsItemHovered();
        ImGui::PopID();
        g_bv_pointing |= hovered;
        bool active = a.tab == i;
        dl->AddRectFilled(ImVec2(x, at.y), ImVec2(x + w, at.y + h),
                          active ? look.tab_active : hovered && !capturing ? look.row_hover : look.tab, look.rounding);
        const char *name = tr(defs[i].label);
        ImVec2 sz = ImGui::CalcTextSize(name);
        float size = fs * (sz.x > w - fs * .4f ? (w - fs * .4f) / sz.x : 1.f);
        dl->AddText(ImGui::GetFont(), size, ImVec2(x + (w - sz.x * size / fs) * .5f, at.y + (h - size) * .5f),
                    active ? look.accent_bright : look.text, name);
        if (active)
            dl->AddRectFilled(ImVec2(x + w * .15f, at.y + h - 3), ImVec2(x + w * .85f, at.y + h), look.accent);
        if (clicked && !capturing) {
            a.tab = i;
            focus("act.tab");
        }
        x += w + gap;
    }
    ImGui::SetCursorScreenPos(ImVec2(at.x, at.y + h + gap));
    ImGui::Dummy(ImVec2(width, 1));
}
void draw_bind_view(float width, float max_h, bool with_help) {
    ActionTab &a = acts();
    const Theme &look = theme();
    int kind = tab_kind();
    draw_bind_tabs(width);
    int sel_key = selected_key(kind);
    BvStore st;
    bv_collect(st, kind, sel_key);
    std::vector<int> sel, foc;
    auto it = st.inputs_of.find(sel_key);
    if (sel_key >= 0 && it != st.inputs_of.end())
        sel = it->second;
    int hov_key = s.view == View::Actions ? key_of(s.hovered, kind) : -1;
    it = st.inputs_of.find(hov_key);
    if (hov_key >= 0 && hov_key != sel_key && it != st.inputs_of.end())
        foc = it->second;
    int held[64];
    int n_held = host_input_held(held, 64);
    std::string hint = sel_key >= 0 ? fmt("Click to give it to: %s", key_label(sel_key, kind).c_str()) : "";
    BVParams p;
    p.scheme = a.dev == 0 ? BV_CONTROLLER : BV_KEYBOARD;
    p.inputs = st.ins.data(), p.n_inputs = (int)st.ins.size();
    p.selected_list = sel.data(), p.n_selected = (int)sel.size();
    p.focus_list = foc.data(), p.n_focus = (int)foc.size();
    p.capturing = s.view == View::KeyCapture;
    p.held = held, p.n_held = n_held;
    p.time_s = (float)ImGui::GetTime();
    p.click_hint = hint.empty() ? nullptr : hint.c_str();
    p.colors = bv_colors(look);
    p.font_px = ImGui::GetFontSize();
    p.max_height = max_h;
    float w = bv_fit_width(p, width), h = bv_height(p, w);
    ImGui::SetCursorPosX(ImGui::GetCursorPosX() + (width - w) * .5f);
    BVResult r = bv_draw("##bindview", w, h, p);
    g_bv_pointing |= ImGui::IsItemHovered();
    if (r.clicked)
        bv_click(r.clicked);
    ImGui::PushStyleColor(ImGuiCol_Text, vec(look.text_dim));
    ImGui::TextWrapped("%s", tr("Inputs you press light up. Point at one to see what is on it."));
    ImGui::PopStyleColor();
    if (with_help && !g_bv_help.empty()) {  // what the row is, under the drawing
        ImVec2 at = ImGui::GetCursorScreenPos();
        float gap = ImGui::GetStyle().ItemSpacing.y;
        ImGui::GetWindowDrawList()->AddLine(ImVec2(at.x, at.y + gap * .5f), ImVec2(at.x + width, at.y + gap * .5f), look.divider);
        ImGui::Dummy(ImVec2(1, gap));
        float fs2 = ImGui::GetFontSize();
        float text_h = ImGui::CalcTextSize(g_bv_help.c_str(), nullptr, false, width).y;
        ImGui::BeginChild("##bvhelp", ImVec2(width, std::min(text_h + 2, fs2 * 7.5f)), false,
                          ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoBackground);
        ImGui::TextWrapped("%s", g_bv_help.c_str());
        ImGui::EndChild();
    }
}
void reset_section() {
    Config f = config_defaults(), &c = s.draft;
    switch (s.page) {
    case 0:
        s.aspect_custom = false;
        c.display_mode = f.display_mode;
        c.width = f.width;
        c.height = f.height;
        c.render_w = f.render_w;
        c.render_h = f.render_h;
        c.render_scale = f.render_scale;
        c.upscale_filter = f.upscale_filter;
        c.lsfg = f.lsfg; c.custom664=f.custom664; c.material668=f.material668; c.material_export668=f.material_export668;
        c.aspect_ratio = f.aspect_ratio;
        c.fov = f.fov;
        c.ui_anchor = f.ui_anchor;
        c.fill_screen = f.fill_screen;
        break;
    case 1:
        c.low_end = f.low_end;
        c.effects = f.effects;
        c.full_textures = f.full_textures;
        c.shadows = f.shadows;
        c.bloom = f.bloom;
        c.reverb = f.reverb;
        c.speech_chat = f.speech_chat;
        c.adreno_fix = f.adreno_fix;
        c.fps = f.fps;
        c.show_stats = f.show_stats;
        c.vsync = f.vsync;
        c.vk_display_timing = f.vk_display_timing;
        c.shader_prewarm = f.shader_prewarm;
        c.draw_distance = f.draw_distance;
        c.smooth_gradients = f.smooth_gradients;
        c.fix_walk_cycle = f.fix_walk_cycle;
        c.fix_kerning = f.fix_kerning;
        c.bold_text = f.bold_text;
        c.hdr = f.hdr;
        c.hdr_peak = f.hdr_peak;
        c.hdr_game = f.hdr_game;
        c.hdr_ui = f.hdr_ui;
        c.hdr_tonemap = f.hdr_tonemap;
        c.hdr_gamma = f.hdr_gamma;
        c.hdr_exposure = f.hdr_exposure;
        c.hdr_highlights = f.hdr_highlights;
        c.hdr_shadows = f.hdr_shadows;
        c.hdr_contrast = f.hdr_contrast;
        c.hdr_saturation = f.hdr_saturation;
        c.hdr_highlight_saturation = f.hdr_highlight_saturation;
        c.hdr_flare = f.hdr_flare;
        c.hdr_bloom = f.hdr_bloom;
        c.hdr_scene = f.hdr_scene;
        c.hdr_format = f.hdr_format;
        c.hdr_analysis = f.hdr_analysis;
        c.msaa = f.msaa;
        c.fxaa = f.fxaa;
        c.fxaa_mode = f.fxaa_mode;
        c.volume = f.volume;
        c.mute_in_background = f.mute_in_background;
        c.audio_output = f.audio_output;
        c.aniso = f.aniso;
        SDL_strlcpy(c.audio_device,f.audio_device,sizeof c.audio_device);
        c.second_display = f.second_display; c.swap_screens=f.swap_screens; c.bottom_window=f.bottom_window;
        c.bottom_background = f.bottom_background;
        SDL_strlcpy(c.bottom_panels,f.bottom_panels,sizeof c.bottom_panels);
        SDL_strlcpy(c.bottom_wallpaper,f.bottom_wallpaper,sizeof c.bottom_wallpaper);
        c.voice_mode = f.voice_mode;
        c.mic_volume = f.mic_volume;
        c.voice_volume = f.voice_volume;
        c.noise_suppression = f.noise_suppression;
        break;
    case 2:
        c.face_buttons = f.face_buttons;
        c.menu_confirm = f.menu_confirm;
        c.button_icons = f.button_icons;
        c.prompt_icons = f.prompt_icons;
        c.background_input = f.background_input;
        c.kbm_prompts = f.kbm_prompts;
        c.menu_chord = f.menu_chord;
        c.combo_window = f.combo_window;
        c.mouse_sensitivity = f.mouse_sensitivity;
        c.mouse_sensitivity_y = f.mouse_sensitivity_y;
        c.mouse_invert_y = f.mouse_invert_y;
        c.mouse_smoothing = f.mouse_smoothing;
        c.mouse_capture = f.mouse_capture;
        c.touch_controls = f.touch_controls;
        c.touch_hud = f.touch_hud;
        c.touch_weapon_layouts = f.touch_weapon_layouts;
        c.touch_combo_simultaneous = f.touch_combo_simultaneous;
        memcpy(c.gesture556,f.gesture556,sizeof c.gesture556);
        c.edge_width = f.edge_width;
        c.edge_swipe = f.edge_swipe;
        c.edge_button = f.edge_button;
        c.left_edge_width = f.left_edge_width;
        c.left_edge_swipe = f.left_edge_swipe;
        c.left_edge_button = f.left_edge_button;
        c.ranged_three565 = 0;
        c.normal_gyro=f.normal_gyro; c.normal_gyro_x=f.normal_gyro_x; c.normal_gyro_y=f.normal_gyro_y;
        c.normal_gyro_gain=f.normal_gyro_gain; c.camera_tap_l=f.camera_tap_l;
        c.gyro_y614=f.gyro_y614;memcpy(c.volume614,f.volume614,sizeof c.volume614);c.gyro_reverse613=f.gyro_reverse613;c.point611=f.point611; c.gyro611=f.gyro611; c.gyro_gain611=f.gyro_gain611;
        c.touch_auto_r = f.touch_auto_r;
        c.touch_button_camera = f.touch_button_camera;
        memcpy(c.simple_touch_enabled, f.simple_touch_enabled, sizeof c.simple_touch_enabled);
        memcpy(c.simple_touch_delay, f.simple_touch_delay, sizeof c.simple_touch_delay);
        memcpy(c.simple_touch_distance, f.simple_touch_distance, sizeof c.simple_touch_distance);
        c.touch_floating = f.touch_floating;
        c.touch_camera = f.touch_camera;
        c.scope_speed_x = f.scope_speed_x; c.scope_speed_y = f.scope_speed_y;
        c.touch_opacity = f.touch_opacity;
        c.touch_vibration = f.touch_vibration;
        c.phone_rumble = f.phone_rumble; c.monster_roar_vibration = f.monster_roar_vibration;
        c.vibration_strength = f.vibration_strength;
        c.touch_vibration_strength = f.touch_vibration_strength;
        c.monster_vibration_strength = f.monster_vibration_strength;
        c.weapon_vibration_strength = f.weapon_vibration_strength;
        c.monster_attack_vibration = f.monster_attack_vibration;
        c.weapon_extra_vibration = f.weapon_extra_vibration;
        c.vibration_to_gamepad = f.vibration_to_gamepad;
        c.lock_on = f.lock_on;
        c.persistent_lock_on = f.persistent_lock_on;
        memcpy(c.touch_show, f.touch_show, sizeof c.touch_show);
        memcpy(c.touch_weapon_combo, f.touch_weapon_combo, sizeof c.touch_weapon_combo);
        memcpy(c.touch_weapon_combo_pad, f.touch_weapon_combo_pad, sizeof c.touch_weapon_combo_pad);
        memcpy(c.touch_combo_name, f.touch_combo_name, sizeof c.touch_combo_name);
        SDL_strlcpy(c.chat_key, f.chat_key, sizeof c.chat_key);
        memcpy(c.binds, f.binds, sizeof c.binds);
        break;
    case 3:
        c.ldn_autokick=f.ldn_autokick;c.clean_join570=f.clean_join570;
        c.network_backend=f.network_backend;
        c.native_ldn_port=f.native_ldn_port;
        SDL_strlcpy(c.native_ldn_server,f.native_ldn_server,sizeof c.native_ldn_server);
        SDL_strlcpy(c.native_ldn_key,f.native_ldn_key,sizeof c.native_ldn_key);
        SDL_strlcpy(c.native_ldn_join,f.native_ldn_join,sizeof c.native_ldn_join);
        c.ldn_port = f.ldn_port;
        SDL_strlcpy(c.ldn_join, f.ldn_join, sizeof c.ldn_join);
        SDL_strlcpy(c.ldn_server, f.ldn_server, sizeof c.ldn_server);
        SDL_strlcpy(c.ldn_key, f.ldn_key, sizeof c.ldn_key);
        c.ldn_direct = f.ldn_direct;
        c.allow_live_join = f.allow_live_join;
        c.crossplay = f.crossplay;
        SDL_strlcpy(c.ryu_servers, f.ryu_servers, sizeof c.ryu_servers);
        c.ryu_host = f.ryu_host;
        c.ryu_port = f.ryu_port;
        SDL_strlcpy(c.ryu_password, f.ryu_password, sizeof c.ryu_password);
        SDL_strlcpy(c.room_server, f.room_server, sizeof c.room_server);
        c.room_host = f.room_host;
        c.room_port = f.room_port;
        SDL_strlcpy(c.room_name, f.room_name, sizeof c.room_name);
        SDL_strlcpy(c.room_password, f.room_password, sizeof c.room_password);
        break;
    case 4:
        c.sync_small_monsters = f.sync_small_monsters;

        c.ldn_friend_status=f.ldn_friend_status; c.ldn_room_host=f.ldn_room_host;
        SDL_strlcpy(c.ldn_ryu_host,f.ldn_ryu_host,sizeof c.ldn_ryu_host);
        c.lag_compensation = f.lag_compensation;
        c.village_in_hub = f.village_in_hub;
        c.quest_hold_send = f.quest_hold_send;
        c.quest_hold_send = f.quest_hold_send;
        c.share_urgent = f.share_urgent;
        c.share_deviant = f.share_deviant;
        c.hp = f.hp;
        quest_keys();
        break;
    case MODS_PAGE:
        for (auto &m : mods.draft)
            m.on = m.name[0] != '_';
        std::sort(mods.draft.begin(), mods.draft.end(),
                  [](const ModEntry &a, const ModEntry &b) { return strcasecmp(a.name, b.name) < 0; });
        for(auto &g:groups592)if(g.mod){
            g.enabled=true;
            for(auto &m:g.members)m.on=m.key.empty() || m.key[0]!='_';
            sortMods592(g);changed592=true;
        }
        break;
    case CHEATS_PAGE:
        all592(false,true);changed592=true;
        for (int i = 0; i < (int)cheat_tab.draft.size(); ++i)
            cheat_tab.draft[i] = 1;
        break;
    case APP_PAGE:
#ifndef __ANDROID__
        action(r, "cloud", tr("Cloud saves"), []() { cloud_prepare(); push(View::Cloud, "cloud.back"); });
#endif
        c.language = f.language;
        c.menu_theme = f.menu_theme;
        c.menu_scale = f.menu_scale;
        SDL_strlcpy(c.save_location, f.save_location, sizeof c.save_location);
        c.confirm_exit = f.confirm_exit;
        c.pause_background = f.pause_background;
        c.backups_on = f.backups_on;
        c.save_backups = f.save_backups;
        c.updates = f.updates;
        c.bonus_content = f.bonus_content;
        break;
    }
    pop();
}
// Suggested order: the mods that replace each other's files keep their places among the mods that are on, with the
// ones that change the most files first and the small tweaks last, so a tweak wins over an overhaul.
std::vector<ModEntry> suggested_mods() {
    std::vector<ModEntry> order = mods.draft;
    auto result = mods.scan;
    if (!result || !result->done)
        return order;
    std::vector<int> slots;
    std::vector<std::string> involved;
    for (int i = 0; i < (int)order.size(); ++i) {
        if (!order[i].on)
            continue;
        for (int k = 0; k < result->scan.nconflicts; ++k) {
            const ModConflict &c = result->scan.conflicts[k];
            if (!c.replaced)
                continue;
            const std::string &a = result->names[c.a], &b = result->names[c.b];
            int ia = mod_index(a), ib = mod_index(b);
            if (ia >= 0 && ib >= 0 && mods.draft[ia].on && mods.draft[ib].on && (order[i].name == a || order[i].name == b)) {
                slots.push_back(i);
                involved.push_back(order[i].name);
                break;
            }
        }
    }
    auto files = [&](const std::string &name) {
        auto at = std::find(result->names.begin(), result->names.end(), name);
        return at == result->names.end() ? 0 : result->scan.files[at - result->names.begin()];
    };
    std::stable_sort(involved.begin(), involved.end(),
                     [&](const std::string &a, const std::string &b) { return files(a) > files(b); });
    for (size_t k = 0; k < slots.size(); ++k)
        snprintf(order[slots[k]].name, sizeof order[slots[k]].name, "%s", involved[k].c_str());
    return order;
}
// One row per pair of mods that are on and change the same file or archive entry; selecting it picks the one used
void conflict_rows(std::vector<Row> &r) {
    auto result = mods.scan;
    if (!result || !result->done)
        return;
    for (int k = 0; k < result->scan.nconflicts; ++k) {
        const ModConflict &c = result->scan.conflicts[k];
        if (!c.replaced)  // (archives whose changes are combined are not a problem)
            continue;
        int ia = mod_index(result->names[c.a]), ib = mod_index(result->names[c.b]);
        if (ia < 0 || ib < 0 || !mods.draft[ia].on || !mods.draft[ib].on)
            continue;
        if (ia > ib)
            std::swap(ia, ib);
        const char *first = mods.draft[ia].name, *second = mods.draft[ib].name;
        std::string text = fmt(tr("%s and %s both change %d file(s); %s is used"), first, second, c.replaced, second);
        std::string a = first, b = second;
        action(r, "mods.conflict." + std::to_string(k), text, []() {});
        {  // select it to choose which of the two is used: that one moves below the other
            Row &row = r.back();
            Row copy = row;
            copy.title = tr("Which mod is used?");
            row.menu = true;
            row.activate = [copy, a, b]() {
                choices(copy, {fmt(tr("Use %s"), a.c_str()), fmt(tr("Use %s"), b.c_str())}, 1, [a, b](int v) {
                    int ia = mod_index(a), ib = mod_index(b), win = v ? ib : ia, lose = v ? ia : ib;
                    if (ia < 0 || ib < 0 || win > lose)
                        return;
                    ModEntry moved = mods.draft[win];
                    mods.draft.erase(mods.draft.begin() + win);
                    mods.draft.insert(mods.draft.begin() + lose, moved);  // (the loser is now one place earlier)
                    s.saved_notice = false;
                });
            };
        }
    }
}
#include "group_rows592.inc"
void cheat_rows(std::vector<Row> &r) {
#ifdef __ANDROID__  // (the app's cheats folder is in Android/data, out of a file manager's reach: copied in by ImportActivity)
    action(r, "cheats.add", tr("Add cheats"), []() { ui_request_import(0); });
    r.back().help = tr("Copies cheat .txt files (Atmosphere's format, for 1.4.0) from your phone's storage. You can also put them yourself in the cheats folder inside your game folder. The game restarts to read them.");
#else
    if (cheat_tab.draft.empty())
        action(r, "cheats.none", tr("No cheats found in the cheats folder"), []() {});
#endif
    groupMain592(r,false);
    if (!cheat_tab.draft.empty()) for (bool on : {true,false}) {
        const char *label = s.draft.language==2 ? (on?"一键全开":"一键全关") :
            s.draft.language==1 ? (on?"Activar todo":"Desactivar todo") : (on?"Enable all":"Disable all");
        action(r,on?"cheat.enableAll591":"cheat.disableAll591",label,[on]() {
            all592(false,on);changed592=true;
            for (int i=0; i<(int)cheat_tab.draft.size(); ++i) if (!cheats_master(i)) cheat_tab.draft[i]=on;
            s.saved_notice=false;
        });
        r.back().cold=false;
    }
    for (int i = 0; i < (int)cheat_tab.draft.size(); ++i) {
        Row row;
        if(owner592(false,codes592[i])>=0)continue;
        row.id = "cheat." + std::to_string(i);
        row.title = cheats_name(i);
        row.help = cheats_file(i);
        if (cheats_master(i)) {
            row.value = tr("Always on");
            row.enabled = false;
        } else {
            row.value = tr(cheat_tab.draft[i] ? "On" : "Off");
            row.toggle = cheat_tab.draft[i] ? 1 : 0;
            row.adjust = [i](int d) {
                cheat_tab.draft[i] = d > 0;
                s.saved_notice = false;
            };
            row.activate = [i]() {
                cheat_tab.draft[i] = !cheat_tab.draft[i];
                s.saved_notice = false;
            };
        }
        r.push_back(std::move(row));
    }
}
void append_runtime_mod_rows(std::vector<Row> &rows, int page) {
    const int language = s.draft.language;
    rm_ui_rows(page, language, [](void *ctx, const RmUiRow *u) {
        auto &r = *(std::vector<Row> *)ctx;
        Row row;
        row.id = u->id;
        row.title = u->title;
        row.value = u->value;
        row.help = u->help;
        row.enabled = u->enabled != 0;
        row.cold = u->cold != 0;
        row.action = u->action != 0;
        row.header = u->header != 0;
        row.menu = u->menu != 0;
        const std::string id = row.id;
        if (s.view == View::RuntimeMods748 && row.header && id == "rm.manage.header")
            return;  // the subview already displays its title
        if (u->kind == RM_UI_FLOAT) {
            add_number(r, id, u->title,
                       [id]() { return rm_ui_get_float(id.c_str()); },
                       [id](double v) { rm_ui_set_float(id.c_str(), v); },
                       u->fmin, u->fmax, u->fstep > 0 ? u->fstep : 0.1, false, nullptr);
            r.back().help = u->help;
            return;
        }
        if (u->kind == RM_UI_TEXT) {
            Row t;
            t.id = id;
            t.title = u->title;
            t.value = u->value;
            t.help = u->help;
            t.enabled = u->enabled != 0;
            t.cold = u->cold != 0;
            const std::string title = t.title;
            t.activate = [id, title]() {
                keyboard(title, rm_ui_get_text(id.c_str()), RM_UI_TEXT_MAX - 1,
                         [id](const std::string &typed, std::string &error) {
                             if (rm_ui_set_text(id.c_str(), typed.c_str()) != 0) {
                                 error = rm_ui_last_error();
                                 return false;
                             }
                             return true;
                         });
            };
            r.push_back(std::move(t));
            return;
        }
        if (u->kind == RM_UI_ORDER) {
            row.activate = [id]() { rm_ui_activate(id.c_str()); };
            if (u->movable) row.adjust = [id](int d) { rm_ui_adjust(id.c_str(), d); };
        } else if (row.header) {
            // Keep report entries focusable for scrolling and reading their help with a controller.
            if (s.view == View::RuntimeMods748 && !row.help.empty()) {
                row.header = false;
                row.enabled = true;
            }
        } else if (row.action) {
            row.activate = [id]() { rm_ui_activate(id.c_str()); };
        } else {
            Row copy = row;
            row.adjust = [id](int d) { rm_ui_adjust(id.c_str(), d); };
            if (row.menu) {
                std::vector<std::string> names;
                for (int i = 0; i < u->nchoices; ++i) names.push_back(u->choices[i]);
                const int selected = u->selected;
                row.activate = [copy, names, selected, id]() {
                    choices(copy, names, selected, [id](int v) { rm_ui_set_choice(id.c_str(), v); });
                };
            } else if (u->kind == RM_UI_BOOL) {
                row.activate = [id]() { rm_ui_activate(id.c_str()); };
            }
        }
        r.push_back(std::move(row));
    }, &rows);
}
void mods_rows(std::vector<Row> &r) {
    action(r, "mods.runtime748", "运行时模组", [] { push(View::RuntimeMods748, ""); });
    if (!mods.scan)
        start_scan();
    auto result = mods.scan;  // (the scan thread fills it; `done` says when)
#ifdef __ANDROID__  // (as the cheats: copied into the app's folders by ImportActivity)
    action(r, "mods.add", tr("Add a mod"), []() { ui_request_import(1); });
    r.back().help = tr("Copies a mod's folder (with romfs or exefs in it) or its .zip from your phone's storage. You can also put it yourself in the mods folder inside your game folder. The game restarts to load it.");
    // (DLC: the game takes them only in its Download menu, which needs its online services, and stops with an error
    // without them, even with a connection said to be there. The rest is in place - services/dlc.c, ImportActivity -
    // and the row shows in a test run with MHGU_DLC=1)
    if (getenv("MHGU_DLC"))
        action(r, "dlc.add", tr("Add DLC"), []() { ui_request_import(2); });
    if (getenv("MHGU_DLC"))
        r.back().help = tr("Your own DLC of the game: each one's folder holds a DLC.dlcp. You can also put them yourself in the dlc folder inside your game folder. Then, in the game's main menu: Download. Experimental.");
#else
    if (mods.draft.empty())
        action(r, "mods.none", tr("No mods found in the mods folder"), []() {});
#endif
    groupMain592(r,true);
    if (!mods.draft.empty()) for (bool on : {true,false}) {
        const char *label = s.draft.language==2 ? (on?"一键全开":"一键全关") :
            s.draft.language==1 ? (on?"Activar todo":"Desactivar todo") : (on?"Enable all":"Disable all");
        action(r,on?"mods.enableAll591":"mods.disableAll591",label,[on]() {
            all592(true,on);changed592=true;
            for (auto &m : mods.draft) m.on = on;
            s.saved_notice=false;
        });
        r.back().cold=true;
    }
    for (int i = 0; i < (int)mods.draft.size(); ++i) {
        std::string name = mods.draft[i].name;
        if(owner592(true,name)>=0)continue;
        bool on = mods.draft[i].on, clash = false;
        if (on && result->done)
            for (int k = 0; k < result->scan.nconflicts && !clash; ++k) {
                const ModConflict &c = result->scan.conflicts[k];
                if (!c.replaced || (result->names[c.a] != name && result->names[c.b] != name))
                    continue;
                int other = mod_index(result->names[result->names[c.a] == name ? c.b : c.a]);
                clash = other >= 0 && mods.draft[other].on;
            }
        Row row;
        row.id = "mod." + name;
        row.title = name;
        row.value = std::string(tr(on ? "On" : "Off")) + (clash ? " !" : "");
        row.cold = true;
        auto set_on = [name](bool v) {
            int at = mod_index(name);
            if (at >= 0 && mods.draft[at].on != v) {
                mods.draft[at].on = v;
                s.saved_notice = false;
            }
        };
        row.adjust = [set_on](int d) { set_on(d > 0); };
        Row copy = row;
        row.menu = true;
        row.activate = [copy, name, on, set_on]() {
            auto move = [name](int d) {
                int at = mod_index(name), to = at + d;
                if (at >= 0 && to >= 0 && to < (int)mods.draft.size()) {
                    std::swap(mods.draft[at], mods.draft[to]);
                    s.saved_notice = false;
                }
            };
            choices(copy, {tr(on ? "Turn off" : "Turn on"), tr("Move up"), tr("Move down")}, -1,
                    [set_on, move, on](int v) {
                        if (v == 0)
                            set_on(!on);
                        else
                            move(v == 1 ? -1 : 1);
                    });
        };
        r.push_back(std::move(row));
    }
    if (!result->done) {
        action(r, "mods.scanning", tr("Checking for conflicts..."), []() {});
    } else {
        std::vector<Row> found;
        conflict_rows(found);
        if (found.empty())
            action(r, "mods.clear", tr("No conflicts found"), []() {});
        else {
            action(r, "mods.conflicts", fmt(tr("Mods change the same files (%d): select to review"), (int)found.size()),
                   []() { push(View::Conflicts, ""); });
            r.back().value = "!";
        }
    }
    auto order = suggested_mods();
    action(
        r, "mods.suggest", tr("Apply suggested order"),
        [order]() {
            mods.draft = order;
            s.saved_notice = false;
        },
        !same_mods(order, mods.draft));
    action(r, "mods.rescan", tr("Rescan mods"), []() {
        std::vector<ModEntry> now(MODS_MAX);
        int n = mods_installed(now.data(), MODS_MAX);
        // new folders join the end (on), gone ones leave; the order and the switches of the rest stay
        std::vector<ModEntry> next;
        for (const auto &m : mods.draft)
            for (int i = 0; i < n; ++i)
                if (!strcmp(now[i].name, m.name)) {
                    next.push_back(m);
                    break;
                }
        mods.draft = next;
        for (int i = 0; i < n; ++i)
            if (mod_index(now[i].name) < 0) {
                now[i].on = true;  // (as at start: a mod added later loads)
                mods.draft.push_back(now[i]);
            }
        mods.scan.reset();
    });
    // Forge's menu (its plugins' settings) opens with a key (Insert): with a controller alone (an Android TV box) this
    // row is the way in. It opens over this menu, which waits under it; closing it comes back here (runtime/overlay.cpp).
    header(r, "mods.forge.header", tr("Forge plugins"));
    number(r, "mods.forge.scale747", "Forge 菜单缩放（%）", &s.draft.forge_scale, 50, 300, 10);
    text(r, "mods.forge.key747", "Forge 菜单快捷键", s.draft.forge_key, sizeof s.draft.forge_key,
         *s.draft.forge_key ? s.draft.forge_key : "关闭", ini("ForgeMenuKey"));
    r.back().help = "填写 SDL 键名，如 Insert、F8 或 F9。清空即可关闭快捷键。";
    action(r, "mods.forge", tr("Open the Forge menu"), []() { forge_requested = true; });
    r.back().help = tr("The Forge plugins' own settings, over this menu. Cancel (the button that goes back in the game's menus) or Start + Back closes it and comes back here. The configured Forge menu key opens and closes it.");
}
void aspect_rows(std::vector<Row> &r) {
    static constexpr float ratios[] = {0, 16.f / 10, 16.f / 9, 21.f / 9, 64.f / 27,
                                       43.f / 18, 24.f / 10, 32.f / 10, 32.f / 9};
    constexpr int custom = (int)std::size(ratios);
    Config &c = s.draft;
    int selected = custom;
    if (!s.aspect_custom || !c.aspect_ratio)
        for (int i = 0; i < custom; i++)
            if (fabsf(c.aspect_ratio - ratios[i]) < .0001f) { selected = i; break; }
    add_choice(r, "aspect.auto", "Aspect ratio", selected,
               {tr("Auto"), "16:10", "16:9", "21:9", tr("64:27 (2560x1080)"),
                tr("43:18 (3440x1440)"), tr("24:10 (3840x1600)"), "32:10", "32:9", tr("Custom")},
               [](int v) {
                   s.aspect_custom = v == custom;
                   if (v != custom) s.draft.aspect_ratio = ratios[v];
                   else if (!s.draft.aspect_ratio)
                       s.draft.aspect_ratio = s.draft.width && s.draft.height ?
                           (float)s.draft.width / s.draft.height : g_render_aspect;
               }, ini("AspectRatio"));
    r.back().help = tr("Auto follows the selected screen resolution. Resolution-labelled presets use the exact pixel ratio. Save and restart the game to apply it.");
    if (selected == custom) {
        s.aspect_custom = true;
        number(r, "aspect", tr("Custom aspect ratio"), &c.aspect_ratio, lo("AspectRatio"), hi("AspectRatio"), .05f, ini("AspectRatio"));
    }
}
std::vector<std::string> playback_devices() {
    static std::vector<std::string> list;
    static Uint64 when;
    if (when && SDL_GetTicks() - when < 1000)
        return list;
    when = SDL_GetTicks();
    list.clear();
    int n = 0;
    SDL_AudioDeviceID *ids = SDL_GetAudioPlaybackDevices(&n);  // (none before the game opens its audio)
    for (int i = 0; ids && i < n; ++i) {
        const char *name = SDL_GetAudioDeviceName(ids[i]);
        if (name && *name && strlen(name) < sizeof s.draft.audio_device && !strpbrk(name, "\r\n;#") &&
            SDL_strcasecmp(name, "Default") && std::find(list.begin(), list.end(), name) == list.end())
            list.push_back(name);
    }
    SDL_free(ids);
    return list;
}

struct BottomLayout {
    const char *name, *panels;
};
const BottomLayout bottom_layouts[] = {
    {"MHXX 道具、地图、右侧狩技", BOTTOM_PANELS_DEFAULT},
    {"地图、目标、右侧狩技", "map@0,0 target@0,2 arts3v@2,0"},
    {"左侧狩技、地图、目标", "arts3v@0,0 map@2,0 target@2,2"},
    {"横排狩技、地图、道具、目标", "arts3h@0,0 map@0,1 itembar@2,1 target@2,2"},
    {"状态、道具、目标、地图", "status@0,0 itembar@0,1 target@0,2 map@2,1"},
    {"状态、横排狩技、道具、目标", "status@0,0 arts3h@0,1 itembar@0,2 target@2,2"},
    {"MHXX 默认狩技、十字键、目标", "arts3v@0,0 dpad@2,0 target@2,2"},
};
// The BMPs in wallpapers/ in the app's files (second_display_android.c loads the chosen one from there), sorted by name;
// looked up once a second (the rows are rebuilt every frame).
std::vector<std::string> wallpaper_files() {
    static std::vector<std::string> files;
    static Uint64 when;
    if (when && SDL_GetTicks() - when < 1000)
        return files;
    when = SDL_GetTicks();
    files.clear();
    if (DIR *d = opendir("wallpapers")) {
        while (struct dirent *e = readdir(d)) {
            size_t n = strlen(e->d_name);
            if (n > 4 && n < sizeof s.draft.bottom_wallpaper && !strcasecmp(e->d_name + n - 4, ".bmp"))
                files.push_back(e->d_name);
        }
        closedir(d);
    }
    std::sort(files.begin(), files.end());
    return files;
}
void dual_screen_options566(std::vector<Row> &r) {
    Config &c = s.draft;
    header(r, "dual.header", "双屏设置");
    bool there = config_second_display_available();
#ifdef __ANDROID__
    add_bool(r, "dual", "启用副屏", &c.second_display, ini("SecondDisplay"));
    r.back().help="将道具栏、地图、狩技等面板移到副屏，可直接触控使用。需要支持副屏的设备。";
#else
    add_bool(r, "dual", "Bottom screen (second monitor)", &c.second_display, ini("SecondDisplay"));
    r.back().help = tr("MHXX's bottom screen in a window of its own: the item bar, the map, the Hunter Arts and the other panels you pick leave the game's window and show there, and touching or clicking them works like on the 3DS (use a Hunter Art, the item, switch the target). Full screen it fills another monitor than the game's (a small touch screen, a dual-screen handheld's second panel); windowed it goes on any monitor.");
    there = there || c.bottom_window == BOTTOM_WINDOW_WINDOWED;  // (a window needs no second monitor)
#endif
    if (!there) {  // (no second display: greyed out, the setting kept as it is)
        r.back().enabled = false;
#ifdef __ANDROID__
        r.back().value = tr("未检测到副屏");
#else
        r.back().value = tr("No second monitor");
#endif
    }
#ifndef __ANDROID__
    // (with the options while it is on, and also while it is greyed out: Windowed is how a PC with one monitor gets it)
    if (c.second_display || !there) {
        add_choice(
            r, "dual.window", "Bottom screen window", c.bottom_window, {tr("Full screen"), tr("Windowed")},
            [](int v) { s.draft.bottom_window = v; }, ini("Window"));
        r.back().help = tr("Full screen: the bottom screen fills the first monitor the game isn't on and never takes the focus from the game (for a touch screen or a handheld's second panel). Windowed: an ordinary window you move and size on any monitor, the panels keeping their shape; click it and press F11 for full screen on its monitor and back.");
    }
#endif
    if (!there) return;
    if (!c.second_display) return;  // (its options only while it is on)
#ifdef __ANDROID__
    add_bool(r, "dual.swap", "交换主副屏", &c.swap_screens, ini("SwapScreens"));
    r.back().help="保存后主副屏互换。请在 15 秒内确认保留，否则自动恢复。";
#endif
    constexpr int n = (int)(sizeof bottom_layouts / sizeof bottom_layouts[0]);
    std::vector<std::string> names;
    int now = n;
    for (int i = 0; i < n; i++) {
        names.push_back(tr(bottom_layouts[i].name));
        if (!strcmp(c.bottom_panels, bottom_layouts[i].panels)) now = i;
    }
    if (now == n) names.push_back(tr("自定义配置"));
    add_choice(
        r, "dual.panels", "副屏面板布局", now, names,
        [](int v) {
            constexpr int count = (int)(sizeof bottom_layouts / sizeof bottom_layouts[0]);
            if (v < count) SDL_strlcpy(s.draft.bottom_panels, bottom_layouts[v].panels, sizeof s.draft.bottom_panels);
        },
        ini("Panels"));
    add_choice(
        r, "dual.background", "副屏背景", c.bottom_background, {tr("Wallpaper"), tr("Dark"), tr("纯黑（OLED）")},
        [](int v) { s.draft.bottom_background = v; }, ini("Background"));
    if (c.bottom_background != BOTTOM_BG_WALLPAPER) return;
    std::vector<std::string> files = wallpaper_files();
    files.insert(files.begin(), "");
    auto at = std::find(files.begin(), files.end(), std::string(c.bottom_wallpaper));
    if (at == files.end()) at = files.insert(files.end(), c.bottom_wallpaper);
    std::vector<std::string> shown;
    for (const std::string &f : files)
        shown.push_back(f.empty() ? tr("每 30 秒更换") : f.size() > 4 ? f.substr(0, f.size() - 4) : f);
    add_choice(
        r, "dual.wallpaper", "副屏壁纸", (int)(at - files.begin()), shown,
        [files](int v) { SDL_strlcpy(s.draft.bottom_wallpaper, files[(size_t)v].c_str(), sizeof s.draft.bottom_wallpaper); },
        ini("Wallpaper"));
#ifdef __ANDROID__
    r.back().help="将 24 位 BMP 图片放入应用文件目录的 wallpapers 文件夹，图片会自动缩放以填满副屏。";
#else
    r.back().help = tr("Your own pictures: put 24-bit BMP files in the wallpapers folder beside the game. They are scaled to cover the bottom screen.");
#endif
}
void dual_screen_rows(std::vector<Row> &r) {
    dual_screen_options566(r);
    text(r,"second.custom","自定义面板",s.draft.bottom_panels,sizeof s.draft.bottom_panels,s.draft.bottom_panels,ini("Panels"));
    action(r, "second.back", tr("Back"), []() { pop(); });
}
std::vector<Row> main_rows() {
    std::vector<Row> r;
    Config &c = s.draft;
    auto low_end_off = [&r]() {  // (none of these with Low-end mode: config.c)
        if (!c.low_end) return;
        r.back().enabled = false;
        r.back().value = tr("Off (low-end)");
    };
    switch (s.page) {
    case 0:
        action(r, "encyclopedia.open", "MHGU 百科", []() { encyclopedia_show(); });

#ifndef __ANDROID__  // (a phone: the window is the screen, at its own resolution; the 3D in percent of it below)
        add_choice(
            r, "display.mode", "Window mode", c.display_mode,
            {tr("Windowed"), tr("Fullscreen"), tr("Borderless")}, [](int v) { c.display_mode = v; }, ini("VoiceChat"));
        add_choice(
            r, "display.auto", "Screen resolution", !c.width ? 0 : 1, {tr("Desktop"), tr("Custom")},
            [](int v) {
                s.draft.width = v ? 1920 : 0;
                s.draft.height = v ? 1080 : 0;
            },
            ini("Resolution"));
        if (c.width) {
            number(r, "display.width", "Width", &c.width, 320, 16384, 80, ini("Resolution"));
            number(r, "display.height", "Height", &c.height, 180, 16384, 45, ini("Resolution"));
        }
        add_choice(
            r, "render.auto", "Render resolution", !c.render_w ? 0 : 1, {tr("Auto"), tr("Custom")},
            [](int v) {
                s.draft.render_w = v ? 1920 : 0;
                s.draft.render_h = v ? 1080 : 0;
            },
            ini("RenderResolution"));
        if (c.render_w) {
            number(r, "render.width", "Width", &c.render_w, 320, 16384, 80, ini("RenderResolution"));
            number(r, "render.height", "Height", &c.render_h, 180, 16384, 45, ini("RenderResolution"));
        } else
#endif
        if (!c.render_w) {  // (Auto: the 3D picture in percent of the screen's, RenderScale; the nearest of the presets;
            static const int scales[] = {100, 90, 80, 75, 66, 50, 40, 33, 25, 15, 10};
            int pick = 0;
            for (int i = 1; i < (int)std::size(scales); i++)
                if (std::abs(scales[i] - c.render_scale) < std::abs(scales[pick] - c.render_scale))
                    pick = i;
            add_choice(
                r, "render.scale", "3D resolution", pick, {"100%", "90%", "80%", "75%", "66%", "50%", "40%", "33%", "25%", "15%", "10%"},
                [](int v) { s.draft.render_scale = scales[v]; }, ini("RenderScale"));
            if (scales[pick] != c.render_scale)  // (another value set in the file: shown as it is)
                r.back().value = std::to_string(c.render_scale) + "%";
            r.back().help = tr("The size of the 3D picture, in percent of the screen's. Lower is faster and softer.");
        }
        add_choice(r, "upscalefilter", tr("Upscale filter"), c.upscale_filter ? 1 : 0,
                   {tr("Smooth"), tr("Sharp (nearest)")}, [](int v) { s.draft.upscale_filter = v; }, ini("UpscaleFilter"));
        r.back().help = tr("How a 3D picture below 100% is scaled up to the screen. Sharp keeps each pixel crisp.");
        add_bool(r,"custom664","自定义 GLSL / ReShade FX",&c.custom664,ini("CustomShader"));
        r.back().help="在 mhgurecomp.ini 同目录放置 custom.glsl 或 custom.fx，优先 GLSL。支持单通道调色，保存后下次启动生效。仅使用可信文件。";
        add_bool(r,"material668","自定义场景材质 Shader",&c.material668,ini("MaterialShaders"));
        r.back().help="读取游戏目录 material_shaders 中按 Shader 哈希命名的 .glsl。保存后下次启动生效。";
        add_bool(r,"material.export668","导出场景 Shader",&c.material_export668,ini("ExportMaterialShaders"));
        r.back().help="下次启动后将原始 GLSL 导出到 material_shader_export。日志记录正在绘制的场景 Shader 哈希。";
        add_bool(r, "lsfg", "LSFG 2× 插帧（实验）", &c.lsfg, ini("LSFG"));
        r.back().help = "使用玩家自行导入的模型生成一个中间帧。开启后按设置中的基础帧率申请两倍屏幕刷新率，例如 60 帧请求 120Hz。模型可用时，实际基础帧率上限限制为屏幕刷新率的一半，120Hz 时最高约 60 帧基础加约 60 帧生成，避免把基础 120 帧再翻倍到 240。此限制不写入玩家配置，关闭后恢复原上限。若系统限制应用为 60Hz，只能约 30→60。支持宽屏，光流计算不超过 960×540。Google 显示定时可用时由显示队列间隔调度，避免重复 CPU 等待。可能增加延迟、发热及原生 HUD 变形，Xth 触控覆盖层后绘制。";
        r.back().help += "\n60 帧及以上且屏幕达到 100Hz 时，中间帧按比例降低至最多 1280×720，光流最多 640×360，真实帧保留原分辨率。中间帧可能变软、出现运动伪影。呈现间隔按基础帧率目标计算，避免降帧后持续沿用慢速间隔。额外已提交数量不代表物理屏幕实际显示数量。设备提供同一图形队列族的第二条队列时，插帧的屏幕呈现由独立线程处理，最多一项执行、一项等待。不支持时沿用同步呈现。该调整不保证稳定 120 帧，并可能有至多两个呈现请求的排队。";
        { char state[256]; vk_lsfg_status(state, sizeof state); r.back().help += "\n当前状态　"; r.back().help += state; }
#ifdef __ANDROID__
        action(r, "lsfg.import", "导入 Lossless.dll", []() { vk_lsfg_import(); });
        r.back().help = "选择你拥有使用权的 Lossless Scaling 的 Lossless.dll。仅复制和读取着色器资源，不执行 DLL 中的程序。原文件不会被修改。文件不随 APK 或源码包分发，导入后无需重启游戏。";
#endif
        aspect_rows(r);  // (phones with 21:9 / 21:10 screens use the same presets)
        number(r, "fov", tr("Field of view"), &c.fov, lo("FOV"), hi("FOV"), .05f, ini("FOV"));
        add_choice(
            r, "anchor", "HUD anchor", c.ui_anchor - 1, {"16:9", "21:9", "32:9", tr("Edges")},
            [](int v) { c.ui_anchor = v + 1; }, ini("UIAnchor"));
        add_bool(r, "fill", "Fill the screen", &c.fill_screen, ini("FillScreen"));
        break;
    case 1:
        add_choice(r, "fxaa747", "FXAA 抗锯齿", c.fxaa ? (c.fxaa_mode == FXAA_311 ? 2 : 1) : 0,
                   {tr("Off"), "原版 FXAA", "FXAA 3.11"}, [](int v) {
                       s.draft.fxaa = v != 0;
                       s.draft.fxaa_mode = v == 2 ? FXAA_311 : FXAA_ORIGINAL;
                   }, ini("FXAAMode"));
    add_choice(r, "aniso", "Anisotropic filtering", c.aniso >= 16 ? 4 : c.aniso >= 8 ? 3 : c.aniso >= 4 ? 2 : c.aniso >= 2 ? 1 : 0,
               {tr("Off"), "2x", "4x", "8x", "16x"}, [](int v) { c.aniso = 1 << v; }, ini("AnisotropicFiltering"));


        add_choice(
            r, "lowend", "Low-end mode", c.low_end < 0 || c.low_end > LOW_END_BRICK ? 0 : c.low_end, {tr("Low-end Off"), tr("Low-end On"), tr("Toaster"), tr("Brick")},
            [](int v) {  // (it brings the resolution, the frame rate and the switches along; all can then be changed)
                Config &d = s.draft;
                int was = d.low_end;
                d.low_end = v;
                if (v) {
                    int scale = v >= LOW_END_BRICK ? BRICK_SCALE : v == LOW_END_TOASTER ? TOASTER_SCALE : LOW_END_SCALE;
                    int was_scale = was >= LOW_END_BRICK ? BRICK_SCALE : was == LOW_END_TOASTER ? TOASTER_SCALE : 0;
                    if (was_scale && d.render_scale == was_scale) d.render_scale = scale;
                    d.render_scale = std::min(d.render_scale, scale);
                    d.fps = std::min(d.fps, LOW_END_FPS);
                    d.shadows = 0;
                    d.draw_grass = 0;
                    d.bloom = 0;
                    if (v >= LOW_END_TOASTER) d.reverb = 0;
                    else if (was >= LOW_END_TOASTER) d.reverb = 1;
                } else {
                    if (d.render_scale <= LOW_END_SCALE) d.render_scale = 100;
                    if (d.fps == LOW_END_FPS) d.fps = 60;
                    d.shadows = 1;
                    d.draw_grass = 1;
                    d.bloom = 1;
                    d.reverb = 1;
                }
            },
            ini("LowEnd"));
        r.back().help = tr("For weak phones: turns off bloom, depth of field and shadows, uses lighter textures and keeps the HUD sharp over a smaller 3D picture. Toaster uses 25%, 30 FPS and no reverb. Brick uses 15%, 30 FPS and a 360-line HUD.");
        add_bool(r, "effects", tr("Effects"), &c.effects, ini("Effects"));
        r.back().help = tr("Skip particle draws such as sparks, blood, fire, breath, rain and snow. Effect timing and gameplay remain active. Monster attack warning effects are hidden too.");
#ifdef __ANDROID__
        if (vk_low_memory_device()) {
            add_bool(r, "fulltextures", tr("Full-size textures"), &c.full_textures, ini("FullTextures"));
            r.back().cold = true;
            r.back().help = tr("Keep full-size textures on low-memory devices. This uses more memory and requires a restart.");
        }
#endif
        number(r, "fps", "Frame rate limit", &c.fps, (int)lo("FPS"), (int)hi("FPS"), 1, ini("FPS"));
        {  // left / right: one frame per second more or less; Confirm: the common ones
            static const int presets[] = {30, 60, 90, 120, 150, 240};
            r.back().menu = true;
            Row copy = r.back();
            r.back().activate = [copy]() {
                std::vector<std::string> names;
                int now = -1;
                for (int i = 0; i < (int)std::size(presets); i++) {
                    names.push_back(std::to_string(presets[i]));
                    if (presets[i] <= s.draft.fps)
                        now = presets[i] == s.draft.fps ? i : -1 - i;  // (not one of them: start at the one below)
                }
                choices(copy, names, now, [](int v) { s.draft.fps = presets[v]; });
                if (now < -1)
                    focus("choice." + std::to_string(-1 - now));
            };
        }
#ifdef __ANDROID__
        add_bool(r, "display-timing", "Vulkan display timing", &c.vk_display_timing, ini("VulkanDisplayTiming"));
        r.back().help = tr("Schedule Vulkan presentation against the display refresh cycle when the driver supports it. Unsupported devices use the normal presentation path. Default: Off.");
#endif
#ifndef __ANDROID__  // (a phone: not worth a row)
        add_bool(r, "vsync", "VSync", &c.vsync, ini("VSync"));
#endif
        add_bool(r, "stats", "Show FPS and temperature", &c.show_stats, ini("ShowStats"));
        add_bool(r, "prewarm", "Asynchronous shader compilation", &c.shader_prewarm, ini("ShaderPrewarm"));
        number(r, "drawdist", tr("Draw distance"), &c.draw_distance, lo("DrawDistance"), hi("DrawDistance"), .25f,
               ini("DrawDistance"));
        if (c.draw_distance == 0)
            r.back().value = tr("No limit");
        add_bool(r, "shadows", "Shadows", &c.shadows, ini("ShadowsOn"));
        add_bool(r, "grass", "Grass", &c.draw_grass, ini("GrassOn"));
        add_bool(r, "bloom", "Bloom and depth of field", &c.bloom, ini("BloomOn"));
#ifndef __ANDROID__  // (a phone: not worth a row)
        add_bool(r, "smooth", "Smooth gradients", &c.smooth_gradients, ini("SmoothGradients"));
#endif
        add_bool(r, "walkcycle", "Fix village walk cycle", &c.fix_walk_cycle, ini("FixWalkCycle"));
        add_bool(r, "kerning", "Fix kerning", &c.fix_kerning, ini("FixKerning"));
        add_bool(r, "boldtext", "Bold text", &c.bold_text, ini("BoldText"));
        number(r, "volume", "Volume (%)", &c.volume, (int)lo("Volume"), (int)hi("Volume"), 1, ini("Volume"));
    {  // [Audio] Device: Default, the devices plugged in now, and the chosen one also while it isn't
        std::vector<std::string> devs = playback_devices();
        const char *now = SDL_GetAudioDeviceName(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK);
        std::vector<std::string> names{now && *now ? std::string(tr("Default")) + " (" + now + ")" : tr("Default")};
        for (const std::string &d : devs) names.push_back(d);
        int sel = 0;
        if (*c.audio_device && SDL_strcasecmp(c.audio_device, "Default")) {
            auto it = std::find(devs.begin(), devs.end(), std::string(c.audio_device));
            sel = 1 + (int)(it - devs.begin());
            if (it == devs.end()) {
                devs.push_back(c.audio_device);
                names.push_back(std::string(c.audio_device) + " (" + tr("not plugged in") + ")");
            }
        }
        add_choice(r, "audio.device", "Audio output device", sel, names,
                   [devs](int v) { SDL_strlcpy(c.audio_device, v > 0 ? devs[v - 1].c_str() : "", sizeof c.audio_device); },
                   ini("Device"));
        r.back().help = tr("Where the game's sound plays. Default follows the system's default device, also when it changes while the game runs. A device chosen here is always used: while it is unplugged there is no sound, and it comes back when the device does.");
    }
        add_bool(r, "reverb", "Reverb", &c.reverb, ini("Reverb"));
#ifdef __ANDROID__
        add_bool(r, "speech.chat", tr("Speech-to-text chat"), &c.speech_chat, ini("SpeechChat"));
#endif
#ifndef __ANDROID__  // (a phone: not worth a row)
        add_bool(r, "mutebg", "Mute in background", &c.mute_in_background, ini("MuteInBackground"));
        add_choice(r, "audio.output", "Output", c.audio_output, {tr("Stereo"), tr("5.1 surround")},
                   [](int v) { c.audio_output = v; }, ini("Output"));
        r.back().help = tr("5.1 surround sends the game's own 5.1 mix (front, center, subwoofer, rear) to a surround system; Stereo folds it down to two speakers or headphones. With 5.1 on a stereo device, the system folds it down instead.");
#endif
#ifdef MHGU_DUAL_SCREEN
        action(r, "second.settings", "双屏设置", []() { push(View::DualScreen, "dual"); });
#endif
#ifdef __ANDROID__
        if (vk_gpu_adreno()) {
            action(r, "gpu.driver", tr("GPU driver"), []() { ui_request_gpu_driver(); });
            r.back().value = *gpu_driver_name() ? gpu_driver_name() : tr("System");
            r.back().help = tr("Adreno only, at your own risk: load a Vulkan driver of your own. By default the system's is used.");
        }

#endif
        break;
    case 2:

        {  // Keep the layout editor as the first Controls action for touch users.
            bool touch_edit = true;
#ifndef __ANDROID__
            int ntouch = 0;
            SDL_free(SDL_GetTouchDevices(&ntouch));
            touch_edit = ntouch > 0;
#endif
            if (touch_edit) {
                action(r, "touch.edit", tr("Customize touch controls"), []() {
                    touch_edit_begin();
                    request_back.store(true);
                });
                r.back().help = tr("Edit the village layout or choose a weapon layout in the editor. Save the selected layout in the editor.");
            }
        }
        action(r, "pad.map", tr("Map a controller"), []() { push(View::PadBind, "pad.0"); });
        r.back().help = tr("For a controller the game does not read well: press each button once and it works from then on.");
        add_choice(r, "face", "Face buttons", c.face_buttons, {tr("Position"), tr("Label")},
                   [](int v) { c.face_buttons = v; }, ini("FaceButtons"));
#ifndef __ANDROID__  // (a phone: not worth a row)
        add_choice(r, "menu.confirm", "Confirm button (recomp)", c.menu_confirm,
                   {tr("Original"), tr("Bottom button"), tr("Right button")},
                   [](int v) { s.draft.menu_confirm = v; }, ini("MenuConfirm"));
#ifdef __ANDROID__
        add_choice(r, "prompts", "Controller prompts", c.prompt_icons, {"Switch", "Xbox", "PlayStation"},
                   [](int v) { c.prompt_icons = v; }, ini("PromptIcons"));
#endif
#endif
#ifndef __ANDROID__  // (a phone pauses in the background; no mouse, no keyboard)
        add_bool(r, "background", "Background input", &c.background_input, ini("BackgroundInput"));
#endif
#ifndef __ANDROID__
        number(r, "mouse", tr("Mouse sensitivity"), &c.mouse_sensitivity, lo("MouseSensitivity"), hi("MouseSensitivity"), .05f, ini("MouseSensitivity"));
        number(r, "mouse.y", tr("Vertical sensitivity"), &c.mouse_sensitivity_y, lo("MouseSensitivityY"), hi("MouseSensitivityY"), .05f, ini("MouseSensitivityY"));
        add_bool(r, "mouse.invert", "Invert mouse Y", &c.mouse_invert_y, ini("MouseInvertY"));
        number(r, "mouse.smooth", tr("Mouse smoothing"), &c.mouse_smoothing, lo("MouseSmoothing"), hi("MouseSmoothing"), .05f, ini("MouseSmoothing"));
        add_choice(r, "mouse.capture", "Mouse capture", c.mouse_capture, {tr("Click"), tr("Hunt")},
                   [](int v) { c.mouse_capture = v; }, ini("MouseCapture"));
#endif
        add_choice(r, "touch", "触控按键显示/隐藏", c.touch_controls,
                   {tr("Auto"), tr("On"), tr("Off")},
                   [](int v) { c.touch_controls = v; }, ini("Controls"));
        add_choice(r, "touch.hud", "Move the HUD for touch",
                   c.touch_hud,
                   {tr("HUD Off"), tr("HUD On"), tr("6-slot bar"), tr("Item wheel"), tr("6-slot bar + wheel")},
                   [](int v) { c.touch_hud = v; },
                   ini("MoveHUD"));
        add_bool(r, "touch.vibration", "Vibrate on touch", &c.touch_vibration, ini("Vibration"));
        header(r, "vibration.header", "震动");
        add_bool(r, "phone.rumble", "游戏原生震动", &c.phone_rumble, ini("PhoneRumble"));
        if (c.phone_rumble)
            add_bool(r, "vibration.roar", "怪物吼叫震动", &c.monster_roar_vibration, ini("MonsterRoarVibration"));
        add_bool(r, "vibration.monster_attack_vibration", "Monster attack warning vibration", &c.monster_attack_vibration, ini("MonsterAttackVibration"));
        add_bool(r, "vibration.weapon_extra_vibration", "Extra weapon vibration", &c.weapon_extra_vibration, ini("WeaponExtraVibration"));
        add_bool(r, "vibration.vibration_to_gamepad", "Route phone vibration to controller", &c.vibration_to_gamepad, ini("VibrationToGamepad"));
        action(r, "vibration.strength", "震动强度（%）", [] {
            s.vibrationOpen = !s.vibrationOpen;
            s.revealVibration = s.vibrationOpen;
        });
        r.back().value = s.vibrationOpen ? "收起" : "展开";
        r.back().help = "分别调整四类震动。100% 为原始强度，0% 关闭该类震动。";
        if (s.vibrationOpen) {
            auto strengthRow = [&](const char *id, const char *title, int *value, const char *help) {
                number(r, id, title, value, 0, 200, 1);
                r.back().strength = value;
                r.back().help = help;
            };
            strengthRow("vibration.game", "游戏原生震动强度", &c.vibration_strength,
                        "调整游戏原生震动的强度。");
            strengthRow("vibration.touch", "触控震动强度（%）", &c.touch_vibration_strength,
                        "调整点按、滑动、长按和聊天按钮拖动提示的震动强度。");
            strengthRow("vibration.monster", "怪物攻击预警震动强度", &c.monster_vibration_strength,
                        "调整怪物攻击和轰龙吼叫预警的震动强度。");
            strengthRow("vibration.weapon", "武器优化补充震动强度", &c.weapon_vibration_strength,
                        "调整大剑、太刀、长枪和重弩的补充震动强度。");
        }
#ifndef __ANDROID__
        action(r, "keybinds", tr("Keybinds"), []() { push(View::Keybinds, "bind.0"); });
        r.back().help = tr("The keys and mouse buttons for the Switch controller's buttons, for moving and for the item bar, and the chat key.");
        action(r, "actions", tr("Game actions"), []() { push(View::Actions, "act.enable"); });
        r.back().help = tr("Rebind the game itself: every action of a hunt, of the town and of the menus on the controller button, key or mouse button you choose, also per weapon, with the controller or the keyboard drawn beside the list. The keys for moving, the item bar and chat are there too (Keys). Off by default.");
        add_bool(r, "menu.chord", "Plus + Minus opens this menu", &c.menu_chord, ini("MenuChord"));
        r.back().help = tr("Pressing Plus and Minus together (Start + Back on a controller) opens this menu. Turn it off to keep that combination for the game or a cheat, for example when you play with a keyboard and mouse. F1 still opens the menu.");
#endif
        action(r, "kbm.settings747", "键鼠", [] { push(View::KeyboardMouse747, "kbm.prompts"); });
        break;
    case 3:
        action(r, "yuzu", "房间大厅（yuzu/eden）", []() {
            if(network_backend()!=0) { push(View::Yuzu,"net.activate"); return; }
            s.inline_field = 0;
            // Reuse the nickname only if it was accepted earlier during THIS process. The flag lives in
            // memory and is cleared when the app restarts, so an ini-stored old name never skips the
            // nickname page after a fresh launch; a missing/invalid name always opens the keyboard.
            if (s.yuzu_session_nick) {
                s.origins.clear();
                s.view = View::Yuzu;
                focus("yuzu.refresh");
                s.restore_scroll = true;
                s.scroll = 0;
            } else {
                open_nick_keyboard();
            }
            yuzu_lobby_refresh(s.draft.yuzu_lobby);
        });
        r.back().help = tr("Set your nickname first, then browse public rooms, refresh the list, or join a host directly.");
        action(r,"net.recomp","Recomp联机",[](){push(View::NetworkRecomp,"net.activate");});
        add_bool(r,"clean570","进无密码集会所自动关闭自己mod和金手指",&c.clean_join570,ini("CleanOpenHubJoin"));
        r.back().help="加入无密码集会所前暂停金手指，离开后恢复。已加载的模组会保存为关闭，需要手动重启游戏再加入。不会回滚已改变的道具、金钱等数据。";
        add_bool(r,"autokick","无密码集会所自动踢出异常玩家（Recomp）",&c.ldn_autokick,ini("OpenHubAutokick"));
        r.back().help="仅自己创建的无密码 Recomp 集会所生效。检测房主端不存在的武器类别、狩猎风格或招式，踢出后限制重新加入 5 分钟。不能识别所有模组或金手指。";
        add_bool(r, "livejoin.allow", "允许他人/自己 加入正在进行中的任务", &c.allow_live_join, ini("AllowLiveJoin"));
        r.back().help="关闭后不能申请加入正在进行中的任务，也不接受他人中途加入自己的任务；已进入任务的玩家继续正常联机。修改后保存生效。";
        action(r, "livejoin.join", "加入正在进行中的任务", []() { quest_live_join_request(); }, c.allow_live_join != 0);
        r.back().help="支持Yuzu/eden和Recomp联机，最多四人。其他玩家先出发后，在同一集会所中点击加入；多人加入时请依次操作，等前一人进图后再加入下一人。";
        break;
    case 4: {
        const char *per_quest =
            tr("HP multipliers for single quests, by their quest ID: in those quests they are used instead of the ones above.");
        header(r, "hub.header", tr("Hub"));
        add_bool(r, "village", "Village quests in Hub", &c.village_in_hub, ini("VillageQuestsInHub"));
        add_bool(r, "sync", "Sync small monsters", &c.sync_small_monsters, ini("SyncSmallMonsters"));

        add_bool(r, "lagcomp", "Lag compensation (experimental)", &c.lag_compensation, ini("LagCompensation"));
        add_bool(r, "deviant", "Deviant quests count for all", &c.share_deviant, ini("ShareDeviantCredit"));
        add_bool(r, "urgent", "Urgent quests count for all", &c.share_urgent, ini("ShareUrgentCredit"));
        header(r, "hp.header", tr("Monster HP Scaling"));
        for (int i = 0; i < 4; i++)
            number(r, "hp." + std::to_string(i), std::to_string(i + 1) + " " + tr(i == 0 ? "Hunter" : "Hunters"), &c.hp.scale[i],
                   lo("1Player"), hi("1Player"), .05f, ini("1Player"));
        number(r, "hp.village", tr("Village quests in Hub"), &c.hp.village, lo("HubHP"), hi("HubHP"), .05f,
               ini("HubHP"));
#ifndef __ANDROID__  // (a phone: not worth a row)
        action(r, "hp.advanced", tr("Per-quest overrides"), []() { s.advanced = !s.advanced; });
        r.back().help = per_quest;
        if (s.advanced) {
            for (int i = 0; i < c.hp.quests; i++) {
                auto id = quest_id(i);
                add_number(
                    r, id, tr("Quest ID"), [i]() { return (double)s.draft.hp.quest[i].quest; },
                    [i](double v) { s.draft.hp.quest[i].quest = (uint32_t)v; }, 1, 4294967295., 1, true, ini("1Player"),
                    [i](double v, std::string &e) {
                        for (int j = 0; j < s.draft.hp.quests; j++)
                            if (j != i && s.draft.hp.quest[j].quest == (uint32_t)v) {
                                e = tr("Duplicate quest ID.");
                                return false;
                            }
                        return true;
                    });
                for (int n = 0; n < 4; n++)
                    number(r, id + "." + std::to_string(n), std::to_string(n + 1) + " " + tr(n == 0 ? "Hunter" : "Hunters"),
                           &c.hp.quest[i].scale[n], HP_SCALE_MIN, HP_SCALE_MAX, .05f, ini("1Player"));
                action(r, id + ".remove", tr("Remove quest"), [i]() {
                    for (int j = i; j < s.draft.hp.quests - 1; j++) {
                        s.draft.hp.quest[j] = s.draft.hp.quest[j + 1];
                        s.quest_keys[j] = s.quest_keys[j + 1];
                    }
                    --s.draft.hp.quests;
                    focus(i < s.draft.hp.quests ? quest_id(i) : "hp.add");
                });
            }
            action(
                r, "hp.add", tr("Add quest"),
                []() {
                    auto &hp = s.draft.hp;
                    uint32_t q = 1;
                    bool exists;
                    do {
                        exists = false;
                        for (int i = 0; i < hp.quests; i++)
                            if (hp.quest[i].quest == q) {
                                exists = true;
                                ++q;
                                break;
                            }
                    } while (exists);
                    int i = hp.quests++;
                    hp.quest[i].quest = q;
                    for (float &v : hp.quest[i].scale)
                        v = 1;
                    s.quest_keys[i] = s.next_quest_key++;
                    focus(quest_id(i));
                },
                c.hp.quests < HP_QUESTS_MAX);
        }
        for (auto &row : r)
            if (!row.id.compare(0, 6, "quest.") || row.id == "hp.add")
                row.help = per_quest;
#endif
        break;
    }
    case MODS_PAGE:
        mods_rows(r);
        break;
    case CHEATS_PAGE:
        cheat_rows(r);
        break;
    case APP_PAGE:
#ifndef __ANDROID__
        action(r, "cloud", tr("Cloud saves"), []() { cloud_prepare(); push(View::Cloud, "cloud.back"); });
#endif
        add_choice(r, "language", "Language", c.language, {"English", "Español", "中文"},
                   [](int v) { c.language = v; }, ini("Language"));
#ifndef __ANDROID__  // (a phone: not worth a row)
        add_choice(r, "theme", "Menu theme", c.menu_theme, {tr("Gold"), tr("Blue"), tr("Hunter")},
                   [](int v) { c.menu_theme = v; }, ini("Theme"));
#endif
        number(r, "scale", "Interface scale (%)", &c.menu_scale, (int)lo("MenuScale"), (int)hi("MenuScale"), 10, ini("MenuScale"));
        add_bool(r, "pause.bg", "Pause in the background", &c.pause_background, ini("PauseInBackground"));
#ifndef __ANDROID__  // (a phone: not worth a row)
        add_bool(r, "confirm.exit", "Confirm exit", &c.confirm_exit, ini("ConfirmExit"));
#endif
#ifndef __ANDROID__  // (the PC build's updater)
        add_choice(r, "updates", "Updates", c.updates, {tr("Ask"), tr("Auto"), tr("Off")},
                   [](int v) { c.updates = v; }, ini("Updates"));
#endif
        add_bool(r, "bonus", "Bonus content", &c.bonus_content, ini("BonusContent"));
#ifndef __ANDROID__  // (Android: its own tab's Save folder)
        header(r, "save.header", tr("Save data"));
        text(r, "save.location", "Save folder", c.save_location, sizeof c.save_location,
             *c.save_location ? c.save_location : tr("Default folder"), ini("SaveLocation"));
        r.back().help = tr("Where the save is kept (the folder that holds save_0), for example on another drive or in a folder you sync. Type a path, or use Choose folder. Press Save, then restart the game. Your current save is not moved: copy the save_0 folder there first.");
        action(r, "save.location.pick", tr("Choose folder"), []() { ui_request_import(4); });
        r.back().help = tr("Opens your system's folder picker to choose the save folder.");
        action(r, "save.location.reset", tr("Use the default folder"), []() { s.draft.save_location[0] = 0; },
               *c.save_location != 0);
        r.back().help = tr("Keeps the save in the default folder again (%APPDATA%\\MHGURecomp\\save on Windows, ~/.local/share/MHGURecomp/save on Linux) after Save and a restart. The save in the other folder is left where it is.");
#endif
#ifdef __ANDROID__
        header(r, "files.header", tr("App files"));
        {
            const char *files = android_files_folder(), *problem = android_files_folder_problem();
            action(r, "files.folder", tr("Files folder"), []() { ui_request_import(3); });
            r.back().value = *files ? files : *problem ? tr("App folder (chosen folder not usable)") : tr("App folder (default)");
            r.back().help = std::string(tr("Keeps the app's files (settings, save, mods, cheats, screenshots, log.txt) in a folder you choose, so you can open them with this device's file managers: the app's own folder, in Android/data, can't be opened by them. The app copies its files there (it asks before replacing older files already there) and closes; start it again. The game files are used where they are. Android asks for \"All files access\".")) +
                            (*problem ? std::string("\n\n") + tr("The chosen files folder cannot be used. Check All files access, whether the folder was moved or deleted, and whether its drive or SD card is connected.") : std::string());
            action(r, "files.folder.reset", tr("Use the app's folder"), []() { ui_request_import(4); }, *files != 0 || *problem != 0);
            r.back().help = tr("Keeps the app's files in its own folder again: they are copied back (it asks before replacing older files already there) and the app closes. The files in the chosen folder are left where they are.");
        }
        action(r, "game.folder", tr("Game folder"), []() { ui_request_game_folder(); });
        r.back().help = tr("Where the game's exefs and romfs are read from. A new folder is used the next time the game starts.");
        action(r, "cloud", "坚果云云存档", []() { ui_request_cloud(); });
        action(r, "save.import", tr("Import save"), []() { ui_request_save_import(); });
        r.back().help = tr("Brings your save from an emulator or another device. It replaces the characters on this device, and the current save is kept in a copy.");
        action(r, "save.export", tr("Export save"), []() { ui_request_save_export(); });
        r.back().help = tr("Copies your save to a folder you choose, to take it to an emulator or another device.");
        action(r, "log.share", tr("Share log"), []() { ui_request_share_log(); });
        r.back().help = tr("Sends the game's log to the app you choose, for whoever is helping you with a problem.");
        action(r, "log.graphics", tr("Record graphics diagnostic"), []() { vk_trace_request(); });
        r.back().help = tr("Close Settings to record rendering state for six game frames, then use Share log. Recording stops automatically.");

        action(r, "licenses", tr("Licenses"), []() { ui_request_licenses(); });
#endif
        if (!touch_ui()) {  // (the phone's menu fills the screen: nothing to move)
            action(r, "detach", tr(s.floating ? "Attach menu" : "Detach menu"), []() {
                s.floating = !s.floating;
                if (!s.floating)
                    s.custom_size = ImVec2(0, 0);
            });
            r.back().help =
                tr(s.floating
                       ? "Puts the menu back at the top of the screen, at its usual size."
                       : "Lets the menu go anywhere on the screen: use Move menu, or drag its tabs with the mouse. Its bottom right corner sizes it.");
        }
        if (s.floating && !touch_ui())
            action(r, "move", tr("Move menu"), []() {
                auto *w = ImGui::GetCurrentWindow();
                s.move_start = s.move_position = w->Pos;
                push(View::Move, "move.accept");
            });
        action(r, "restart", tr("Restart"), []() { push(View::Restart, "dialog.cancel"); });
        action(r, "exit", tr("Exit game"), []() { push(View::Exit, "dialog.cancel"); });
        action(r, "format", tr("Format"), []() { push(View::Format, "dialog.cancel"); });
        r.back().warn = true;
        r.back().help = tr("Restores every setting to its default and clears the shader cache and debug files. Your save and the game's resource files are kept. The game restarts afterwards.");
        break;
    }
    if (!touch_ui() || SDL_HasGamepad())  // (a finger has the header's Save; a controller can't reach that one)
        action(r, "save", tr("Save"), []() { s.command = Command::Save; }, dirty());
    action(r, "reset", tr("Reset this tab"), []() { push(View::Reset, "dialog.cancel"); });
    return r;
}
bool save() {
    if(naming592 && s.view==View::Keyboard){accept_keyboard();return false;}
    if(s.view==View::Pick592){
        if(pick592.members.empty() && current592<0){s.error="请先选择成员";return false;}
        if(pick592.mod)sortMods592(pick592);
        commit592();changed592=true;
        pop();if(s.view==View::Group592)pop();
    }
    if (pending_text()) {
        std::string error;
        if (!s.keyboard.commit(s.keyboard.buffer, error)) {
            while (s.view != View::Keyboard && !s.origins.empty())
                pop();
            s.error = error;
            return false;
        }
        s.keyboard.original = s.keyboard.buffer;
    }
    Config persisted = s.draft;
    int editor_show[TB_COUNT] = {};
    if (touch_buttons_from_editor) {
        const Config global = config_editable();
        for (int i = 0; i < TB_COUNT; ++i) {
            editor_show[i] = s.draft.touch_show[i];
            // Visibility edited under a weapon preset belongs to its layout file,
            // never to the shared [Touch] Show* defaults.
            persisted.touch_show[i] = global.touch_show[i];
        }
    }
    char error[512];
    if (!config_save(&persisted, error, sizeof error)) {
        SDL_Log("[panel] save: config_save rejected: %s\n", error);
        s.error = settings_text(s.draft.language, error);
        return false;
    }
    if (touch_buttons_from_editor) {
        for (int i = 0; i < TB_COUNT; ++i) {
            if (!touch_editor_show_set(i, editor_show[i])) {
                s.error = tr("Could not save the current layout's button visibility.");
                return false;
            }
        }
        if (!touch_editor_show_commit()) {
            s.error = tr("Could not save the current layout's button visibility.");
            return false;
        }
        if (!touch_editor_config_stage(&s.draft)) {
            s.error = tr("Could not save the current layout's combined buttons.");
            return false;
        }
        memcpy(s.draft.touch_show, persisted.touch_show, sizeof s.draft.touch_show);
        copy_touch_editor_combo_fields(s.draft, persisted);
    }
    if (mods_dirty()) {
        if (!mods_save_order(mods.draft.data(), (int)mods.draft.size(), error, sizeof error)) {
            SDL_Log("[panel] save: mods_save_order failed: %s\n", error);
            s.error = settings_text(s.draft.language, error);
            return false;
        }
        mods.saved = mods.draft;
    }
    if (cheats_dirty()) {
        std::unique_ptr<bool[]> on(new bool[cheat_tab.draft.size() + 1]);
        for (size_t i = 0; i < cheat_tab.draft.size(); ++i)
            on[i] = cheat_tab.draft[i] != 0;
        if (!cheats_set(on.get(), (int)cheat_tab.draft.size(), error, sizeof error)) {
            SDL_Log("[panel] save: cheats_set failed: %s\n", error);
            s.error = settings_text(s.draft.language, error);
            return false;
        }
        cheat_tab.saved = cheat_tab.draft;
    }
    if (actions_dirty()) {
        if (!acts().draft.layout) acts().draft.layout = acts().layout;  // (what was shown stays: bindings must not turn Simple into Advanced)
        // (after config_save: it keeps the [Actions*] lines it finds, these replace them)
        char path[1100];
        config_path(path, sizeof path);
        if (!act_save(path, &acts().draft)) {
            s.error = tr("Could not save the game actions.");
            return false;
        }
        act_use_profile(&acts().draft);  // in use from the next frame
        input_view_apply();
        acts().saved = acts().draft;
    }
    if(changed592){
        if(!persist592()){s.error="分组文件保存失败，请重试";return false;}
        changed592=false;
    }
    previous566=g_config.swap_screens;
    g_config.second_display=s.draft.second_display;
    g_config.bottom_background=s.draft.bottom_background;
    SDL_strlcpy(g_config.bottom_panels,s.draft.bottom_panels,sizeof g_config.bottom_panels);
    SDL_strlcpy(g_config.bottom_wallpaper,s.draft.bottom_wallpaper,sizeof g_config.bottom_wallpaper);
    g_config.swap_screens=s.draft.swap_screens;
    config_second_display_request();
    s.saved = s.draft;
    if (rm_ui_dirty() && rm_ui_save() != 0) {
        s.error = rm_ui_last_error();
        return false;
    }
    SDL_Log("[panel] save: OK; equal=%d mods_dirty=%d cheats_dirty=%d\n",
            equal(s.draft, s.saved), mods_dirty(), cheats_dirty());
    s.saved_notice = true;
    s.error.clear();
    if (acts().layout == ACT_LAYOUT_SIMPLE && acts().draft.enable) {  // (saved all the same: the player may mean it)
        std::string names;
        for (int d = 0; d < 2; d++) {
            uint64_t which = 0;
            act_rows_unset(&acts().draft, d, &which);
            for (int i = 0; i < act_row_count(); i++)
                if ((which >> i & 1) && (act_row(i)->head == ACT_MENU_CONFIRM || act_row(i)->head == ACT_MENU_CANCEL))
                    names += (names.empty() ? "" : ", ") + std::string(tr(act_row(i)->label)) + " (" + scheme_name(d) + ")";
        }
        if (!names.empty())
            s.error = fmt("Saved. Not set: %s. The menus cannot be used or left with the scheme that has it unset.", names.c_str());
    }
    if(previous566!=g_config.swap_screens && g_config.second_display && config_second_display_available()){
        swapUntil566=SDL_GetTicks()+15000;
        if(s.view==View::CloseChanges)pop();
        push(View::Keep566,"swap.back");
        return false;
    }
    return true;
}
// Which of the game's buttons are on the screen, and the player's own
const char *const TB_TITLES[TB_COUNT] = {"Attacks", "Dodge (B)", "Aim (R)", "Sheathe (Y)", "Game menu (+)", "Minus (-)", "D-pad",
                                         "L", "ZL", "ZR", "Left stick click (L3)", "Right stick click (R3)", "Movement stick",
                                         "Layout for bows and bowguns", "Fire / shoot", "Reload / melee", "Aim",
                                         "Crouching fire / coating", "Ammo arrows", "Item arrows", "ZL in menus", "ZR in menus", "Right stick + hold R", "齿轮触控按钮在手柄连接后显示", "显示隐藏所有触控按键（手柄图标）", "狩技", "右摇杆"};
const char *const TB_KEYS[TB_COUNT] = {"ShowAttacks", "ShowDodge", "ShowGuard", "ShowSheathe", "ShowPlus", "ShowMinus", "ShowDpad",
                                       "ShowL", "ShowZL", "ShowZR", "ShowL3", "ShowR3", "ShowStick", "ShowRanged", "ShowFire",
                                       "ShowSecond", "ShowAim", "ShowRangedSpecial", "ShowAmmo", "ShowItemArrows", "ShowMenuZL",
                                       "ShowMenuZR", "ShowRightStickR", "ShowGearWithPad", "ShowPadIcon", "ShowArtsPanel", "ShowRightStick"};
int s_combo;  // the combined button being edited in the universal layout
void set_touch_combo(int index, uint32_t mask) {
    char value[128];
    const int profile = touch_buttons_combo_profile;
    ordered_combo_edit(s.draft.touch_weapon_combo[profile][index],mask,value,sizeof value);
    char *binding = s.draft.touch_weapon_combo[profile][index];
    size_t capacity = sizeof s.draft.touch_weapon_combo[profile][index];
    if (strlen(value) >= capacity) {
        s.error = tr("This combination is too long. Remove a button before adding another.");
        return;
    }
    SDL_strlcpy(binding, value, capacity);
    s.error.clear();
}
void touch_button_rows(std::vector<Row> &r, bool *open) {
    Config &c = s.draft;
    if (!touch_buttons_from_editor) touch_buttons_combo_profile = TOUCH_UNIVERSAL_PROFILE;
    const int profile = touch_buttons_from_editor ? touch_buttons_combo_profile : TOUCH_UNIVERSAL_PROFILE;
    header(r, "tb.head", tr("Buttons on the screen"));
    for (int i = 0; i < TB_COUNT; i++) {
        if ((i >= TB_RANGED && i <= TB_AMMO) || i == TB_MENU_ZL || i == TB_MENU_ZR) continue;
        if (i == TB_RSTICK_R) {
            const std::string id = "tb." + std::to_string(i);
            add_choice(r, id.c_str(), TB_TITLES[i], c.touch_show[i], {tr("Auto"), tr("On"), tr("Off")},
                       [i](int value) { s.draft.touch_show[i] = value; }, ini(TB_KEYS[i]));
            r.back().help = tr("Auto hides the combined stick for all weapons. Select On to show it during quests.");
            continue;
        }
        add_bool(r, ("tb." + std::to_string(i)).c_str(), TB_TITLES[i], &c.touch_show[i], nullptr);
        r.back().key = TB_KEYS[i];
        if(i==TB_PAD_ICON)r.back().help="显示用于切换虚拟按键的手柄图标。拖动后松手可吸附到最近的屏幕边缘，闲置 10 秒后会收起，轻点露出的部分重新展开。";
        if(i==TB_GEAR_PAD)r.back().help="连接实体手柄时仍显示齿轮入口。点按打开设置，长按进入触控编辑。拖到任一边缘后会沿该边自动收起。";
    }
    if (touch_buttons_from_editor) {
        Row seam;
        seam.id = "tb.attack_seam";
        seam.title = "X+A小圆点";
        seam.value = tr(touch_editor_seam_get() ? "On" : "Off");
        seam.toggle = touch_editor_seam_get() ? 1 : 0;
        seam.toggle_action = []() { touch_editor_seam_set(!touch_editor_seam_get()); };
        seam.activate = seam.toggle_action;
        seam.help = tr("Show or hide the small X+A combined button between A and X for this weapon preset.");
        r.push_back(std::move(seam));
    }
    header(r, "tc.head", tr("Combined buttons"));
    for (int k = 0; k < TOUCH_COMBOS; k++) {
        const char *name = c.touch_combo_name[k];
        action(r, "tc." + std::to_string(k), name[strspn(name, " \t")] ? name : fmt("Button %d", k + 1), [k]() {
            s_combo = k;
            push(View::ComboEdit, "ce.name");
        });
        r.back().value = c.touch_weapon_combo[profile][k][0] ? c.touch_weapon_combo[profile][k] : tr("Empty");
        r.back().help = tr("The universal layout has six combined buttons. A template saves each button's combination, controller binding and name.");
    }
    action(r, "tb.back", tr("Back to touch layout"), [open]() {
        if (touch_buttons_from_editor) {
            finish_editor_touch_buttons(open);
            if (s.error.empty()) *open = false;
        } else pop();
    });
}
#include "gesture_picker667.inc"
static void gestureRows556(std::vector<Row> &r){
    action(r, "gesture-help", s.gestureBoardHelp ? "关闭说明" : "？", []() {
        s.gestureBoardHelp = !s.gestureBoardHelp;
        focus("gesture-help");
    });
    if (s.gestureBoardHelp) return;
    static const char *labels[]={"拔刀时X蓝圈内","拔刀时X蓝圈外","拔刀时A蓝圈内","拔刀时A蓝圈外",
        "收刀时X蓝圈内","收刀时X蓝圈外","收刀时A蓝圈内","收刀时A蓝圈外","左划动半弧圈","右划动半弧圈",
        "拔刀时Y蓝圈内","拔刀时Y蓝圈外","收刀时Y蓝圈内","收刀时Y蓝圈外"};
    for(int i:{0,1,2,3,10,11,4,5,6,7,12,13,8,9}){
        const std::string id="gesture."+std::to_string(i);
        swipeChoice561(r,id.c_str(),labels[i],s.draft.gesture556[i],i,
            [i](int value){s.draft.gesture556[i]=value;});
    }
}
void set_touch_icon_choice(int choice);
#include "range_menu598.inc"
static void rangedAimRows669(std::vector<Row> &r) {
    Config &c=s.draft;
    add_bool(r,"tf.three565","远程R三指模式",&c.ranged_three565);
    r.back().help="使用远程武器时，按住 R 的手指只负责按键。用另一根手指划动按键外的空白区域调整准心。";
    add_bool(r,"tf.point611","指哪打哪",&c.point611,ini("PointAim"));
    r.back().help="远程武器拔出并长按 R 进入瞄准后，轻点画面空白处将准心转向该位置。不会自动射击。死锁时转动范围受目标位置限制。";
    add_bool(r,"tf.gyro611","瞄准时陀螺仪",&c.gyro611,ini("GyroAim"));
    r.back().help="长按 R 瞄准时，轻转手机微调视角。松开 R 后停止读取陀螺仪。需要设备配备陀螺仪。";
    if(c.gyro611){
        add_bool(r,"tf.reverse613","瞄准时陀螺仪X轴相反",&c.gyro_reverse613,ini("GyroReverse"));
        r.back().help="仅反转陀螺仪的水平方向。关闭时使用默认方向。此设置随当前武器触控布局保存。";
        add_bool(r,"tf.gyro_y614","瞄准时陀螺仪Y轴相反",&c.gyro_y614,ini("GyroReverseY"));
        r.back().help="仅反转陀螺仪的垂直方向，和 X 轴反向可独立设置。";
        number(r,"tf.gain611","瞄准时陀螺仪灵敏度",&c.gyro_gain611,.1f,5.f,.1f,ini("GyroGain"));
        r.back().help="用减号和加号调整手机转动对准心的影响。默认 1.0，每次调整 0.1，范围 0.1 到 5.0。";
    }
    number(r, "tf.scope_y", "远程武器腰射瞄准灵敏度Y轴", &c.scope_speed_y, .1f, 5.f, .1f, ini("RangedAimSpeedY"));
    number(r, "tf.scope_x", "远程武器腰射瞄准灵敏度X轴", &c.scope_speed_x, .1f, 5.f, .1f, ini("RangedAimSpeedX"));
    action(r,"ranged.back",tr("Back"),[](){pop();});
}
void touch_functions_rows(std::vector<Row> &r, bool *open) {
    Config &c = s.draft;
    std::vector<Row> controls;
    {
    auto &r = controls;
    add_bool(r, "tf.normal_gyro", "常态陀螺仪", &c.normal_gyro, ini("NormalGyro"));
    if (c.normal_gyro) {
        add_bool(r, "tf.normal_gyro_x", "常态陀螺仪X轴相反", &c.normal_gyro_x, ini("NormalGyroReverseX"));
        add_bool(r, "tf.normal_gyro_y", "常态陀螺仪Y轴相反", &c.normal_gyro_y, ini("NormalGyroReverseY"));
        number(r, "tf.normal_gyro_gain", "常态陀螺仪灵敏度", &c.normal_gyro_gain, .1f, 5.f, .1f, ini("NormalGyroGain"));
    }
    // Display order is independent of persisted enum values: existing presets keep their behavior.
    const int drag_order[] = {TOUCH_DRAG_RADIUS, TOUCH_DRAG_ADAPTIVE, TOUCH_DRAG_COMBO_WINDOW, TOUCH_DRAG_HOLD_COMBO,
                              TOUCH_DRAG_CAMERA, TOUCH_DRAG_DISABLED};
    int drag_selection = 0;
    for (int i = 0; i < 6; ++i) if (drag_order[i] == c.touch_button_camera) drag_selection = i;
    add_choice(r, "tf.button_camera", "按键划动", drag_selection,
               {"超范围划动组合键", "自适应划动组合键", "划动组合键", "按住某键划动组合键", "拖动屏幕（拖不动R准心，远程有需求可以选）", "关闭"},
               [](int value) {
                   const int values[] = {TOUCH_DRAG_RADIUS, TOUCH_DRAG_ADAPTIVE, TOUCH_DRAG_COMBO_WINDOW, TOUCH_DRAG_HOLD_COMBO,
                                         TOUCH_DRAG_CAMERA, TOUCH_DRAG_DISABLED};
                   if (value >= 0 && value < 6) s.draft.touch_button_camera = values[value];
               }, nullptr);
    r.back().help = "长按 X 或 A 超过 400 毫秒再滑出键面，蓝圈内松手时保留原键并叠加内圈动作。长按 Y 后滑出键面先释放 Y。立即触发的动作一经执行无法撤回。勇气纳刀使用拔刀设置。勇气纳刀输入先按 Y 再接招。预输入等待动作窗口开放，只发送按键。左右均设为连续划动时，可不松手往返触发。";
    {
        action(r,"tf.gestures","超范围划动组合键按键设置",[](){push(View::Gesture556,"gesture.0");}, c.touch_button_camera==TOUCH_DRAG_RADIUS);
        r.back().help="设置拔刀、收刀时 X、A、Y 的圈内外动作，以及半弧圈的左右划动。";
    }
    add_choice(r, "tf.combo_window", "组合输入宽限时间", c.combo_window,
               {tr("Lenient"), tr("Strict")}, [](int v) { s.draft.combo_window = v; }, ini("ComboInputWindow"));
    add_bool(r, "tf.floating", "浮动左摇杆", &c.touch_floating, ini("FloatingStick"));
    r.back().help = tr("On: the left stick appears where your finger lands. Off: it stays at the saved position.");
    add_bool(r, "tf.simultaneous", "组合键同时输入", &c.touch_combo_simultaneous, ini("ComboSimultaneous"));
    add_bool(r, "tf.auto_run", "拉满摇杆自动跑步", &c.touch_auto_r, ini("AutoR"));
    action(r,"tf.ranged669","远程瞄准相关",[](){push(View::RangedAim669,"tf.three565");});
    swipeChoice561(r,"tf.edge_btn","右侧滑按键",c.edge_swipe?c.edge_button:SW_OFF556,-1,
        [](int v){s.draft.edge_button=v;s.draft.edge_swipe=v!=SW_OFF556;},ini("RightEdgeButton"));
    r.back().help="从右侧边缘向左划动。持续按再次触发时松开。连发在保持触发时按20毫秒间隔重复按下所选按键，松手立即停止；游戏识别次数受输入采样及动作窗口限制。";
    swipeChoice561(r,"tf.left_edge_btn","左侧滑按键",c.left_edge_swipe?c.left_edge_button:SW_OFF556,-1,
        [](int v){s.draft.left_edge_button=v;s.draft.left_edge_swipe=v!=SW_OFF556;},ini("LeftEdgeButton"));
    r.back().help="从左侧边缘向右划动。持续按再次触发时松开。连发在保持触发时按20毫秒间隔重复按下所选按键，松手立即停止；游戏识别次数受输入采样及动作窗口限制。";
    add_choice(r, "tf.lock", "锁定目标", c.lock_on,
               {"关闭", "死锁", "原生自动锁定"}, [](int value){s.draft.lock_on=value;}, ini("LockOn"));
    r.back().help = "点击怪物图标锁定，点击同一只取消，点击另一只切换。死锁：长按 R 瞄准时保留相对怪物的偏移，退出瞄准后回正。原生自动锁定：镜头自由，目标移动结束后自动触发一次 L 回正。关闭：停用自动锁定。";
    add_choice(r, "tf.camera_tap_l", "点击屏幕触发L切视角", c.camera_tap_l,
               {"关闭", "单击", "双击"}, [](int value){s.draft.camera_tap_l=value;}, ini("CameraTapL"));
    swipeChoice561(r,"tf.volup614","音量+键",c.volume614[0],-1,
        [](int v){s.draft.volume614[0]=v;},ini("VolumeUpAction"));
    r.back().help="默认关闭，保留手机调节音量。设为动作后在游戏中代替对应按键，长按保持按键，重复系统按键事件不会重复切换。选项与左侧侧滑相同。连发在保持触发时按20毫秒间隔重复按下所选按键，松手立即停止；游戏识别次数受输入采样及动作窗口限制。";
    swipeChoice561(r,"tf.voldown614","音量-键",c.volume614[1],-1,
        [](int v){s.draft.volume614[1]=v;},ini("VolumeDownAction"));
    r.back().help="与音量+键独立设置。关闭时仍可正常调节手机音量。连发在保持触发时按20毫秒间隔重复按下所选按键，松手立即停止；游戏识别次数受输入采样及动作窗口限制。";
    number(r, "tf.camera_speed", "触控视角速度", &c.touch_camera,
           lo("CameraSpeed"), hi("CameraSpeed"), .05f, ini("CameraSpeed"));
    rangeEntry598(r);
    action(r, "tf.icons", "触控按键图标", []() { push(View::TouchIcons, "range598"); });
    r.back().help = tr("为各个触控按键和组合键选择默认图标、内置图标或自定义图片；修改暂存到当前武器布局，由自定义触控按键页面统一保存或取消。");
    }
    auto append = [&](const char *id) {
        auto row = std::find_if(controls.begin(), controls.end(), [&](const Row &item) { return item.id == id; });
        if (row != controls.end()) r.push_back(std::move(*row));
    };
    header(r, "tf.view_section", "视角相关");
    for (const char *id : {"tf.lock", "tf.camera_tap_l", "tf.ranged669", "tf.camera_speed",
                           "tf.normal_gyro", "tf.normal_gyro_x", "tf.normal_gyro_y", "tf.normal_gyro_gain"})
        append(id);
    header(r, "tf.key_section", "按键相关");
    for (const char *id : {"tf.button_camera", "tf.gestures", "tf.left_edge_btn", "tf.edge_btn",
                           "tf.volup614", "tf.voldown614", "tf.floating", "tf.auto_run",
                           "tf.combo_window", "tf.simultaneous", "tf.icons", "range598"})
        append(id);
    action(r, "tf.back", "返回自定义触控按键", [open]() { finish_editor_touch_functions(open); });
}
void touch_template_rows(std::vector<Row> &r) {
    for (int i = 0; i < TOUCH_TEMPLATE_COUNT; i++) {
        action(r, "tp." + std::to_string(i), fmt("Template %d/40: %s", i + 1,
               touch_templates.valid[i] ? touch_templates.names[i].c_str() : tr("Empty")), [i]() { select_touch_template(i); });
        r.back().current = i == touch_templates.selected;
        r.back().help = tr("Open this slot to save the current layout. Empty slots can be saved immediately with their default name.");
    }
}
void touch_template_detail_rows(std::vector<Row> &r) {
    header(r, "tp.slot", fmt("Template %d/40: %s", touch_templates.selected + 1,
           touch_templates.valid[touch_templates.selected] ? touch_templates.names[touch_templates.selected].c_str() : tr("Empty")));
    if (!touch_templates.notice.empty()) header(r, "tp.notice", touch_templates.notice);
    action(r, "tp.name", tr("Template name"), []() {
        keyboard(tr("Template name"), touch_templates.name, TOUCH_TEMPLATE_NAME_MAX - 1,
                 [](const std::string &typed, std::string &error) {
            bool visible = false;
            for (unsigned char c : typed) {
                if (c < 32 || c == 127) { error = tr("Enter a template name on one line."); return false; }
                if (c != ' ') visible = true;
            }
            if (!visible || typed.size() >= TOUCH_TEMPLATE_NAME_MAX) { error = tr("Enter a template name on one line."); return false; }
            touch_templates.name = typed;
            return true;
        });
    });
    r.back().value = touch_templates.name;
    action(r, "tp.save", tr("Save current layout to this slot"), []() { request_touch_template(true); });
    r.back().help = tr("Saves positions, sizes, HUD offsets, icons and all six combined buttons, their controller bindings and names. Replacing an existing template asks for confirmation.");
    action(r, "tp.use", tr("Apply selected template"), []() { request_touch_template(false); },
           touch_templates.valid[touch_templates.selected]);
    r.back().help = tr("Restores this template's layout and combined buttons immediately. Unsaved settings must first be saved or discarded.");
    action(r, "tp.back", tr("Back"), []() { pop(); });
}
std::string touch_icon_button_title(int button) {
    if (button >= 16 && button < 16 + TOUCH_COMBOS) return fmt("Combined button %d", button - 15);
    return tr(touch_icon_button_name(button));
}
std::string touch_icon_value(int button) {
    int choice = 0;
    touch_icon_get(button, &choice, nullptr);
    return tr(choice == -1 ? "Custom image" : choice ? touch_icon_builtin_name(choice) : "Default icon");
}
void set_touch_icon_choice(int choice) {
    touch_icons.active = false;
    if (touch_icon_set(touch_icons.selected, choice, nullptr, touch_layout_generation())) {
        touch_icons.notice = touch_icons.selected==TOUCH_RANGE_ICON598?"蓝圈样式已更新 · "+rangeValue598(choice):tr("Icon saved to the current layout.");
        s.error.clear();
    } else s.error = tr("Could not save this icon. The previous icon was kept.");
}
void poll_touch_icon(bool open) {
    if (!open) touch_icons.active = false;
    char hash[TOUCH_ICON_HASH_SIZE] = {};
    int result = ui_take_touch_icon(hash);
    if (!result) return;
    bool apply = touch_icons.pending && touch_icons.active && open && s.view == View::TouchIconEdit &&
        touch_icons.selected == touch_icons.requested_button && touch_layout_generation() == touch_icons.generation;
    touch_icons.pending = touch_icons.active = false;
    if (!apply || result == -1) return;
    if (result == 1 && touch_icon_set(touch_icons.requested_button, -1, hash, touch_icons.generation)) {
        touch_icons.notice = touch_icons.selected==TOUCH_RANGE_ICON598?"蓝圈 PNG 已导入，返回触控编辑器查看效果。":tr("Icon saved to the current layout.");
        s.error.clear();
    } else s.error = tr("Could not import this image. The previous icon was kept.");
}
void touch_icon_rows(std::vector<Row> &r) {
    rangeEntry598(r);
    for (int i = 0; i < TOUCH_ICON_BUTTON_COUNT; ++i) {
        action(r, "ti." + std::to_string(i), touch_icon_button_title(i), [i]() {
            touch_icons.selected = i;
            touch_icons.notice.clear();
            push(View::TouchIconEdit, "ti.default");
        });
        r.back().value = touch_icon_value(i);
    }
    action(r, "ti.back", tr("Back"), []() { pop(); });
}
void touch_icon_edit_rows(std::vector<Row> &r) {
    const bool ring=touch_icons.selected==TOUCH_RANGE_ICON598;
    header(r, "ti.button", ring?"超范围划动蓝圈样式":touch_icon_button_title(touch_icons.selected));
    if (!touch_icons.notice.empty()) header(r, "ti.notice", touch_icons.notice);
    int choice = 0;
    touch_icon_get(touch_icons.selected, &choice, nullptr);
    action(r, "ti.default", ring?"恢复默认青蓝圈":tr("Default icon"), []() { set_touch_icon_choice(0); });
    r.back().current = choice == 0;
    if(ring)r.back().help="恢复原有青蓝色渐变和外沿。仅清除当前布局的蓝圈配色或图片选择，其他按键图标和划动动作不变。";
    bool picker_available = false;
#if defined(__ANDROID__) || defined(MHGU_TOUCH_ICON_PICKER_TEST)
    picker_available = true;
#endif
    action(r, "ti.import", ring?"从设备选择蓝圈 PNG":tr("Choose image from device"), []() {
        uint64_t generation = touch_layout_generation();
        if (!touch_icons.pending && ui_request_touch_icon()) {
            touch_icons.generation = generation;
            touch_icons.requested_button = touch_icons.selected;
            touch_icons.pending = touch_icons.active = true;
            touch_icons.notice.clear();
        } else s.error = tr("Could not open the image picker. The previous icon was kept.");
    }, picker_available && !touch_icons.pending);
    r.back().current = choice == -1;
    r.back().help = tr("Android image picker. Transparency and proportions are preserved. Images are limited to 16 MB and reduced to 128 pixels. Cancel or import failure keeps the previous icon.");
    if(ring){
        r.back().help="建议使用透明背景、中心镂空的正方形 PNG，把圆环画到图片边缘。图片按蓝圈直径等比缩放，保留原色和透明度，最长边缩至 128 像素。文件上限 16 MB。取消选择保留原样式，图片缺失时显示默认圈。";
        rangeColors598(r,choice);
    }else for (int i = 1; i <= touch_icon_builtin_count(); ++i) {
        action(r, "ti.builtin." + std::to_string(i), tr(touch_icon_builtin_name(i)), [i]() { set_touch_icon_choice(i); });
        r.back().current = choice == i;
    }
    action(r, "ti.back", tr("Back"), []() { pop(); });
}
void combo_rows(std::vector<Row> &r) {
    static const char *const NAMES[16] = {"A", "B", "X", "Y", "L3", "R3", "L", "R", "ZL", "ZR", "Plus", "Minus", "Left", "Up", "Right", "Down"};
    static const int ORDER[16] = {0, 1, 2, 3, 6, 7, 8, 9, 10, 11, 13, 15, 12, 14, 4, 5};  // (the face buttons first)
    Config &c = s.draft;
    int k = s_combo;
    const int profile = touch_buttons_from_editor ? touch_buttons_combo_profile : TOUCH_UNIVERSAL_PROFILE;
    const std::string name_key = "Combo" + std::to_string(k + 1) + "Name";
    const char *name = c.touch_combo_name[k];
    text(r, "ce.name", "Button name", c.touch_combo_name[k], sizeof c.touch_combo_name[k],
         name[strspn(name, " \t")] ? name : tr("Default"), name_key.c_str());
    r.back().help = tr("A custom name shown on this combined button. Leave it empty to show the button combination. Names are saved in custom templates.");
    uint32_t mask = config_combo_mask(c.touch_weapon_combo[profile][k]);
    for (int n = 0; n < 16; n++) {
        int b = ORDER[n];
        Row row;
        row.id = "ce." + std::to_string(n);
        row.title = tr(NAMES[b]);
        row.toggle = mask >> b & 1;
        row.activate = [k, b, mask]() { set_touch_combo(k, mask ^ 1u << b); };
        row.adjust = [k, b, mask](int d) { set_touch_combo(k, d > 0 ? mask | 1u << b : mask & ~(1u << b)); };
        r.push_back(std::move(row));
    }
    add_choice(r, "ce.pad", "Controller button", c.touch_weapon_combo_pad[profile][k],
               {tr("None"), "L3", "R3", tr("Minus"), tr("Guide"), tr("Misc"), tr("Paddle 1"), tr("Paddle 2"), tr("Paddle 3"), tr("Paddle 4"), tr("Touchpad")},
               [k, profile](int v) { s.draft.touch_weapon_combo_pad[profile][k] = v; });
    r.back().help = tr("That button of a controller does the same, and no longer does what it did.");
    action(r, "ce.clear", tr("Clear"), [k, profile]() {
        s.draft.touch_weapon_combo[profile][k][0] = 0;
        s.draft.touch_weapon_combo_pad[profile][k] = 0;
        s.draft.touch_combo_name[k][0] = 0;
    });
    action(r, "ce.back", tr("Back"), []() { pop(); });
}
// Mapping a controller (runtime/padmap.c): the list of those connected, then its steps
void pad_list_rows(std::vector<Row> &r) {
    padmap_watch();
    char names[PADMAP_MAX][64];
    bool custom[PADMAP_MAX];
    int n = padmap_list(names, custom, PADMAP_MAX);
    if (!n) header(r, "pad.none", tr("No controller connected"));
    for (int i = 0; i < n; i++) {
        action(r, "pad." + std::to_string(i), names[i], [i]() {
            padmap_begin(i);
            push(View::PadMap, "pm.go");
        });
        if (custom[i]) {
            r.back().value = tr("Mapped");
            action(r, "padf." + std::to_string(i), fmt("Forget the map of %s", names[i]), [i]() { padmap_forget(i); });
            r.back().help = tr("The next time the game starts it reads this controller as before.");
        }
    }
    action(r, "pad.back", tr("Back"), []() { pop(); });
}
void pad_map_rows(std::vector<Row> &r) {
    padmap_watch();
    int step = padmap_step(), steps = padmap_steps();
    if (!padmap_active()) {  // (saved, or it was unplugged)
        pop();
        return;
    }
    if (step == PADMAP_REST) {
        header(r, "pm.rest", tr("Move both sticks and press the triggers once, then let everything go"));
        action(r, "pm.go", tr("Continue"), []() { padmap_continue(); });
    } else if (step < steps) {
        header(r, "pm.step", fmt("%d of %d: press", step + 1, steps) + std::string(" ") + tr(padmap_step_title(step)));
        action(r, "pm.go", tr("Skip"), []() { padmap_skip(); });
        r.back().help = tr("Leave this one out: the buttons your controller does not have.");
        if (step > 0) action(r, "pm.back", tr("Previous"), []() { padmap_back(); });
    } else {
        header(r, "pm.done", tr("That's all of them"));
        action(r, "pm.go", tr("Save"), []() {
            padmap_save();
            pop();
        });
        action(r, "pm.back", tr("Previous"), []() { padmap_back(); });
    }
    action(r, "pm.cancel", tr("Cancel"), []() {
        padmap_cancel();
        pop();
    });
}

// Takes a key (or a mouse button) for the keybind (s.capture_bind) or the chat key (-1) being chosen. false: refused
bool bind_take(int key) {
    const char *name = key > 0 && key < KEY_MOUSE ? SDL_GetScancodeName((SDL_Scancode)key) : "";
    const char *reserved = key > 0 && key < KEY_MOUSE ? key_reserved(key) : nullptr;
    if (s.capture_bind >= 0 && key > 0) {
        int *keys = s.draft.binds[s.capture_bind];
        if (reserved) {
            s.error = fmt("That key is the recomp's own (%s).", tr(reserved));
            return false;
        }
        if (!*config_key_name(key)) {
            s.error = tr("That key can't be used.");
            return false;
        }
        if (!s.capture_add)
            keys[0] = key, keys[1] = 0;
        else if (keys[0] != key)
            keys[1] = key;
        return true;
    }
    if (key > 0 && *name && strlen(name) < sizeof s.draft.chat_key && !strpbrk(name, ";#")) {
        SDL_strlcpy(s.draft.chat_key, name, sizeof s.draft.chat_key);
        return true;
    }
    if (key > 0)
        s.error = tr("That key can't be used for chat.");
    return false;
}
void recomp_network_rows(std::vector<Row> &rows) {
    add_bool(rows, "friend.requests", "Friend requests", &s.draft.ldn_friend_requests, ini("FriendRequests"));
    add_bool(rows, "friend.online", "Friend online notices", &s.draft.ldn_friend_online_notices, ini("FriendOnlineNotices"));
    add_bool(rows, "friend.hub", "Friend hub notices", &s.draft.ldn_friend_hub_notices, ini("FriendHubNotices"));

    char code[24] = "";
    action(rows, "session.code", "会话码", []() {
        char current[24];
        if (ldn_session_code(current, sizeof current)) SDL_SetClipboardText(current);
    });
    rows.back().enabled = ldn_session_code(code, sizeof code);
    rows.back().value = rows.back().enabled ? code : "未获得";
    rows.back().help = "点击复制。通过支持会话码的大厅服务器创建或加入集会所后显示。";

    const int state = ldn_invite_state(code, sizeof code);
    action(rows, "session.join", "按会话码加入", []() {
        keyboard("输入会话码", "", 20, [](const std::string &value, std::string &error) {
            if (ldn_join_code(value.c_str(), s.draft.ldn_server)) return true;
            error = "请输入有效的 8 位会话码，并启用大厅服务器。";
            return false;
        });
    });
    switch (state) {
    case LDN_INVITE_SEARCHING: rows.back().value = "正在查找"; break;
    case LDN_INVITE_READY: rows.back().value = "已找到，在游戏内搜索集会所"; break;
    case LDN_INVITE_NOT_FOUND: rows.back().value = "会话已关闭或不存在"; break;
    case LDN_INVITE_OLD_SERVER: rows.back().value = "服务器不支持会话码"; break;
    case LDN_INVITE_FAILED: rows.back().value = "查找失败"; break;
    }

    if(network_backend()!=1) return;
    ldn_friends_start();
    ldn_my_friend_code(code, sizeof code);
    action(rows, "friends.code", "我的好友码", [own = std::string(code)]() { SDL_SetClipboardText(own.c_str()); });
    rows.back().value = code;
    action(rows, "friends.add", "添加好友", []() {
        keyboard("输入好友码，可在空格后填写备注", "", 64, [](const std::string &value, std::string &error) {
            if (!ldn_friend_add(value.c_str())) return true;
            error = "请检查好友码。该好友可能已经在列表中，或列表已满。";
            return false;
        });
    });
    LdnRequest requests[8];
    for (int i = 0, count = ldn_friend_requests(requests, 8); i < count; i++) {
        std::string id = requests[i].code;
        action(rows, "friends.accept." + id, std::string("接受好友请求 · ") + requests[i].name,
               [id]() { ldn_friend_request_answer(id.c_str(), true); });
        action(rows, "friends.reject." + id, "忽略请求 · " + id,
               [id]() { ldn_friend_request_answer(id.c_str(), false); });
    }
    LdnFriend friends[LDN_FRIENDS_MAX];
    int server = HUB_UNKNOWN;
    int count = ldn_friends(friends, LDN_FRIENDS_MAX, &server);
    for (int i = 0; i < count; i++) {
        const LdnFriend &f = friends[i];
        std::string id = f.code;
        std::string hub = server == HUB_ONLINE ? f.hub : "";
        action(rows, "friends.join." + id, f.name, [hub]() { ldn_join_code(hub.c_str(), nullptr); });
        rows.back().enabled = !hub.empty();
        static const char *const states[] = {"未知", "离线或等待对方添加", "在线", "正在主持集会所", "在集会所中", "勿扰"};
        rows.back().value = server == HUB_ONLINE && (unsigned)f.state<=LDN_FRIEND_BUSY ? states[f.state] : "状态暂不可用";
        if(f.invites_us && !hub.empty()) rows.back().value="邀请你加入";
        if(f.mutual && ldn_can_invite() && f.state==LDN_FRIEND_ONLINE) {
            action(rows,"friends.invite."+id,"邀请好友 · "+std::string(f.name),[id](){
                const char *err=ldn_friend_invite(id.c_str());
                if(err) overlay_notice("邀请未发送",err);
            });
            if(f.invited) rows.back().value="已邀请";
        }
        action(rows, "friends.remove." + id, "移除好友 · " + id, [id]() { ldn_friend_remove(id.c_str()); });
    }
    LdnHunter hunters[8];
    for (int i = 0, count = ldn_hub_hunters(hunters, 8); i < count; i++) {
        std::string id = hunters[i].code;
        std::string name = hunters[i].name;
        action(rows, "friends.hunter." + id, "添加同集会所猎人 · " + name,
               [id, name]() { ldn_friend_add((id + " " + name).c_str()); });
        rows.back().enabled = hunters[i].state == LDN_HUNTER_ADD;
    }
}

void network_mode_rows(std::vector<Row> &r,int mode) {
    Config &c=s.draft;
    int &port=mode==2?c.native_ldn_port:c.ldn_port;
    auto &server=mode==2?c.native_ldn_server:c.ldn_server;
    auto &key=mode==2?c.native_ldn_key:c.ldn_key;
    auto &join=mode==2?c.native_ldn_join:c.ldn_join;

    action(r,"net.activate",network_backend()==mode?"当前已启用":"启用此联机方式（保存并重启）",[mode](){
        s.draft.network_backend=mode;push(View::Restart,"dialog.restart");
    });
    r.back().enabled=network_backend()!=mode;
    r.back().help="切换联机方式需保存并重启。Recomp 联机会共享启用的模组和金手指名称，建房时也会提交到大厅列表。";
        number(r, "port", "Host port (TCP / UDP)", &port, (int)lo("Port"), (int)hi("Port"), 1, ini(mode==2?"NativePort":"Port"));
        if (mode == 1 && s.inline_field == 2) r.back().value = s.port_input + "|";
        text(r, "hosts", "Search hosts", join, sizeof join, *join ? join : tr("LAN"), ini(mode==2?"NativeJoin":"Join"));
        // (internet hubs through a hub server of the player's choice, crates/mhgu-hub: none is built in, LDN_DEFAULT_SERVER)
        text(r, "server", "Hub server", server, sizeof server,
             *server ? std::string(server)
             : mode==2 ? std::string(tr("None")) : std::string(tr("Default")) + " (" + (mode==1?RECOMP_SERVER559:LDN_DEFAULT_SERVER) + ")",
             ini(mode==2?"NativeServer":"Server"));
        text(r, "key", "Matchmaking key", key, sizeof key, *key ? key : tr("Public"), ini(mode==2?"NativeKey":"Key"));
        if(network_backend()==mode)hub_check(r);
    if(mode==1) {
        recomp_network_rows(r);
        add_bool(r, "net.urgent", "Urgent quests count for all", &c.share_urgent, ini("ShareUrgentCredit"));
        add_bool(r, "net.deviant", "Deviant quests count for all", &c.share_deviant, ini("ShareDeviantCredit"));
        add_bool(r, "direct", "Direct connections", &c.ldn_direct, ini("Direct"));
        r.back().help = tr("In an internet hub, your game and the host's send their packets straight to each other when both routers let them, for a lower ping; else through the hub server. The other player's game then sees your IP address. Off: always through the hub server.");
        header(r, "crossplay.auto", "跨平台联机（自动）");
        action(r, "crossplay.help", "自动启用：填写地址或开启本机服务器；关闭：清空对应地址并关闭本机服务器，保存后退出当前集会所", []() {});
        r.back().enabled = false;
        text(r, "ryu.servers", tr("RyuLdn servers"), c.ryu_servers, sizeof c.ryu_servers,
             *c.ryu_servers ? c.ryu_servers : std::string(tr("None")), ini("RyuServers"));
        text(r,"ryu.address","Ryujinx 建房服务器",c.ldn_ryu_host,sizeof c.ldn_ryu_host,c.ldn_ryu_host,ini("RyuHostAddress"));
        add_bool(r,"room.create","在模拟器房间创建集会所",&c.ldn_room_host,ini("RoomCreateHub"));
        add_choice(r,"friend.status","好友状态",c.ldn_friend_status,{"在线","勿扰","离线"},[](int value){s.draft.ldn_friend_status=value;},ini("FriendStatus"));
        add_bool(r, "ryu.host", tr("Run a RyuLdn server"), &c.ryu_host, ini("RyuHost"));
        number(r, "ryu.port", tr("RyuLdn port"), &c.ryu_port, (int)lo("RyuPort"), (int)hi("RyuPort"), 1, ini("RyuPort"));
        text(r, "ryu.password", tr("RyuLdn passphrase"), c.ryu_password, sizeof c.ryu_password,
             *c.ryu_password ? "********" : tr("None"), ini("RyuPassword"));
        text(r, "room.server", tr("Room server"), c.room_server, sizeof c.room_server,
             *c.room_server ? c.room_server : std::string(tr("None")), ini("RoomServer"));
        add_bool(r, "room.host", tr("Run a room server"), &c.room_host, ini("RoomHost"));
        number(r, "room.port", tr("Room port"), &c.room_port, (int)lo("RoomPort"), (int)hi("RoomPort"), 1, ini("RoomPort"));
        text(r, "room.name", tr("Room name"), c.room_name, sizeof c.room_name, c.room_name, ini("RoomName"));
        text(r, "room.password", tr("Room password"), c.room_password, sizeof c.room_password,
             *c.room_password ? "********" : tr("None"), ini("RoomPassword"));


        add_bool(r,"lagcomp","命中补偿（实验性）",&c.lag_compensation,ini("LagCompensation"));
    }
    add_bool(r,"sync","Sync small monsters",&c.sync_small_monsters,ini("SyncSmallMonsters"));
    action(r,"net.back",tr("Back"),[](){pop();});
}
std::vector<Row> rows_for_view(bool *open) {
#ifndef __ANDROID__
    if (s.view == View::Cloud) return {};
#endif
    if (s.view == View::Main)
        return main_rows();
    // Room page follows the ENet state: push in on JOINED, pop back to the lobby on drop/error.
    if (s.view == View::Yuzu && yuzu_state() == YUZU_JOINED) push(View::Room, "room.members");
    else if (s.view == View::Room && yuzu_state() != YUZU_JOINED) pop();
    // [PadBind] inline capture: while a slot is waiting on this page, take the pressed button or time out (no sub-page).
    if (s.view == View::PadBind && s.capture_pad_action >= 0) {
        int btn = captured_padbtn.exchange(-1);
        bool timed_out = SDL_GetTicksNS() - s.capture_pad_ns > PAD_CAPTURE_TIMEOUT_NS;
        if (btn >= 0 && btn < PAD_ACTIONS) {
            s.draft.pad_binds[s.capture_pad_action][s.capture_pad_slot] = btn;
            end_pad_capture();
            s.pad_cooldown_until = SDL_GetTicksNS() + 350 * 1000 * 1000;  // hold off back/nav until the captured button's tail release
        } else if (timed_out) {
            s.draft.pad_binds[s.capture_pad_action][s.capture_pad_slot] = -1;  // (4 s, no press: the slot clears)
            end_pad_capture();
        }
    }
    std::vector<Row> r;
    if(s.view==View::NetworkRecomp){network_mode_rows(r,1);return r;}
    if(s.view==View::NetworkNative){network_mode_rows(r,2);return r;}
    if (s.view == View::TouchButtons) { touch_button_rows(r, open); return r; }
    if(s.view==View::Pick592){selectRows592(r);return r;}
    if(s.view==View::Group592){detailRows592(r);return r;}
    if (s.view == View::GesturePicker667) { gesturePickerRows667(r); return r; }
    if (s.view == View::Gesture556) {
        gestureRows556(r);
        return r;
    }
    if (s.view == View::RangedAim669) { rangedAimRows669(r); return r; }
    if (s.view == View::TouchFunctions) { touch_functions_rows(r, open); return r; }
    if (s.view == View::DualScreen) { dual_screen_rows(r); return r; }
    if (s.view == View::TouchTemplates) { touch_template_rows(r); return r; }
    if (s.view == View::TemplateDetail) { touch_template_detail_rows(r); return r; }
    if (s.view == View::TouchIcons) { touch_icon_rows(r); return r; }
    if (s.view == View::TouchIconEdit) { touch_icon_edit_rows(r); return r; }
    if (s.view == View::ComboEdit) { combo_rows(r); return r; }
    if (s.view == View::PadList) { pad_list_rows(r); return r; }
    if (s.view == View::PadMap) { pad_map_rows(r); return r; }
    if (s.view == View::KeyboardMouse747) {
        Config &c = s.draft;
        add_bool(r, "kbm.prompts", "Keyboard button prompts", &c.kbm_prompts, ini("KeyboardPrompts"));
        add_bool(r, "kbm.mouse747", "鼠标输入", &c.mouse_input, ini("MouseInput"));
        add_bool(r, "kbm.invert747", "鼠标 Y 轴反向", &c.mouse_invert_y, ini("MouseInvertY"));
        number(r, "kbm.sens747", "鼠标灵敏度", &c.mouse_sensitivity, .1f, 10.f, .05f, ini("MouseSensitivity"));
        number(r, "kbm.sensy747", "鼠标垂直灵敏度", &c.mouse_sensitivity_y, .1f, 10.f, .05f, ini("MouseSensitivityY"));
        number(r, "kbm.smooth747", "鼠标平滑", &c.mouse_smoothing, 0.f, .95f, .05f, ini("MouseSmoothing"));
        add_choice(r, "kbm.capture747", "鼠标捕获", c.mouse_capture, {tr("Click"), tr("Hunt")},
                   [](int v) { s.draft.mouse_capture = v; }, ini("MouseCapture"));
        number(r, "kbm.speed747", "键盘镜头转速（度/秒）", &c.camera_key_speed, 10, 720, 5);
        r.back().help = "可在游戏动作绑定中设置镜头方向键，也可按住 Alt 使用方向键。";
        action(r, "kbm.binds747", "键鼠按键映射", [] { push(View::Keybinds, "bind.0"); });
        action(r, "kbm.actions747", "游戏动作绑定", [] { push(View::Actions, "act.enable"); });
        return r;
    }
    if (s.view == View::RuntimeMods748) {
        append_runtime_mod_rows(r, RM_UI_PAGE_LIST);
        append_runtime_mod_rows(r, RM_UI_PAGE_MANAGE);
        append_runtime_mod_rows(r, s.page);
        for (int i = 0; i < runtime_mods_loaded_count(); ++i)
            append_runtime_mod_rows(r, RM_UI_PAGE_SETTINGS + i);
        return r;
    }
    if (s.view == View::PadBind) { pad_bind_rows(r); return r; }
    if (s.view == View::Browse) { browse_rows(r); return r; }
    if (s.view == View::Yuzu) { yuzu_rows(r); return r; }
    if (s.view == View::Room) { room_rows(r); return r; }
    if(s.view==View::Keep566){
        action(r,"swap.back","恢复原来的屏幕",[](){pop();});
        action(r,"swap.keep","保留交换",[](){swapUntil566=0;pop();});
        return r;
    }
    if (s.view == View::Notice) {
        action(r, "notice.ok", tr("OK"), []() { pop(); });
        return r;
    }
    if (s.view == View::Keyboard) {
        if (s.keyboard.purpose == 1) {  // nickname keyboard: rule hint + a true-random name button on top
            header(r, "yuzu.nickrule", tr("Nickname must be 4-20 chars: letters, digits, space, . _ -"));
            action(r, "key.random", tr("Random nick"), []() {
                s.keyboard.select_all = true;  // replace whatever was typed; insert() clears the selection first
                insert(random_nickname());
            });
            r.back().wide = 2;  // side-by-side with Accept on the same row
            r.back().accent_btn = true;  // highlighted plate, distinct from the brown rows
            action(r, "key.accept", tr("Accept"), []() { accept_keyboard(); });
            r.back().wide = 2;
            r.back().accent_btn = true;
        }
        // Nickname keyboard only exposes chars the server regex allows (letters, digits, . _ -; space is the
        // dedicated Space key). Plain-text / password keyboards keep the full symbol set.
        std::string chars = (s.keyboard.purpose == 1)
            ? "1234567890abcdefghijklmnopqrstuvwxyz._-"
            : "1234567890abcdefghijklmnopqrstuvwxyz.:,-_/@";
        if (s.keyboard.upper)
            for (char &c : chars)
                c = (char)SDL_toupper(c);
        for (int i = 0; i < (int)chars.size(); i++) {
            std::string ch(1, chars[i]);
            action(r, "key." + std::to_string(i), ch, [ch]() { insert(ch); });
            r.back().keycap = true;
        }
        action(r, "key.delete", tr("Delete"), []() { erase_previous(); });
        action(r, "key.clear", tr("Clear"), []() {
            s.keyboard.buffer.clear();
            s.keyboard.cursor = 0;
        });
        action(r, "key.space", tr("Space"), []() { insert(" "); });
        action(r, "key.case", tr("Case"), []() { s.keyboard.upper = !s.keyboard.upper; });
        if (s.keyboard.purpose != 1)  // nickname keyboard already places Accept next to Random nick above
            action(r, "key.accept", tr("Accept"), []() { accept_keyboard(); });
        action(r, "key.cancel", tr("Cancel"), []() { pop(); });
    } else if (s.view == View::Conflicts) {
        conflict_rows(r);
        action(r, "conflicts.back", tr("Back"), []() { pop(); });
    } else if (s.view == View::Keybinds) {
        keybind_rows(r);
    } else if (s.view == View::Actions) {
        action_rows(r);
    } else if (s.view == View::KeyCapture && acts().capture >= 0) {
        action_capture_rows(r);
    } else if (s.view == View::KeyCapture) {
        int key = captured_key.exchange(-1);
        if (key == SDL_SCANCODE_ESCAPE || (touch_ui() && key == SDL_SCANCODE_AC_BACK))  // (the phone's Back key: cancel)
            pop();
        else if (key > 0 && bind_take(key))
            pop();
        if (s.view == View::KeyCapture) {
            action(r, "capture.none", tr("None"), []() {
                if (s.capture_bind >= 0)
                    s.draft.binds[s.capture_bind][0] = s.draft.binds[s.capture_bind][1] = 0;
                else
                    s.draft.chat_key[0] = 0;
                pop();
            });
            action(r, "capture.cancel", tr("Cancel"), []() { pop(); });
        }
    } else if (s.view == View::Move) {
        action(r, "move.accept", tr("Accept"), []() { pop(); });
        action(r, "move.cancel", tr("Cancel"), []() {
            s.move_position = s.move_start;
            s.position_override = true;
            pop();
        });
    } else {
        action(r, "dialog.cancel", tr("Cancel"), []() {
            if (s.view == View::CloseChanges) touch_edit_cancel();  // (the menu stays: no touch layout editor after all)
            pop();
        });
        if (s.view == View::Reset)
            action(r, "dialog.reset", tr("Reset"), []() { reset_section(); });
        if (s.view == View::TemplateOverwrite)
            action(r, "dialog.apply", tr("Replace template"), []() { pop(); run_touch_template(); });
        if (s.view == View::TemplateChanges) {
            action(r, "dialog.save", tr("Save and continue"), []() {
                if (save()) { pop(); continue_touch_template(); }
            });
            action(r, "dialog.discard", tr("Discard and continue"), []() {
                discard();
                s.keyboard.buffer = s.keyboard.original;
                pop();
                continue_touch_template();
            });
        }
        if (s.view == View::CloseChanges) {
            action(r, "dialog.save", tr("Save and close"), [open]() {
                if (save())
                    *open = false;
            });
            action(r, "dialog.discard", tr("Discard and close"), [open]() {
                discard();
                *open = false;
            });
        }
        if (s.view == View::Exit) {
            action(r, "dialog.exit", tr((dirty() || pending_text()) ? "Save and exit" : "Exit game"), []() {
                if ((!dirty() && !pending_text()) || save())
                    ui_request_action(false);
            });
            if (dirty() || pending_text())
                action(r, "dialog.discard", tr("Exit without saving"), []() { ui_request_action(false); });
        }
        if (s.view == View::Restart)
            action(r, "dialog.restart", tr("Save and restart"), []() {
                if (save())
                    ui_request_action(true);
            });
        if (s.view == View::Format)
            action(r, "dialog.format", tr("Format and restart"), []() {
                format_reset_request();  // wipe runs on the next boot, before the renderer caches are rebuilt
                ui_request_action(true);
            });
    }
    return r;
}
// The open dropdown's choices
std::vector<Row> dropdown_rows() {
    std::vector<Row> r;
    for (int i = 0; i < (int)s.dropdown.names.size(); i++) {
        action(r, "choice." + std::to_string(i), s.dropdown.names[i], [i]() {
            auto set = s.dropdown.set;
            close_dropdown();
            set(i);
        });
        r.back().current = i == s.dropdown.selected;
    }
    return r;
}
// A row's help: its own, or what the default ini says of its setting (each line looked up in settings_locale.h)
#ifdef __ANDROID__
// A phone's own: the default ini's speaks of keys and of a PC, and stays in English
struct PhoneHelp {
    const char *key, *en, *es, *zh;
};
const PhoneHelp PHONE_HELP[] = {
    {"RenderScale", "The size of the 3D picture against the screen's. Lower runs faster and looks softer.",
     "El tamaño de la imagen 3D respecto de la pantalla. Más bajo corre más rápido y se ve más suave.",
     "3D 画面相对于屏幕的分辨率。调低可提高运行速度，但画面会更模糊。"},
    {"ShowMenuZL", "In the game's menus, a ZL tab beside L. Some menus use it to change sections or show more information: the item box, the smithy.",
     "En los menús del juego, una pestaña ZL junto a L. Algunos menús la usan para cambiar de sección o ver más información: la caja de objetos, la herrería.",
     "在游戏菜单的 L 旁显示 ZL 按钮。道具箱、加工店等部分菜单用它切换分类或查看更多信息。"},
    {"ShowMenuZR", "In the game's menus, a ZR tab beside R. Some menus use it to change sections or show more information: the item box, the smithy.",
     "En los menús del juego, una pestaña ZR junto a R. Algunos menús la usan para cambiar de sección o ver más información: la caja de objetos, la herrería.",
     "在游戏菜单的 R 旁显示 ZR 按钮。道具箱、加工店等部分菜单用它切换分类或查看更多信息。"},
    {"BloomOn", "The glow around lights and the blur of what is far away. Off: faster on a weak phone. Low-end mode turns it off.",
     "El resplandor alrededor de las luces y el desenfoque de lo lejano. Apagado: más rápido en un teléfono débil. El modo gama baja lo apaga.",
     "光源周围的泛光与远处景物的景深模糊。关闭可提高低配置手机的运行速度；低配置模式会自动关闭此效果。"},
    {"Reverb", "The echo of caves and rooms. Off: the sound is dry, and a weak phone's processor does less.",
     "El eco de cuevas y salas. Apagada: el sonido queda seco y el procesador de un teléfono débil trabaja menos.",
     "洞穴和房间内的回声。关闭后声音不带混响，可减轻低配置手机的处理器负担。"},
    {"LowEnd", "For a weak phone: no bloom or depth of field, cheaper and smaller textures, and the HUD stays sharp over a smaller 3D picture. Toaster: everything for speed and the battery before looks.",
     "Para un teléfono débil: sin resplandor ni profundidad de campo, texturas más livianas y más chicas, y el HUD sigue nítido sobre una imagen 3D más chica. Tostadora: todo para la velocidad y la batería antes que el aspecto.",
     "适合低配置手机：关闭泛光和景深，使用更小、更省资源的纹理，并在降低 3D 分辨率的同时保持界面清晰。极低配置模式优先提高速度、节省电量。"},
    {"ShadowsOn", "The shadows of hunters, monsters and scenery. Off: a little faster on a weak phone.",
     "Las sombras de cazadores, monstruos y escenario. Apagadas: un poco más rápido en un teléfono débil.",
     "猎人、怪物和场景的阴影。关闭可略微提高低配置手机的运行速度。"},
    {"AdrenoFix", "Some Adreno drivers repeat the 3D picture in a grid at a low 3D resolution: Auto keeps 2x MSAA there. If the picture looks dark or flickers, or for more speed, choose Off.",
     "Algunos drivers de Adreno repiten la imagen 3D en grilla con una resolución 3D baja: Auto deja MSAA 2x en ese caso. Si la imagen se ve oscura o parpadea, o para ganar velocidad, elige Off.",
     "部分 Adreno 驱动在较低 3D 分辨率下会将画面重复成网格。自动模式会在这种情况下保留 2 倍 MSAA。如果画面发暗、闪烁，或需要提高速度，请选择关闭。"},
    {"LockOn", "Keeps the camera on the monster, as in the newer games, and a bow's or a bowgun's shots go to it. Off: the icon turns the camera to it once.",
     "Mantiene la cámara sobre el monstruo, como en los juegos nuevos, y los disparos de arcos y ballestas van hacia él. Apagado: el ícono gira la cámara una sola vez.",
     "死锁：持续追踪怪物。原生自动锁定：怪物移动结束后触发一次 L 回正。点击同一只怪物取消，点击另一只切换。关闭：停用自动锁定。"},
    {"Join", "A host's IP address, to play over a VPN. Empty: searches your network.", "La dirección IP de un anfitrión, para jugar por VPN. Vacío: busca en tu red.",
     "通过 VPN 联机时填写主机的 IP 地址。留空则搜索当前网络。"},
    {"Server", "A hub server's address (name or IP, and :port if it is not 39510), to play over the internet with everyone who uses the same server: their hubs show when you search for hubs in the game. Empty: none, only your network.",
     "La dirección de un servidor de hubs (nombre o IP, y :puerto si no es el 39510), para jugar por internet con todos los que usen el mismo servidor: sus hubs aparecen al buscar hubs en el juego. Vacío: ninguno, solo tu red.",
     "集会所服务器地址，可填写域名或 IP；端口不是 39510 时，在地址后添加 :端口。使用同一服务器的玩家可通过互联网联机，在游戏中搜索到彼此的集会所。留空则仅搜索当前网络。"},
    {"Key", "On the hub server, only players with the same key see each other's hubs: agree on one with your friends. Empty: public hubs.",
     "En el servidor de hubs, solo los jugadores con la misma clave ven los hubs de los demás: acuerden una con tus amigos. Vacío: hubs públicos.",
     "在集会所服务器上，只有密钥相同的玩家才能看到彼此的集会所。可与好友约定同一密钥；留空则使用公开集会所。"},
    {"1Player", "The health of large monsters in Hub quests, by number of hunters. When you join a hub, the host's values are used.",
     "La vida de los monstruos grandes en las misiones del Hub, según la cantidad de cazadores. Al unirte a un Hub se usan los valores del anfitrión.",
     "按猎人人数设置集会所任务中大型怪物的体力。加入他人集会所时使用主机的设置。"},
    {"FOV", "How much of the scene you see: higher shows more.", "Cuánto se ve de la escena: un valor mayor muestra más.",
     "镜头可见的场景范围。数值越大，能看到的范围越广。"},
    {"ShowGuard", "Shows or hides the universal layout's aim (R) button. It keeps all native R functions, follows the game's control settings and can be used at the same time as automatic running.",
     "Muestra u oculta el botón de apuntar (R) del diseño universal. Conserva todas las funciones originales de R, respeta los controles del juego y puede usarse a la vez que la carrera automática.",
     "显示或隐藏通用布局的瞄准（R）键。保留原生 R 的全部功能，遵循游戏内操作设置，可与自动跑步同时使用。"},
    {"ShowRanged", "With a bow or a bowgun in hand, in a hunt, the touch controls change to a layout of their own. Its buttons are moved in the editor.",
     "Con un arco o una ballesta en la mano, en una cacería, los controles táctiles pasan a un layout propio. Sus botones se mueven en el editor.",
     "任务中使用弓或弩炮时，切换为专用触控布局。可在触控编辑器中调整按钮位置。"},
    {"ShowFire", "A bowgun fires. A bow draws while you hold it and shoots when you let go. Drag on it to aim while you hold it.",
     "La ballesta dispara. El arco se tensa mientras lo mantienes y dispara al soltar. Arrastra sobre él para apuntar mientras lo mantienes.",
     "弩炮按下后射击；弓按住时拉弓，松开时放箭，按住并滑动可调整瞄准方向。锁定后，弩炮可站立轻按射击，弓需从正常站姿拉弓才能朝锁定目标瞄准。"},
    {"ShowSecond", "A bowgun reloads. A bow does its melee attack.", "La ballesta recarga. El arco da su golpe cuerpo a cuerpo.",
     "弩炮用于装填；弓用于近战攻击。"},
    {"ShowAim", "A bowgun: a tap, the scope; held, the quick aim. A bow: the aiming mode.", "Ballesta: un toque, la mira; mantenido, el apuntado rápido. Arco: el modo de apuntado.",
     "弩炮轻按切换瞄准镜，弓轻按切换瞄准模式。按住并滑动可向左右、上下调整瞄准方向，松开后停止调整。"},
    {"ShowRangedSpecial", "A bowgun's crouching fire. A bow applies its coating.", "El fuego agachado de la ballesta. El arco aplica su capa.",
     "发送游戏原生的 X+A 组合键：弩炮在游戏允许时进入蹲射，弓用于装填瓶。也可手动按 X+A，按键顺序不限。"},
    {"ShowAmmo", "Independent ammo/coating arrows in the universal layout, shown only during quests with a bow or bowgun. Hold to repeat; dragging on an arrow never turns the camera. Move and resize them in the layout editor during a quest.",
     "Flechas independientes de munición o capa en el diseño universal, solo en misiones con arco o ballesta. Mantén para repetir; arrastrar sobre una flecha nunca gira la cámara. Muévelas y cambia su tamaño en el editor durante una misión.",
     "通用布局的独立弹药／瓶切换箭头，仅任务内使用弓或弩炮时显示。按住连续切换；在箭头上滑动不转视角。任务内可在布局编辑器中移动、缩放。"},
    {"ShowItemArrows", "Arrows beside the item bar. Dragging on an arrow never turns the camera; swiping on the item bar still changes the item.",
     "Flechas a los lados de la barra de objetos. Arrastrar sobre una flecha nunca gira la cámara; deslizar sobre la barra sigue cambiando el objeto.",
     "显示道具栏两侧的切换箭头。在箭头上滑动不转视角；在道具栏上滑动仍可切换道具。"},
    {"UIAnchor", "On a screen wider than 16:9, where the HUD goes.", "En una pantalla más ancha que 16:9, dónde va el HUD.",
     "屏幕宽于 16:9 时，游戏界面元素的对齐位置。"},
    {"FillScreen", "Movies and menu backdrops fill the screen, with a little cut above and below, instead of bars at the sides.",
     "Los videos y los fondos de los menús llenan la pantalla, con un pequeño recorte arriba y abajo, en lugar de barras a los costados.",
     "让过场动画和菜单背景填满屏幕，裁去少量上下画面以消除左右黑边。"},
    {"FPS", "The most frames a second. A lower limit heats the phone less and saves battery.",
     "El máximo de cuadros por segundo. Un límite más bajo calienta menos el teléfono y gasta menos batería.",
     "每秒帧数上限。降低上限可减少手机发热并节省电量。"},
    {"ShowStats", "Shows the frame rate and the phone's temperature on the screen.", "Muestra los FPS y la temperatura del teléfono en la pantalla.",
     "在屏幕上显示帧率和手机温度。"},
    {"MSAA", "Smooths the edges of 3D models. It asks more of the GPU.", "Suaviza los bordes de los modelos 3D. Exige más a la GPU.",
     "平滑 3D 模型边缘的锯齿，会增加 GPU 负担。"},
    {"FXAA", "Smooths the edges of the whole picture. On Mali GPUs it can leave a green line at the edge of the screen.",
     "Suaviza los bordes de toda la imagen. En GPU Mali puede dejar una línea verde al borde de la pantalla.",
     "平滑整幅画面的边缘锯齿。Mali GPU 上可能在屏幕边缘出现绿线。"},
    {"DrawDistance", "How far away people in towns are drawn: 1 is the game's distance, 2 twice as far, 0 no limit.",
     "Hasta qué distancia se dibuja a la gente en los pueblos: 1 es la distancia del juego, 2 el doble, 0 sin límite.",
     "村庄中人物的绘制距离：1 为游戏原始距离，2 为两倍距离，0 表示不限制。"},
    {"Volume", "The game's volume.", "El volumen del juego.", "游戏音量。"},
    {"FaceButtons", "How A, B, X and Y are read on a controller. Position: as on the Switch. Label: by the letter printed on the button.",
     "Cómo se leen A, B, X e Y en un mando. Posición: como en la Switch. Etiqueta: según la letra impresa en el botón.",
     "手柄 A、B、X、Y 的识别方式。按位置：对应 Switch 手柄的按钮位置；按标签：对应按钮上印的字母。"},
    {"Controls", "Auto: they show while no controller is connected.", "Automático: se ven mientras no haya un mando conectado.",
     "自动：未连接手柄时显示触控按键。"},
    {"MoveHUD", "While the touch controls show, the HUD moves out of your thumbs' way.", "Mientras se ven los controles táctiles, el HUD se aparta de los pulgares.",
     "显示触控按键时，移动游戏界面元素以避开拇指遮挡。"},
    {"CameraSpeed", "How far the camera turns for a drag.", "Cuánto gira la cámara al arrastrar.", "滑动相同距离时，镜头转动的幅度。"},
    {"Opacity", "How solid the touch controls look.", "Qué tan sólidos se ven los controles táctiles.", "触控按键显示的不透明程度。"},
    {"Vibration", "A short vibration when you press a touch control.", "Una vibración corta al tocar un control.", "按下触控按键时提供短暂振动反馈。"},
    {"PhoneRumble", "The game's rumble on the phone too, with or without a controller.", "La vibración del juego también en el teléfono, con o sin mando.",
     "将游戏振动反馈传递到手机，连接手柄时也会生效。"},
    {"Port", "The port for local play hubs. Everyone must use the same one.", "El puerto de las salas de juego local. Todos deben usar el mismo.",
     "本地联机集会所使用的端口。所有玩家必须使用相同端口。"},
    {"SyncSmallMonsters", "Small monsters are the same for every player. Experimental: they may stop attacking.",
     "Los monstruos pequeños son los mismos para todos los jugadores. Experimental: pueden dejar de atacar.",
     "让所有玩家看到相同的小型怪物状态。实验功能：小型怪物可能停止攻击。"},
    {"VillageQuestsInHub", "In the Hub, L or R while choosing a quest shows the Village quests, to play them with others.",
     "En el Hub, L o R al elegir una misión muestra las de la aldea, para jugarlas con otros.",
     "在集会所选择任务时，按 L 或 R 可显示村庄任务，以便与其他玩家一起游玩。"},
    {"HubHP", "A Village quest played in the Hub first multiplies the monster's health by this.",
     "Una misión de la aldea jugada en el Hub primero multiplica la vida del monstruo por este valor.",
     "在集会所游玩村庄任务时，先将怪物体力乘以此数值。"},
    {"Language", "The language of this menu.", "El idioma de este menú.", "此设置菜单的显示语言。"},
    {"MenuScale", "The size of this menu.", "El tamaño de este menú.", "此设置菜单的显示大小。"},
    {"PauseInBackground", "The game stops while you are out of the app.", "El juego se detiene mientras estás fuera de la app.",
     "切换到其他应用或将本应用置于后台时，暂停游戏。"},
    {"BonusContent", "Copies the free downloadable content (event quests, item packs, Palicoes) to a save that has not received it yet.",
     "Copia el contenido descargable gratuito (misiones de evento, packs de objetos, Palicoes) a una partida que todavía no lo recibió.",
     "将免费追加内容（活动任务、道具包、随从猫）复制到尚未领取这些内容的存档中。"},
};
#endif
std::string help_text(const Row &r) {
    if (!r.help.empty() || r.key.empty())
        return r.help;
#ifdef __ANDROID__
    for (const PhoneHelp &h : PHONE_HELP)
        if (r.key == h.key) return s.draft.language == 2 ? h.zh : s.draft.language == 1 ? h.es : h.en;
#endif
    if (s.draft.language == 2)
        if (const char *help = settings_help_zh(r.key.c_str())) return help;
    static std::vector<std::pair<std::string, std::string>> cache;  // (key, help in English)
    auto at = std::find_if(cache.begin(), cache.end(), [&](const auto &e) { return e.first == r.key; });
    if (at == cache.end()) {
        char buf[2048];
        cache.emplace_back(r.key, config_help(r.key.c_str(), buf, sizeof buf) ? buf : "");
        at = cache.end() - 1;
    }
    std::string out, line;
    for (size_t i = 0, j; i < at->second.size(); i = j + 1) {
        j = at->second.find('\n', i);
        if (j == std::string::npos)
            j = at->second.size();
        line = at->second.substr(i, j - i);
        out += (out.empty() ? "" : "\n") + std::string(tr(line.c_str()));
    }
    return out;
}
#include "inline_help598.inc"
bool pressed(ImGuiKey key, bool repeat = false) { return ImGui::IsKeyPressed(key, repeat); }
bool direction(ImGuiKey a, ImGuiKey b, ImGuiKey c) {
    return pressed(a, true) || pressed(b, true) || pressed(c, true);
}
// list: a dropdown's choices (left / right do nothing there)
void navigate(std::vector<Row> &rows, bool list = false) {
    if (rows.empty())
        return;
    auto it =
        std::find_if(rows.begin(), rows.end(), [](const Row &r) { return r.id == s.focus && r.enabled; });
    if (it == rows.end()) {
        it = std::find_if(rows.begin(), rows.end(), [](const Row &r) { return r.enabled; });
        if (it == rows.end())
            return;
        focus(it->id);
    }
    int index = (int)(it - rows.begin());
    int dy = direction(ImGuiKey_DownArrow, ImGuiKey_GamepadDpadDown, ImGuiKey_GamepadLStickDown) ? 1
             : direction(ImGuiKey_UpArrow, ImGuiKey_GamepadDpadUp, ImGuiKey_GamepadLStickUp)     ? -1
                                                                                                 : 0;
    int dx = direction(ImGuiKey_RightArrow, ImGuiKey_GamepadDpadRight, ImGuiKey_GamepadLStickRight) ? 1
             : direction(ImGuiKey_LeftArrow, ImGuiKey_GamepadDpadLeft, ImGuiKey_GamepadLStickLeft)  ? -1
                                                                                                    : 0;
    if (pressed(ImGuiKey_Tab, true))
        dy = ImGui::GetIO().KeyShift ? -1 : 1;
    if (list)
        dx = 0;
    if (dx && it->adjust) {
        it->adjust(dx);
        return;
    }
    if (s.view == View::GesturePicker667 && it->wide && (dx || dy) && !pressed(ImGuiKey_Tab, true)) {
        if (dy) {
            for (int i=index+dy;i>=0 && i<(int)rows.size();i+=dy) {
                if (rows[i].wide!=it->wide) break;
                if (rows[i].enabled) { focus(rows[i].id); return; }
            }
            focus(dy<0?"gesture.pick.help":"gesture.pick.apply");
            return;
        }
        const int column=it->wide+dx;
        auto target=std::find_if(rows.begin(),rows.end(),[column](const Row &r){
            return r.wide==column && r.enabled && r.current;
        });
        if (target!=rows.end()) focus(target->id);
        return;
    }
    int delta = dy;
    if (s.view == View::Keyboard && (dx || dy) && !pressed(ImGuiKey_Tab, true)) {
        auto from =
            std::find_if(s.targets.begin(), s.targets.end(), [](const Target &t) { return t.id == s.focus; });
        if (from != s.targets.end()) {
            float best = 1e30f;
            std::string next;
            for (const auto &t : s.targets) {
                float x = t.center.x - from->center.x, y = t.center.y - from->center.y;
                if (!t.enabled || (dy && y * dy <= 1) || (dx && (x * dx <= 1 || std::abs(y) > 1)))
                    continue;
                float score = dy ? std::abs(y) * 1000 + std::abs(x) : std::abs(x);
                if (score < best) {
                    best = score;
                    next = t.id;
                }
            }
            if (!next.empty())
                focus(next);
            return;
        }
    }
    if (dx)
        delta = dx;
    if (delta) {
        int next = std::clamp(index + delta, 0, (int)rows.size() - 1);
        int step = delta > 0 ? 1 : -1;
        while (next >= 0 && next < (int)rows.size() && !rows[next].enabled)
            next += step;
        if (next >= 0 && next < (int)rows.size())
            focus(rows[next].id);
    }
    auto first = std::find_if(rows.begin(), rows.end(), [](const Row &r) { return r.enabled; });
    auto last = std::find_if(rows.rbegin(), rows.rend(), [](const Row &r) { return r.enabled; });
    if (pressed(ImGuiKey_Home))
        focus(first->id);
    if (pressed(ImGuiKey_End))
        focus(last->id);
}
// Keep ImGui internals at this boundary: rows retain native activation and rendering.
void own_focus(ImGuiWindow *w, ImGuiID id, const ImRect &rect) {
    ImGuiContext &g = *ImGui::GetCurrentContext();
    // (an item of another window being pressed, a tab or an input of the drawing: focusing the list now would end that press)
    if (g.ActiveId != 0 && g.ActiveIdWindow && g.ActiveIdWindow->RootWindow != w->RootWindow)
        return;
    // Focus first: a click outside the menu leaves no focused window, and SetNavID asserts one
    ImGui::FocusWindow(w);
    ImGui::SetNavID(id, ImGuiNavLayer_Main, 0,
                    ImRect(ImVec2(rect.Min.x - w->Pos.x, rect.Min.y - w->Pos.y),
                           ImVec2(rect.Max.x - w->Pos.x, rect.Max.y - w->Pos.y)));
    g.NavCursorVisible = true;
    g.NavInitRequest = false;
    g.NavMoveSubmitted = false;
    // Let auto-sizing settle after a view change; do not fight later mouse-wheel scrolling.
    if (s.focus_request) {
        s.focus_scroll_frames = 3;
        s.focus_request = false;
    }
    if (s.focus_scroll_frames > 0) {
        --s.focus_scroll_frames;
        if (s.guide_height) {
            float top = w->ClipRect.Min.y, bottom = w->ClipRect.Max.y;
            float delta = rect.Min.y < top ? rect.Min.y - top : rect.Max.y > bottom ? rect.Max.y - bottom : 0;
            if (delta)
                ImGui::SetScrollY(w, w->Scroll.y + delta);
        } else  // (the phone's lists scroll, the menu around them stays)
            ImGui::ScrollToRect(w, rect, ImGuiScrollFlags_KeepVisibleEdgeY | (s.list ? ImGuiScrollFlags_NoScrollParent : 0));
    }
}
// A value cut to fit (available: its width), "..." at its end
void fit(std::string &value, float available) {
    if (ImGui::CalcTextSize(value.c_str()).x <= available)
        return;
    do {
        size_t n = value.size() - 1;
        while (n && ((unsigned char)value[n] & 0xc0) == 0x80)
            --n;
        value.resize(n);
    } while (!value.empty() && ImGui::CalcTextSize((value + "...").c_str()).x > available);
    value += "...";
}
// An invisible button over r for a finger (not one of the rows: the controller never lands on it); true when tapped
bool touch_button(const char *id, const ImRect &r, bool enabled, bool *held) {
    ImGui::SetCursorScreenPos(r.Min);
    ImGui::PushItemFlag(ImGuiItemFlags_NoNav, true);
    ImGui::BeginDisabled(!enabled);
    bool tapped = ImGui::InvisibleButton(id, ImVec2(std::max(1.f, r.GetWidth()), std::max(1.f, r.GetHeight())));
    *held = ImGui::IsItemActive();
    ImGui::EndDisabled();
    ImGui::PopItemFlag();
    return tapped && !s.swallow;
}
// A row on the phone: lit gold when it is the one picked (a diamond at its left, as the game's cursor), lighter while a
// finger holds it; its title at the left, at the right an On / Off switch, the value between - and + (stepper: those
// are draw_rows' buttons, room their width), or the value, marked when a tap lists its choices. plated: a key or a
// dialog's button, a plate with its title in the middle
void touch_row(ImDrawList *dl, const Row &r, const ImRect &rect, bool lit, bool held, bool plated, ImVec2 label,
               float wrap, float room, bool toggle, bool stepper) {
    const Theme &t = theme();
    const Look k = touch_look();
    float font = ImGui::GetFontSize(), line = s.m.line, cy = rect.GetCenter().y;
    if (plated && !lit)
        plate(dl, rect, line * .8f, held, r.enabled);
    if (r.accent_btn) {  // highlighted action button: green filled plate, bright text, distinct from the brown rows
        ImU32 bg = held ? IM_COL32(62, 168, 102, 240) : IM_COL32(40, 128, 80, 235);
        dl->AddRectFilled(rect.Min, rect.Max, bg, t.rounding);
        dl->AddRect(rect.Min, rect.Max, IM_COL32(126, 222, 156, 255), 0, 0, line * .6f);
    }
    if (lit && t.game) {
        hunter_frame(dl,rect,line*.85f,held ? IM_COL32(235,192,81,242) : IM_COL32(211,162,54,222),false);
    } else if (lit) {
        dl->AddRectFilledMultiColor(rect.Min, rect.Max, k.bar0, k.bar1, k.bar1, k.bar0);
        dl->AddRect(rect.Min, rect.Max, fade(k.glow, held ? 1.f : .8f), 0, 0, line * .6f);
        if (held)
            dl->AddRectFilled(rect.Min, rect.Max, IM_COL32(255, 240, 200, 40));
    } else if (held && !plated)
        dl->AddRectFilled(rect.Min, rect.Max, fade(k.glow, .14f));
    if (!plated && t.game) {  // (lines between the rows, as in the game's lists)
        float y = rect.Max.y + ImGui::GetStyle().ItemSpacing.y * .5f;
        dl->AddLine({rect.Min.x,y},{rect.Max.x,y},IM_COL32(33,27,24,255),std::max(2.f,line*.6f));
    }
    dl->PushClipRect(rect.Min, rect.Max, true);
    if (lit && !plated)
        diamond(dl, ImVec2(rect.Min.x + font * .55f, cy), font * .2f, k.glow);
    ImU32 ink = !r.enabled ? t.text_off : lit ? IM_COL32(255, 248, 232, 255) : r.current ? k.glow : k.ink;
    if (r.accent_btn && r.enabled)
        ink = IM_COL32(235, 255, 242, 255);  // bright on the green plate
    float x = plated ? rect.GetCenter().x - label.x * .5f : rect.Min.x + font * 1.1f;
    if(r.swatch598){
        ImVec2 center(x+font*.5f,cy);
        dl->AddCircleFilled(center,font*.42f,r.swatch598);
        dl->AddCircle(center,font*.45f,IM_COL32(30,22,16,255),24,1.5f);
        x+=font*1.35f;
    }
    shadow_text(dl, font, ImVec2(x, cy - label.y * .5f), ink, r.title.c_str(), wrap);
    float right = rect.Max.x - font * .6f;
    if (r.dot) {  // region circle at the far right; the value (latency) sits to its left
        float dot_r = font * .28f;
        ImU32 dc = r.dot_tint == 1 ? IM_COL32(80, 200, 110, 255)
                  : r.dot_tint == 2 ? IM_COL32(232, 184, 48, 255)
                  : r.dot_tint == 3 ? IM_COL32(255, 110, 96, 255)
                  : k.rule;
        dl->AddCircleFilled(ImVec2(right - dot_r, cy), dot_r, dc);
        right -= dot_r * 2 + font * .4f;
    }
    if (r.current)  // (the picker: the choice the row has now)
        diamond(dl, ImVec2(right - font * .3f, cy), font * .24f, k.glow);
    if (toggle) {
        ImRect slot(right - font * 2.6f, cy - font * .6f, right, cy + font * .6f);
        switch_mark(dl, slot, r.toggle == 1);
        right = slot.Min.x - font * .4f;  // value text sits to the switch's left
        if (!r.ping.empty()) {  // latency ms just left of the switch; the IP value shifts further left
            ImVec2 ps = ImGui::CalcTextSize(r.ping.c_str());
            ImU32 ping_ink = r.tint == 1 ? IM_COL32(80, 200, 110, 255)
                           : r.tint == 2 ? IM_COL32(232, 184, 48, 255)
                           : r.tint == 3 ? IM_COL32(255, 110, 96, 255)
                           : k.rule;
            shadow_text(dl, font, ImVec2(right - ps.x, cy - ps.y * .5f), ping_ink, r.ping.c_str());
            right -= ps.x + font * .5f;
        }
        if (r.cold)
            shadow_text(dl, font, ImVec2(slot.Min.x - font * .8f, cy - font * .5f), lit ? ink : t.warn, "*");
    }
        if (!r.value.empty() && !plated && !stepper) {
        std::string value = r.value + (r.cold ? " *" : "");
        float bs = stepper ? std::min(s.m.row * .84f, font * 2.3f) : 0;
        // a toggle row keeps its switch at the far right: the value occupies the room left of the switch slot
        float avail = stepper ? room - bs * 2 - font * .4f
                     : toggle ? room - font * 3.0f
                     : room - font * (r.menu ? 1.4f : .3f);
        fit(value, avail);
        ImVec2 size = ImGui::CalcTextSize(value.c_str());
        float vx = stepper ? right - room * .5f - size.x * .5f : right - size.x - (r.menu && r.enabled ? font * 1.1f : 0);
        ImU32 value_ink = r.warn ? IM_COL32(255, 110, 96, 255)
            : r.tint == 1 ? IM_COL32(80, 200, 110, 255)
            : r.tint == 2 ? IM_COL32(232, 184, 48, 255)
            : r.tint == 3 ? IM_COL32(255, 110, 96, 255)
            : !r.enabled ? t.text_off : lit ? ink : k.rule;
        shadow_text(dl, font, ImVec2(vx, cy - size.y * .5f), value_ink, value.c_str());
        if (r.menu && r.enabled) {  // (a tap lists the choices)
            float m = font * .26f, mx = right - font * .4f;
            dl->AddTriangleFilled(ImVec2(mx - m, cy - m * .55f), ImVec2(mx + m, cy - m * .55f), ImVec2(mx, cy + m * .65f),
                                  lit ? ink : k.rule);
        }
    }
    dl->PopClipRect();
}
// list: a dropdown's choices; else the view's rows (while a dropdown is open they keep its row marked, the focus being
// in the dropdown). The phone (touch_ui): taller rows, drawn by touch_row, with - and + on a number's; the keyboard's
// Delete ... Cancel six to a line, a dialog's choices as plates
#include "gesture_board659.inc"
void finger_scroll(ImGuiWindow *w);
#include "gesture_picker_draw667.inc"
void draw_rows(std::vector<Row> &rows, bool list = false) {
    auto *w = ImGui::GetCurrentWindow();
    bool touch = touch_ui();
    float font = ImGui::GetFontSize(), width = ImGui::GetContentRegionAvail().x;
    if (touch)
        width -= s.m.line * 3;  // (room for the scroll mark at the list's right: scroll_mark)
    bool keyboard_view = s.view == View::Keyboard && !list;
    bool passive = s.dropdown.open && !list;
    bool plated = touch && !list && (confirmation() || s.view == View::KeyCapture || s.view == View::Move);
    float gap = ImGui::GetStyle().ItemSpacing.x;
    float cell = (width - 9 * gap) / 10;
    float bs = std::min(s.m.row * .84f, font * 2.3f);  // (the phone: a - or + button's side)
    if (!list) {
        s.targets.clear();
        s.hovered.clear();
        s.pointing = false;
        s.dropdown.anchored = false;
    }
    if (!list && s.view == View::Gesture556) {
        gesture_board659(rows,width,passive);
        return;
    }
    if (!list && s.view == View::GesturePicker667) {
        drawGesturePicker667(rows,width);
        return;
    }
    std::function<void()> activate;
    std::function<void()> row_toggle;  // (the switch slot itself tapped: direct-join row)
    std::function<void(int)> adjust;  // (a - or + tapped: its row's, by step)
    int step = 0;
    int key_idx = 0, op_idx = 0, pair_idx = 0;  // self-drawn keyboard: separate counters for character keys, action keys and paired buttons
    auto &expanded=s.expanded598[list?1:0];
    auto &reveal=s.reveal598[list?1:0];
    std::string requested;
    if(touch && !list && passive && !s.expanded598[1].empty())
        for(const Row &parent:rows)if(parent.id==s.dropdown.row){
            s.optionHelp598=explain598(parent,false);break;
        }
    int pad_hit_action = -1, pad_hit_slot = -1;  // (a PadBind slot tapped: open its capture after the loop)
    // PadBind: fixed three-column switch layout. Track width/height are fixed; the label reserves the widest key
    // name, so the three switch columns line up whether a slot is on/off and regardless of the label's length.
    float pad_track_w = std::min(s.m.row * 1.15f, font * 2.5f);
    float pad_track_h = std::min(s.m.row * .72f, font * 1.6f);
    float pad_label_gap = font * .75f;
    float pad_slot_gap = font * 1.5f;
    float pad_label_w = 0;
    for (int a = 0; a < PAD_ACTIONS; a++)
        pad_label_w = std::max(pad_label_w, ImGui::CalcTextSize(pad_name_for(a)).x);
    pad_label_w = std::max(pad_label_w, ImGui::CalcTextSize("\u2026").x);
    float pad_unit = pad_track_w + pad_label_gap + pad_label_w + pad_slot_gap;
    float pad_area_w = pad_track_w * PAD_SLOTS + pad_label_gap * PAD_SLOTS + pad_label_w * PAD_SLOTS
                     + pad_slot_gap * (PAD_SLOTS - 1);
    const bool twoColumns = touch && !list &&
        (s.view == View::Main || s.view == View::TouchFunctions || s.view == View::TouchButtons ||
         s.view == View::Yuzu || s.view == View::NetworkRecomp);
    bool inTable = false;
    int section = 0;
    int tableColumn = 0;
    for (int i = 0; i < (int)rows.size(); i++) {
        Row &r = rows[i];
        if (s.view == View::TouchFunctions && r.id == "tf.back" && inTable) {
            ImGui::EndTable();
            inTable = false;
        }
        if (r.header && inTable) {
            ImGui::EndTable();
            inTable = false;
        }
        if (r.header) {  // (a section's title: accent-coloured, a little apart from the rows above it)
            ImVec2 p = ImGui::GetCursorScreenPos();
            float h = font * (i ? 2.2f : 1.6f);
            ImGui::Dummy(ImVec2(width, h));
            w->DrawList->AddText(ImGui::GetFont(), font, ImVec2(p.x + font * .25f, p.y + h - font * 1.35f),
                                 theme().accent, r.title.c_str());
            float end = p.x + font * .75f + ImGui::CalcTextSize(r.title.c_str()).x, y = p.y + h - font * .85f;
            if (touch && end < p.x + width)  // (the phone: a rule after it, as the game's section titles)
                w->DrawList->AddLine(ImVec2(end, y), ImVec2(p.x + width, y), fade(theme().accent, .45f),
                                     std::max(1.f, s.m.line * .5f));
            continue;
        }
        const bool grouped = twoColumns && r.wide == 0 && r.id != "tf.back";
        if (!grouped && inTable) {
            ImGui::EndTable();
            inTable = false;
        }
        if (grouped && !inTable) {
            const std::string tableId = "settings-columns-" + std::to_string(section++);
            ImGui::PushStyleVar(ImGuiStyleVar_CellPadding,{gap*.45f,0});
            inTable = ImGui::BeginTable(tableId.c_str(),2,ImGuiTableFlags_SizingStretchSame |
                ImGuiTableFlags_NoSavedSettings | ImGuiTableFlags_NoPadOuterX,{width,0});
            ImGui::PopStyleVar();
            tableColumn = 0;
        }
        if (inTable) {
            if (tableColumn == 0) ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(tableColumn);
            tableColumn = 1-tableColumn;
        }
        bool key = keyboard_view && r.keycap;
        bool paired = r.wide > 0;
        bool grid = key || (paired && touch) || (touch && keyboard_view);
        int per_line = paired ? r.wide : key ? 10 : 6;
        int column = paired ? pair_idx++ : key ? key_idx++ : op_idx++;
        float rw = inTable ? ImGui::GetContentRegionAvail().x : !grid ? width : !touch ? cell : (width - (per_line - 1) * gap) / per_line;
        if (grid && column % per_line)
            ImGui::SameLine();
        ImVec2 p = ImGui::GetCursorScreenPos();
        const bool hasHelp=touch && !keyboard_view && !r.keycap;
        float question=hasHelp?std::min(s.m.row*.84f,rw*.16f):0.f;
        const float left598=p.x;
        const float helpWidth=rw;
        p.x+=question;rw-=question;
        bool stepper = touch && r.number && r.adjust && !grid;
        bool second_stepper = touch && r.second_adjust && !grid;
        bool toggle = touch && r.toggle >= 0 && r.enabled;
        // (the phone: the title wraps before the value's room - a switch, - value +, or the value)
        float ping_room = (toggle && !r.ping.empty()) ? font * 1.8f : 0;  // latency label beside the switch
        float toggle_room = toggle ? (!stepper && !r.value.empty() ? font * 3.6f + rw * .34f : font * 3.6f) + ping_room : 0;
        float stepper_room = (stepper ? bs * 2 + font * 5.8f : 0) +
                             (second_stepper ? bs * 2 + font * 5.8f : 0);
        float room = toggle && stepper ? toggle_room + stepper_room
                   : toggle ? toggle_room : stepper ? stepper_room : r.value.empty() ? 0 : rw * .42f;
        if (touch && r.strength) room = rw * .49f;
        float wrap = touch ? std::max(font, rw - font * (grid || plated ? 1.2f : 1.9f) - room - (r.swatch598?1.35f*font:0.f))
                           : std::max(font, rw * (r.action ? 1.f : .58f) - font);
        ImVec2 label = ImGui::CalcTextSize(r.title.c_str(), nullptr, false, wrap);
        float h = touch ? grid ? s.m.row : std::max(s.m.row, label.y + font * .9f)
                  : grid ? font * 2
                         : std::max(font * 2.1f, label.y + font * .8f);
        ImGui::PushID(r.id.c_str());
        if(hasHelp){
            bool down=false;
            ImRect q(left598,p.y,p.x,p.y+h);
            bool hit=touch_button("###help598",q,!passive,&down);
            bool shown=expanded==r.id;
            if(hit && !passive){requested=r.id;s.swallow=true;}
            const ImVec2 center=q.GetCenter();
            float radius=std::min(question*.36f,font*.71f);
            auto gold=IM_COL32(255,220,118,255),dark=IM_COL32(47,34,19,255);
            w->DrawList->AddCircleFilled(center,radius,shown||down?gold:dark,32);
            w->DrawList->AddCircle(center,radius,gold,32,std::max(1.f,s.m.line*.55f));
            float size=radius*1.57f;
            auto extent=ImGui::GetFont()->CalcTextSizeA(size,FLT_MAX,0,"?");
            w->DrawList->AddText(ImGui::GetFont(),size,{center.x-extent.x*.5f,center.y-extent.y*.5f},
                                shown||down?dark:gold,"?");
            ImGui::SetCursorScreenPos(p);
        }
        ImGuiID id = w->GetID("row");
        ImRect rect(p, ImVec2(p.x + rw, p.y + h));
        bool selected = passive ? r.id == s.dropdown.row : s.focus == r.id;
        if (passive && selected)
            s.dropdown.anchor = rect, s.dropdown.anchored = true;
        const Theme &t = theme();
        ImVec4 clear(0, 0, 0, 0);  // (the phone: touch_row draws it)
        ImVec4 accent_green = vec(IM_COL32(40, 128, 80, 235));
        ImVec4 accent_green_hover = vec(IM_COL32(62, 168, 102, 240));
        ImGui::PushStyleColor(ImGuiCol_Button,
                              touch ? clear : r.accent_btn ? accent_green
                                            : vec(selected && r.enabled ? t.row_focus : t.row));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered,
                              touch ? clear : r.accent_btn ? accent_green_hover
                                            : vec(selected && r.enabled ? t.row_focus : t.row_hover));
        ImGui::PushStyleColor(ImGuiCol_ButtonActive, touch ? clear : r.accent_btn ? accent_green : vec(t.row_focus));
        ImGui::PushStyleColor(ImGuiCol_NavCursor, ImVec4(0, 0, 0, 0));
        ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, t.rounding);
        ImGui::BeginDisabled(!r.enabled);
        if (stepper)
            ImGui::SetNextItemAllowOverlap();  // (its - and + are over it)
        // The switch slot (direct-join row) is its own hit target: shrink the row-body button so it never overlaps
        // the slot, otherwise the lower full-width Button swallows the slot tap.
        float slot_w = (r.toggle_action && r.enabled) ? font * 3.2f : 0;
        float row_w = std::max(1.f,r.pad_action >= 0 ? rw - pad_area_w : rw - slot_w);
        bool clicked = ImGui::Button("###row", ImVec2(row_w, h));
        bool held = ImGui::IsItemActive();
        ImGui::EndDisabled();
        ImGui::PopStyleVar();
        ImGui::PopStyleColor(4);
        if (!list && ImGui::IsItemHovered())
            s.hovered = r.id;
        if (!list && ImGui::IsItemHovered(ImGuiHoveredFlags_NoNavOverride))
            s.pointing = true;
        if (touch) {
            if (selected && r.enabled && !passive)
                own_focus(w, id, rect);
            touch_row(w->DrawList, r, rect, selected && r.enabled, held, grid || plated, label, wrap, room, toggle,
                      stepper || second_stepper);
            if (toggle && r.toggle_action && r.enabled) {  // switch slot: its own tap target, separate from the row body
                float tr = rect.Max.x - font * .6f, tcy = rect.GetCenter().y;
                ImRect tslot(tr - font * 2.6f, tcy - font * .6f, tr, tcy + font * .6f);
                ImGui::SetNextItemAllowOverlap();
                ImGui::SetCursorScreenPos(tslot.Min);
                ImGui::PushItemFlag(ImGuiItemFlags_NoNav, true);
                bool thit = ImGui::InvisibleButton("###tslot", ImVec2(tslot.GetWidth(), tslot.GetHeight()),
                                                   ImGuiButtonFlags_PressedOnClickRelease);
                ImGui::PopItemFlag();
                if (thit && !s.swallow) { focus(r.id); s.swallow = true; row_toggle = r.toggle_action; }
            }
            if (r.strength) {
                const float left = rect.Max.x - room;
                const float right = std::max(left + 1.f, rect.Max.x - 3.65f * font);
                const float cy = rect.GetCenter().y;
                const auto &io = ImGui::GetIO();
                if (held && !passive && ImGui::IsMouseClicked(0) && io.MousePos.x >= left - font * .4f) {
                    s.vibrationDrag = ImGui::GetActiveID();
                    s.drag = {};
                    focus(r.id);
                }
                if (held && s.vibrationDrag && s.vibrationDrag == ImGui::GetActiveID()) {
                    float ratio = std::clamp((io.MousePos.x - left) / (right - left), 0.f, 1.f);
                    *r.strength = (int)std::round(200.f * ratio);
                }
                const float x = left + (right - left) * *r.strength / 200.f;
                const auto &look = touch_look();
                float thickness = std::max(3.f, font * .24f);
                w->DrawList->AddLine({left,cy}, {right,cy}, IM_COL32(107,99,86,210), thickness);
                w->DrawList->AddLine({left,cy}, {x,cy}, IM_COL32(232,173,60,255), thickness);
                w->DrawList->AddCircleFilled({x,cy}, font * .39f, IM_COL32(255,219,132,255));
                w->DrawList->AddCircle({x,cy}, font * .39f, IM_COL32(78,51,20,255));
                char percent[12];
                snprintf(percent, sizeof percent, "%d%%", *r.strength);
                auto size = ImGui::CalcTextSize(percent);
                w->DrawList->AddText({rect.Max.x - font * .45f - size.x,cy - size.y * .5f},look.ink,percent);
                if (s.revealVibration && r.id == "vibration.weapon") {
                    if (rect.Max.y > w->ClipRect.Max.y) ImGui::SetScrollHereY(1.f);
                    s.revealVibration = false;
                }
            } else if (stepper || second_stepper) {  // paired - / + controls
                ImVec2 next = ImGui::GetCursorScreenPos();
                float right = rect.Max.x - font * .6f - (toggle && r.toggle_action ? font * 3.2f : 0), cy = rect.GetCenter().y;
                float right_edge = right;
                for (int set = second_stepper ? 1 : 0; set >= 0; --set) {
                    const auto &fn = set ? r.second_adjust : r.adjust;
                    if (!fn) continue;
                    const std::string &value = set ? r.second_value : r.value;
                    const float set_right = right_edge;
                    const float value_width = font * 2.8f;
                    ImVec2 value_size = ImGui::CalcTextSize(value.c_str());
                    const float value_center = set_right - bs - value_width * .5f;
                    w->DrawList->AddText(ImVec2(value_center - value_size.x * .5f,
                                                  cy - value_size.y * .5f),
                                         touch_look().ink, value.c_str());
                    for (int d = -1; d <= 1; d += 2) {
                        float x = d < 0 ? set_right - bs * 2 - value_width : set_right - bs;
                        ImRect b(x, cy - bs * .5f, x + bs, cy + bs * .5f);
                        ImGui::SetCursorScreenPos(b.Min);
                        ImGui::PushItemFlag(ImGuiItemFlags_NoNav, true);
                        ImGui::PushItemFlag(ImGuiItemFlags_ButtonRepeat, true);
                        ImGui::BeginDisabled(!r.enabled);
                        std::string button_id = (set ? "###distance" : "###delay");
                        button_id += d < 0 ? "less" : "more";
                        bool hit = ImGui::InvisibleButton(button_id.c_str(), ImVec2(bs, bs),
                                                          ImGuiButtonFlags_PressedOnClickRelease);
                        bool down = ImGui::IsItemActive();
                        ImGui::EndDisabled();
                        ImGui::PopItemFlag();
                        ImGui::PopItemFlag();
                        if (hit && r.enabled && !s.swallow)
                            step = d, adjust = fn, focus(r.id);
                        plate(w->DrawList, b, s.m.line * .8f, down, r.enabled);
                        sign(w->DrawList, b.GetCenter(), bs * .24f, d > 0, down ? touch_look().glow : touch_look().ink,
                             std::max(2.f, s.m.line * 1.4f));
                    }
                    right_edge = set_right - bs * 2 - value_width - font * .35f;
                }
                if (s.view == View::NetworkRecomp && r.id == "port") {
                    ImGui::SetCursorScreenPos({right-room+bs,rect.Min.y});
                    if (ImGui::InvisibleButton("###edit_port", {room-2*bs,rect.GetHeight()}) && !s.swallow) {
                        focus(r.id);
                        s.port_input.clear();
                        s.inline_open_ns = SDL_GetTicksNS();
                        s.inline_field = 2;
                    }
                }
                ImGui::SetCursorScreenPos(next);
            }
            if (r.pad_action >= 0 && r.enabled) {  // three fixed-column switch slots; track on the left, key name right
                const Look &lk = touch_look();
                float cy = rect.GetCenter().y;
                bool rec_row = r.pad_action == s.capture_pad_action;
                const char *empty = "";
                float right = rect.Max.x - font * .6f;
                // rightmost track edge: leave its label (label_w + gap) inside the panel so the right slot's key name shows.
                float right_track = right - pad_label_w - pad_label_gap;
                for (int slot = 0; slot < PAD_SLOTS; slot++) {
                    int k = r.pad_slot[slot];
                    bool rec_slot = rec_row && slot == s.capture_pad_slot;
                    const char *nm = rec_slot ? "\u2026" : (k >= 0 ? pad_name_for(k) : empty);
                    ImVec2 ns = ImGui::CalcTextSize(nm);
                    float colx = right_track - pad_track_w - (PAD_SLOTS - 1 - slot) * pad_unit;  // slot 0 leftmost, slot 2 rightmost
                    ImRect boxr(colx, cy - pad_track_h * .5f, colx + pad_track_w, cy + pad_track_h * .5f);
                    ImRect cell(colx, rect.Min.y, colx + pad_unit, rect.Max.y);  // (tap target spans the row's full height)
                    ImGui::SetCursorScreenPos(cell.Min);
                    ImGui::PushID((void *)(intptr_t)(slot + 1));
                    ImGui::PushItemFlag(ImGuiItemFlags_NoNav, true);
                    bool hit = ImGui::InvisibleButton("###padslot", ImVec2(pad_unit, rect.GetHeight()),
                                                     ImGuiButtonFlags_PressedOnClickRelease);
                    ImGui::PopItemFlag();
                    ImGui::PopID();
                    int state = rec_slot ? 2 : k >= 0 ? 1 : 0;
                    switch_mark(w->DrawList, boxr, state);
                    ImU32 col = rec_slot ? IM_COL32(255, 232, 144, 255)
                                : k >= 0 ? (selected ? lk.ink : IM_COL32(184, 232, 176, 255))
                                         : lk.dim;
                    shadow_text(w->DrawList, font, ImVec2(boxr.Max.x + pad_label_gap, cy - ns.y * .5f), col, nm);
                    if (hit && !s.swallow) { pad_hit_action = r.pad_action; pad_hit_slot = slot; focus(r.id); }
                }
            }
            if(hasHelp){
                float gapY=ImGui::GetStyle().ItemSpacing.y;
                // Independent switches and pad slots may have moved the cursor into the row.
                ImGui::SetCursorScreenPos({left598,rect.Max.y});
                ImGui::Dummy({0,0});
                if(expanded==r.id){
                    const std::string body=explain598(r,list);
                    float size=font*.91f, inset=font*.55f;
                    float wrapWidth=std::max(font,helpWidth-2*inset);
                    float height=ImGui::GetFont()->CalcTextSizeA(size,FLT_MAX,wrapWidth,body.c_str()).y+2*inset;
                    ImVec2 at=ImGui::GetCursorScreenPos();
                    ImRect box(at,{at.x+helpWidth,at.y+height});
                    ImGui::Dummy({helpWidth,height});
                    w->DrawList->AddRectFilled(box.Min,box.Max,IM_COL32(255,225,121,255),font*.18f);
                    w->DrawList->AddRect(box.Min,box.Max,IM_COL32(123,82,21,255),font*.18f,0,std::max(1.f,s.m.line*.5f));
                    w->DrawList->AddText(ImGui::GetFont(),size,{at.x+inset,at.y+inset},
                        IM_COL32(48,31,12,255),body.c_str(),nullptr,wrapWidth);
                    if(reveal && !passive){
                        float delta=std::min(rect.Min.y-w->InnerRect.Min.y,
                                             std::max(0.f,box.Max.y+gapY-w->InnerRect.Max.y));
                        if(fabsf(delta)>.5f)ImGui::SetScrollY(w,std::max(0.f,w->Scroll.y+delta));
                        reveal=false;
                    }
                }
            }
            s.targets.push_back({r.id, rect.GetCenter(), r.enabled});
            ImGui::PopID();
            if (clicked && r.enabled && !s.swallow) {
                focus(r.id);
                activate = r.activate;
            }
            continue;
        }
        if (selected && r.enabled) {
            if (!passive)
                own_focus(w, id, rect);
            if (t.bar)
                w->DrawList->AddRectFilled(rect.Min, ImVec2(rect.Min.x + font * .22f, rect.Max.y), t.accent,
                                           t.rounding, ImDrawFlags_RoundCornersLeft);
            else if (!t.game)
                w->DrawList->AddRect(rect.Min, rect.Max, t.accent, t.rounding, 0, 2.f);
        }
        if (t.game && !grid)  // (Hunter: a line under each row)
            w->DrawList->AddLine(ImVec2(rect.Min.x, rect.Max.y + ImGui::GetStyle().ItemSpacing.y * .5f),
                                 ImVec2(rect.Max.x, rect.Max.y + ImGui::GetStyle().ItemSpacing.y * .5f), t.divider,
                                 2.f);
        w->DrawList->PushClipRect(rect.Min, rect.Max, true);
        ImU32 ink = !r.enabled ? t.text_off : selected && t.bar ? t.accent_bright : t.text;
        if (r.accent_btn && r.enabled)
            ink = IM_COL32(235, 255, 242, 255);
        ImU32 value_ink = r.warn ? IM_COL32(255, 110, 96, 255)
            : r.tint == 1 ? IM_COL32(80, 200, 110, 255)
            : r.tint == 2 ? IM_COL32(232, 184, 48, 255)
            : r.tint == 3 ? IM_COL32(255, 110, 96, 255)
            : ink;
        if (r.current)  // (the dropdown's choice now: a bar on its left)
            w->DrawList->AddRectFilled(rect.Min, ImVec2(rect.Min.x + font * .22f, rect.Max.y), t.accent,
                                       t.rounding, ImDrawFlags_RoundCornersLeft);
        w->DrawList->AddText(ImGui::GetFont(), font, ImVec2(p.x + font * .5f, p.y + (h - label.y) * .5f), ink,
                             r.title.c_str(), nullptr, wrap);
        float arrow = 0;
        if (r.menu && r.enabled) {  // (Confirm opens a dropdown: an arrow after the value)
            arrow = font * 1.1f;
            ImGui::RenderArrow(w->DrawList, ImVec2(p.x + rw - font * .5f - font * .7f, p.y + (h - font) * .5f), ink,
                               s.dropdown.open && s.dropdown.row == r.id ? ImGuiDir_Up : ImGuiDir_Down, .7f);
        }
        float dot_w = 0;
        if (r.dot) {  // region circle at the far right; the value (latency) sits to its left
            float dot_r = font * .28f;
            ImU32 dc = r.dot_tint == 1 ? IM_COL32(80, 200, 110, 255)
                     : r.dot_tint == 2 ? IM_COL32(232, 184, 48, 255)
                     : r.dot_tint == 3 ? IM_COL32(255, 110, 96, 255)
                     : t.text_off;
            w->DrawList->AddCircleFilled(ImVec2(p.x + rw - font * .5f - dot_r, p.y + (h - font) * .5f), dot_r, dc);
            dot_w = dot_r * 2 + font * .4f;
        }
        if (r.toggle >= 0 && r.enabled && r.toggle_action) {  // switch slot: its own tap target, drawn rightmost
            float tx = p.x + rw - font * .6f, tcy = p.y + (h - font) * .5f;
            ImRect tslot(tx - font * 2.6f, tcy - font * .6f, tx, tcy + font * .6f);
            switch_mark(w->DrawList, tslot, r.toggle == 1);
            dot_w += font * 2.6f + font * .4f;
            ImGui::SetNextItemAllowOverlap();
            ImGui::SetCursorScreenPos(tslot.Min);
            ImGui::PushItemFlag(ImGuiItemFlags_NoNav, true);
            bool thit = ImGui::InvisibleButton("###tslot", ImVec2(tslot.GetWidth(), tslot.GetHeight()),
                                              ImGuiButtonFlags_PressedOnClickRelease);
            ImGui::PopItemFlag();
            if (thit && !s.swallow) { focus(r.id); s.swallow = true; row_toggle = r.toggle_action; }
        }
        if (!r.ping.empty()) {  // latency ms at the far right; the value sits to its left
            auto ps = ImGui::CalcTextSize(r.ping.c_str());
            w->DrawList->AddText(ImVec2(p.x + rw - font * .5f - arrow - dot_w - ps.x, p.y + (h - font) * .5f), value_ink,
                                 r.ping.c_str());
            dot_w += ps.x + font * .4f;
        }
        if (!r.value.empty()) {
            std::string value = r.value + (r.cold ? " *" : "");
            fit(value, rw * .38f - font - arrow - dot_w);
            auto sz = ImGui::CalcTextSize(value.c_str());
            w->DrawList->AddText(ImVec2(p.x + rw - font * .5f - arrow - dot_w - sz.x, p.y + (h - font) * .5f), value_ink,
                                 value.c_str());
        }
        w->DrawList->PopClipRect();
        s.targets.push_back({r.id, rect.GetCenter(), r.enabled});
        ImGui::PopID();
        if (clicked && r.enabled && !s.swallow) {
            focus(r.id);
            activate = r.activate;
        }
    }
    if (inTable) ImGui::EndTable();
    if(!requested.empty()){
        expanded=requested==expanded?std::string():requested;
        reveal=!expanded.empty();
        return;
    }
    if (adjust)
        adjust(step);
    if (pad_hit_action >= 0)
        begin_pad_capture(pad_hit_action, pad_hit_slot);
    else if (row_toggle)
        row_toggle();
    else if (activate)
        activate();
}
// The open dropdown, a window of its own over the menu: under its row, at the right, or above the row when there is
// more room there; it scrolls when it doesn't fit. scale, base: the menu's (settings_panel)
void draw_dropdown(std::vector<Row> &options, float scale, float base) {
    ImGuiViewport *vp = ImGui::GetMainViewport();
    const ImGuiStyle &style = ImGui::GetStyle();
    float font = base * scale, longest = 0;
    for (const auto &o : options)
        longest = std::max(longest, ImGui::CalcTextSize(o.title.c_str()).x * scale);
    const ImRect &a = s.dropdown.anchor;
    float w = std::clamp(longest + font * 2 + style.WindowPadding.x * 2, a.GetWidth() * .4f, a.GetWidth());
    float h = options.size() * (font * 2.1f + style.ItemSpacing.y) - style.ItemSpacing.y + style.WindowPadding.y * 2;
    float below = vp->WorkPos.y + vp->WorkSize.y - a.Max.y, above = a.Min.y - vp->WorkPos.y;
    bool up = h > below && above > below;
    h = std::min(h, up ? above : below);
    ImGui::SetNextWindowPos(ImVec2(a.Max.x - w, up ? a.Min.y - h : a.Max.y), ImGuiCond_Always);
    ImGui::SetNextWindowSize(ImVec2(w, h), ImGuiCond_Always);
    ImGui::PushStyleColor(ImGuiCol_WindowBg, vec(theme().popup));
    ImGui::PushStyleColor(ImGuiCol_Border, vec(theme().edge));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 1.f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, theme().rounding);
    ImGui::Begin("Settings##dropdown", nullptr,
                 ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove |
                     ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings);
    ImGui::SetWindowFontScale(scale);
    draw_rows(options, true);
    s.dropdown.hovered = ImGui::IsWindowHovered();
    ImGui::End();
    ImGui::PopStyleVar(2);
    ImGui::PopStyleColor(2);
}
void draw_frame(ImGuiWindow *w, const Theme &look) {
    if (look.game) xth_ui::border(w);
}
// The corner grip that sizes the menu (mouse_drag): three short lines across the bottom right corner
float grip_size() { return ImGui::GetFontSize() * 1.3f; }
void draw_grip(ImGuiWindow *w, const Theme &look) {
    ImVec2 corner(w->Pos.x + w->Size.x, w->Pos.y + w->Size.y);
    float g = grip_size(), inset = look.bar ? g * .35f : g * .2f;
    bool lit =
        s.dragging == 2 || ImRect(ImVec2(corner.x - g, corner.y - g), corner).Contains(ImGui::GetIO().MousePos);
    w->DrawList->PushClipRectFullScreen();
    for (int i = 1; i <= 3; i++) {
        float d = g * .22f * i;
        w->DrawList->AddLine(ImVec2(corner.x - inset - d, corner.y - inset),
                             ImVec2(corner.x - inset, corner.y - inset - d), lit ? look.accent : look.text_off, 1.5f);
    }
    w->DrawList->PopClipRect();
}
// The mouse on the menu, before it is drawn: a press on its top part (the tabs, or a dialog's title) and a drag moves
// it, one on the grip at its bottom right corner sizes it. Either one detaches it (Menu Options: Attach menu puts it back).
// The drawing in a window of its own: beside the list when the screen is wide enough (as tall as the list, or as its own
// content), over the list when it is not (fixed_h: a short window, the list below it)
void draw_bind_window(ImVec2 pos, float width, float min_h, float fixed_h, float scale, float margin, const Theme &look) {
    ImGuiViewport *vp = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(pos, ImGuiCond_Always);
    if (fixed_h > 0)
        ImGui::SetNextWindowSize(ImVec2(width, fixed_h), ImGuiCond_Always);
    else
        ImGui::SetNextWindowSizeConstraints(ImVec2(width, std::min(min_h, vp->WorkSize.y - 2 * margin)),
                                            ImVec2(width, std::max(min_h, vp->WorkSize.y - 2 * margin)));
    ImGui::Begin("Settings##bind", nullptr,
                 (fixed_h > 0 ? ImGuiWindowFlags_NoScrollbar : ImGuiWindowFlags_AlwaysAutoResize) | ImGuiWindowFlags_NoCollapse |
                     ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoMove |
                     ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoNavInputs | ImGuiWindowFlags_NoNavFocus |
                     ImGuiWindowFlags_NoFocusOnAppearing);
    ImGui::SetWindowFontScale(scale);
    float fs = ImGui::GetFontSize();
    if (fixed_h > 0)
        draw_bind_view(ImGui::GetContentRegionAvail().x, fixed_h - fs * 9.f, false);
    else
        draw_bind_view(ImGui::GetContentRegionAvail().x, vp->WorkSize.y - 2 * margin - fs * 14.f, true);
    g_bv_pointing |= ImGui::IsWindowHovered(ImGuiHoveredFlags_RootAndChildWindows | ImGuiHoveredFlags_AllowWhenBlockedByActiveItem);  // (a click anywhere in this window is not a mouse button chosen)
    draw_frame(ImGui::GetCurrentWindow(), look);
    ImGui::End();
}
void mouse_drag(ImGuiViewport *vp, float width) {
    ImGuiIO &io = ImGui::GetIO();
    auto *w = ImGui::FindWindowByName("Settings##main");
    if (!w || s.view == View::Move)
        return;
    if (ImGui::IsMouseClicked(ImGuiMouseButton_Left) && !s.dropdown.open) {
        float g = grip_size();
        ImVec2 corner(w->Pos.x + w->Size.x, w->Pos.y + w->Size.y);
        s.dragged = false;
        bool grip = ImRect(ImVec2(corner.x - g, corner.y - g), corner).Contains(io.MousePos);
        bool top = ImRect(w->Pos, ImVec2(corner.x, w->Pos.y + s.header_bottom)).Contains(io.MousePos);
        s.dragging = grip ? 2 : top ? 1 : 0;
        s.drag_mouse = io.MousePos;
        s.drag_from = s.dragging == 2 ? w->Size : w->Pos;
    }
    if (!s.dragging)
        return;
    if (!ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
        s.dragging = 0;
        return;
    }
    ImVec2 d(io.MousePos.x - s.drag_mouse.x, io.MousePos.y - s.drag_mouse.y);
    if (!s.dragged && d.x * d.x + d.y * d.y < io.MouseDragThreshold * io.MouseDragThreshold)
        return;
    s.dragged = true;
    if (!s.floating) {
        s.floating = true;
        s.move_position = w->Pos;
    }
    if (s.dragging == 2) {
        s.custom_size = ImVec2(s.drag_from.x + d.x, s.drag_from.y + d.y);
        s.move_position = w->Pos;
    } else {
        float h = w->Size.y;
        s.move_position.x = std::clamp(s.drag_from.x + d.x, vp->WorkPos.x - width * .5f,
                                       vp->WorkPos.x + vp->WorkSize.x - width * .5f);
        s.move_position.y = std::clamp(s.drag_from.y + d.y, vp->WorkPos.y,
                                       vp->WorkPos.y + std::max(0.f, vp->WorkSize.y - h * .25f));
    }
    s.position_override = true;
}
// Back (B, Esc, the Android Back key, F1 / the chord: request_back), and a click away from an open dropdown
void back_keys(bool *open) {
    if (settings_panel_pad_capturing()) return;  // waiting for a PadBind press: B/Esc/Back must not cancel or leave the page
    if (SDL_GetTicksNS() < s.pad_cooldown_until) return;  // just landed a capture: ignore the captured button's back-key tail
    if (request_back.exchange(false) || pressed(ImGuiKey_GamepadFaceRight) || pressed(ImGuiKey_Escape) ||
        pressed(ImGuiKey_AppBack))
        ask_back(open);
    if (s.dropdown.open && ImGui::IsMouseClicked(ImGuiMouseButton_Left) && !s.dropdown.hovered) {
        close_dropdown();  // (a click elsewhere: on a row, it acts as it does with no dropdown open - but the phone's
        s.swallow = touch_ui();  // picker covers the menu: the tap only closes it)
    }
}
// The tabs' keys: Save from anywhere on a tab (the top face button, or Ctrl+S), L / R the tab before / after
void page_keys() {
    if ((pressed(ImGuiKey_GamepadFaceUp) || (ImGui::GetIO().KeyCtrl && pressed(ImGuiKey_S))) && dirty() &&
        !s.dropdown.open)
        s.command = Command::Save;
    if (pressed(ImGuiKey_GamepadR1))
        first_page((s.page + 1) % PAGES);
    if (pressed(ImGuiKey_GamepadL1))
        first_page((s.page + PAGES - 1) % PAGES);
}
// The Keyboard view's keys from a real keyboard: typed text, Backspace / Delete, Ctrl+V / Ctrl+A, Enter; L / R move
// the cursor
void keyboard_keys() {
    ImGuiIO &io = ImGui::GetIO();
    for (ImWchar ch : io.InputQueueCharacters) {
        char utf8[5];
        int n = ImTextCharToUtf8(utf8, ch);
        utf8[n] = 0;
        insert(utf8);
    }
    if (pressed(ImGuiKey_Backspace, true))
        erase_previous();
    if (io.KeyCtrl && pressed(ImGuiKey_V)) {
        char *clip = SDL_GetClipboardText();
        if (clip) {
            insert(clip);
            SDL_free(clip);
        }
    }
    if (io.KeyCtrl && pressed(ImGuiKey_A))
        s.keyboard.select_all = true;
    if (pressed(ImGuiKey_Delete, true) && s.keyboard.select_all)
        erase_previous();
    else if (pressed(ImGuiKey_Delete, true) && s.keyboard.cursor < s.keyboard.buffer.size()) {
        size_t n = s.keyboard.cursor + 1;
        while (n < s.keyboard.buffer.size() && ((unsigned char)s.keyboard.buffer[n] & 0xc0) == 0x80)
            ++n;
        s.keyboard.buffer.erase(s.keyboard.cursor, n - s.keyboard.cursor);
    }
    if (pressed(ImGuiKey_GamepadL1, true) && s.keyboard.cursor) {
        --s.keyboard.cursor;
        while (s.keyboard.cursor && ((unsigned char)s.keyboard.buffer[s.keyboard.cursor] & 0xc0) == 0x80)
            --s.keyboard.cursor;
    }
    if (pressed(ImGuiKey_GamepadR1, true) && s.keyboard.cursor < s.keyboard.buffer.size()) {
        ++s.keyboard.cursor;
        while (s.keyboard.cursor < s.keyboard.buffer.size() &&
               ((unsigned char)s.keyboard.buffer[s.keyboard.cursor] & 0xc0) == 0x80)
            ++s.keyboard.cursor;
    }
    if (pressed(ImGuiKey_Enter))
        accept_keyboard();
}
// Close the inline direct-row keyboard when it should: focus moves to another row, a tap lands on empty space,
// or the IME hid its soft keyboard (down-arrow / back). Enter already commits and closes inside inline_keys.
void inline_dismiss_check() {
    if (!s.inline_field) return;
    if (s.focus != (s.inline_field == 2 ? "port" : "yuzu.direct")) { s.inline_field = 0; return; }
    if (ImGui::IsMouseClicked(ImGuiMouseButton_Left) && !s.pointing) { s.inline_field = 0; return; }
    SDL_Window *w = ui_window();
    uint64_t now = SDL_GetTicksNS();
    if (w && now - s.inline_open_ns > 400ULL * 1000 * 1000 && !SDL_ScreenKeyboardShown(w))
        s.inline_field = 0;
}
// Inline edit of the direct IP row: system soft keyboard text lands in the ImGui IO queue (the overlay forwards
// SDL_EVENT_TEXT_INPUT); consume it into the selected draft field, Backspace deletes. No sub-page.
void inline_keys() {
    ImGuiIO &io = ImGui::GetIO();
    if (s.inline_field == 2) {
        bool submit = pressed(ImGuiKey_Enter);
        for (ImWchar ch : io.InputQueueCharacters) {
            if (ch >= '0' && ch <= '9' && s.port_input.size() < 5) s.port_input += static_cast<char>(ch);
            else if (ch == '\n' || ch == '\r') submit = true;
        }
        if (pressed(ImGuiKey_Backspace, true) && !s.port_input.empty()) s.port_input.pop_back();
        if (submit) {
            const int port = std::atoi(s.port_input.c_str());
            if (port >= lo("Port") && port <= hi("Port")) {
                s.draft.ldn_port = port;
                s.inline_field = 0;
            }
        }
        return;
    }
    char *field = s.draft.yuzu_host;  // single host[:port] field
    const size_t cap = sizeof s.draft.yuzu_host;
    auto host_char = [](char c) {
        return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
               c == '.' || c == '-' || c == ':';
    };
    // A run of characters arriving in one frame is a paste (or IME completion): replace the existing host rather
    // than appending to it; a single keystroke still appends.
    bool submit = false;
    bool paste = io.InputQueueCharacters.Size >= 2;
    if (paste) field[0] = '\0';
    for (ImWchar ch : io.InputQueueCharacters) {
        if (ch == 0x0A || ch == 0x0D) { submit = true; continue; }  // IME confirm sends a newline as TEXT_INPUT
        if (ch == 0xFF1A) ch = ':';  // full-width colon (CJK IME) -> half-width ':'
        char utf8[5];
        int n = ImTextCharToUtf8(utf8, ch);
        utf8[n] = 0;
        if (n <= 0 || (unsigned char)utf8[0] < 0x20 || utf8[0] == 0x7f) continue;  // drop tabs / ctrl
        if (!host_char(utf8[0])) continue;  // host chars: digits, letters, . - : (port goes after the colon)
        size_t len = strlen(field);
        if (len + (size_t)n >= cap - 1) break;
        memcpy(field + len, utf8, n);
        field[len + n] = 0;
    }
    // PC: Ctrl+V pastes the clipboard over the whole field (non-ASCII dropped, full-width colon normalized).
    if (io.KeyCtrl && pressed(ImGuiKey_V)) {
        char *clip = SDL_GetClipboardText();
        if (clip) {
            std::string clip_s = clip;
            size_t cp;
            while ((cp = clip_s.find("\xEF\xBC\x9A")) != std::string::npos) clip_s.replace(cp, 3, ":");
            field[0] = '\0';
            for (const char *q = clip_s.c_str(); *q; ++q) {
                unsigned char u = (unsigned char)*q;
                if (u < 0x20 || u == 0x7f || u >= 0x80) continue;
                if (!host_char((char)u)) continue;
                size_t len = strlen(field);
                if (len + 1 >= cap - 1) break;
                field[len] = (char)u;
                field[len + 1] = 0;
            }
            SDL_free(clip);
        }
    }
    if (pressed(ImGuiKey_Backspace, true)) {
        size_t len = strlen(field);
        while (len && ((unsigned char)field[len - 1] & 0xC0) == 0x80) --len;
        if (len) --len;
        field[len] = 0;
    }
    if (submit || pressed(ImGuiKey_Enter)) {
        // Commit the host[:port] to the saved config so it persists after a restart, then start the direct
        // connect (a cleared host leaves the current room). The standalone port field is folded away.
        SDL_strlcpy(s.saved.yuzu_host, s.draft.yuzu_host, sizeof s.saved.yuzu_host);
        s.draft.yuzu_port[0] = '\0';
        s.saved.yuzu_port[0] = '\0';
        char save_err[256];
        config_save(&s.draft, save_err, sizeof save_err);
        s.inline_field = 0;
        if (*s.draft.yuzu_host) direct_join(s.draft);
        else yuzu_leave();
    }
}
// A view's title (not the tabs')
std::string view_title() {
    if(s.view==View::Pick592)return pick592.name+" · 已选 "+std::to_string(pick592.members.size())+" 项";
    if(s.view==View::Group592)return groups592[current592].name+(groups592[current592].enabled?"":" · 分组已关闭");
    if (s.view == View::Cloud) return tr("Cloud saves");
    return s.view == View::Keyboard ? s.keyboard.title
           : s.view == View::KeyCapture && acts().capture >= 0
               ? fmt(acts().dev == 0 ? "Press a controller button for: %s (Esc or wait: cancel)"
                                     : "Press a key or mouse button for: %s (Esc: cancel)",
                     tr(acts().capture_row >= 0 ? act_row(acts().capture_row)->label : act_label(acts().capture)))
           : s.view == View::Actions ? fmt("Game actions: %s", scheme_name(acts().dev))
           : s.view == View::KeyCapture && s.capture_bind >= 0
               ? fmt("Press a key or mouse button for %s (Esc: cancel)", tr(bind_titles[s.capture_bind]))
               : tr(s.view == View::Exit         ? "Exit game?"
                    : s.view == View::Restart    ? "Restart game?"
                    : s.view == View::Keep566 ? "保留主副屏交换？15 秒后自动恢复"
                    : s.view == View::Reset      ? "Reset this tab?"
                    : s.view == View::Format     ? "Format?"
                    : s.view == View::Move       ? "Move menu"
                    : s.view == View::Conflicts  ? "Mod conflicts"
                    : s.view == View::Keybinds   ? "Keybinds"
                    : s.view == View::TouchButtons ? "Buttons on the screen"
                    : s.view == View::RangedAim669 ? "远程瞄准相关"
                    : s.view == View::GesturePicker667 ? s.gestureTitle.c_str()
                    : s.view == View::Gesture556 ? "超范围划动组合键按键设置"
                    : s.view == View::TouchFunctions ? "Button behavior on/off"
                    : s.view == View::DualScreen ? "双屏设置"
                    : s.view == View::TouchTemplates ? "Custom touch templates"
                    : s.view == View::TemplateDetail ? "Template details"
                    : s.view == View::TouchIcons || s.view == View::TouchIconEdit ? "Touch button icons"
                    : s.view == View::TemplateOverwrite ? "Replace this saved template?"
                    : s.view == View::NetworkRecomp ? "Recomp联机"
                    : s.view == View::NetworkNative ? "native联机"
                    : s.view == View::ComboEdit  ? "Combined button"
                    : s.view == View::KeyboardMouse747 ? "键鼠"
                    : s.view == View::RuntimeMods748 ? "运行时模组"
                    : s.view == View::PadList    ? "Map a controller"
                    : s.view == View::PadMap     ? "Map a controller"
                    : s.view == View::PadBind     ? "Map a controller"
                    : s.view == View::Browse      ? "Public rooms"
                    : s.view == View::Yuzu        ? "房间大厅（yuzu/eden）"
                    : s.view == View::Room        ? "Room"
                    : s.view == View::Notice      ? "Notice"
                    : s.view == View::PadCapture  ? "Press a controller button (Esc: cancel)"
                    : s.view == View::KeyCapture ? "Press the key for chat (Esc: cancel)"
                                                 : "Unsaved changes");
}
// The tab's notes under its rows (text, a warning)
std::vector<std::pair<const char *, bool>> page_notes() {
    std::vector<std::pair<const char *, bool>> notes;
    if (s.page == MODS_PAGE)
        notes.push_back({tr("Mods load from top to bottom: a later mod wins. Select a conflict to choose which mod is used. Press Save, then restart."), false});
    if (s.page == CHEATS_PAGE) {
        if(cheats_paused570()) notes.push_back({"无密码集会所内，所有金手指均已暂停，离开后恢复。",true});
        notes.push_back({tr("Online: only use cheats when everyone in the lobby agrees to it."), true});
        notes.push_back({tr("Cheats turn on and off when you press Save, no restart needed. Turning one off undoes its changes to the game's code; values it already changed (money, items) stay. Cheats added with Add a cheat work right away; cheat files added or edited in the folder show up the next time this menu opens."), false});
    }
    return notes;
}
const char *saved_text() {
    return tr((config_restart_required(&s.draft) || mods_restart()) ? "Saved - restart pending" : "Saved");
}
// What a row or a key asked for this frame (Save), and what the draft's changes undo (the "Saved" notice)
void commands(const Config &before) {
    if (s.command != Command::None) {
        auto cmd = s.command;
        s.command = Command::None;
        // (the Save row is greyed once saved: Reset is picked; the phone's header Save leaves the row picked be)
        if (cmd == Command::Save && save() && (!touch_ui() || s.focus == "save"))
            focus("reset");
    }
    if (!equal(before, s.draft) && dirty())
        s.saved_notice = false;
#ifndef __ANDROID__
    {  // (the Save folder's picker chose: the picker ran on the window's thread)
        char folder[sizeof s.draft.save_location];
        int which = ui_take_picked_folder(folder, sizeof folder);
        Config temp = s.draft;  // (a folder whose path the settings file can't hold, with ';' or '#', is not taken)
        if (which == 4 && SDL_strlcpy(temp.save_location, folder, sizeof temp.save_location) < sizeof temp.save_location &&
            config_validate(&temp, nullptr, 0))
            s.draft = temp;
    }
#endif
    if (ui_action_failed())
        s.error = tr("Restart failed. The game is still running.");
}
// ---------------------------------------------------------------- the phone's menu (touch_ui)
const ImGuiWindowFlags fixed_window = ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize |
                                      ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoCollapse |
                                      ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollbar |
                                      ImGuiWindowFlags_NoScrollWithMouse;
// A finger dragged on a list scrolls it: a press that moves less than ~2% of the screen's height is still a tap, past
// that the row or button under it lets go. Let go, the list glides on and slows to a stop; a tap on a gliding list
// only stops it. w: the list (a child window), after its rows
void finger_scroll(ImGuiWindow *w) {
    ImGuiContext &g = *ImGui::GetCurrentContext();
    ImGuiIO &io = g.IO;
    if (s.vibrationDrag) {
        if (ImGui::IsMouseDown(0) && ImGui::GetActiveID() == s.vibrationDrag) return;
        s.vibrationDrag = 0;
    }
    Drag &d = s.drag;
    float dt = std::max(io.DeltaTime, 1e-4f);
    if (ImGui::IsMouseClicked(ImGuiMouseButton_Left) && g.HoveredWindow == w) {
        if (d.window == w->ID && std::fabs(d.velocity) > s.m.H * .3f)
            s.swallow = true;
        d = {w->ID, io.MousePos.y, w->Scroll.y, w->Scroll.y, 0, true, false};
    }
    if (d.window != w->ID)
        return;
    if (d.pressed && ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
        if (!d.moving && std::fabs(io.MousePos.y - d.from) > s.m.H * .022f) {
            d.moving = true;
            d.from = io.MousePos.y, d.scroll = d.last = w->Scroll.y;  // (from here: no jump by the threshold)
            ImGui::ClearActiveID();  // (the row or the button under the finger: not tapped after all)
            s.swallow = true;
        }
        if (d.moving) {
            float to = std::clamp(d.scroll - (io.MousePos.y - d.from), 0.f, w->ScrollMax.y);
            d.velocity = d.velocity * .5f + (to - d.last) / dt * .5f;
            d.last = to;
            ImGui::SetScrollY(w, to);
        }
        return;
    }
    if (d.pressed) {  // (let go: a drag glides on, a tap doesn't)
        d.pressed = false;
        if (!d.moving)
            d.velocity = 0;
        d.moving = false;
    }
    if (d.velocity) {
        float to = std::clamp(w->Scroll.y + d.velocity * dt, 0.f, w->ScrollMax.y);
        ImGui::SetScrollY(w, to);
        d.velocity *= std::exp(-dt * 4.f);
        if (std::fabs(d.velocity) < s.m.H * .05f || to <= 0 || to >= w->ScrollMax.y)
            d.velocity = 0;
    }
}
// A thin gold mark at a list's right: how much of it shows, how far down it is
void scroll_mark(ImGuiWindow *w) {
    if (w->ScrollMax.y < 1)
        return;
    const Look k = touch_look();
    float view = w->Size.y, line = s.m.line, bar = std::max(view * view / (view + w->ScrollMax.y), s.m.row * .5f);
    float y = w->Pos.y + (view - bar) * std::clamp(w->Scroll.y / w->ScrollMax.y, 0.f, 1.f);
    float x = w->Pos.x + w->Size.x - line * 1.5f;
    w->DrawList->AddRectFilled(ImVec2(x, w->Pos.y), ImVec2(x + line, w->Pos.y + view), fade(k.rule, .18f));
    w->DrawList->AddRectFilled(ImVec2(x - line * .25f, y), ImVec2(x + line * 1.25f, y + bar), fade(k.rule, .9f));
}
// The picked row's help on the phone: its name and what the settings file says of it; the tab's notes, the last save's
// outcome and what the restart mark means at the bottom. side: a column at the right of the rows, else a box under
// them (the help at its left, the outcome and the mark at its right; the notes go under the rows)

// The phone's picker: a row's choices in a plate of their own in the middle of the screen, over the menu dimmed; a
// tap picks one, a tap away from it, its X or Back closes it. scale: the menu's (touch_panel)
void touch_picker(std::vector<Row> &options, float scale) {
    ImGuiViewport *vp = ImGui::GetMainViewport();
    const Theme &look = theme();
    const Look k = touch_look();
    ImFont *font = ImGui::GetFont();
    float f = s.m.f, pad = s.m.pad, line = s.m.line, spacing = ImGui::GetStyle().ItemSpacing.y;
    float band = std::max(f * 2.4f, s.m.row * .95f), side = band * .74f, title = std::floor(f * 1.05f);
    float frame = std::max(2.f, f * .14f) * 1.7f;  // (draw_frame's rules at the bottom)
    float longest = font->CalcTextSizeA(title, FLT_MAX, 0, s.dropdown.title.c_str()).x + side + pad * 3;
    for (const auto &o : options)
        longest = std::max(longest, font->CalcTextSizeA(f, FLT_MAX, 0, o.title.c_str()).x + f * 5.6f);
    float w = std::clamp(longest + pad * 2, vp->WorkSize.x * .32f, vp->WorkSize.x * .62f);
    float h = std::min(band + line * 2 + pad * 2 + (s.expanded598[1].empty()?0.f:f*5.f) + options.size() * (s.m.row + spacing) + pad + frame,
                       vp->WorkSize.y * .86f);
    ImGui::SetNextWindowPos(
        ImVec2(vp->WorkPos.x + (vp->WorkSize.x - w) * .5f, vp->WorkPos.y + (vp->WorkSize.y - h) * .5f),
        ImGuiCond_Always);
    ImGui::SetNextWindowSize(ImVec2(w, h), ImGuiCond_Always);
    ImGui::PushStyleColor(ImGuiCol_WindowBg, vec(look.popup));
    ImGui::Begin("Settings##dropdown", nullptr, fixed_window);
    ImGui::SetWindowFontScale(scale);
    auto *win = ImGui::GetCurrentWindow();
    auto *dl = win->DrawList;
    float x0 = win->Pos.x, y0 = win->Pos.y, x1 = x0 + win->Size.x, by = y0 + (band - side) * .5f + line * .5f;
    if (look.game)
        hunter_frame(dl, ImRect(x0+line*2,y0+line*2,x1-line*2,y0+band),line*.7f,k.band,true);
    else
        dl->AddRectFilled(ImVec2(x0, y0), ImVec2(x1, y0 + band), k.band);
    ImRect shut(x1 - pad - side, by, x1 - pad, by + side);
    bool held = false;
    if (touch_button("###shut", shut, true, &held))
        close_dropdown();
    plate(dl, shut, line, held, true);
    cross(dl, shut.GetCenter(), side * .2f, held ? k.glow : k.ink, std::max(2.f, line * 1.5f));
    ImVec2 ts = font->CalcTextSizeA(title, FLT_MAX, 0, s.dropdown.title.c_str());
    dl->PushClipRect(ImVec2(x0, y0), ImVec2(shut.Min.x - pad * .5f, y0 + band), true);
    shadow_text(dl, title, ImVec2(x0 + pad * 1.5f, by + side * .5f - ts.y * .5f), k.glow, s.dropdown.title.c_str());
    dl->PopClipRect();
    ImGui::SetCursorScreenPos(ImVec2(x0 + pad, y0 + band + line * 2 + pad));
    ImGui::BeginChild("##choices",
                      ImVec2(win->Size.x - pad * 2, std::max(1.f, h - band - line * 2 - pad * 2 - frame)),
                      ImGuiChildFlags_None, ImGuiWindowFlags_NoScrollbar);
    ImGui::SetWindowFontScale(scale);
    auto *choices = ImGui::GetCurrentWindow();
    draw_rows(options, true);
    ImGui::Dummy(ImVec2(1, pad));
    finger_scroll(choices);
    scroll_mark(choices);
    ImGui::EndChild();
    s.dropdown.hovered = ImGui::IsWindowHovered(ImGuiHoveredFlags_ChildWindows);
    draw_frame(win, look);
    ImGui::End();
    ImGui::PopStyleColor();
}
// The phone's menu: nearly the whole screen - a header with the title, Back (in a submenu or a dialog), Save and Close
// (X); the tabs in a column at the left, the rows in a list a finger drags, the picked row's help at the right (under
// the rows where the screen is narrower). The rows, what they do and the dialogs are the controller's (rows_for_view),
// which still works it as before. before: the draft as the frame began
void touch_panel(bool *open, const Config &before) {
    ImGuiViewport *vp = ImGui::GetMainViewport();
    const Theme &look = theme();
    const Look k = touch_look();
    float H = vp->WorkSize.y, base = ImGui::GetFontSize();
    float scale = std::clamp(.034f * H * s.draft.menu_scale / 100.f, .022f * H, .05f * H) / base;
    ImVec2 panel(std::min(vp->WorkSize.x * .92f, H * 2.6f), H * .92f);
    ImGui::SetNextWindowPos(ImVec2(vp->WorkPos.x + (vp->WorkSize.x - panel.x) * .5f,
                                   vp->WorkPos.y + (vp->WorkSize.y - panel.y) * .5f),
                            ImGuiCond_Always);
    ImGui::SetNextWindowSize(panel, ImGuiCond_Always);
    ImGui::PushStyleColor(ImGuiCol_WindowBg, vec(look.game ? IM_COL32(66,57,46,245) : look.panel));
    ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0, 0, 0, 0));
    ImGui::PushStyleColor(ImGuiCol_Text, vec(look.text));
    ImGui::PushStyleColor(ImGuiCol_Border, vec(look.edge));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, look.game ? 0.f : look.rounding * 2);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 2.f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    ImGui::Begin("Settings##main", nullptr, fixed_window);
    pickerOutsideBack();
    ImGui::SetWindowFontScale(scale);
    auto *window = ImGui::GetCurrentWindow();
    auto *dl = window->DrawList;
    ImFont *font = ImGui::GetFont();
    float f = ImGui::GetFontSize();
    s.m.H = H, s.m.f = f, s.m.row = std::max(.09f * H, f * 2.4f), s.m.pad = .014f * H, s.m.line = std::max(2.f, .0035f * H);
    if (s.view == View::TouchButtons || s.view == View::ComboEdit)
        s.m.row = std::max(.12f * H, f * 3.2f);
    float pad = s.m.pad, line = s.m.line;
    s.guide_height = 0;  // (own_focus: the list scrolls to the row picked)
    back_keys(open);
    if (s.view == View::Main)
        page_keys();
    if((s.view==View::Pick592 || s.view==View::Group592) && !s.dropdown.open &&
       (pressed(ImGuiKey_GamepadFaceUp) || (ImGui::GetIO().KeyCtrl && pressed(ImGuiKey_S))))s.command=Command::Save;
    if (s.view == View::Keyboard)
        keyboard_keys();
    if ((s.inline_field == 1 && s.view != View::Yuzu) ||
        (s.inline_field == 2 && s.view != View::NetworkRecomp)) s.inline_field = 0;
    inline_dismiss_check();
    overlay_set_inline_text(s.inline_field != 0);
    overlay_set_inline_text_type(s.inline_field);
    if (s.inline_field)
        inline_keys();
    auto rows = rows_for_view(open);
    std::vector<Row> options;  // (a dropdown open: the picker's, the controller moves in it)
    if (s.dropdown.open)
        options = dropdown_rows();
    if (s.view == View::Move)
        focus("move.accept");
    else
        navigate(s.dropdown.open ? options : rows, s.dropdown.open);
    bool dialog = confirmation() || s.view == View::KeyCapture || s.view == View::Move;
    bool picking = s.dropdown.open && !options.empty();  // (the picker over the menu this frame: the menu dimmed)
    // The header: Back at its left, Save and Close at its right, the title between
    float x0 = window->Pos.x, y0 = window->Pos.y, x1 = x0 + window->Size.x, y1 = y0 + window->Size.y;
    float band = std::max(.11f * H, f * 2.9f), side = band * .8f, by = y0 + (band - side) * .5f + line * .5f;
    if (look.game)
        hunter_frame(dl, ImRect(x0+line*2,y0+line*2,x1-line*2,y0+band), line*.7f, IM_COL32(26,23,19,236), true);
    else {
        dl->AddRectFilled(ImVec2(x0, y0), ImVec2(x1, y0 + band), k.band);
        dl->AddRectFilled(ImVec2(x0, y0 + band), ImVec2(x1, y0 + band + line * .7f), look.accent);
    }
    float title_x = x0 + pad * 1.5f, right = x1 - pad;
    bool held = false;
    std::function<void()> later;  // (what the header or a tab asked for: once the frame is drawn as it began)
    if (s.view != View::Main) {  // (a submenu or a dialog: a step back)
        ImRect r(x0 + pad, by, x0 + pad + side, by + side);
        if (touch_button("###back", r, true, &held))
            later = [open]() { ask_back(open); };
        plate(dl, r, line, held, true);
        chevron(dl, r.GetCenter(), side * .2f, -1, held ? k.glow : k.ink, std::max(2.f, line * 1.5f));
        title_x = r.Max.x + pad * 1.2f;
    }
    const bool editor_touch_child = touch_buttons_from_editor &&
        (s.view == View::TouchButtons || s.view == View::TouchFunctions || s.view == View::RangedAim669 || s.view == View::Gesture556 || s.view == View::GesturePicker667 ||
         s.view == View::TouchIcons || s.view == View::TouchIconEdit || s.view == View::ComboEdit);
    if (!dialog) {
        ImRect r(right - side, by, right, by + side);
        if (touch_button("###close", r, true, &held))
            later = [open]() { ask_close(open); };
        plate(dl, r, line, held, true);
        cross(dl, r.GetCenter(), side * .2f, held ? k.glow : k.ink, std::max(2.f, line * 1.5f));
        right = r.Min.x - pad;  // Reserve close-button space even when the child has no Save button.
        if (!editor_touch_child) {
            bool can = s.view==View::Pick592 || dirty() || pending_text();
            const char *label = tr("Save");
            ImVec2 ts = ImGui::CalcTextSize(label);
            float sw = std::max(side * 1.8f, ts.x + f * 1.8f);
            ImRect save_rect(r.Min.x - pad - sw, by, r.Min.x - pad, by + side);
            if (touch_button("###save", save_rect, can, &held))
                s.command = Command::Save;
            plate(dl, save_rect, line, held, can);
            shadow_text(dl, f,
                        ImVec2(save_rect.GetCenter().x - ts.x * .5f, save_rect.GetCenter().y - ts.y * .5f),
                        can ? k.glow : look.text_off, label);
            right = save_rect.Min.x - pad;
        }
    }
    if (look.game && !dialog) {
        hunter_clock(dl,ImRect(title_x,by,right,by+side),line*.65f);
    }
    if (!look.game || dialog) {  // Keep confirmation titles visible.
        const char *title = tr("SETTINGS");
        float size = std::floor(f * 1.1f), cy = by + side * .5f;
        ImVec2 ts = font->CalcTextSizeA(size, FLT_MAX, 0, title);
        std::string sub = s.view == View::Main ? tr(page_names[s.page]) : dialog ? "" : view_title();
        dl->PushClipRect(ImVec2(x0, y0), ImVec2(std::max(title_x, right), y0 + band), true);
        shadow_text(dl, size, ImVec2(title_x, cy - ts.y * .5f), k.glow, title);
        if (!sub.empty()) {
            float dx = title_x + ts.x + f * .7f;
            diamond(dl, ImVec2(dx, cy), f * .18f, k.rule);
            ImVec2 ss = ImGui::CalcTextSize(sub.c_str());
            shadow_text(dl, f, ImVec2(dx + f * .7f, cy - ss.y * .5f), k.ink, sub.c_str());
        }
        dl->PopClipRect();
    }
    // The body: the tabs and the help around the list on the tabs; a submenu's or a dialog's rows alone
    float frame = std::max(2.f, f * .14f) * 1.7f;  // (draw_frame's rules at the bottom)
    float top = y0 + band + line * 2 + pad, bottom = y1 - frame - pad, left = x0 + pad, end = x1 - pad;
    auto error_text = [&](float y, float x, float w) {  // (s.error, wrapped at w; the height it takes)
        if (s.error.empty())
            return 0.f;
        dl->AddText(font, f, ImVec2(x, y), look.warn, s.error.c_str(), nullptr, w);
        return font->CalcTextSizeA(f, FLT_MAX, w, s.error.c_str()).y + pad * .6f;
    };
    ImRect list_rect;
    if (s.view == View::Main) {
        float tw = 0;
        for (const char *name : page_names)
            tw = std::max(tw, ImGui::CalcTextSize(tr(name)).x);
        tw = std::clamp(tw + f * 1.8f, (end - left) * .14f, (end - left) * .22f);
        float gap = pad * .5f, th = (bottom - top - gap * (PAGES - 1)) / PAGES;
        for (int i = 0; i < PAGES; i++) {
            ImRect r(left, top + i * (th + gap), left + tw, top + i * (th + gap) + th);
            ImGui::PushID(i);
            if (touch_button("###tab", r, true, &held) && s.page != i)
                later = [i]() { first_page(i); };
            ImGui::PopID();
            bool active = s.page == i;
            float cy = r.GetCenter().y;
            ImU32 bright = IM_COL32(255, 248, 232, 255);
            if (look.game) {
                const ImU32 fill = active ? IM_COL32(117,79,43,235)
                    : held ? IM_COL32(64,48,30,230) : IM_COL32(26,22,17,207);
                hunter_frame(dl,r,line*.85f,fill,false,active);
                if (active) {
                    const float cut=std::min(r.GetWidth(),r.GetHeight())*.24f;
                    ImVec2 corners[] = {{r.Min.x+cut,r.Min.y},{r.Max.x-cut,r.Min.y},
                                        {r.Max.x,r.Min.y+cut},{r.Max.x,r.Max.y-cut},
                                        {r.Max.x-cut,r.Max.y},{r.Min.x+cut,r.Max.y},
                                        {r.Min.x,r.Max.y-cut},{r.Min.x,r.Min.y+cut}};
                    dl->AddConvexPolyFilled(corners,8,fill);
                    dl->AddPolyline(corners,8,IM_COL32(18,13,8,255),ImDrawFlags_Closed,line*3.8f);
                    dl->AddPolyline(corners,8,IM_COL32(255,224,123,255),ImDrawFlags_Closed,line*2.2f);
                    for (float x=r.Min.x+cut+line*2;x<r.Max.x-cut-line;x+=line*7) {
                        dl->AddLine({x,r.Min.y-line*1.25f},{x,r.Min.y+line*1.25f},IM_COL32(18,13,8,255),line*.85f);
                        dl->AddLine({x,r.Max.y-line*1.25f},{x,r.Max.y+line*1.25f},IM_COL32(18,13,8,255),line*.85f);
                    }
                }
            } else if (active) {
                float n = std::min(th * .18f, pad);
                dl->AddRectFilledMultiColor(r.Min, r.Max, k.bar0, k.bar1, k.bar1, k.bar0);
                dl->AddRect(r.Min, r.Max, fade(k.glow, .9f), 0, 0, line * .7f);
                dl->AddTriangleFilled(ImVec2(r.Max.x, cy - n), ImVec2(r.Max.x + pad * .75f, cy),
                                      ImVec2(r.Max.x, cy + n), k.glow);
                diamond(dl, ImVec2(r.Min.x + f * .5f, cy), f * .17f, bright);
            } else
                plate(dl, r, line * .8f, held, true);
            const char *name = tr(page_names[i]);
            float room = tw - f * 1.4f, wide = ImGui::CalcTextSize(name).x;
            float text = wide > room ? std::floor(f * room / wide) : f;  // (a long name: smaller, on one line)
            ImVec2 ts = font->CalcTextSizeA(text, FLT_MAX, 0, name);
            shadow_text(dl, text, ImVec2(r.Min.x + f * .95f, cy - ts.y * .5f), active ? bright : k.dim, name);
        }
        float lx = left + tw + pad * 1.4f;
        list_rect = ImRect(lx, top, end, bottom);
    } else if (s.view == View::Keyboard) {  // (the text typed so far, the keys under it)
        ImRect field(left, top, end, top + f * 2.3f);
        dl->AddRectFilled(field.Min, field.Max, IM_COL32(14, 10, 8, 235));
        dl->AddRect(field.Min, field.Max, k.rule, 0, 0, line * .7f);
        std::string text = s.keyboard.buffer;
        text.insert(s.keyboard.cursor, "|");
        float room = field.GetWidth() - f * 1.2f;
        float upto = ImGui::CalcTextSize(text.c_str(), text.c_str() + s.keyboard.cursor + 1).x;
        float tx = field.Min.x + f * .6f - std::max(0.f, upto - room);  // (a long text: the part at the cursor shows)
        ImVec2 ts = ImGui::CalcTextSize(text.c_str());
        float ty = field.GetCenter().y - ts.y * .5f;
        dl->PushClipRect(ImVec2(field.Min.x + line, field.Min.y), ImVec2(field.Max.x - line, field.Max.y), true);
        if (s.keyboard.select_all)
            dl->AddRectFilled(ImVec2(tx, ty), ImVec2(tx + ts.x, ty + ts.y), fade(k.glow, .3f));
        dl->AddText(ImVec2(tx, ty), k.ink, text.c_str());
        dl->PopClipRect();
        if (touch_button("###text.field", field, true, &held))
            textinput_menu_reopen();
        float y = field.Max.y + pad;
        y += error_text(y, left, end - left);
        list_rect = ImRect(left, y, end, bottom);
    } else if (dialog) {  // (the question, its choices in a column under it)
        float cw = std::min((end - left) * .55f, f * 26), cx = (left + end) * .5f;
        std::string question = view_title();
        float size = std::floor(f * 1.1f), y = top + pad;
        ImVec2 qs = font->CalcTextSizeA(size, FLT_MAX, cw, question.c_str());
        shadow_text(dl, size, ImVec2(cx - qs.x * .5f, y), k.glow, question.c_str(), cw);
        y += qs.y + pad * 1.5f;
        y += error_text(y, cx - cw * .5f, cw);
        list_rect = ImRect(cx - cw * .5f, y, cx + cw * .5f, bottom);
    } else {  // (Keybinds, Conflicts: the whole width)
        float y = top + error_text(top, left, end - left);
        list_rect = ImRect(left, y, end, bottom);
    }
    // The rows' list
    ImGui::SetCursorScreenPos(list_rect.Min);
    ImGui::BeginChild("##list", ImVec2(list_rect.GetWidth(), std::max(1.f, list_rect.GetHeight())),
                      ImGuiChildFlags_None, ImGuiWindowFlags_NoScrollbar);
    ImGui::SetWindowFontScale(scale);
    auto *list = ImGui::GetCurrentWindow();
    s.list = list->ID;
    if (s.restore_scroll) {
        ImGui::SetScrollY(s.scroll);
        s.restore_scroll = false;
    }
#ifndef __ANDROID__
    if (s.view == View::Cloud) cloud_draw_contents();
    else
#endif
    draw_rows(rows);
    if ((s.view == View::TouchFunctions || s.view == View::RangedAim669 || s.view==View::Gesture556) && touch_buttons_from_editor &&
        (memcmp(before.gesture556,s.draft.gesture556,sizeof before.gesture556) || before.combo_window != s.draft.combo_window || before.touch_floating != s.draft.touch_floating ||
         before.touch_combo_simultaneous != s.draft.touch_combo_simultaneous ||
         before.edge_swipe != s.draft.edge_swipe || before.edge_button != s.draft.edge_button ||
         before.left_edge_swipe != s.draft.left_edge_swipe || before.left_edge_button != s.draft.left_edge_button ||
         before.ranged_three565 != s.draft.ranged_three565 || before.touch_auto_r != s.draft.touch_auto_r || before.touch_button_camera != s.draft.touch_button_camera ||
         before.lock_on != s.draft.lock_on || before.persistent_lock_on != s.draft.persistent_lock_on ||
         before.gyro_y614!=s.draft.gyro_y614 || memcmp(before.volume614,s.draft.volume614,sizeof before.volume614) || before.gyro_reverse613!=s.draft.gyro_reverse613 || before.point611!=s.draft.point611 || before.gyro611!=s.draft.gyro611 || before.gyro_gain611!=s.draft.gyro_gain611 ||
         before.scope_speed_x != s.draft.scope_speed_x || before.scope_speed_y != s.draft.scope_speed_y ||
         before.touch_camera != s.draft.touch_camera || before.button_icons != s.draft.button_icons)) {
        if (!touch_editor_config_stage(&s.draft))
            s.error = tr("Could not stage button behavior settings.");
    }
    if (s.view == View::Main)
        for (const auto &note : page_notes()) {
            ImGui::PushStyleColor(ImGuiCol_Text, vec(note.second ? look.warn : k.dim));
            ImGui::TextWrapped("%s", note.first);
            ImGui::PopStyleColor();
        }
    ImGui::Dummy(ImVec2(1, pad));
    finger_scroll(list);
    scroll_mark(list);
    if (picking)  // (a window of its own, drawn over the menu's: dimmed on its own)
        list->DrawList->AddRectFilled(list->Pos, ImVec2(list->Pos.x + list->Size.x, list->Pos.y + list->Size.y),
                                      IM_COL32(0, 0, 0, 150));
    ImGui::EndChild();
    if (later)
        later();
    commands(before);
    if (look.game)
        hunter_frame(dl, ImRect(x0+line,y0+line,x1-line,y1-line), line*.8f, 0, true);
    else
        draw_frame(window, look);
    if (picking) {
        dl->PushClipRectFullScreen();
        dl->AddRectFilled(vp->Pos, ImVec2(vp->Pos.x + vp->Size.x, vp->Pos.y + vp->Size.y), IM_COL32(0, 0, 0, 150));
        dl->PopClipRect();
    }
    ImGui::End();
    if (s.dropdown.open && !options.empty())
        touch_picker(options, scale);
    else
        s.dropdown.hovered = false;
    ImGui::PopStyleVar(3);
    ImGui::PopStyleColor(4);
    if (!ImGui::IsMouseDown(ImGuiMouseButton_Left))
        s.swallow = false;  // (the press it was for has let go)
}
// What the other threads read of the menu, as its frame ends
void report(bool *open) {
    textinput_menu_keyboard(*open && s.view == View::Keyboard);
    is_dirty = *open && (dirty() || pending_text());
    is_confirming = *open && confirmation();
    is_capturing = *open && s.view == View::KeyCapture;
    // (a left click on the capture view's buttons is theirs; any other button, or a left click anywhere else, is the
    // mouse button chosen - a finger's tap is no mouse button)
    bool for_action = is_capturing && acts().capture >= 0;
    capture_mouse = is_capturing && (for_action ? acts().dev == 1 : s.capture_bind >= 0) && !s.pointing && !touch_ui();
    capture_pointing = s.pointing || g_bv_pointing;
    capture_wheel = capture_mouse.load();  // (the capture view doesn't scroll)
    capture_pad = (for_action && acts().dev == 0) || (*open && s.view == View::PadBind && s.capture_pad_action >= 0);
    if (!*open)
        s.editing = false;
}
} // namespace
void settings_panel_request_close() { request_exit.store(true); }
void settings_panel_request_back() { request_back.store(true); }
void settings_panel_request_touch_buttons(void) { request_editor_touch_buttons.store(true); }
void settings_panel_request_touch_functions(void) { request_editor_touch_functions.store(true); }
void settings_panel_touch_editor_finished(void) { request_touch_editor_finished.store(true); }
bool settings_panel_take_forge() {
    bool was = forge_requested;
    forge_requested = false;
    return was;
}
bool settings_panel_dirty() { return is_dirty.load(); }
int settings_panel_theme() { return s.editing ? s.draft.menu_theme : config_editable().menu_theme; }
bool settings_panel_confirming() { return is_confirming.load() || request_exit.load(); }
bool settings_panel_key(int scancode) {
    if (!is_capturing.load())
        return false;
    captured_key = scancode;
    return true;
}
bool settings_panel_mouse(int button) {
    if (!capture_mouse.load() || button < 1 || button > SDL_BUTTON_X2 ||
        (button == SDL_BUTTON_LEFT && capture_pointing.load()))
        return false;
    captured_key = KEY_MOUSE + button;
    return true;
}
bool settings_panel_pad_capture() { return capture_pad.load(); }
void settings_panel_pad(int code) {
    if (capture_pad.load())
        captured_key = code;
}
bool settings_panel_wheel(int notches) {
    if (!capture_wheel.load() || !notches)
        return false;
    captured_key = notches > 0 ? KEY_WHEEL_UP : KEY_WHEEL_DOWN;
    return true;
}
bool settings_panel_padbtn(int button) {
    if (!capture_pad.load() || button < 0 || button >= PAD_ACTIONS)
        return false;
    captured_padbtn = button;
    return true;
}
bool settings_panel_pad_capturing(void) { return capture_pad.load(); }
// Ownership has to precede NewFrame: native cancel/windowing runs there.
void settings_panel_before_frame(bool open) {
    if (!open && !request_exit.load())
        return;
    const ImGuiKey keys[] = {ImGuiKey_GamepadFaceDown,
                             ImGuiKey_GamepadFaceRight,
                             ImGuiKey_GamepadFaceLeft,
                             ImGuiKey_GamepadFaceUp,
                             ImGuiKey_GamepadL1,
                             ImGuiKey_GamepadR1,
                             ImGuiKey_GamepadDpadUp,
                             ImGuiKey_GamepadDpadDown,
                             ImGuiKey_GamepadDpadLeft,
                             ImGuiKey_GamepadDpadRight,
                             ImGuiKey_GamepadLStickUp,
                             ImGuiKey_GamepadLStickDown,
                             ImGuiKey_GamepadLStickLeft,
                             ImGuiKey_GamepadLStickRight,
                             ImGuiKey_Escape,
                             ImGuiKey_AppBack,
                             ImGuiKey_UpArrow,
                             ImGuiKey_DownArrow,
                             ImGuiKey_LeftArrow,
                             ImGuiKey_RightArrow,
                             ImGuiKey_Tab,
                             ImGuiKey_Home,
                             ImGuiKey_End};
    bool pad_capturing = capture_pad.load();
    ImGuiIO &io = ImGui::GetIO();
    for (ImGuiKey key : keys) {
        ImGui::SetKeyOwner(key, 0x6d686775, ImGuiInputFlags_LockThisFrame);
        if (pad_capturing) io.AddKeyEvent(key, false);  // waiting for a PadBind press: force-release every nav/confirm/cancel key so no residual channel can activate a row, confirm, or back out
    }
    if (s.view == View::Keyboard) {
        ImGui::SetKeyOwner(ImGuiKey_Enter, 0x6d686775, ImGuiInputFlags_LockThisFrame);
        ImGui::SetKeyOwner(ImGuiKey_Space, 0x6d686775, ImGuiInputFlags_LockThisFrame);
    }
}
void settings_panel(bool *open) {
    if(swapUntil566 && (!*open || SDL_GetTicks()>=swapUntil566)){
        if(s.view==View::Keep566)pop();else revert566();
    }
    poll_touch_icon(*open);
    if (request_touch_editor_finished.exchange(false)) touch_buttons_from_editor = false;
    if (!*open) {
        textinput_menu_keyboard(false);
        s.editing = false;
        is_dirty = false;
        is_confirming = false;
        is_capturing = false;
        capture_mouse = false;
        end_pad_capture();
        capture_pad = false;
        return;
    }
    if (!s.editing) {
        act_get_profile(&acts().saved);
        acts().draft = acts().saved;
        acts().capture = -1;
        acts().capture_row = -1;
        acts().tab = 0;
        acts().dev = 1;
        acts().weapon = 0;
        acts().layout = act_layout(&acts().saved);
        s.draft = s.saved = config_editable();
        s.aspect_custom = false;
        s.editing = true;
        s.view = View::Main;
        s.origins.clear();
        s.focus.clear();
        s.focus_request = true;
        s.error.clear();
        s.saved_notice = false;
        s.floating = false;
        s.advanced = false;
        s.dropdown.open = false;
        s.help_row.clear();
        s.hideHelp598();
        s.drag = {};
        s.swallow = false;
        end_pad_capture();
        quest_keys();
        load_mods();
        cheats_rescan();  // (files added, edited or removed since the last time count from now)
        load_cheats();load592();changed592=false;
    }
    if (request_editor_touch_buttons.exchange(false)) {
        touch_buttons_from_editor = true;
        touch_buttons_combo_profile = touch_editor_config_profile();
        touch_editor_show_begin();
        touch_editor_config_get(&s.draft);
        for (int i = 0; i < TB_COUNT; ++i) {
            editor_touch_show_global[i] = s.draft.touch_show[i];
            s.draft.touch_show[i] = touch_editor_show_get(i);
        }
        push(View::TouchButtons, "tb.0");
    }
    if (request_editor_touch_functions.exchange(false)) {
        touch_buttons_from_editor = true;
        touch_buttons_combo_profile = touch_editor_config_profile();
        touch_editor_config_get(&s.draft);
        push(View::TouchFunctions, "tf.button_camera");
    }
    if (request_exit.exchange(false) && s.view != View::Exit)
        push(View::Exit, "dialog.cancel");
    Config before = s.draft;
#ifndef __ANDROID__
    s.touch = s.touch_next;  // (the layout follows what the last press came from, a frame later: the release that
    if (ImGui::IsMouseReleased(ImGuiMouseButton_Left))  // tells went to what it pressed, in the layout it was made on)
        s.touch_next = ImGui::GetIO().MouseSource == ImGuiMouseSource_TouchScreen;
#endif
    if (touch_ui()) {
        touch_panel(open, before);
        report(open);
        return;
    }
    s.list = 0;
    ImGuiViewport *vp = ImGui::GetMainViewport();
    float scale = s.draft.menu_scale / 100.f;
    float base = ImGui::GetFontSize();
    float margin = std::min(16.f, vp->WorkSize.x * .025f);
    float width = std::min(vp->WorkSize.x - 2 * margin, base * scale * 56);
    bool sized = s.custom_size.x > 0;
    // the drawing of the controller or the keyboard: above the list in the same window, or beside it in a window of its own
    bool bv_view = s.view == View::Actions || (s.view == View::KeyCapture && (acts().capture >= 0 || s.capture_from_actions));
    int bv_mode = 0;  // 0 none, 1 in the window, 2 beside it, 3 over it (a short window, the list below)
    float bv_gap = std::max(6.f, base * scale * .6f), bv_width = 0, bv_stack = 0;
    if (bv_view) {
        float least = base * scale * 30, list_min = base * scale * 40, want = base * scale * 72;
        float whole = vp->WorkSize.x - 2 * margin;
        if (!sized && !s.floating && whole >= list_min + bv_gap + least)  // (the list a little narrower: the drawing is the wider of the two)
            width = std::clamp(whole - bv_gap - want, list_min, width);
        float list = sized ? s.custom_size.x : width;
        float room = whole - list - bv_gap;
        if (s.floating)
            room = vp->WorkPos.x + vp->WorkSize.x - margin - (s.move_position.x + list) - bv_gap;
        bv_mode = room >= least ? 2 : 1;
        bv_width = std::min(room, base * scale * 120);
        if (bv_mode == 1 && !sized && !s.floating && vp->WorkSize.y >= base * scale * 50)
            bv_mode = 3, bv_stack = std::min(vp->WorkSize.y * .48f, base * scale * 34);
    }
    if (!sized && !s.floating && s.view == View::Cloud)
        ImGui::SetNextWindowSize(ImVec2(width, std::max(base * scale * 30, vp->WorkSize.y * .82f)), ImGuiCond_Always);
    else if (sized) {
        ImVec2 least(std::min(base * scale * 26, vp->WorkSize.x), std::min(base * scale * 14, vp->WorkSize.y));
        s.custom_size.x = std::clamp(s.custom_size.x, least.x, vp->WorkSize.x);
        s.custom_size.y = std::clamp(s.custom_size.y, least.y, vp->WorkSize.y);
        width = s.custom_size.x;
        ImGui::SetNextWindowSize(s.custom_size, ImGuiCond_Always);
    } else {
        ImGui::SetNextWindowSizeConstraints(ImVec2(width, 0), ImVec2(width, vp->WorkSize.y - 2 * margin - (bv_mode == 3 ? bv_stack + bv_gap : 0)));
    }
    mouse_drag(vp, width);
    if (s.view == View::Move) {
        float x =
            (direction(ImGuiKey_RightArrow, ImGuiKey_GamepadDpadRight, ImGuiKey_GamepadLStickRight) ? 1 : 0) -
            (direction(ImGuiKey_LeftArrow, ImGuiKey_GamepadDpadLeft, ImGuiKey_GamepadLStickLeft) ? 1 : 0);
        float y =
            (direction(ImGuiKey_DownArrow, ImGuiKey_GamepadDpadDown, ImGuiKey_GamepadLStickDown) ? 1 : 0) -
            (direction(ImGuiKey_UpArrow, ImGuiKey_GamepadDpadUp, ImGuiKey_GamepadLStickUp) ? 1 : 0);
        auto *w = ImGui::FindWindowByName("Settings##main");
        float h = w ? w->Size.y : 200;
        s.move_position.x = std::clamp(s.move_position.x + x * 16, vp->WorkPos.x,
                                       vp->WorkPos.x + std::max(0.f, vp->WorkSize.x - width));
        s.move_position.y = std::clamp(s.move_position.y + y * 16, vp->WorkPos.y,
                                       vp->WorkPos.y + std::max(0.f, vp->WorkSize.y - h));
        s.position_override = true;
    }
    if (s.position_override && s.floating) {
        ImGui::SetNextWindowPos(s.move_position, ImGuiCond_Always);
        s.position_override = false;
    }
    if (!s.floating) {
        float pair = width + (bv_mode == 2 ? bv_gap + bv_width : 0);
        ImGui::SetNextWindowPos(ImVec2(vp->WorkPos.x + (vp->WorkSize.x - pair) * .5f, vp->WorkPos.y + margin + (bv_mode == 3 ? bv_stack + bv_gap : 0)), ImGuiCond_Always);
    }
    const Theme &look = theme();
    ImGui::PushStyleColor(ImGuiCol_WindowBg, vec(look.panel));
    ImGui::PushStyleColor(ImGuiCol_Text, vec(look.text));
    ImGui::PushStyleColor(ImGuiCol_Border, vec(look.edge));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding,
                        look.bar ? 12.f : look.game ? 0.f : ImGui::GetStyle().WindowRounding);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize,
                        look.bar ? 1.5f : look.game ? 2.f : ImGui::GetStyle().WindowBorderSize);
    ImGui::Begin("Settings##main", nullptr,
                 (sized ? 0 : ImGuiWindowFlags_AlwaysAutoResize) | ImGuiWindowFlags_NoCollapse |
                     ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoMove |
                     ImGuiWindowFlags_NoResize);
    pickerOutsideBack();
    ImGui::SetWindowFontScale(scale);
    if (s.restore_scroll) {
        ImGui::SetScrollY(s.scroll);
        s.restore_scroll = false;
    }
    back_keys(open);
    if (s.view == View::Actions && !s.dropdown.open) {  // (what the list and the drawing show)
        if (pressed(ImGuiKey_GamepadR1))
            tab_step(1);
        if (pressed(ImGuiKey_GamepadL1))
            tab_step(-1);
    }
    bool pinned_guides = s.view == View::Main;
    bool clipped_body = false;
    auto *window = ImGui::GetCurrentWindow();
    float spacing = ImGui::GetStyle().ItemSpacing.y;
    GuideLayout guides = guide_layout(ImGui::GetContentRegionAvail().x);
    // pinned above the guides: the help of the row focused or pointed at, with room for the longest of the tab
    float help_area = pinned_guides && s.help_height > 0 ? s.help_height + spacing * 2 : 0;
    s.guide_height = pinned_guides ? guides.height + help_area : 0;
    float guide_top =
        std::max(window->Pos.y + window->Size.y - ImGui::GetStyle().WindowPadding.y - guides.height,
                 window->InnerClipRect.Min.y);
    float help_top = std::max(guide_top - help_area, window->InnerClipRect.Min.y);
    if (pinned_guides)
        ImGui::PushClipRect(
            window->InnerClipRect.Min,
            ImVec2(window->InnerClipRect.Max.x, std::max(window->InnerClipRect.Min.y, help_top - spacing)), true);
    if (s.view == View::Main) {
        page_keys();
        float avail = ImGui::GetContentRegionAvail().x;
        float fw = ImGui::GetFontSize();
        ImVec2 scrolling_start = ImGui::GetCursorScreenPos();
        ImVec2 tabs_start(scrolling_start.x, window->Pos.y + ImGui::GetStyle().WindowPadding.y);
        ImGui::SetCursorScreenPos(tabs_start);
        float gutter = fw * 2.1f;
        float tabs_width = avail - gutter * 2;
        int columns = tabs_width / fw < 50 ? 4 : PAGES;
        float tabw = (tabs_width - ImGui::GetStyle().ItemSpacing.x * (columns - 1)) / columns;
        float tabh = fw * (columns == PAGES ? 2.7f : 2.1f);
        int lines = (PAGES + columns - 1) / columns;
        float header_height = tabh * lines + ImGui::GetStyle().ItemSpacing.y * (lines - 1);
        auto *header = ImGui::GetWindowDrawList();
        {  // (over the rows scrolled under the tabs; inside the border, with the window's rounded top corners - the
           // right one left to the window where the scrollbar is)
            float border = window->WindowBorderSize;
            bool scrollbar = window->ScrollbarY;
            header->AddRectFilled(
                ImVec2(window->Pos.x + border, window->Pos.y + border),
                ImVec2(scrollbar ? window->InnerRect.Max.x : window->Pos.x + window->Size.x - border,
                       tabs_start.y + header_height + ImGui::GetStyle().ItemSpacing.y),
                look.game ? look.header : ImGui::GetColorU32(ImGuiCol_WindowBg) | IM_COL32_A_MASK, std::max(0.f, window->WindowRounding - border),
                scrollbar ? ImDrawFlags_RoundCornersTopLeft : ImDrawFlags_RoundCornersTop);
        }
        SettingsIcons::draw(header, ImVec2(tabs_start.x, tabs_start.y + (header_height - fw) * .5f), fw,
                            s.draft.button_icons, SettingsIcons::Left, 0);
        SettingsIcons::draw(
            header, ImVec2(tabs_start.x + avail - fw * 1.5f, tabs_start.y + (header_height - fw) * .5f), fw,
            s.draft.button_icons, SettingsIcons::Right, 0);
        for (int i = 0; i < PAGES; i++) {
            if (i % columns)
                ImGui::SameLine();
            else
                ImGui::SetCursorPosX(tabs_start.x - ImGui::GetWindowPos().x + gutter);
            ImGui::PushID(i);
            ImVec2 p = ImGui::GetCursorScreenPos();
            bool active = s.page == i;
            ImGui::PushStyleColor(ImGuiCol_Button, vec(active ? look.tab_active : look.tab));
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered, vec(look.row_hover));
            ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, look.rounding);
            ImGui::PushItemFlag(ImGuiItemFlags_NoNav, true);
            if (ImGui::Button("###tab", ImVec2(tabw, tabh)) && !s.dragged)
                first_page(i);
            ImGui::PopItemFlag();
            ImGui::PopStyleVar();
            // A label wraps at its spaces; one word wider than the tab is drawn smaller instead of
            // being cut in two
            const char *name = tr(page_names[i]);
            float room = tabw - fw * .5f, size = fw;
            float word = ImGui::CalcTextSize(name).x;
            if (!strchr(name, ' ') && word > room) size = fw * room / word;
            auto label = ImGui::GetFont()->CalcTextSizeA(size, FLT_MAX, room, name);
            // (Gold: the names centred, the other tabs dimmed, the active one underlined in its middle)
            bool named = look.bar || look.game;
            float indent = named ? (tabw - label.x) * .5f : fw * .25f;
            ImGui::GetWindowDrawList()->AddText(ImGui::GetFont(), size,
                                                ImVec2(p.x + indent, p.y + (tabh - label.y) * .5f),
                                                named ? (active ? look.accent_bright : look.text_dim) : look.text,
                                                name, nullptr, room);
            float inset = named ? tabw * .18f : 0;
            if (active)
                ImGui::GetWindowDrawList()->AddRectFilled(ImVec2(p.x + inset, p.y + tabh - 3),
                                                          ImVec2(p.x + tabw - inset, p.y + tabh), look.accent,
                                                          named && !look.game ? 2.f : 0.f);
            ImGui::PopStyleColor(2);
            ImGui::PopID();
        }
        if (look.bar) {  // (Gold: a rule under the tabs, gold at the sides and fading out in the middle)
            float y = tabs_start.y + header_height + ImGui::GetStyle().ItemSpacing.y * .5f;
            float mid = (window->InnerRect.Min.x + window->InnerRect.Max.x) * .5f;
            ImU32 clear = look.accent & ~IM_COL32_A_MASK;
            header->AddRectFilledMultiColor(ImVec2(tabs_start.x, y), ImVec2(mid, y + 2), look.accent, clear, clear,
                                            look.accent);
            header->AddRectFilledMultiColor(ImVec2(mid, y), ImVec2(tabs_start.x + avail, y + 2), clear, look.accent,
                                            look.accent, clear);
        }
        ImGui::SetCursorScreenPos(
            ImVec2(scrolling_start.x, scrolling_start.y + header_height + ImGui::GetStyle().ItemSpacing.y));
        float body_top = tabs_start.y + header_height + ImGui::GetStyle().ItemSpacing.y;
        s.header_bottom = body_top - window->Pos.y;
        ImGui::PushClipRect(ImVec2(window->ClipRect.Min.x, std::min(body_top, window->ClipRect.Max.y)),
                            window->ClipRect.Max, true);
        clipped_body = true;
    } else
        ImGui::TextWrapped("%s", view_title().c_str());
    if (s.view == View::Keyboard) {
        keyboard_keys();
        if (s.view == View::Keyboard) {
            auto text = s.keyboard.buffer;
            text.insert(s.keyboard.cursor, "|");
            ImGui::TextWrapped("%s", text.c_str());
        }
    }
    if ((s.inline_field == 1 && s.view != View::Yuzu) ||
        (s.inline_field == 2 && s.view != View::NetworkRecomp)) s.inline_field = 0;
    inline_dismiss_check();
    overlay_set_inline_text(s.inline_field != 0);
    overlay_set_inline_text_type(s.inline_field);
    if (s.inline_field)
        inline_keys();
    g_bv_pointing = false;
    if (bv_mode == 1)
        draw_bind_view(ImGui::GetContentRegionAvail().x, std::max(base * scale * 18, (vp->WorkSize.y - 2 * margin) * .5f), false);
    auto rows = rows_for_view(open);
    if (bv_view && s.view == View::Actions) {  // (the help of the row moved to, or pointed at, for under the drawing)
        static std::string last_focus, help_row;
        if (s.focus != last_focus)
            last_focus = help_row = s.focus;
        ImVec2 moved = ImGui::GetIO().MouseDelta;
        if ((moved.x || moved.y) && !s.hovered.empty())
            help_row = s.hovered;
        g_bv_help.clear();
        for (const Row &r : rows)
            if (r.id == help_row)
                g_bv_help = help_text(r);
    }
    std::vector<Row> options;  // (a dropdown open: the controller moves in it)
    if (s.dropdown.open)
        options = dropdown_rows();
    if (s.view == View::Move)
        focus("move.accept");
    else
        navigate(s.dropdown.open ? options : rows, s.dropdown.open);
#ifndef __ANDROID__
    if (s.view == View::Cloud) cloud_draw_contents();
    else
#endif
    draw_rows(rows);
    float help_wrap = window->InnerRect.GetWidth() - 2 * ImGui::GetStyle().WindowPadding.x;
    std::string help;
    if (s.view == View::Main) {  // (the row moved to, or the one the mouse moved onto)
        static std::string last_focus;
        if (s.focus != last_focus)
            last_focus = s.help_row = s.focus;
        ImVec2 moved = ImGui::GetIO().MouseDelta;
        if ((moved.x || moved.y) && !s.hovered.empty())
            s.help_row = s.hovered;
        const std::string &id = s.dropdown.open ? s.dropdown.row : s.help_row;
        float tallest = 0;
        for (const auto &r : rows) {
            std::string text = help_text(r);
            if (!text.empty())
                tallest = std::max(tallest, ImGui::CalcTextSize(text.c_str(), nullptr, false, help_wrap).y);
            if (r.id == id)
                help = text;
        }
        s.help_height = tallest;
    } else
        s.help_height = 0;
    commands(before);
    if (!s.error.empty()) {
        ImGui::PushStyleColor(ImGuiCol_Text, vec(look.warn));
        ImGui::TextWrapped("%s", s.error.c_str());
        ImGui::PopStyleColor();
    } else if (s.saved_notice)
        ImGui::TextUnformatted(saved_text());
    if (s.view == View::Main) {
        for (const auto &note : page_notes()) {
            if (note.second)
                ImGui::PushStyleColor(ImGuiCol_Text, vec(look.warn));
            ImGui::TextWrapped("%s", note.first);
            if (note.second)
                ImGui::PopStyleColor();
        }
        ImGui::TextUnformatted(tr("* Restart required"));
        // Keep scroll space for the pinned hints so the last action can scroll fully above them.
        ImGui::Dummy(ImVec2(1, guides.height + help_area + ImGui::GetStyle().ItemSpacing.y));
    }
    if (clipped_body)
        ImGui::PopClipRect();
    if (pinned_guides)
        ImGui::PopClipRect();
    if (pinned_guides && help_area > 0) {
        auto *draw = window->DrawList;
        float x0 = window->InnerRect.Min.x, x1 = window->InnerRect.Max.x, pad = ImGui::GetStyle().WindowPadding.x;
        draw->AddRectFilled(ImVec2(x0, help_top - spacing), ImVec2(x1, guide_top),
                            ImGui::GetColorU32(ImGuiCol_WindowBg) | IM_COL32_A_MASK);
        draw->AddLine(ImVec2(x0 + pad, help_top), ImVec2(x1 - pad, help_top), look.divider);
        if (!help.empty())
            draw_help(draw, ImVec2(x0 + pad, help_top + spacing), look.text_dim, help, help_wrap);
    }
    if (pinned_guides && s.view == View::Main)
        draw_guides(window, guides, guide_top);
    if (s.view != View::Main)
        s.header_bottom = ImGui::GetStyle().WindowPadding.y + ImGui::GetFontSize() * 1.5f;
    draw_frame(window, look);
    draw_grip(window, look);
    ImVec2 main_pos = window->Pos, main_size = window->Size;
    ImGui::End();
    if (bv_mode == 3)
        draw_bind_window(ImVec2(main_pos.x, vp->WorkPos.y + margin), width, 0, bv_stack, scale, margin, look);
    if (bv_mode == 2)
        draw_bind_window(ImVec2(main_pos.x + main_size.x + bv_gap, main_pos.y), bv_width, main_size.y, 0, scale, margin, look);
    // (a click on the drawing does not take the list's keyboard and controller: when the button is let go, not when it goes
    // down: focusing the list's window at the press would end the press of the tab or input under the pointer)
    if (bv_mode >= 2 && g_bv_pointing && ImGui::IsMouseReleased(ImGuiMouseButton_Left))
        ImGui::SetWindowFocus("Settings##main");
    if (s.dropdown.open && s.dropdown.anchored && !options.empty())
        draw_dropdown(options, scale, base);
    else
        s.dropdown.hovered = false;
    ImGui::PopStyleVar(2);
    ImGui::PopStyleColor(3);
    report(open);
}
