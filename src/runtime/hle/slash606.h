#pragma once
#include <stdint.h>
#include <stdbool.h>
#include <math.h>
static inline bool sector606(uint32_t lr,uint32_t stage,uint32_t sample){
    return (((sample>>2)-(stage>>2))&0x3fffffffu)<=3 &&
        (lr==0x13991fcu || lr==0x139921cu || lr==0x13993a8u || lr==0x1399434u);
}
static inline uint16_t angle606(int x,int y){
    return (x||y)?(uint16_t)lrintf(atan2f((float)y,(float)x)*(65536.f/6.28318530718f)):0;
}
