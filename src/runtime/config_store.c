// Atomic INI persistence and live settings. Cold boot state is never mutated;
// each consumer reads hot values atomically on its own thread.
#include "config.h"
#include <SDL3/SDL.h>
#include <ctype.h>
#include <errno.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#ifdef _WIN32
#include <windows.h>
#include <io.h>
#else
#include <unistd.h>
#endif

static Config saved, startup;
static SDL_AtomicInt live_monster_attack_vibration = {1}, live_monster_roar_vibration = {0};
static SDL_AtomicInt live_vibration_strength = {100};
static SDL_AtomicInt live_touch_vibration_strength = {100};
static SDL_AtomicInt live_monster_vibration_strength = {100};
static SDL_AtomicInt live_weapon_vibration_strength = {100};
static SDL_AtomicInt live_weapon_extra_vibration = {1};
static SDL_AtomicInt live_vibration_to_gamepad = {0};
static SDL_AtomicInt live_touch_floating;
static SDL_AtomicInt preset_behavior_active, preset_combo_window, preset_floating, preset_simultaneous,
                     preset_auto_run, preset_button_camera, preset_lock_on, preset_persistent_lock_on,
                     preset_camera_speed;
static SDL_AtomicInt live_speech_chat = {1};
static SDL_AtomicInt live_simple_touch_enabled[4];
static SDL_AtomicInt live_simple_touch_delay[4] = {30, 30, 30, 30};
static SDL_AtomicInt live_simple_touch_distance[4] = {2, 2, 2, 2};
static SDL_AtomicInt grass_switch = {1};
static bool have_saved, runtime_ready, runtime_low_end;
static SDL_AtomicInt volume = {100}, confirm_exit = {1}, language = {0}, mute_in_background, window_focused = {1}, show_fps, menu_chord = {1}, title_back_exit = {1}, show_battery;
static SDL_AtomicInt live_fps, live_fov, live_mouse, live_draw = {0x3f800000}, live_fxaa = {1}, live_msaa = {1},
                     live_vsync = {1}, live_vk_display_timing, live_touch_weapon_layouts = {1}, live_face, live_menu_confirm, live_background = {1}, live_combo, live_chat_key, live_pause_key = {SDL_SCANCODE_PAUSE},
                     live_fxaa_mode, live_smooth, live_discord, live_discord_hunter, live_share_urgent, live_share_deviant, live_binds[BINDS][BIND_KEYS],
                     live_touch, live_touch_profile, live_touch_hud, live_touch_combo_simultaneous, live_touch_auto_r, live_edge_width, live_edge_button, live_left_edge_width, live_left_edge_button, live_touch_button_camera, live_touch_show[TB_COUNT],
                     live_touch_combo[TOUCH_LAYOUT_PROFILES][TOUCH_COMBOS], live_touch_combo_pad[TOUCH_LAYOUT_PROFILES][TOUCH_COMBOS],
                     live_touch_cam, live_touch_opacity, live_lock_on = {2}, live_persistent_lock_on,
                     live_touch_vibration = {1}, live_phone_rumble = {1}, live_show_stats, live_pause_bg = {1},
                     live_shadows = {1}, live_bloom = {1}, live_reverb = {1}, live_effects = {1}, live_lsfg, live_upscale_filter,
                     live_village, live_ldn_port, live_sync_zako, live_ldn_direct, live_bonus,
                     audio_output, live_hold_send = {1};
static SDL_SpinLock audio_device_lock;
static char audio_device[sizeof saved.audio_device];
// [Save Backups]
static SDL_AtomicInt live_gesture556[14];
static SDL_AtomicInt live_friend_status;
static SDL_AtomicInt live_friend_requests = {1}, live_friend_online_notices, live_friend_hub_notices;
static SDL_AtomicInt live_kerning, live_bold;
static SDL_AtomicInt live_aniso = {1};
// [HDR]
static SDL_AtomicInt live_hdr, live_hdr_format, live_hdr_gamma = {HDR_GAMMA_22}, live_hdr_tonemap = {HDR_TONEMAP_RENODRT};
#ifdef __ANDROID__
static SDL_AtomicInt live_hdr_scene = {1}, live_hdr_analysis;  // (config.c HDR_SCENE_DEFAULT)
#else
static SDL_AtomicInt live_hdr_scene = {1}, live_hdr_analysis;
#endif
static SDL_AtomicInt live_hdr_peak = {0x447a0000}, live_hdr_game = {0x434b0000}, live_hdr_ui = {0x434b0000};  // 1000, 203
static SDL_AtomicInt live_hdr_exposure = {0x3f266666}, live_hdr_flare = {0}, live_hdr_bloom = {0x42c80000};  // 0.65, 0, 100
static SDL_AtomicInt live_hdr_highlights = {0x42700000}, live_hdr_shadows = {0x42480000}, live_hdr_contrast = {0x42480000};  // 60, 50, 50
static SDL_AtomicInt live_hdr_saturation = {0x42480000}, live_hdr_highlight_saturation = {0x42a40000};  // 50, 82
// [Controls]
static SDL_AtomicInt live_kbm_prompts, live_prompt_icons;
// [Mouse]
static SDL_AtomicInt live_mouse_y, live_mouse_invert, live_mouse_smooth, live_mouse_capture, live_menu_mouse = {1},
                    live_mouse_input = {1};
