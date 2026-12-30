#include "pause.h"
#include "nvn/vulkan/bottom_hud.h"
// Host controls -> the Switch controller the game reads (runtime/hle/input.c).
//
// Keyboard and mouse: the keys and mouse buttons of the settings' [Keybinds] (runtime/config.c; by default WASD left
//   stick, Left Shift held: half tilt, walking; left click = X, right click = A, Space = B, R / middle click = Y, Q = L,
//   E = R, Tab = ZL, T = ZR, Enter = Plus, Backspace = Minus, arrow keys = d-pad, Ctrl = left stick click, Alt = right
//   stick click), mouse movement the camera (in a hunt its angles directly, elsewhere the right stick; click in the
//   window to capture the mouse, Esc releases it), wheel up / down = item bar left / right (ItemLeft / ItemRight: in a
//   hunt, one item per press or notch without holding L, runtime/hle/itembar.c). While the
//   game shows a text entry (names, chat) the keyboard types instead
//   (runtime/textinput.c). / ([Controls] ChatKey) opens a line of chat, Enter sends it, also in a quest (runtime/hle/chat.c).
//   F11 switches windowed <-> full screen, F12 saves a screenshot, Shift+F12 the next 8
//   frames (exact rendered pixels, run\shots\), F10 dumps every render pass of the next 2 frames (debug, slow), F9 toggles how colour clears are done (debug).
// Gamepad (SDL): face buttons by position as on a Switch controller (the bottom one is B), or by their labels
//   (settings FaceButtons, runtime/config.c; MHGU_PAD_POSITIONAL=0|1 overrides).
//   Every controller is open and the one a button was last pressed on is read (a Steam Deck with a controller plugged
//   in has two). SDL calls other devices a gamepad too (a Steam Controller's puck, an analog keyboard's mouse
//   interface): MHGU_PAD=<part of the name> keeps only yours, and the log lists every one it finds.
// Scripted input (tests): MHGU_INPUT="frame:BUTTON:frames,..." holds BUTTON from that presented frame for that many
//   frames. BUTTON: A B X Y L R ZL ZR PLUS MINUS LEFT UP RIGHT DOWN LSTICK RSTICK, or STICK_UP/DOWN/LEFT/RIGHT and
//   RSTICK_UP/DOWN/LEFT/RIGHT (full tilt).
#include <math.h>
#include <signal.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include <SDL3/SDL.h>

#include "actions.h"
#include "config.h"
#include "actions.h"
#include "menu_confirm.h"
#include "forge.h"
#include "haptics.h"
#include "hle/chat.h"
#include "hle/input.h"
#include "hle/input_view.h"
#include "hle/itembar.h"
#include "hle/hudbar.h"
#include "hle/menuptr.h"
#include "hle/mousecam.h"
#include "keymap.h"
#include "mods.h"
#include "overlay.h"
#include "padmap.h"
#include "settings_panel.h"
#include "rt.h"
#include "textinput.h"
#include "touch.h"
#include "touch_track.h"
#include "touch_buttons.h"

#define B(x) (1ull << (x))

// [PadBind] three-slot controller remap: a bound source key adds its action's Switch button bit. Source index
// follows config.h PAD_* (0 A .. 16 RT); the bit each action drives is the Switch Npad position (hle/input.h BTN_*).
static const int pad_action_btn[PAD_ACTIONS] = {
    BTN_A, BTN_B, BTN_X, BTN_Y, BTN_MINUS, -1, BTN_PLUS, BTN_LSTICK, BTN_RSTICK, BTN_L, BTN_R,
    BTN_UP, BTN_DOWN, BTN_LEFT, BTN_RIGHT, BTN_ZL, BTN_ZR};

// face positions in SDL order (SOUTH, EAST, WEST, NORTH); the native label bit each drives, per face mode.
// Shared by the native face loop, the PadBind source lookup and the record-side translation so all three agree.
static const SDL_GamepadButton face_pos[4] = {SDL_GAMEPAD_BUTTON_SOUTH, SDL_GAMEPAD_BUTTON_EAST,
                                              SDL_GAMEPAD_BUTTON_WEST, SDL_GAMEPAD_BUTTON_NORTH};
static const int switch_at[4] = {BTN_B, BTN_A, BTN_Y, BTN_X};
static const int xbox_at[4] = {BTN_A, BTN_B, BTN_X, BTN_Y};
static int face_btn_at(SDL_Gamepad *g, int i) {
    // Position mode: map by physical position on the Switch layout (south=B/cancel, east=A/confirm). On an Xbox pad
    // that means the east button (printed B) confirms and the south button (printed A) cancels; the mirror is applied
    // here regardless of the letter on the button.
    if (config_live_face_buttons() == FACE_POSITION) return switch_at[i];
    // Label mode: the letter/symbol printed on the button maps to the matching BTN.
    if (g && !padmap_custom(SDL_GetGamepadID(g))) {
        switch (SDL_GetGamepadButtonLabel(g, face_pos[i])) {
        case SDL_GAMEPAD_BUTTON_LABEL_A: return BTN_A;
        case SDL_GAMEPAD_BUTTON_LABEL_B: return BTN_B;
        case SDL_GAMEPAD_BUTTON_LABEL_X: return BTN_X;
        case SDL_GAMEPAD_BUTTON_LABEL_Y: return BTN_Y;
        default: break;
        }
    }
    // Fallback: standard Xbox/DualShock position order (SOUTH=A, EAST=B, WEST=X, NORTH=Y).
    return xbox_at[i];
}
static bool pad_src_pressed(SDL_Gamepad *g, int src) {
    switch (src) {
    case PAD_A: case PAD_B: case PAD_X: case PAD_Y: {
        // Source side matches the record side: the slot stores the label action (PAD_A..PAD_Y). Map each physical
        // face position to its BTN through the same face_btn_at the native loop uses, so Position/Label mode agrees.
        int want = pad_action_btn[src];
        for (int i = 0; i < 4; i++) {
            if (face_btn_at(g, i) == want) return SDL_GetGamepadButton(g, face_pos[i]);
        }
        return false;
    }
    case PAD_BACK: return SDL_GetGamepadButton(g, SDL_GAMEPAD_BUTTON_BACK);
    case PAD_GUIDE: return SDL_GetGamepadButton(g, SDL_GAMEPAD_BUTTON_GUIDE);
    case PAD_START: return SDL_GetGamepadButton(g, SDL_GAMEPAD_BUTTON_START);
    case PAD_L3: return SDL_GetGamepadButton(g, SDL_GAMEPAD_BUTTON_LEFT_STICK);
    case PAD_R3: return SDL_GetGamepadButton(g, SDL_GAMEPAD_BUTTON_RIGHT_STICK);
    case PAD_L1: return SDL_GetGamepadButton(g, SDL_GAMEPAD_BUTTON_LEFT_SHOULDER);
    case PAD_R1: return SDL_GetGamepadButton(g, SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER);
    case PAD_UP: return SDL_GetGamepadButton(g, SDL_GAMEPAD_BUTTON_DPAD_UP);
    case PAD_DOWN: return SDL_GetGamepadButton(g, SDL_GAMEPAD_BUTTON_DPAD_DOWN);
    case PAD_LEFT: return SDL_GetGamepadButton(g, SDL_GAMEPAD_BUTTON_DPAD_LEFT);
    case PAD_RIGHT: return SDL_GetGamepadButton(g, SDL_GAMEPAD_BUTTON_DPAD_RIGHT);
    case PAD_LT: return SDL_GetGamepadAxis(g, SDL_GAMEPAD_AXIS_LEFT_TRIGGER) > 8000;
    case PAD_RT: return SDL_GetGamepadAxis(g, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER) > 8000;
    }
    return false;
}

static bool keys[SDL_SCANCODE_COUNT];
// What is held on the keyboard and the mouse as the window got it, also while Forge's menu or the settings menu has the input
// (keys[] and mouse_held are the game's: they stop then): the settings menu's drawing lights these
static bool ui_keys[SDL_SCANCODE_COUNT];
static uint32_t ui_mouse;
static uint64_t ui_wheel_until[2];
static SDL_Gamepad *pad;  // the controller read: of those open, the one a button was last pressed on

// [PadBind] record side: a physical SDL face button -> the label index stored in the slot (PAD_A..PAD_Y).
// Recorded by the button's printed label (fallback: SDL/Xbox order); the runtime source lookup still follows
// the chosen Position/Label face mode, so recording never flips A<->B or X<->Y. Non-face buttons keep SDL order.
int host_padbtn_record_idx(SDL_GamepadButton sdl) {
    if (sdl >= SDL_GAMEPAD_BUTTON_SOUTH && sdl <= SDL_GAMEPAD_BUTTON_NORTH) {
        int btn = face_btn_at(pad, sdl - SDL_GAMEPAD_BUTTON_SOUTH);
        if (btn == BTN_A) return PAD_A;
        if (btn == BTN_B) return PAD_B;
        if (btn == BTN_X) return PAD_X;
        if (btn == BTN_Y) return PAD_Y;
    }
    return (int)sdl;
}
#define MAX_PADS 8
static struct { SDL_Gamepad *pad; uint64_t opened_ns; bool real; } pads[MAX_PADS];  // (real: hides the touch controls)
static int npads;
// [Keybinds] (config.h BIND_*): the Switch button each presses (-1: the left stick's directions, walking; -2: the item
// bar, turned directly)
static const int bind_buttons[BINDS] = {
    [BIND_MOVE_UP] = -1, [BIND_MOVE_DOWN] = -1, [BIND_MOVE_LEFT] = -1, [BIND_MOVE_RIGHT] = -1, [BIND_WALK] = -1,
    [BIND_A] = BTN_A, [BIND_B] = BTN_B, [BIND_X] = BTN_X, [BIND_Y] = BTN_Y, [BIND_L] = BTN_L, [BIND_R] = BTN_R,
    [BIND_ZL] = BTN_ZL, [BIND_ZR] = BTN_ZR, [BIND_PLUS] = BTN_PLUS, [BIND_MINUS] = BTN_MINUS, [BIND_DPAD_UP] = BTN_UP,
    [BIND_DPAD_DOWN] = BTN_DOWN, [BIND_DPAD_LEFT] = BTN_LEFT, [BIND_DPAD_RIGHT] = BTN_RIGHT, [BIND_LSTICK] = BTN_LSTICK,
    [BIND_RSTICK] = BTN_RSTICK, [BIND_ITEM_LEFT] = -2, [BIND_ITEM_RIGHT] = -2,
};
static uint32_t mouse_held;  // the mouse buttons held (bit: SDL_BUTTON_*), while captured
// A wheel notch on a keybind other than the item bar's is a short press of it (WHEEL_PRESS_NS: long enough for the
// game to see at 30 updates a second; notches closer together than that are one press)
#define WHEEL_PRESS_NS 70000000ull
static uint64_t wheel_until[2];  // up, down: pressed until then
// A wheel bound to a game action (runtime/actions.h) is one press per notch, a gap between them, so that turning it n
// notches moves a menu n rows: notches wait in a queue and are pressed in turn (act_wheel_step, every update)
#define ACT_WHEEL_MAX 8
static int act_wheel_q[2];
static uint64_t act_wheel_until[2], act_wheel_next[2];
static bool bind_held(int bind, bool wheel) {
    uint64_t now = wheel ? plat_now_ns() : 0;
    for (int k = 0; k < BIND_KEYS; k++) {
        int code = config_live_bind(bind, k);
        if (code > 0 && code < SDL_SCANCODE_COUNT && keys[code]) return true;
        if (code > KEY_MOUSE && code <= KEY_MOUSE + SDL_BUTTON_X2 && (mouse_held >> (code - KEY_MOUSE) & 1)) return true;
        if (wheel && (code == KEY_WHEEL_UP || code == KEY_WHEEL_DOWN) && now < wheel_until[code - KEY_WHEEL_UP])
            return true;
    }
    return false;
}
// The wheel turned n notches (> 0 up): the item bar's keybinds turn it a notch each, others are pressed briefly
static void wheel_turn(int n) {
    int code = n > 0 ? KEY_WHEEL_UP : KEY_WHEEL_DOWN;
    for (int i = 0; i < BINDS; i++)
        for (int k = 0; k < BIND_KEYS; k++) {
            if (config_live_bind(i, k) != code) continue;
            if (i == BIND_ITEM_LEFT || i == BIND_ITEM_RIGHT) itembar_scroll((i == BIND_ITEM_LEFT ? -1 : 1) * abs(n), "wheel");
            else wheel_until[code - KEY_WHEEL_UP] = plat_now_ns() + WHEEL_PRESS_NS;
            break;
        }
    // an action bound to the wheel (runtime/actions.h) is pressed the same way, unless the item bar has the wheel
    if (act_uses_input(code) && !itembar_active() && act_wheel_q[code - KEY_WHEEL_UP] < ACT_WHEEL_MAX)
        act_wheel_q[code - KEY_WHEEL_UP] += abs(n) < ACT_WHEEL_MAX ? abs(n) : ACT_WHEEL_MAX;
}
static void act_wheel_step(void) {
    uint64_t now = plat_now_ns();
    for (int i = 0; i < 2; i++)
        if (act_wheel_q[i] > 0 && now >= act_wheel_next[i]) {
            act_wheel_q[i]--;
            act_wheel_until[i] = now + WHEEL_PRESS_NS, act_wheel_next[i] = now + 2 * WHEEL_PRESS_NS;
        }
}

// ---- mouse: captured (relative mode) after a click in the window, Esc lets it go. In a hunt its movement turns the
// camera itself, a fixed angle per count (runtime/hle/mousecam.c). Elsewhere it is the right stick: the speed it moves
// at, smoothed over a few milliseconds, as the stick's tilt (full tilt at MOUSE_FULL_SPEED counts a second, times the
// settings' MouseSensitivity). Its buttons press what [Keybinds] says.
#define MOUSE_FULL_SPEED 1500.0f
#define MOUSE_SMOOTH_S 0.025f  // (the averaging time: mice report at 125-8000 Hz, the game reads at its frame rate)
// The camera ignores the right stick below about 39% tilt (any direction: a round dead zone; measured 2026-10-23, 38%
// still, 40% turning slowly, then faster up to full tilt): the mouse's tilt starts there, so slow movements turn too.
#define MOUSE_DEADZONE 0.40f
static bool mouse_grab;       // the player's choice: clicked in (true) or Esc / focus lost (false)
static bool mouse_captured;   // relative mode on now (grabbed, and no Forge menu open)
static bool mouse_no_capture; // relative mode refused (WSLg, some Wayland compositors): clicks are buttons, no mouse look
void host_input_mouse_status(void);
static bool mouse_released;   // Esc / focus lost: no automatic capture (MouseCapture = Hunt) until a click or the hunt is over
// A list menu whose rows are known has the pointer (runtime/hle/menuptr.c): the mouse is let go while it is open
// (captured again after, if it was), the row under the pointer is selected as it moves, a left click picks a row (or
// turns the pause menu's page), a right click is Cancel (also in the screens it opens, in a hunt). Clicks there are not
// the game's buttons.
static bool menu_ptr;         // (mouse_update) such a menu (or, in a hunt, a screen it opened) is open, nothing else has the mouse
static bool menu_ptr_live;    // the mouse is in use there: it was captured when the menu opened, or it moved since
static bool menu_ptr_warp;    // put the pointer on the selected row once the capture is off
static int menu_ptr_hover = MENUPTR_NONE;  // the row the pointer was last over
static bool menu_ptr_geometry(SDL_Window *w, float *left, float *top, float *sx, float *sy);
static float mouse_dx, mouse_dy;  // counts moved since the last update
// (tests: the control file's "mousemove <x> <y> <ms>", a mouse moving at that many counts a second, captured or not)
static float test_vx, test_vy;
static uint64_t test_until;
// (tests: the control file's "ptr <x> <y> [down]" / "ptr off": a pointer in the 1280x720 UI space, [Actions] Pointer=1)
static struct { int x, y; bool down, valid; } test_ptr;

