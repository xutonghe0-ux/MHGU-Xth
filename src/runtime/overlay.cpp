#include "pause.h"
#include "encyclopedia.h"
// Forge's ImGui overlay: its "forge" window (About, Loaded Plugins, Plugin UI: each plugin's settings) and whatever
// plugins draw every frame. On the console Forge draws it with its own NVN renderer onto the image about to be shown;
// here Dear ImGui's Vulkan backend draws it into the window image, over the game (runtime/nvn/vulkan/device.c).
//
// Threads:
//   - the game's thread builds the frame (runtime/forge.c's frame update, after the plugins' forge_onUpdate): the
//     plugins' ImGui code runs there (their calls: runtime/forge_imgui.c); texture uploads too, under the Vulkan lock
//   - the render thread draws a copy of the last frame's draw lists (taken under a lock of its own, so it never
//     waits for plugin code)
//   - the host's main thread passes input on: while the menu is open, keyboard and mouse go to ImGui, and the
//     controller moves through the menu (runtime/host_input.c then gives the game none)
// The menu opens and closes with the key of Forge's config (nativeNX/forge/config.ini [menu] key; Insert by default).
// With a controller alone (an Android TV box): the settings' Mods tab opens it, over the settings, which wait under
// it (g_forge_over); Cancel in the Forge window (nothing else to cancel) or Start + Back closes it, back to them.
#include <algorithm>
#include <atomic>
#include <cfloat>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <string>
#include <vector>

#include <unistd.h>  // access

#include "imgui.h"
#include "xth_ui.h"
#include "forge_canvas.h"
#include "forge_textures.h"
#include "forge_texture_command.h"
#include "imgui_internal.h"  // (the Forge window's Cancel: ImGui's active item, popups and nav window)
#ifndef MHGU_NULL_BACKEND
#include "backends/imgui_impl_vulkan.h"
#else  // (no renderer: no overlay)
struct ImGui_ImplVulkan_InitInfo { int unused; };
static void ImGui_ImplVulkan_NewFrame() {}
static void ImGui_ImplVulkan_UpdateTexture(ImTextureData *) {}
#endif

#include "config.h"
#include "hdr_stats.h"
#include "touch.h"
#include "forge.h"
#include "menu_confirm.h"
#include "overlay.h"
#include "textinput.h"
#include "primary_touch525.h"
#include "perfstats.h"
#include "hle/chat.h"
#include "settings_locale.h"
#include "settings_panel.h"
#include "wheel_items_atlas.h"

extern "C" volatile uint64_t g_present_count;  // (runtime/rt.h: frames the game presented)

#define LOG(...) fprintf(stderr, __VA_ARGS__)

extern "C" {
void vk_lock(void);
void vk_unlock(void);
SDL_Window *ui_window(void);
void vi_pause_game(void);
int host_padbtn_record_idx(int sdl);
bool shader_prewarm_progress(uint64_t *done, uint64_t *total);  // (runtime/nvn/vulkan/exec.c)
bool romfs_mods_progress(int *done, int *total);                // (runtime/romfs.c)
}

static std::atomic<bool> g_enabled, g_ready, g_open;
static std::atomic<bool> g_settings_open, g_forge_open;
static std::atomic<bool> g_forge_over;  // the Forge menu was opened from the settings: they wait under it, not drawn
static std::mutex g_frame_lock;  // ImGui's frame: the game's thread, or the loading screen's before the game's first
static std::mutex g_texture_lock;
static ForgeTextures g_forge_textures;
static int g_menu_key;
#include "runtime_mod.h"
#include "mod_native.h"
static constexpr int RM_TEX_MAX = 128;
struct RmTexSlot { ImTextureData *tex; int alive, w, h; };
static RmTexSlot g_rm_tex[RM_TEX_MAX];
extern "C" {
int rm_ui_texture_create_raw(const void *rgba, int w, int h) {
    if (!rgba || w < 1 || h < 1 || w > 2048 || h > 2048) return 0;
    if (!ImGui::GetCurrentContext()) return 0;
    for (int i = 0; i < RM_TEX_MAX; i++) {
        if (g_rm_tex[i].tex) continue;
        ImTextureData *t = IM_NEW(ImTextureData)();
        t->Create(ImTextureFormat_RGBA32, w, h);
        memcpy(t->Pixels, rgba, (size_t)w * h * 4);
        ImGui::RegisterUserTexture(t);
        g_rm_tex[i].tex = t;
        g_rm_tex[i].alive = 1;
        g_rm_tex[i].w = w;
        g_rm_tex[i].h = h;
        return i + 1;
    }
    return 0;
}
void rm_ui_texture_destroy(int handle) {
    if (handle < 1 || handle > RM_TEX_MAX) return;
    RmTexSlot *s = &g_rm_tex[handle - 1];
    if (!s->tex || !s->alive) return;
    s->alive = 0;
    s->tex->WantDestroyNextFrame = true;  // ImGui sets WantDestroy, backend frees after ImageCount frames
}
void rm_ui_textures_reset(void) {
    for (int i = 0; i < RM_TEX_MAX; i++)
        if (g_rm_tex[i].tex && g_rm_tex[i].alive) {
            g_rm_tex[i].alive = 0;
            g_rm_tex[i].tex->WantDestroyNextFrame = true;
        }
}
}


// Item icon texture rect id in font atlas
int g_encyclopedia_icon_id = -1;
int g_encyclopedia_icon_w = 0, g_encyclopedia_icon_h = 0;
const short *g_encyclopedia_icon_rect = nullptr;
int g_icon_id = -1;
int g_icon_w = 0, g_icon_h = 0;            // route C silhouette sheet size (px)
const short *g_hud_rect = nullptr;          // [cell*4] = x,y,w,h in sheet px
const short *g_hud_cell = nullptr;         // [item_id] -> cell index, -1 unpaired
const unsigned char *g_hud_rgb = nullptr;  // [item_id*3] = tint RGB
int g_hud_id_max = 0;                      // largest item id the icon tables cover (HUD_ID_MAX)
int g_wheel_icon_id = -1;
int g_wheel_icon_w = 0, g_wheel_icon_h = 0;
const uint32_t *g_wheel_item_rgba = nullptr;
const unsigned char *g_wheel_item_index = nullptr;
const unsigned char *g_wheel_item_color = nullptr;
const uint32_t *g_wheel_item_palette = nullptr;
int g_wheel_item_id_count = 0, g_wheel_item_palette_count = 0;
int g_prowler_icon_id = -1, g_prowler_icon_w = 0, g_prowler_icon_h = 0;
const uint32_t *g_prowler_icon_rgba = nullptr;
const unsigned char *g_prowler_action_color = nullptr;
const uint32_t *g_prowler_action_palette = nullptr;
const char *const *g_prowler_action_name = nullptr;

// Gold corner ornaments texture rect in font atlas (self-drawn item bar four corners)
int g_corner_id = -1;
int g_corner_w = 0, g_corner_h = 0;        // corner sheet size (px)
const short *g_corner_rect = nullptr;      // [corner*4] = x,y,w,h in sheet px (TL,TR,BL,BR)
static float g_font_size;
static ImGuiStyle g_base_style;  // (unscaled; scaled copies follow the window's height)
static float g_scale;
ImFont *g_hud_font = nullptr;  // [#125] dedicated large-size face for self-drawn HUD text
#ifdef __ANDROID__
static struct {
    bool pressed, moving;
    ImVec2 from;
    float scroll;
} g_forge_drag;
#endif

// ------------------------------------------------------------------ input (main thread -> game thread)
struct Ev {
    enum { POS, BUTTON, WHEEL, KEY, TEXT, FOCUS, CLEAR } kind;
    bool down;
    bool touch;  // (POS, BUTTON: a finger's - ImGui then knows there was no hover before it, and none after it lifts)
    int button;
    float x, y;
    ImGuiKey key;
    SDL_Keymod mods;
    char text[32];
};
static std::mutex g_in_lock;
static std::vector<Ev> g_in;
static OverlayPad g_pad;

static void queue(const Ev &e) {
    std::lock_guard<std::mutex> l(g_in_lock);
    if (g_in.size() < 4096) g_in.push_back(e);
}

static ImGuiKey key_of(SDL_Scancode sc, SDL_Keycode kc) {
    if (kc >= SDLK_A && kc <= SDLK_Z) return (ImGuiKey)(ImGuiKey_A + (int)(kc - SDLK_A));  // (letters as labelled)
    if (sc >= SDL_SCANCODE_A && sc <= SDL_SCANCODE_Z) return (ImGuiKey)(ImGuiKey_A + (sc - SDL_SCANCODE_A));
    if (sc >= SDL_SCANCODE_1 && sc <= SDL_SCANCODE_9) return (ImGuiKey)(ImGuiKey_1 + (sc - SDL_SCANCODE_1));
    if (sc >= SDL_SCANCODE_F1 && sc <= SDL_SCANCODE_F12) return (ImGuiKey)(ImGuiKey_F1 + (sc - SDL_SCANCODE_F1));
    if (sc >= SDL_SCANCODE_KP_1 && sc <= SDL_SCANCODE_KP_9) return (ImGuiKey)(ImGuiKey_Keypad1 + (sc - SDL_SCANCODE_KP_1));
    switch (sc) {
    case SDL_SCANCODE_0: return ImGuiKey_0;
    case SDL_SCANCODE_TAB: return ImGuiKey_Tab;
    case SDL_SCANCODE_LEFT: return ImGuiKey_LeftArrow;
    case SDL_SCANCODE_RIGHT: return ImGuiKey_RightArrow;
    case SDL_SCANCODE_UP: return ImGuiKey_UpArrow;
    case SDL_SCANCODE_DOWN: return ImGuiKey_DownArrow;
    case SDL_SCANCODE_PAGEUP: return ImGuiKey_PageUp;
    case SDL_SCANCODE_PAGEDOWN: return ImGuiKey_PageDown;
    case SDL_SCANCODE_HOME: return ImGuiKey_Home;
    case SDL_SCANCODE_END: return ImGuiKey_End;
    case SDL_SCANCODE_INSERT: return ImGuiKey_Insert;
    case SDL_SCANCODE_DELETE: return ImGuiKey_Delete;
    case SDL_SCANCODE_BACKSPACE: return ImGuiKey_Backspace;
    case SDL_SCANCODE_SPACE: return ImGuiKey_Space;
    case SDL_SCANCODE_RETURN: return ImGuiKey_Enter;
    case SDL_SCANCODE_ESCAPE: return ImGuiKey_Escape;
    case SDL_SCANCODE_AC_BACK: return ImGuiKey_AppBack;  // (Android's Back: the settings menu's Back)
    case SDL_SCANCODE_APOSTROPHE: return ImGuiKey_Apostrophe;
    case SDL_SCANCODE_COMMA: return ImGuiKey_Comma;
    case SDL_SCANCODE_MINUS: return ImGuiKey_Minus;
    case SDL_SCANCODE_PERIOD: return ImGuiKey_Period;
    case SDL_SCANCODE_SLASH: return ImGuiKey_Slash;
    case SDL_SCANCODE_SEMICOLON: return ImGuiKey_Semicolon;
    case SDL_SCANCODE_EQUALS: return ImGuiKey_Equal;
    case SDL_SCANCODE_LEFTBRACKET: return ImGuiKey_LeftBracket;
    case SDL_SCANCODE_BACKSLASH: return ImGuiKey_Backslash;
    case SDL_SCANCODE_RIGHTBRACKET: return ImGuiKey_RightBracket;
    case SDL_SCANCODE_GRAVE: return ImGuiKey_GraveAccent;
    case SDL_SCANCODE_CAPSLOCK: return ImGuiKey_CapsLock;
    case SDL_SCANCODE_SCROLLLOCK: return ImGuiKey_ScrollLock;
    case SDL_SCANCODE_NUMLOCKCLEAR: return ImGuiKey_NumLock;
    case SDL_SCANCODE_PRINTSCREEN: return ImGuiKey_PrintScreen;
    case SDL_SCANCODE_PAUSE: return ImGuiKey_Pause;
    case SDL_SCANCODE_KP_0: return ImGuiKey_Keypad0;
    case SDL_SCANCODE_KP_PERIOD: return ImGuiKey_KeypadDecimal;
    case SDL_SCANCODE_KP_DIVIDE: return ImGuiKey_KeypadDivide;
    case SDL_SCANCODE_KP_MULTIPLY: return ImGuiKey_KeypadMultiply;
    case SDL_SCANCODE_KP_MINUS: return ImGuiKey_KeypadSubtract;
    case SDL_SCANCODE_KP_PLUS: return ImGuiKey_KeypadAdd;
    case SDL_SCANCODE_KP_ENTER: return ImGuiKey_KeypadEnter;
    case SDL_SCANCODE_KP_EQUALS: return ImGuiKey_KeypadEqual;
    case SDL_SCANCODE_LCTRL: return ImGuiKey_LeftCtrl;
    case SDL_SCANCODE_LSHIFT: return ImGuiKey_LeftShift;
    case SDL_SCANCODE_LALT: return ImGuiKey_LeftAlt;
    case SDL_SCANCODE_LGUI: return ImGuiKey_LeftSuper;
    case SDL_SCANCODE_RCTRL: return ImGuiKey_RightCtrl;
    case SDL_SCANCODE_RSHIFT: return ImGuiKey_RightShift;
    case SDL_SCANCODE_RALT: return ImGuiKey_RightAlt;
    case SDL_SCANCODE_RGUI: return ImGuiKey_RightSuper;
    case SDL_SCANCODE_APPLICATION: return ImGuiKey_Menu;
    default: return ImGuiKey_None;
    }
}

static void set_open(bool open) {
    g_forge_open = open;
    if(!open)textinput_forge_keyboard(false);
    if (!open) g_forge_over = false;  // (the settings under it, if any, come back)
    g_open = open || g_settings_open || encyclopedia_visible();
    SDL_Window *w = ui_window();
    if (g_open) SDL_ShowCursor();  // (full screen hides it: runtime/ui.c)
    else if (w && (SDL_GetWindowFlags(w) & SDL_WINDOW_FULLSCREEN)) SDL_HideCursor();
    Ev e = {};
    e.kind = Ev::CLEAR;  // (keys and buttons held as it opens or closes: released)
    queue(e);
    LOG("[overlay] forge %s, settings %s\n", open ? "open" : "closed", g_settings_open ? "open" : "closed");
}

