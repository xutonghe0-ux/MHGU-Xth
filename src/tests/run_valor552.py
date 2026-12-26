from pathlib import Path
import os,subprocess
root=Path(__file__).resolve().parents[1]
out=root.parent/'build/valor552';out.mkdir(exist_ok=True)
t=(root/'runtime/touch.cpp').read_text('utf8')
w=(root/'runtime/hle/weapon.c').read_text('utf8')
h=(root/'runtime/config.h').read_text('utf8')
actions=h[h.index('enum { SW_OFF556'):h.index('enum { TOUCH_DRAG_COMBO_WINDOW')]
source=r"""
#include <cassert>
#include <cstdint>
#include <initializer_list>
#define B(x) (x)
enum{BTN_X=1,BTN_A=2,BTN_R=4,C_LIGHT=1,C_SHEATHE=3,C_HEAVY=2,PL_FLAGS=0x2749,PL_ACT_ST=0x2506,PL_ACT_NO=0x250a};
"""+actions+r"""
int actions[14]=SW_DEFAULTS556;
int config_live_gesture556(int i){assert(i>=0&&i<14);return actions[i];}
enum {BTN_L=8,BTN_ZR=128,BTN_ZL=256,BTN_B=512,BTN_Y=1024,BTN_LSTICK=2048,BTN_RSTICK=4096,
 BTN_PLUS=8192,BTN_MINUS=16384,BTN_UP=32768,BTN_DOWN=65536,BTN_LEFT=131072,BTN_RIGHT=262144};
struct Finger {bool drawn544;int ctl,radial_stage;};
unsigned data552[0x3000];
#define LD8(x) data552[(x)-1]
#define LD16(x) LD8(x)
#define LD32(x) LD8(x)
int type602=0;int weapon_type(){return type602;}
uint32_t weapon_hunter(){return 1;}
"""+w[w.index('int swipe_drawn601'):w.index('// Valor entry may precede')]+t[t.index('static int range_stage'):t.index('static bool gestureArt556')]+r"""
int main(){
 struct {int drawn;bool in_quest;} s{0,true};
 Finger finger{},*f=&finger;
 int c=C_LIGHT; f->ctl=c; f->radial_stage=range_stage(0,2,1,4.4f);
 auto down=[&](){"""+next(line for line in t.splitlines() if 'f->drawn544=s.in_quest' in line)+r"""};
 auto up=[&](){
 """+t[t.index('if(f->radial_stage && s.in_quest)f->drawn544'):t.index('if(f->radial_stage==1 || long561(*f,event_ns))')]+r"""
 return gestureMask556(radialChoice556(*f));};
 down();assert(up()==7);
 type602=7;data552[PL_ACT_ST]=1;data552[PL_ACT_NO]=0x114;
 data552[0x24ac]=2044;data552[PL_FLAGS]=0x41;data552[0x114c]=1;
 down();assert(up()==3);
 data552[PL_ACT_ST]=2;data552[PL_ACT_NO]=0x2f;data552[0x24ac]=1000;assert(up()==7);
 data552[PL_ACT_NO]=0x30;assert(up()==7);
 type602=0;data552[PL_FLAGS]=0;data552[0x114c]=0;
 data552[PL_ACT_ST]=1;
 for(int a:{0x114,0x115}){
 data552[PL_ACT_NO]=a;down();assert(up()==3);
 data552[PL_ACT_NO]=0;data552[PL_FLAGS]=0x40;assert(up()==7);}
 data552[PL_FLAGS]=0x41;down();assert(up()==7);
 data552[0x114c]=1;down();assert(up()==3);
 data552[0x114c]=0;assert(up()==7);
  data552[PL_ACT_ST]=2;data552[PL_ACT_NO]=16;down();assert(up()==7);
 data552[PL_ACT_NO]=0x30;data552[1204]=3;down();assert(up()==7);
 s.drawn=1;data552[0x114c]=1;down();assert(up()==3);
 f->radial_stage=range_stage(1,5,1,4.4f);assert(radialChoice556(*f)==SW_ART1556);
 s.drawn=0;data552[0x114c]=0;f->ctl=C_HEAVY;actions[3]=SW_RX556;actions[7]=SW_RB556;down();assert(up()==516);
 data552[PL_ACT_ST]=1;data552[PL_ACT_NO]=0x115;assert(up()==5);
 f->ctl=C_SHEATHE;f->radial_stage=1;down();assert(up()==3);f->radial_stage=2;assert(up()==BTN_R);
}
"""
base=Path(__file__).with_name('run_detail541.py').read_text('utf8')
exec(base[base.index("(out/'test.cpp').write_text"):])