// ---- the mouse for mods (runtime/forge.c: forge_input_getMouse, getMouseMove, setMouseFree, the port's own calls):
// where the pointer last moved in the window and whether it is over it, the buttons held and pressed since the last
// take, and all the movement since then, wherever it went (the hunt camera, the right stick, the free pointer). Kept
// from every mouse event, also those Forge's menu or the chat box takes (forge.c leaves those times out), on this
// thread; taken on the game's. A mod can make the mouse free for a pointer of its own (mods_free): it isn't captured
// then (let go if it was, captured again after if the player had clicked in), and a click is only the mod's: not a
// capture, not a button the game sees.
static SDL_SpinLock mods_lock;
static struct { float x, y, dx, dy; bool inside; uint32_t held, pressed; } mods_mouse;
static SDL_AtomicInt mods_free;

static int wheel_notches(const SDL_Event *e) {  // (> 0: up)
    return e->wheel.integer_y * (e->wheel.direction == SDL_MOUSEWHEEL_FLIPPED ? -1 : 1);
}

static void mods_mouse_event(const SDL_Event *e) {
    SDL_LockSpinlock(&mods_lock);
    switch (e->type) {
    case SDL_EVENT_MOUSE_MOTION:  // (SDL sends it over the window, or captured)
        mods_mouse.x = e->motion.x, mods_mouse.y = e->motion.y, mods_mouse.inside = true;
        mods_mouse.dx += e->motion.xrel, mods_mouse.dy += e->motion.yrel;
        break;
    case SDL_EVENT_MOUSE_BUTTON_DOWN: case SDL_EVENT_MOUSE_BUTTON_UP:
        if (e->button.button >= 1 && e->button.button <= SDL_BUTTON_X2) {
            uint32_t b = SDL_BUTTON_MASK(e->button.button);
            if (e->button.down) mods_mouse.held |= b, mods_mouse.pressed |= b;
            else mods_mouse.held &= ~b;
        }
        break;
    case SDL_EVENT_WINDOW_MOUSE_ENTER: case SDL_EVENT_WINDOW_MOUSE_LEAVE:
        mods_mouse.inside = e->type == SDL_EVENT_WINDOW_MOUSE_ENTER;
        break;
    case SDL_EVENT_WINDOW_FOCUS_LOST:
        mods_mouse.held = 0;
        break;
    }
    SDL_UnlockSpinlock(&mods_lock);
}

void host_input_rm_mouse(HostMouse *out) {
    SDL_LockSpinlock(&mods_lock);
    out->x = mods_mouse.x, out->y = mods_mouse.y, out->inside = mods_mouse.inside;
    out->buttons = mods_mouse.held | mods_mouse.pressed;
    out->dx = mods_mouse.dx, out->dy = mods_mouse.dy;
    SDL_UnlockSpinlock(&mods_lock);
}

void host_input_mouse_take(HostMouse *out) {
    SDL_LockSpinlock(&mods_lock);
    out->x = mods_mouse.x, out->y = mods_mouse.y, out->inside = mods_mouse.inside;
    out->buttons = mods_mouse.held | mods_mouse.pressed;  // (a click shorter than a frame is seen once)
    out->dx = mods_mouse.dx, out->dy = mods_mouse.dy;
    mods_mouse.pressed = 0, mods_mouse.dx = mods_mouse.dy = 0;
    SDL_UnlockSpinlock(&mods_lock);
}

// ---- the key pressed, for a mod's own keybind menu (forge_input_getKeyPressed): the first key, mouse button or wheel
// notch since the last take, as [Keybinds] codes it, whoever took it. Not the port's own keys (keymap.h), which a row
// can't have, but Esc: to cancel with, as the settings menu does.
static SDL_AtomicInt mods_key, rm_key;

static void mods_key_event(const SDL_Event *e) {
    int code = 0;
    switch (e->type) {
    case SDL_EVENT_KEY_DOWN:
        if (!e->key.repeat && e->key.scancode < SDL_SCANCODE_COUNT) code = (int)e->key.scancode;
        break;
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
        if (e->button.button >= 1 && e->button.button <= SDL_BUTTON_X2) code = KEY_MOUSE + e->button.button;
        break;
    case SDL_EVENT_MOUSE_WHEEL: {
        int n = wheel_notches(e);
        if (n) code = n > 0 ? KEY_WHEEL_UP : KEY_WHEEL_DOWN;
        break;
    }
    }
    if (code && (code == SDL_SCANCODE_ESCAPE || (!key_reserved(code) && code != config_live_forge_key()))) {
        SDL_CompareAndSwapAtomicInt(&mods_key, 0, code);
        SDL_CompareAndSwapAtomicInt(&rm_key, 0, code);
    }
}

int host_input_key_take(void) { return SDL_SetAtomicInt(&mods_key, 0); }

void host_input_set_mouse_free(bool free) {
    if (SDL_SetAtomicInt(&mods_free, free) != free) {
        overlay_mod_touch_reset();
        LOG("[input] %s\n", free ? "the mouse is free for a mod" : "the mouse is the game's again");
    }
}

bool host_input_mouse_free(void) { return SDL_GetAtomicInt(&mods_free) != 0; }

// Voice chat's push to talk (runtime/voice.c): the V key, or the controller's MISC1 (the Share / mic button, on the
// pads that have one). Read each frame whatever has the input (the menu or the game: talking doesn't depend on it), and
// nothing else reads V, so it takes nothing away from the game.
bool host_talk_held(void) {
    if (keys[SDL_SCANCODE_V]) return true;
    return pad && SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_MISC1);
}

// ---- scripted input
typedef struct { uint64_t start, len; uint64_t buttons; int stick, x, y; } ScriptStep;
#define MAX_STEPS 4096
static ScriptStep script[MAX_STEPS];
static int nscript = -1;

static const char *const button_names[] = {"A", "B", "X", "Y", "LSTICK", "RSTICK", "L", "R", "ZL", "ZR", "PLUS",
                                           "MINUS", "LEFT", "UP", "RIGHT", "DOWN"};

// One step: BUTTON (or STICK_<dir> / RSTICK_<dir>) held from presented frame `start` for `len` frames.
static bool add_step(const char *name, uint64_t start, uint64_t len) {
    ScriptStep st = {start, len, 0, -1, 0, 0};
    const char *dir = NULL;
    if (!strncmp(name, "STICK_", 6)) st.stick = 0, dir = name + 6;
    else if (!strncmp(name, "RSTICK_", 7)) st.stick = 1, dir = name + 7;
    if (dir) {
        // UP, DOWN, LEFT, RIGHT or a diagonal (UPLEFT, DOWNRIGHT...)
        int dx = strstr(dir, "LEFT") ? -1 : strstr(dir, "RIGHT") ? 1 : 0, dy = strstr(dir, "DOWN") ? -1 : strstr(dir, "UP") ? 1 : 0;
        int m = dx && dy ? 23170 : 32767;  // (diagonals: full deflection, not beyond the circle)
        st.x = dx * m, st.y = dy * m;
    } else {
        int b = -1;
        for (int i = 0; i < 16; i++) if (!strcmp(name, button_names[i])) b = i;
        if (b < 0) return false;
        st.buttons = B(b);
    }
    if (nscript == MAX_STEPS) {  // (control file sessions: drop the steps that are over)
        int k = 0;
        for (int i = 0; i < nscript; i++) if (script[i].start + script[i].len > g_present_count) script[k++] = script[i];
        nscript = k;
        if (nscript == MAX_STEPS) return false;
    }
    script[nscript++] = st;
    return true;
}

// Press BUTTON (as in MHGU_INPUT) from the next presented frame for `frames` frames. UI thread only (with
// host_input_update), like the control file.
bool host_input_press_after(const char *button, unsigned delay, unsigned frames) {
    return add_step(button,g_present_count+1+delay,frames);
}

bool host_input_press(const char *button, unsigned frames) {
    return add_step(button, g_present_count + 1, frames);
}

static void script_parse(void) {
    nscript = 0;
    const char *s = getenv("MHGU_INPUT");
    if (!s) return;
    char *copy = strdup(s), *save = NULL;
    for (char *tok = strtok_r(copy, ",", &save); tok; tok = strtok_r(NULL, ",", &save)) {
        char name[32];
        unsigned long long start, len;
        if (sscanf(tok, "%llu:%31[^:]:%llu", &start, name, &len) != 3 || !add_step(name, start, len))
            LOG("[input] bad MHGU_INPUT step '%s'\n", tok);
    }
    free(copy);
    LOG("[input] scripted input: %d steps\n", nscript);
}