static ImVec2 g_rm_origin, g_rm_content;
static ImU32 rm_col(uint32_t c) { return IM_COL32((c >> 24) & 255, (c >> 16) & 255, (c >> 8) & 255, c & 255); }
static ImVec2 rm_pt(float x, float y) { return ImVec2(g_rm_origin.x + x, g_rm_origin.y + y); }
static RmTexSlot *rm_tex_slot(int handle) {
    if (handle < 1 || handle > RM_TEX_MAX) return NULL;
    RmTexSlot *s = &g_rm_tex[handle - 1];
    return s->tex && s->alive ? s : NULL;
}
static void rm_tex_cleanup(void) {
    if (!ImGui::GetCurrentContext()) return;
    for (int i = 0; i < RM_TEX_MAX; i++) {
        RmTexSlot *s = &g_rm_tex[i];
        if (!s->tex || s->alive) continue;
        if (s->tex->Status == ImTextureStatus_Destroyed) {
            ImGui::UnregisterUserTexture(s->tex);
            IM_DELETE(s->tex);
            memset(s, 0, sizeof *s);
        }
    }
}
static void rm_ui_space_draw(float h) { ImGui::Dummy(ImVec2(0, h > 0 ? h : 0)); }
static void rm_ui_rect_draw(float x, float y, float w, float h, uint32_t c) {
    if (w > 0 && h > 0) ImGui::GetWindowDrawList()->AddRectFilled(rm_pt(x, y), rm_pt(x + w, y + h), rm_col(c));
}
static void rm_ui_line_draw(float x1, float y1, float x2, float y2, float th, uint32_t c) {
    ImGui::GetWindowDrawList()->AddLine(rm_pt(x1, y1), rm_pt(x2, y2), rm_col(c), th > 0 ? th : 1.0f);
}
static void rm_ui_text_at_draw(float x, float y, const char *s, uint32_t c) {
    if (s && *s) ImGui::GetWindowDrawList()->AddText(rm_pt(x, y), rm_col(c), s);
}
static void rm_ui_image_draw(int handle, float w, float h) {
    RmTexSlot *s = rm_tex_slot(handle);
    if (!s) return;
    if (w <= 0) w = (float)s->w;
    if (h <= 0) h = (float)s->h;
    ImGui::Image(s->tex->GetTexRef(), ImVec2(w, h));
}
static void rm_ui_image_at_draw(int handle, float x, float y, float w, float h) {
    RmTexSlot *s = rm_tex_slot(handle);
    if (!s) return;
    if (w <= 0) w = (float)s->w;
    if (h <= 0) h = (float)s->h;
    ImGui::GetWindowDrawList()->AddImage(s->tex->GetTexRef(), rm_pt(x, y), rm_pt(x + w, y + h));
}
static void hud_image(int handle, float x, float y, float x2, float y2,
                      float u, float v, float u2, float v2, uint32_t color) {
    RmTexSlot *s = rm_tex_slot(handle);
    if (s) ImGui::GetForegroundDrawList()->AddImage(s->tex->GetTexRef(), {x,y}, {x2,y2}, {u,v}, {u2,v2}, rm_col(color));
}
static void hud_rect(float x, float y, float x2, float y2, uint32_t color, float rounding) {
    ImGui::GetForegroundDrawList()->AddRectFilled({x,y}, {x2,y2}, rm_col(color), rounding);
}
static void hud_circle(float x, float y, float r, uint32_t color) {
    if (r > 0) ImGui::GetForegroundDrawList()->AddCircleFilled({x,y}, r, rm_col(color));
}
static void hud_triangle(float x, float y, float x2, float y2, float x3, float y3, uint32_t color) {
    ImGui::GetForegroundDrawList()->AddTriangleFilled({x,y}, {x2,y2}, {x3,y3}, rm_col(color));
}
static void hud_text(float x, float y, float size, uint32_t color, const char *text) {
    if (text && size > 0) ImGui::GetForegroundDrawList()->AddText(ImGui::GetFont(), size, {x,y}, rm_col(color), text);
}
static void hud_measure(float size, const char *text, float *w, float *h) {
    ImVec2 m = text && size > 0 ? ImGui::GetFont()->CalcTextSizeA(size, FLT_MAX, 0, text) : ImVec2();
    if (w) *w = m.x;
    if (h) *h = m.y;
}
static void rm_ui_progress_draw(float x, float y, float w, float h, float frac, uint32_t fg, uint32_t bg) {
    if (w <= 0) return;
    if (h <= 0) h = 8;
    if (frac < 0) frac = 0;
    if (frac > 1) frac = 1;
    ImDrawList *dl = ImGui::GetWindowDrawList();
    dl->AddRectFilled(rm_pt(x, y), rm_pt(x + w, y + h), rm_col(bg));
    if (frac > 0) dl->AddRectFilled(rm_pt(x, y), rm_pt(x + w * frac, y + h), rm_col(fg));
}
static float rm_ui_content_w_draw(void) { return g_rm_content.x; }
static float rm_ui_content_h_draw(void) { return g_rm_content.y; }

static void rm_ui_text_draw(const char *s) { ImGui::TextUnformatted(s ? s : ""); }
static int rm_ui_button_draw(const char *l) { return ImGui::Button(l ? l : "") ? 1 : 0; }
static int rm_ui_checkbox_draw(const char *l, int v) {
    bool b = v != 0;
    ImGui::Checkbox(l ? l : "", &b);
    return b ? 1 : 0;
}
static double rm_ui_slider_draw(const char *l, double v, double mn, double mx, double st) {
    float f = (float)v;
    if (l) {
        const float w = ImGui::GetContentRegionAvail().x;
        ImGui::SetNextItemWidth(std::max(w * .32f, std::min(w * .58f,
            w - ImGui::CalcTextSize(l, nullptr, true).x - ImGui::GetStyle().ItemInnerSpacing.x)));
    }
    ImGui::DragFloat(l ? l : "", &f, (float)(st > 0 ? st : 0.1), (float)mn, (float)mx, "%.2f");
    return (double)f;
}
static int rm_ui_input_draw(const char *l, char *buf, int size) {
    if (!buf || size < 2) return 0;
    return ImGui::InputText(l ? l : "", buf, (size_t)size) ? 1 : 0;
}
static bool g_rm_tree[16];
static int g_rm_tree_n;
static int rm_ui_table_draw(const char *l, const char *data) {
    char tmp[2048];
    snprintf(tmp, sizeof tmp, "%s", data ? data : "");
    const char *rows[33][8];
    int ncols = 0, nrows = 0;
    char *line = tmp;
    while (line && *line && nrows < 33) {
        char *nl = strchr(line, '\n');
        if (nl) *nl = 0;
        if (*line) {
            int c = 0;
            char *p = line;
            while (p && c < 8) {
                char *bar = strchr(p, '|');
                if (bar) *bar = 0;
                rows[nrows][c++] = p;
                p = bar ? bar + 1 : nullptr;
            }
            if (nrows == 0) ncols = c;
            nrows++;
        }
        line = nl ? nl + 1 : nullptr;
    }
    if (nrows < 2 || ncols < 1) return -1;
    int clicked = -1;
    char id[160];
    snprintf(id, sizeof id, "%s##rmtable", (l && *l) ? l : "table");
    if (ImGui::BeginTable(id, ncols, ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg | ImGuiTableFlags_Resizable | ImGuiTableFlags_ScrollY, ImVec2(0, 120))) {
        for (int c = 0; c < ncols; c++) ImGui::TableSetupColumn(rows[0][c]);
        ImGui::TableHeadersRow();
        for (int r = 1; r < nrows; r++) {
            ImGui::TableNextRow();
            for (int c = 0; c < ncols; c++) {
                ImGui::TableSetColumnIndex(c);
                if (ImGui::Selectable(rows[r][c], false, ImGuiSelectableFlags_SpanAllColumns | ImGuiSelectableFlags_AllowOverlap)) clicked = r - 1;
            }
        }
        ImGui::EndTable();
    }
    return clicked;
}
static int rm_ui_tree_draw(const char *l) {
    bool open = ImGui::TreeNode(l ? l : "tree");
    if (g_rm_tree_n < 16) g_rm_tree[g_rm_tree_n++] = open;
    return open ? 1 : 0;
}
static void rm_ui_tree_end_draw(void) {
    if (g_rm_tree_n > 0) {
        if (g_rm_tree[--g_rm_tree_n]) ImGui::TreePop();
    }
}
static int rm_ui_select_draw(const char *l, const char *opts, int idx) {
    char tmp[512];
    snprintf(tmp, sizeof tmp, "%s", opts ? opts : "");
    const char *items[32];
    int n = 0;
    char *p = tmp;
    while (p && *p && n < 32) {
        char *bar = strchr(p, '|');
        if (bar) *bar = 0;
        if (*p) items[n++] = p;
        p = bar ? bar + 1 : nullptr;
    }
    if (n < 1) return idx;
    if (idx < 0 || idx >= n) idx = 0;
    ImGui::Combo(l ? l : "", &idx, items, n);
    return idx;
}


static uint32_t gu_style_draw(unsigned op, const void *data, unsigned count, uint32_t value, float width) {
    if (op == 7) {
        ImVec2 origin;
        memcpy(&origin, data, sizeof origin);
        if (!std::isfinite(origin.x) || !std::isfinite(origin.y) || !(width > 0 && width < 512)) return 0;
        const char *s = static_cast<const char *>(data) + sizeof origin;
        ImGui::GetForegroundDrawList()->AddText(nullptr, width, origin, value, s, s + count);
        return 1;
    }
    if (op != 6 || count != 2 || !(width >= 0 && width < 128)) return 0;
    ImVec2 points[2];
    memcpy(points, data, sizeof points);
    for (const auto &p : points)
        if (!std::isfinite(p.x) || !std::isfinite(p.y)) return 0;
    ImGui::GetForegroundDrawList()->AddRectFilled(points[0], points[1], value, width);
    return 1;
}

#define FONT_MAX (64u << 20)
#define RM_FONT_MAX RM_UI_FONT_MAX
struct RmFontSlot { ImFont *font; float size; int alive; };
static RmFontSlot g_rm_fonts[RM_FONT_MAX];
static char g_rm_font_err[240];
static int g_rm_font_push_depth;
static bool g_rm_in_panel_draw;
#define FONT_PAD (256u << 10)
static uint32_t be16(const unsigned char *p) { return (uint32_t)p[0] << 8 | p[1]; }
static uint32_t be32(const unsigned char *p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }
static const char *font_problem(const unsigned char *d, size_t n, int font_no, bool from_mod) {
    if (n < 12) return "too short";
    if (n > FONT_MAX) return "too large";
    size_t off = 0;
    if (!memcmp(d, "ttcf", 4)) {
        if (font_no < 0 || 12 + 4 * ((size_t)font_no + 1) > n || (uint32_t)font_no >= be32(d + 8)) return "no such face";
        off = be32(d + 12 + 4 * (size_t)font_no);
    } else if (font_no != 0) {
        return "no such face";
    }
    if (off + 12 > n) return "its table directory is outside the file";
    uint32_t version = be32(d + off);
    if (version != 0x00010000 && version != 0x74727565 && version != 0x4F54544F)  // (1.0, 'true', 'OTTO')
        return "not a TrueType / OpenType font";
    size_t nt = be16(d + off + 4);
    if (!nt || off + 12 + 16 * nt > n) return "its table directory is outside the file";
    struct Table { char tag[5]; size_t at, len; bool found; };
    Table t[] = {{"cmap"}, {"head"}, {"hhea"}, {"hmtx"}, {"maxp"}, {"loca"}, {"glyf"}, {"CFF "}};
    enum { CMAP, HEAD, HHEA, HMTX, MAXP, LOCA, GLYF, CFF };
    for (size_t i = 0; i < nt; i++) {
        const unsigned char *r = d + off + 12 + 16 * i;
        size_t at = be32(r + 8), len = be32(r + 12);
        if (at > n || len > n - at) return "a table is outside the file";
        for (Table &e : t)  // (the first of a tag, as stb_truetype takes)
            if (!e.found && !memcmp(r, e.tag, 4)) e.at = at, e.len = len, e.found = true;
    }
    for (int k : {CMAP, HEAD, HHEA, HMTX, MAXP})
        if (!t[k].found) return "a table it needs is missing";
    if (!t[GLYF].found && !t[CFF].found) return "no glyphs (glyf / CFF)";
    if (!t[GLYF].found && t[CFF].len < 4) return "its CFF table is too short";
    if (t[HEAD].len < 54 || t[HHEA].len < 36 || t[MAXP].len < 6 || t[CMAP].len < 4) return "a table is too short";
    size_t glyphs = be16(d + t[MAXP].at + 4), metrics = be16(d + t[HHEA].at + 34);
    if (!metrics || metrics > glyphs || 4 * metrics + 2 * (glyphs - metrics) > t[HMTX].len)
        return "its metrics (hmtx) don't cover its glyphs";
    // the cmap's subtables (stb_truetype picks one of them)
    const unsigned char *cmap = d + t[CMAP].at;
    size_t subtables = be16(cmap + 2);
    if (4 + 8 * subtables > t[CMAP].len) return "its cmap is too short";
    for (size_t i = 0; i < subtables; i++) {
        size_t at = be32(cmap + 4 + 8 * i + 4);
        if (at + 8 > t[CMAP].len) return "a cmap subtable is outside the cmap";
        uint32_t format = be16(cmap + at);
        size_t len = format == 8 || format == 10 || format == 12 || format == 13 ? be32(cmap + at + 4)
                   : format == 14 ? be32(cmap + at + 2) : be16(cmap + at + 2);
        if (from_mod && len > t[CMAP].len - at) return "a cmap subtable is outside the cmap";
    }
    if (t[GLYF].found) {  // (TrueType outlines: every glyph's place in glyf, from loca)
        uint32_t format = be16(d + t[HEAD].at + 50);
        if (!t[LOCA].found || format > 1) return "no glyph index (loca)";
        size_t size = format ? 4 : 2;
        if ((glyphs + 1) * size > t[LOCA].len) return "its glyph index (loca) is too short";
        const unsigned char *loca = d + t[LOCA].at;
        for (size_t g = 0; g < glyphs; g++) {
            size_t a = format ? be32(loca + 4 * g) : 2 * be16(loca + 2 * g);
            size_t b = format ? be32(loca + 4 * g + 4) : 2 * be16(loca + 2 * g + 2);
            if (a > t[GLYF].len || b > t[GLYF].len || (a != b && a + 10 > t[GLYF].len)) return "a glyph is outside glyf";
        }
    }
    return nullptr;
}

// The font for ImGui: a copy in ImGui's memory (the atlas keeps it for the glyphs it loads later, and frees it with
// IM_FREE), FONT_PAD zero bytes after it (font_problem)
static void *font_for_imgui(const void *file, size_t n) {
    unsigned char *owned = (unsigned char *)IM_ALLOC(n + FONT_PAD);
    memcpy(owned, file, n);
    memset(owned + n, 0, FONT_PAD);
    return owned;
}

