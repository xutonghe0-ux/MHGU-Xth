from pathlib import Path
import os,subprocess
root=Path(__file__).resolve().parents[1]
out=root.parent/'build/show554';out.mkdir(exist_ok=True)
t=(root/'runtime/touch.cpp').read_text('utf8')
v=(root/'runtime/nvn/vulkan/exec.c').read_text('utf8')
assert 'if (!touch_arts_visible554()) return false;' in t
assert 'if (i == C_RSTICK_TOGGLE || i == C_DPAD_TOGGLE) return false;' in t
assert 'if (i == C_DPAD_TOGGLE || i == C_RSTICK_TOGGLE) return false;' in t
assert t.count('padTap554.store')==2
assert 'padEnabled559=(play567 || padPage554) && touch_show_setting(TB_PAD_ICON)' in t
assert 'touch_show_setting(TB_PAD_ICON) && padHit465' in t
source=r"""
#include <algorithm>
#include <atomic>
#include "../../src/runtime/village_touch512.h"
#include <cmath>
#include <cstdint>
#include <cassert>
#include "../../src/runtime/icon_dock597.h"
struct {struct {dock597::Dock padDock{dock597::Top,.5f};} layout;} g_s;
#define MS 1000000ull
constexpr int TB_PAD_ICON=24;bool touch_show_setting(int){return true;}
"""+t[t.index('static std::atomic<float> padOffset559'):t.index('extern "C" bool title_touch504')]+t[t.index('static bool padHit465'):t.index('static int keeperPage465')]+r"""
bool show;
bool touch_arts_visible554(){return show;}
int main(){
 for(float a:{4.f/3,16.f/9,2800.f/1264,20.f/9,21.f/9}){
    float t[4];guide_map559(a,t);
    assert(t[1]>=0 && t[3]>=0 && 1280*t[0]+t[1]<=1280 && 576*t[2]+t[3]<=720);
    assert(fabs(t[0]*a*720/1280-t[2])<.0001);
    for(float x:{28.f,399.f,400.f,928.f,1252.f})assert(fabs((x*t[0]+t[1]-t[1])/t[0]-x)<.001f);
 }
 padOffset559.store(1.f);
 assert(padHit465(640,6,1280,720)&&!padHit465(640,35,1280,720));
 padOffset559.store(0.f);
 uint64_t since=0;
 assert(padDraw554(true,1*MS,0,since));
 assert(padDraw554(true,10000*MS,0,since));
 assert(!padDraw554(true,10001*MS,0,since));
 assert(padHit465(640,35,1280,720)&&!padHit465(640,100,1280,720));
 assert(padDraw554(true,12001*MS,12000*MS,since));
 assert(!padDraw554(true,22000*MS,12000*MS,since));
 assert(!padDraw554(false,23000*MS,23000*MS,since));
 assert(padDraw554(true,31000*MS,0,since));
 for(int i=0;i<8;++i){
 bool arts_part=i&1,cat_skill_row=i&2;show=i&4;
 float new_pos_x=1,new_pos_y=1;
 """+next(line for line in v.splitlines() if 'arts_part && (cat_skill_row' in line)+r"""
 assert((new_pos_x<0)==(arts_part && (cat_skill_row||!show)));
 }
}
"""
base=Path(__file__).with_name('run_detail541.py').read_text('utf8')
exec(base[base.index("(out/'test.cpp').write_text"):])
