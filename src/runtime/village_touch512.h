#pragma once
#include <math.h>

// Meownster preparation and member selection: the lower parchment ends
// near y=586. Only the separate Help strip belongs to the footer.
static inline bool expedition_sheet590(int mode,unsigned cursor,float y){
    return mode==24 && (cursor==0x3b8514u || cursor==0x3b7d88u) && y>=500 && y<620;
}
// Nameplate and dialogue share the native bottom-left anchor across y=596.
static inline bool npc_strip701(float x,float y,float z){
    return x>=-5 && x<=624 && y>=540 && y<=712 && fabsf(z-96.f)<.5f;
}
#define VILLAGE_GUIDE_SCALE512 1.25f
// Bottom dialogue centre (312,650) moves to the picture centre.
static inline void dialogue518(float aspect,float *t){
    if(!(aspect>0))aspect=16.f/9;
    t[0]=1.25f*fminf(1.f,(16.f/9)/aspect);t[1]=640-312*t[0];
    t[2]=1.25f*fminf(1.f,aspect/(16.f/9));t[3]=360-650*t[2];
}
static inline bool outside518(unsigned lr,float x,float y){
    if(lr==0x8e46f0)return x<810 || x>1316 || y<140 || y>290;
    if(lr==0x92e478 || lr==0x92ea4c)return !((x>=868 && x<=1270 && y>=48 && y<=500) ||
        (x>=465 && x<=860 && y>=48 && y<=226));
    if(lr==0x8e563c)return !((x>=810 && x<=1316 && y>=140 && y<=540) ||
        (x>=16 && x<=650 && y>=140 && y<=540));
    if(lr==0x92de9c)return x<850 || x>1270 || y<48 || y>196;
    return x<8 || x>620 || y<590 || y>710;
}

static inline void village_point512(float x,float y,float w,float h,float aspect,float *gx,float *gy){
    if(!(aspect>0))aspect=w/h;
    float pw=fminf(w,h*aspect),ph=pw/aspect;
    float sx=fminf(1.f,(16.f/9)/aspect),sy=fminf(1.f,aspect/(16.f/9));
    *gx=640+(x-w*.5f)*1280/pw/sx;
    *gy=360+(y-h*.5f)*720/ph/sy;
}
// Only the display aspect affects the logical 1280x720 canvas.
static inline void village_map517(float aspect,bool zoom,float *t){
    if(!(aspect>0))aspect=16.f/9;
    float sx=fminf(1.f,(16.f/9)/aspect),sy=fminf(1.f,aspect/(16.f/9));
    float z=zoom?VILLAGE_GUIDE_SCALE512:1.f;
    t[0]=sx*z;t[1]=640+640*sx-1280*t[0];
    t[2]=sy*z;t[3]=360*(1-sy);
}
static inline void village_canvas512(float *m,float aspect,bool guide){
    float t[4];village_map517(aspect,guide,t);
    for(int j=0;j<=8;j+=4){m[j]*=t[0];m[j+1]*=t[2];}
    m[12]=m[12]*t[0]+t[1];m[13]=m[13]*t[2]+t[3];
}
// All three meal columns share one transform including the left effects sheet.
static inline void meal_map519(float aspect,float *t){
    village_map517(aspect,false,t);
    float z=fminf(1.25f,1.f/t[0]);
    t[0]*=z;t[1]=640*(1-t[0]);
    t[2]*=z;
}
static inline void ingredient_point589(float x,float y,float w,float h,float aspect,float *gx,float *gy){
    if(!(aspect>0))aspect=w/h;
    float t[4];meal_map519(aspect,t);
    float pw=fminf(w,h*aspect),ph=pw/aspect;
    *gx=(640+(x-w*.5f)*1280/pw-t[1])/t[0];
    *gy=(360+(y-h*.5f)*720/ph-t[3])/t[2];
}
static inline void left_map519(float aspect,float *t){
    village_map517(aspect,false,t);
    t[0]*=VILLAGE_GUIDE_SCALE512;t[2]*=VILLAGE_GUIDE_SCALE512;
}
// Weapon guide uses one 1280x576 sheet above the footer.
static inline void guide_map559(float aspect,float *t){
    village_map517(aspect,false,t);
    const float z=fminf(1.25f,fminf(.99f/t[0],1.20f/t[2]));
    t[0]*=z;t[1]=640*(1-t[0]);
    t[2]*=z;t[3]=360-288*t[2];
}
static inline void apply519(float *m,const float *t){
    for(int j=0;j<=8;j+=4){m[j]*=t[0];m[j+1]*=t[2];}
    m[12]=m[12]*t[0]+t[1];m[13]=m[13]*t[2]+t[3];
}
static inline bool village_panel_piece517(const float *m){
    // Keep adjacent details, counters, text and borders together above the help strip.
    return m[14]>=90 && m[14]<110 && m[12]>=400 && m[12]<=1300 &&
           m[13]>=-8 && m[13]<=576 && fabsf(m[0])<1200 && fabsf(m[5])<690;
}
static inline int village_hub_hit512(float x,float y,int page){
    if(x<775 || x>1260 || y<50 || y>540)return -1;
    if(page==0 && y>=478 && y<=530 && x>=1050)return -2; // native X: Create Hub
    if(y>=101 && y<461)return (int)((y-101)/36);
    return -1;
}

static inline bool village_target517(unsigned w,unsigned h,float sy,unsigned guestH,unsigned hostW,unsigned hostH){
    return (sy>0 && roundf((float)h/sy)==(float)guestH) ||
           (w && h && w==hostW && h==hostH);
}

static inline bool count_hit520(int panel,float x,float y){
    if(panel==3)return x>=205 && x<=420 && y>=225 && y<=320;
    if(panel==1)return x>=698 && x<=906 && y>=190 && y<=261;
    if(panel==2)return x>=530 && x<=860 && y>=233 && y<=335;
    return x>=420 && x<=910 && y>=175 && y<=380;
}
static inline bool swipe_blank520(unsigned list,int pages,bool dialog,bool outside){
    return !dialog && list && pages>1 && !outside;
}

// Inverse of dialogue518 for input, independent of the parent menu.
static inline int choice_hit522(float x,float y,float w,float h,float aspect){
    float gx,gy;village_point512(x,y,w,h,aspect,&gx,&gy);
    gx=312+(gx-640)/1.25f;gy=650+(gy-360)/1.25f;
    if(gx<8 || gx>618 || gy<590 || gy>710)return -2;
    if(gy<654 || gy>704)return -1;
    if(fabsf(gx-362)<=58)return 0;
    if(fabsf(gx-502)<=58)return 1;
    return -1;
}

// Melding actions and appraisal cells, in native UI coordinates.
static inline int meld_hit524(float x,float y){
    if(x>=28 && x<392 && y>=100 && y<168)return y<134?-2:-3;
    if(x>=888 && x<1248 && y>=100 && y<352)
        return (int)((y-100)/36)*10+(int)((x-888)/36);
    return -1;
}

static inline int meld_hit526(int stage,float x,float y){
    int hit=meld_hit524(x,y);
    if(stage==0)return hit==-2?hit:-1;
    if(stage==8)return hit==-3?hit:-1;
    return stage==3 || stage==4?hit:-1;
}