static void rm_font_fail(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(g_rm_font_err, sizeof g_rm_font_err, fmt, ap);
    va_end(ap);
    LOG("[rm] ui font: %s\n", g_rm_font_err);
}
static int rm_ui_font_add_data(const void *data, uint32_t len, float size_px) {
    g_rm_font_err[0] = 0;
    if (!ImGui::GetCurrentContext()) { rm_font_fail("overlay is not initialized"); return 0; }
    if (g_rm_in_panel_draw) { rm_font_fail("load fonts in rmod_init or host.frame, not inside a panel/HUD draw"); return 0; }
    if (!data || len < 128 || len > FONT_MAX) { rm_font_fail("font data must be 128 B .. 64 MiB"); return 0; }
    float size = size_px > 0 ? size_px : g_font_size;
    if (size < 6 || size > 128) { rm_font_fail("font size must be 6..128 px (got %.1f)", (double)size); return 0; }
    const char *why = font_problem((const unsigned char *)data, len, 0, true);
    if (why) { rm_font_fail("not a font ImGui can read: %s", why); return 0; }
    int slot = -1;
    for (int i = 0; i < RM_FONT_MAX; i++) if (!g_rm_fonts[i].alive) { slot = i; break; }
    if (slot < 0) { rm_font_fail("no free font slot (at most %d custom fonts)", RM_FONT_MAX); return 0; }
    void *owned = font_for_imgui(data, len);
    if (!owned) { rm_font_fail("out of memory"); return 0; }
    ImFontConfig cfg;
    cfg.SizePixels = size;
    ImFont *f = ImGui::GetIO().Fonts->AddFontFromMemoryTTF(owned, (int)len, size, &cfg);
    if (!f) { rm_font_fail("ImGui rejected the font"); return 0; }
    g_rm_fonts[slot] = {f, size, 1};
    return slot + 1;
}
static int rm_ui_font_add(const void *data, uint32_t len, float size_px) {
    return rm_ui_font_add_data(data, len, size_px);
}
static int rm_ui_font_add_builtin(const char *name, float size_px) {
    g_rm_font_err[0] = 0;
    if (!name || !*name) { rm_font_fail("builtin font name required (jetbrains, cjk, emoji)"); return 0; }
    const char *base = name;
    while (*base == '@') base++;
    char low[32];
    size_t i = 0;
    for (; base[i] && i + 1 < sizeof low; i++) low[i] = (char)tolower((unsigned char)base[i]);
    low[i] = 0;
    ImFont *font = ImGui::GetIO().FontDefault;
    if (!strcmp(low, "cjk") || !strcmp(low, "emoji")) font = g_hud_font ? g_hud_font : font;
    else if (strcmp(low, "jetbrains") && strcmp(low, "ui") && strcmp(low, "default")) return 0;
    if (!font) return 0;
    const float size = size_px > 0 ? size_px : g_font_size;
    if (size < 6 || size > 128) return 0;
    for (int j = 0; j < RM_FONT_MAX; ++j) {
        if (!g_rm_fonts[j].alive) {
            g_rm_fonts[j] = {font, size, 1};
            return j + 1;
        }
    }
    return 0;
}
static int rm_ui_font_push(int handle) {
    if (handle < 1 || handle > RM_FONT_MAX) return 0;
    RmFontSlot *s = &g_rm_fonts[handle - 1];
    if (!s->alive || !s->font) return 0;
    ImGui::PushFont(s->font, s->size);
    g_rm_font_push_depth++;
    return 1;
}
static void rm_ui_font_pop(void) {
    if (g_rm_font_push_depth > 0) {
        ImGui::PopFont();
        g_rm_font_push_depth--;
    }
}
static const char *rm_ui_font_last_error(void) { return g_rm_font_err; }
static const RmUiFontOps g_rm_font_ops = {rm_ui_font_add, rm_ui_font_add_builtin, rm_ui_font_push, rm_ui_font_pop,
                                          rm_ui_font_last_error};
static void rm_ui_font_bind_overlay(void) { rm_ui_font_bind(&g_rm_font_ops); }

static void draw_runtime_mods748(void *cpu) {
    rm_tex_cleanup();
    const auto display = ImGui::GetIO().DisplaySize;
    if (gu_styles_have_hud()) gu_styles_draw(cpu, gu_style_draw, display.x, display.y);
    const RmUiDrawOps ops = {
        rm_ui_text_draw, rm_ui_button_draw, rm_ui_checkbox_draw, rm_ui_slider_draw,
        rm_ui_input_draw, rm_ui_select_draw, rm_ui_table_draw, rm_ui_tree_draw, rm_ui_tree_end_draw,
        rm_ui_space_draw, rm_ui_rect_draw, rm_ui_line_draw, rm_ui_text_at_draw, rm_ui_image_draw,
        rm_ui_image_at_draw, rm_ui_progress_draw, rm_ui_content_w_draw, rm_ui_content_h_draw
    };
    rm_ui_draw_bind(&ops);
    const RmHudFrame hud = {sizeof(RmHudFrame), RM_HUD_VERSION, display.x, display.y, g_open ? 1 : 0,
                            hud_image, hud_rect, hud_circle, hud_triangle, hud_text, hud_measure};
    for (int i = runtime_mods_ui_panel_count() - 1; i >= 0; --i) {
        g_rm_in_panel_draw = true;
        const int depth = g_rm_font_push_depth;
        const int font_handle = runtime_mods_ui_panel_font(i);
        if (font_handle) rm_ui_font_push(font_handle);
        const bool drew_hud = runtime_mods_ui_draw_hud(i, &hud) != 0;
        while (g_rm_font_push_depth > depth) rm_ui_font_pop();
        g_rm_in_panel_draw = false;
        if (drew_hud) continue;
        const char *title = runtime_mods_ui_panel_title(i);
        if (!title) continue;
        bool open = true;
        ImGui::PushID(i);
        float x = 0, y = 0;
        if (runtime_mods_ui_panel_pos(i, &x, &y)) ImGui::SetNextWindowPos(ImVec2(x, y));
        if (runtime_mods_ui_panel_size(i, &x, &y)) ImGui::SetNextWindowSize(ImVec2(x, y));
        if (runtime_mods_ui_panel_page(i)) {
            const ImGuiViewport *vp = ImGui::GetMainViewport();
            ImGui::SetNextWindowPos(vp->WorkPos);
            ImGui::SetNextWindowSize(vp->WorkSize);
        }
        if (ImGui::Begin(title, &open, runtime_mods_ui_panel_input(i) ? 0 : ImGuiWindowFlags_NoInputs)) {
            g_rm_origin = ImGui::GetCursorScreenPos();
            g_rm_content = ImGui::GetContentRegionAvail();
            int saved_depth = g_rm_font_push_depth;
            int font = runtime_mods_ui_panel_font(i);
            if (font) rm_ui_font_push(font);
            g_rm_in_panel_draw = true;
            runtime_mods_ui_panel_draw(i);
            while (g_rm_font_push_depth > saved_depth) rm_ui_font_pop();
            g_rm_in_panel_draw = false;
        }
        ImGui::End();
        ImGui::PopID();
        if (!open) runtime_mods_ui_panel_close(i);
    }
    rm_ui_draw_bind(nullptr);
}
static std::atomic<int> g_face_positions[4] = {1, 0, 3, 2};
void overlay_face_positions(const int positions[4]) {
    for (int i = 0; i < 4; ++i) g_face_positions[i] = positions[i];
}
int overlay_face_position(int semantic) { return g_face_positions[semantic & 3]; }

static std::atomic<bool> g_inline_text{false};
static std::atomic<int> g_inline_type{0};
void overlay_set_inline_text(bool on) { g_inline_text = on; }
bool overlay_inline_text(void) { return g_inline_text.load(); }
void overlay_set_inline_text_type(int type) { g_inline_type = type; }
int overlay_inline_text_type(void) { return g_inline_type.load(); }
void overlay_request_close(void) {
    settings_panel_request_close();
    g_forge_over = false;  // (the exit question shows, beside the Forge window if it is open)
    g_settings_open = true;
    set_open(g_forge_open);
}
bool overlay_settings_dirty(void) { return settings_panel_dirty(); }
void overlay_toggle_settings(void) {
    if (!g_enabled) return;
    if (encyclopedia_visible()) { encyclopedia_hide(); set_open(g_forge_open); return; }
    if (g_forge_over) { set_open(false); return; }  // (back to the settings under it)
    if (g_settings_open) { settings_panel_request_back(); return; }
    g_settings_open = true;
    set_open(g_forge_open);
}
void overlay_menu_chord(void) {
    if (!g_enabled) return;
    if (g_forge_open && !g_settings_open) { set_open(false); return; }  // (Forge's menu alone: closed)
    overlay_toggle_settings();
}

// A finger as the menus' mouse: SDL's own mouse events made from a touch, or runtime/touch.cpp's (to_menu), which it
// makes by hand and gives no time
static bool finger_mouse(SDL_MouseID which, Uint64 timestamp) { return which == SDL_TOUCH_MOUSEID || !timestamp; }
static PrimaryTouch525 mod_touch525; // protected by g_in_lock
extern "C" void overlay_mod_touch_reset(void){
    std::lock_guard<std::mutex> lock(g_in_lock);
    mod_touch525.reset();
    Ev v={};v.kind=Ev::BUTTON;v.button=ImGuiMouseButton_Left;v.down=false;v.touch=true;
    v.x=v.y=-FLT_MAX;g_in.push_back(v);
}
extern "C" bool host_input_mouse_free(void);
bool overlay_event(const SDL_Event *e) {
    if (!g_enabled) return false;
    if (e->type == SDL_EVENT_KEY_DOWN && !e->key.repeat && settings_panel_key((int)e->key.scancode)) return true;
    if (e->type == SDL_EVENT_MOUSE_BUTTON_DOWN && settings_panel_mouse(e->button.button)) return true;
    if (e->type == SDL_EVENT_MOUSE_WHEEL &&
        settings_panel_wheel(e->wheel.integer_y * (e->wheel.direction == SDL_MOUSEWHEEL_FLIPPED ? -1 : 1)))
        return true;
    // A pad B press can arrive as an Android Back / Esc key event on SDL-Android: while capturing, swallow it so it
    // can't be routed as the panel's cancel/back key (it would otherwise leave the PadBind page).
    if (e->type == SDL_EVENT_KEY_DOWN && !e->key.repeat && settings_panel_pad_capturing() &&
        (e->key.scancode == SDL_SCANCODE_AC_BACK || e->key.scancode == SDL_SCANCODE_ESCAPE))
        return true;
    if (e->type == SDL_EVENT_GAMEPAD_BUTTON_DOWN) {
        if (settings_panel_padbtn(host_padbtn_record_idx((int)e->gbutton.button))) return true;
        if (settings_panel_pad_capturing()) return true;  // (capturing: swallow other face/nav keys, don't move the menu)
    }
    if (e->type == SDL_EVENT_GAMEPAD_AXIS_MOTION) {  // triggers (LT/RT) are axes: past the dead zone counts as a press
        int src = e->gaxis.axis == SDL_GAMEPAD_AXIS_LEFT_TRIGGER ? PAD_LT :
                  e->gaxis.axis == SDL_GAMEPAD_AXIS_RIGHT_TRIGGER ? PAD_RT : -1;
        if (src >= 0 && e->gaxis.value > 8000 && settings_panel_padbtn(src)) return true;
        if (settings_panel_pad_capturing()) return true;
    }
    if (e->type == SDL_EVENT_KEY_DOWN && !e->key.repeat && e->key.scancode == SDL_SCANCODE_F1) {
        overlay_toggle_settings();
        return true;
    }
    if (e->type == SDL_EVENT_KEY_DOWN && !e->key.repeat && (int)e->key.scancode == config_live_forge_key()) {
        set_open(!g_forge_open);
        return true;
    }
    if (!g_open && !host_input_mouse_free() && !runtime_mods_ui_input_any()) return false;
    SDL_Window *w = ui_window();
    float density = w ? SDL_GetWindowPixelDensity(w) : 1.0f;  // (ImGui works in the image's pixels)
    Ev v = {};
    switch (e->type) {
    case SDL_EVENT_FINGER_DOWN: case SDL_EVENT_FINGER_MOTION:
    case SDL_EVENT_FINGER_UP: case SDL_EVENT_FINGER_CANCELED: {
        if(!host_input_mouse_free())return false;
        int width=0,height=0;
        if(!w || !SDL_GetWindowSizeInPixels(w,&width,&height) || width<=0 || height<=0)return true;
        int kind=e->type==SDL_EVENT_FINGER_DOWN?PrimaryTouch525::DOWN:
            e->type==SDL_EVENT_FINGER_MOTION?PrimaryTouch525::MOVE:
            e->type==SDL_EVENT_FINGER_UP?PrimaryTouch525::UP:PrimaryTouch525::CANCEL;
        std::lock_guard<std::mutex> lock(g_in_lock);
        if(!mod_touch525.event(kind,e->tfinger.touchID,e->tfinger.fingerID,e->tfinger.x,e->tfinger.y))return true;
        v.kind=kind==PrimaryTouch525::MOVE?Ev::POS:Ev::BUTTON;
        v.touch=true;v.button=ImGuiMouseButton_Left;v.down=kind==PrimaryTouch525::DOWN;
        v.x=mod_touch525.u*width;v.y=mod_touch525.v*height;
        g_in.push_back(v);return true;
    }
    case SDL_EVENT_MOUSE_MOTION:
        if(host_input_mouse_free() && e->motion.which==SDL_TOUCH_MOUSEID)return true;
        v.kind = Ev::POS, v.x = e->motion.x * density, v.y = e->motion.y * density;
        v.touch = finger_mouse(e->motion.which, e->motion.timestamp);
        break;
    case SDL_EVENT_MOUSE_BUTTON_DOWN: case SDL_EVENT_MOUSE_BUTTON_UP: {
        if(host_input_mouse_free() && e->button.which==SDL_TOUCH_MOUSEID)return true;
        static const int map[] = {-1, ImGuiMouseButton_Left, ImGuiMouseButton_Middle, ImGuiMouseButton_Right, 3, 4};
        if (e->button.button >= 6 || map[e->button.button] < 0) return true;
        v.kind = Ev::BUTTON, v.button = map[e->button.button], v.down = e->type == SDL_EVENT_MOUSE_BUTTON_DOWN;
        v.x = e->button.x * density, v.y = e->button.y * density;
        v.touch = finger_mouse(e->button.which, e->button.timestamp);
        break;
    }
    case SDL_EVENT_MOUSE_WHEEL:
        v.kind = Ev::WHEEL, v.x = -e->wheel.x, v.y = e->wheel.y;
        break;
    case SDL_EVENT_KEY_DOWN: case SDL_EVENT_KEY_UP: {
        v.kind = Ev::KEY, v.down = e->type == SDL_EVENT_KEY_DOWN, v.mods = e->key.mod;
        v.key = key_of(e->key.scancode, e->key.key);
        queue(v);
        // the port's own keys still work (screenshots, Alt+Enter full screen)
        bool port_key = (e->key.scancode >= SDL_SCANCODE_F1 && e->key.scancode <= SDL_SCANCODE_F12) ||
                        ((e->key.scancode == SDL_SCANCODE_RETURN || e->key.scancode == SDL_SCANCODE_KP_ENTER) &&
                         (e->key.mod & SDL_KMOD_ALT));
        return !port_key;
    }
    case SDL_EVENT_TEXT_INPUT:
        v.kind = Ev::TEXT;
        SDL_strlcpy(v.text, e->text.text, sizeof v.text);
        break;
    case SDL_EVENT_WINDOW_FOCUS_LOST: case SDL_EVENT_WINDOW_FOCUS_GAINED:
        if(e->type==SDL_EVENT_WINDOW_FOCUS_LOST)overlay_mod_touch_reset();
        v.kind = Ev::FOCUS, v.down = e->type == SDL_EVENT_WINDOW_FOCUS_GAINED;
        queue(v);
        return false;  // (the game's input sees it too)
    default:
        return false;
    }
    queue(v);
    return true;
}

static bool g_pad_fresh;  // (g_in_lock) the host has given the controller since the last frame took it

void overlay_pad(const OverlayPad *p) {
    std::lock_guard<std::mutex> l(g_in_lock);
    // Capturing a PadBind slot: drop the polled pad nav at the source. g_pad stays zeroed so neither this frame's
    // ImGui nav nor any retained state can confirm/cancel or move the menu while waiting for the press.
    if (settings_panel_pad_capturing()) {
        g_pad = {};
        return;
    }
    g_pad = *p;
    g_pad_fresh = true;
}

bool overlay_enabled(void) { return g_enabled; }
bool overlay_menu_open(void) { return g_open; }

