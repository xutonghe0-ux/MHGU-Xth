#pragma once
#include <stdbool.h>
#include <math.h>
// Latch exhaustion until the current (food-adjusted) maximum is restored.
// Unknown samples never generate R. A manual R source is not affected.
static inline bool auto_run_stamina(bool *rest,float current,float maximum) {
    if (!isfinite(current)||!isfinite(maximum)||maximum<=0||maximum>10000||current<0||current>maximum+.05f) return false;
    if (*rest) {
        if(current>=maximum-.001f) *rest=false;
    } else if(current<=150.f && current<maximum-.001f) *rest=true;
    return !*rest;
}
// main 1.4.0: +2749 bit 6 is maintained by the Valor hold/transition
// updates (4e201c, 4e2808, 4e3138), even when bit 0 reports "sheathed".
// The dispatcher at 4cbfcc maps 115/122 to hold, 116/119 to entry,
// 117/124 to followups; explicitly reject the surrounding chain before
// its first update has had a chance to set bit 6. Weapon moves fail closed.
static inline bool auto_run_sheathed(unsigned flags, unsigned drawn, unsigned action_group, unsigned action_no) {
    if ((flags&0x41u) || drawn || action_group>2) return false;
    if (action_group==1 && ((action_no>=0x114 && action_no<=0x124) ||
                           action_no==0x178 || action_no==0x179 ||
                           (action_no>=0x17e && action_no<=0x181))) return false;
    // 4e252c can continue into the moving followups 2:30 / 2:31.
    if (action_group==2 && (action_no==0x30 || action_no==0x31)) return false;
    return true;
}
static inline bool auto_run_enabled(bool option, bool in_quest, bool town) {
    return in_quest ? option : town;
}
static inline bool auto_run_radius(bool was_running,float distance,float radius) {
    return radius>0 && distance>radius*(was_running?1.45f:1.60f);
}
