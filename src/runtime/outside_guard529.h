#pragma once
#include <stdint.h>
struct OutsideGuard529 {
    uint64_t token=0,since=0,epoch=0;
    void update(uint64_t value,uint64_t now){if(value!=token){token=value;since=now;++epoch;}}
    bool permits(uint64_t gesture_epoch,uint64_t down,uint64_t now)const{
        return token && gesture_epoch==epoch && down>=since && now>=down &&
            down-since>=300000000ull && now-since>=300000000ull;
    }
};
