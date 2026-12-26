#pragma once
#include <math.h>
// Mirror the original non-strict predicate, in the caller's UI coordinate units.
static inline unsigned reticle_ui_visible(float x,float y,float facing,float mx,float my,float width,float height) {
 return isfinite(x)&&isfinite(y)&&isfinite(facing)&&isfinite(mx)&&isfinite(my)&&
        facing>0 && x<width+mx && x> -mx && y<height && y> -my;
}

#include <stdbool.h>
static inline bool reticle_center605(float *x,float *y,float w){
    if(!isfinite(*x)||!isfinite(*y)||!isfinite(w)||w<=0)return false;
    *x=640.f;*y=360.f;return true;
}
