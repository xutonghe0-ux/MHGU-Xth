// Mouse look on the hunt camera's own angles (runtime/hle/mousecam.c)
#pragma once
#include <stdbool.h>
#include <stdint.h>

enum { WEAPON_BOW = 1, WEAPON_BOWGUN };  // (runtime/hle/weapon.c)
uint32_t weapon_hunter(void);
int weapon_type(void);  // game's weapon id, 0..4 / 6..15; -1 when unknown
int weapon_drawn(void);
int weapon_sheathed(void);       // 1 only after the sheathe animation (Valor special sheathe included) finished
int weapon_ranged(uint32_t hunter);
uint16_t weapon_selected_ammo(void);
bool weapon_aiming(uint32_t hunter);
bool mousecam_hunter_aiming(uint32_t hunter);  // native aiming action query, including weapon-specific aim actions
bool weapon_moving(uint32_t hunter);
unsigned weapon_action(uint32_t hunter);  // st << 16 | no
int weapon_bow_type(void);
bool weapon_art_ready545(int slot);
uint64_t weapon_art_buttons(int slot);  // slots 0..2, resolved from the game's current control options; 0 if unknown
void mousecam_lock_shot(void);         // (each update of the hunter, hle/itembar.c)
// A single touch on the Bow's charge key; counts never enter the camera accumulator.
void mousecam_bow_drag_begin(uint32_t hunter, int type);
void mousecam_bow_drag_add(float dx, float dy);
void mousecam_bow_drag_end(bool cancel);
void mousecam_bow_drag_reset(void);
struct Cpu;
void mousecam_bow_charge_tick(struct Cpu *c);  // local hunter, before native action dispatch

void mousecam_init(void);              // hooks the quest camera's stick handler
bool mousecam_active(void);            // the hunt camera takes the mouse now (its stick handler ran just now)
void mousecam_status(void);            // log where the hunt camera looks (control command "camstat")
void mousecam_add(float dx, float dy);  // counts the mouse moved (x right, y down; any thread)
// The lock-on's next large monster (runtime/touch.cpp's target control): the hunt camera takes it on its next update
void mousecam_target_cycle(int dir);                  // any thread

// Independently implemented aiming-finger elevation inbox, in degrees.
void reticle_lift_add(float degrees);
void drag606(uint32_t,float,float);
void reticle_bow_drag_add(float yaw_degrees, float pitch_degrees);

void reticle_lift_update(struct Cpu *context, uint32_t hunter);  // real native aim query, independent of camera timestamps

// Native icon slots, published by the game's target-camera update.
bool mousecam_target_tap530(int slot);
bool mousecam_target_toggle530(void);
bool mousecam_target_locked530(void);
unsigned mousecam_target_slots530(void);
bool mousecam_target_center530(bool ready);

void bow_screen607(uint32_t h,float x,float y,bool aim);

bool scope611(uint32_t h);
void point611_add(uint32_t h,float u,float v);
void gyro611_add(uint32_t h,float yaw,float pitch);

int weapon_charge615(void);
int weapon_feedback672(int active);
