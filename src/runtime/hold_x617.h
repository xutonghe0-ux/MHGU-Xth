#pragma once
#include <cstdint>
// Contact-owned X hold. Only the native Valor gate may defer the first X.
struct HoldX617 {
    int action=0,phase=0;
    uint32_t owner=0,poll=0;
    uint64_t since=0;
    int update(int choice,uint32_t hunter,uint32_t sample,uint64_t now,int gate,bool release,bool pre){
        if(release || !hunter || (owner && owner!=hunter)){*this={};return 0;}
        if(action!=choice){*this={};action=choice;owner=hunter;phase=pre && gate==1?1:3;}
        if(phase==1){
            if(gate==1)return 1;
            phase=2;poll=sample;since=now;return 0;
        }
        if(phase==2){
            if(pre && gate==1){phase=1;return 1;}
            if(sample==poll && now-since<50000000ull)return 0;
            phase=3;
        }
        return phase==3?2:0;
    }
};
