// fix177: independent two-axis drag integration, using fix176 camera-unit conventions.
#pragma once
#include <math.h>
static inline float scope_drag_clamp(float value, float lo, float hi) {
    return value < lo ? lo : value > hi ? hi : value;
}
static inline float scope_drag_pitch(float normalized, float degree_delta) {
    if (!isfinite(normalized)) normalized = 0.0f;
    normalized = scope_drag_clamp(normalized, -100.0f, 100.0f);
    float degrees = normalized * (normalized < 0 ? 0.30f : 0.45f);
    degrees = scope_drag_clamp(degrees + degree_delta, -30.0f, 45.0f);
    return degrees / (degrees < 0 ? 0.30f : 0.45f);
}
