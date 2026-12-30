// Switch GU 1.4.0. The sound request metadata stores the vibration waveform
// ID at +0x52. The playback helper looks it up before loading the waveform.
#include "../config.h"
#include "../hle.h"

#define FN_SOUND_VIBRATION 0x6e0d80u
#define FN_VIBRATION_WAVE  0xa6ae80u

static _Thread_local bool in_sound_vibration;
static _Thread_local uint32_t sound_request;

static void sound_vibration(Cpu *cpu) {
    bool previous_active = in_sound_vibration;
    uint32_t previous_request = sound_request;
    in_sound_vibration = true;
    sound_request = cpu->r[2];
    fnhook_call_original(cpu, FN_SOUND_VIBRATION);
    sound_request = previous_request;
    in_sound_vibration = previous_active;
}

static void vibration_wave(Cpu *cpu) {
    uint32_t waveform = cpu->r[1];
    // Enemy sound banks bind the standard roar request to their native
    // waveform. Tigrex also binds two alternate roar requests to wave 32.
    bool roar = (sound_request == 151 && waveform > 0 && waveform < 100) ||
                (waveform == 32 && (sound_request == 154 || sound_request == 157));
    if (in_sound_vibration && roar && !config_live_monster_roar_vibration()) {
        cpu->r[0] = 0;  // No waveform. The actual audio uses a separate call.
        return;
    }
    fnhook_call_original(cpu, FN_VIBRATION_WAVE);
}

void native_roar_vibration_init(void) {
    fnhook_set(FN_SOUND_VIBRATION, hle_register("Xth:sound_vibration", sound_vibration));
    fnhook_set(FN_VIBRATION_WAVE, hle_register("Xth:vibration_wave", vibration_wave));
}
