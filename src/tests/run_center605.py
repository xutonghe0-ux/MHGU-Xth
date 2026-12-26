from pathlib import Path
import os,subprocess
root=Path(__file__).resolve().parents[1]
out=root.parent/'build/test605';out.mkdir(exist_ok=True,parents=True)
t=(root/'runtime/hle/bow_reticle.c').read_text('utf8')
source=r"""
#include <cassert>
#include <cstdio>
#include <cstdint>
#include "hle/reticle_bounds.h"
struct Cpu{uint32_t r[16];struct{float f[32];}v;};
float point605[4];
unsigned vt;
bool longR,heldR;
#define BTN_R 7
#define LD32(x) vt
#define LDF(x) point605[((x)-0x09000000)/4]
#define STF(x,v) (LDF(x)=v)
void input_get(uint64_t *b,int32_t*){*b=heldR?128:0;}
unsigned weapon_hunter(){return 0x8001000;}
int weapon_ranged(unsigned){return 2;}
int weapon_drawn(){return 1;}
bool hbg_center605(unsigned){return longR;}
void fnhook_call_next(Cpu*c,unsigned){c->r[0]=0;}
"""+t[t.index('static void marker_bounds_fix'):t.index('#include <stdatomic.h>',t.index('static void marker_bounds_fix'))]+r"""
int main(){
 for(int i=0;i<128;i++){
 Cpu c{};c.r[0]=0x8000000;c.r[1]=0x9000000;c.r[13]=i&1?c.r[1]:0;
 c.r[14]=i&2?0x81e7c0:0;c.r[2]=i&4?0:1;
 vt=i&8?0x194bdc4:0x194c694;longR=i&16;heldR=i&32;
 point605[0]=647;point605[1]=410;point605[2]=77;point605[3]=i&64?1:-1;
 marker_bounds_fix(&c);
 assert(point605[0]==(i==127?640:647)&&point605[1]==(i==127?360:410)&&point605[2]==77);
 }
 puts("PASS 128 reticle paths");
}
"""
driver=(root/'tests/run_detail541.py').read_text('utf8')
exec(driver[driver.index("(out/'test.cpp').write_text"):])