// [Multiplayer]
static SDL_AtomicInt live_autokick, live_clean570;
static SDL_AtomicInt live_lagcomp, live_allow_live_join = {1};
static SDL_AtomicInt camera_speed747, deadzone747[2], smoothing747, forge_scale747, forge_key747;
static SDL_SpinLock controller_lock747;
static char controller747[160];
static SDL_AtomicInt live_pad[PAD_ACTIONS][PAD_SLOTS];
static void set_float(SDL_AtomicInt *slot, float value) {
    int bits; _Static_assert(sizeof bits == sizeof value, "32-bit float settings");
    memcpy(&bits, &value, sizeof bits); SDL_SetAtomicInt(slot, bits);
}
static float get_float(SDL_AtomicInt *slot) {
    int bits = SDL_GetAtomicInt(slot); float value; memcpy(&value, &bits, sizeof value); return value;
}
static SDL_SpinLock live_ldn_lock;  // [Multiplayer] Server / Key / Join: read by the network threads (runtime/net/ldn.c)
static char live_native_server[256],live_native_key[128];
static char live_ldn_server[sizeof saved.ldn_server], live_ldn_key[sizeof saved.ldn_key], live_ldn_join[sizeof saved.ldn_join];
static SDL_SpinLock live_hp_lock;  // [Monster HP], HubHP: read when a large monster's HP is set (runtime/hle/hpscale.c)
static HpScale live_hp;
static Config live_crossplay;  // protected by live_ldn_lock
static SDL_SpinLock live_touch_name_lock;
static char live_combo_order[TOUCH_LAYOUT_PROFILES][TOUCH_COMBOS][32];
static char live_touch_combo_name[TOUCH_COMBOS][TOUCH_COMBO_NAME_MAX];
// A save updates changed hot fields only. Saving the volume must not silently
// remove an unchanged FOV/FPS override supplied by the development environment.
static SDL_AtomicInt normal_gyro, normal_gyro_x, normal_gyro_y, normal_gyro_gain, camera_tap_l;
static SDL_AtomicInt point611,gyro611,gain611,reverse613,reverseY614,volume614[2],presetY614,presetVol614[2];
// A zero packed value inherits global settings for layouts predating fix612.
static SDL_AtomicInt preset612;
void config_preset612(int point,int gyro,float gain,int reverse,int reverseY,int volUp,int volDown){
    int packed=(point<0 || gyro<0)?0:((int)(gain*10.f+.5f)<<3)|((reverse>0)<<2)|(gyro<<1)|point;
    SDL_SetAtomicInt(&preset612,packed);
    SDL_SetAtomicInt(&presetY614,reverseY);
    SDL_SetAtomicInt(&presetVol614[0],volUp);
    SDL_SetAtomicInt(&presetVol614[1],volDown);
}
static int active612(void){return SDL_GetAtomicInt(&preset_behavior_active)?SDL_GetAtomicInt(&preset612):0;}
void config_toggle_gyro615(void){
    int packed=active612();
    if(packed)SDL_SetAtomicInt(&preset612,packed^2);
    else SDL_SetAtomicInt(&gyro611,!SDL_GetAtomicInt(&gyro611));
}
void config_toggle_normal_gyro(void) {
    SDL_SetAtomicInt(&normal_gyro, !SDL_GetAtomicInt(&normal_gyro));
}
int config_reverse_y614(void){int v=active612();return v?SDL_GetAtomicInt(&presetY614):SDL_GetAtomicInt(&reverseY614);}
int config_volume614(int index){
    if((unsigned)index>1)return SW_OFF556;
    int value=SDL_GetAtomicInt(&preset_behavior_active)?SDL_GetAtomicInt(&presetVol614[index]):-1;
    return value>=0?value:SDL_GetAtomicInt(&volume614[index]);
}
int config_reverse613(void){int v=active612();return v?((v>>2)&1):SDL_GetAtomicInt(&reverse613);}
int config_point611(void){int v=active612();return v?(v&1):SDL_GetAtomicInt(&point611);}
int config_gyro611(void){int v=active612();return v?((v>>1)&1):SDL_GetAtomicInt(&gyro611);}
float config_gain611(void){int v=active612();return v?(v>>3)*.1f:get_float(&gain611);}
static void publish_live(const Config *c, bool all) {
    SDL_SetAtomicInt(&point611,c->point611);
    SDL_SetAtomicInt(&gyro611,c->gyro611);
    SDL_SetAtomicInt(&reverse613,c->gyro_reverse613);
    SDL_SetAtomicInt(&reverseY614,c->gyro_y614);
    for(int i=0;i<2;i++)SDL_SetAtomicInt(&volume614[i],c->volume614[i]);
    set_float(&gain611,c->gyro_gain611);
    if (all || c->fps != saved.fps) set_float(&live_fps, (float)c->fps);
    if (all || c->fov != saved.fov) set_float(&live_fov, c->fov);
    if (all || c->mouse_sensitivity != saved.mouse_sensitivity) set_float(&live_mouse, c->mouse_sensitivity);
    if (all || c->mouse_sensitivity_y != saved.mouse_sensitivity_y) set_float(&live_mouse_y, c->mouse_sensitivity_y);
    if (all || c->mouse_invert_y != saved.mouse_invert_y) SDL_SetAtomicInt(&live_mouse_invert, c->mouse_invert_y);
    if (all || c->mouse_smoothing != saved.mouse_smoothing) set_float(&live_mouse_smooth, c->mouse_smoothing);
    if (all || c->mouse_capture != saved.mouse_capture) SDL_SetAtomicInt(&live_mouse_capture, c->mouse_capture);
    if (all || c->menu_mouse != saved.menu_mouse) SDL_SetAtomicInt(&live_menu_mouse, c->menu_mouse);
    if (all || c->mouse_input != saved.mouse_input) SDL_SetAtomicInt(&live_mouse_input, c->mouse_input);
    if (all || c->draw_distance != saved.draw_distance) set_float(&live_draw, c->draw_distance);
    SDL_SetAtomicInt(&camera_speed747, c->camera_key_speed);
    SDL_SetAtomicInt(&smoothing747, c->stick_camera_smoothing);
    SDL_SetAtomicInt(&deadzone747[0], c->stick_deadzone[0]);
    SDL_SetAtomicInt(&deadzone747[1], c->stick_deadzone[1]);
    SDL_SetAtomicInt(&forge_scale747, c->forge_scale);
    SDL_SetAtomicInt(&forge_key747, SDL_GetScancodeFromName(c->forge_key));
    SDL_LockSpinlock(&controller_lock747);
    SDL_strlcpy(controller747, c->controller747, sizeof controller747);
    SDL_UnlockSpinlock(&controller_lock747);
    if (all || c->fxaa != saved.fxaa) SDL_SetAtomicInt(&live_fxaa, c->fxaa);
    if (all || c->msaa != saved.msaa) SDL_SetAtomicInt(&live_msaa, c->msaa);
    if (all || c->vsync != saved.vsync) SDL_SetAtomicInt(&live_vsync, c->vsync);
    if (all || c->vk_display_timing != saved.vk_display_timing)
        SDL_SetAtomicInt(&live_vk_display_timing, c->vk_display_timing);
    if (all || c->touch_weapon_layouts != saved.touch_weapon_layouts)
        SDL_SetAtomicInt(&live_touch_weapon_layouts, c->touch_weapon_layouts);
    if (all || c->face_buttons != saved.face_buttons) SDL_SetAtomicInt(&live_face, c->face_buttons);
    if (all || c->kbm_prompts != saved.kbm_prompts) SDL_SetAtomicInt(&live_kbm_prompts, c->kbm_prompts);
    if (all || c->prompt_icons != saved.prompt_icons) SDL_SetAtomicInt(&live_prompt_icons, c->prompt_icons);
    if (all || c->menu_confirm != saved.menu_confirm) SDL_SetAtomicInt(&live_menu_confirm, c->menu_confirm);
    if (all || c->background_input != saved.background_input) SDL_SetAtomicInt(&live_background, c->background_input);
    if (all || c->combo_window != saved.combo_window) SDL_SetAtomicInt(&live_combo, c->combo_window);
    if (all || strcmp(c->chat_key, saved.chat_key))
        SDL_SetAtomicInt(&live_chat_key, *c->chat_key ? (int)SDL_GetScancodeFromName(c->chat_key) : 0);
    if (all || strcmp(c->pause_key, saved.pause_key))
        SDL_SetAtomicInt(&live_pause_key, *c->pause_key ? (int)SDL_GetScancodeFromName(c->pause_key) : 0);
    if (all || c->fxaa_mode != saved.fxaa_mode) SDL_SetAtomicInt(&live_fxaa_mode, c->fxaa_mode);
    if (all || c->smooth_gradients != saved.smooth_gradients) SDL_SetAtomicInt(&live_smooth, c->smooth_gradients);
    if (all || c->aniso != saved.aniso) SDL_SetAtomicInt(&live_aniso, c->aniso);
    if (all || c->fix_kerning != saved.fix_kerning) SDL_SetAtomicInt(&live_kerning, c->fix_kerning);
    if (all || c->bold_text != saved.bold_text) SDL_SetAtomicInt(&live_bold, c->bold_text);
    if (all || c->hdr != saved.hdr) SDL_SetAtomicInt(&live_hdr, c->hdr);
    if (all || c->hdr_format != saved.hdr_format) SDL_SetAtomicInt(&live_hdr_format, c->hdr_format);
    if (all || c->hdr_gamma != saved.hdr_gamma) SDL_SetAtomicInt(&live_hdr_gamma, c->hdr_gamma);
    if (all || c->hdr_peak != saved.hdr_peak) set_float(&live_hdr_peak, c->hdr_peak);
    if (all || c->hdr_game != saved.hdr_game) set_float(&live_hdr_game, c->hdr_game);
    if (all || c->hdr_ui != saved.hdr_ui) set_float(&live_hdr_ui, c->hdr_ui);
    if (all || c->hdr_tonemap != saved.hdr_tonemap) SDL_SetAtomicInt(&live_hdr_tonemap, c->hdr_tonemap);
    if (all || c->hdr_scene != saved.hdr_scene) SDL_SetAtomicInt(&live_hdr_scene, c->hdr_scene);
    if (all || c->hdr_analysis != saved.hdr_analysis) SDL_SetAtomicInt(&live_hdr_analysis, c->hdr_analysis);
    if (all || c->hdr_exposure != saved.hdr_exposure) set_float(&live_hdr_exposure, c->hdr_exposure);
    if (all || c->hdr_highlights != saved.hdr_highlights) set_float(&live_hdr_highlights, c->hdr_highlights);
    if (all || c->hdr_shadows != saved.hdr_shadows) set_float(&live_hdr_shadows, c->hdr_shadows);
    if (all || c->hdr_contrast != saved.hdr_contrast) set_float(&live_hdr_contrast, c->hdr_contrast);
    if (all || c->hdr_saturation != saved.hdr_saturation) set_float(&live_hdr_saturation, c->hdr_saturation);
    if (all || c->hdr_highlight_saturation != saved.hdr_highlight_saturation)
        set_float(&live_hdr_highlight_saturation, c->hdr_highlight_saturation);
    if (all || c->hdr_flare != saved.hdr_flare) set_float(&live_hdr_flare, c->hdr_flare);
    if (all || c->hdr_bloom != saved.hdr_bloom) set_float(&live_hdr_bloom, c->hdr_bloom);
    if (all || c->discord != saved.discord) SDL_SetAtomicInt(&live_discord, c->discord);
    if (all || c->discord_hunter != saved.discord_hunter) SDL_SetAtomicInt(&live_discord_hunter, c->discord_hunter);
    if (all || c->touch_controls != saved.touch_controls) SDL_SetAtomicInt(&live_touch, c->touch_controls);
    if (all || c->touch_hud != saved.touch_hud) SDL_SetAtomicInt(&live_touch_hud, c->touch_hud);
    if (all || c->touch_combo_simultaneous != saved.touch_combo_simultaneous)
        SDL_SetAtomicInt(&live_touch_combo_simultaneous, c->touch_combo_simultaneous);
    for(int i=0;i<14;i++) SDL_SetAtomicInt(&live_gesture556[i],c->gesture556[i]);
    if (all || c->edge_width != saved.edge_width) SDL_SetAtomicInt(&live_edge_width, c->edge_width);
    if (all || c->edge_swipe != saved.edge_swipe || c->edge_button != saved.edge_button)
        SDL_SetAtomicInt(&live_edge_button, c->edge_swipe && c->edge_button!=SW_OFF556 ? c->edge_button + 1 : 0);
    if (all || c->left_edge_width != saved.left_edge_width) SDL_SetAtomicInt(&live_left_edge_width, c->left_edge_width);
    if (all || c->left_edge_swipe != saved.left_edge_swipe || c->left_edge_button != saved.left_edge_button)
        SDL_SetAtomicInt(&live_left_edge_button, c->left_edge_swipe && c->left_edge_button!=SW_OFF556 ? c->left_edge_button + 1 : 0);
    if (all || c->touch_auto_r != saved.touch_auto_r) SDL_SetAtomicInt(&live_touch_auto_r, c->touch_auto_r);
    if (all || c->touch_button_camera != saved.touch_button_camera) SDL_SetAtomicInt(&live_touch_button_camera, c->touch_button_camera);
    for (int i = 0; i < 4; ++i) {
        if (all || c->simple_touch_enabled[i] != saved.simple_touch_enabled[i])
            SDL_SetAtomicInt(&live_simple_touch_enabled[i], c->simple_touch_enabled[i]);
        if (all || c->simple_touch_delay[i] != saved.simple_touch_delay[i])
            SDL_SetAtomicInt(&live_simple_touch_delay[i], c->simple_touch_delay[i]);
        if (all || c->simple_touch_distance[i] != saved.simple_touch_distance[i])
            SDL_SetAtomicInt(&live_simple_touch_distance[i], c->simple_touch_distance[i]);
    }
    if (all || c->touch_floating != saved.touch_floating) SDL_SetAtomicInt(&live_touch_floating, c->touch_floating);
    for (int i = 0; i < TB_COUNT; i++) SDL_SetAtomicInt(&live_touch_show[i], c->touch_show[i]);
    for (int profile = 0; profile < TOUCH_LAYOUT_PROFILES; profile++)
        for (int i = 0; i < TOUCH_COMBOS; i++) {
            SDL_SetAtomicInt(&live_touch_combo[profile][i], (int)config_combo_mask(c->touch_weapon_combo[profile][i]));
            SDL_SetAtomicInt(&live_touch_combo_pad[profile][i], c->touch_weapon_combo_pad[profile][i]);
        }
    SDL_LockSpinlock(&live_touch_name_lock);
    memcpy(live_combo_order,c->touch_weapon_combo,sizeof live_combo_order);
    for (int i = 0; i < TOUCH_COMBOS; i++) {
        const char *name = c->touch_combo_name[i];
        SDL_utf8strlcpy(live_touch_combo_name[i], name[strspn(name, " \t")] ? name : "", sizeof live_touch_combo_name[i]);
    }
    SDL_UnlockSpinlock(&live_touch_name_lock);
    if (all || c->lock_on != saved.lock_on) SDL_SetAtomicInt(&live_lock_on, c->lock_on);
    if (all || c->normal_gyro != saved.normal_gyro) SDL_SetAtomicInt(&normal_gyro, c->normal_gyro);
    SDL_SetAtomicInt(&normal_gyro_x, c->normal_gyro_x);
    SDL_SetAtomicInt(&normal_gyro_y, c->normal_gyro_y);
    set_float(&normal_gyro_gain, c->normal_gyro_gain);
    SDL_SetAtomicInt(&camera_tap_l, c->camera_tap_l);
    if (all || c->touch_camera != saved.touch_camera) set_float(&live_touch_cam, c->touch_camera);
    if (all || c->touch_opacity != saved.touch_opacity) set_float(&live_touch_opacity, c->touch_opacity);
    if (all || c->touch_vibration != saved.touch_vibration) SDL_SetAtomicInt(&live_touch_vibration, c->touch_vibration);
    if (all || c->monster_roar_vibration != saved.monster_roar_vibration) SDL_SetAtomicInt(&live_monster_roar_vibration, c->monster_roar_vibration);
    if (all || c->phone_rumble != saved.phone_rumble) SDL_SetAtomicInt(&live_phone_rumble, c->phone_rumble);
    if (all || c->vibration_strength != saved.vibration_strength) SDL_SetAtomicInt(&live_vibration_strength, c->vibration_strength);
    if (all || c->touch_vibration_strength != saved.touch_vibration_strength) SDL_SetAtomicInt(&live_touch_vibration_strength, c->touch_vibration_strength);
    if (all || c->monster_vibration_strength != saved.monster_vibration_strength) SDL_SetAtomicInt(&live_monster_vibration_strength, c->monster_vibration_strength);
    if (all || c->weapon_vibration_strength != saved.weapon_vibration_strength) SDL_SetAtomicInt(&live_weapon_vibration_strength, c->weapon_vibration_strength);
    if (all || c->monster_attack_vibration != saved.monster_attack_vibration) SDL_SetAtomicInt(&live_monster_attack_vibration, c->monster_attack_vibration);
    if (all || c->weapon_extra_vibration != saved.weapon_extra_vibration) SDL_SetAtomicInt(&live_weapon_extra_vibration, c->weapon_extra_vibration);
    if (all || c->vibration_to_gamepad != saved.vibration_to_gamepad) SDL_SetAtomicInt(&live_vibration_to_gamepad, c->vibration_to_gamepad);
    if (all || c->show_stats != saved.show_stats) SDL_SetAtomicInt(&live_show_stats, c->show_stats);
    if (all || c->pause_background != saved.pause_background) SDL_SetAtomicInt(&live_pause_bg, c->pause_background);
    if (all || c->shadows != saved.shadows) SDL_SetAtomicInt(&live_shadows, c->shadows);
    if (all || c->effects != saved.effects) SDL_SetAtomicInt(&live_effects, c->effects);
    if (all || c->lsfg != saved.lsfg) SDL_SetAtomicInt(&live_lsfg, c->lsfg);
    if (all || c->upscale_filter != saved.upscale_filter) SDL_SetAtomicInt(&live_upscale_filter, c->upscale_filter);
    if (all || c->draw_grass != saved.draw_grass) SDL_SetAtomicInt(&grass_switch, c->draw_grass);
    if (all || c->bloom != saved.bloom) SDL_SetAtomicInt(&live_bloom, c->bloom);
    if (all || c->reverb != saved.reverb) SDL_SetAtomicInt(&live_reverb, c->reverb);
    if (all || c->speech_chat != saved.speech_chat) SDL_SetAtomicInt(&live_speech_chat, c->speech_chat);
    if (all || c->share_urgent != saved.share_urgent) SDL_SetAtomicInt(&live_share_urgent, c->share_urgent);
    if (all || c->share_deviant != saved.share_deviant) SDL_SetAtomicInt(&live_share_deviant, c->share_deviant);
    if (all || c->village_in_hub != saved.village_in_hub) SDL_SetAtomicInt(&live_village, c->village_in_hub);
    if (all || c->quest_hold_send != saved.quest_hold_send) SDL_SetAtomicInt(&live_hold_send, c->quest_hold_send);
    if (all || memcmp(&c->hp, &saved.hp, sizeof c->hp)) {
        SDL_LockSpinlock(&live_hp_lock);
        live_hp = c->hp;
        SDL_UnlockSpinlock(&live_hp_lock);
    }
    for (int i = 0; i < BINDS; i++)
        for (int k = 0; k < BIND_KEYS; k++)
            if (all || c->binds[i][k] != saved.binds[i][k]) SDL_SetAtomicInt(&live_binds[i][k], c->binds[i][k]);
    for (int a = 0; a < PAD_ACTIONS; a++)
        for (int s = 0; s < PAD_SLOTS; s++)
            if (all || c->pad_binds[a][s] != saved.pad_binds[a][s]) SDL_SetAtomicInt(&live_pad[a][s], c->pad_binds[a][s]);
    if (all || strcmp(c->ldn_server, saved.ldn_server) || strcmp(c->ldn_key, saved.ldn_key) || strcmp(c->ldn_join, saved.ldn_join) || strcmp(c->native_ldn_server,saved.native_ldn_server) || strcmp(c->native_ldn_key,saved.native_ldn_key)) {
        SDL_LockSpinlock(&live_ldn_lock);
    SDL_strlcpy(live_native_server,c->native_ldn_server,sizeof live_native_server);
    SDL_strlcpy(live_native_key,c->native_ldn_key,sizeof live_native_key);
        if (all || strcmp(c->ldn_server, saved.ldn_server)) memcpy(live_ldn_server, c->ldn_server, sizeof live_ldn_server);
        if (all || strcmp(c->ldn_key, saved.ldn_key)) memcpy(live_ldn_key, c->ldn_key, sizeof live_ldn_key);
        if (all || strcmp(c->ldn_join, saved.ldn_join)) memcpy(live_ldn_join, c->ldn_join, sizeof live_ldn_join);
        SDL_UnlockSpinlock(&live_ldn_lock);
    }
    SDL_LockSpinlock(&live_ldn_lock);
    if (all || c->crossplay != saved.crossplay) live_crossplay.crossplay = c->crossplay;
    if (all || strcmp(c->ryu_servers, saved.ryu_servers)) memcpy(live_crossplay.ryu_servers, c->ryu_servers, sizeof live_crossplay.ryu_servers);
    if (all || c->ryu_host != saved.ryu_host) live_crossplay.ryu_host = c->ryu_host;
    if (all || c->ryu_port != saved.ryu_port) live_crossplay.ryu_port = c->ryu_port;
    if (all || strcmp(c->ryu_password, saved.ryu_password)) memcpy(live_crossplay.ryu_password, c->ryu_password, sizeof live_crossplay.ryu_password);
    if (all || strcmp(c->room_server, saved.room_server)) memcpy(live_crossplay.room_server, c->room_server, sizeof live_crossplay.room_server);
    if (all || c->room_host != saved.room_host) live_crossplay.room_host = c->room_host;
    if (all || c->room_port != saved.room_port) live_crossplay.room_port = c->room_port;
    if (all || strcmp(c->room_name, saved.room_name)) memcpy(live_crossplay.room_name, c->room_name, sizeof live_crossplay.room_name);
    if (all || strcmp(c->room_password, saved.room_password)) memcpy(live_crossplay.room_password, c->room_password, sizeof live_crossplay.room_password);
    SDL_UnlockSpinlock(&live_ldn_lock);
    if (all || c->ldn_port != saved.ldn_port) SDL_SetAtomicInt(&live_ldn_port, c->ldn_port);
    if (all || c->ldn_direct != saved.ldn_direct) SDL_SetAtomicInt(&live_ldn_direct, c->ldn_direct);
    if (all || c->sync_small_monsters != saved.sync_small_monsters) SDL_SetAtomicInt(&live_sync_zako, c->sync_small_monsters);
    if (all || c->allow_live_join != saved.allow_live_join) SDL_SetAtomicInt(&live_allow_live_join, c->allow_live_join);
    SDL_SetAtomicInt(&live_clean570,c->clean_join570);
    if (all || c->ldn_autokick != saved.ldn_autokick) SDL_SetAtomicInt(&live_autokick, c->ldn_autokick);
    if (all || c->lag_compensation != saved.lag_compensation) SDL_SetAtomicInt(&live_lagcomp, c->lag_compensation);
    if (all || c->bonus_content != saved.bonus_content) SDL_SetAtomicInt(&live_bonus, c->bonus_content);
    SDL_SetAtomicInt(&live_friend_status,c->ldn_friend_status);
    if (all || c->ldn_friend_requests != saved.ldn_friend_requests) SDL_SetAtomicInt(&live_friend_requests,c->ldn_friend_requests);
    if (all || c->ldn_friend_online_notices != saved.ldn_friend_online_notices) SDL_SetAtomicInt(&live_friend_online_notices,c->ldn_friend_online_notices);
    if (all || c->ldn_friend_hub_notices != saved.ldn_friend_hub_notices) SDL_SetAtomicInt(&live_friend_hub_notices,c->ldn_friend_hub_notices);
}
void config_store_loaded(const Config *c) {
    publish_live(c, !have_saved);
    saved = *c; have_saved = true;
    SDL_SetAtomicInt(&language, c->language);
    SDL_SetAtomicInt(&volume, c->volume);
    SDL_SetAtomicInt(&mute_in_background, c->mute_in_background);
    SDL_SetAtomicInt(&audio_output, c->audio_output);
    SDL_LockSpinlock(&audio_device_lock);
    SDL_strlcpy(audio_device, c->audio_device, sizeof audio_device);
    SDL_UnlockSpinlock(&audio_device_lock);
    SDL_SetAtomicInt(&confirm_exit, c->confirm_exit);
    SDL_SetAtomicInt(&show_fps, c->show_fps);
    SDL_SetAtomicInt(&menu_chord, c->menu_chord);
    SDL_SetAtomicInt(&title_back_exit, c->title_back_exit);
    SDL_SetAtomicInt(&show_battery, c->show_battery);
}
void config_runtime_init(const Config *effective) {
    startup = saved; runtime_ready = true; runtime_low_end = effective->low_end;  // (no FXAA, no MSAA)
    publish_live(effective, true);
    const char *override = getenv("MHGU_FRAMERATE");
    if (override && *override) {
        float f = strtof(override, NULL);
        if (!(f >= 30)) f = 30;
        if (f > 240) f = 240;
        set_float(&live_fps, f);
    }
}
static SDL_AtomicInt lsfg_runtime_active, display_refresh;
float config_requested_fps(void) { return get_float(&live_fps); }
void config_set_lsfg_runtime(int enabled) { SDL_SetAtomicInt(&lsfg_runtime_active, enabled != 0); }
void config_set_display_hz(float hz) { if(hz>=20 && hz<=500) set_float(&display_refresh,hz); }
float config_display_hz(void) { return get_float(&display_refresh); }
float config_live_fps(void) {
    float requested=config_requested_fps();
    if(config_live_lsfg() && SDL_GetAtomicInt(&lsfg_runtime_active)) {
        float hz=config_display_hz();
        float base=hz>=20 ? roundf(hz*.5f) : 30.0f;
        if(base<30)base=30;
        if(requested>base)return base;
    }
    return requested;
}
void config_set_live_fps(float f) { set_float(&live_fps, f < 30 ? 30 : f > 240 ? 240 : f); }  // (debug: the control file's "fps")
float config_live_fov(void) { return get_float(&live_fov); }
float config_live_mouse_sensitivity(void) { return get_float(&live_mouse); }
float config_live_mouse_sensitivity_y(void) { return get_float(&live_mouse_y); }
int config_live_mouse_invert_y(void) { return SDL_GetAtomicInt(&live_mouse_invert); }
float config_live_mouse_smoothing(void) { return get_float(&live_mouse_smooth); }
int config_live_mouse_capture(void) { return SDL_GetAtomicInt(&live_mouse_capture); }
int config_live_menu_mouse(void) { return SDL_GetAtomicInt(&live_menu_mouse); }
int config_live_mouse_input(void) { return SDL_GetAtomicInt(&live_mouse_input); }
float config_live_draw_distance(void) { return get_float(&live_draw); }
int config_live_fxaa(void) { return !runtime_low_end && SDL_GetAtomicInt(&live_fxaa); }
int config_live_camera_key_speed(void) { return SDL_GetAtomicInt(&camera_speed747); }
int config_live_stick_deadzone(int index) { return SDL_GetAtomicInt(&deadzone747[index]); }
int config_live_stick_camera_smoothing(void) { return SDL_GetAtomicInt(&smoothing747); }
int config_live_forge_scale(void) { int value = SDL_GetAtomicInt(&forge_scale747); return value ? value : 100; }
int config_live_forge_key(void) { return SDL_GetAtomicInt(&forge_key747); }
void config_live_controller747(char *out, unsigned size) {
    SDL_LockSpinlock(&controller_lock747);
    SDL_strlcpy(out, controller747, size);
    SDL_UnlockSpinlock(&controller_lock747);
}
int config_live_msaa(void) { return 1; }
int config_live_vsync(void) { return SDL_GetAtomicInt(&live_vsync); }
int config_live_vk_display_timing(void) { return SDL_GetAtomicInt(&live_vk_display_timing); }
int config_live_touch_weapon_layouts(void) { return SDL_GetAtomicInt(&live_touch_weapon_layouts); }
int config_live_menu_confirm(void) { return SDL_GetAtomicInt(&live_menu_confirm); }
int config_live_face_buttons(void) { return SDL_GetAtomicInt(&live_face); }
int config_live_kbm_prompts(void) { return SDL_GetAtomicInt(&live_kbm_prompts); }
int config_live_prompt_icons(void) { return SDL_GetAtomicInt(&live_prompt_icons); }
int config_live_background_input(void) { return SDL_GetAtomicInt(&live_background); }
// [Dual Screen] (nvn/vulkan/second_display*.c): kept here so the settings menu needs nothing of the renderer
static SDL_AtomicInt second_display_there, second_display_changed;
int config_second_display_available(void) { return SDL_GetAtomicInt(&second_display_there); }
void config_set_second_display_available(int yes) { SDL_SetAtomicInt(&second_display_there, yes != 0); }
void config_second_display_request(void) { SDL_SetAtomicInt(&second_display_changed, 1); }
int config_second_display_take_request(void) { return SDL_SetAtomicInt(&second_display_changed, 0); }
int config_live_combo_window(void) { return SDL_GetAtomicInt(&preset_behavior_active) ? SDL_GetAtomicInt(&preset_combo_window) : SDL_GetAtomicInt(&live_combo); }
int config_live_chat_key(void) { return SDL_GetAtomicInt(&live_chat_key); }
int config_live_pause_key(void) { return SDL_GetAtomicInt(&live_pause_key); }
int config_live_fxaa_mode(void) { return SDL_GetAtomicInt(&live_fxaa_mode); }
int config_live_smooth_gradients(void) { return SDL_GetAtomicInt(&live_smooth); }
int config_live_aniso(void) { return SDL_GetAtomicInt(&live_aniso); }
void config_set_live_aniso(int af) {
    SDL_SetAtomicInt(&live_aniso, af >= 16 ? 16 : af >= 8 ? 8 : af >= 4 ? 4 : af >= 2 ? 2 : af >= 1 ? 1 : 0);
}
int config_live_fix_kerning(void) { return SDL_GetAtomicInt(&live_kerning); }
int config_live_bold_text(void) { return SDL_GetAtomicInt(&live_bold); }
int config_live_hdr(void) { return 0; }
int config_live_hdr_format(void) { return SDL_GetAtomicInt(&live_hdr_format); }
int config_live_hdr_gamma(void) { return SDL_GetAtomicInt(&live_hdr_gamma); }
float config_live_hdr_peak(void) { return get_float(&live_hdr_peak); }
float config_live_hdr_game(void) { return get_float(&live_hdr_game); }
float config_live_hdr_ui(void) { return get_float(&live_hdr_ui); }
int config_live_hdr_tonemap(void) { return SDL_GetAtomicInt(&live_hdr_tonemap); }
int config_live_hdr_scene(void) { return 0; }
int config_live_hdr_analysis(void) { return 0; }
float config_live_hdr_exposure(void) { return get_float(&live_hdr_exposure); }
float config_live_hdr_highlights(void) { return get_float(&live_hdr_highlights); }
float config_live_hdr_shadows(void) { return get_float(&live_hdr_shadows); }
float config_live_hdr_contrast(void) { return get_float(&live_hdr_contrast); }
float config_live_hdr_saturation(void) { return get_float(&live_hdr_saturation); }
float config_live_hdr_highlight_saturation(void) { return get_float(&live_hdr_highlight_saturation); }
float config_live_hdr_flare(void) { return get_float(&live_hdr_flare); }
float config_live_hdr_bloom(void) { return get_float(&live_hdr_bloom); }
int config_live_village_in_hub(void) { return SDL_GetAtomicInt(&live_village); }
int config_live_quest_hold_send(void) { return 1; }
int config_live_ldn_port(void) { return SDL_GetAtomicInt(&live_ldn_port); }
int config_live_sync_small_monsters(void) { return SDL_GetAtomicInt(&live_sync_zako); }
int config_live_allow_live_join(void) { return SDL_GetAtomicInt(&live_allow_live_join); }
int config_live_clean_join570(void) { return SDL_GetAtomicInt(&live_clean570); }
int config_live_autokick(void) { return g_config.network_backend==1 && SDL_GetAtomicInt(&live_autokick); }
int config_live_lag_compensation(void) { return SDL_GetAtomicInt(&live_lagcomp); }
int config_live_ldn_direct(void) { return SDL_GetAtomicInt(&live_ldn_direct); }
int config_live_bonus_content(void) { return SDL_GetAtomicInt(&live_bonus); }
void config_live_ldn_join(char *join, size_t size) {
    SDL_LockSpinlock(&live_ldn_lock);
    SDL_strlcpy(join, live_ldn_join, size);
    SDL_UnlockSpinlock(&live_ldn_lock);
}
void config_live_hp(HpScale *out) {
    SDL_LockSpinlock(&live_hp_lock);
    *out = live_hp;
    SDL_UnlockSpinlock(&live_hp_lock);
}
float config_live_hp_village(void) {
    SDL_LockSpinlock(&live_hp_lock);
    float v = live_hp.village;
    SDL_UnlockSpinlock(&live_hp_lock);
    return v;
}
int config_live_discord(void) { return SDL_GetAtomicInt(&live_discord); }
int config_live_discord_hunter(void) { return SDL_GetAtomicInt(&live_discord_hunter); }
int config_live_share_urgent(void) { return SDL_GetAtomicInt(&live_share_urgent); }
int config_live_share_deviant(void) { return SDL_GetAtomicInt(&live_share_deviant); }
int config_live_touch_controls(void) { return SDL_GetAtomicInt(&live_touch); }
int config_live_touch_profile(void) { return SDL_GetAtomicInt(&live_touch_profile); }
void config_set_touch_profile(int profile) {
    if (profile >= 0 && profile < TOUCH_LAYOUT_PROFILES) SDL_SetAtomicInt(&live_touch_profile, profile);
}
void config_set_touch_preset_behavior(int profile, int combo_window, int floating, int simultaneous,
                                      int auto_run, int button_camera, int lock_on, int persistent_lock_on,
                                      float camera_speed) {
    if (profile < 0 || profile >= TOUCH_LAYOUT_PROFILES) {
        SDL_SetAtomicInt(&preset_behavior_active, 0);
        return;
    }
    SDL_SetAtomicInt(&preset_combo_window, combo_window);
    SDL_SetAtomicInt(&preset_floating, floating);
    SDL_SetAtomicInt(&preset_simultaneous, simultaneous);
    SDL_SetAtomicInt(&preset_auto_run, auto_run);
    SDL_SetAtomicInt(&preset_button_camera, button_camera);
    SDL_SetAtomicInt(&preset_lock_on, lock_on);
    SDL_SetAtomicInt(&preset_persistent_lock_on, persistent_lock_on);
    set_float(&preset_camera_speed, camera_speed);
    SDL_SetAtomicInt(&preset_behavior_active, 1);
    SDL_SetAtomicInt(&live_touch_profile, profile);
}
int config_live_touch_hud(void) { return SDL_GetAtomicInt(&live_touch_hud); }
int config_live_touch_combo_simultaneous(void) { return SDL_GetAtomicInt(&preset_behavior_active) ? SDL_GetAtomicInt(&preset_simultaneous) : SDL_GetAtomicInt(&live_touch_combo_simultaneous); }
static SDL_AtomicInt swipe560[18],swipeReady560;
void config_set_swipe560(const int *actions,int right,int rw,int left,int lw){
    for(int i=0;i<14;i++)SDL_SetAtomicInt(&swipe560[i],actions[i]);
    SDL_SetAtomicInt(&swipe560[14],right==SW_OFF556?0:right+1);
    SDL_SetAtomicInt(&swipe560[15],rw);
    SDL_SetAtomicInt(&swipe560[16],left==SW_OFF556?0:left+1);
    SDL_SetAtomicInt(&swipe560[17],lw);
    SDL_SetAtomicInt(&swipeReady560,1);
}
int config_live_gesture556(int index) { if((unsigned)index<14 && SDL_GetAtomicInt(&swipeReady560))return SDL_GetAtomicInt(&swipe560[index]); return (unsigned)index<14 ? SDL_GetAtomicInt(&live_gesture556[index]) : SW_OFF556; }
int config_live_edge_width(void) { if(SDL_GetAtomicInt(&swipeReady560))return SDL_GetAtomicInt(&swipe560[15]); return SDL_GetAtomicInt(&live_edge_width); }
int config_live_edge_button(void) { if(SDL_GetAtomicInt(&swipeReady560))return SDL_GetAtomicInt(&swipe560[14]); return SDL_GetAtomicInt(&live_edge_button); }
int config_live_left_edge_width(void) { if(SDL_GetAtomicInt(&swipeReady560))return SDL_GetAtomicInt(&swipe560[17]); return SDL_GetAtomicInt(&live_left_edge_width); }
int config_live_left_edge_button(void) { if(SDL_GetAtomicInt(&swipeReady560))return SDL_GetAtomicInt(&swipe560[16]); return SDL_GetAtomicInt(&live_left_edge_button); }
int config_live_touch_auto_r(void) { return SDL_GetAtomicInt(&preset_behavior_active) ? SDL_GetAtomicInt(&preset_auto_run) : SDL_GetAtomicInt(&live_touch_auto_r); }
int config_live_touch_button_camera(void) { return SDL_GetAtomicInt(&preset_behavior_active) ? SDL_GetAtomicInt(&preset_button_camera) : SDL_GetAtomicInt(&live_touch_button_camera); }
int config_live_touch_floating(void) { return SDL_GetAtomicInt(&preset_behavior_active) ? SDL_GetAtomicInt(&preset_floating) : SDL_GetAtomicInt(&live_touch_floating); }
int config_live_lock_on(void) { return SDL_GetAtomicInt(&preset_behavior_active) ? SDL_GetAtomicInt(&preset_lock_on) : SDL_GetAtomicInt(&live_lock_on); }
int config_normal_gyro(void) { return SDL_GetAtomicInt(&normal_gyro); }
int config_normal_gyro_x(void) { return SDL_GetAtomicInt(&normal_gyro_x); }
int config_normal_gyro_y(void) { return SDL_GetAtomicInt(&normal_gyro_y); }
float config_normal_gyro_gain(void) { return get_float(&normal_gyro_gain); }
int config_camera_tap_l(void) { return SDL_GetAtomicInt(&camera_tap_l); }
int config_live_touch_show(int button) { return SDL_GetAtomicInt(&live_touch_show[button]); }
void config_toggle_touch_dpad(void) {
    int before;
    do { before = SDL_GetAtomicInt(&live_touch_show[TB_DPAD]); }
    while (!SDL_CompareAndSwapAtomicInt(&live_touch_show[TB_DPAD], before, !before));
}
void config_set_touch_combo_profile(int profile, const Config *config) {
    if (!config || profile < 0 || profile >= TOUCH_LAYOUT_PROFILES) return;
    SDL_LockSpinlock(&live_touch_name_lock);
    memcpy(live_combo_order[profile],config->touch_weapon_combo[profile],sizeof live_combo_order[profile]);
    SDL_UnlockSpinlock(&live_touch_name_lock);
    for (int i = 0; i < TOUCH_COMBOS; ++i) {
        SDL_SetAtomicInt(&live_touch_combo[profile][i], (int)config_combo_mask(config->touch_weapon_combo[profile][i]));
        SDL_SetAtomicInt(&live_touch_combo_pad[profile][i], config->touch_weapon_combo_pad[profile][i]);
    }
}
uint32_t config_live_touch_combo(int profile, int index) {
    if (profile < 0 || profile >= TOUCH_LAYOUT_PROFILES || index < 0 || index >= TOUCH_COMBOS) return 0;
    return (uint32_t)SDL_GetAtomicInt(&live_touch_combo[profile][index]);
}
int config_live_touch_combo_pad(int profile, int index) {
    if (profile < 0 || profile >= TOUCH_LAYOUT_PROFILES || index < 0 || index >= TOUCH_COMBOS) return PADB_NONE;
    return SDL_GetAtomicInt(&live_touch_combo_pad[profile][index]);
}
void config_live_touch_combo_name(int index, char *out, size_t size) {
    if (!out || !size) return;
    out[0] = 0;
    if (index < 0 || index >= TOUCH_COMBOS) return;
    SDL_LockSpinlock(&live_touch_name_lock);
    SDL_utf8strlcpy(out, live_touch_combo_name[index], size);
    SDL_UnlockSpinlock(&live_touch_name_lock);
}

