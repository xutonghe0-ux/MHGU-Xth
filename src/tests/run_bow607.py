from pathlib import Path
import os,subprocess
root=Path(__file__).resolve().parents[1]
out=root.parent/'build/test607';out.mkdir(exist_ok=True,parents=True)
m=(root/'runtime/hle/mousecam.c').read_text('utf8')
t=(root/'runtime/touch.cpp').read_text('utf8')
assert 'return in_quest && !menu && setting == 1;' in t
assert 'if (i == C_RSTICK) return touch_show_setting(TB_RSTICK);' in t
source=r"""
#include <cassert>
#include <cstdio>
#include "hle/hbg603.h"
#define pthread_mutex_lock(x)
#define pthread_mutex_unlock(x)
enum {QC_YAW_NOW,QC_YAW_TO,QC_PITCH_NOW,QC_PITCH_TO,G_OPTIONS,OPT_AIM_INVERT,PITCH_MAX=0x3f00,WEAPON_BOW=1};
unsigned mem[8],native607,normalInvert607;
int kind=1,drawn=1,scope=0,calls=0;
uint64_t now=1;
#define LD32(a) mem[a]
#define ST32(a,v) mem[a]=(v)
#define LD8(a) ((a)==0xa98?scope:0)
#define sane(a) false
#define plat_now_ns() now
#define weapon_ranged(h) kind
#define weapon_drawn() drawn
#define config_live_touch_camera() 1.f
#define config_live_mouse_sensitivity() 1.f
#define config_live_scope_x() 1.f
#define config_live_scope_y() 1.f
#define config_live_mouse_sensitivity_y() 1.f
#define config_live_mouse_invert_y() false
void reticle_bow_drag_add(float x,float y){assert(x<0 && y>0);calls++;}
"""+m[m.index('static struct Bow607'):m.index('static _Thread_local uint32_t native607')]+m[m.index('static int clamp_pitch('):m.index('}',m.index('ST32(cam+QC_PITCH_TO,',m.index('void quest_bow607(')))+1]+r"""
void drag(int h=7){bow_screen607(7,.1f,-.1f,true);quest_bow607(0,h);}
int main(){
 drag();
 assert(mem[0]==mem[1] && (int16_t)mem[0]<0 && mem[2]==mem[3] && mem[2]>0);
 unsigned y=mem[0];quest_bow607(0,7);assert(mem[0]==y);
 scope=1;bow_screen607(7,.1f,-.1f,false);quest_bow607(0,7);
 assert(calls==1 && native607==7 && mem[0]==y);
 drag(8);
 bow_screen607(7,.1f,-.1f,true);now+=200000000;quest_bow607(0,7);
 drawn=0;drag();drawn=1;kind=2;drag();assert(calls==1);
 puts("PASS bow607");
}
"""
source=source.replace('(struct Bow607){0}','Bow607{}')
driver=(root/'tests/run_detail541.py').read_text('utf8')
exec(driver[driver.index("(out/'test.cpp').write_text"):])
