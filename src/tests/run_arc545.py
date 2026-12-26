from pathlib import Path
import subprocess,os
root=Path(__file__).resolve().parents[1]
out=root.parent/'build/arc545';out.mkdir(exist_ok=True)
t=(root/'runtime/touch.cpp').read_text('utf8')
weapon=(root/'runtime/hle/weapon.c').read_text('utf8')
assert 'constexpr int DEFAULT_ATTACK_RANGE = 440;' in t and t.count('=DEFAULT_ATTACK_RANGE;')==3
assert t.index('if(arcEnabled543(s) && arcAt543')<t.index('f->kind=F_AMMO_GESTURE;f->part=2')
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
uint32_t h545=0x8000000;
int16_t values545[6]={100,200,300,100,200,300};
uint32_t weapon_hunter(){return h545;}
int LD16(uint32_t a){assert(a>=h545+0x2758 && a<h545+0x2764);return values545[(a-h545-0x2758)/2];}
"""+weapon[weapon.index('bool weapon_art_ready545'):weapon.index('uint64_t weapon_art_buttons')]+r"""
struct Finger{bool moved;float x,y,x0,y0,radial_h;bool drawn544,artSent544; int ctl,radial_stage; uint64_t adaptive_down_ns,t0,radial_sent,single;};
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
assert(!weapon_art_ready545(-1)&&!weapon_art_ready545(3));
h545=0;assert(!weapon_art_ready545(0));h545=0x8000000;
for(int slot=0;slot<3;slot++)for(int drawn:{0,1})for(int mode:{0,1,2,3,4}){
 State s{};Finger f{};f.ctl=slot?C_HEAVY:C_LIGHT;f.drawn544=drawn;f.single=f.ctl;
 f.moved=true;f.radial_h=1000;f.x=20;sent=0;
 assert(radial_input(s,f,250*MS,false)==0);
 int full=(slot+1)*100;
 values545[slot+3]=mode==2?0:full;
 values545[slot]=mode==0?0:mode==1?full-1:mode==3?-1:mode==4?31000:0;
 assert(!weapon_art_ready545(slot)&&weapon_art_ready545((slot+1)%3));
 f.radial_stage=1;
 assert(!radial_input(s,f,500*MS,false)&&!sent);
 if(slot!=1)f.radial_stage=2;
 assert(!radial_input(s,f,550*MS,false)&&!sent);
 assert(!radial_input(s,f,600*MS,true)&&!sent);
 values545[slot]=values545[slot+3]=full;
 assert(!radial_input(s,f,700*MS,true)&&!sent);
}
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
 f.radial_stage=range_stage(0,1.2f*r,r,4.4f*r);
 assert(radial_input(s,f,900*MS,false)==0 && sent==0);
 if(outer){
 f.radial_stage=range_stage(1,4.5f*r,r,4.4f*r);
 assert(radial_input(s,f,999*MS,false)==0 && sent==1);
 }
 f.radial_stage=range_stage(f.radial_stage,0,r,4.4f*r);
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
