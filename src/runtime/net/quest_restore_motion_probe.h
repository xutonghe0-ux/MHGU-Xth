#pragma once
#include <stdint.h>
// Pure argument planning. No guest reads, writes, or calls.
typedef struct {
    uint32_t online,quest,life,enabled,loaded,component,layers,motion,flags;
    uint32_t hp,max_hp,frame_bits,max_frame_bits,speed_bits,blend_bits;
} RestoreMotionInput;
typedef struct {uint32_t motion,flags,frame_bits,speed_bits;} RestoreMotionPlan;
static int restore_motion_plan(const RestoreMotionInput *in,RestoreMotionPlan *out) {
    if(in->online||!in->quest)return 1;
    if((in->life!=1&&in->life!=2)||!in->enabled||in->loaded!=1||in->component>=2)return 2;
    if(!in->hp||in->hp>in->max_hp||in->max_hp>100000000u)return 3;
    if(!in->layers||in->layers>8||in->motion==65535u||in->motion>65535u||((in->motion>>8)&15)>=8)return 4;
    if(in->blend_bits&0x7fffffffu)return 6; // don't interrupt an active blend
    union {uint32_t bits;float value;} f={in->frame_bits},m={in->max_frame_bits},s={in->speed_bits};
    if((in->frame_bits&0x7f800000u)==0x7f800000u||(in->max_frame_bits&0x7f800000u)==0x7f800000u||
       (in->speed_bits&0x7f800000u)==0x7f800000u||f.value<0||m.value<=0||m.value>10000000.0f||f.value>m.value||s.value<=0||s.value>16)return 5;
    out->motion=in->motion;out->flags=in->flags&~0x20000u; // setter's frame argument is absolute
    out->frame_bits=in->frame_bits;out->speed_bits=in->speed_bits;
    return 0;
}