// The names of a combined button's parts, in BTN_* order (hle/input.h)
static const char *const COMBO_NAMES[16] = {"A", "B", "X", "Y", "L3", "R3", "L", "R", "ZL", "ZR", "Plus", "Minus", "Left", "Up", "Right", "Down"};
uint32_t config_combo_mask(const char *text) {
    uint32_t mask = 0;
    while (*text) {
        const char *end = strchr(text, '+');
        size_t n = end ? (size_t)(end - text) : strlen(text);
        bool known = false;
        for (int i = 0; i < 16; i++) {
            const char *name = COMBO_NAMES[i];
            if (strlen(name) != n) continue;
            bool match = true;
            for (size_t j = 0; j < n; j++)
                if (tolower((unsigned char)text[j]) != tolower((unsigned char)name[j])) { match = false; break; }
            if (match) mask |= 1u << i, known = true;
        }
        if (!known) return 0;
        text += n + (end ? 1 : 0);
    }
    return mask;
}
void config_combo_text(uint32_t mask, char *out, size_t size) {
    if (!out || !size) return;
    size_t n = 0;
    out[0] = 0;
    for (int i = 0; i < 16; i++) {
        if (!(mask >> i & 1)) continue;
        size_t len = strlen(COMBO_NAMES[i]), extra = len + (n != 0);
        if (extra >= size - n) break;
        if (n) out[n++] = '+';
        memcpy(out + n, COMBO_NAMES[i], len + 1);
        n += len;
    }
}
float config_live_touch_camera(void) { return SDL_GetAtomicInt(&preset_behavior_active) ? get_float(&preset_camera_speed) : get_float(&live_touch_cam); }
float config_live_touch_opacity(void) { return get_float(&live_touch_opacity); }
int config_live_touch_vibration(void) { return SDL_GetAtomicInt(&live_touch_vibration); }
int config_live_phone_rumble(void) { return SDL_GetAtomicInt(&live_phone_rumble); }
int config_live_vibration_strength(void) { return SDL_GetAtomicInt(&live_vibration_strength); }
int config_live_touch_vibration_strength(void) { return SDL_GetAtomicInt(&live_touch_vibration_strength); }
int config_live_monster_vibration_strength(void) { return SDL_GetAtomicInt(&live_monster_vibration_strength); }
int config_live_weapon_vibration_strength(void) { return SDL_GetAtomicInt(&live_weapon_vibration_strength); }
int config_live_monster_attack_vibration(void) { return SDL_GetAtomicInt(&live_monster_attack_vibration); }
int config_live_monster_roar_vibration(void) { return SDL_GetAtomicInt(&live_monster_roar_vibration); }
int config_live_weapon_extra_vibration(void) { return SDL_GetAtomicInt(&live_weapon_extra_vibration); }
int config_live_vibration_to_gamepad(void) { return SDL_GetAtomicInt(&live_vibration_to_gamepad); }
int config_live_show_stats(void) { return SDL_GetAtomicInt(&live_show_stats); }
int config_live_pause_background(void) { return SDL_GetAtomicInt(&live_pause_bg); }
int config_live_shadows(void) { return SDL_GetAtomicInt(&live_shadows); }
int config_grass_draw(void) { return SDL_GetAtomicInt(&grass_switch); }
int config_live_bloom(void) { return SDL_GetAtomicInt(&live_bloom); }
int config_live_reverb(void) { return SDL_GetAtomicInt(&live_reverb); }
int config_live_speech_chat(void) { return SDL_GetAtomicInt(&live_speech_chat); }
int config_live_simple_touch_enabled(int mode) { (void)mode; return 0; }
int config_live_simple_touch_delay(int mode) { return mode >= 0 && mode < 4 ? SDL_GetAtomicInt(&live_simple_touch_delay[mode]) : 30; }
int config_live_simple_touch_distance(int mode) { return mode >= 0 && mode < 4 ? SDL_GetAtomicInt(&live_simple_touch_distance[mode]) : 2; }
int config_live_effects(void) { return SDL_GetAtomicInt(&live_effects); }
int config_live_lsfg(void) { return SDL_GetAtomicInt(&live_lsfg); }
int config_live_upscale_filter(void) { return SDL_GetAtomicInt(&live_upscale_filter); }
// (config.c: a test run's MHGU_SHADOWS, MHGU_BLOOM, MHGU_FPS_LIMIT, after the file: live, not saved)
void config_live_test(const Config *c) {
    SDL_SetAtomicInt(&live_shadows, c->shadows);
    SDL_SetAtomicInt(&grass_switch, c->draw_grass);
    SDL_SetAtomicInt(&live_bloom, c->bloom);
    set_float(&live_fps, (float)c->fps);
}
// [Keybinds] rows a mod set for now (mod_bind_set): its keys, over the settings' while set
static SDL_AtomicInt mod_binds[BINDS][BIND_KEYS], mod_bind_set[BINDS];
void config_mod_bind(int bind, const int keys[BIND_KEYS]) {
    if (bind < 0 || bind >= BINDS) return;
    if (!keys) { SDL_SetAtomicInt(&mod_bind_set[bind], 0); return; }
    for (int k = 0; k < BIND_KEYS; k++) SDL_SetAtomicInt(&mod_binds[bind][k], keys[k]);
    SDL_SetAtomicInt(&mod_bind_set[bind], 1);
}
int config_live_bind(int bind, int slot) {
    return SDL_GetAtomicInt(&(SDL_GetAtomicInt(&mod_bind_set[bind]) ? mod_binds : live_binds)[bind][slot]);
}
bool config_mod_bound(int bind) { return SDL_GetAtomicInt(&mod_bind_set[bind]) != 0; }
int config_player_bind(int bind, int slot) { return SDL_GetAtomicInt(&live_binds[bind][slot]); }
int config_live_pad(int action, int slot) { return SDL_GetAtomicInt(&live_pad[action][slot]); }
void config_live_ldn(char *server, size_t server_size, char *key, size_t key_size) {
    SDL_LockSpinlock(&live_ldn_lock);
    if (server) SDL_strlcpy(server, live_ldn_server, server_size);
    if (key) SDL_strlcpy(key, live_ldn_key, key_size);
    SDL_UnlockSpinlock(&live_ldn_lock);
}
void config_live_crossplay(Config *out) {
    SDL_LockSpinlock(&live_ldn_lock);
    out->crossplay = live_crossplay.crossplay;
    memcpy(out->ryu_servers, live_crossplay.ryu_servers, sizeof out->ryu_servers);
    out->ryu_host = live_crossplay.ryu_host;
    out->ryu_port = live_crossplay.ryu_port;
    memcpy(out->ryu_password, live_crossplay.ryu_password, sizeof out->ryu_password);
    memcpy(out->room_server, live_crossplay.room_server, sizeof out->room_server);
    out->room_host = live_crossplay.room_host;
    out->room_port = live_crossplay.room_port;
    memcpy(out->room_name, live_crossplay.room_name, sizeof out->room_name);
    memcpy(out->room_password, live_crossplay.room_password, sizeof out->room_password);
    SDL_UnlockSpinlock(&live_ldn_lock);
}
int config_language(void) { return SDL_GetAtomicInt(&language); }
Config config_editable(void) {
    Config c = saved;
    c.touch_show[TB_DPAD] = config_live_touch_show(TB_DPAD);
    return c;
}
int config_audio_output(void) { return SDL_GetAtomicInt(&audio_output); }
// Session-scoped nickname: accepted in-memory this process only, NOT written to the ini. Mirrors the
// in-memory snapshot so reopening the panel (which reloads draft from this snapshot) does not wipe the name.
void config_set_session_nick(const char *nick) {
    if (!nick) { saved.yuzu_nick[0] = 0; return; }
    SDL_strlcpy(saved.yuzu_nick, nick, sizeof saved.yuzu_nick);
}
const char *config_session_nick(void) { return saved.yuzu_nick; }
void config_audio_device(char *name, size_t size) {
    SDL_LockSpinlock(&audio_device_lock);
    SDL_strlcpy(name, audio_device, size);
    SDL_UnlockSpinlock(&audio_device_lock);
}
float config_audio_gain(void) {
    if (SDL_GetAtomicInt(&mute_in_background) && !SDL_GetAtomicInt(&window_focused)) return 0.0f;
    return SDL_GetAtomicInt(&volume) / 100.0f;
}
// [Voice]: MicVolume and VoiceVolume as gains; the other hunters' voices are doubled (MHXX's boost)
void config_window_focus(bool focused) { SDL_SetAtomicInt(&window_focused, focused); }
bool config_confirm_exit(void) { return SDL_GetAtomicInt(&confirm_exit) != 0; }
bool config_menu_chord(void) { return SDL_GetAtomicInt(&menu_chord) != 0; }
bool config_title_back_exit(void) { return SDL_GetAtomicInt(&title_back_exit) != 0; }
int config_show_battery(void) { return SDL_GetAtomicInt(&show_battery); }
bool config_show_fps(void) { return SDL_GetAtomicInt(&show_fps) != 0; }
bool config_restart_required(const Config *c) {
    if (!runtime_ready) return false;
    for (int i = 0; i < g_nsettings; i++) {
        const ConfigSetting *s = &g_settings[i];
        if (s->restart && (!config_valid(s, c) || !config_equal(s, c, &startup))) return true;
    }
    return false;  // ([Monster HP] Quest<number> overrides: live, config_live_hp)
}

