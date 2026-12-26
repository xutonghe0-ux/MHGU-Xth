// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <stdint.h>
#include <math.h>
// Use the requested runtime cap, never the observed cost of our own presentation.
static inline uint64_t xth_lsfg_period647(float cap) {
    if(!isfinite(cap)||cap<30)cap=30;
    if(cap>240)cap=240;
    return (uint64_t)(1e9/(double)cap);
}
typedef struct {uint32_t w,h,flow_w,flow_h;int high;} XthLsfgSize647;
static inline XthLsfgSize647 xth_lsfg_size647(uint32_t w,uint32_t h,float requested,float hz) {
    XthLsfgSize647 a={w,h,960,540,requested>=60 && hz>=100};
    if(a.high) {
        a.flow_w=640;a.flow_h=360;
        double scale=fmin(1.0,fmin(1280.0/w,720.0/h));
        if(scale<1.0) {
            a.w=(uint32_t)(floor(w*scale*.5)*2);
            a.h=(uint32_t)(floor(h*scale*.5)*2);
            if(a.w<2)a.w=2;if(a.h<2)a.h=2;
        }
    }
    return a;
}