// MHGU_CONTROL=<file>: commands appended to the file while the game runs (one per line), for driving it from outside:
//   <BUTTON> [frames] [delay]  press now, or that many presented frames from now (default 8 frames); STICK_UP 30 etc.
//                          as in MHGU_INPUT. Lines written together start from the same frame: a timed sequence.
//   shot <name>            save the next presented frame as shots/<name>.png
//   burst <n> <name>       save the next n presented frames as shots/<name>_<i>.png
//   dump [n]               save colour target 0 (or the depth of a depth-only pass) of every render pass of the next
//                          frame (shots/pass_*.png), or of the next n frames (shots/f<i>_pass_*.png for i >= 1)
//   hudtrace               log every HUD quad of the next frame: its layer, place, and where 16:10 / ultrawide moved it
//   iconprobe              log the GSM item-icon draws' textures, raw vertex words and fragment uniforms of the next frame
//   frame                  log the current frame number
//   fps <n>                (debug) the frame rate target from now on, 30..240 (not saved)
//   dummy <cm> <degrees>   (debug, MHGU_DUMMY) the held monster's distance and its heading from the hunter's
//   type <text>            type into the game's text entry (runtime/textinput.c); textkey enter|escape|backspace
//   mousemove <x> <y> <ms> mouse look as if the mouse moved at that many counts a second (y down) for that long
//   wheel <notches>        the mouse wheel turned that far (> 0 up; by default the item bar to the left)
//   keyev <key> <0|1>      that key (SDL's name: Space, Return, Q) pressed or released, as the keyboard sends it
//   menuat <x> <y> [btn]   the free pointer moved to that point of the 1280x720 screen (placed as the menu in focus is),
//                          then that mouse button (1 left, 3 right) clicked there
char g_shot_request[256];  // (runtime/nvn/vulkan/device.c saves it)
char g_burst_name[200];
int g_burst_left, g_burst_index;
volatile int g_dump_request;
volatile int g_hudtrace_request;  // (debug) "hudtrace": nvn/vulkan/exec.c logs the next frame's HUD quads
volatile int g_iconprobe_request;  // (debug) "iconprobe": nvn/vulkan/exec.c logs GSM-icon draws' textures/vertices/uniforms
extern volatile int g_probe_keep_bar;  // (debug) A155 "keepbar 0|1": keep the native item selector on-canvas for anchoring (defined in exec.c)
volatile int g_hudoff;  // (debug) A160 "hudoff 0|1": suppress the self-drawn 5-slot bar so the native bar shows through (touch.cpp)
volatile int g_texdump_request;  // (debug) "texdump": nvn/vulkan/exec.c reads back bound texture g_texdump_tic
volatile uint32_t g_texdump_tic;
// Purple capture button (#92): touch thread fills these, the present thread crops the centre slot out of
// the presented frame and saves a PNG + CSV row under files/icons. g_cap_request latches until consumed.
volatile int g_cap_request;
volatile uint16_t g_cap_id, g_cap_code, g_cap_count;
char g_cap_name[64];
static void control_poll(void) {
    static const char *path = (const char *)1;
    static long done;
    static uint64_t last_ns;
    if (path == (const char *)1) path = getenv("MHGU_CONTROL");
    if (!path) return;
    uint64_t now = plat_now_ns();
    if (now - last_ns < 50000000ull) return;
    last_ns = now;
    FILE *f = fopen(path, "rb");
    if (!f) return;
    fseek(f, 0, SEEK_END);
    long size = ftell(f);
    if (size < done) done = 0;  // (file replaced)
    if (size > done) {
        fseek(f, done, SEEK_SET);
        char line[300];
        while (ftell(f) < size && fgets(line, sizeof line, f)) {
            if (!strchr(line, '\n') && ftell(f) >= size) break;  // (partial last line: next time)
            done = ftell(f);
            /* strip a UTF-8 BOM if the control file was saved with one (some editors/Set-Content add EF BB BF),
               otherwise the first token carries the BOM bytes and strcmp never matches. */
            if ((unsigned char)line[0] == 0xEF && (unsigned char)line[1] == 0xBB && (unsigned char)line[2] == 0xBF)
                memmove(line, line + 3, strlen(line + 3) + 1);
            char cmd[32] = "", arg[256] = "", arg2[200] = "";
            if (sscanf(line, "%31s %255s %199s", cmd, arg, arg2) < 1) continue;
            if (!strcmp(cmd, "crash")) raise(SIGILL);  // (tests: the error screen, runtime/platform/android.c)
            if (!strcmp(cmd, "msaa")) { void vk_set_msaa(uint32_t); vk_set_msaa((uint32_t)atoi(arg)); continue; }
            if (!strcmp(cmd, "gpuprof")) { extern volatile int g_gpuprof_request; g_gpuprof_request = 1; continue; }
            if (!strcmp(cmd, "hudtrace")) { g_hudtrace_request = 1; continue; }
            if (!strcmp(cmd, "pieces")) { void menulearn_request_log(void); menulearn_request_log(); continue; }
            if (!strcmp(cmd, "dump")) { g_dump_request = atoi(arg) > 0 ? atoi(arg) : 1; continue; }
            if (!strcmp(cmd, "memsave")) {  // memsave <guest hex address> <hex bytes> <file>: raw guest memory to a file
                char path[200] = "";
                sscanf(line, "%*s %*s %*s %199s", path);
                uint32_t a = (uint32_t)strtoul(arg, NULL, 16), n = (uint32_t)strtoul(arg2, NULL, 16);
                FILE *o = path[0] && n <= (16u << 20) ? fopen(path, "wb") : NULL;
                if (o) { fwrite(G2H(a), 1, n, o); fclose(o); }
                LOG("[memsave] %08x+%x -> %s%s\n", a, n, path, o ? "" : " (failed)");
                continue;
            }
            if (!strcmp(cmd, "testhook")) {  // testhook <hex address>: a Forge plugin's kind of hook there (forge.c)
                forge_test_hook((uint32_t)strtoul(arg, NULL, 16));
                continue;
            }
            if (!strcmp(cmd, "interpwatch")) {  // interpwatch <guest hex addr> <file of hex entries>: run those game
                // functions (and all game code they call) in the interpreter, logging what changes the word at addr
                void interp_watch(uint32_t, int);
                void interp_add_range(uint32_t, uint32_t);
                int dispatch_interpret(uint32_t, uint32_t);
                FILE *fl = fopen(arg2, "r");
                char fn[32];
                int n = 0;
                interp_add_range(0x200000, 0x1800000);
                while (fl && fgets(fn, sizeof fn, fl)) {
                    uint32_t e = (uint32_t)strtoul(fn, NULL, 16);
                    if (e && dispatch_interpret(e, e + 4) > 0) n++;
                }
                if (fl) fclose(fl);
                interp_watch((uint32_t)strtoul(arg, NULL, 16), 40);
                LOG("[watch] %s: %d functions interpreted\n", arg, n);
                continue;
            }
            if (!strcmp(cmd, "interpread")) {  // interpread <lo hex>:<hi hex> <file of hex entries>: as interpwatch, but
                // logging the instructions that read the range (once each)
                void interp_read_watch(uint32_t, uint32_t);
                void interp_add_range(uint32_t, uint32_t);
                int dispatch_interpret(uint32_t, uint32_t);
                FILE *fl = fopen(arg2, "r");
                char fn[32];
                int n = 0;
                interp_add_range(0x200000, 0x1800000);
                while (fl && fgets(fn, sizeof fn, fl)) {
                    uint32_t e = (uint32_t)strtoul(fn, NULL, 16);
                    int r = e ? dispatch_interpret(e, e + 4) : -2;
                    if (r > 0) n++;
                    else {
                        extern GuestFn dispatch_lookup(uint32_t);
                        LOG("[readwatch] %x: not interpreted (%d, lookup %p)\n", e, r, (void *)dispatch_lookup(e));
                    }
                }
                if (!fl) LOG("[readwatch] can't open %s\n", arg2);
                if (fl) fclose(fl);
                const char *colon = strchr(arg, ':');
                interp_read_watch((uint32_t)strtoul(arg, NULL, 16), colon ? (uint32_t)strtoul(colon + 1, NULL, 16) : 0);
                LOG("[readwatch] %s: %d functions interpreted\n", arg, n);
                continue;
            }
            if (!strcmp(cmd, "emact")) {  // emact <group> <index> [mode]: start a monster action (hle/emtrace.c)
                void emtrace_request(uint32_t, uint32_t, uint32_t);
                char arg3[16] = "";
                sscanf(line, "%*s %*s %*s %15s", arg3);
                emtrace_request((uint32_t)atoi(arg), (uint32_t)atoi(arg2), (uint32_t)atoi(arg3));
                continue;
            }
            if (!strcmp(cmd, "emsweep")) {  // emsweep <group> <first> <last>: each monster action in turn (emtrace.c)
                void emtrace_sweep(uint32_t, uint32_t, uint32_t);
                char arg3[16] = "";
                sscanf(line, "%*s %*s %*s %15s", arg3);
                emtrace_sweep((uint32_t)atoi(arg), (uint32_t)atoi(arg2), (uint32_t)atoi(arg3));
                continue;
            }
            if (!strcmp(cmd, "plact") || !strcmp(cmd, "plsweep")) {  // plact <act_st hex> <act_no> [param] /
                // plsweep <act_st hex> <first> <last>: start player actions (MHGU_LOG_MOVES, hle/movelog.c)
                void movelog_request(uint32_t, uint32_t, uint32_t), movelog_sweep(uint32_t, uint32_t, uint32_t);
                char arg3[16] = "";
                sscanf(line, "%*s %*s %*s %15s", arg3);
                (cmd[2] == 'a' ? movelog_request : movelog_sweep)((uint32_t)strtoul(arg, NULL, 16), (uint32_t)atoi(arg2),
                                                                  (uint32_t)atoi(arg3));
                continue;
            }
            if (!strcmp(cmd, "pouch")) {  // pouch: probe the getter for every slot, log id/count (movelog.c)
                void movelog_pouch(void);
                movelog_pouch();
                continue;
            }
            if (!strcmp(cmd, "mgrdump")) {  // mgrdump: resolve global chain + dump manager candidates to mgr_dump.bin
                void movelog_mgrdump(void);
                movelog_mgrdump();
                continue;
            }
            if (!strcmp(cmd, "snapdump")) {  // snapdump: log the independent HUD's live pouch snapshot
                hudbar_debug_dump();
                continue;
            }
            if (!strcmp(cmd, "huduse")) {  // huduse <slot>: fire the HUD use-slot request for slot index
                hudbar_use_slot(atoi(arg));
                continue;
            }
            if (!strcmp(cmd, "hudsel")) {  // hudsel <slot>: select-only, write slot/code cache, no Y (debug)
                hudbar_select_slot(atoi(arg));
                continue;
            }
            if (!strcmp(cmd, "hudslot")) {  // hudslot 0|1: [probe #104] toggle writing PL_ITEM_SLOT on huduse (0=code only)
                hudbar_set_use_slot(atoi(arg));
                continue;
            }
            if (!strcmp(cmd, "pairscan")) {  // pairscan <count> [code]: heap scan for entries with that count (and code)
                void movelog_pairscan(uint32_t, uint32_t);
                movelog_pairscan((uint32_t)atoi(arg), (uint32_t)strtoul(arg2, NULL, 16));
                continue;
            }
            if (!strcmp(cmd, "pairdump")) {  // pairdump <count> [code] [bytes-hex]: scan and dump each hit to its own bin this pass
                void movelog_pairdump(uint32_t, uint32_t, uint32_t);
                char arg3[16] = "";
                sscanf(line, "%*s %*s %*s %15s", arg3);
                movelog_pairdump((uint32_t)atoi(arg), (uint32_t)strtoul(arg2, NULL, 16),
                                 (uint32_t)strtoul(arg3, NULL, 16));
                continue;
            }
            if (!strcmp(cmd, "rootscan")) {  // rootscan <lo hex> <hi hex>: reverse BFS, report fields pointing into [lo,hi)
                void movelog_rootscan(uint32_t, uint32_t);
                movelog_rootscan((uint32_t)strtoul(arg, NULL, 16), (uint32_t)strtoul(arg2, NULL, 16));
                continue;
            }
            if (!strcmp(cmd, "winscan")) {  // winscan: BFS 3 levels for the native 5-slot presentation cache
                void movelog_winscan(void);
                movelog_winscan();
                continue;
            }
            if (!strcmp(cmd, "icondump")) {  // icondump: BFS hunter/control 2 levels, dump CODE-vtable control candidates to icondump_<i>.bin
                void movelog_icondump(void);
                movelog_icondump();
                continue;
            }
            if (!strcmp(cmd, "poolmap")) {  // poolmap: enumerate host texture pools -> (pool,id)->tic/fmt/size/label to poolmap.bin
                void nvn_poolmap_dump(void);
                nvn_poolmap_dump();
                continue;
            }
            if (!strcmp(cmd, "vtgroup")) {  // vtgroup: heap-wide vtable grouping, dump small repeated GUI control objects
                void movelog_vtgroup(void);
                movelog_vtgroup();
                continue;
            }
            if (!strcmp(cmd, "plsnap")) {  // plsnap [updates]: the player's memory every update (MHGU_PLSNAP, movelog.c)
                void movelog_snap(int);
                movelog_snap(atoi(arg));
                continue;
            }
            if (!strcmp(cmd, "poke")) {  // poke <guest hex address> <hex word>: write guest memory (reverse engineering)
                uint32_t a = (uint32_t)strtoul(arg, NULL, 16) & ~3u, v = (uint32_t)strtoul(arg2, NULL, 16);
                LOG("[poke] %08x: %08x -> %08x\n", a, LD32(a), v);
                ST32(a, v);
                continue;
            }
            if (!strcmp(cmd, "protect")) {  // protect <guest hex address> <hex size>: make guest memory read-only, so the
                                            // first write there crashes with the writer named (wild writes; debugging)
                uint32_t a = (uint32_t)strtoul(arg, NULL, 16) & ~0xfffu, n = (uint32_t)strtoul(arg2, NULL, 16);
                int r = plat_protect((uint64_t)(uintptr_t)G2H(a), (n + 0xfffu) & ~0xfffu, PLAT_PROT_READ);
                LOG("[protect] %08x +%x read-only: %s\n", a, n, r ? "failed" : "ok");
                continue;
            }
            if (!strcmp(cmd, "fntrace")) {  // fntrace <lo hex> <hi hex> [n] [r0 lo hex] [r0 hi hex]: log the next n calls of
                                            // guest functions there (only those with r0 in [r0 lo, r0 hi) when given)
                void fntrace_set(uint32_t, uint32_t, int, uint32_t, uint32_t);
                char arg3[16] = "", arg4[16] = "", arg5[16] = "";
                sscanf(line, "%*s %*s %*s %15s %15s %15s", arg3, arg4, arg5);
                fntrace_set((uint32_t)strtoul(arg, NULL, 16), (uint32_t)strtoul(arg2, NULL, 16), arg3[0] ? atoi(arg3) : 200,
                            (uint32_t)strtoul(arg4, NULL, 16), (uint32_t)strtoul(arg5, NULL, 16));
                continue;
            }
            if (!strcmp(cmd, "fnnew")) {  // fnnew <lo hex> <hi hex> [learn ms]: log first calls only (dispatch.c)
                void fnnew_set(uint32_t, uint32_t, int);
                char arg3[16] = "";
                sscanf(line, "%*s %*s %*s %15s", arg3);
                fnnew_set((uint32_t)strtoul(arg, NULL, 16), (uint32_t)strtoul(arg2, NULL, 16), atoi(arg3));
                continue;
            }
            if (!strcmp(cmd, "find")) {  // find <hex bytes>: log where they are in committed guest memory (first 32)
                uint8_t pat[100];
                int np = 0;
                for (const char *q = arg; q[0] && q[1] && np < 100; q += 2) {
                    char hx[3] = {q[0], q[1], 0};
                    pat[np++] = (uint8_t)strtoul(hx, NULL, 16);
                }
                int hits = 0;
                for (uint64_t a = 0x1000; np && a < GUEST_SPACE && hits < 32;) {
                    uint64_t end;
                    bool ok = plat_committed(GUEST_BASE + a, &end);
                    end -= GUEST_BASE;
                    if (end > GUEST_SPACE) end = GUEST_SPACE;
                    if (ok && end - a >= (uint64_t)np) {
                        const uint8_t *m = G2H((uint32_t)a);
                        for (uint64_t i = 0; i + np <= end - a && hits < 32; i++)
                            if (m[i] == pat[0] && !memcmp(m + i, pat, np)) LOG("[find] %08llx\n", (unsigned long long)(a + i)), hits++;
                    }
                    a = end;
                }
                LOG("[find] %d hit(s)\n", hits);
                continue;
            }
            if (!strcmp(cmd, "peek")) {  // peek <guest hex address> [words]: log guest memory (reverse engineering)
                uint32_t a = (uint32_t)strtoul(arg, NULL, 16) & ~3u;
                int nw = arg2[0] ? atoi(arg2) : 8;
                for (int k = 0; k < nw && k < 256; k += 4) {
                    char line[96];
                    int len = snprintf(line, sizeof line, "[peek] %08x:", a + 4 * k);
                    for (int j = k; j < nw && j < k + 4; j++) len += snprintf(line + len, sizeof line - len, " %08x", LD32(a + 4 * j));
                    LOG("%s\n", line);
                }
                continue;
            }
            if (!strcmp(cmd, "burst")) {
                snprintf(g_burst_name, sizeof g_burst_name, "%s", arg2[0] ? arg2 : "burst");
                g_burst_index = 0;
                g_burst_left = atoi(arg) > 0 ? atoi(arg) : 4;
                continue;
            }
            if (!strcmp(cmd, "type")) {
                char *t = line + strspn(line, " \t") + 4;
                t += strspn(t, " \t");
                t[strcspn(t, "\r\n")] = 0;
                textinput_type(t);
                continue;
            }
            if (!strcmp(cmd, "sdlquit")) { // Same path as the window close button / Alt+F4 (runtime tests).
                SDL_Event event = {0}; event.type = SDL_EVENT_QUIT; SDL_PushEvent(&event);
                continue;
            }
            if (!strcmp(cmd, "sdlkey")) {  // sdlkey [ctrl+]<SDL key name> [down|up]: a key pressed and released, or only one (held)
                bool ctrl = !SDL_strncasecmp(arg, "ctrl+", 5);
                bool only_down = !strcmp(arg2, "down"), only_up = !strcmp(arg2, "up");
                SDL_Scancode sc = SDL_GetScancodeFromName(arg + (ctrl ? 5 : 0));
                SDL_Event e = {0};
                e.key.type = SDL_EVENT_KEY_DOWN, e.key.scancode = sc, e.key.key = SDL_GetKeyFromScancode(sc, 0, false);
                e.key.down = true, e.key.mod = ctrl ? SDL_KMOD_LCTRL : 0;
                if (!only_up) SDL_PushEvent(&e);
                e.key.type = SDL_EVENT_KEY_UP, e.key.down = false;
                if (!only_down) SDL_PushEvent(&e);
                if (ctrl) {  // (then Ctrl's own release, as a keyboard sends it: no modifier left)
                    e.key.scancode = SDL_SCANCODE_LCTRL, e.key.key = SDLK_LCTRL, e.key.mod = 0;
                    SDL_PushEvent(&e);
                }
                LOG("[control] key %s (%d)\n", arg, (int)sc);
                continue;
            }
            if (!strcmp(cmd, "vpad")) {  // vpad: attach an SDL virtual controller (tests: picking the controller)
                static SDL_Joystick *vpads[4];
                static int nv;
                if (!strcmp(arg, "") && nv < 4) {
                    SDL_VirtualJoystickDesc d;
                    SDL_INIT_INTERFACE(&d);
                    d.type = SDL_JOYSTICK_TYPE_GAMEPAD, d.naxes = SDL_GAMEPAD_AXIS_COUNT, d.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
                    d.name = nv ? "Virtual pad 2" : "Virtual pad 1";
                    d.vendor_id = 0x1234, d.product_id = (Uint16)(nv + 1);  // (SDL names it by its mapping: one per id)
                    SDL_JoystickID id = SDL_AttachVirtualJoystick(&d);
                    vpads[nv] = id ? SDL_OpenJoystick(id) : NULL;
                    LOG("[control] vpad %d: %s\n", nv, vpads[nv] ? "attached" : SDL_GetError());
                    nv++;
                } else {  // vpad <n> <SDL button number> <0|1>: that button of virtual controller n up or down
                    int n = atoi(arg), down = 0, btn = atoi(arg2);
                    sscanf(line, "%*s %*s %*s %d", &down);
                    if (n >= 0 && n < nv && vpads[n]) SDL_SetJoystickVirtualButton(vpads[n], btn, down != 0);
                }
                continue;
            }
            if (!strcmp(cmd, "sdltext")) {  // sdltext <text>: typed text, as the keyboard sends it (not the game's entry)
                static char text[256];
                snprintf(text, sizeof text, "%s", arg);
                SDL_Event e = {0};
                e.text.type = SDL_EVENT_TEXT_INPUT, e.text.text = text;
                SDL_PushEvent(&e);
                continue;
            }
            if (!strcmp(cmd, "mouse")) {  // mouse <x> <y> [click]: the pointer to (x, y) in the window, clicked there
                char arg3[16] = "";
                sscanf(line, "%*s %*s %*s %15s", arg3);
                SDL_Event e = {0};
                e.motion.type = SDL_EVENT_MOUSE_MOTION, e.motion.x = (float)atof(arg), e.motion.y = (float)atof(arg2);
                SDL_PushEvent(&e);
                if (!strcmp(arg3, "click")) {
                    SDL_Event b = {0};
                    b.button.type = SDL_EVENT_MOUSE_BUTTON_DOWN, b.button.button = SDL_BUTTON_LEFT, b.button.down = true;
                    b.button.x = e.motion.x, b.button.y = e.motion.y, b.button.clicks = 1;
                    SDL_PushEvent(&b);
                    b.button.type = SDL_EVENT_MOUSE_BUTTON_UP, b.button.down = false;
                    SDL_PushEvent(&b);
                }
                continue;
            }
            if (!strcmp(cmd, "mousemove")) {  // mousemove <x> <y> <ms>: mouse look at that speed (counts a second)
                char arg3[16] = "";
                sscanf(line, "%*s %*s %*s %15s", arg3);
                test_vx = (float)atof(arg), test_vy = (float)atof(arg2);
                test_until = plat_now_ns() + (uint64_t)atoi(arg3) * 1000000ull;
                continue;
            }
            if (!strcmp(cmd, "act")) {  // act <Name> [frames]: the action held for that many presented frames (default 8)
                int id = act_find(arg);
                if (id < 0 || !act_enabled()) LOG("[control] act %s: %s\n", arg, act_enabled() ? "no such action" : "[Actions] Enable is 0");
                else act_inject(id, (unsigned)atoi(arg2), g_present_count), LOG("[control] act %s %d\n", act_name(id), atoi(arg2) ? atoi(arg2) : 8);
                continue;
            }
            if (!strcmp(cmd, "ptr")) {  // ptr <x> <y> [0|1] / ptr off: the engine's pointer at (x, y) in 1280x720 (Pointer=1)
                int down = 0;
                sscanf(line, "%*s %*s %*s %d", &down);
                test_ptr.valid = strcmp(arg, "off") != 0;
                test_ptr.x = atoi(arg), test_ptr.y = atoi(arg2), test_ptr.down = down != 0;
                LOG("[control] ptr %s\n", test_ptr.valid ? arg : "off");
                continue;
            }
            if (!strcmp(cmd, "actstat")) { input_view_status(); continue; }
            if (!strcmp(cmd, "camstat")) { mousecam_status(); host_input_mouse_status(); continue; }
            if (!strcmp(cmd, "menuat") || !strcmp(cmd, "mouseat")) {  // menuat <x> <y> [button]: (tests) the pointer moved to
                int btn = 0;  // that point of the 1280x720 layout as the menu in focus is placed, then that button clicked
                int clicks = 1;  // [clicks]: 2 a double click
                sscanf(line, "%*s %*s %*s %d %d", &btn, &clicks);  // there; mouseat: to that point of the window itself (the mapping
                float left = 0, top = 0, sx = 1, sy = 1;  // not taken: what checks it)
                if (!strcmp(cmd, "menuat") && !menu_ptr_geometry(ui_window(), &left, &top, &sx, &sy)) continue;
                float wx = left + (float)atof(arg) * sx, wy = top + (float)atof(arg2) * sy;
                SDL_Event m = {0};
                m.motion.type = SDL_EVENT_MOUSE_MOTION, m.motion.x = wx, m.motion.y = wy, m.motion.xrel = 1;
                SDL_PushEvent(&m);
                if (btn > 0) {
                    SDL_Event b = {0};
                    b.button.type = SDL_EVENT_MOUSE_BUTTON_DOWN, b.button.button = (Uint8)btn, b.button.down = true;
                    b.button.clicks = (Uint8)clicks, b.button.x = wx, b.button.y = wy;
                    SDL_PushEvent(&b);
                    b.button.type = SDL_EVENT_MOUSE_BUTTON_UP, b.button.down = false;
                    SDL_PushEvent(&b);
                }
                LOG("[control] menuat %s %s (window %.0f, %.0f) button %d\n", arg, arg2, wx, wy, btn);
                continue;
            }
            if (!strcmp(cmd, "mousebtn")) {  // mousebtn <1-5> <0|1>: that mouse button pressed / released (tests: SDL's own event)
                SDL_Event b = {0};
                int down = atoi(arg2);
                b.button.type = down ? SDL_EVENT_MOUSE_BUTTON_DOWN : SDL_EVENT_MOUSE_BUTTON_UP, b.button.button = (Uint8)atoi(arg);
                b.button.down = down != 0, b.button.clicks = 1;
                SDL_PushEvent(&b);
                continue;
            }
            if (!strcmp(cmd, "keyev")) {  // keyev <SDL key name> <0|1>: that key pressed / released (tests: SDL's own event)
                SDL_Scancode sc = SDL_GetScancodeFromName(arg);
                if (sc == SDL_SCANCODE_UNKNOWN) { LOG("[control] keyev: no key '%s'\n", arg); continue; }
                SDL_Event k = {0};
                int down = atoi(arg2);
                k.key.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP, k.key.scancode = sc, k.key.down = down != 0;
                SDL_PushEvent(&k);
                continue;
            }
            if (!strcmp(cmd, "weapon")) {  // weapon <type 0-14> [id]: (debug) the local hunter holds that weapon type (before "depart")
                uint32_t T = (uint32_t)atoi(arg), id = (uint32_t)strtoul(arg2, NULL, 0);
                uint32_t sp = LD32(0x1a85b58u), gc = LD32(0x1a8ca48u), slot = LD32(gc + 0x30);
                uint32_t pl = LD32(sp + 0x1c + 4 * slot), infos[2] = {LD32(pl + 0x13c4), sp + 0x5DC + 0x560 * slot};
                for (int i = 0; i < 2; i++) {
                    uint32_t in = infos[i];
                    if (in < 0x1000000) continue;
                    uint16_t tl = LD16(in + 0x1C);
                    ST16(in + 0x1C, (uint16_t)((tl & ~0x1Fu) | ((T + 7) & 0x1Fu)));
                    ST16(in + 0x1E, (uint16_t)id);
                    ST8(in + 0x4D4, T);
                    ST32(in + 0x14C, T);
                    ST16(in + 0x150, (uint16_t)id);
                    LOG("[control] weapon info %08x: type %u id %u (was type|lvl %04x)\n", in, T, id, tl);
                }
                continue;
            }
            if (!strcmp(cmd, "depart")) {  // depart <quest>: (debug) order that quest and depart, as MHGU_QUICKHUNT does
                uint32_t sel = LD32(0x1a8ae38u);
                if (sel) {
                    ST32(sel + 0xd68u, (uint32_t)atoi(arg));
                    ST8(sel + 0xd65u, (uint8_t)(LD8(sel + 0xd65u) | 0x09u));
                    LOG("[control] depart on quest %d\n", atoi(arg));
                } else LOG("[control] depart: no sQuestSelector\n");
                continue;
            }
            if (!strcmp(cmd, "wheel")) {  // wheel <notches>: the mouse wheel turned (< 0 down), captured or not
                if (atoi(arg)) wheel_turn(atoi(arg));
                continue;
            }
            if (!strcmp(cmd, "barscroll")) {  // barscroll <n>: directly scroll the pouch item bar (n<0 left, >0 right)
                itembar_scroll(atoi(arg), "cmd");
                continue;
            }
            if (!strcmp(cmd, "barjump")) {  // barjump <n>: instant jump the selected pouch slot (n<0 left, >0 right)
                itembar_jump(atoi(arg));
                continue;
            }
            if (!strcmp(cmd, "textkey")) {
                textinput_key(!strcmp(arg, "enter") ? TI_ENTER : !strcmp(arg, "escape") ? TI_CANCEL : TI_NONE);
                continue;
            }
            if (!strcmp(cmd, "shot")) {
                snprintf(g_shot_request, sizeof g_shot_request, "shots/%s.png", arg[0] ? arg : "control");
            } else if (!strcmp(cmd, "frame")) {
                LOG("[control] frame %llu\n", (unsigned long long)g_present_count);
            } else if (!strcmp(cmd, "fps")) {
                config_set_live_fps(strtof(arg, NULL));
                LOG("[control] frame rate target %.0f\n", (double)config_live_fps());
            } else if (!strcmp(cmd, "dummy")) {
                dummy_set(strtof(arg, NULL), strtof(arg2, NULL));
            } else {
                unsigned long n = arg[0] ? strtoul(arg, NULL, 10) : 8, delay = strtoul(arg2, NULL, 10);
                uint64_t at = g_present_count + 1 + delay;
                if (!add_step(cmd, at, n ? n : 8)) LOG("[control] unknown command '%s'\n", cmd);
                else LOG("[control] %s %lu at frame %llu\n", cmd, n ? n : 8, (unsigned long long)at);
            }
        }
    }
    fclose(f);
}
// ---- events
// Which controller the game reads. Every one is open, and a button pressed on one makes it the one read: the first
// one SDL listed was not always the one in the player's hands (a Steam Deck's own controls and a controller plugged
// into it, or Steam Input's virtual controller beside the real one). SDL calls other devices a gamepad as well (a
// Steam Controller's puck, an analog keyboard's mouse interface), which would read as stuck buttons and sticks: so
// every device and every change is logged, and MHGU_PAD=<part of the name, case-insensitive> says which one to use.
static bool pad_matches(SDL_JoystickID id) {
    const char *sel = getenv("MHGU_PAD");
    if (!sel || !*sel) return true;
    unsigned vid = 0, pid = 0;  // "28de:1142" matches the ids, anything else part of the name
    if (sscanf(sel, "%4x:%4x", &vid, &pid) == 2)
        return SDL_GetGamepadVendorForID(id) == vid && SDL_GetGamepadProductForID(id) == pid;
    const char *name = SDL_GetGamepadNameForID(id);
    return name && SDL_strcasestr(name, sel);
}

