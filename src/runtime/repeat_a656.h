#pragma once
#include <stdint.h>
// 20ms start-to-start, 10ms down. Always expose release before another down.
struct RepeatA656 {
    bool active=false, down=false;
    uint64_t pressed=0, next=0;
    bool update(bool held,uint64_t now) {
        if(!held){*this={};return false;}
        if(!active){active=down=true;pressed=now;next=now+20000000ull;return true;}
        if(down){if(now-pressed>=10000000ull)down=false;return down;}
        if(now>=next){down=true;pressed=now;next=now+20000000ull;return true;}
        return false;
    }
};
