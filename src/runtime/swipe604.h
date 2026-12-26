#pragma once
#include <stdint.h>
// Require two distinct motion samples. UP cannot establish a new outer gesture.
struct Outer604 {
    uint64_t first;
    bool accept(float d,float outer,float height,uint64_t now,bool up){
        if(up || d<outer+height*.006f){first=0;return false;}
        if(!first || now<first){first=now;return false;}
        return now-first>=6000000ull;
    }
};
struct Sequence604 {
    enum Phase {Off,Queued,Keys,Release,Stick,Done};
    Phase phase;
    uint32_t poll,hunter;
    uint64_t since;
    void update(uint32_t sample,uint32_t player,uint64_t now,bool blocked){
        if(phase==Off || phase==Done)return;
        uint32_t tick=sample>>2;
        bool held=(sample&3)==3,any=(sample&3)!=0;
        if(phase==Queued){
            if(blocked || held || !player)return;
            phase=Keys;poll=tick;since=now;hunter=player;return;
        }
        if(blocked || hunter!=player || now<since){phase=Done;return;}
        uint32_t elapsed=(tick-poll)&0x3fffffffu;
        if(phase==Keys && held && elapsed>=2){
            phase=Release;poll=tick;since=now;
        }else if(phase==Release && elapsed && !any){
            phase=Stick;poll=tick;since=now;
        }else if(phase==Stick && (any || elapsed>=2 || now-since>=40000000ull))phase=Done;
    }
};