static bool fail(char *error, size_t size, const char *message) {
    if (size) snprintf(error, size, "%s", message);
    SDL_Log("[config-save] FAILED: %s (errno %d)\n", message, errno);
    return false;
}
static bool factor_valid(float f) { return isfinite(f) && f >= HP_SCALE_MIN && f <= HP_SCALE_MAX; }
bool config_validate(const Config *c, char *error, size_t size) {
    for (int i = 0; i < g_nsettings; i++)
        if (!config_valid(&g_settings[i], c)) {
            SDL_Log("[config-save] validate rejected '%s': %s\n", g_settings[i].key, g_settings[i].error);
            return fail(error, size, g_settings[i].error);
        }
    if (c->hp.quests < 0 || c->hp.quests > HP_QUESTS_MAX)
        return fail(error, size, "Invalid village HP or quest override count.");
    for (int i = 0; i < c->hp.quests; i++) {
        if (!c->hp.quest[i].quest) return fail(error, size, "Quest IDs must be greater than zero.");
        for (int j = 0; j < i; j++)
            if (c->hp.quest[j].quest == c->hp.quest[i].quest) return fail(error, size, "Duplicate quest ID.");
        for (int j = 0; j < 4; j++)
            if (!factor_valid(c->hp.quest[i].scale[j])) return fail(error, size, "Quest HP factors must be 0.5-10.");
    }
    if (size) *error = 0;
    return true;
}

