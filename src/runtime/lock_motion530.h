#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <math.h>
#include <string.h>
typedef struct {
    uint32_t enemy,id;
    uint64_t sampled,quiet;
    float x,y,z;
    bool moved;
} LockMotion530;
static inline void lock_motion_reset530(LockMotion530 *s){memset(s,0,sizeof *s);}
// Position hysteresis filters animation noise. A stop is one event, not a held L.
static inline bool lock_motion_sample530(LockMotion530 *s,uint32_t enemy,uint32_t id,
                                         float x,float y,float z,uint64_t now){
    if(!enemy || !isfinite(x)||!isfinite(y)||!isfinite(z)){
        lock_motion_reset530(s);return false;
    }
    if(s->enemy!=enemy || s->id!=id || !s->sampled || now<s->sampled || now-s->sampled>500000000ull){
        LockMotion530 fresh={enemy,id,now,now,x,y,z,false};*s=fresh;return false;
    }
    if(now-s->sampled<30000000ull)return false;
    float dx=x-s->x,dy=y-s->y,dz=z-s->z;
    float dt=(float)(now-s->sampled)*1e-9f;
    bool moving=dx*dx+dy*dy+dz*dz > (8.f*dt)*(8.f*dt);
    s->x=x;s->y=y;s->z=z;s->sampled=now;
    if(moving){s->moved=true;s->quiet=now;return false;}
    if(s->moved && now-s->quiet>=200000000ull){s->moved=false;return true;}
    return false;
}
