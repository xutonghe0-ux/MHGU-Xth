#pragma once
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
typedef struct {uint32_t h,cam;float yaw,pitch;} Free606;
static inline bool manual606(bool held,bool drawn,bool roll,int32_t rx,int32_t ry){
    return held && drawn && !roll && rx>=-4000 && rx<=4000 && ry>=-4000 && ry<=4000;
}
// Preserve the native boom length and shoulder offset around the hunter.
static inline bool orbit606(float *e,float *t,const float *p,Free606 *a,float dx,float dy){
    float x=t[0]-e[0],y=t[1]-e[1],z=t[2]-e[2],r=hypotf(x,z),l=hypotf(r,y);
    if(!(r>.01f && l<1e6f))return false;
    float u=x/r,v=z/r,ox=p[0]-e[0],oz=p[2]-e[2];
    float depth=ox*u+oz*v,side=ox*v-oz*u;
    if(!(fabsf(depth)<5000 && fabsf(side)<2000))return false;
    const float rad=.01745329252f;
    if(!a->h){a->yaw=atan2f(x,z)/rad;a->pitch=atan2f(y,r)/rad;}
    a->yaw=remainderf(a->yaw+dx,360.f);
    a->pitch=fminf(45.f,fmaxf(-30.f,a->pitch+dy));
    float s=sinf(a->yaw*rad),c=cosf(a->yaw*rad),b=sinf(a->pitch*rad),k=cosf(a->pitch*rad);
    float dist=depth*l/r;
    if(!isfinite(dist)||fabsf(dist)>6000)return false;
    e[0]=p[0]-dist*k*s-side*c;e[2]=p[2]-dist*k*c+side*s;
    e[1]+=dist*(y/l-b);
    t[0]=e[0]+l*k*s;t[1]=e[1]+l*b;t[2]=e[2]+l*k*c;
    return true;
}
