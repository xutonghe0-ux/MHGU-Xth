#pragma once
#include <math.h>
// Coordinates in the game's 1280 x 720 safe area. Match the outer frame
// together with either the player table or the centred selection footer.
static inline unsigned hub_corner571(float x,float y){
    unsigned bits=0;
    if(fabsf(x-(x<640?256:1024))<=14 && fabsf(y-(y<320?96:576))<=14)
        bits|=1u<<((x>=640)+2*(y>=320));
    if(fabsf(x-(x<640?528:752))<=14 && fabsf(y-(y<614?592:636))<=10)
        bits|=16u<<((x>=640)+2*(y>=614));
    if(fabsf(x-(x<835?674:1006))<=14 && fabsf(y-(y<270?108:430))<=14)
        bits|=256u<<((x>=835)+2*(y>=270));
    return bits;
}
static inline bool hub_match571(unsigned mask){
    return (mask&15)==15 && ((mask&240)==240 || (mask&3840)==3840);
}
static inline bool hub_out571(float x,float y){
    return !(x>=248 && x<=1032 && y>=44 && y<=581) &&
           !(x>=520 && x<=760 && y>=583 && y<=645);
}
