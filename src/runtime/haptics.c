// The phone's vibration (Android): its vibrator through com.mhgu.xth.Haptics (android/app/src/main/java), by JNI
// from SDL's main thread.
//   haptics_tap     the phone's key click when a touch button goes down ([Touch] Vibration)
//   haptics_rumble  the game's rumble ([Controls] PhoneRumble), with or without a controller: one-shots of RUMBLE_MS
//                   renewed every RENEW_NS while it lasts (a stalled main thread cannot leave the phone buzzing), a new
//                   strength when it moves enough, stopped at once at 0. Nothing crosses JNI while nothing changes.
//   haptics_stop    the app going to the background (runtime/ui.c)
// Elsewhere these do nothing.
#include "haptics.h"

#ifdef __ANDROID__
#include <jni.h>
#include <math.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdlib.h>

#include <SDL3/SDL.h>

#include "config.h"
#include "rt.h"

JNIEXPORT jint JNICALL Java_com_mhgu_xth_Haptics_scaledAmplitude(JNIEnv *env, jclass cls, jint value) {
    (void)env;
    (void)cls;
    if (!config_live_touch_vibration()) return 0;
    return (jint)haptics_scale((unsigned)value, config_live_touch_vibration_strength(), 255);
}


#define TAP_NS        25000000ull  // clicks closer together than this are one
#define RUMBLE_MS     120          // each one-shot's length
#define RENEW_NS      90000000ull  // renewed this often while the rumble lasts (before it runs out: no gap)
#define CHANGE_NS     20000000ull  // a new strength at most this often (the game sends one every 5 ms)
#define CHANGE_AMP    20           // and only when it moved more than this (amplitude 1..255)
#define TAP_RESUME_NS 20000000ull  // a click replaces the rumble on the motor: the rumble again this long after
#define FLOOR         1311         // the stronger motor under 2 %: off (a fade's tail, that the phone would buzz with)

// Haptics.java, looked for once on first use, by the activity's class loader (FindClass from a native thread only
// sees the system's classes). 0: not yet, 1: there, -1: not (no class or no vibrator: never tried again).
static int ready;
static jclass cls;
static jmethodID m_roar, m_double, m_tap, m_rumble, m_stop;
static bool amp_control;  // (without it the phone picks the strength: only starts, renewals and stops are sent)

// Only recent keys matter. Never suppress an unrelated key on overflow.
static bool accept_click(uint64_t key, uint64_t now) {
    static struct { uint64_t key, ns; bool valid; } recent[64];
    unsigned oldest = 0;
    for (unsigned i = 0; i < 64; ++i) {
        if (recent[i].valid && recent[i].key == key) {
            if (now - recent[i].ns < TAP_NS) return false;
            oldest = i;
            break;
        }
        if (!recent[i].valid || recent[i].ns < recent[oldest].ns) oldest = i;
    }
    recent[oldest].key = key;
    recent[oldest].ns = now;
    recent[oldest].valid = true;
    return true;
}
static int rumble_amp;                  // the amplitude playing (1..255; 0: none)
static uint64_t rumble_ns, rumble_due;  // when it was sent, when it must be renewed

static void clear_exception(JNIEnv *env) {
    if ((*env)->ExceptionCheck(env)) (*env)->ExceptionClear(env);
}

// (in the caller's local frame)
static jclass find_class(JNIEnv *env) {
    jobject act = (jobject)SDL_GetAndroidActivity();
    if (!act || (*env)->ExceptionCheck(env)) return NULL;
    jmethodID get_loader = (*env)->GetMethodID(env, (*env)->GetObjectClass(env, act), "getClassLoader",
                                               "()Ljava/lang/ClassLoader;");
    if (!get_loader) return NULL;
    jobject loader = (*env)->CallObjectMethod(env, act, get_loader);
    if (!loader || (*env)->ExceptionCheck(env)) return NULL;
    jmethodID load = (*env)->GetMethodID(env, (*env)->GetObjectClass(env, loader), "loadClass",
                                         "(Ljava/lang/String;)Ljava/lang/Class;");
    jstring name = load ? (*env)->NewStringUTF(env, "com.mhgu.xth.Haptics") : NULL;
    if (!name) return NULL;
    jclass c = (jclass)(*env)->CallObjectMethod(env, loader, load, name);
    return (*env)->ExceptionCheck(env) ? NULL : c;
}

