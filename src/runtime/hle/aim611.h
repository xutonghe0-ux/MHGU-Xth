#pragma once
#include <math.h>
#include <stdint.h>
#include <stdbool.h>
typedef struct {uint32_t en,id,h;float yaw,pitch;} Anchor611;
static inline float clip611(float v,float limit){return fminf(limit,fmaxf(-limit,v));}
// Transform a screen ray through the current camera pitch before measuring yaw.
static inline void ray611(float u,float v,float mx,float my,float pitch,float *x,float *y){
    const float deg=57.29577951f;
    float right=(1-2*u)/mx,up=(1-2*v)/my,p=pitch/deg;
    float forward=cosf(p)-up*sinf(p);
    *x=atan2f(right,forward)*deg;
    *y=atan2f(sinf(p)+up*cosf(p),hypotf(right,forward))*deg-pitch;
}
static inline void relative611(Anchor611 *a,uint32_t h,uint32_t en,uint32_t id,
    float yaw,float pitch,float mx,float my,float *x,float *y){
    if(a->en==en && a->id==id && a->h==h){
        *x+=remainderf(yaw-a->yaw,360.f);*y+=pitch-a->pitch;
    }
    a->en=en;a->id=id;a->h=h;a->yaw=yaw;a->pitch=pitch;
    float p=clip611(pitch,45.f);
    float horizontal=atanf(.60f*cosf(p/57.29578f)/mx)*57.29578f;
    float vertical=atanf(.60f/my)*57.29578f;
    *x=yaw+clip611(remainderf(*x-yaw,360.f),horizontal);
    *y=pitch+clip611(*y-pitch,vertical);
}
static inline float stick611(int value){
    float a=clip611(value/32767.f,1.f);
    return fabsf(a)>.1221f?copysignf((fabsf(a)-.1221f)/.8779f,a):0;
}
static inline bool rate611(float *yaw,float *pitch,float dt,float gain){
    if(!(dt>0 && dt<=.08f && gain>=.1f && gain<=5.f) || !isfinite(*yaw) || !isfinite(*pitch))return false;
    float k=dt*57.2957795f*gain;
    *yaw=fabsf(*yaw)<.006f?0:*yaw*k;
    *pitch=fabsf(*pitch)<.006f?0:*pitch*k;
    return *yaw || *pitch;
}