static void apply_input(ImGuiIO &io) {
    std::vector<Ev> evs;
    OverlayPad pad;
    bool fresh;
    {
        std::lock_guard<std::mutex> l(g_in_lock);
        evs.swap(g_in);
        pad = g_pad;
        fresh = g_pad_fresh;
        g_pad_fresh = false;
    }
    for (const Ev &e : evs) {
        switch (e.kind) {
        case Ev::POS:
            io.AddMouseSourceEvent(e.touch ? ImGuiMouseSource_TouchScreen : ImGuiMouseSource_Mouse);
            io.AddMousePosEvent(e.x, e.y);
            break;
        case Ev::BUTTON:
            io.AddMouseSourceEvent(e.touch ? ImGuiMouseSource_TouchScreen : ImGuiMouseSource_Mouse);
            io.AddMousePosEvent(e.x, e.y);
            io.AddMouseButtonEvent(e.button, e.down);
            if (e.touch && !e.down) io.AddMousePosEvent(-FLT_MAX, -FLT_MAX);  // (the finger is gone: nothing stays hovered)
            break;
        case Ev::WHEEL: io.AddMouseWheelEvent(e.x, e.y); break;
        case Ev::KEY:
            io.AddKeyEvent(ImGuiMod_Ctrl, (e.mods & SDL_KMOD_CTRL) != 0);
            io.AddKeyEvent(ImGuiMod_Shift, (e.mods & SDL_KMOD_SHIFT) != 0);
            io.AddKeyEvent(ImGuiMod_Alt, (e.mods & SDL_KMOD_ALT) != 0);
            io.AddKeyEvent(ImGuiMod_Super, (e.mods & SDL_KMOD_GUI) != 0);
            if (e.key != ImGuiKey_None) io.AddKeyEvent(e.key, e.down);
            break;
        case Ev::TEXT: io.AddInputCharactersUTF8(e.text); break;
        case Ev::FOCUS: io.AddFocusEvent(e.down); break;
        case Ev::CLEAR:
            io.ClearInputKeys();
            io.ClearInputMouse();
            memset(&g_pad, 0, sizeof g_pad);
            pad = {};
            fresh = false;  // (the zeros above are no reading: a button held through it is still held)
            break;
        }
    }
    // the controller (as Forge maps it: A activates, B cancels, the left stick and the d-pad move)
    if (!g_open) pad = {};
    // Capturing a PadBind slot: swallow the whole pad nav here too (the polled g_pad channel, separate from the SDL
    // events swallowed in overlay_event). The pressed button goes only through the padbtn capture channel; it must not
    // confirm/cancel or move the menu, otherwise A<->B can't be bound.
    if (settings_panel_pad_capturing()) pad = {};
    // Apply only to settings. Forge retains its existing semantic A/B mapping.
    bool settings = g_settings_open && !g_forge_over;  // (the settings have the controller)
    if (settings) {
        int a = overlay_face_position(0), b = overlay_face_position(1);
        int confirm, cancel;
        menu_confirm_buttons(menu_confirm_policy_now(), a, b, pad.a, pad.b, &confirm, &cancel);
        pad.a = confirm; pad.b = cancel;
    }
    // A or B held from the menu that had the controller (the settings' row that opened Forge's menu, Cancel that
    // closed it) does nothing in the next one until let go: as the host reads the controller, not as the clear left it
    static int last_policy = -1, was_owner;
    static bool wait_release;
    int owner = settings ? 1 : g_forge_open ? 2 : 0;
    if (owner && owner != was_owner) wait_release = true;
    was_owner = owner;
    int policy = settings ? menu_confirm_policy_now() : MENU_CONFIRM_ORIGINAL;
    if (last_policy >= 0 && policy != last_policy) wait_release = true;
    last_policy = policy;
    if (wait_release) {
        if (fresh && !pad.a && !pad.b) wait_release = false;
        pad.a = pad.b = false;
    }
    io.AddKeyEvent(ImGuiKey_GamepadFaceDown, pad.a);
    io.AddKeyEvent(ImGuiKey_GamepadFaceRight, pad.b);
    io.AddKeyEvent(ImGuiKey_GamepadFaceUp, pad.x);
    io.AddKeyEvent(ImGuiKey_GamepadFaceLeft, pad.y);
    io.AddKeyEvent(ImGuiKey_GamepadDpadUp, pad.up);
    io.AddKeyEvent(ImGuiKey_GamepadDpadDown, pad.down);
    io.AddKeyEvent(ImGuiKey_GamepadDpadLeft, pad.left);
    io.AddKeyEvent(ImGuiKey_GamepadDpadRight, pad.right);
    io.AddKeyEvent(ImGuiKey_GamepadL1, pad.l);
    io.AddKeyEvent(ImGuiKey_GamepadR1, pad.r);
    io.AddKeyEvent(ImGuiKey_GamepadStart, pad.plus);
    io.AddKeyEvent(ImGuiKey_GamepadBack, pad.minus);
    auto axis = [&](ImGuiKey k, float v) { io.AddKeyAnalogEvent(k, v > 0.2f, std::min(v, 1.0f)); };
    axis(ImGuiKey_GamepadLStickLeft, -pad.lx);
    axis(ImGuiKey_GamepadLStickRight, pad.lx);
    axis(ImGuiKey_GamepadLStickUp, pad.ly);
    axis(ImGuiKey_GamepadLStickDown, -pad.ly);
}

// ------------------------------------------------------------------ setup
static void forge_style(ImGuiStyle &style) {  // Forge's own (source/forge/graphics.cpp, Graphics::setupStyle)
    style.WindowPadding = {12.0f, 12.0f};
    style.WindowRounding = 2.0f;
    style.WindowBorderSize = 1.0f;
    style.WindowMinSize = {20.0f, 20.0f};
    style.WindowTitleAlign = {0.5f, 0.5f};
    style.WindowMenuButtonPosition = ImGuiDir_None;
    style.ChildRounding = 0.0f;
    style.ChildBorderSize = 1.0f;
    style.PopupRounding = 0.0f;
    style.PopupBorderSize = 1.0f;
    style.FramePadding = {6.0f, 6.0f};
    style.FrameRounding = 1.0f;
    style.FrameBorderSize = 0.0f;
    style.ItemSpacing = {12.0f, 6.0f};
    style.ItemInnerSpacing = {6.0f, 3.0f};
    style.CellPadding = {12.0f, 6.0f};
    style.IndentSpacing = 20.0f;
    style.ColumnsMinSpacing = 6.0f;
    style.ScrollbarSize = 12.0f;
    style.ScrollbarRounding = 0.0f;
    style.GrabMinSize = 12.0f;
    style.GrabRounding = 1.0f;
    style.TabRounding = 0.0f;
    style.TabBorderSize = 0.0f;
    style.TabCloseButtonMinWidthUnselected = 0.0f;
    style.ColorButtonPosition = ImGuiDir_Right;
    style.ButtonTextAlign = {0.5f, 0.5f};
    style.SelectableTextAlign = {0.0f, 0.0f};
    const ImVec4 bg = {0.078f, 0.086f, 0.102f, 1.0f}, dark = {0.047f, 0.055f, 0.071f, 1.0f},
                 frame = {0.118f, 0.133f, 0.149f, 1.0f}, line = {0.157f, 0.169f, 0.192f, 1.0f},
                 hover = {0.196f, 0.176f, 0.545f, 1.0f}, active = {0.235f, 0.216f, 0.596f, 1.0f},
                 accent = {0.498f, 0.514f, 1.0f, 1.0f}, bar = {0.098f, 0.106f, 0.122f, 1.0f},
                 dim = {0.196f, 0.176f, 0.545f, 0.502f}, sep = {0.157f, 0.184f, 0.251f, 1.0f};
    ImVec4 *c = style.Colors;
    c[ImGuiCol_Text] = {1.0f, 1.0f, 1.0f, 1.0f};
    c[ImGuiCol_TextDisabled] = {0.275f, 0.318f, 0.451f, 1.0f};
    c[ImGuiCol_WindowBg] = c[ImGuiCol_ChildBg] = c[ImGuiCol_PopupBg] = c[ImGuiCol_BorderShadow] = bg;
    c[ImGuiCol_Border] = line;
    c[ImGuiCol_FrameBg] = frame;
    c[ImGuiCol_FrameBgHovered] = line;
    c[ImGuiCol_FrameBgActive] = active;
    c[ImGuiCol_TitleBg] = c[ImGuiCol_TitleBgActive] = dark;
    c[ImGuiCol_TitleBgCollapsed] = bg;
    c[ImGuiCol_MenuBarBg] = bar;
    c[ImGuiCol_ScrollbarBg] = dark;
    c[ImGuiCol_ScrollbarGrab] = c[ImGuiCol_ScrollbarGrabActive] = frame;
    c[ImGuiCol_ScrollbarGrabHovered] = line;
    c[ImGuiCol_CheckMark] = c[ImGuiCol_SliderGrab] = accent;
    c[ImGuiCol_SliderGrabActive] = {0.537f, 0.553f, 1.0f, 1.0f};
    c[ImGuiCol_Button] = {0.257f, 0.267f, 0.554f, 1.0f};
    c[ImGuiCol_ButtonHovered] = c[ImGuiCol_HeaderHovered] = c[ImGuiCol_ResizeGripHovered] = hover;
    c[ImGuiCol_ButtonActive] = c[ImGuiCol_HeaderActive] = c[ImGuiCol_ResizeGripActive] = active;
    c[ImGuiCol_Header] = c[ImGuiCol_ResizeGrip] = frame;
    c[ImGuiCol_Separator] = c[ImGuiCol_SeparatorHovered] = c[ImGuiCol_SeparatorActive] = sep;
    c[ImGuiCol_Tab] = c[ImGuiCol_TabDimmed] = dark;
    c[ImGuiCol_TabHovered] = frame;
    c[ImGuiCol_TabSelected] = bar;
    c[ImGuiCol_TabDimmedSelected] = bg;
    c[ImGuiCol_PlotLines] = {0.522f, 0.600f, 0.702f, 1.0f};
    c[ImGuiCol_PlotLinesHovered] = {0.039f, 0.980f, 0.980f, 1.0f};
    c[ImGuiCol_PlotHistogram] = {1.0f, 0.290f, 0.596f, 1.0f};
    c[ImGuiCol_PlotHistogramHovered] = {0.996f, 0.475f, 0.698f, 1.0f};
    c[ImGuiCol_TableHeaderBg] = c[ImGuiCol_TableBorderStrong] = dark;
    c[ImGuiCol_TableBorderLight] = {0.0f, 0.0f, 0.0f, 1.0f};
    c[ImGuiCol_TableRowBg] = frame;
    c[ImGuiCol_TableRowBgAlt] = bar;
    c[ImGuiCol_TextSelectedBg] = active;
    c[ImGuiCol_DragDropTarget] = c[ImGuiCol_NavCursor] = c[ImGuiCol_NavWindowingHighlight] = accent;
    c[ImGuiCol_NavWindowingDimBg] = c[ImGuiCol_ModalWindowDimBg] = dim;
}

// The UI font built into the library (native/CMakeLists.txt embeds native/fonts/JetBrainsMapleMono-Regular.ttf):
// Latin, the Chinese glyphs and the controller icons, so the phone needs no font file beside the game data.
extern "C" {
extern const unsigned char _binary_font_ttf_start[];
extern const unsigned char _binary_font_ttf_end[];
}