static JNIEnv *jni(void) {
    if (ready < 0) return NULL;
    JNIEnv *env = (JNIEnv *)SDL_GetAndroidJNIEnv();
    if (!env || ready > 0) return env;
    ready = -1;
    if ((*env)->PushLocalFrame(env, 16) < 0) { clear_exception(env); return NULL; }
    jclass c = find_class(env);
    jint caps = 0;  // (Haptics.caps(): 0 no vibrator, 1 on / off only, 2 amplitude control)
    if (c) {
        m_tap = (*env)->GetStaticMethodID(env, c, "tap", "()V");
        m_rumble = m_tap ? (*env)->GetStaticMethodID(env, c, "rumble", "(II)V") : NULL;
        m_double = m_rumble ? (*env)->GetStaticMethodID(env, c, "doubleStrike", "(I)V") : NULL;
        m_roar = m_double ? (*env)->GetStaticMethodID(env, c, "tigrexRoar", "(I)V") : NULL;
        m_stop = m_roar ? (*env)->GetStaticMethodID(env, c, "stop", "()V") : NULL;
        jmethodID m_caps = m_stop ? (*env)->GetStaticMethodID(env, c, "caps", "()I") : NULL;
        if (m_caps) caps = (*env)->CallStaticIntMethod(env, c, m_caps);
        if ((*env)->ExceptionCheck(env)) caps = 0;
        if (caps > 0) cls = (jclass)(*env)->NewGlobalRef(env, c);
    }
    clear_exception(env);
    (*env)->PopLocalFrame(env, NULL);
    if (!c) LOG("[Xth] haptics com.mhgu.xth.Haptics not found: the phone does not vibrate\n");
    else if (!cls) LOG("[Xth] haptics no vibrator\n");
    else LOG("[Xth] haptics vibrator%s\n", caps >= 2 ? ", amplitude control" : " (on / off only)");
    if (!cls) return NULL;
    amp_control = caps >= 2;
    ready = 1;
    return env;
}

static void call(JNIEnv *env, jmethodID m, ...) {
    va_list ap;
    va_start(ap, m);
    (*env)->CallStaticVoidMethodV(env, cls, m, ap);
    va_end(ap);
    clear_exception(env);
}

void haptics_prepare(void) {
    // caps() caches the motor, attributes and click effect without playing it.
    if (!jni() && ready < 0) ready = 0; // retry on real input if startup was early
}

typedef struct {
    unsigned duration_ms;
    unsigned amplitude;
} VibrationSegment;

typedef struct {
    VibrationSegment segments[6];
    unsigned count;
    unsigned duration_ms;
} VibrationPattern;

static const VibrationPattern monster_warning = {
    {{80,100}, {251,0}, {20,50}, {20,0}, {40,80}, {40,110}}, 6, 451
};
static const VibrationPattern spirit_third = {
    {{60,200}, {412,0}, {100,255}}, 3, 572
};
static const VibrationPattern spirit_first = {{{80,255}}, 1, 80};
static const VibrationPattern roundslash = {{{871,200}}, 1, 871};
static const VibrationPattern gs_moving_slash = {{{308,200}}, 1, 308};
static const VibrationPattern gs_charged_slash = {{{400,200}}, 1, 400};
static const VibrationPattern lance_charge_end = {{{200,200}}, 1, 200};
static const VibrationPattern hammer_spin = {{{70,160}}, 1, 70};
static const VibrationPattern hammer_impact = {{{50,255}}, 1, 50};
static const VibrationPattern valor_and_uppercut = {{{300,200}}, 1, 300};
static const VibrationPattern weapon_stage = {{{40,255}}, 1, 40};

static const VibrationPattern *custom_pattern(int effect) {
    switch (effect) {
    case HAPTIC_ROAR: return &monster_warning;
    case HAPTIC_DOUBLE: return &spirit_third;
    case HAPTIC_SPIRIT_I: return &spirit_first;
    case HAPTIC_ROUND: return &roundslash;
    case HAPTIC_WEAPON_STAGE: return &weapon_stage;
    case HAPTIC_GS_MOVING_SLASH: return &gs_moving_slash;
    case HAPTIC_GS_CHARGED_SLASH: return &gs_charged_slash;
    case HAPTIC_GS_VALOR:
    case HAPTIC_HAMMER_UP: return &valor_and_uppercut;
    case HAPTIC_HAMMER_SPIN: return &hammer_spin;
    case HAPTIC_HAMMER_IMPACT: return &hammer_impact;
    case HAPTIC_HAMMER_HOME: return &gs_moving_slash;
    case HAPTIC_LANCE_CHARGE_END: return &lance_charge_end;
    default: return NULL;
    }
}

