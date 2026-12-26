#pragma once
#include <stdint.h>
#include <stdbool.h>
#include <math.h>
static inline int32_t hbg_turn603(float degrees,bool inverse){
    if(!isfinite(degrees))return 0;
    return (int32_t)lrintf(remainderf(degrees,360.f)*(inverse?-1.f:1.f)*(65536.f/360.f));
}
static inline uint32_t hbg_yaw603(uint32_t heading,int32_t turn){
    return (heading+(uint32_t)turn)&65535u;
}