// The context, ImGui's own font and Forge's style at 12 px: from the start (overlay_init_early), Forge's settings
// once its config is read (overlay_init). (Under g_frame_lock: the loading screen may be drawing.)
static void context_init(const char *font_path, float font_size) {
    if (!ImGui::GetCurrentContext()) {
        IMGUI_CHECKVERSION();
        ImGui::CreateContext();
        ImGuiIO &io = ImGui::GetIO();
        io.IniFilename = "forge_imgui.ini";  // (window positions; in the game folder, beside mhgurecomp.ini)
        io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard | ImGuiConfigFlags_NavEnableGamepad;
        io.BackendFlags |= ImGuiBackendFlags_HasGamepad;
        io.BackendPlatformName = "mhgu-relink";
    }
    ImGuiIO &io = ImGui::GetIO();
    g_font_size = font_size > 0 ? font_size : 12.0f;
    ImFontConfig cfg;
    cfg.SizePixels = g_font_size;
#ifdef __ANDROID__
    static const char *const sys_fonts[] = {"/system/fonts/Roboto-Medium.ttf", "/system/fonts/RobotoStatic-Regular.ttf",
                                            "/system/fonts/Roboto-Regular.ttf"};  // (the system's; Forge's is Roboto Medium)
    for (const char *p : sys_fonts)
        if (!font_path && access(p, R_OK) == 0) font_path = p;
#endif
    // The menu's Chinese text needs CJK glyphs: Roboto (and ImGui's own font) have none, so the Chinese
    // text drew as '?'. A CJK font is used (JetBrains Maple Mono, which has Latin and CJK in one file),
    // with the glyph range of our Chinese strings, so switching the language at run time needs no restart.
    static const char *const ui_fonts[] = {
        // on the phone: next to the app's files (drop the .ttf there) or the system's
        "/data/data/com.mhgu.xth/files/JetBrainsMapleMono-Regular.ttf",
        "/storage/emulated/0/Android/data/com.mhgu.xth/files/JetBrainsMapleMono-Regular.ttf",
        "/sdcard/Android/data/com.mhgu.xth/files/JetBrainsMapleMono-Regular.ttf",
        "/system/fonts/JetBrainsMapleMono-Regular.ttf",
        // desktop
        "/usr/share/fonts/TTF/JetBrains-Maple-Mono-NF-XX-XX/JetBrainsMapleMono-Regular.ttf",
        "/usr/share/fonts/TTF/JetBrains-Maple-Mono-NF-XX-XX/JetBrainsMapleMono-Medium.ttf",
        "/usr/share/fonts/jetbrains-maple-mono/JetBrainsMapleMono-Regular.ttf",
        "C:/Windows/Fonts/JetBrainsMapleMono-Regular.ttf",
        "/usr/local/share/fonts/JetBrainsMapleMono-Regular.ttf",
        "/System/Library/Fonts/PingFang.ttc",
        // the system's CJK fonts, when JetBrains Maple Mono is not there
        "/system/fonts/NotoSansCJK-Regular.ttc", "/system/fonts/NotoSansSC-Regular.otf",
        "/system/fonts/DroidSansFallbackFull.ttf", "/system/fonts/DroidSansFallback.ttf",
        "/usr/share/fonts/noto-cjk/NotoSansCJK-Regular.ttc",
        "/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc",
        "/usr/share/fonts/truetype/noto/NotoSansCJK-Regular.ttc",
        "/usr/share/fonts/truetype/wqy/wqy-microhei.ttc",
        "/usr/share/fonts/truetype/wqy/wqy-zenhei.ttc",
        "/usr/share/fonts/truetype/arphic/uming.ttc",
        "C:/Windows/Fonts/msyh.ttc", "C:/Windows/Fonts/simhei.ttf",
        nullptr};
    const char *cjk = getenv("MHGU_FONT");
#ifdef __ANDROID__
    // The font built into the library is always there and has the CJK glyphs: no dependence on the
    // device's system fonts (their CJK faces differ, and a face index can make the load fail).
    cjk = nullptr;
#elif defined(_WIN32)
    // Windows ships .ttc collections whose face indices differ (msyh.ttc has no face 2): use the built-in
    // font instead of risking an ImGui assertion. MHGU_FONT can still name a font explicitly.
    if (!cjk || !*cjk) cjk = nullptr;
#else
    if (!cjk || !*cjk)
        for (int i = 0; ui_fonts[i]; i++)
            if (access(ui_fonts[i], R_OK) == 0) { cjk = ui_fonts[i]; break; }
#endif
    const ImWchar *ranges = cjk ? io.Fonts->GetGlyphRangesChineseSimplifiedCommon() : nullptr;
    ImFont *font = nullptr;
    if (cjk) {
        // (the one font for everything: JetBrains Maple Mono has the Latin glyphs too)
        cfg.OversampleH = cfg.OversampleV = 1;
        if (strstr(cjk, ".ttc")) cfg.FontNo = 0;  // (a collection's first face: msyh/Noto index 2 is not always there)
        font = io.Fonts->AddFontFromFileTTF(cjk, g_font_size, &cfg, ranges);
        if (font) font_path = cjk;
    }
    cfg.OversampleH = cfg.OversampleV = 1;
    if (!font) {
        // No font on the device/desktop: the one built in. Its bytes are static (the executable's), so the
        // atlas must not free them. (The desktop Makefile and the Android CMake embed the same font.)
        const size_t n = (size_t)(_binary_font_ttf_end - _binary_font_ttf_start);
        ImFontConfig mem = cfg;
        mem.FontDataOwnedByAtlas = false;
        font = io.Fonts->AddFontFromMemoryTTF((void *)_binary_font_ttf_start, (int)n, g_font_size, &mem,
                                              io.Fonts->GetGlyphRangesChineseSimplifiedCommon());
        if (font) font_path = "<built in>";
    }
    if (!font && font_path) font = io.Fonts->AddFontFromFileTTF(font_path, g_font_size, &cfg);
    if (!font) io.Fonts->AddFontDefaultVector(&cfg);
    ImFontConfig hudcfg = cfg;
    hudcfg.SizePixels = 36.0f;
    hudcfg.FontDataOwnedByAtlas = false;
    g_hud_font = io.Fonts->AddFontFromMemoryTTF((void *)_binary_font_ttf_start,
        (int)(_binary_font_ttf_end-_binary_font_ttf_start), 36.0f, &hudcfg,
        io.Fonts->GetGlyphRangesChineseSimplifiedCommon());
    if (g_icon_id < 0) {
    // Route C silhouette sheet to font atlas (768x384 RGBA, 122 cells). id->cell map fills on-device.
    #include "hud_icons.h"
    ImFontAtlasRect icon_rect;
    ImFontAtlasRectId icon_id = io.Fonts->AddCustomRect(HUD_ICON_SHEET_W, HUD_ICON_SHEET_H, &icon_rect);
    #include "wheel_items_atlas.h"
    ImFontAtlasRect wheel_rect;
    ImFontAtlasRectId wheel_id = io.Fonts->AddCustomRect(WHEEL_ITEM_ATLAS_SIZE, WHEEL_ITEM_ATLAS_SIZE, &wheel_rect);
    #include "prowler_icons.h"
    ImFontAtlasRect prowler_rect;
    ImFontAtlasRectId prowler_id = io.Fonts->AddCustomRect(PROWLER_ICON_SHEET_W, PROWLER_ICON_SHEET_H, &prowler_rect);
    // Gold corner ornaments sheet (2x2 corners) merged into the same atlas, registered before Build().
    #include "hud_corners.h"
    ImFontAtlasRect corner_rect;
    ImFontAtlasRectId corner_id = io.Fonts->AddCustomRect(HUD_CORNER_SHEET_W, HUD_CORNER_SHEET_H, &corner_rect);
        ImFontAtlasRect encyc_rect;
        ImFontAtlasRectId encyc_icon_id = -1;
        if (encyclopedia_icon_sheet() && encyclopedia_icon_sheet_width() > 0)
            encyc_icon_id = io.Fonts->AddCustomRect(encyclopedia_icon_sheet_width(),
                                                    encyclopedia_icon_sheet_height(), &encyc_rect);
    io.Fonts->Build();
    if (icon_id >= 0) {
        unsigned char *atlas_pixels = nullptr;
        int aw = 0, ah = 0;
        io.Fonts->GetTexDataAsRGBA32(&atlas_pixels, &aw, &ah);
        if (atlas_pixels) {
            io.Fonts->GetCustomRect(icon_id, &icon_rect);
            fprintf(stderr, "[iconatlas] id=%d aw=%d ah=%d rect=(%d,%d,%d,%d) sheet=%dx%d\n",
                    icon_id, aw, ah, icon_rect.x, icon_rect.y, icon_rect.w, icon_rect.h, HUD_ICON_SHEET_W, HUD_ICON_SHEET_H);
            for (int y = 0; y < HUD_ICON_SHEET_H && icon_rect.y + y < ah; y++) {
                unsigned char *dst = atlas_pixels + ((icon_rect.y + y) * aw + icon_rect.x) * 4;
                const unsigned char *src = hud_icon_rgba + y * HUD_ICON_SHEET_W * 4;
                memcpy(dst, src, HUD_ICON_SHEET_W * 4);
            }
        }
    }
    if (wheel_id >= 0) {
        unsigned char *atlas_pixels = nullptr;
        int aw = 0, ah = 0;
        io.Fonts->GetTexDataAsRGBA32(&atlas_pixels, &aw, &ah);
        if (atlas_pixels) {
            io.Fonts->GetCustomRect(wheel_id, &wheel_rect);
            fprintf(stderr, "[wheel-icon-atlas] id=%d rect=(%d,%d,%d,%d) sheet=%dx%d ids=%d\n",
                    wheel_id, wheel_rect.x, wheel_rect.y, wheel_rect.w, wheel_rect.h,
                    WHEEL_ITEM_ATLAS_SIZE, WHEEL_ITEM_ATLAS_SIZE, WHEEL_ITEM_ID_COUNT);
            for (int y = 0; y < WHEEL_ITEM_ATLAS_SIZE && wheel_rect.y + y < ah; y++) {
                unsigned char *dst = atlas_pixels + ((wheel_rect.y + y) * aw + wheel_rect.x) * 4;
                const unsigned char *src = (const unsigned char *)(wheel_item_rgba + y * WHEEL_ITEM_ATLAS_SIZE);
                memcpy(dst, src, WHEEL_ITEM_ATLAS_SIZE * 4);
            }
        }
    }
    if (corner_id >= 0) {
        unsigned char *catlas = nullptr;
        int caw = 0, cah = 0;
        io.Fonts->GetTexDataAsRGBA32(&catlas, &caw, &cah);
        if (catlas) {
            io.Fonts->GetCustomRect(corner_id, &corner_rect);
            fprintf(stderr, "[corneratlas] id=%d rect=(%d,%d,%d,%d) sheet=%dx%d\n",
                    corner_id, corner_rect.x, corner_rect.y, corner_rect.w, corner_rect.h,
                    HUD_CORNER_SHEET_W, HUD_CORNER_SHEET_H);
            for (int y = 0; y < HUD_CORNER_SHEET_H && corner_rect.y + y < cah; y++) {
                unsigned char *dst = catlas + ((corner_rect.y + y) * caw + corner_rect.x) * 4;
                const unsigned char *src = hud_corner_rgba + y * HUD_CORNER_SHEET_W * 4;
                memcpy(dst, src, HUD_CORNER_SHEET_W * 4);
            }
        }
    }
    if (prowler_id >= 0) {
        unsigned char *atlas_pixels = nullptr;
        int aw = 0, ah = 0;
        io.Fonts->GetTexDataAsRGBA32(&atlas_pixels, &aw, &ah);
        if (atlas_pixels) {
            io.Fonts->GetCustomRect(prowler_id, &prowler_rect);
            for (int y = 0; y < PROWLER_ICON_SHEET_H && prowler_rect.y + y < ah; y++) {
                unsigned char *dst = atlas_pixels + ((prowler_rect.y+y)*aw+prowler_rect.x)*4;
                const unsigned char *src = reinterpret_cast<const unsigned char *>(prowler_icon_rgba+y*PROWLER_ICON_SHEET_W);
                memcpy(dst, src, PROWLER_ICON_SHEET_W*4);
            }
        }
    }
        if (encyc_icon_id >= 0) {
            io.Fonts->GetCustomRect(encyc_icon_id, &encyc_rect);
            unsigned char *atlas_pixels = nullptr;
            int aw = 0, ah = 0;
            io.Fonts->GetTexDataAsRGBA32(&atlas_pixels, &aw, &ah);
            const unsigned char *src = encyclopedia_icon_sheet();
            int w = encyclopedia_icon_sheet_width(), h = encyclopedia_icon_sheet_height();
            if (atlas_pixels && src) {
                for (int y = 0; y < h && encyc_rect.y + y < ah; y++) {
                    unsigned char *dst = atlas_pixels + ((encyc_rect.y + y) * aw + encyc_rect.x) * 4;
                    memcpy(dst, src + (size_t)y * w * 4, (size_t)w * 4);
                }
            }
        }
        g_encyclopedia_icon_id = encyc_icon_id;
        g_encyclopedia_icon_w = encyclopedia_icon_sheet_width();
        g_encyclopedia_icon_h = encyclopedia_icon_sheet_height();
        g_encyclopedia_icon_rect = encyclopedia_icon_rects();
        LOG("[encyclopedia] icon atlas rect %d (%dx%d)\n", encyc_icon_id, g_encyclopedia_icon_w,
            g_encyclopedia_icon_h);

    g_icon_id = icon_id;
    g_icon_w = HUD_ICON_SHEET_W;
    g_icon_h = HUD_ICON_SHEET_H;
    g_hud_rect = hud_icon_rect[0];
    g_hud_cell = hud_id_cell;
    g_hud_rgb = hud_id_rgb[0];
    g_hud_id_max = HUD_ID_MAX;
    g_wheel_icon_id = wheel_id;
    g_wheel_icon_w = WHEEL_ITEM_ATLAS_SIZE;
    g_wheel_icon_h = WHEEL_ITEM_ATLAS_SIZE;
    g_wheel_item_rgba = wheel_item_rgba;
    g_wheel_item_index = wheel_item_index;
    g_wheel_item_color = wheel_item_color;
    g_wheel_item_palette = wheel_item_palette;
    g_wheel_item_id_count = WHEEL_ITEM_ID_COUNT;
    g_wheel_item_palette_count = (int)(sizeof wheel_item_palette / sizeof wheel_item_palette[0]);
    g_prowler_icon_id = prowler_id;
    g_prowler_icon_w = PROWLER_ICON_SHEET_W;
    g_prowler_icon_h = PROWLER_ICON_SHEET_H;
    g_prowler_icon_rgba = prowler_icon_rgba;
    g_prowler_action_color = prowler_action_color;
    g_prowler_action_palette = prowler_action_palette;
    g_prowler_action_name = prowler_action_name;
    g_corner_id = corner_id;
    g_corner_w = HUD_CORNER_SHEET_W;
    g_corner_h = HUD_CORNER_SHEET_H;
    g_corner_rect = hud_corner_rect[0];
    }
    if (font) io.FontDefault = font;
    else if (io.Fonts->Fonts.Size == 0) io.Fonts->AddFontDefaultVector(&cfg);
    ImGuiStyle style;
    ImGui::StyleColorsDark(&style);
    forge_style(style);
    style.FontSizeBase = g_font_size;
    ImGui::GetStyle() = g_base_style = style;
    g_scale = 0;  // (frame_setup scales it again)
}

void overlay_init_early(void) {
#ifndef MHGU_NULL_BACKEND
    std::lock_guard<std::mutex> l(g_frame_lock);
    encyclopedia_init();  // its icon sheet must exist before the first atlas Build
    context_init(nullptr, 0);
    g_enabled = true;
#endif
}

void overlay_init(const char *font_path, float font_size, int menu_key) {
#ifdef MHGU_NULL_BACKEND
    return;
#endif
    std::lock_guard<std::mutex> l(g_frame_lock);
    context_init(font_path, font_size);
    rm_ui_font_bind_overlay();
    bool font = font_path && ImGui::GetIO().FontDefault;
    g_menu_key = menu_key;
    g_enabled = true;
    LOG("[forge] ImGui %s overlay: %s opens the menu (font %s, %.0f px)\n", IMGUI_VERSION,
        SDL_GetScancodeName((SDL_Scancode)menu_key), font ? font_path : "ImGui's", g_font_size);
}

// ------------------------------------------------------------------ notices (any thread -> game thread)
// A few seconds at the top of the screen, menus open or not (runtime/net/ldn.c: the hub server's failures). Drawn on
// the foreground draw list: over every window, taking no input or focus.
static std::mutex g_notice_lock;
static std::string g_notice_title, g_notice_text;
static uint64_t g_notice_ns;  // when it came (SDL_GetTicksNS); 0: none
static const uint64_t NOTICE_NS = 7000000000ull;

void overlay_notice(const char *title, const char *text) {
    std::lock_guard<std::mutex> l(g_notice_lock);
    g_notice_title = title ? title : "";
    g_notice_text = text ? text : "";
    g_notice_ns = std::max<uint64_t>(SDL_GetTicksNS(), 1);
}

static bool notice_due(uint64_t now) {
    std::lock_guard<std::mutex> l(g_notice_lock);
    if (g_notice_ns && now - g_notice_ns >= NOTICE_NS) g_notice_ns = 0;
    return g_notice_ns != 0;
}

static void draw_notice(uint64_t now, float scale) {
    std::string title, text;
    uint64_t at;
    {
        std::lock_guard<std::mutex> l(g_notice_lock);
        if (!g_notice_ns) return;
        title = g_notice_title, text = g_notice_text, at = g_notice_ns;
    }
    float age = (now - at) / 1e9f, alpha = std::clamp(std::min(age / .15f, (NOTICE_NS / 1e9f - age) / .5f), 0.f, 1.f);
    auto color = [alpha](float r, float g, float b, float a) {
        return ImGui::ColorConvertFloat4ToU32(ImVec4(r, g, b, a * alpha));
    };
    ImGuiViewport *vp = ImGui::GetMainViewport();
    ImFont *font = ImGui::GetFont();
    float size = ImGui::GetFontSize() * 1.25f, pad = 10 * scale, bar = 4 * scale, gap = 3 * scale;
    float wrap = std::min(vp->WorkSize.x * .6f, 620 * scale);
    ImVec2 ts = font->CalcTextSizeA(size, FLT_MAX, wrap, title.c_str());
    ImVec2 xs = font->CalcTextSizeA(size, FLT_MAX, wrap, text.c_str());
    float w = std::max(ts.x, xs.x) + bar + 2 * pad, h = ts.y + gap + xs.y + 2 * pad;
    ImVec2 p0(vp->WorkPos.x + (vp->WorkSize.x - w) * .5f, vp->WorkPos.y + 20 * scale), p1(p0.x + w, p0.y + h);
    ImDrawList *dl = ImGui::GetForegroundDrawList();
    dl->AddRectFilled(p0, p1, color(.025f, .04f, .065f, .92f), 6 * scale);
    dl->AddRectFilled(p0, ImVec2(p0.x + bar, p1.y), color(1, .72f, .3f, 1), 6 * scale, ImDrawFlags_RoundCornersLeft);
    ImVec2 at_text(p0.x + bar + pad, p0.y + pad);
    dl->AddText(font, size, at_text, color(1, .8f, .45f, 1), title.c_str(), nullptr, wrap);
    dl->AddText(font, size, ImVec2(at_text.x, at_text.y + ts.y + gap), color(.96f, .97f, 1, 1), text.c_str(), nullptr, wrap);
}