static void log_pad(SDL_JoystickID id, const char *tag) {
    const char *name = SDL_GetGamepadNameForID(id);
    LOG("[input] %s: %s (%04x:%04x), SDL mapping %s\n", tag, name ? name : "?", SDL_GetGamepadVendorForID(id),
        SDL_GetGamepadProductForID(id), SDL_GetGamepadMappingForID(id) ? "known" : "NONE (SDL guesses the buttons)");
}

static int find_pad(SDL_JoystickID id) {
    for (int i = 0; i < npads; i++)
        if (SDL_GetGamepadID(pads[i].pad) == id) return i;
    return -1;
}

// A controller in the player's hands hides the touch controls (runtime/touch.cpp). Android calls other devices a
// gamepad too: the emulator's keyboard ("qwerty2"), virtual and uinput devices, a phone's GPIO keys, keypads, and the
// media keys of a USB or Bluetooth device ("... Consumer Control"; seen: a BSP-D8).
static bool pad_is_real(SDL_Gamepad *p) {
    static const char *const not_pads[] = {"qwerty", "virtual", "uinput", "gpio", "keypad", "consumer control"};
    const char *name = SDL_GetGamepadName(p);
    if (!name) return true;  // (no name: SDL still maps it as a gamepad)
    for (unsigned i = 0; i < sizeof not_pads / sizeof *not_pads; i++)
        if (SDL_strcasestr(name, not_pads[i])) return false;
    return true;
}

static bool real_pad_connected(void) {  // (from the open pads every call: follows ADDED / REMOVED live)
    for (int i = 0; i < npads; i++)
        if (pads[i].real) return true;
    return false;
}

static void open_pad(SDL_JoystickID id) {
    if (find_pad(id) >= 0) return;
    if (!pad_matches(id)) { log_pad(id, "gamepad skipped (MHGU_PAD)"); return; }
    if (npads == MAX_PADS) { log_pad(id, "gamepad skipped (too many)"); return; }
    SDL_Gamepad *p = SDL_OpenGamepad(id);
    if (!p) { LOG("[input] gamepad %u failed to open: %s\n", (unsigned)id, SDL_GetError()); return; }
    pads[npads].pad = p, pads[npads].real = pad_is_real(p) || padmap_custom(id), pads[npads++].opened_ns = plat_now_ns();
    if (!pad) pad = p, log_pad(id, "gamepad in use");
    else log_pad(id, "gamepad open too (a button pressed on it makes it the one in use)");
    const char *name = SDL_GetGamepadName(p);
    if (pads[npads - 1].real) LOG("[input] %s counts as a controller: touch controls hidden\n", name ? name : "?");
    else LOG("[input] %s: not a controller for the touch controls\n", name ? name : "?");
}

// A button pressed on another open controller: that one is read from now on. Not in the first half second after it
// opened (a device whose buttons read as held sends their presses then, and would take over at startup).
static void pad_pressed(SDL_JoystickID id) {
    int i = find_pad(id);
    if (i < 0 || pads[i].pad == pad || plat_now_ns() - pads[i].opened_ns < 500000000ull) return;
    pad = pads[i].pad;
    log_pad(id, "gamepad in use (a button pressed on it)");
}

static void close_pad(SDL_JoystickID id) {
    int i = find_pad(id);
    if (i < 0) return;
    bool was = pads[i].pad == pad;
    const char *name = SDL_GetGamepadName(pads[i].pad);  // (its id is gone already: log_pad would find nothing)
    LOG("[input] gamepad removed%s: %s\n", was ? " (it was in use)" : "", name ? name : "?");
    bool real = pads[i].real;
    SDL_CloseGamepad(pads[i].pad);
    pads[i] = pads[--npads];
    if (!real) LOG("[input] (it was not a controller for the touch controls)\n");
    else if (real_pad_connected()) LOG("[input] it counted as a controller: touch controls stay hidden (another one)\n");
    else LOG("[input] it counted as a controller: touch controls shown again\n");
    if (was) {
        pad = npads ? pads[0].pad : NULL;
        if (pad) log_pad(SDL_GetGamepadID(pad), "gamepad in use");
    }
}

// A joystick SDL has no gamepad mapping for (seen: generic Bluetooth pads that only report BUTTON_1 .. 16) is not read
// at all until the player maps it, and nothing said so: many said their controller "isn't read". So it is logged, and
// a notice says where to map it (Controls, Map a controller: runtime/padmap.c), once per controller and session
static void joystick_seen(SDL_JoystickID id) {
    if (SDL_IsGamepad(id)) return;
    static SDL_JoystickID told[16];
    static int ntold;
    for (int i = 0; i < ntold; i++)
        if (told[i] == id) return;
    if (ntold < 16) told[ntold++] = id;
    const char *name = SDL_GetJoystickNameForID(id);
    LOG("[input] joystick %s (%04x:%04x) has no gamepad mapping: not read until it is mapped (Controls, Map a controller)\n",
        name ? name : "?", SDL_GetJoystickVendorForID(id), SDL_GetJoystickProductForID(id));
    if (name && (SDL_strcasestr(name, "consumer control") || SDL_strcasestr(name, "virtual") || SDL_strcasestr(name, "uinput")))
        return;  // (not a controller in the player's hands: pad_is_real)

}

static void pick_pad(void) {  // over every controller SDL sees now: those MHGU_PAD allows (all without it), first in use
    int n = 0;
    SDL_JoystickID *ids = SDL_GetGamepads(&n);
    for (int i = 0; i < n; i++) open_pad(ids[i]);
    SDL_free(ids);
    ids = SDL_GetJoysticks(&n);
    for (int i = 0; i < n; i++) joystick_seen(ids[i]);
    SDL_free(ids);
}

// While a line of chat is typed the pointer shows, and dragging the box moves it (kept in chat_box.txt)
static bool chat_mouse(const SDL_Event *e) {
    static bool dragging;
    static float last_x, last_y;
    if (!chat_active()) {
        dragging = false;
        return false;
    }
    int w = 0, h = 0;
    SDL_Window *win = ui_window();
    if (win) SDL_GetWindowSize(win, &w, &h);
    if (w <= 0 || h <= 0) return false;
    switch (e->type) {
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
        if (e->button.button == SDL_BUTTON_LEFT && chat_in_box(e->button.x / w, e->button.y / h))
            dragging = true, last_x = e->button.x, last_y = e->button.y;
        return true;
    case SDL_EVENT_MOUSE_MOTION:
        if (dragging) {
            chat_move((e->motion.x - last_x) / w, (e->motion.y - last_y) / h);
            last_x = e->motion.x, last_y = e->motion.y;
        }
        return true;
    case SDL_EVENT_MOUSE_BUTTON_UP:
        if (dragging && e->button.button == SDL_BUTTON_LEFT) {
            dragging = false;
            chat_save_position();
        }
        return true;
    case SDL_EVENT_MOUSE_WHEEL:
        return true;
    }
    return false;
}

