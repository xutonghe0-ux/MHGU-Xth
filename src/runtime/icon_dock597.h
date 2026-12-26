#pragma once
#include <algorithm>
#include <cmath>

namespace dock597 {
enum Edge { Free, Top, Bottom, Left, Right };
struct Dock { int edge=Free; float along=.5f; };
struct Point { float x,y; };
inline bool vertical(int e){return e==Left || e==Right;}
inline Dock nearest(float x,float y,float w,float h){
    x=std::clamp(x,0.f,w); y=std::clamp(y,0.f,h);
    int e=y<=h-y?Top:Bottom;
    if(std::min(x,w-x)<std::min(y,h-y)) e=x<w-x?Left:Right;
    return {e,vertical(e)?y/h:x/w};
}
inline Point position(Dock d,float r,float w,float h,float slide,const Point *avoid=nullptr){
    bool v=vertical(d.edge);
    float length=v?h:w, depth=v?w:h;
    float margin=std::min(r+.008f*h,length*.49f);
    float along=std::clamp(length*d.along,margin,length-margin);
    bool far=d.edge==Bottom || d.edge==Right;
    float inset=std::min(r+.008f*h,depth*.49f);
    float axis=far?depth-inset:inset;
    if(avoid){
        float gap=r+.073f*h;
        float other=v?avoid->y:avoid->x;
        if(std::fabs(axis-(v?avoid->x:avoid->y))<gap && std::fabs(along-other)<gap){
            float low=other-gap, high=other+gap;
            along=std::clamp((along<other && low>=margin) || high>length-margin?low:high,margin,length-margin);
        }
    }
    axis+=((far?depth+.6f*r:-.6f*r)-axis)*slide;
    return v?Point{axis,along}:Point{along,axis};
}
}