// What config_save writes: a setting of the table (setting) or a Quest<number> entry (setting NULL)
typedef struct { const ConfigSetting *setting; const char *section; char key[64], value[256]; bool seen; } Entry;
#define ENTRY_MAX (HP_QUESTS_MAX + 448 + TOUCH_COMBOS)  // settings, combo display names, and the quest overrides
static void normalize(const char *s, char *out, size_t size) {
    size_t n = 0;
    for (; *s && n + 1 < size; s++)
        if (!isspace((unsigned char)*s) && *s != '_' && *s != '-') out[n++] = (char)tolower((unsigned char)*s);
    out[n] = 0;
}
static void flush_section(FILE *out, Entry *entries, int n, const char *section, const char *newline) {
    for (int i = 0; i < n; i++)
        if (!entries[i].seen && !strcasecmp(entries[i].section, section)) {
            if (!strncasecmp(entries[i].key, "Pad", 3))
                SDL_Log("[config-save] flush append '%s' (was not matched in old file)\n", entries[i].key);
            fprintf(out, "%s = %s%s", entries[i].key, entries[i].value, newline);
            entries[i].seen = true;
        }
}
// The entry a "key = value" line is for (NULL: none of them)
static Entry *entry_of(Entry *entries, int n, const char *key) {
    const ConfigSetting *s = config_setting(key);
    char normalized[128], other[128];
    normalize(key, normalized, sizeof normalized);
    for (int i = 0; i < n; i++) {
        if (s ? entries[i].setting == s : !entries[i].setting && (normalize(entries[i].key, other, sizeof other),
                                                                   !strcmp(normalized, other)))
            return &entries[i];
    }
    return NULL;
}
// A line that already says what c has (in its own spelling: "21:9", "1.0", "Borderless Window") stays as it is.
static bool line_says(const Entry *e, const char *eq, const Config *c) {
    if (!e->setting) return false;
    char value[256];
    snprintf(value, sizeof value, "%.*s", (int)strcspn(eq + 1, e->setting->kind == SET_PAD3 ? "\r\n" : ";#\r\n"), eq + 1);
    char *v = value, *end = value + strlen(value);
    while (isspace((unsigned char)*v)) v++;
    while (end > v && isspace((unsigned char)end[-1])) *--end = 0;
    Config read = *c;
    return config_parse(e->setting, v, &read) && config_equal(e->setting, &read, c);
}
static bool move_file(const char *from, const char *to, bool replace) {
#ifdef _WIN32
    return MoveFileExA(from, to, MOVEFILE_WRITE_THROUGH | (replace ? MOVEFILE_REPLACE_EXISTING : 0)) != 0;
#else
    (void)replace; // callers check backup absence; saves run serially on the UI/game thread
    return rename(from, to) == 0;
#endif
}
static bool regular_file(const struct stat *status) {
#ifdef _WIN32
    return (status->st_mode & _S_IFMT) == _S_IFREG;
#else
    return S_ISREG(status->st_mode);
#endif
}
static bool save_files(const Config *c, const char *staged, const char *companion, char *error, size_t error_size) {
    if (!config_validate(c, error, error_size)) return false;
    static Entry entries[ENTRY_MAX];  // (big: off the stack)
    int n = 0;
    if (g_nsettings + c->hp.quests > ENTRY_MAX) return fail(error, error_size, "Too many settings to save (ENTRY_MAX).");
    for (int i = 0; i < g_nsettings; i++) {
        Entry *e = &entries[n++];
        e->setting = &g_settings[i], e->section = g_settings[i].section, e->seen = false;
        snprintf(e->key, sizeof e->key, "%.*s", (int)strcspn(g_settings[i].key, "|"), g_settings[i].key);
        config_format(&g_settings[i], c, e->value, sizeof e->value);
    }
    for (int i = 0; i < c->hp.quests; i++) {
        Entry *e = &entries[n++];
        const float *v = c->hp.quest[i].scale;
        e->setting = NULL, e->section = "Monster HP", e->seen = false;
        snprintf(e->key, sizeof e->key, "Quest%u", c->hp.quest[i].quest);
        snprintf(e->value, sizeof e->value, "%g, %g, %g, %g", (double)v[0], (double)v[1], (double)v[2], (double)v[3]);
    }
    char path[1100];
    config_path(path, sizeof path);
    char temp[1200];
    if (snprintf(temp, sizeof temp, "%s.settings-%llu.tmp", path, (unsigned long long)SDL_GetTicksNS()) >= (int)sizeof temp)
        return fail(error, error_size, "Settings path is too long.");
    FILE *in = fopen(path, "rb");
    if (!in && errno != ENOENT) return fail(error, error_size, "Cannot read the existing settings file.");
    FILE *out = fopen(temp, "wbx");
    if (!out) { if (in) fclose(in); return fail(error, error_size, "Cannot create a temporary settings file."); }
    char line[8192], section[128] = "";
    const char *newline = "\n";
    bool ok = true, ended_line = true;
    while (in && fgets(line, sizeof line, in)) {
        size_t len = strlen(line);
        if (!strchr(line, '\n') && !feof(in)) { ok = false; break; } // never truncate an unknown line
        if (strstr(line, "\r\n")) newline = "\r\n";
        char *s = line; while (isspace((unsigned char)*s)) s++;
        if (*s == '[' && strchr(s, ']')) {
            flush_section(out, entries, n, section, newline);
            snprintf(section, sizeof section, "%.*s", (int)(strchr(s, ']') - s - 1), s + 1);
        }
        // (the [Actions*] sections are runtime/actions.c's: their lines are kept as they are)
        bool own = !strncasecmp(section, "Actions", 7) && (!section[7] || section[7] == '.');
        char *eq = (!own && *s && *s != ';' && *s != '#' && *s != '[') ? strchr(s, '=') : NULL;
        bool handled = false;
        if (eq) {
            char key[128];
            snprintf(key, sizeof key, "%.*s", (int)(eq - s), s);
            char *k = key + strlen(key);
            while (k > key && isspace((unsigned char)k[-1])) *--k = 0;
            Entry *e = entry_of(entries, n, key);
            if (!strncasecmp(key, "Pad", 3))
                SDL_Log("[config-save] key='%s' e=%d line_says=%d\n", key, e ? 1 : 0, e ? (int)line_says(e, eq, c) : -1);
            if (e) {
                // PadBind's value itself uses ';' between action slots, so it must not be mistaken for a trailing comment.
                const char *comment = e->setting->kind == SET_PAD3 ? NULL : strpbrk(eq + 1, ";#");
                bool keep = e->setting->kind != SET_PAD3 && line_says(e, eq, c);
                if (keep) fputs(line, out);
                else if (comment) fprintf(out, "%.*s %s %s", (int)(eq - line + 1), line, e->value, comment);
                else fprintf(out, "%.*s %s%s", (int)(eq - line + 1), line, e->value, newline);
                e->seen = true; handled = true; ended_line = true;
            } else {
                // Removing an override must remove its old value, including duplicate entries.
                char normalized[128];
                normalize(key, normalized, sizeof normalized);
                if (!strncmp(normalized, "quest", 5) && isdigit((unsigned char)normalized[5])) handled = true;
            }
        }
        if (!handled) { fputs(line, out); ended_line = len && line[len - 1] == '\n'; }
    }
    if (in) { if (ferror(in)) ok = false; fclose(in); }
    if (!ended_line) fputs(newline, out);
    flush_section(out, entries, n, section, newline);
    for (int i = 0; i < n; i++) if (!entries[i].seen) {
        fprintf(out, "%s[%s]%s", newline, entries[i].section, newline);
        flush_section(out, entries, n, entries[i].section, newline);
    }
    if (fflush(out) || ferror(out)) ok = false;
#ifdef _WIN32
    if (_commit(_fileno(out))) ok = false;
#else
    if (fsync(fileno(out))) ok = false;
#endif
    if (fclose(out)) ok = false;
    if (!ok) { remove(temp); return fail(error, error_size, "Could not save settings; the previous file was kept."); }
    char backup[1200];
    bool backed_up = false, installed = false;
    if (companion) {
        struct stat status;
        if (snprintf(backup, sizeof backup, "%s.previous", companion) >= (int)sizeof backup ||
            !strcmp(path, companion) || !strcmp(path, staged) || !strcmp(companion, staged)) {
            remove(temp);
            return fail(error, error_size, "Invalid layout save path.");
        }
        if (!stat(backup, &status) || errno != ENOENT) {
            remove(temp);
            return fail(error, error_size, "A previous layout backup needs recovery before another template can be applied.");
        }
        if (stat(staged, &status) || !regular_file(&status)) {
            remove(temp);
            return fail(error, error_size, "Could not read the staged layout; previous files were kept.");
        }
        if (!stat(companion, &status)) {
            if (!regular_file(&status) || !move_file(companion, backup, false)) {
                remove(temp);
                return fail(error, error_size, "Could not back up the current layout; settings were kept.");
            }
            backed_up = true;
        } else if (errno != ENOENT) {
            remove(temp);
            return fail(error, error_size, "Could not read the current layout; settings were kept.");
        }
        installed = move_file(staged, companion, false);
        ok = installed;
    }
    if (ok) ok = move_file(temp, path, true);
    if (!ok) {
        remove(temp);
        if (!companion) return fail(error, error_size, "Could not save settings; the previous file was kept.");
        bool restored = backed_up ? move_file(backup, companion, true) : !installed || remove(companion) == 0;
        if (!restored)
            return fail(error, error_size, backed_up
                ? "Could not restore the previous layout. Settings were kept; recover the .previous layout backup before retrying."
                : "Could not remove the uncommitted layout. Settings were kept; remove the new layout before retrying.");
        return fail(error, error_size, "Could not save settings and layout; previous files were kept.");
    }
    config_store_loaded(c);
    if (backed_up && remove(backup))
        fprintf(stderr, "[config] Saved settings and layout, but could not remove %s\n", backup);
    return true;
}
bool config_save(const Config *c, char *error, size_t error_size) {
    return save_files(c, NULL, NULL, error, error_size);
}
bool config_save_with_companion(const Config *c, const char *staged, const char *path, char *error, size_t error_size) {
    if (!staged || !*staged || !path || !*path) return fail(error, error_size, "Invalid layout save path.");
    return save_files(c, staged, path, error, error_size);
}