// The menu in focus's place in the window. The game's picture is fitted into the window by its shape and centred (as
// forge.c window_to_screen), and its HUD is placed on it by the renderer: on a picture not 16:9, narrowed toward a side
// or flattened toward the top or bottom, a window at a time (nvn/vulkan/exec.c). Where it put this menu comes from the
// renderer itself (menuptr_screen_map: a piece of the menu, where it was laid out and where it ended up); until it has
// one, the menu is taken as centred. Window x = left + layout x * sx, y = top + layout y * sy.
static bool menu_ptr_geometry(SDL_Window *w, float *left, float *top, float *sx, float *sy) {
    int ww = 0, wh = 0;
    if (!w || !SDL_GetWindowSize(w, &ww, &wh) || ww <= 0 || wh <= 0) return false;
    float asp = g_render_aspect > 0 ? g_render_aspect : 16.0f / 9.0f;
    float pw = (float)ww, ph = (float)wh;
    if (pw / ph > asp) pw = ph * asp;
    else ph = pw / asp;
    float m[4];  // (layout -> the picture's 1280 x 720: x' = m[0] x + m[1], y' = m[2] y + m[3])
    if (!menuptr_screen_map(m)) {
        m[0] = asp > 16.0f / 9.0f ? (16.0f / 9.0f) / asp : 1.0f, m[1] = 640.0f * (1.0f - m[0]);
        m[2] = asp < 16.0f / 9.0f ? asp / (16.0f / 9.0f) : 1.0f, m[3] = 360.0f * (1.0f - m[2]);
    }
    *sx = m[0] * pw / 1280.0f, *left = ((float)ww - pw) / 2 + m[1] * pw / 1280.0f;
    *sy = m[2] * ph / 720.0f, *top = ((float)wh - ph) / 2 + m[3] * ph / 720.0f;
    return true;
}
bool host_input_menu_point(float u, float v, float *x, float *y) {
    if (!x || !y || !isfinite(u) || !isfinite(v) || u < 0 || u >= 1 || v < 0 || v >= 1) return false;
    SDL_Window *w = ui_window();
    int ww = 0, wh = 0;
    if (!w || !SDL_GetWindowSize(w, &ww, &wh) || ww <= 0 || wh <= 0) return false;
    float asp = g_render_aspect > 0 ? g_render_aspect : 16.0f / 9.0f;
    if (!isfinite(asp)) return false;
    float pw = (float)ww, ph = (float)wh;
    if (pw / ph > asp) pw = ph * asp;
    else ph = pw / asp;
    float mx = u * ww, my = v * wh;
    if (mx < (ww-pw)*.5f || mx >= (ww+pw)*.5f || my < (wh-ph)*.5f || my >= (wh+ph)*.5f) return false;
    float left, top, sx, sy;
    if (!menu_ptr_geometry(w, &left, &top, &sx, &sy) || !isfinite(left) || !isfinite(top) ||
        !isfinite(sx) || !isfinite(sy) || sx <= 0 || sy <= 0) return false;
    int mode459=quest428_mode();
    if(menuptr_panel_zoom(mode459)){
        float m[4];menu433_map(mode459,mx<ww*.5f,m);
        sx=m[0]*pw/1280;sy=m[2]*ph/720;
        left=(ww-pw)*.5f+m[1]*pw/1280;top=(wh-ph)*.5f+m[3]*ph/720;
    }
    float gx = (mx-left)/sx, gy = (my-top)/sy;
    if (!isfinite(gx) || !isfinite(gy)) return false;
    *x = gx, *y = gy;
    return true;
}
static float menu_ptr_gx = -1, menu_ptr_gy = -1;  // (the last point looked at, in the layout)
static int menu_ptr_hit(float mx, float my) {
    float left, top, sx, sy;
    if (!menu_ptr_geometry(ui_window(), &left, &top, &sx, &sy)) return MENUPTR_NONE;
    menu_ptr_gx = (mx - left) / sx, menu_ptr_gy = (my - top) / sy;
    return menuptr_hit(menu_ptr_gx, menu_ptr_gy);
}
// Skin Tone's slider (character creation): a press on its gradient sets the tone there, and while the button stays down
// the tone follows the pointer sideways (anywhere, not only over the gradient); a double click there also keeps it
// (Confirm), as does a click elsewhere on its panel - B, a right click, drops the change on this screen
static bool menu_ptr_drag;
static bool menu_ptr_slider(float mx, float my, int clicks) {  // (clicks 0: a move)
    float left, top, sx, sy;
    if (!menuptr_slider_open() || !menu_ptr_geometry(ui_window(), &left, &top, &sx, &sy)) return false;
    float x = (mx - left) / sx, y = (my - top) / sy;
    if (clicks) {
        menu_ptr_drag = menuptr_slider_hit(x, y);
        if (!menu_ptr_drag && menuptr_slider_panel(x, y)) host_input_press("A", 12);
    }
    if (menu_ptr_drag) menuptr_slider_set(x, clicks >= 2);
    return true;
}
static void menu_ptr_move(float mx, float my) {
    menu_ptr_live = true;
    if (menu_ptr_slider(mx, my, 0)) return;
    static uint64_t menu_id;  // (another menu in focus: the pointer is over none of its cells yet)
    uint64_t id = menuptr_menu_id();
    if (id != menu_id) menu_id = id, menu_ptr_hover = MENUPTR_NONE;
    int hit = menu_ptr_hit(mx, my);
    if (hit >= 0 && hit != menu_ptr_hover) menuptr_select_at(hit, false, menu_ptr_gx, menu_ptr_gy);
    menu_ptr_hover = hit;
}
static void menu_ptr_click(int btn, float mx, float my, int clicks) {
    menu_ptr_live = true;
    if (btn == SDL_BUTTON_RIGHT) {
        host_input_press("B", 12);  // (Cancel: back, or the menu closed)
        return;
    }
    if (btn != SDL_BUTTON_LEFT) return;
    if (menu_ptr_slider(mx, my, clicks > 0 ? clicks : 1)) return;
    int hit = menu_ptr_hit(mx, my);
    if (hit >= 0) menuptr_select_at(hit, true, menu_ptr_gx, menu_ptr_gy);
    else if (hit == MENUPTR_PAGE_LEFT) host_input_press("LEFT", 12);
    else if (hit == MENUPTR_PAGE_RIGHT) host_input_press("RIGHT", 12);
    // (a screen of a hunt's menu with no known cells - an option being changed in Options, Quest Info...: the click is
    // Confirm there, as a right click is Cancel; a click beside a known menu's rows still does nothing)
    else if (!menuptr_open()) host_input_press("A", 12);
}
static void menu_ptr_wheel(int n) {  // (n > 0 up: a menu of pages turns to the previous one; else the row above)
    if (menuptr_slider_open()) return menuptr_slider_step(n > 0 ? 1 : -1);  // (Skin Tone: a tone a notch)
    if (menuptr_pages() > 1) return menuptr_page_turn(n > 0 ? -1 : 1);
    int cell = menuptr_row(), cells = menuptr_rows(), cols = menuptr_cols();
    if (cell < 0 || cells <= 0) return;
    int to = cell - n * cols;
    if (to < 0 || to >= cells) to = to < 0 ? cell % cols : cells - 1;
    menuptr_select(to, false);
}

static volatile int g_last_dev = -1;  // the device a button was last pressed on: 0 controller, 1 keyboard and mouse
void host_input_event(const SDL_Event *e) {
    if (e->type == SDL_EVENT_KEY_DOWN && !e->key.repeat) {
        if (config_live_pause_key() && (int)e->key.scancode == config_live_pause_key()) { pause_toggle(); return; }
        if (pause_wanted() && (e->key.scancode == SDL_SCANCODE_ESCAPE || e->key.scancode == SDL_SCANCODE_RETURN || e->key.scancode == SDL_SCANCODE_KP_ENTER) && pause_resume()) return;
    }

    if (e->type == SDL_EVENT_GAMEPAD_BUTTON_DOWN) g_last_dev = 0, pad_pressed(e->gbutton.which);
    else if ((e->type == SDL_EVENT_KEY_DOWN && !e->key.repeat) || e->type == SDL_EVENT_MOUSE_BUTTON_DOWN) g_last_dev = 1;
    if (e->type == SDL_EVENT_KEY_DOWN || e->type == SDL_EVENT_KEY_UP) {
        if (e->key.scancode < SDL_SCANCODE_COUNT) ui_keys[e->key.scancode] = e->type == SDL_EVENT_KEY_DOWN;
    } else if (e->type == SDL_EVENT_MOUSE_BUTTON_DOWN) ui_mouse |= 1u << e->button.button;
    else if (e->type == SDL_EVENT_MOUSE_BUTTON_UP) ui_mouse &= ~(1u << e->button.button);
    else if (e->type == SDL_EVENT_MOUSE_WHEEL && e->wheel.integer_y) ui_wheel_until[e->wheel.integer_y > 0 ? 0 : 1] = plat_now_ns() + 150000000ull;
    else if (e->type == SDL_EVENT_WINDOW_FOCUS_LOST) memset(ui_keys, 0, sizeof ui_keys), ui_mouse = 0;
    mods_mouse_event(e);  // (the mouse for mods: every event, whoever takes it)
    mods_key_event(e);
    if (e->type == SDL_EVENT_FINGER_UP && textinput_active()) textinput_tap();  // (the screen keyboard, if hidden)
    if (e->type==SDL_EVENT_FINGER_DOWN && pause_held() && !overlay_menu_open() &&
        e->tfinger.x>.25f && e->tfinger.x<.75f && e->tfinger.y>.40f && e->tfinger.y<.60f && pause_resume()) return;
    if (e->type == SDL_EVENT_FINGER_DOWN || e->type == SDL_EVENT_FINGER_UP ||
        e->type == SDL_EVENT_FINGER_MOTION || e->type == SDL_EVENT_FINGER_CANCELED) {
        int phase = e->type == SDL_EVENT_FINGER_DOWN ? TOUCH_PHASE_DOWN :
                    e->type == SDL_EVENT_FINGER_MOTION ? TOUCH_PHASE_MOVE : TOUCH_PHASE_UP;
        SDL_Window *win = ui_window();
        int w = 0, h = 0;
        if (win) SDL_GetWindowSize(win, &w, &h);
        touch_track_event(TOUCH_SRC_TOUCH, (int)e->tfinger.fingerID, phase, e->tfinger.x, e->tfinger.y,
                          h > 0 ? (float)w / h : 16.f / 9.f);
    }
    if (touch_event(e)) return;  // (fingers: the touch controls, or the settings menu's mouse: runtime/touch.cpp)
    if (overlay_event(e)) return;  // (Forge's menu open: keyboard and mouse are its)
    if (chat_mouse(e)) return;  // (typing a line of chat: the mouse drags its box)
    if (textinput_event(e)) return;  // (typing into a text entry: not controller buttons)
    switch (e->type) {
    case SDL_EVENT_KEY_DOWN: case SDL_EVENT_KEY_UP:
        if (e->key.scancode < SDL_SCANCODE_COUNT) keys[e->key.scancode] = e->type == SDL_EVENT_KEY_DOWN;
        if (e->type == SDL_EVENT_KEY_DOWN && !e->key.repeat) g_last_dev = 1;
        if (e->type == SDL_EVENT_KEY_DOWN && !e->key.repeat) {  // F12: screenshot, Shift+F12: 8 consecutive frames (run\shots\), F11: windowed <-> full screen
            static int nshot;
            uint64_t t = (uint64_t)time(NULL);
            if ((e->key.scancode == SDL_SCANCODE_RETURN || e->key.scancode == SDL_SCANCODE_KP_ENTER) && (e->key.mod & SDL_KMOD_ALT)) {
                keys[e->key.scancode] = false;  // (Alt+Enter: windowed <-> full screen, not a button press)
                keys[SDL_SCANCODE_LALT] = keys[SDL_SCANCODE_RALT] = false;
                ui_toggle_fullscreen();
            } else if ((int)e->key.scancode == config_live_chat_key() && config_live_chat_key()) {
                keys[e->key.scancode] = false;
                chat_open();  // (a line to type, sent as chat: runtime/hle/chat.c)
            } else if (e->key.scancode == SDL_SCANCODE_ESCAPE) {
                if (mouse_grab || mouse_captured) LOG("[input] mouse released\n");
                mouse_grab = false, mouse_released = true;
            } else if (e->key.scancode == SDL_SCANCODE_F12 && !(e->key.mod & SDL_KMOD_SHIFT))
                snprintf(g_shot_request, sizeof g_shot_request, "shots/shot_%llu_%d.png", (unsigned long long)t, nshot++);
            else if (e->key.scancode == SDL_SCANCODE_F11) {
                ui_toggle_fullscreen();
            } else if (e->key.scancode == SDL_SCANCODE_F12) {
                snprintf(g_burst_name, sizeof g_burst_name, "burst_%llu_%d", (unsigned long long)t, nshot++);
                g_burst_index = 0;
                g_burst_left = 8;
            } else if (e->key.scancode == SDL_SCANCODE_F10) {
                g_dump_request = 2;  // (debug) every render pass of the next 2 frames, as "dump 2"
            } else if (e->key.scancode == SDL_SCANCODE_F7) {  // MSAA off / 2x / 4x / 8x (to compare; the settings set it)
                void vk_cycle_msaa(void);
                vk_cycle_msaa();
            } else if (e->key.scancode == SDL_SCANCODE_F8) {  // (debug) shadow-pass scissors: as set / none / mirrored
                extern volatile int g_shadow_scissor_mode;
                g_shadow_scissor_mode = (g_shadow_scissor_mode + 1) % 3;
                LOG("[input] F8: shadow scissor mode %d\n", g_shadow_scissor_mode);
            } else if (e->key.scancode == SDL_SCANCODE_F9) {  // (debug) colour clears: vkCmdClearAttachments <-> draws
                extern volatile int g_clear_draw;
                g_clear_draw = g_clear_draw > 0 ? 0 : 1;
                LOG("[input] F9: colour clears as %s\n", g_clear_draw ? "draws" : "vkCmdClearAttachments");
            }
        }
        break;
    case SDL_EVENT_MOUSE_MOTION:
        // (only a captured mouse: the hunt camera's counts, elsewhere the right stick. A free pointer moves nothing: the
        // game's menus can't be pointed at, so a pointer passing over the window must not turn the stick; a menu whose rows
        // are known is the exception: it selects the row under it)
        if (mouse_captured) mouse_dx += e->motion.xrel, mouse_dy += e->motion.yrel;
        else if (menu_ptr) menu_ptr_move(e->motion.x, e->motion.y);
        break;
    case SDL_EVENT_MOUSE_WHEEL: {  // (what [Keybinds] says: by default the item bar)
        int n = wheel_notches(e);
        if (mouse_captured && n) wheel_turn(n);
        else if (menu_ptr && n) menu_ptr_wheel(n);
        break;
    }
    case SDL_EVENT_MOUSE_BUTTON_DOWN: case SDL_EVENT_MOUSE_BUTTON_UP: {
        int btn = e->button.button;
        if (btn < 1 || btn > SDL_BUTTON_X2) break;
        if (e->button.down) g_last_dev = 1;
        if (!e->button.down) {
            mouse_held &= ~(1u << btn);
            if (btn == SDL_BUTTON_LEFT) menu_ptr_drag = false;
        } else if (host_input_mouse_free()) {
            break;  // (a mod's free pointer: the click is the mod's only)
        } else if (menu_ptr && !mouse_captured) {
            menu_ptr_click(btn, e->button.x, e->button.y, e->button.clicks);  // (the menu's: not a capture, not a button)
        } else if (!mouse_captured && !mouse_no_capture) {  // (the click that captures the mouse is not a button press)
            if (!mouse_grab) LOG("[input] capturing the mouse\n");
            mouse_grab = true, mouse_released = false;
        } else {
            mouse_held |= 1u << btn;
        }
        break;
    }
    case SDL_EVENT_WINDOW_FOCUS_LOST:
        menuptr_mix_cancel();
        memset(keys, 0, sizeof keys);
        mouse_held = 0, mouse_grab = false, mouse_released = true;
        config_window_focus(false);  // ([Audio] MuteInBackground)
        if (config_editable().mute_in_background) LOG("[input] window in the background: sound muted\n");
        break;
    case SDL_EVENT_WINDOW_FOCUS_GAINED:
        config_window_focus(true);
        if (config_editable().mute_in_background) LOG("[input] window focused: sound back\n");
        break;
    case SDL_EVENT_GAMEPAD_ADDED:
        open_pad(e->gdevice.which);
        break;
    case SDL_EVENT_JOYSTICK_ADDED:  // (also sent for gamepads, before their GAMEPAD_ADDED: joystick_seen skips those)
        joystick_seen(e->jdevice.which);
        break;
    case SDL_EVENT_GAMEPAD_REMOVED:
        close_pad(e->gdevice.which);
        break;
    case SDL_EVENT_GAMEPAD_REMAPPED: {  // (the player mapped it: runtime/padmap.c)
        int i = find_pad(e->gdevice.which);
        if (i >= 0) pads[i].real |= padmap_custom(e->gdevice.which);
        break;
    }
    }
}

static int32_t clamp_axis(int v) { return v < -32767 ? -32767 : v > 32767 ? 32767 : v; }

