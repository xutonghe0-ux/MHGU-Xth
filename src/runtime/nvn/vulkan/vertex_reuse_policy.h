// fix173: independent replacement policy for the existing fix172 vertex cache.
#pragma once
#include <stdint.h>
#include <stdbool.h>

typedef struct { uint64_t frame; uint8_t credit; bool seen; } VertexReuseHistory;
#define VERTEX_REUSE_HOT 2u
#define VERTEX_REUSE_MAX 3u
#define VERTEX_REUSE_DECAY_FRAMES 32u

static inline unsigned vertex_reuse_credit(const VertexReuseHistory *history, uint64_t frame) {
    if (!history->seen || frame < history->frame) return 0;
    uint64_t decay = (frame - history->frame) / VERTEX_REUSE_DECAY_FRAMES;
    return decay >= history->credit ? 0 : history->credit - (unsigned)decay;
}
static inline void vertex_reuse_record(VertexReuseHistory *history, uint64_t frame) {
    if (history->seen && history->frame == frame) return;
    unsigned credit = vertex_reuse_credit(history, frame);
    if (history->seen && frame > history->frame) {
        if (credit < VERTEX_REUSE_MAX) credit++;
    } else credit = 0;
    history->credit = (uint8_t)credit;
    history->frame = frame;
    history->seen = true;
}
// The caller first excludes entries used by the pending submission. Lower heat
// wins; original last-use ordering resolves equal scores. No additional scans.
static inline bool vertex_reuse_prefer(unsigned credit, uint64_t used,
                                        unsigned best_credit, uint64_t best_used) {
    return credit < best_credit || (credit == best_credit && used < best_used);
}
