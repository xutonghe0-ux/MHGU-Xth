#pragma once
#include <math.h>
#include <stdbool.h>
// Render-only shoulder view. Focus stays on the original aim ray.
static inline bool hbg_view600(const float *eye,const float *target,const float *up,const float *pos,float *a,float *b){
    float f[3],r[3],l=0,d=0,s=0;
    for(int i=0;i<3;i++){f[i]=target[i]-eye[i];l+=f[i]*f[i];}
    if(!(l>1 && l<1e12f))return false;
    l=sqrtf(l);
    for(int i=0;i<3;i++){f[i]/=l;d+=(pos[i]-eye[i])*f[i];}
    if(!(d>5 && d<4000))return false;
    l=0;
    for(int i=0;i<3;i++){
        int j=(i+1)%3,k=(i+2)%3;
        r[i]=f[j]*up[k]-f[k]*up[j];l+=r[i]*r[i];
    }
    if(!(l>.0001f && l<100))return false;
    l=sqrtf(l);
    for(int i=0;i<3;i++){r[i]/=l;s+=r[i]*(pos[i]-eye[i]);}
    if(!(fabsf(s)<1000))return false;
    for(int i=0;i<3;i++){
        a[i]=eye[i]+f[i]*fmaxf(0,d-320.f)+r[i]*(s+80.f);
        b[i]=eye[i]+f[i]*(d+1400.f);
    }
    return true;
}

static inline float hbg_ticks601(float ticks,float dt,bool aim){
    if(!(dt>0) || !isfinite(dt))return ticks;
    return fminf(16.f,fmaxf(0.f,ticks+(aim?dt:-dt)));
}
static inline void hbg_blend601(const float* eye,const float* target,float* a,float* b,float ticks){
    float t=ticks/16.f;
    for(int i=0;i<3;i++){
        a[i]=eye[i]+(a[i]-eye[i])*t;
        b[i]=target[i]+(b[i]-target[i])*t;
    }
}

#include <stdint.h>
static inline bool held602(uint64_t *start,uint64_t now,bool down){
    if(!down){*start=0;return false;}
    if(!*start || now<*start)*start=now;
    return now-*start>=250000000ull;
}