static unsigned pattern_percent(const VibrationPattern *pattern) {
    return pattern == &monster_warning ? config_live_monster_vibration_strength()
                                       : config_live_weapon_vibration_strength();
}

static bool custom_enabled(const VibrationPattern *pattern) {
    if (!pattern_percent(pattern)) return false;
    return pattern == &monster_warning ? config_live_monster_attack_vibration()
                                       : config_live_weapon_extra_vibration();
}

static uint64_t softDue561, priority561;
static struct {
    const VibrationPattern *pattern;
    uint64_t start_ns;
    SDL_JoystickID pad_id;
    unsigned segment;
    unsigned percent;
} gamepad_wave;
static const VibrationPattern *phone_pattern;

static void stop_gamepad_wave(void) {
    if (gamepad_wave.pad_id) {
        SDL_Gamepad *target = SDL_GetGamepadFromID(gamepad_wave.pad_id);
        if (target) SDL_RumbleGamepad(target, 0, 0, 0);
    }
    gamepad_wave.pattern = NULL;
    gamepad_wave.pad_id = 0;
}

bool haptics_gamepad_update(SDL_Gamepad *pad) {
    const VibrationPattern *pattern = gamepad_wave.pattern;
    if (!pattern) return false;
    SDL_JoystickID id = pad ? SDL_GetGamepadID(pad) : 0;
    if (!id || (gamepad_wave.pad_id && gamepad_wave.pad_id != id) ||
        !config_live_vibration_to_gamepad() || !custom_enabled(pattern)) {
        stop_gamepad_wave();
        return false;
    }
    uint64_t elapsed_ms = (plat_now_ns() - gamepad_wave.start_ns) / 1000000ull;
    unsigned end = 0;
    for (unsigned i = 0; i < pattern->count; ++i) {
        end += pattern->segments[i].duration_ms;
        if (elapsed_ms >= end) continue;
        unsigned percent = pattern_percent(pattern);
        if (i != gamepad_wave.segment || percent != gamepad_wave.percent) {
            Uint16 strength = (Uint16)haptics_scale(pattern->segments[i].amplitude * 257u, percent, 65535);
            gamepad_wave.percent = percent;
            if (!SDL_RumbleGamepad(pad, strength, strength, strength ? (Uint32)(end - elapsed_ms) : 0)) {
                stop_gamepad_wave();
                return false;
            }
            gamepad_wave.pad_id = id;
            gamepad_wave.segment = i;
        }
        return true;
    }
    stop_gamepad_wave();
    return false;
}

static void start_custom_vibration(int effect, const VibrationPattern *pattern, uint64_t now) {
    if (!custom_enabled(pattern)) return;
    if (gamepad_wave.pattern == &monster_warning &&
        now - gamepad_wave.start_ns < monster_warning.duration_ms * 1000000ull) return;
    if (phone_pattern == &monster_warning && now < priority561) return;
    if (config_live_vibration_to_gamepad()) {
        stop_gamepad_wave();
        gamepad_wave.pattern = pattern;
        gamepad_wave.start_ns = now;
        gamepad_wave.segment = pattern->count;
        return;
    }

    JNIEnv *env = jni();
    if (!env) return;
    unsigned percent = pattern_percent(pattern);
    if (effect == HAPTIC_ROAR) call(env, m_roar, (jint)percent);
    else if (effect == HAPTIC_DOUBLE) call(env, m_double, (jint)percent);
    else call(env, m_rumble, (jint)haptics_scale(pattern->segments[0].amplitude, percent, 255),
              (jint)pattern->duration_ms);
    phone_pattern = pattern;
    priority561 = now + pattern->duration_ms * 1000000ull;
    rumble_amp = 0;
    softDue561 = 0;
}