void config_live_touch_combo_text(int profile,int index,char *out,size_t size) {
 if(!out||!size)return;out[0]=0;
 if(profile<0||profile>=TOUCH_LAYOUT_PROFILES||index<0||index>=TOUCH_COMBOS)return;
 SDL_LockSpinlock(&live_touch_name_lock);SDL_strlcpy(out,live_combo_order[profile][index],size);SDL_UnlockSpinlock(&live_touch_name_lock);
}

void config_live_native_ldn(char *server,size_t server_size,char *key,size_t key_size) {
 SDL_LockSpinlock(&live_ldn_lock);
 if(server)SDL_strlcpy(server,live_native_server,server_size);
 if(key)SDL_strlcpy(key,live_native_key,key_size);
 SDL_UnlockSpinlock(&live_ldn_lock);
}

int config_live_friend_requests(void) { return SDL_GetAtomicInt(&live_friend_requests); }
int config_live_friend_online_notices(void) { return SDL_GetAtomicInt(&live_friend_online_notices); }
int config_live_friend_hub_notices(void) { return SDL_GetAtomicInt(&live_friend_hub_notices); }

static SDL_AtomicInt scope_multiplier_x, scope_multiplier_y;
void config_set_scope_speeds(float x, float y) {
    set_float(&scope_multiplier_x, x);
    set_float(&scope_multiplier_y, y);
}
float config_live_scope_x(void) { float v = get_float(&scope_multiplier_x); return v > 0 ? v : 1.f; }
float config_live_scope_y(void) { float v = get_float(&scope_multiplier_y); return v > 0 ? v : 1.f; }

int config_live_friend_status(void){return SDL_GetAtomicInt(&live_friend_status);}