// The line of chat being typed ("/", runtime/hle/chat.c): where the player dragged it (at first above the game's
// chat window), wrapped
static void draw_chat(const char *line, uint64_t now, float scale) {
    ImGuiViewport *vp = ImGui::GetMainViewport();
    ImFont *font = ImGui::GetFont();
    float size = ImGui::GetFontSize() * 1.25f, pad = 8 * scale, bar = 4 * scale;
    std::string text = std::string("Chat: ") + line + ((now / 500000000ull) & 1 ? "_" : " ");
    float wrap = std::min(vp->WorkSize.x * .45f, 560 * scale);  // (a long line wraps; the box grows upwards)
    ImVec2 ts = font->CalcTextSizeA(size, FLT_MAX, wrap, text.c_str());
    float w = std::max(ts.x, 320 * scale) + bar + 2 * pad, h = ts.y + 2 * pad;
    float left, low;
    chat_position(&left, &low);
    float bottom = vp->WorkPos.y + vp->WorkSize.y * low;
    ImVec2 p0(vp->WorkPos.x + vp->WorkSize.x * left, bottom - h), p1(p0.x + w, bottom);
    chat_set_box((p0.x - vp->WorkPos.x) / vp->WorkSize.x, (p0.y - vp->WorkPos.y) / vp->WorkSize.y,
                 (p1.x - vp->WorkPos.x) / vp->WorkSize.x, (p1.y - vp->WorkPos.y) / vp->WorkSize.y);
    ImDrawList *dl = ImGui::GetForegroundDrawList();
    int theme = settings_panel_theme();
    if (theme == THEME_HUNTER) {
        xth_ui::hunter_frame(dl,ImRect(p0,p1),scale,IM_COL32(58,49,39,248),true);
    } else {
        bool gold = theme == THEME_GOLD;
        dl->AddRectFilled(p0, p1, gold ? IM_COL32(34, 25, 19, 240) : IM_COL32(6, 10, 17, 235), 6 * scale);
        dl->AddRectFilled(p0, ImVec2(p0.x + bar, p1.y), gold ? IM_COL32(213, 162, 79, 255) : IM_COL32(111, 216, 255, 255),
                          6 * scale, ImDrawFlags_RoundCornersLeft);
    }
    ImU32 ink = theme == THEME_HUNTER ? IM_COL32(248,236,209,255) : theme == THEME_GOLD ? IM_COL32(242, 216, 170, 255) : IM_COL32(244, 247, 252, 255);
    dl->AddText(font, size, ImVec2(p0.x + bar + pad, p0.y + pad), ink, text.c_str(), nullptr, wrap);
}

// The battery's charge, "87%" ("87% +" while charging); false when there is no battery to tell of (a desktop PC). Asked
// every few seconds: SDL goes through Java on Android.
static bool battery_text(uint64_t now, char *out, size_t size) {
    static uint64_t last;
    static int percent = -1;
    static bool charging;
    if (!last || now - last >= 5000000000ull) {
        last = now;
        int secs;
        SDL_PowerState st = SDL_GetPowerInfo(&secs, &percent);
        charging = st == SDL_POWERSTATE_CHARGING || st == SDL_POWERSTATE_CHARGED;
        if (st == SDL_POWERSTATE_NO_BATTERY || st == SDL_POWERSTATE_ERROR) percent = -1;
    }
    if (percent < 0) return false;
    snprintf(out, size, "%d%%%s", percent, charging ? " +" : "");
    return true;
}


// Voice chat (runtime/voice.c): who is talking now, at the left edge. Names come from the voice name messages; until
// one arrives (or when the other game is older) the player's virtual address is shown.