void haptics_swipe561(int soft, int strong) {
    uint64_t now = plat_now_ns();
    const VibrationPattern *pattern = custom_pattern(strong);
    if (pattern) {
        start_custom_vibration(strong, pattern, now);
        return;
    }
    if (now < priority561) return;
    int touch_percent = config_live_touch_vibration_strength();
    if (!config_live_touch_vibration() || !touch_percent) soft = strong = 0;
    if ((!strong && !soft && !softDue561) || (!strong && soft && now < softDue561)) return;
    JNIEnv *env = jni();
    if (!env) return;
    rumble_amp = 0;
    if (strong) {
        int amp = strong == HAPTIC_ARC ? 120 : strong == HAPTIC_RANGE ? 160 : 255;
        int ms = strong == HAPTIC_ARC ? 10 : strong == HAPTIC_RANGE ? 20 : 40;
        priority561 = now + ms * 1000000ull;
        call(env, m_rumble, (jint)haptics_scale(amp, touch_percent, 255), (jint)ms);
        softDue561 = 0;
    } else if (soft) {
        call(env, m_rumble, (jint)haptics_scale(24, touch_percent, 255), (jint)(amp_control ? 100 : 4));
        softDue561 = now + 90000000ull;
    } else {
        call(env, m_stop);
        softDue561 = 0;
    }
}

void haptics_tap(uint64_t key) {
    if (!config_live_touch_vibration() || !config_live_touch_vibration_strength()) return;
    uint64_t now = plat_now_ns();
    // A normal click must not replace a charge-stage pulse on the same motor.
    if (now < priority561) return;

    JNIEnv *env = jni();
    if (!env) return;
    if (!accept_click(key, now)) return;
    call(env, m_tap);
    if(softDue561)softDue561=now+TAP_RESUME_NS;
    if (rumble_amp && rumble_due > now + TAP_RESUME_NS) rumble_due = now + TAP_RESUME_NS;
}

void haptics_rumble(uint32_t v) {
    static int previous_percent = 100;
    int percent = config_live_vibration_strength();
    if (previous_percent != percent) {
        previous_percent = percent;
        rumble_due = 0;
        if (!percent && rumble_amp && !phone_pattern && !softDue561) {
            JNIEnv *env = jni();
            if (env) call(env, m_stop);
            rumble_amp = 0;
        }
    }
    uint64_t now = plat_now_ns();
    if (phone_pattern) {
        if (now >= priority561) {
            phone_pattern = NULL;
        } else if (config_live_vibration_to_gamepad() || !custom_enabled(phone_pattern)) {
            JNIEnv *env = jni();
            if (env) call(env, m_stop);
            phone_pattern = NULL;
            priority561 = 0;
        }
    }
    if (!percent) return;
    if(softDue561 || (priority561 && plat_now_ns()<priority561))return;
    priority561=0;
    uint32_t lo = v >> 16, hi = v & 0xFFFF, s = lo > hi ? lo : hi;
    bool on = s >= FLOOR && config_live_phone_rumble();
    if (!on && !rumble_amp) return;  // (nothing playing, nothing wanted: almost always, and no JNI)
    JNIEnv *env = jni();
    if (!env) return;
    if (!on) {
        call(env, m_stop);
        rumble_amp = 0;
        return;
    }
    // (a phone's small motor is hardly felt under ~60: a floor, and a curve that lifts the weak values)
    int amp = amp_control ? 50 + (int)(205.0f * powf(s / 65535.0f, 0.7f) + 0.5f) : 255;
    if (amp > 255) amp = 255;
    bool change = !rumble_amp || (abs(amp - rumble_amp) > CHANGE_AMP && now - rumble_ns >= CHANGE_NS);
    if (!change && now < rumble_due) return;
    call(env, m_rumble, (jint)haptics_scale(amp, config_live_vibration_strength(), 255), (jint)RUMBLE_MS);
    rumble_amp = amp, rumble_ns = now, rumble_due = now + RENEW_NS;
}

void haptics_stop(void) {
    stop_gamepad_wave();
    phone_pattern = NULL;
    softDue561 = priority561 = 0;
    if (ready <= 0) return;  // (nothing was ever sent)
    JNIEnv *env = jni();
    if (env) call(env, m_stop);
    rumble_amp = 0;
}

#else
void haptics_prepare(void) {}
void haptics_swipe561(int soft,int strong){(void)soft;(void)strong;}
void haptics_tap(uint64_t key) { (void)key; }
void haptics_rumble(uint32_t v) { (void)v; }
void haptics_stop(void) {}
bool haptics_gamepad_update(struct SDL_Gamepad *pad) { (void)pad; return false; }
#endif
