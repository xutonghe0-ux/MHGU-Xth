from pathlib import Path
import subprocess,os
root=Path(__file__).resolve().parents[1]
out=root.parent/'build/arc544';out.mkdir(exist_ok=True)
t=(root/'runtime/touch.cpp').read_text('utf8')
source=r"""
#include <algorithm>
#include <cmath>
#include <cfloat>
#include <cassert>
#include <cstdio>
#include <cstdint>
#define MS 1000000ull
#define B(x) (x)
enum{BTN_X=1,BTN_A=2,BTN_R=4,C_LIGHT=1,C_HEAVY=2};
struct State{bool in_quest=true,menu=false,edit=false,typing=false,wheel_open=false;int detected_weapon=6;};
struct Finger{bool drawn544,artSent544; int ctl,radial_stage; uint64_t adaptive_down_ns,t0,radial_sent,single;};
bool presence_in_quest(){return true;}
bool overlay_menu_open(){return false;}
int sent=0,last=0;
uint64_t weapon_art_buttons(int slot){return 16<<slot;}
void pulse(State&,uint64_t keys,uint64_t ns,int,bool,bool art,bool radial){
 assert(art&&radial&&ns==120*MS);sent++;last=keys;
}
int adaptive_slide_decision(int,uint64_t,bool){return 1;}
int finger_buttons(Finger f){return f.single;}
struct ImVec2{float x,y;ImVec2(float a=0,float b=0):x(a),y(b){}};
namespace ImGui { ImVec2 GetFontTexUvWhitePixel(){return {};} }
#define IM_COL32(a,b,c,d) d
struct ImDrawList{unsigned _VtxCurrentIdx=0,n=0;float first,last;
void PrimReserve(int,int){}
void PrimWriteVtx(ImVec2 p,ImVec2,int){if(!_VtxCurrentIdx)first=p.x;last=p.x;_VtxCurrentIdx++;}
void PrimWriteIdx(unsigned i){assert(i<_VtxCurrentIdx);n++;}};
struct Layout{int arcPct543=380,arcDeg543=90;};
struct Geo{ImVec2 c;float r=100;};
Geo place(Layout,int,float,float){return {};}
"""+t[t.index('static bool arcHit543'):t.index('static bool arcEnabled543')]+t[t.index('static bool edge_step'):t.index('// Continue the original press')]+t[t.index('static int range_stage'):t.index('bool combo_gesture_button')]+r"""
int main(){
for(int dir:{1,-1}){
 for(int age:{0,75,150,299,300}){
 ImDrawList dl;
 if(age<300)drawArc543(&dl,{},1280,720,std::min(1.f,age/150.f),dir);
 if(age==0||age==300)assert(!dl.n);
 else{assert(dl.n==9600 && dl._VtxCurrentIdx==1690);
 if(age==75)assert(dir==1?fabs(dl.last)<.01:fabs(dl.first)<.01);
 else assert(dl.first<0&&dl.last>0);}
 }
}
for(float r:{32.f,56.f,110.f}){
 assert(arcHit543(0,-3*r,r,380,90));
 assert(arcHit543(0,-2*r,r,380,90));
 assert(arcHit543(0,-4*r,r,380,90));
 assert(!arcHit543(0,-4.5f*r,r,380,90));
 assert(!arcHit543(3*r,-2*r,r,380,90));
 assert(arcHit543(3*r,-2*r,r,380,150));
 for(int key:{1,2})for(int drawn:{0,1})for(int outer:{0,1}) {
 State s{}; Finger f{};f.single=f.ctl=key;f.drawn544=drawn;sent=0;
 assert(radial_input(s,f,1,true)==key);
 f.radial_stage=range_stage(0,1.2f*r,r,3.8f*r);
 assert(radial_input(s,f,900*MS,false)==0 && sent==0);
 if(outer){
 f.radial_stage=range_stage(1,4*r,r,3.8f*r);
 assert(radial_input(s,f,999*MS,false)==0 && sent==1);
 }
 f.radial_stage=range_stage(f.radial_stage,0,r,3.8f*r);
 auto result=radial_input(s,f,1000*MS,true);
 if(outer)assert(!result && sent==1 && last==(key==1?16:64));
 else if(key==2)assert(!result && sent==1 && last==32);
 else assert(!sent && result==(drawn?3:7));
 }
}
for(float h:{720.f,1080.f,1440.f}){
 assert(edge_step(.036f*h,.04f*h,h)&&!edge_step(-.05f*h,0,h));
 assert(!edge_step(.03f*h,0,h)&&!edge_step(.04f*h,.2f*h,h));
 for(int side:{-1,1})assert(arcStep544(side*.021f*h,.025f*h,h));
 assert(!arcStep544(.019f*h,0,h)&&!arcStep544(.025f*h,.1f*h,h));
}
}
"""
for a,b in [('if(f->kind==F_ARC543) {','if (f->kind==F_BUTTON && f->radial)'),('if (f->kind == F_EDGE) {','if (f->kind == F_WHEEL) {')]:
 block=t[t.index(a):t.index(b,t.index(a))]
 assert 'F_CAMERA' not in block and 'return true;' in block
base=Path(__file__).with_name('run_detail541.py').read_text('utf8')
exec(base[base.index("(out/'test.cpp').write_text"):])
