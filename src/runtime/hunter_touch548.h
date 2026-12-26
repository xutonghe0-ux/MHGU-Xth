#pragma once
#include <math.h>
// Original 1280 x 720 menu coordinates, shared by drawing and touch transforms.
static inline int hunter_kind548(unsigned lr) {
    return lr==0x995a9cu?1:lr==0x99578cu?2:lr==0x79fbe0u?3:0;
}
static inline int hunter_row548(int mode,float x,float y) {
    if(mode==1 && x>=315 && x<965 && y>=183 && y<473) {
        int row=(int)((y-183)/98);
        return row<3 && y<183+row*98+94?row:-1;
    }
    if(mode==2 && x>=518 && x<958) {
        const float top[3]={196,268,348}, bottom[3]={250,322,456};
        for(int row=0;row<3;row++)if(y>=top[row] && y<bottom[row])
            return x<556?100+row:x>=928?110+row:row;
    }
    if((mode==1 || mode==2) && x>=548 && x<742 && y>=480 && y<532)return 10;
    if(mode==3) {
        if(y>=36 && y<82 && x>=1058 && x<1258)return x<1158?30:31;
        if(x>=0 && x<1280 && y>=82 && y<620)return 20;
    }
    if((mode==1 || mode==2) && (x<288 || x>=996 || y<152 || y>=560))return -2;
    return -1;
}
static inline void hunter_footer_map548(float aspect,float *t) {
    if(!(aspect>0))aspect=16.f/9;
    float sx=fminf(1.f,(16.f/9)/aspect),sy=fminf(1.f,aspect/(16.f/9));
    t[0]=sx*1.55f;t[1]=640*(1-sx)+1280*sx*(1-1.55f);
    t[2]=sy*1.55f;t[3]=360*(1-sy)+720*sy*(1-1.55f);
}
