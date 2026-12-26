#pragma once
#include <math.h>
// Reserve 448 logical units for the parchment. The other 832 units grow
// together, using the extra width of the game picture, not the render target.
static inline void smith_map550(float a,int region,float *m){
    if(!(a>0))a=16.f/9;
    float sx=fminf(1.f,(16.f/9)/a),sy=fminf(1.f,a/(16.f/9));
    float zoom=fminf(1.25f,(1280.f/sx-448.f)/832.f);
    float left=(1280.f-(448.f+832.f*zoom)*sx)*.5f;
    float top=360.f*(1.f-sy);
    m[0]=sx;m[1]=left;m[2]=sy;m[3]=top;
    if(region==1){
        m[0]*=zoom;m[1]+=448.f*sx*(1.f-zoom);
        m[2]*=zoom;m[3]-=sy*40.f*(zoom-1.f);
    }else if(region==2){
        // Help stays below the materials panel even at maximum enlargement.
        m[3]+=sy*56.f*(zoom-1.f);
    }else if(region==3 || region==4){
        m[0]*=1.25f;m[1]+=sx*(448.f+832.f*zoom-1600.f);
        m[2]*=1.25f;m[3]-=180.f*sy;
        if(region==4){m[1]-=172.f*m[0];m[3]+=34.f*m[2];}
    }
}
static inline int smith_piece550(float x,float y,float z,float w,float h){
    if(z<90 || z>=110 || x<0 || x>1290 || y<0 || y>718 ||
       fabsf(w)>700 || fabsf(h)>560)return -1;
    if(y>=590 && x>=1050 && fabsf(w)<=210 && fabsf(h)<=50)
        return y<637?4:3;
    if(y>=585 && x<=624)return 2;
    if(y>555)return -1;
    return x<448?0:1;
}