// Capture or release the mouse as wanted, and give its movement to the hunt camera or the right stick.
void host_input_mouse_status(void) {
    LOG("[mouse] hunt camera %d, hunt menu %d, captured %d, grab %d, released %d\n", mousecam_active(),
        input_view_hunt_menu_open(), mouse_captured, mouse_grab, mouse_released);
    MenuGeom g;
    float m[4] = {0};
    bool mapped = menuptr_screen_map(m);
    if (menuptr_geometry(&g))
        LOG("[mouse] menu %08x: cell %d of %d, %d columns, pages %d; first %.0f,%.0f %.0fx%.0f step %+.0f,%+.0f column %+.0f,%+.0f; "
            "pointer mode %d; map %s %.3f %+.1f %.3f %+.1f\n", g.lr, menuptr_row(), menuptr_rows(), menuptr_cols(), menuptr_pages(), g.x,
            g.y, g.w, g.h, g.dx, g.dy, g.cdx, g.cdy, menu_ptr, mapped ? "renderer" : "none", m[0], m[1], m[2], m[3]);
    else LOG("[mouse] no menu for the pointer (slider %d), pointer mode %d\n", menuptr_slider_open(), menu_ptr);
}

static void mouse_update(int *rx, int *ry) {
    // (Forge's menu, the chat box, a mod's free pointer: the pointer is theirs)
    // A click captures the mouse anywhere and Esc lets it go (MouseCapture = Click, the default). With MouseCapture = Hunt
    // it is also captured by itself while the hunt camera is the mouse's, and let go again when that camera stops (the
    // hunt's pause menu, a cutscene, the hunt over) unless a click captured it.
    static uint64_t cam_seen_ns;
    uint64_t now0 = plat_now_ns();
    if (mousecam_active()) cam_seen_ns = now0;
    else if (mouse_released && now0 - cam_seen_ns > 500000000ull) mouse_released = false;  // (the hunt is over)
    bool hunt = mousecam_active() || now0 - cam_seen_ns < 400000000ull;
    if (!hunt) input_view_hunt_menu_reset();  // (a new hunt starts with no menu)
    bool hunt_menu = hunt && input_view_hunt_menu_open();  // the hunt's pause menu: no automatic capture meanwhile
    bool auto_cap = config_live_mouse_capture() == MOUSE_CAPTURE_HUNT && mousecam_active() && !hunt_menu && !mouse_released && !mouse_no_capture;
    if (auto_cap && !mouse_captured && !mouse_grab) LOG("[input] capturing the mouse (a hunt)\n");
    // A menu whose rows are known: the mouse is let go while it is open (menu_ptr), and in a hunt also while a screen it
    // opened is (Quest Info, the pouch...: the hunt's pause handler is still stopped; a right click is Cancel there). A mouse
    // that was captured as the menu opened is the one in use: the pointer is put on the selected row and shown;
    // otherwise it shows once it moves.
    static bool menu_tree;
    if (menuptr_open()) menu_tree = true;
    else if (!input_view_hunt_menu_open()) menu_tree = false;
    bool menu = menu_tree && !overlay_menu_open() && !chat_active() && !host_input_mouse_free();
    if (menu && !menu_ptr) menu_ptr_live = menu_ptr_warp = mouse_captured, menu_ptr_hover = MENUPTR_NONE;
    if (!menu) menu_ptr_live = menu_ptr_warp = false;
    menu_ptr = menu;
    bool want = (mouse_grab || auto_cap) && !menu && !overlay_menu_open() && !chat_active() && !host_input_mouse_free();
    SDL_Window *w = ui_window();
    if (want != mouse_captured && w) {
        if (SDL_SetWindowRelativeMouseMode(w, want) || !want) {
            mouse_captured = want;
        } else {
            LOG("[input] mouse capture failed: %s (no mouse look; clicks are buttons)\n", SDL_GetError());
            mouse_grab = false, mouse_no_capture = true;
        }
        mouse_dx = mouse_dy = 0;
    }
    if (menu_ptr_warp && !mouse_captured && w) {
        int row = menuptr_row();
        float x, y, left, top, sx, sy;
        MenuGeom g;
        menuptr_row_centre(row < 0 ? 0 : row, &x, &y);
        // (a menu with no cells - Skin Tone's slider - leaves the pointer where it was)
        if (menuptr_geometry(&g) && menu_ptr_geometry(w, &left, &top, &sx, &sy)) SDL_WarpMouseInWindow(w, left + x * sx, top + y * sy);
        menu_ptr_warp = false;
    }
    // (full screen hides the pointer: shown while the chat box can be dragged, a mod has the mouse free or the pause
    // menu's pointer is in use)
    static bool pointer_shown;
    bool show = chat_active() || host_input_mouse_free() || (menu_ptr && menu_ptr_live);
    if (show != pointer_shown && w) {
        pointer_shown = show;
        if (show) SDL_ShowCursor();
        else if ((SDL_GetWindowFlags(w) & SDL_WINDOW_FULLSCREEN) && !overlay_menu_open()) SDL_HideCursor();
    }
    static uint64_t last;
    static float vx, vy;  // the speed, smoothed: counts a second
    uint64_t now = plat_now_ns();
    float dt = last ? (float)(now - last) * 1e-9f : 0.0f;
    last = now;
    if (dt > 0.1f) dt = 0.1f;
    if (now < test_until) {
        mouse_dx += test_vx * dt, mouse_dy += test_vy * dt;
        SDL_LockSpinlock(&mods_lock);  // (mods see it too)
        mods_mouse.dx += test_vx * dt, mods_mouse.dy += test_vy * dt;
        SDL_UnlockSpinlock(&mods_lock);
    }
    if (mousecam_active()) {  // (the hunt camera turns by the counts themselves)
        if (mouse_dx != 0 || mouse_dy != 0) mousecam_add(mouse_dx, mouse_dy);
        mouse_dx = mouse_dy = vx = vy = 0;
        return;
    }
    if (dt > 0.0f) {
        float a = 1.0f - expf(-dt / MOUSE_SMOOTH_S);
        vx += (mouse_dx / dt - vx) * a, vy += (mouse_dy / dt - vy) * a;
    }
    mouse_dx = mouse_dy = 0;
    if (!mouse_captured && now >= test_until) vx = vy = 0;  // (let go while moving: the stick stops at once)
    float s = config_live_mouse_sensitivity() / MOUSE_FULL_SPEED;
    float x = vx * s, y = -vy * s;  // (the mouse's y is down, the stick's up)
    float m = sqrtf(x * x + y * y);
    if (m < 0.02f) return;
    float t = (MOUSE_DEADZONE + (1.0f - MOUSE_DEADZONE) * (m > 1.0f ? 1.0f : m)) / m;
    *rx += (int)(x * t * 32767.0f), *ry += (int)(y * t * 32767.0f);
}

// The game's rumble (input_rumble) to the controller. It starts and stops at once; in between a new strength goes out
// only when a motor moved by RUMBLE_STEP, at most every RUMBLE_CHANGE_NS (twice that on a wireless controller). The
// game sends a value every 5 ms and a roar's changes nearly every time, while each new strength is an output report
// that SDL's rumble thread writes holding the controller (HIDAPI: DualSense, DualShock 4...): its input is not read
// meanwhile, and a Bluetooth write is slow. A new strength every 16 ms left the sticks stale and lost button presses
// for the whole roar. Renewed while it lasts with the strength last sent (SDL sends no report for the same strength:
// only its stop time moves).
#define RUMBLE_STEP 0x0C00            // (of 0xFFFF: ~5%; the DualSense's motors take 8 bits)
#define RUMBLE_CHANGE_NS 50000000ull
static void rumble_update(void) {
    static uint32_t sent, peak, sends;
    static uint64_t sent_ns, on_ns;
    static SDL_Gamepad *sent_pad;
    static bool wireless;
    uint32_t v = input_rumble();
    haptics_rumble(v);
    unsigned percent = config_live_vibration_strength();
    v = (haptics_scale(v >> 16, percent, 65535) << 16) |
        haptics_scale(v & 0xffff, percent, 65535);
    uint64_t now = plat_now_ns();
    if (v && !on_ns) on_ns = now, peak = 0, sends = 0;  // (the log: each rumble's length, strongest motor values, reports)
    if (v) peak = ((v >> 16) > (peak >> 16) ? v & 0xFFFF0000u : peak & 0xFFFF0000u) | ((v & 0xFFFF) > (peak & 0xFFFF) ? v & 0xFFFF : peak & 0xFFFF);
    if (!v && on_ns) {
        LOG("[input] rumble %.0f ms, low %u high %u, %u strength(s) sent%s\n", (now - on_ns) / 1e6, peak >> 16, peak & 0xFFFF,
            sends, pad ? (wireless ? " (wireless)" : "") : " (no controller)");
        on_ns = 0;
    }
    if (haptics_gamepad_update(pad)) {
        sent = 0;  // Refresh native rumble after the custom waveform.
        return;
    }
    if (!pad) { sent_pad = NULL; return; }
    if (pad != sent_pad)
        sent = 0, sent_pad = pad, wireless = SDL_GetGamepadConnectionState(pad) == SDL_JOYSTICK_CONNECTION_WIRELESS;
    bool change;
    if (!v || !sent) {
        change = v != sent;  // (start, stop)
    } else {
        int dl = abs((int)(v >> 16) - (int)(sent >> 16)), dh = abs((int)(v & 0xFFFF) - (int)(sent & 0xFFFF));
        change = (dl >= RUMBLE_STEP || dh >= RUMBLE_STEP) && now - sent_ns >= RUMBLE_CHANGE_NS * (wireless ? 2 : 1);
    }
    bool renew = v && now - sent_ns >= 100000000ull;
    if (!change && !renew) return;
    uint32_t out = change ? v : sent;
    SDL_RumbleGamepad(pad, (Uint16)(out >> 16), (Uint16)out, out ? 200 : 0);
    if (change && v) sends++;
    sent = out, sent_ns = now;
}

// ---- game actions (runtime/actions.h): the host's keys, mouse and controller as the sampler asks for them
static const SDL_GamepadButton face_sdl[4] = {SDL_GAMEPAD_BUTTON_SOUTH, SDL_GAMEPAD_BUTTON_EAST, SDL_GAMEPAD_BUTTON_WEST,
                                              SDL_GAMEPAD_BUTTON_NORTH};
// The Switch button the controller's face button at a position presses (the settings' FaceButtons; as the loop in
// host_input_update does)
static int face_switch_button(int i) {
    static const int switch_at[4] = {BTN_B, BTN_A, BTN_Y, BTN_X}, xbox_at[4] = {BTN_A, BTN_B, BTN_X, BTN_Y};
    if (config_live_face_buttons() == FACE_LABEL && pad) {
        switch (SDL_GetGamepadButtonLabel(pad, face_sdl[i])) {
        case SDL_GAMEPAD_BUTTON_LABEL_A: return BTN_A;
        case SDL_GAMEPAD_BUTTON_LABEL_B: return BTN_B;
        case SDL_GAMEPAD_BUTTON_LABEL_X: return BTN_X;
        case SDL_GAMEPAD_BUTTON_LABEL_Y: return BTN_Y;
        default: return xbox_at[i];
        }
    }
    return switch_at[i];
}
static bool act_phys_held(void *user, int code) {
    (void)user;
    if (code > 0 && code < SDL_SCANCODE_COUNT) return keys[code];
    if (code > KEY_MOUSE && code <= KEY_MOUSE + SDL_BUTTON_X2) return mouse_held >> (code - KEY_MOUSE) & 1;
    if (code == KEY_WHEEL_UP || code == KEY_WHEEL_DOWN) {
        uint64_t now = plat_now_ns();
        return now < wheel_until[code - KEY_WHEEL_UP] || now < act_wheel_until[code - KEY_WHEEL_UP];
    }
    if (code >= ACT_PAD && code < ACT_PAD + 0x80 && pad) {
        if (code == ACT_PAD_LT) return SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFT_TRIGGER) > 8000;
        if (code == ACT_PAD_RT) return SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER) > 8000;
        return SDL_GetGamepadButton(pad, (SDL_GamepadButton)(code - ACT_PAD));
    }
    return false;
}
// What Tier 0 reads for a Switch button: the controller's buttons (dev 0), the [Keybinds] keys and buttons (dev 1)
static int act_sw_sources(void *user, int btn, int dev, int *out, int max) {
    (void)user;
    int n = 0;
    if (dev == 0) {
        static const int codes[PAD_ACTIONS] = {0,0,0,0,
            ACT_PAD+SDL_GAMEPAD_BUTTON_BACK, ACT_PAD+SDL_GAMEPAD_BUTTON_GUIDE, ACT_PAD+SDL_GAMEPAD_BUTTON_START,
            ACT_PAD+SDL_GAMEPAD_BUTTON_LEFT_STICK, ACT_PAD+SDL_GAMEPAD_BUTTON_RIGHT_STICK,
            ACT_PAD+SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, ACT_PAD+SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER,
            ACT_PAD+SDL_GAMEPAD_BUTTON_DPAD_UP, ACT_PAD+SDL_GAMEPAD_BUTTON_DPAD_DOWN,
            ACT_PAD+SDL_GAMEPAD_BUTTON_DPAD_LEFT, ACT_PAD+SDL_GAMEPAD_BUTTON_DPAD_RIGHT, ACT_PAD_LT, ACT_PAD_RT};
        for (int a=0; a<PAD_ACTIONS && n<max; a++) {
            if (pad_action_btn[a] != btn) continue;
            for (int k=0; k<PAD_SLOTS && n<max; k++) {
                int src=config_live_pad(a,k);
                if (src<0 || src>=PAD_ACTIONS) continue;
                if (src<4) {
                    for (int f=0; f<4 && n<max; f++)
                        if (face_btn_at(pad,f)==pad_action_btn[src]) out[n++]=ACT_PAD+face_pos[f];
                } else out[n++]=codes[src];
            }
        }
    } else {
        for (int i = 0; i < BINDS; i++)
            if (bind_buttons[i] == btn)
                for (int k = 0; k < BIND_KEYS && n < max; k++)
                    if (config_live_bind(i, k) > 0) out[n++] = config_live_bind(i, k);
    }
    return n;
}
// The settings menu is choosing a controller input for a game action (settings_panel_pad_capture): the next button or
// trigger that goes down goes to it. What is down as the choice starts (the press that opened it, a trigger that rests
// half way) does not count until it was let go.
static const int pad_capture_codes[] = {ACT_PAD + SDL_GAMEPAD_BUTTON_SOUTH, ACT_PAD + SDL_GAMEPAD_BUTTON_EAST,
                                        ACT_PAD + SDL_GAMEPAD_BUTTON_WEST, ACT_PAD + SDL_GAMEPAD_BUTTON_NORTH,
                                        ACT_PAD + SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, ACT_PAD + SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER,
                                        ACT_PAD_LT, ACT_PAD_RT, ACT_PAD + SDL_GAMEPAD_BUTTON_LEFT_STICK,
                                        ACT_PAD + SDL_GAMEPAD_BUTTON_RIGHT_STICK, ACT_PAD + SDL_GAMEPAD_BUTTON_DPAD_UP,
                                        ACT_PAD + SDL_GAMEPAD_BUTTON_DPAD_DOWN, ACT_PAD + SDL_GAMEPAD_BUTTON_DPAD_LEFT,
                                        ACT_PAD + SDL_GAMEPAD_BUTTON_DPAD_RIGHT, ACT_PAD + SDL_GAMEPAD_BUTTON_START,
                                        ACT_PAD + SDL_GAMEPAD_BUTTON_BACK};
#define PAD_CAPTURE_N ((int)(sizeof pad_capture_codes / sizeof *pad_capture_codes))
static bool pad_any_held(void) {
    for (int i = 0; i < PAD_CAPTURE_N; i++)
        if (act_phys_held(NULL, pad_capture_codes[i])) return true;
    return false;
}
static int pad_capture_poll(bool capturing) {
    static bool was[PAD_CAPTURE_N], started;
    if (!capturing) return started = false, 0;
    int pressed = 0;
    for (int i = 0; i < PAD_CAPTURE_N; i++) {
        bool held = act_phys_held(NULL, pad_capture_codes[i]);
        if (started && held && !was[i] && !pressed) pressed = pad_capture_codes[i];
        was[i] = held;
    }
    started = true;
    return pressed;
}