// The frame rate ([Performance] ShowFPS): frames the game presented, counted over half a second. An ImGui window of
// its own, so it can be dragged while the settings menu (which gets the mouse) is open; ImGui keeps where it was put in
// forge_imgui.ini. With ShowBattery = WithFPS the battery's charge is in it; ByItself: a window of its own.
static void draw_fps(uint64_t now) {
    static uint64_t t0, f0;
    static float fps, ms;
    uint64_t frames = g_present_count;
    if (!t0 || frames < f0) t0 = now, f0 = frames;
    if (now - t0 >= 500000000ull) {
        uint64_t n = frames - f0;
        fps = n * 1e9f / (float)(now - t0);
        ms = n ? (now - t0) / 1e6f / n : 0;
        t0 = now, f0 = frames;
    }
#ifdef __ANDROID__  // (a phone's battery: the Android tab's setting)
    int battery = config_show_battery();
#else
    int battery = BATTERY_OFF;
#endif
    char charge[32];
    bool have_charge = battery != BATTERY_OFF && battery_text(now, charge, sizeof charge);
    ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize |
                             ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav;
    if (config_show_fps()) {
        ImGui::SetNextWindowPos(ImVec2(10, 10), ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowBgAlpha(0.6f);
        if (ImGui::Begin("FPS##counter", nullptr, flags)) {
            if (have_charge && battery == BATTERY_WITH_FPS) ImGui::Text("%.0f FPS  %.1f ms  %s", fps, ms, charge);
            else ImGui::Text("%.0f FPS  %.1f ms", fps, ms);
        }
        ImGui::End();
    }
    if (have_charge && battery == BATTERY_ALONE) {
        ImGui::SetNextWindowPos(ImVec2(10, 50), ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowBgAlpha(0.6f);
        if (ImGui::Begin("Battery##counter", nullptr, flags)) ImGui::Text("%s", charge);
        ImGui::End();
    }
}

// ------------------------------------------------------------------ HDR analysis ([HDR] Analysis)
// Lilium's HDR analysis, roughly: the picture's nits and gamut in the top left, a waveform (brightness by screen
// column, log scale) in the bottom right, from what the GPU measured (nvn/vulkan/hdr.c vk_hdr_analyze). Drawn at UI
// brightness and not measured itself.
static HdrStats g_hdr_stats;
static void draw_hdr_analysis(const HdrStats &st, float scale) {
    ImGuiIO &io = ImGui::GetIO();
    ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize |
                             ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoInputs;
    float top = config_show_fps() ? 50 * scale : 10 * scale;
    ImGui::SetNextWindowPos(ImVec2(10 * scale, top), ImGuiCond_Always);
    ImGui::SetNextWindowBgAlpha(0.6f);
    if (ImGui::Begin("HDR analysis##stats", nullptr, flags)) {
        ImGui::Text("HDR analysis (%s)", st.pq ? "HDR10" : "scRGB");
        ImGui::Text("        %10s %10s", "nits", "CLL");
        ImGui::Text("max     %10.2f %10.2f", st.max_nits, st.max_cll);
        ImGui::Text("avg     %10.2f %10.2f", st.avg_nits, st.avg_cll);
        ImGui::Text("min     %10.4f", st.min_nits);
        ImGui::Text("centre  %10.2f %10.2f", st.center_nits, st.center_cll);
        ImGui::Text("BT.709  %9.3f%%", st.bt709);
        ImGui::Text("DCI-P3  %9.3f%%", st.p3);
        ImGui::Text("BT.2020 %9.3f%%", st.bt2020);
        if (st.outside > 0) ImGui::Text("outside %9.3f%%", st.outside);
        ImGui::Text("peak %.0f  game %.0f  UI %.0f", st.peak, st.game, st.ui);
    }
    ImGui::End();
    // the centre's spot
    ImDrawList *dl = ImGui::GetForegroundDrawList();
    ImVec2 c(io.DisplaySize.x * 0.5f, io.DisplaySize.y * 0.5f);
    float r = 6 * scale;
    dl->AddLine(ImVec2(c.x - r, c.y), ImVec2(c.x + r, c.y), IM_COL32(255, 255, 255, 160), 1.0f);
    dl->AddLine(ImVec2(c.x, c.y - r), ImVec2(c.x, c.y + r), IM_COL32(255, 255, 255, 160), 1.0f);
    // the waveform
    float gw = io.DisplaySize.x * 0.34f, gh = io.DisplaySize.y * 0.30f, label = ImGui::CalcTextSize("10000").x + 8 * scale;
    ImVec2 p1(io.DisplaySize.x - 10 * scale, io.DisplaySize.y - 10 * scale), p0(p1.x - gw, p1.y - gh);
    dl->AddRectFilled(ImVec2(p0.x - label, p0.y - 4 * scale), ImVec2(p1.x + 4 * scale, p1.y + 4 * scale), IM_COL32(0, 0, 0, 170));
    auto y_of = [&](float nits) {
        float v = (log10f(fmaxf(nits, 1e-6f)) - HDR_WF_LO) / (HDR_WF_HI - HDR_WF_LO);
        return p1.y - fminf(fmaxf(v, 0.f), 1.f) * gh;
    };
    static const float marks[] = {0.01f, 0.05f, 0.25f, 1, 2.5f, 10, 25, 100, 400, 1000, 4000, 10000};
    for (float m : marks) {
        float y = y_of(m);
        dl->AddLine(ImVec2(p0.x, y), ImVec2(p1.x, y), IM_COL32(255, 255, 255, 40));
        char t[16];
        snprintf(t, sizeof t, m < 1 ? "%.2f" : m < 10 && m != floorf(m) ? "%.1f" : "%.0f", m);
        dl->AddText(ImVec2(p0.x - label + 2 * scale, y - ImGui::GetFontSize() * 0.5f), IM_COL32(200, 200, 200, 255), t);
    }
    float cw = gw / HDR_WF_W, ch = gh / HDR_WF_H, lmax = logf(1.0f + (float)st.wf_max);
    for (int row = 0; row < HDR_WF_H; row++)
        for (int col = 0; col < HDR_WF_W; col++) {
            uint32_t v = st.wf[row][col];
            if (!v) continue;
            float a = lmax > 0 ? logf(1.0f + (float)v) / lmax : 1.0f;
            int alpha = (int)(60 + 195 * a);
            ImVec2 q0(p0.x + col * cw, p1.y - (row + 1) * ch);
            dl->AddRectFilled(q0, ImVec2(q0.x + cw + 0.5f, q0.y + ch + 0.5f), IM_COL32(255, 255, 255, alpha));
        }
    float yp = y_of(st.peak), yg = y_of(st.game);  // (the peak: red; the game's white: yellow)
    dl->AddLine(ImVec2(p0.x, yp), ImVec2(p1.x, yp), IM_COL32(255, 60, 60, 220), 1.5f);
    dl->AddLine(ImVec2(p0.x, yg), ImVec2(p1.x, yg), IM_COL32(255, 210, 60, 160), 1.0f);
}

// ------------------------------------------------------------------ loading indicator
// A spinner and "Loading" in the bottom right corner, with the mods' count while romfs.c layers them and then the
// shader prewarm's while it runs: on the black
// window until the game's first frame (overlay_loading: device.c's loading screen), then over the game while the
// prewarm still has programs left, and for the game's first second at least (its own first frames are black too).
// Then it fades and stays gone. (Under g_frame_lock: the loading screen's thread and the game's both draw it.)
static const uint64_t LOADING_HOLD_NS = 1000000000ull, LOADING_FADE_NS = 400000000ull;
static uint64_t g_loading_t0, g_loading_fade;  // the game's first overlay frame; when the fade began (0: not yet)
static bool g_loading_over;

static float loading_alpha(uint64_t now) {  // (the game's frames)
    if (!g_config.loading_indicator) g_loading_over = true;  // ([Performance] LoadingIndicator = Off: never)
    if (g_loading_over) return 0;
    if (!g_loading_t0) g_loading_t0 = now;
    if (!g_loading_fade && now - g_loading_t0 >= LOADING_HOLD_NS && !shader_prewarm_progress(nullptr, nullptr))
        g_loading_fade = now;
    if (!g_loading_fade) return 1;
    float a = 1 - (now - g_loading_fade) / (float)LOADING_FADE_NS;
    if (a <= 0) g_loading_over = true;
    return std::max(a, 0.0f);
}

static void draw_paused() {
    ImGuiViewport *vp = ImGui::GetMainViewport();
    ImDrawList *dl = ImGui::GetBackgroundDrawList();
    ImVec2 p0 = vp->Pos, p1(vp->Pos.x + vp->Size.x, vp->Pos.y + vp->Size.y);
    dl->AddRectFilled(p0, p1, IM_COL32(0, 0, 0, 140));
    const char *text = "已暂停 · 点击中央继续";
    ImFont *font = ImGui::GetFont();
    float size = std::max(vp->Size.y * .075f, 24.f);
    ImVec2 ts = font->CalcTextSizeA(size, FLT_MAX, 0, text);
    ImVec2 at(p0.x + (vp->Size.x - ts.x) * .5f, p0.y + (vp->Size.y - ts.y) * .5f);
    float sh = std::max(size * .05f, 1.f);
    dl->AddText(font, size, ImVec2(at.x + sh, at.y + sh), IM_COL32(0, 0, 0, 200), text);
    dl->AddText(font, size, at, IM_COL32(255, 255, 255, 255), text);
}

static void draw_loading(uint64_t now, float scale, float alpha) {
    auto color = [alpha](float r, float g, float b, float a) {
        return ImGui::ColorConvertFloat4ToU32(ImVec4(r, g, b, a * alpha));
    };
    int language = config_language();
    const char *title = settings_text(language, "Loading");
    uint64_t done, total;
    int mods_done, mods_total;
    char line[128] = "", widest[128] = "";
    if (romfs_mods_progress(&mods_done, &mods_total)) {  // (before the game's first frame: a big mod can take a while)
        if (!mods_total) {
            snprintf(line, sizeof line, "%s  %d %s", settings_text(language, "Reading mods"), mods_done,
                     settings_text(language, "files"));
            snprintf(widest, sizeof widest, "%s", line);
        } else {
            const char *what = settings_text(language, "Applying mods");
            snprintf(line, sizeof line, "%s  %d / %d", what, mods_done, mods_total);
            snprintf(widest, sizeof widest, "%s  %d / %d", what, mods_total, mods_total);
        }
    } else if (shader_prewarm_progress(&done, &total) && total) {
        const char *what = settings_text(language, "Compiling shaders");
        snprintf(line, sizeof line, "%s  %llu / %llu", what, (unsigned long long)done, (unsigned long long)total);
        snprintf(widest, sizeof widest, "%s  %llu / %llu", what, (unsigned long long)total, (unsigned long long)total);
    }
    ImGuiViewport *vp = ImGui::GetMainViewport();
    ImFont *font = ImGui::GetFont();
    float size = ImGui::GetFontSize() * 1.25f, small = ImGui::GetFontSize(), pad = 10 * scale, gap = 3 * scale;
    float r = size * 0.55f, margin = 24 * scale;
    ImVec2 ts = font->CalcTextSizeA(size, FLT_MAX, 0, title);
    ImVec2 ls = line[0] ? font->CalcTextSizeA(small, FLT_MAX, 0, widest) : ImVec2(0, 0);  // (no jitter as it counts)
    float w = pad + 2 * r + pad + std::max(ts.x, ls.x) + pad, h = pad + ts.y + (line[0] ? gap + ls.y : 0) + pad;
    ImVec2 p1(vp->WorkPos.x + vp->WorkSize.x - margin, vp->WorkPos.y + vp->WorkSize.y - margin), p0(p1.x - w, p1.y - h);
    ImDrawList *dl = ImGui::GetForegroundDrawList();
    dl->AddRectFilled(p0, p1, color(.025f, .04f, .065f, .85f), 6 * scale);
    ImVec2 c(p0.x + pad + r, (p0.y + p1.y) * 0.5f);  // (a three-quarter ring, once round a second)
    const float pi = 3.14159265f;
    float a0 = (float)(now % 1000000000ull) / 1e9f * 2 * pi;
    dl->PathArcTo(c, r, a0, a0 + pi * 1.5f, 32);
    dl->PathStroke(color(1, .72f, .3f, 1), ImDrawFlags_None, 3 * scale);
    ImVec2 at(c.x + r + pad, p0.y + pad);
    dl->AddText(font, size, at, color(.96f, .97f, 1, 1), title);
    if (line[0]) dl->AddText(font, small, ImVec2(at.x, at.y + ts.y + gap), color(.72f, .76f, .84f, 1), line);
}

// ------------------------------------------------------------------ frames (game thread)
static std::mutex g_snap_lock;  // the copy the render thread draws
static ImDrawData g_snap;
static std::atomic<uint32_t> g_disp_w, g_disp_h;
static bool g_plugins_init;
static uint64_t g_last_ns;

// The display's size and scale, the style scaled to it, the time step (under g_frame_lock)
static float frame_setup(ImGuiIO &io, uint32_t w, uint32_t h, uint64_t now, bool menu=false) {
    io.DisplaySize = ImVec2((float)w, (float)h);
    io.DisplayFramebufferScale = ImVec2(1, 1);
    float scale = std::max(1.0f, h / 720.0f);  // (Forge's sizes are for the console's 720p screen)
    static bool wasHunter = false;
    const bool hunter = menu ? settings_panel_theme() == THEME_HUNTER : wasHunter;
    if (scale != g_scale || hunter != wasHunter) {
        wasHunter = hunter;
        ImGuiStyle &style = ImGui::GetStyle();
        style = g_base_style;
        if (hunter) {
            auto &c = style.Colors;
            const ImVec4 gold(1,.87f,.49f,1), dark(.11f,.09f,.07f,.98f),
                         hover(.48f,.32f,.15f,1), active(.69f,.49f,.13f,1);
            c[ImGuiCol_WindowBg] = c[ImGuiCol_PopupBg] = ImVec4(.25f,.215f,.17f,.97f);
            c[ImGuiCol_Text] = ImVec4(.99f,.94f,.82f,1);
            c[ImGuiCol_TextDisabled] = ImVec4(.72f,.65f,.55f,1);
            c[ImGuiCol_Border] = c[ImGuiCol_Separator] = ImVec4(.82f,.67f,.36f,.88f);
            c[ImGuiCol_TitleBg] = c[ImGuiCol_TitleBgActive] = c[ImGuiCol_MenuBarBg] =
            c[ImGuiCol_Header] = c[ImGuiCol_FrameBg] = c[ImGuiCol_Button] =
            c[ImGuiCol_Tab] = c[ImGuiCol_TableHeaderBg] = c[ImGuiCol_ScrollbarBg] = dark;
            c[ImGuiCol_HeaderHovered] = c[ImGuiCol_ButtonHovered] = c[ImGuiCol_FrameBgHovered] =
            c[ImGuiCol_TabHovered] = hover;
            c[ImGuiCol_ButtonActive] = c[ImGuiCol_HeaderActive] = c[ImGuiCol_FrameBgActive] =
            c[ImGuiCol_TabSelected] = c[ImGuiCol_TextSelectedBg] = active;
            c[ImGuiCol_CheckMark] = c[ImGuiCol_SliderGrab] = c[ImGuiCol_SliderGrabActive] =
            c[ImGuiCol_ScrollbarGrab] = c[ImGuiCol_ScrollbarGrabHovered] =
            c[ImGuiCol_ScrollbarGrabActive] = c[ImGuiCol_NavCursor] = gold;
            c[ImGuiCol_ChildBg] = ImVec4(.22f,.18f,.14f,.84f);
            c[ImGuiCol_BorderShadow] = ImVec4(0,0,0,0);
            c[ImGuiCol_TableRowBg] = ImVec4(.25f,.21f,.16f,1);
            c[ImGuiCol_TableRowBgAlt] = ImVec4(.21f,.17f,.13f,1);
            c[ImGuiCol_TableBorderLight] = c[ImGuiCol_TableBorderStrong] = dark;
            c[ImGuiCol_ResizeGrip] = c[ImGuiCol_TabDimmed] = dark;
            c[ImGuiCol_TabDimmedSelected] = c[ImGuiCol_ResizeGripHovered] = hover;
            c[ImGuiCol_ResizeGripActive] = c[ImGuiCol_SeparatorActive] =
            c[ImGuiCol_SeparatorHovered] = c[ImGuiCol_DragDropTarget] = gold;
            c[ImGuiCol_ModalWindowDimBg] = c[ImGuiCol_NavWindowingDimBg] = ImVec4(.04f,.03f,.02f,.58f);
            style.WindowRounding = style.PopupRounding = style.FrameRounding = 0;
            style.FrameBorderSize = style.PopupBorderSize = 1;
        }
        style.ScaleAllSizes(scale);
        style.FontScaleDpi = scale;
        g_scale = scale;
    }
    io.DeltaTime = g_last_ns ? std::clamp((now - g_last_ns) / 1e9f, 1e-4f, 0.1f) : 1.0f / 30;
    g_last_ns = now;
    return scale;
}

static void snap_clear(void) {
    for (ImDrawList *l : g_snap.CmdLists) IM_DELETE(l);
    g_snap.CmdLists.resize(0);
    g_snap.CmdListsCount = g_snap.TotalIdxCount = g_snap.TotalVtxCount = 0;
    g_snap.Valid = false;
}

#ifdef __ANDROID__
static void forge_finger_scroll() {
    ImGuiContext &g = *ImGui::GetCurrentContext();
    ImGuiWindow *w = ImGui::GetCurrentWindow();
    ImGuiIO &io = g.IO;
    if (io.MouseSource != ImGuiMouseSource_TouchScreen || !ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
        g_forge_drag = {};
        return;
    }
    if (ImGui::IsMouseClicked(ImGuiMouseButton_Left) && g.HoveredWindow == w && io.MousePos.x < w->InnerRect.Max.x)
        g_forge_drag = {true, false, io.MousePos, w->Scroll.y};
    if (!g_forge_drag.pressed) return;
    float dx = io.MousePos.x - g_forge_drag.from.x, dy = io.MousePos.y - g_forge_drag.from.y;
    if (!g_forge_drag.moving && fabsf(dy) > io.DisplaySize.y * .022f && fabsf(dy) > fabsf(dx)) {
        g_forge_drag.moving = true;
        ImGui::ClearActiveID();  // A vertical swipe scrolls instead of clicking the starting option.
    }
    if (g_forge_drag.moving)
        ImGui::SetScrollY(w, std::clamp(g_forge_drag.scroll - dy, 0.0f, w->ScrollMax.y));
}
#endif

// A texture ImGui wants made whose descriptor set could not be had (VK_ERROR_OUT_OF_POOL_MEMORY: the backend's pool
// full). The backend still made its image, gave it a null set and marked it ready, and the next draw naming it
// asserts ("ImDrawCmd is referring to ImTextureData that wasn't uploaded"). Undo it and ask again next frame, by
// when textures ImGui let go of (an outgrown font atlas: freed after ImageCount frames) have freed their sets.
// VkOverlayTex: the backend's ImGui_ImplVulkan_Texture (imgui_impl_vulkan.cpp, internal to it), field for field.
#ifndef MHGU_NULL_BACKEND
struct VkOverlayTex { VkDeviceMemory memory; VkImage image; VkImageView view; VkDescriptorSet set; };
static VkDevice g_dev;
static bool tex_create_failed(ImTextureData *tex) {
    VkOverlayTex *bt = (VkOverlayTex *)tex->BackendUserData;
    if (!bt || bt->set != VK_NULL_HANDLE) return false;
    static int logged;
    if (logged++ < 8) LOG("[forge] ImGui texture %dx%d: no descriptor set free, again next frame\n", tex->Width, tex->Height);
    vkDestroyImageView(g_dev, bt->view, nullptr);
    vkDestroyImage(g_dev, bt->image, nullptr);
    vkFreeMemory(g_dev, bt->memory, nullptr);
    IM_FREE(bt);
    tex->BackendUserData = nullptr;
    tex->SetStatus(ImTextureStatus_WantCreate);
    return true;
}
#else
static bool tex_create_failed(ImTextureData *) { return false; }
#endif

static std::vector<ImDrawList *> active_draw_lists(ImGuiContext &g) {
    std::vector<ImDrawList *> lists;
    for (ImGuiWindow *window : g.Windows)
        if (window->LastFrameActive == g.FrameCount) lists.push_back(window->DrawList);
    for (ImGuiViewportP *viewport : g.Viewports)
        for (int i = 0; i < 2; i++)
            if (viewport->BgFgDrawLists[i] && viewport->BgFgDrawListsLastTimeActive[i] == (float)g.Time)
                lists.push_back(viewport->BgFgDrawLists[i]);
    return lists;
}

// Forge's world overlays use the game's viewport, which keeps its boot render dimensions when host upscaling or
// live graphics changes resize the picture. Give FreeRender that same canvas, then map only its new geometry to
// the presented picture. The host's settings and the plugins' settings windows stay in window pixels.
static void forge_free_render(void *cpu, uint32_t width, uint32_t height) {
    ImGuiContext &g = *ImGui::GetCurrentContext();
    ImGuiIO &io = g.IO;
    auto map = forge_canvas::compute((float)width, (float)height, g_render_aspect,
                                     (float)g_render_size[0], (float)g_render_size[1]);
    struct Mark { ImDrawList *list; forge_canvas::Checkpoint before; };
    std::vector<Mark> marks;
    for (ImDrawList *list : active_draw_lists(g)) marks.push_back({list, forge_canvas::checkpoint(list)});

    ImGuiViewportP *viewport = g.Viewports[0];
    ImVec2 old_size = viewport->Size, old_work_size = viewport->WorkSize, old_work_pos = viewport->WorkPos;
    ImVec2 old_display = io.DisplaySize, old_mouse = io.MousePos, old_delta = io.MouseDelta;
    ImVec2 old_clicks[IM_ARRAYSIZE(io.MouseClickedPos)];
    for (int i = 0; i < IM_ARRAYSIZE(old_clicks); i++) {
        old_clicks[i] = io.MouseClickedPos[i];
        io.MouseClickedPos[i] = ImVec2((old_clicks[i].x - map.ox) / map.sx, (old_clicks[i].y - map.oy) / map.sy);
    }
    io.DisplaySize = viewport->Size = viewport->WorkSize = ImVec2((float)g_render_size[0], (float)g_render_size[1]);
    viewport->WorkPos = viewport->Pos;
    io.MousePos = ImVec2((old_mouse.x - map.ox) / map.sx, (old_mouse.y - map.oy) / map.sy);
    io.MouseDelta = ImVec2(old_delta.x / map.sx, old_delta.y / map.sy);
    bool clipped[2] = {};
    for (int i = 0; i < 2; i++)
        if (viewport->BgFgDrawLists[i] && viewport->BgFgDrawListsLastTimeActive[i] == (float)g.Time) {
            viewport->BgFgDrawLists[i]->PushClipRect(viewport->Pos,
                ImVec2(viewport->Pos.x + viewport->Size.x, viewport->Pos.y + viewport->Size.y), false);
            clipped[i] = true;
        }
    float old_dpi = g.Style.FontScaleDpi;
    g.Style.FontScaleDpi /= map.sy;
    ImGui::PushFont(g.Font, g.FontSizeBase);
    forge_imgui_run(cpu, FORGE_IMGUI_FREE_RENDER);  // flush the plugin's direct guest vertex edits before mapping
    g.Style.FontScaleDpi = old_dpi;
    ImGui::PopFont();

    viewport->Size = old_size; viewport->WorkSize = old_work_size; viewport->WorkPos = old_work_pos;
    io.DisplaySize = old_display; io.MousePos = old_mouse; io.MouseDelta = old_delta;
    for (int i = 0; i < IM_ARRAYSIZE(old_clicks); i++) io.MouseClickedPos[i] = old_clicks[i];
    for (int i = 0; i < 2; i++)
        if (viewport->BgFgDrawLists[i] && viewport->BgFgDrawListsLastTimeActive[i] == (float)g.Time) {
            ImDrawList *list = viewport->BgFgDrawLists[i];
            list->PopClipRect();
            if (!clipped[i]) list->PushClipRect(viewport->Pos,
                ImVec2(viewport->Pos.x + old_size.x, viewport->Pos.y + old_size.y), false);
        }
    for (ImDrawList *list : active_draw_lists(g)) {
        auto before = forge_canvas::Checkpoint{};
        for (const Mark &mark : marks) if (mark.list == list) { before = mark.before; break; }
        forge_canvas::transform(list, before, map);
    }
}

void overlay_frame(void *cpu) {
    static bool encyclopedia_was_open;
    bool encyclopedia_open = encyclopedia_visible();
    if (encyclopedia_open != encyclopedia_was_open) {
        encyclopedia_was_open = encyclopedia_open;
        set_open(g_forge_open);
        LOG("[encyclopedia] overlay ownership %s\n", encyclopedia_open ? "acquired" : "returned to settings");
    }
    bool paused = pause_held();
    // (once a frame on the game's update thread: with [Application] PauseInBackground the game stops here while the app
    // is in the background, its clock held: runtime/hle/vi.c)
    vi_pause_game();
    if (!g_ready) return;
    std::lock_guard<std::mutex> frame(g_frame_lock);
    if (!g_plugins_init && forge_plugins_graphics_ready()) {
        g_plugins_init = true;
        forge_imgui_init(cpu);
    }
    if (!g_settings_open && !encyclopedia_visible()) { bool closed = false; settings_panel(&closed); }
    bool open = g_open || runtime_mods_ui_input_any(), free_render =
        (g_plugins_init && forge_plugins_have(FORGE_IMGUI_FREE_RENDER)) ||
        runtime_mods_ui_panel_count() || gu_styles_have_hud();
    uint64_t now = SDL_GetTicksNS();
    bool notice = notice_due(now);
    char line[256];
    bool chat = chat_composing(line, sizeof line);
    ImGuiIO &io = ImGui::GetIO();
    bool touch = touch_drawn();  // (hidden, the settings button still shows)
    bool stats = perfstats_visible();  // ([Performance] ShowStats: runtime/perfstats.cpp)
#ifdef __ANDROID__
    bool fps = config_show_fps() || config_show_battery() == BATTERY_ALONE;
#else
    bool fps = config_show_fps();
#endif
    float loading = loading_alpha(now);
    bool voice = false;
    if (!open && !free_render && !notice && !chat && !touch && !stats && !fps && !loading && !voice && !paused) {  // (nothing to draw)
        std::lock_guard<std::mutex> l(g_snap_lock);
        if (g_snap.Valid) snap_clear();
        apply_input(io);  // (keep the queue short)
        g_last_ns = 0;
        return;
    }
    uint32_t w = g_disp_w, h = g_disp_h;
    if (!w || !h) return;
    float scale = frame_setup(io, w, h, now, open || free_render || encyclopedia_visible());
    apply_input(io);

    ImGui_ImplVulkan_NewFrame();
    // Cancel in the Forge window closes it when there is nothing else in it to cancel (an item being edited, a popup,
    // a child window): as of before this frame's NewFrame, which acts on Cancel
    ImGuiContext &g = *ImGui::GetCurrentContext();
    ImGuiWindow *nav = g.NavWindow;
    bool forge_idle = g_forge_open && g.ActiveId == 0 && g.OpenPopupStack.Size == 0 && nav &&
                      !strcmp(nav->RootWindow->Name, "forge") &&
                      (nav == nav->RootWindow || nav->ChildId == nav->RootWindow->GetID("##forge_contents"));
    bool under = g_forge_over || encyclopedia_visible();  // (the settings wait under Forge's menu: neither drawn nor given input)
    if (!under) settings_panel_before_frame(g_settings_open);
    ImGui::NewFrame();
    draw_runtime_mods748(cpu);
#ifdef __ANDROID__
    if (!g_forge_open) g_forge_drag = {};
#endif
    if (!under) {
        bool settings = g_settings_open;
        settings_panel(&settings);
        if (settings_panel_confirming()) settings = true;
        if (settings != g_settings_open) { g_settings_open = settings; set_open(g_forge_open); }
        if (settings_panel_take_forge() && g_settings_open) {
            g_forge_over = true;
            set_open(true);
            ImGui::SetNextWindowFocus();  // (the controller moves in it, even if it was open beside the settings)
        }
    }
    if (g_forge_open) {
        bool keep = true;
        if (ImGui::IsKeyPressed(ImGuiKey_AppBack, false) ||
            (forge_idle && (ImGui::IsKeyPressed(ImGuiKey_GamepadFaceRight, false) ||
                            ImGui::IsKeyPressed(ImGuiKey_Escape, false)))) keep = false;
        const float forge_scale = config_live_forge_scale() / 100.0f;
        ImGuiWindowFlags forge_flags = 0;
#ifdef __ANDROID__
        // Scope phone sizing to the menu; plugins' free-render HUD keeps Forge's original scale.
        ImGui::PushFont(nullptr, std::max(22.0f, g_base_style.FontSizeBase) * forge_scale);
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(12 * scale, 13 * scale));
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(12 * scale, 13 * scale));
        ImGui::PushStyleVar(ImGuiStyleVar_ItemInnerSpacing, ImVec2(8 * scale, 6 * scale));
        ImGui::PushStyleVar(ImGuiStyleVar_ScrollbarSize, 32 * scale);
        ImGui::PushStyleVar(ImGuiStyleVar_GrabMinSize, 32 * scale);
        const ImGuiViewport *vp = ImGui::GetMainViewport();
        float margin = std::min(vp->WorkSize.x, vp->WorkSize.y) * .03f;
        ImVec2 size(std::min(vp->WorkSize.x - 2 * margin, 1280 * scale * forge_scale), vp->WorkSize.y - 2 * margin);
        ImGui::SetNextWindowPos(ImVec2(vp->WorkPos.x + (vp->WorkSize.x - size.x) * .5f, vp->WorkPos.y + margin), ImGuiCond_Always);
        ImGui::SetNextWindowSize(size, ImGuiCond_Always);
        ImGui::SetNextWindowCollapsed(false, ImGuiCond_Always);
        forge_flags = ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoCollapse |
                      ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse;
#else
        ImGui::SetNextWindowPos(ImVec2(40 * scale, 40 * scale), ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowSize(ImVec2(420 * scale, 360 * scale), ImGuiCond_FirstUseEver);
#endif
        if (ImGui::Begin("forge", &keep, forge_flags)) {
#ifdef __ANDROID__
            if (settings_panel_theme() == THEME_HUNTER) xth_ui::border(ImGui::GetCurrentWindow());
            // Keep a finger-sized exit visible even when a plugin's settings scroll.
            if (ImGui::Button(settings_text(config_language(), "Close Forge"), ImVec2(-FLT_MIN, 48 * scale))) keep = false;
            ImGui::BeginChild("##forge_contents");
#endif
            if (ImGui::CollapsingHeader("About Forge")) {
                ImGui::Text("Version: %s", "2.0.0");
                ImGui::SeparatorText("Developers");
                ImGui::BulletText("Fexty");
                ImGui::BulletText("jeffi2287");

                ImGui::SeparatorText("Libraries Used");
                ImGui::BulletText("devkitARM/libnx (32-bit)");
                ImGui::BulletText("NNSDK");
                ImGui::BulletText("switch-tools");
                ImGui::BulletText("iniparser");
                ImGui::BulletText("Dear ImGui");
            }
            if (ImGui::CollapsingHeader("Loaded Plugins")) {
                const char *names[16];
                int n = forge_plugin_titles(names, 16);
                for (int i = 0; i < n; i++) ImGui::BulletText("%s", names[i]);
            }
            if (ImGui::CollapsingHeader("Plugin UI") && g_plugins_init) forge_imgui_run(cpu, FORGE_IMGUI_RENDER);
#ifdef __ANDROID__
            forge_finger_scroll();
            ImGui::EndChild();
#endif
        }
        ImGui::End();
#ifdef __ANDROID__
        ImGui::PopStyleVar(5);
        ImGui::PopFont();
#endif
        if (!keep) set_open(false);
    }
#ifdef __ANDROID__
    // The current frame's IME request belongs to the active, editable widget.
    // Do not let settings, a read-only field or a vertical scroll acquire the IME.
    const bool editForge564=g_forge_open && (!g_settings_open || g_forge_over) && !encyclopedia_visible() &&
        g.ActiveId && g.ActiveIdIsAlive==g.ActiveId && g.InputTextState.ID==g.ActiveId &&
        !(g.InputTextState.Flags & ImGuiInputTextFlags_ReadOnly) && g.PlatformImeData.WantTextInput;
    textinput_forge_keyboard(editForge564);
    if(editForge564 && ImGui::IsMouseClicked(ImGuiMouseButton_Left))textinput_menu_reopen();
#endif
    if (free_render) forge_free_render(cpu, w, h);
    if (notice) draw_notice(now, scale);
    if (chat) draw_chat(line, now, scale);
    if (fps) draw_fps(now);

    if (stats) perfstats_draw((float)w, (float)h);  // (under the touch controls, on the same background list)
    if (touch) touch_draw((float)w, (float)h);  // (the touch controls: runtime/touch.cpp)
    encyclopedia_draw((float)w, (float)h);
    if (paused) draw_paused();
    if (loading) draw_loading(now, scale, loading);
    ImGui::Render();

    ImDrawData *dd = ImGui::GetDrawData();
    bool tex_failed = false;
    if (dd->Textures)  // (texture uploads: on this thread, between the render thread's submissions)
        for (ImTextureData *tex : *dd->Textures)
            if (tex->Status != ImTextureStatus_OK) {
                bool create = tex->Status == ImTextureStatus_WantCreate;
                vk_lock();
                ImGui_ImplVulkan_UpdateTexture(tex);
                if (create && tex->TexID == ImTextureID_Invalid) tex_failed |= tex_create_failed(tex);
                vk_unlock();
            }
    std::lock_guard<std::mutex> l(g_snap_lock);
    snap_clear();
    if (tex_failed) return;  // (nothing drawn this frame: a draw naming a texture with no descriptor set is an assert)
    for (ImDrawList *list : dd->CmdLists) g_snap.CmdLists.push_back(list->CloneOutput());
    g_snap.CmdListsCount = dd->CmdListsCount;
    g_snap.TotalIdxCount = dd->TotalIdxCount;
    g_snap.TotalVtxCount = dd->TotalVtxCount;
    g_snap.DisplayPos = dd->DisplayPos;
    g_snap.DisplaySize = dd->DisplaySize;
    g_snap.FramebufferScale = dd->FramebufferScale;
    g_snap.Textures = nullptr;  // (done above)
    g_snap.Valid = true;
}

// ------------------------------------------------------------------ drawing (render thread)
uint64_t overlay_register_texture(const void *texture, const void *view, size_t view_size) {
    std::lock_guard<std::mutex> l(g_texture_lock);
    uint64_t id = g_forge_textures.add(texture, view, view_size);
    if (!id) LOG("[forge] could not register texture\n");
    return id;
}

void overlay_unregister_texture(uint64_t id) {
    std::lock_guard<std::mutex> l(g_texture_lock);
    g_forge_textures.remove(id);
}

void overlay_forget_texture(const void *texture) {
    std::lock_guard<std::mutex> l(g_texture_lock);
    g_forge_textures.forget(texture);
}

#ifndef MHGU_NULL_BACKEND
extern "C" uint64_t renderer_forge_texture_view(const void *texture, const void *view, uint64_t *identity);
extern "C" uint64_t vk_pending_seq(void);
extern "C" uint64_t vk_completed_seq(void);
#endif

void overlay_prepare_textures(void) {
#ifndef MHGU_NULL_BACKEND
    if (!g_ready) return;
    std::lock_guard<std::mutex> l(g_texture_lock);
    g_forge_textures.prepare(vk_pending_seq(), vk_completed_seq(), [](const void *texture, const void *view) {
            ForgeTextureImage image;
            image.view = renderer_forge_texture_view(texture, view, &image.identity);
            return image;
        },
        [](uint64_t image) {
            return (uint64_t)(uintptr_t)ImGui_ImplVulkan_AddTexture((VkImageView)(uintptr_t)image, VK_IMAGE_LAYOUT_GENERAL);
        }, [](uint64_t descriptor) { ImGui_ImplVulkan_RemoveTexture((VkDescriptorSet)(uintptr_t)descriptor); });
#endif
}

static VkRenderPass g_pass;

static void vk_check(VkResult r) {
    if (r < 0) LOG("[forge] ImGui Vulkan error %d\n", (int)r);
}

#ifndef MHGU_NULL_BACKEND
// ImGui's Vulkan renderer for the window's render pass (under the Vulkan lock); false: no overlay
static bool backend_ready(const OverlayTarget *t) {
    if (!g_enabled) return false;
    g_disp_w = t->width, g_disp_h = t->height;
    if (g_pass && t->pass != g_pass) {
        // The window's format changed (HDR turned on or off: its render pass draws into the RGBA16F composition image
        // instead). Only the pipeline is made again: shutting the backend down freed the textures' descriptor sets
        // that the frame already built on the game's thread still named, and the game crashed drawing it.
        ImGui_ImplVulkan_PipelineInfo pi = {};
        pi.RenderPass = t->pass;
        pi.Subpass = 0;
        pi.MSAASamples = VK_SAMPLE_COUNT_1_BIT;
        ImGui_ImplVulkan_CreateMainPipeline(&pi);
        g_pass = t->pass;
    }
    if (t->pass != g_pass) {  // (the window's render pass: the backend made once)
        ImGui_ImplVulkan_InitInfo info = {};
        info.ApiVersion = VK_API_VERSION_1_2;
        info.Instance = t->inst;
        info.PhysicalDevice = t->phys;
        info.Device = t->dev;
        info.QueueFamily = t->qfam;
        info.Queue = t->queue;
        info.PipelineCache = t->cache;
        // One set per ImGui texture: the font atlases (a new texture each time one grows or is repacked, the old one freed
        // ImageCount frames later; damage numbers at many sizes do that over and over) and the plugins' own. 16 ran out.
        info.DescriptorPoolSize = 1024;
        info.MinImageCount = 2;
        info.ImageCount = 8;  // (vertex buffers in turn: more than the frames ever in flight)
        info.PipelineInfoMain.RenderPass = t->pass;
        info.PipelineInfoMain.Subpass = 0;
        info.PipelineInfoMain.MSAASamples = VK_SAMPLE_COUNT_1_BIT;
        info.CheckVkResultFn = vk_check;
        if (!ImGui_ImplVulkan_Init(&info)) {
            LOG("[forge] ImGui's Vulkan renderer did not start: no overlay\n");
            g_enabled = false;
            return false;
        }
        g_pass = t->pass;
        g_dev = t->dev;
        g_ready = true;
    }
    return true;
}
#endif

#ifndef MHGU_NULL_BACKEND
// A frame of its own with only the loading indicator, drawn at once (holding the Vulkan lock and g_frame_lock)
static void loading_frame(VkCommandBuffer cb, const OverlayTarget *t) {
    uint64_t now = SDL_GetTicksNS();
    float scale = frame_setup(ImGui::GetIO(), t->width, t->height, now);
    ImGui_ImplVulkan_NewFrame();
    ImGui::NewFrame();
    draw_loading(now, scale, 1);
    ImGui::Render();
    ImDrawData *dd = ImGui::GetDrawData();
    if (dd->Textures)  // (the font atlas, the first time: the Vulkan lock is held already)
        for (ImTextureData *tex : *dd->Textures)
            if (tex->Status != ImTextureStatus_OK) {
                bool create = tex->Status == ImTextureStatus_WantCreate;
                ImGui_ImplVulkan_UpdateTexture(tex);
                if (create && tex->TexID == ImTextureID_Invalid && tex_create_failed(tex)) return;
            }
    ImGui_ImplVulkan_RenderDrawData(dd, cb);
}
#endif

// (render thread) The game's overlay frame; before the game's thread has made one (its first frame or two), the
// loading indicator as the loading screen draws it, so it doesn't blink out.
void overlay_draw(VkCommandBuffer cb, const OverlayTarget *t) {
#ifndef MHGU_NULL_BACKEND
    if (!backend_ready(t)) return;
    {
        std::unique_lock<std::mutex> frame(g_frame_lock, std::try_to_lock);  // (see overlay_loading)
        if (frame.owns_lock() && g_config.loading_indicator && !g_loading_t0 && !g_loading_over && g_present_count < 60) {
            loading_frame(cb, t);
            return;
        }
    }
    std::lock_guard<std::mutex> l(g_snap_lock);
    if (g_snap.Valid && g_snap.CmdListsCount) {
        std::lock_guard<std::mutex> textures(g_texture_lock);
        std::vector<ForgeTextureCommand> saved;
        for (ImDrawList *list : g_snap.CmdLists)
            for (ImDrawCmd &command : list->CmdBuffer) {
                ForgeTextureCommand patch;
                if (ForgeTextureCommand::apply(g_forge_textures, command, patch)) saved.push_back(patch);
            }
        ImGui_ImplVulkan_RenderDrawData(&g_snap, cb);
        for (const ForgeTextureCommand &s : saved) s.restore();
    }
#endif
}

// (the loading screen's thread, holding the Vulkan lock) If the game's thread is building its overlay frame, nothing:
// its frames have begun, the game's first is near. (Only tried, never waited for: the game's thread takes the Vulkan
// lock inside its frame, for texture uploads.)
void overlay_loading(VkCommandBuffer cb, const OverlayTarget *t) {
#ifndef MHGU_NULL_BACKEND
    if (!backend_ready(t)) return;
    std::unique_lock<std::mutex> frame(g_frame_lock, std::try_to_lock);
    if (frame.owns_lock()) loading_frame(cb, t);
#else
    (void)cb, (void)t;
#endif
}

bool overlay_busy(void) {
#ifndef MHGU_NULL_BACKEND
    if (!g_enabled) return false;
    // (overlay_draw's loading indicator: only while the setting is on and the loading screen's has not ended)
    if (g_config.loading_indicator && !g_loading_t0 && !g_loading_over && g_present_count < 60) return true;
    std::lock_guard<std::mutex> l(g_snap_lock);
    return g_snap.Valid && g_snap.CmdListsCount && g_snap.TotalVtxCount;
#else
    return false;
#endif
}

