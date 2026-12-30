// The phone's vibration (Android: runtime/haptics.c -> com.mhgu.xth.Haptics by JNI): a click for the touch
// The phone's vibration (Android: runtime/haptics.c -> com.mhgu.xth.Haptics by JNI): a click for the touch
// controls' buttons and the game's rumble. Elsewhere these do nothing (a controller rumbles itself: host_input.c).
#pragma once
#include <stdint.h>
#include <stdbool.h>

static inline unsigned haptics_scale(unsigned amplitude, unsigned percent, unsigned maximum) {
    if (!amplitude || !percent) return 0;
    unsigned scaled = (amplitude * percent + 50u) / 100u;
    if (scaled > maximum) return maximum;
    return scaled ? scaled : 1u;
}


#ifdef __cplusplus
extern "C" {
#endif

// host main thread (SDL's: the events, host_input_update and the lifecycle event watch)
enum { HAPTIC_STRONG=1, HAPTIC_ARC, HAPTIC_DOUBLE, HAPTIC_ROUND, HAPTIC_RANGE, HAPTIC_SPIRIT_I, HAPTIC_ROAR, HAPTIC_WEAPON_STAGE, HAPTIC_GS_MOVING_SLASH, HAPTIC_GS_CHARGED_SLASH, HAPTIC_LANCE_CHARGE_END, HAPTIC_GS_VALOR, HAPTIC_HAMMER_UP, HAPTIC_HAMMER_HOME, HAPTIC_HAMMER_SPIN, HAPTIC_HAMMER_IMPACT };
void haptics_prepare(void);
void haptics_swipe561(int soft,int strong);
void haptics_tap(uint64_t key);           // a touch button pressed ([Touch] Vibration; at most one click per key per 25 ms)
void haptics_rumble(uint32_t v);  // every host input update: input_rumble() (low << 16 | high; [Controls] PhoneRumble)
void haptics_stop(void);          // stop at once (the app going to the background)
struct SDL_Gamepad;
bool haptics_gamepad_update(struct SDL_Gamepad *pad);

#ifdef __cplusplus
}
#endif