// For the settings menu's Game actions screen: which scheme to show first, and what Tier 0 reads for a Switch button
int host_input_last_device(void) { return g_last_dev >= 0 ? g_last_dev : pad ? 0 : 1; }
int host_input_sw_sources(int btn, int dev, int *out, int max) { return act_sw_sources(NULL, btn, dev, out, max); }
// The inputs that are down right now, for the settings menu's drawing of the controller or the keyboard (it lights them):
// SDL scancodes, KEY_MOUSE + button, the wheel while a notch is a press, and ACT_PAD + the controller's buttons
int host_input_held(int *out, int max) {
    int n = 0;
    static const int pad_codes[] = {
        ACT_PAD + SDL_GAMEPAD_BUTTON_SOUTH, ACT_PAD + SDL_GAMEPAD_BUTTON_EAST, ACT_PAD + SDL_GAMEPAD_BUTTON_WEST,
        ACT_PAD + SDL_GAMEPAD_BUTTON_NORTH, ACT_PAD + SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, ACT_PAD + SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER,
        ACT_PAD_LT, ACT_PAD_RT, ACT_PAD + SDL_GAMEPAD_BUTTON_LEFT_STICK, ACT_PAD + SDL_GAMEPAD_BUTTON_RIGHT_STICK,
        ACT_PAD + SDL_GAMEPAD_BUTTON_DPAD_UP, ACT_PAD + SDL_GAMEPAD_BUTTON_DPAD_DOWN, ACT_PAD + SDL_GAMEPAD_BUTTON_DPAD_LEFT,
        ACT_PAD + SDL_GAMEPAD_BUTTON_DPAD_RIGHT, ACT_PAD + SDL_GAMEPAD_BUTTON_START, ACT_PAD + SDL_GAMEPAD_BUTTON_BACK};
    for (int i = 0; i < (int)(sizeof pad_codes / sizeof *pad_codes) && n < max; i++)
        if (act_phys_held(NULL, pad_codes[i])) out[n++] = pad_codes[i];
    for (int sc = 1; sc < SDL_SCANCODE_COUNT && n < max; sc++)
        if (ui_keys[sc]) out[n++] = sc;
    for (int b = 1; b <= SDL_BUTTON_X2 && n < max; b++)
        if (ui_mouse >> b & 1) out[n++] = KEY_MOUSE + b;
    for (int w = 0; w < 2 && n < max; w++)
        if (plat_now_ns() < ui_wheel_until[w]) out[n++] = KEY_WHEEL_UP + w;
    return n;
}

static bool mix_input_cancel(uint64_t b, int lx, int ly, int rx, int ry, bool menu, bool typing) {
    const uint64_t navigation = B(BTN_B) | B(BTN_LEFT) | B(BTN_UP) | B(BTN_RIGHT) | B(BTN_DOWN) |
                                B(BTN_L) | B(BTN_R) | B(BTN_ZL) | B(BTN_ZR) | B(BTN_PLUS) | B(BTN_MINUS);
    return menu || typing || chat_active() || padmap_active() || ui_window_away() || (b & navigation) ||
           abs(lx) > 12000 || abs(ly) > 12000 || abs(rx) > 12000 || abs(ry) > 12000;
}

static uint64_t act_update(uint64_t b, uint64_t script_b, bool suppress, bool mix_cancel) {
    ActSnap s;
    memset(&s, 0, sizeof s);
    if (act_enabled()) {
        act_wheel_step();
        ActHost h = {NULL, act_phys_held, act_sw_sources, b, script_b, suppress, input_view_dash_zr(), g_present_count};
        act_sample(&h, &s);
        if (act_profile()->menus && (s.pulse[0] >> ACT_MENU_CONFIRM & 1)) g_a_pressed_ns = plat_now_ns();  // (a cutscene's skip)
        if (test_ptr.valid) s.ptr_x = test_ptr.x, s.ptr_y = test_ptr.y, s.ptr_down = test_ptr.down, s.ptr_valid = true;
        if (act_profile()->menus) {
            int weapon = input_view_weapon(), variant = weapon >= 0 && weapon < ACT_WEAPONS ? weapon + 1 : 0;
            const uint64_t navigation = (1ull << ACT_MENU_CANCEL) | (1ull << ACT_MENU_UP) | (1ull << ACT_MENU_DOWN) |
                                        (1ull << ACT_MENU_LEFT) | (1ull << ACT_MENU_RIGHT) | (1ull << ACT_MENU_TAB_L) |
                                        (1ull << ACT_MENU_TAB_R) | (1ull << ACT_MENU_PAGE_L) | (1ull << ACT_MENU_PAGE_R) |
                                        (1ull << ACT_MENU_PLUS) | (1ull << ACT_MENU_MINUS);
            mix_cancel |= ((s.hold[variant] | s.pulse[variant]) & navigation) != 0;
        }
    }
    // Keep these holds separate from queued presses and real action edges, including their cancellation checks.
    uint64_t mix_b = menuptr_mix_buttons(suppress || mix_cancel);
    b |= mix_b;
    for (int variant = 0; variant < ACT_VARS; ++variant) {
        if (mix_b & B(BTN_A)) s.hold[variant] |= 1ull << ACT_MENU_CONFIRM;
        if (mix_b & B(BTN_B)) s.hold[variant] |= 1ull << ACT_MENU_CANCEL;
    }
    // Action bindings have their own physical-source sampling; clearing the
    // Switch R bit alone does not suppress a separately bound Dash action.
    if (hudbar_run_interrupt_active()) {
        for (int v = 0; v < ACT_VARS; ++v) {
            s.hold[v] &= ~(1ull << ACT_DASH);
            s.pulse[v] &= ~(1ull << ACT_DASH);
        }
        b &= ~B(BTN_R);
    }
    input_act_stage(&s);
    return b;
}

#define GAME_STICK_DEADZONE 0.395f
static void stick_deadzone(int *x, int *y, int percent) {
    float fx = (float)*x / 32767.0f, fy = (float)*y / 32767.0f, d = (float)percent / 100.0f;
    float m = sqrtf(fx * fx + fy * fy);
    if (m <= d || m <= 0.0f) {
        *x = *y = 0;
        return;
    }
    float tilt = GAME_STICK_DEADZONE + (1.0f - GAME_STICK_DEADZONE) * ((m > 1.0f ? 1.0f : m) - d) / (1.0f - d);
    *x = (int)lrintf(fx / m * tilt * 32767.0f), *y = (int)lrintf(fy / m * tilt * 32767.0f);
}

static void choose_controller747(void) {
    char choice[160], guid[33];
    config_live_controller747(choice, sizeof choice);
    if (!*choice) {
        if (!pad && npads) pad = pads[0].pad;
        return;
    }
    SDL_Gamepad *chosen = NULL;
    for (int i = 0; i < npads; ++i) {
        SDL_Gamepad *candidate = pads[i].pad;
        SDL_GUIDToString(SDL_GetGamepadGUIDForID(SDL_GetGamepadID(candidate)), guid, sizeof guid);
        if (!strcmp(guid, choice)) {
            chosen = candidate;
            if (candidate == pad) break;
        }
    }
    pad = chosen;
}

