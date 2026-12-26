#pragma once
// Load the two UI effects from the user's mounted RomFS, outside the audio/UI callbacks.
// Unsupported/missing local resources produce no replacement sound.
void se_sound_prepare(void);
void se_switch_trigger(void);
void se_mix_success_trigger(void);
void se_switch_mix(float *output, int frames, int rate, int channels);
