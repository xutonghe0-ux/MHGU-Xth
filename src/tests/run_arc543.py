from pathlib import Path
import subprocess,os
root=Path(__file__).resolve().parents[1]
out=root.parent/'build/arc543';out.mkdir(exist_ok=True)
t=(root/'runtime/touch.cpp').read_text('utf8')
source=r"""
#include <algorithm>
#include <cmath>
#include <cfloat>
#include <cassert>
#include <cstdint>
#define MS 1000000ull
#define B(x) (x)
enum{BTN_X=1,BTN_A=2,BTN_R=4,C_LIGHT=1};
struct State{int drawn;};
struct Finger{bool pairOnly543; int radial_stage; uint64_t radial_candidate,adaptive_down_ns,t0,radial_sent,single;};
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
"""+t[t.index('static bool arcHit543'):t.index('static bool arcEnabled543')]+t[t.index('static int range_stage'):t.index('bool combo_gesture_button')]+r"""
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
 assert(!arcHit543(0,-2*r,r,380,90));
 assert(!arcHit543(0,-4*r,r,380,90));
 assert(!arcHit543(3*r,-2*r,r,380,90));
 assert(arcHit543(3*r,-2*r,r,380,150));
 for(int key:{1,2})for(int drawn:{0,1}){
 State s{drawn}; Finger f{};f.single=key;f.pairOnly543=drawn;
 assert(radial_input(s,f,1,true)==key);
 for(float d:{1.1f*r,4*r,6*r}){
 f.radial_stage=range_stage(f.radial_stage,d,r,f.pairOnly543?FLT_MAX:3.8f*r,false,10*MS,f.radial_candidate);
 assert(radial_input(s,f,40*MS,false)==(drawn||d<3.8f*r?3:7));
 assert(radial_input(s,f,50*MS,true)==(drawn||d<3.8f*r?3:7));
 }
 }
}
}
"""
base=Path(__file__).with_name('run_detail541.py').read_text('utf8')
exec(base[base.index("(out/'test.cpp').write_text"):])