void host_input_update(void) {
    choose_controller747();
    const bool *keys747 = SDL_GetKeyboardState(NULL);
    unsigned directions747 = 0;
    if (keys747 && (keys747[SDL_SCANCODE_LALT] || keys747[SDL_SCANCODE_RALT]) &&
        !overlay_menu_open() && !textinput_active() && !chat_active())
        directions747 = keys747[SDL_SCANCODE_LEFT] | (keys747[SDL_SCANCODE_RIGHT] << 1) |
                        (keys747[SDL_SCANCODE_UP] << 2) | (keys747[SDL_SCANCODE_DOWN] << 3);
    extern void mousecam_keys747(unsigned keys);
    mousecam_keys747(directions747);
    if (nscript < 0) script_parse(), padmap_init();
    padmap_poll();
    rumble_update();
    if (menuptr_take_confirm()) host_input_press("A", 12);  // (a menu's row clicked and now selected)
    {   // (a menu that runs its cursor only on a press: a short Down makes it run, and the jump or page goes with it; one
        // whose cursor never runs - a prompt: a step toward the cell, given time to show before the next)
        static uint64_t nudged, wait_ns = 60000000ull;
        uint64_t now = plat_now_ns();
        bool nudge;
        const char *key = now - nudged > wait_ns ? menuptr_nudge_key(&nudge) : NULL;
        if (key) {
            host_input_press(key, nudge ? 3 : 6), nudged = now, wait_ns = nudge ? 60000000ull : 200000000ull;
            if (nudge) menuptr_nudged();
        }
    }
    control_poll();
    textinput_update();
    uint64_t b = 0;
    int lx = 0, ly = 0, rx = 0, ry = 0;
    static bool typing;
    if (textinput_active() != typing) {
        typing = !typing;
        memset(keys, 0, sizeof keys);  // (keys held when the entry opened are typing now, or released)
    }

    for (int i = 0; i < BINDS; i++)
        if (bind_buttons[i] >= 0 && bind_held(i, true)) b |= B(bind_buttons[i]);
    static bool item_held[2];  // ItemLeft / ItemRight's keys and buttons: a press turns the item bar once
    for (int i = 0; i < 2; i++) {  // (their wheel notches turn it in wheel_turn)
        bool held = bind_held(BIND_ITEM_LEFT + i, false);
        if (held && !item_held[i]) itembar_scroll(i ? 1 : -1, "key");
        item_held[i] = held;
    }
    int kx = bind_held(BIND_MOVE_RIGHT, true) - bind_held(BIND_MOVE_LEFT, true);
    int ky = bind_held(BIND_MOVE_UP, true) - bind_held(BIND_MOVE_DOWN, true);
    int k = bind_held(BIND_WALK, true) ? 16000 : 32767;
    if (kx && ky) k = k * 7071 / 10000;  // diagonals: same length as straight
    lx += kx * k, ly += ky * k;
    float tdx = 0, tdy = 0;  // (the touch controls: buttons, the stick, and a drag that turns the camera as the mouse)
    uint64_t touch_b = touch_input(real_pad_connected(), typing, &b, &lx, &ly, &rx, &ry, &tdx, &tdy);  // (a real controller open hides them)
    int art_rx = 0, art_ry = 0;
    touch_art_axes(&art_rx, &art_ry);  // (Hunter Art stick pulses are game input, not the player turning the camera)
    // Touch look always uses camera angles, never the control-type-dependent right-stick fallback.
    if (tdx != 0 || tdy != 0) mousecam_add(tdx, tdy);
    bool mouse_moved = mouse_dx != 0 || mouse_dy != 0 || tdx != 0 || tdy != 0;  // manual look pauses lock-on
    mouse_update(&rx, &ry);

    if (pad) {
        // combined buttons on the controller's own ([Touch] Combo*Pad): that button is theirs now, not what it was
        static const SDL_GamepadButton pad_of[PADB_COUNT] = {
            SDL_GAMEPAD_BUTTON_INVALID, SDL_GAMEPAD_BUTTON_LEFT_STICK, SDL_GAMEPAD_BUTTON_RIGHT_STICK, SDL_GAMEPAD_BUTTON_BACK,
            SDL_GAMEPAD_BUTTON_GUIDE, SDL_GAMEPAD_BUTTON_MISC1, SDL_GAMEPAD_BUTTON_RIGHT_PADDLE1, SDL_GAMEPAD_BUTTON_LEFT_PADDLE1,
            SDL_GAMEPAD_BUTTON_RIGHT_PADDLE2, SDL_GAMEPAD_BUTTON_LEFT_PADDLE2, SDL_GAMEPAD_BUTTON_TOUCHPAD};
        uint64_t taken = 0;
        int profile = config_live_touch_profile();
        for (int i = 0; i < TOUCH_COMBOS; i++) {
            int on = config_live_touch_combo_pad(profile, i);
            uint32_t combo = config_live_touch_combo(profile, i);
            if (on <= PADB_NONE || on >= PADB_COUNT || !combo) continue;
            taken |= 1ull << pad_of[on];
            if (SDL_GetGamepadButton(pad, pad_of[on])) b |= combo;
        }
        static const struct { SDL_GamepadButton sdl; int btn; } pad_buttons[] = {
            {SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, BTN_L}, {SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, BTN_R},
            {SDL_GAMEPAD_BUTTON_START, BTN_PLUS}, {SDL_GAMEPAD_BUTTON_BACK, BTN_MINUS},
            {SDL_GAMEPAD_BUTTON_DPAD_UP, BTN_UP}, {SDL_GAMEPAD_BUTTON_DPAD_DOWN, BTN_DOWN},
            {SDL_GAMEPAD_BUTTON_DPAD_LEFT, BTN_LEFT}, {SDL_GAMEPAD_BUTTON_DPAD_RIGHT, BTN_RIGHT},
            {SDL_GAMEPAD_BUTTON_LEFT_STICK, BTN_LSTICK}, {SDL_GAMEPAD_BUTTON_RIGHT_STICK, BTN_RSTICK},
        };
        for (unsigned i = 0; i < sizeof pad_buttons / sizeof *pad_buttons; i++)
            if (!(taken >> pad_buttons[i].sdl & 1) && SDL_GetGamepadButton(pad, pad_buttons[i].sdl)) b |= B(pad_buttons[i].btn);
        // face buttons: SDL names them by position (south, east, west, north). Settings FaceButtons: Position = the
        // Switch layout; Label = the letter on the button (PlayStation symbols as an Xbox pad's letters at that place)
        static int old_face_mode = -1;
        static bool wait_face_release;
        int face_mode = config_live_face_buttons();
        if (old_face_mode >= 0 && old_face_mode != face_mode) wait_face_release = true;
        old_face_mode = face_mode;
        bool held_face = false;
        int menu_positions[4] = {1, 0, 3, 2};
        for (int i = 0; i < 4; i++) {
            int btn = face_btn_at(pad, i);
            int semantic = btn == BTN_A ? 0 : btn == BTN_B ? 1 : btn == BTN_X ? 2 : 3;
            menu_positions[semantic] = i;
            bool pressed = SDL_GetGamepadButton(pad, face_pos[i]);
            held_face |= pressed;
            if (pressed && !wait_face_release) b |= B(btn);
        }
        if (!held_face) wait_face_release = false;
        overlay_face_positions(menu_positions);
        if (SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFT_TRIGGER) > 8000) b |= B(BTN_ZL);
        if (SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER) > 8000) b |= B(BTN_ZR);
        // sticks: SDL's y is down; a small dead zone against drift
        int ax[4] = {SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFTX), -SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFTY),
                     SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_RIGHTX), -SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_RIGHTY)};
        for (int i = 0; i < 4; i++)
            if (ax[i] > -3000 && ax[i] < 3000) ax[i] = 0;
        for (int side = 0; side < 2; ++side) {
            int deadzone = config_live_stick_deadzone(side);
            if (deadzone) stick_deadzone(&ax[side * 2], &ax[side * 2 + 1], deadzone);
        }
        lx += ax[0], ly += ax[1], rx += ax[2], ry += ax[3];
        extern bool weapon_prowler_run_allowed(void);
        extern int presence_in_quest(void);
        if (config_live_touch_auto_r() && !typing && !overlay_menu_open() && !padmap_active() &&
            presence_in_quest() && (int64_t)ax[0]*ax[0]+(int64_t)ax[1]*ax[1]>=31000LL*31000 &&
            weapon_prowler_run_allowed())
            touch_b |= B(BTN_R);
        static const char *dbg;  // (MHGU_PAD_DEBUG=1) every raw SDL controller change: finds a button that presses itself
        if (!dbg) dbg = getenv("MHGU_PAD_DEBUG") ? "1" : "";
        if (*dbg) {
            static uint64_t pbtn;
            static int pax[6];
            uint64_t cb = 0;
            for (int i = 0; i < SDL_GAMEPAD_BUTTON_COUNT; i++)
                if (SDL_GetGamepadButton(pad, (SDL_GamepadButton)i)) cb |= 1ull << i;
            int dax[6];
            for (int i = 0; i < SDL_GAMEPAD_AXIS_COUNT; i++) dax[i] = SDL_GetGamepadAxis(pad, (SDL_GamepadAxis)i);
            for (int i = 0; i < SDL_GAMEPAD_BUTTON_COUNT; i++)
                if ((cb ^ pbtn) & (1ull << i))
                    LOG("[paddebug] %s %s\n", SDL_GetGamepadStringForButton((SDL_GamepadButton)i),
                        (cb >> i) & 1 ? "down" : "up");
            pbtn = cb;
            for (int i = 0; i < SDL_GAMEPAD_AXIS_COUNT; i++)
                if (dax[i] != pax[i] && (dax[i] > 500 || dax[i] < -500 || pax[i] > 500 || pax[i] < -500))
                    LOG("[paddebug] axis %s %d\n", SDL_GetGamepadStringForAxis((SDL_GamepadAxis)i), dax[i]);
            for (int i = 0; i < SDL_GAMEPAD_AXIS_COUNT; i++) pax[i] = dax[i];
        }
    } else {
        static bool scanned;  // (controllers present at startup send no ADDED event to a loop that started after them)
        if (!scanned) scanned = true, pick_pad();
    }

    uint64_t frame = g_present_count, script_b = 0;
    // [PadBind]: a bound source key adds its action's Switch bit. The main slot is a replacement: once an action is
    // rebound (or its main slot cleared), its own native key no longer fires it; extra slots are pure ORR triggers on
    // top. The menu and the controller-mapping state hand the pad elsewhere, so skip them there.
    if (pad && !overlay_menu_open() && !padmap_active()) {
        uint64_t remapped = 0;
        for (int a = 0; a < PAD_ACTIONS; a++) {
            int btn = pad_action_btn[a];
            if (btn < 0) continue;
            int k0 = config_live_pad(a, 0);
            // main slot: -1 = cleared (native trigger removed); k0 != a = rebound to another key (native self-key removed)
            if (k0 < 0 || k0 != a) remapped |= B(btn);
        }
        b &= ~remapped;  // rebound actions fire only from their bound sources below, not from the native self-key
        for (int a = 0; a < PAD_ACTIONS; a++) {
            int btn = pad_action_btn[a];
            if (btn < 0) continue;
            for (int slot = 0; slot < PAD_SLOTS; slot++) {
                int k = config_live_pad(a, slot);
                if (k >= 0 && k < PAD_ACTIONS && pad_src_pressed(pad, k)) { b |= B(btn); break; }
            }
        }
    }

    uint64_t hud_pad = 0;
    int hud_rx = 0, hud_ry = 0;
    if (pad && !padmap_active()) {
        static const struct { SDL_GamepadButton source; int button; } hud_buttons[] = {
            {SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, BTN_L},
            {SDL_GAMEPAD_BUTTON_LEFT_STICK, BTN_LSTICK},
            {SDL_GAMEPAD_BUTTON_DPAD_LEFT, BTN_LEFT}, {SDL_GAMEPAD_BUTTON_DPAD_UP, BTN_UP},
            {SDL_GAMEPAD_BUTTON_DPAD_DOWN, BTN_DOWN}, {SDL_GAMEPAD_BUTTON_DPAD_RIGHT, BTN_RIGHT},
        };
        for (unsigned i = 0; i < sizeof hud_buttons / sizeof *hud_buttons; ++i)
            if (SDL_GetGamepadButton(pad, hud_buttons[i].source)) hud_pad |= B(hud_buttons[i].button);
        for (int i=0;i<4;++i) if (SDL_GetGamepadButton(pad,face_pos[i]))
            hud_pad |= B(face_btn_at(pad,i));
        hud_rx = SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_RIGHTX);
        hud_ry = -SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_RIGHTY);
    }
    touch_pad_hud(pad && !padmap_active(), hud_pad, &b, hud_rx, hud_ry, &rx, &ry);
    b |= touch_b; // Physical controller remaps must never clear synthetic touch R or ordered combos.
    if (hudbar_run_interrupt_active()) {
        b &= ~B(BTN_R);
        touch_b &= ~B(BTN_R);
    }
    // The right stick's click in a hunt turns the lock-on on or off (the camera kept on the target, as in the newer
    // games: runtime/touch.cpp); elsewhere it is the game's
    static bool rstick_was;
    bool rstick = (b & B(BTN_RSTICK)) && mousecam_active() && config_live_lock_on();
    if (rstick && !rstick_was) touch_lock_toggle();
    rstick_was = rstick;
    if (rstick) b &= ~B(BTN_RSTICK);
    int64_t look_x = (int64_t)rx - art_rx, look_y = (int64_t)ry - art_ry;
    b |= touch_lock_buttons(b, mouse_moved || look_x * look_x + look_y * look_y > 12000LL * 12000);  // (round: as the game's)

    // [#107] A user Y (keyboard / touch sheathe button / pad face button) uses the CENTRE slot of the self-drawn
    // bar, not the native selected slot. The rising edge is detected here, before scripted steps are ORR'd in, so our
    // own synthetic Y (host_input_press) is never mistaken for a user press. When the centre holds a usable item,
    // drop the user's Y bit and route the use through the existing centre-slot queue; otherwise native Y goes through.
    {
        static bool y_was, y_owned_by_bar;
        bool y_user = (b >> BTN_Y) & 1ull;
        bool y_rising = y_user && !y_was;
        y_was = y_user;
        if (!y_user) y_owned_by_bar = false;
        extern bool weapon_auto_run_allowed(void);
        // Only route Y to the item bar in a confirmed sheathed state.
        if (y_owned_by_bar) {
            // Ownership lasts until release, even if use changes the player's
            // action eligibility. Never leak a held native Y at the tapped slot.
            b &= ~B(BTN_Y);
        } else if (g_touch_bar && weapon_type()==15 && !overlay_menu_open() && !(b & B(BTN_L))) {
            // Prowler native controls: Y sheathes while drawn; only R+Y
            // uses support skills while drawn. Decide on the initial Y edge,
            // so holding the sheathe press cannot turn into a skill afterward.
            const int drawn = weapon_drawn();
            const bool use_center = drawn == 0 || (drawn == 1 && (b & B(BTN_R)));
            if (y_rising && use_center) {
                b &= ~B(BTN_Y);
                touch_prowler_center_use();
                y_owned_by_bar = true;
            }
        } else if (!g_touch_bar || overlay_menu_open() || !weapon_auto_run_allowed()) { /* native Y */ }
        else if (hudbar_use_busy()) {
            // [#120] A use action is still in flight: drop the user's Y bit every frame so it cannot reach
            // the native state machine and interrupt the running action (same lock as the tap-slot path).
            b &= ~B(BTN_Y);
            if (y_user) y_owned_by_bar = true;
        } else if (y_rising) {
            int center = hudbar_center_index();
            if (center >= 0) {
                b &= ~B(BTN_Y);
                y_owned_by_bar = true;
                hudbar_use_slot(center);
                LOG("[hudbar] user Y -> centre slot %d\n", center);
            }
        }
    }

    for (int i = 0; i < nscript; i++) {
        const ScriptStep *st = &script[i];
        if (frame < st->start || frame >= st->start + st->len) continue;
        b |= st->buttons;
        script_b |= st->buttons;
        if (st->stick == 0) lx = st->x, ly = st->y;
        if (st->stick == 1) rx = st->x, ry = st->y;
    }

    // A controller can reach host settings without needing a keyboard.
    static bool settings_chord;
    bool chord = config_menu_chord() && (b & (B(BTN_PLUS) | B(BTN_MINUS))) == (B(BTN_PLUS) | B(BTN_MINUS));
    if (chord && !settings_chord && !typing) overlay_menu_chord();
    if (chord && !typing) settings_chord = true;
    if (settings_chord) {
        // Swallow releases as well: releasing one half must not activate the game's menu.
        if (!(b & (B(BTN_PLUS) | B(BTN_MINUS)))) settings_chord = false;
        b &= ~(B(BTN_PLUS) | B(BTN_MINUS));
    }
    static bool menu, menu_face_release;
    if (overlay_menu_open() != menu) {
        if (menu) menu_face_release = true;
        menu = !menu;
        memset(keys, 0, sizeof keys);  // (keys held as it opened went to the menu: nothing stays pressed)
        mouse_held = 0;
    }
    bool mix_cancel = mix_input_cancel(b, lx, ly, rx, ry, menu, typing);
    if (padmap_active()) b = 0, lx = ly = rx = ry = 0;  // (being mapped: its presses are the mapping's)
    if (menu) {  // Forge's menu has the controller (as in Forge: A activates, B cancels, stick and d-pad move)
        OverlayPad p = {b & B(BTN_A), b & B(BTN_B), b & B(BTN_X), b & B(BTN_Y), b & B(BTN_UP), b & B(BTN_DOWN),
                        b & B(BTN_LEFT), b & B(BTN_RIGHT), b & B(BTN_L), b & B(BTN_R), b & B(BTN_PLUS),
                        b & B(BTN_MINUS), clamp_axis(lx) / 32767.0f, clamp_axis(ly) / 32767.0f};
        static bool swallow;  // the button chosen stays down for a while: it is not a press in the menu either
        bool choosing = settings_panel_pad_capture();
        int chosen = pad_capture_poll(choosing);
        if (chosen) settings_panel_pad(chosen), swallow = true;
        else if (swallow && !pad_any_held()) swallow = false;
        if (choosing || swallow) memset(&p, 0, sizeof p);
        overlay_pad(&p);
        b = 0, lx = ly = rx = ry = 0;
    }

    if (!menu && menu_face_release) {
        const uint64_t face_mask = B(BTN_A) | B(BTN_B) | B(BTN_X) | B(BTN_Y);
        b = menu_release_buttons(b, face_mask, &menu_face_release);
    }
    static uint64_t was;
    uint64_t down = b & ~was;
    was = b;
    // Plus (Start) confirms, B cancels the entry; the game keeps the rest of the controller. Dropping it whole read as a
    // lock-up: with no keyboard on screen (the game's own inline keyboard needs nativeNX/arc/swkbd_eu.arc, which is
    // missing), a pad-only player had no way out - B only reopened the entry. A line of chat (runtime/hle/chat.c)
    // leaves them to the game: it is typed on the keyboard, and B mid-hunt is a dodge, not losing the line.
    if (typing && !chat_active()) {
        if (down & B(BTN_PLUS)) textinput_key(TI_ENTER);
        else if (down & B(BTN_B)) textinput_key(TI_CANCEL);
        b &= ~(B(BTN_PLUS) | B(BTN_B));
    }
    // Touch buttons have no physical source; carry them through action rebinding after the input suppressions.
#ifdef MHGU_DUAL_SCREEN
    if (g_bottom_hud_on) {
        uint64_t untouched = b;
        bottom_hud_touch_input(&b, &rx, &ry);
        script_b |= b & ~untouched;
    }
#endif
    b = act_update(b, script_b | (touch_b & b), menu || (typing && !chat_active()), mix_cancel);
    if (!menu && !typing) b |= touch_buttons_bits();
    input_set(b, clamp_axis(lx), clamp_axis(ly), clamp_axis(rx), clamp_axis(ry));
}

#include "touch_buttons.h"
int host_input_rm_key_take(void) { return SDL_SetAtomicInt(&rm_key, 0); }
const char *host_input_key_name(int code) { return config_key_name(code); }
int host_input_key_code(const char *name) { return config_key_code(name); }

// ---- [Keybinds] rows for Runtime Mods (Forge forge_input_*Keybind parity; P4.3) ------------------------------
static int rm_bind_of(const char *row) {
    const ConfigSetting *s = row ? config_setting(row) : NULL;
    for (int i = 0; s && i < BINDS; i++)
        if (config_bind_setting(i) == s) return i;
    return -1;
}
int host_input_bind_get(const char *row, char *out, int outsz) {
    int b = rm_bind_of(row);
    if (b < 0 || !out || outsz < 2) return b < 0 ? -1 : 0;
    int keys[BIND_KEYS];
    for (int k = 0; k < BIND_KEYS; k++) keys[k] = config_player_bind(b, k);
    config_format_keys(keys, out, (size_t)outsz);
    return 1;
}
int host_input_bind_mod(const char *row, char *out, int outsz) {
    int b = rm_bind_of(row);
    if (b < 0 || !out || outsz < 2) return b < 0 ? -1 : 0;
    if (!config_mod_bound(b)) return 0;
    int keys[BIND_KEYS];
    for (int k = 0; k < BIND_KEYS; k++) keys[k] = config_live_bind(b, k);
    config_format_keys(keys, out, (size_t)outsz);
    return 1;
}
int host_input_bind_set(const char *row, const char *text) {
    int b = rm_bind_of(row);
    if (b < 0) return -1;
    if (!text) { config_mod_bind(b, NULL); return 1; }
    int keys[BIND_KEYS], chat = config_live_chat_key(), pause = config_live_pause_key(), menu = config_live_forge_key();
    if (!config_parse_keys(text, keys)) return 0;
    if (!keys[0] && SDL_strncasecmp(text + strspn(text, " \t"), "none", 4)) return 0;
    for (int k = 0; k < BIND_KEYS; k++)
        if (keys[k] && (keys[k] == chat || keys[k] == pause || keys[k] == menu)) return 0;
    config_mod_bind(b, keys);
    return 1;
}

int host_input_scripted_held(int *out, int max) {
    if (!out || max <= 0) return 0;
    if (nscript < 0) script_parse();
    uint64_t frame = g_present_count, sb = 0;
    for (int i = 0; i < nscript; i++) {
        const ScriptStep *st = &script[i];
        if (frame >= st->start && frame < st->start + st->len) sb |= st->buttons;
    }
    sb |= touch_buttons_bits();  // Runtime Mod virtual buttons are scripted pad input (rm.input_*/style.commands see them)
    if (!sb) return 0;
    static const struct { int btn; int code; } fixed[] = {
        {BTN_A, ACT_PAD + SDL_GAMEPAD_BUTTON_SOUTH}, {BTN_B, ACT_PAD + SDL_GAMEPAD_BUTTON_EAST},
        {BTN_X, ACT_PAD + SDL_GAMEPAD_BUTTON_WEST}, {BTN_Y, ACT_PAD + SDL_GAMEPAD_BUTTON_NORTH},
        {BTN_L, ACT_PAD + SDL_GAMEPAD_BUTTON_LEFT_SHOULDER}, {BTN_R, ACT_PAD + SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER},
        {BTN_PLUS, ACT_PAD + SDL_GAMEPAD_BUTTON_START}, {BTN_MINUS, ACT_PAD + SDL_GAMEPAD_BUTTON_BACK},
        {BTN_UP, ACT_PAD + SDL_GAMEPAD_BUTTON_DPAD_UP}, {BTN_DOWN, ACT_PAD + SDL_GAMEPAD_BUTTON_DPAD_DOWN},
        {BTN_LEFT, ACT_PAD + SDL_GAMEPAD_BUTTON_DPAD_LEFT}, {BTN_RIGHT, ACT_PAD + SDL_GAMEPAD_BUTTON_DPAD_RIGHT},
        {BTN_LSTICK, ACT_PAD + SDL_GAMEPAD_BUTTON_LEFT_STICK}, {BTN_RSTICK, ACT_PAD + SDL_GAMEPAD_BUTTON_RIGHT_STICK},
        {BTN_ZL, ACT_PAD_LT}, {BTN_ZR, ACT_PAD_RT},
    };
    int n = 0;
    for (unsigned i = 0; i < sizeof fixed / sizeof *fixed && n < max; i++)
        if (sb & B(fixed[i].btn)) out[n++] = fixed[i].code;
    return n;
}
