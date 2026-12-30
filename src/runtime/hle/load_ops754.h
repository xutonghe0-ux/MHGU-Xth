#pragma once
#include <stdint.h>
#include <string.h>

// Deflate matches may overlap: only copy a full block when its source is entirely before the destination.
// The byte tail is deliberate; memcpy/memmove of a whole overlapping match has different semantics.
static inline void inflate_match754(uint8_t *out, unsigned dist, unsigned len) {
    const uint8_t *from = out - dist;
    if (len >= 16 && dist == 1) { memset(out, from[0], len); return; }
    if (dist >= 16) {
        while (len >= 16) { memcpy(out, from, 16); out += 16; from += 16; len -= 16; }
    }
    while (len > 2) { *out++ = *from++; *out++ = *from++; *out++ = *from++; len -= 3; }
    if (len) { *out++ = *from++; if (len > 1) *out = *from; }
}

// Kept in its own translation unit: the guest CPU helpers use several names also present in arm_neon.h.
uint32_t adler_bytes754(uint32_t adler, const uint8_t *p, uint32_t len);
