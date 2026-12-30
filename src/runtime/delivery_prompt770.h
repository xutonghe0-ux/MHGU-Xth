#pragma once
#include <math.h>
#include <stdbool.h>

// Collect the bottom dialog independently of the general popup detector.
// The paired name and message panels can be split into border and text draws.
enum { DELIVERY_NAME = 1, DELIVERY_MESSAGE = 2, DELIVERY_ROW = 4,
       DELIVERY_YES = 8, DELIVERY_NO = 16 };
static inline unsigned delivery_piece771(float x, float y, float z, float w, float h) {
    if (y < 540 || y > 712 || x < -5 || x > 624 || z < 90 || z >= 110) return 0;
    unsigned bits = 0;
    if (x < 280 && y >= 545 && y <= 590) bits |= DELIVERY_NAME;
    if (y >= 594 && y <= 655 && (x < 125 || fabsf(w) > 210 || x > 585))
        bits |= DELIVERY_MESSAGE;
    if (y >= 662 && y <= 693 && x >= 20 && x <= 300) {
        bits |= DELIVERY_ROW;
        if (fabsf(y-669) <= 3 && fabsf(fabsf(w)-1) < .2f && fabsf(fabsf(h)-1) < .2f) {
            if (fabsf(x-93) <= 5) bits |= DELIVERY_YES;
            if (fabsf(x-233) <= 5) bits |= DELIVERY_NO;
        }
    }
    return bits;
}
static inline bool delivery_shape771(unsigned bits, bool cursor) {
    const unsigned markers = bits & (DELIVERY_YES | DELIVERY_NO);
    const bool highlight = markers == DELIVERY_YES || markers == DELIVERY_NO;
    return (bits & DELIVERY_MESSAGE) && (bits & (DELIVERY_NAME | DELIVERY_ROW)) &&
           (cursor || highlight);
}

static inline void delivery_map770(float aspect, float *t) {
    if (!(aspect > 0)) aspect = 16.f/9;
    t[0] = 1.25f * fminf(1.f, (16.f/9) / aspect);
    t[2] = 1.25f * fminf(1.f, aspect / (16.f/9));
    t[1] = 640.f - 312.f * t[0];
    t[3] = 360.f - 627.f * t[2];
}

// village_point512 has already removed letterboxing and aspect correction.
static inline int delivery_hit770(float x, float y) {
    float t[4];
    delivery_map770(16.f/9, t);
    x = (x - t[1]) / t[0];
    y = (y - t[3]) / t[2];
    if (x < 8 || x > 618 || y < 544 || y > 710) return -2;
    if (fabsf(y - 680) > 24) return -1;
    if (fabsf(x - 93) <= 58) return 0;
    if (fabsf(x - 233) <= 58) return 1;
    return -1;
}
