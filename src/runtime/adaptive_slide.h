#pragma once
#include <stdint.h>
// A decision is permanent for this finger. Boundary time belongs to hold mode.
static inline int adaptive_slide_decision(int previous, uint64_t elapsed_ns, bool second_button) {
    if (previous) return previous;
    if (elapsed_ns >= 200000000ull) return 1;  // hold-and-slide
    return second_button ? 2 : 0;                   // release-deferred slide combo
}

// A real event may arrive after a render-timer hold decision. Its source time
// wins only when it proves the a second button was reached before 200ms.
static inline int adaptive_slide_event_decision(int previous, uint64_t elapsed_ns, bool second_button) {
    if (previous == 2) return previous;
    if (second_button && elapsed_ns < 200000000ull) return 2;
    return adaptive_slide_decision(previous, elapsed_ns, second_button);
}

// Fast second-button contact itself is sufficient movement evidence. A second button
// still has to be hit by the normal combination collector.
static inline bool adaptive_slide_has_moved(bool distance_moved, int mode, int adaptive_mode, int choice) {
    return distance_moved || (mode == adaptive_mode && choice == 2);
}
