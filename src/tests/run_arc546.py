from pathlib import Path
import subprocess,os
root=Path(__file__).resolve().parents[1]
out=root.parent/'build/arc546';out.mkdir(exist_ok=True)
t=(root/'runtime/touch.cpp').read_text('utf8')
weapon=(root/'runtime/hle/weapon.c').read_text('utf8')
assert 'constexpr int DEFAULT_ATTACK_RANGE = 440;' in t and t.count('=DEFAULT_ATTACK_RANGE;')==3
assert t.index('if(arcEnabled543(s) && arcAt543')<t.index('f->kind=F_AMMO_GESTURE;f->part=2')
h=(root/'runtime/config.h').read_text('utf8')
actions=h[h.index('enum { SW_OFF556'):h.index('enum { TOUCH_DRAG_COMBO_WINDOW')]
combo=(root/"runtime/hle/combowin.c").read_text("utf8")
source=r"""
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cfloat>
#include <cassert>
#include <cstdio>
#include <cstdint>
#define MS 1000000ull
#define B(x) (x)
enum{BTN_X=1,BTN_A=2,BTN_R=4,C_LIGHT=1,C_SHEATHE=3,C_HEAVY=2};
"""+actions+r"""
int actions[14]=SW_DEFAULTS556;
int config_live_gesture556(int i){assert(i>=0&&i<14);return actions[i];}
enum {BTN_L=8,BTN_ZR=128,BTN_ZL=256,BTN_B=512,BTN_Y=1024,BTN_LSTICK=2048,BTN_RSTICK=4096,
 BTN_PLUS=8192,BTN_MINUS=16384,BTN_UP=32768,BTN_DOWN=65536,BTN_LEFT=131072,BTN_RIGHT=262144};
constexpr uint64_t MIN_PRESS=70*MS, COMBO_STEP=30*MS;
int strongCount=0;
void strong561(){strongCount++;}
#include "swipe604.h"
struct Pulse{uint64_t buttons,from,until;bool dpad,art,radial;union{int x,lx561;};union{int y,ly561;};bool arc569,slash579;unsigned step580;uint32_t poll580,hunter582,window582;int side582;bool pending582,wait583,released583;int family583,slot583;uint32_t action583,hunter583,poll583;uint64_t duration583,held583,release583;bool drawnDirection601;Sequence604 seq604;bool local606,primed606;};
struct Layout{int arcPct543=380,arcDeg543=90;};
uint32_t updates;bool valor,ready;
uint32_t combowin_input_updates(){return updates;}
bool weapon_valor_sheathing552(){return valor;}
bool drawn601=true;bool swipe_drawn601(){return drawn601;}
void trace_y573(){}
bool weapon_followups569(uint32_t){return ready;}
struct State{int side579=2;Layout layout;float w=1280;uint32_t hunter569,update569;uint64_t deadline569,pending569,arcNext569;bool prefix574,neutral574,extending575;uint64_t phase574;bool toggleR566=false,toggleZL570=false;Pulse pulse[8]{};uint64_t edge_mask[2]{},edge_until[2]{};float h=720;int arcDir543;uint64_t arcStart543;bool in_quest=true,menu=false,edit=false,typing=false,wheel_open=false;int detected_weapon=6;};
int gyroToggle615=0;void toggle_gyro615(State&){gyroToggle615++;}
uint32_t h545=0x8000000;
int16_t values545[6]={100,200,300,100,200,300};
uint32_t weapon_hunter(){return h545;}
int LD16(uint32_t a){assert(a>=h545+0x2758 && a<h545+0x2764);return values545[(a-h545-0x2758)/2];}
"""+weapon[weapon.index('bool weapon_art_ready545'):weapon.index('uint64_t weapon_art_buttons')]+r"""
#include "hold_x617.h"
int valor_gate575(uint32_t,int,int);
extern bool g_visible;
struct Finger{int rapidSlot656;HoldX617 holdX617;bool yStarted574;int arcDirection569;int part;uint64_t btn,step_at;int kind;bool done;bool moved;float x,y,x0,y0,radial_h;bool drawn544,artSent544,holdInner558; int ctl,radial_stage; uint64_t adaptive_down_ns,t0,radial_sent,single;};
bool presence_in_quest(){return true;}
bool overlay_menu_open(){return false;}
int clicks=0; void tap_due(uint64_t){++clicks;}
int gesture_key(int,int){return 0;}

int pulses=0,sent=0,last=0;
uint64_t weapon_art_buttons(int slot){return 16<<slot;}
void pulse(State&,uint64_t keys,uint64_t ns,int,bool,bool art,bool radial,bool arc=false,bool swipe=false,int slot=-1,uint64_t held=0,bool pre=false){
 assert(art?ns==120*MS:(ns==MIN_PRESS||ns==110*MS));sent++;if(arc && !art)pulses++;last=keys;
}
int adaptive_slide_decision(int,uint64_t,bool){return 1;}
int weapon_type();
unsigned swipe_window583(uint32_t,int,float*);
"""+(root/'runtime/swipe_buffer583.h').read_text('utf8')+r"""
unsigned slash_window582(uint32_t,int,float*);
int slash_held582(uint32_t);
void slash_axes579(uint32_t,int,int*,int*);
int finger_buttons(Finger f){return f.single;}
struct ImVec2{float x,y;ImVec2(float a=0,float b=0):x(a),y(b){}};
namespace ImGui { ImVec2 GetFontTexUvWhitePixel(){return {};} }
#define IM_COL32(a,b,c,d) d
struct ImDrawList{unsigned _VtxCurrentIdx=0,n=0;float first,last;
void PrimReserve(int,int){}
void PrimWriteVtx(ImVec2 p,ImVec2,int){if(!_VtxCurrentIdx)first=p.x;last=p.x;_VtxCurrentIdx++;}
void PrimWriteIdx(unsigned i){assert(i<_VtxCurrentIdx);n++;}};
struct Geo{ImVec2 c;float r=100;};
Geo place(Layout,int,float,float){return {};}
"""+t[t.index('static bool arcHit543'):t.index('static bool arcEnabled543')]+t[t.index('static bool edge_step'):t.index('// Continue the original press')]+t[t.index('static bool toggle570'):t.index('bool combo_gesture_button')]+r"""
enum {F_ARC543=1,SDL_EVENT_FINGER_UP=2,SDL_EVENT_FINGER_CANCELED=3};
struct Event{int type;};
bool arcEnabled543(State &s){return !s.menu;}

void pulse(State&,uint64_t key,int){last=key;pulses++;}
bool move546(State &s,Finger *f, Event *e,float x,float y){
 uint64_t now=1;
"""+t[t.index('    if(f->kind==F_ARC543) {'):t.index('    if (f->kind==F_BUTTON && f->radial)')]+r"""
 return false;
}
int selectedEdge[2];
int config_live_edge_button(){return selectedEdge[0];}
int config_live_left_edge_button(){return selectedEdge[1];}
bool g_visible=true;
enum{F_EDGE=42};
"""+t[t.index('static void edge_motion('):t.index('static void set_edge_exclusion(')]+t[t.index('static uint64_t edge_key('):t.index('static bool edge_start(')]+r"""
bool edge556(State &s,Finger *f,Event *e,float x,float y){
 uint64_t now=100*MS;
"""+t[t.index('    if (f->kind == F_EDGE) {'):t.index('    if (f->kind == F_WHEEL) {',t.index('    if (f->kind == F_EDGE) {'))]+r"""
 return false;
}
int act575=0,tbl575=0,type575=7;
float frame575=0,delay575=0;
int weapon_type(){return type575;}
#define PL_ACT_ST 0x2506
#define PL_ACT_NO 0x250a
#define LD16(a) ((a)==h545+0x14a0?yaw579:(a)==h545+0x2ef0?0:(a)==h545+PL_ACT_ST?1:(a)==h545+PL_ACT_NO?act575:tbl575)
int yaw579=0;
#define LD8(a) 1
#define LD32(a) ((a)==h545+0x24a8?1:0)
#define sane(a) false
#define LDF(a) ((a)==h545+0x14d0?frame575:delay575)
#define LOG(...) ((void)0)
"""+combo[combo.index('static unsigned advance_hold576'):combo.index('static _Atomic unsigned trace_left573')].replace('_Atomic uint64_t','std::atomic<uint64_t>')+weapon[weapon.index('int valor_gate575'):weapon.index('// Native GS')]+r"""
#undef LD16
#undef LD32
#undef LDF
#undef LOG
#undef sane
int group582=0,held582=0,cmdGroup583=16,cmdType583=8,cmdCode583=17;
float anim582=0;
#define sane(a) ((a)>=1000)
#define LD16(a) ((a)==h545+PL_ACT_ST?group582:(a)==h545+PL_ACT_NO?5:(a)==h545+0x24ac?2002:(a)==h545+0x13f4?held582:(a)==4100?cmdGroup583:(a)==4102?241:cmdType583)
#undef LD8
#define LD8(a) 1
#define LD32(a) ((a)==h545+0x24a8?1000:(a)==1000+0x14?2000:(a)==1008?1:(a)==2000?3000:(a)==3008?4000:cmdCode583)
#define LDF(a) ((a)==h545+0x14d0?anim582:(a)==3012?10.f:(a)==3016?38.f:0.f)
"""+weapon[weapon.index('unsigned swipe_window583'):weapon.index('unsigned hold_phase576(uint32_t pl);')]+r"""
#undef LD16
#undef LD32
#undef LDF
uint64_t touch_b;void tick569(State &s,uint64_t now,bool menu=false){
 touch_b=0;bool visible=true,typing=false;uint32_t hunter=weapon_hunter();
"""+t[t.index('    if(s.pending569){'):t.index('    if(s.toggleZL570 && visible')]+r"""
}
int main(){

 // fix656 uses a shared scheduler, so these gestures emit no legacy pulse.
 for(int slot=0;slot<14;slot++){
  assert(swipe_allowed569(slot,SW_RAPID_A656));
  int old=actions[slot];actions[slot]=SW_RAPID_A656;
  State s{};Finger f{};Event e{};sent=clicks=pulses=0;
  if(slot==8||slot==9){
   f.kind=F_ARC543;float dx=slot==8?-200:200;
   assert(move546(s,&f,&e,dx,0)&&f.rapidSlot656==slot+1&&f.done);
   assert(f.x==dx && !pulses && !sent);
   e.type=SDL_EVENT_FINGER_CANCELED;assert(move546(s,&f,&e,dx,0)&&!f.kind&&!f.rapidSlot656);
  }else{
   f.ctl=slot>=10?C_SHEATHE:slot%4>=2?C_HEAVY:C_LIGHT;
   f.drawn544=drawn601=(slot<4||slot==10||slot==11);
   f.radial_stage=slot%2+1;f.holdInner558=true;f.single=BTN_A;
   assert(radialChoice556(f)==SW_RAPID_A656);
   assert(!radial_input(s,f,MS,false)&&!radial_input(s,f,100*MS,false));
   assert(!radial_input(s,f,101*MS,true)&&f.artSent544&&!sent&&!clicks);
  }
  actions[slot]=old;
 }
 for(int side:{0,1}){
  State s{};Finger f{};Event e{};f.kind=F_EDGE;f.part=side;f.ctl=SW_RAPID_A656;
  selectedEdge[side]=SW_RAPID_A656+1;sent=pulses=clicks=0;
  assert(edge556(s,&f,&e,side?100:-100,0)&&f.done&&!sent&&!pulses);
  e.type=SDL_EVENT_FINGER_UP;assert(edge556(s,&f,&e,0,0)&&!f.kind);
 }

 for(int family=1;family<=4;family++){
  group582=16;anim582=8;cmdGroup583=family==2||family==3?1:16;
  cmdType583=family==1?8:family==4?19:6;
  cmdCode583=family==1?17:family==2?49:family==3?92:0;
  float left=-1;
  assert(swipe_window583(h545,family,&left)&&left==20);
  assert(!swipe_window583(h545,family%4+1,&left));
  for(int weapon=0;weapon<15;weapon++)if(weapon!=5){
   type575=weapon;anim582=8;
   Pulse p{};p.buttons=family==1?BTN_X:family==2?BTN_B:family==3?BTN_Y:BTN_ZL;
   p.until=MIN_PRESS;arm583(p,family==4?0:-1);
   assert(p.family583==family&&p.action583);
   prepare583(p,h545,MS,0,0);assert(p.wait583&&!directionAxis580(p));
   anim582=28;prepare583(p,h545,340*MS,0,0);assert(!p.wait583&&p.buttons);
  }
 }
 cmdGroup583=16;cmdType583=8;cmdCode583=17;group582=0;type575=7;

 for(int action=0;action<SW_COUNT556;action++){
    if(!swipe_allowed569(0,action))continue;
    auto keys=gestureMask556(action);
    if(!keys)continue;
    Pulse p{};p.buttons=keys;p.until=MIN_PRESS;
    arm583(p);
    prepare583(p,h545,MS,keys,0);assert(p.wait583);
    prepare583(p,h545,2*MS,0,keys);assert(p.wait583);
    assert(!orderedDirection580(p,2*MS,0)&&!directionAxis580(p));
    updates++;prepare583(p,h545,18*MS,0,0);
    assert(!p.wait583&&p.until==18*MS+MIN_PRESS&&orderedDirection580(p,18*MS,0)==keys);
 }
 for(int mode=0;mode<5;mode++){
    group582=16;anim582=5;
    Pulse p{};p.buttons=BTN_X|BTN_A;p.until=MIN_PRESS;
    arm583(p,-1,BTN_X,mode==4);
    assert((mode==4)==!p.action583);
    prepare583(p,h545,MS,0,BTN_X);
    if(mode==4){assert(!p.wait583);continue;}
    assert(p.wait583);
    if(mode==1)group582=0;
    anim582=28;
    prepare583(p,mode==2?h545+8:h545,mode==3?901*MS:425*MS,0,BTN_X);
    if(mode)assert(!p.buttons);else assert(p.buttons==3&&!p.wait583);
 }
 group582=0;
 for(int slot=0;slot<3;slot++){
    Pulse p{};p.buttons=16<<slot;p.until=120*MS;
    arm583(p,slot);assert(p.family583==4);
    int keep=values545[slot];values545[slot]=0;
    prepare583(p,h545,MS,0,0);assert(!p.buttons);values545[slot]=keep;
 }

 for(int mode:{0,1,2}){
  State state{};group582=16;anim582=4;
  assert(slash581(state,1,MS,false));
  auto &p=state.pulse[0];assert(p.window582&&p.pending582);
  anim582=27;prepareSlash582(p,h545,300*MS);
  assert(p.pending582&&!directionAxis580(p)&&!orderedDirection580(p,300*MS,0));
  if(mode==1){group582=0;prepareSlash582(p,h545,330*MS);assert(!p.buttons);continue;}
  if(mode==2){prepareSlash582(p,h545,920*MS);assert(!p.buttons);continue;}
  anim582=28;held582=0x120;prepareSlash582(p,h545,340*MS);assert(p.pending582);
  held582=0;prepareSlash582(p,h545,355*MS);
  assert(!p.pending582&&p.until==465*MS&&directionAxis580(p)&&orderedDirection580(p,355*MS,0)==3);
 }
 group582=0;

 assert(!swipe_allowed569(-1,SW_STICK_XA581));
 for(int slot=0;slot<14;slot++){
  assert(swipe_allowed569(slot,SW_STICK_XA581));
  int old=actions[slot];actions[slot]=SW_STICK_XA581;
  for(int side:{-1,0,1}){
   State s{};Finger f{};bool arc=slot==8||slot==9;
   if(arc){
    if(side!=(slot==8?-1:1))continue;
    Event e{};f.kind=F_ARC543;f.y0=-200;
    move546(s,&f,&e,side*45,-200);assert(f.done);
    move546(s,&f,&e,side*55,-200);
   }else{
    f.ctl=slot>=10?C_SHEATHE:slot%4>=2?C_HEAVY:C_LIGHT;
    f.drawn544=drawn601=slot<4||slot==10||slot==11;
    f.radial_stage=1+slot%2;f.x=side*80;f.y=side?40:100;
    if(!drawn601){
     last=0;auto mask=radial_input(s,f,10*MS,false);
     mask|=radial_input(s,f,11*MS,true);
     assert((mask|last)==3&&!s.pulse[0].lx561&&!s.pulse[0].ly561);
     drawn601=true;continue;
    }
    assert(!radial_input(s,f,10*MS,false));
    assert(bool(s.pulse[0].buttons)==bool(slot%2));
    assert(!radial_input(s,f,11*MS,true));
   }
   auto &q=s.pulse[0];
   assert(q.buttons==(BTN_X|BTN_A)&&q.slash579&&q.arc569==arc&&q.radial!=arc);
   assert(q.x==side*32767&&q.y==0&&!s.pending569&&!s.pulse[1].buttons);
   assert(q.pending582&&!directionAxis580(q));
   prepareSlash582(q,h545,q.from);
   assert(q.until-q.from==110*MS&&directionAxis580(q));
   assert(!orderedDirection580(q,q.from,BTN_X)&&orderedDirection580(q,q.from,0)==3);
  }
  actions[slot]=old;
 }

 for(int i=-1;i<14;i++)assert(swipe_allowed569(i,SW_PRE_STICK579)==(i==10||i==11));
 for(int stage:{1,2})for(int dx:{-100,0,100})for(int dy:{-150,-100,0,100,150}){
    State s{};Finger f{};f.ctl=C_SHEATHE;f.single=BTN_Y;f.drawn544=drawn601=true;f.yStarted574=true;
    int old=actions[9+stage];actions[9+stage]=SW_PRE_STICK579;
    f.x0=100;f.x=100+dx;f.y0=250;f.y=250+dy;f.radial_stage=stage;
    sent=0;assert(radial_input(s,f,500*MS,false)==(stage==1?BTN_Y:0));
    assert(!radial_input(s,f,501*MS,true));assert(s.pending569==3&&!sent);
    f.x=0;f.y=0;
    tick569(s,502*MS);assert(!touch_b&&!s.pulse[0].buttons);
    updates++;tick569(s,519*MS);
    auto p=s.pulse[0];prepare583(p,h545,p.from,0,0);assert(p.slash579&&p.buttons==3&&p.y==0&&!s.pending569);
    assert(p.x==(abs(dx)>=abs(dy)?dx/100*32767:0));
    assert(p.until-p.from==110*MS);actions[9+stage]=old;
 }
 int ax,ay;
 yaw579=16384;slash_axes579(h545,1,&ax,&ay);assert(ax==0&&ay==32767);
 yaw579=32768;slash_axes579(h545,1,&ax,&ay);assert(ax==-32767&&ay==0);
 yaw579=0;

 for(int key:{3,4})for(float residual:{38.f,51.f,75.02f,79.f,80.f,86.f,88.f,96.f,96.02f,102.01f,105.f}){
    State s{};s.pending569=key;s.prefix574=true;s.hunter569=h545;s.deadline569=2500*MS;sent=0;
    act575=0;tbl575=0;sample_hold576(h545);
    tick569(s,MS);tick569(s,100*MS);assert(!sent&&touch_b==BTN_Y);
    act575=0x114;tbl575=2044;frame575=residual;
    sample_hold576(h545);tick569(s,120*MS);assert(!sent&&touch_b==BTN_Y&&!s.neutral574);
    for(int f=0;f<=(key==3?30:20);f++){
       frame575=f;sample_hold576(h545);updates++;tick569(s,(140+17*f)*MS);
       assert(!sent&&touch_b==(f==(key==3?30:20)?0:BTN_Y));
    }
    updates++;tick569(s,680*MS);assert(sent==1&&last==key&&!touch_b);
    tick569(s,690*MS);assert(sent==1);
 }

 for(int xa:{0,1})for(int change:{0,1,2}){
  State s{};sent=0;s.pending569=xa?3:4;s.deadline569=2500*MS;s.hunter569=h545;
  act575=0x114;tbl575=2044;frame575=10;delay575=0;
  sample_hold576(h545);assert(!hold_phase576(h545));
  tick569(s,10*MS);assert(touch_b==BTN_Y&&!sent);
  if(change==2){
    act575=0;tick569(s,15*MS);assert(!touch_b&&!sent&&!s.pending569);continue;
  }
  if(change){
   act575=0x115;tbl575=2045;
   for(float f:{39.f,39.01f,39.01f}){
    frame575=f;sample_hold576(h545);updates++;
    tick569(s,(20+updates)*MS);assert(!sent&&touch_b==BTN_Y&&!s.neutral574);
   }
  }
  frame575=change?0.f:(xa?30:20)-0.125f;
  tick569(s,700*MS);assert(touch_b==BTN_Y&&!sent);
  if(!change)frame575+=0.125f;sample_hold576(h545);delay575=1;
  tick569(s,710*MS);assert(touch_b==BTN_Y&&!sent);
  delay575=0;tick569(s,725*MS);assert(!touch_b&&!sent);
  updates++;tick569(s,740*MS);assert(!touch_b&&sent==1&&last==(xa?3:4));
  tick569(s,760*MS);assert(sent==1);
 }
 assert(hold_phase576(h545+4)==0);
 act575=0;sample_hold576(h545);
 act575=0x115;tbl575=2045;frame575=1;sample_hold576(h545);
 assert(valor_gate575(h545,0,0)==1);
 assert(valor_gate575(h545,1,0)==2&&valor_gate575(h545,2,0)==2);
 frame575=30;sample_hold576(h545);assert(valor_gate575(h545,0,0)==2);
 act575=0x114;tbl575=2044;
 for(float frame:{4.f,14.f,16.f,17.f,23.f,25.f,27.f,29.01f,30.f,32.f,33.f}){
    frame575=frame;sample_hold576(h545);
    assert(valor_gate575(h545,1,0)==(frame>=30?2:1));
    assert(valor_gate575(h545,2,0)==(frame>=20?2:1));
    assert(valor_gate575(h545,0,0)==1);
 }
 act575=0;tbl575=0;sample_hold576(h545);assert(!hold_phase576(h545));

 for(int stage:{1,2})for(int mode=0;mode<7;mode++)for(int drag:{0,1}){
  State s{};Finger f{};f.ctl=C_SHEATHE;f.single=BTN_Y;f.t0=MS;f.drawn544=drawn601=true;
  int old=actions[10],outer=actions[11];if(mode)actions[10]=actions[11]=SW_PRE_R569+mode-1;
  sent=0;valor=true;ready=false;
  if(!drag)assert(radial_input(s,f,510*MS,false)==BTN_Y&&f.yStarted574);
  f.radial_stage=1;f.radial_sent=0;
  if(drag)assert(!radial_input(s,f,300*MS,false));
  assert(radial_input(s,f,550*MS,false)==(mode?BTN_Y:0)&&!s.pending569&&!sent);
  f.radial_stage=stage;
  assert(radial_input(s,f,560*MS,false)==(mode&&stage==1?BTN_Y:0));
  if(!mode){
    assert(!s.pending569 && sent==(stage==2));
    assert(radial_input(s,f,570*MS,true)==(stage==1?3:0));
    assert(!s.pending569 && sent==(stage==2) && (stage==1||last==BTN_R));
    assert(!radial_input(s,f,571*MS,true));
  }else{
    assert(bool(s.pending569)==(stage==2));
    assert(!radial_input(s,f,570*MS,true)&&s.pending569&&!sent);
    tick569(s,590*MS);assert(!sent&&!touch_b&&!s.prefix574);
    tick569(s,650*MS);tick569(s,670*MS);
    int want[]={0,4,1,2,3,516,5};
    assert(valor&&sent==1&&last==want[mode]&&!s.pending569);
  }
  valor=false;
  actions[10]=old;actions[11]=outer;
 }
 sent=clicks=last=0;
 for(int side:{0,1})for(int a:{SW_TOGGLE_R566,SW_TOGGLE_ZL570}){
    State s{};selectedEdge[side]=a+1;
    for(int k=0;k<2;k++){
       Finger f{};f.kind=F_EDGE;f.part=side;f.ctl=a;Event e{};float x=side?90:-90;
       assert(edge556(s,&f,&e,x,0)&&edge556(s,&f,&e,x,0));
       e.type=SDL_EVENT_FINGER_UP;assert(edge556(s,&f,&e,x,0));
       assert((a==SW_TOGGLE_R566?s.toggleR566:s.toggleZL570)==(k==0));
    }
 }
 {State s{};Finger f{};f.kind=F_ARC543;f.y0=-200;Event e{};
 actions[8]=SW_ARC_RX569;actions[9]=SW_ARC_RA569;
 move546(s,&f,&e,-40,-200);assert(sent==1&&last==5&&!f.done);
 move546(s,&f,&e,-90,-200);move546(s,&f,&e,-87,-200);assert(sent==1);
 move546(s,&f,&e,-60,-200);assert(sent==2&&last==6);
 move546(s,&f,&e,-95,-200);assert(sent==3&&last==5);
 move546(s,&f,&e,400,-200);assert(sent==3&&f.done);
 actions[8]=actions[9]=0;
 }
 for(int stage:{1,2})for(int a=0;a<6;a++){
  State s{};Finger f{};f.ctl=C_SHEATHE;f.drawn544=drawn601=true;f.radial_stage=stage;
  int old=actions[9+stage];actions[9+stage]=SW_PRE_R569+a;
  sent=0;valor=true;ready=false;
  radial_input(s,f,1,false);assert(bool(s.pending569)==(stage==2));
  radial_input(s,f,2,true);assert(s.pending569&&!sent);
  updates+=3;tick569(s,10);assert(!sent&&touch_b==BTN_Y);
  tick569(s,20);assert(!sent);
  tick569(s,260*MS);assert(!sent&&!touch_b);updates++;tick569(s,277*MS);assert(!touch_b&&valor);valor=false;
  int expected[]={4,1,2,3,516,5};assert(sent==1&&last==expected[a]);
  s.pending569=4;tick569(s,50,true);assert(!s.pending569&&sent==1);
  s.pending569=4;tick569(s,3000*MS);assert(!s.pending569&&sent==1);
  s.pending569=4;s.hunter569=0;tick569(s,40);assert(!s.pending569&&sent==1);
  actions[9+stage]=old;
 }
 sent=last=clicks=strongCount=0;
 for(int i=0;i<14;i++){
    int old=actions[i];for(int action:{SW_TOGGLE_R566,SW_TOGGLE_ZL570}){actions[i]=action;State s{};bool &held=action==SW_TOGGLE_R566?s.toggleR566:s.toggleZL570;
    for(int n=0;n<2;n++){
       Finger f{};Event e{};
       if(i==8||i==9){
          f.kind=F_ARC543;
          assert(move546(s,&f,&e,i==8?-200:200,0));
          assert(move546(s,&f,&e,i==8?-200:200,0));
       }else{
          f.ctl=i>=10?C_SHEATHE:i%4>=2?C_HEAVY:C_LIGHT;
          f.drawn544=drawn601=i<4||i==10||i==11;f.radial_stage=1+i%2;
          for(int k=1;k<=10;k++)radial_input(s,f,k*MS,false);
          assert(held==bool(n^(i%2)));
          radial_input(s,f,20*MS,true);radial_input(s,f,21*MS,true);
       }
       assert(held==(n==0));}
    }
    actions[i]=old;
 }
 clicks=sent=pulses=0;
 for(bool drawn:{true,false})for(int stage:{1,2}){
   Finger f{};f.ctl=C_SHEATHE;f.single=BTN_Y;f.drawn544=drawn601=drawn;f.t0=MS;State s{};
   assert(!longAttack558(f,401*MS)&&longAttack558(f,402*MS));
   assert(radial_input(s,f,402*MS,false)==BTN_Y);
   f.radial_stage=stage;f.radial_sent=0;sent=last=clicks=0;
   assert(radialChoice556(f)==(drawn?(stage==1?17:0):16));
   assert(!radial_input(s,f,403*MS,false));
   assert(radial_input(s,f,404*MS,true)==(drawn&&stage==1?3:0));
   assert(sent==(drawn&&stage==2)&&(!sent||last==BTN_R));
 }
 for(int slot:{0,2,4,6,10,12})for(int act=SW_DX561;act<=SW_UPB561;act++){
   int old=actions[slot];actions[slot]=act;State s{};Finger f{};f.radial_stage=1;
   f.ctl=slot>=10?C_SHEATHE:slot%4?C_HEAVY:C_LIGHT;
   f.drawn544=drawn601=slot<4||slot==10;f.x=-40;f.y=-40;
   assert(!radial_input(s,f,1*MS,false));
   assert(bool(s.pulse[0].buttons)==(act<SW_UPX561));
   f.x=100;f.y=0;assert(!radial_input(s,f,2*MS,false));
   assert(!radial_input(s,f,3*MS,true));
   auto &p=s.pulse[0];int key[]={BTN_X,BTN_A,BTN_B};
   assert(p.buttons==(BTN_R|key[(act-SW_DX561)%3])&&!s.pulse[1].buttons);
   if(act<SW_UPX561)assert(p.x==-23170&&p.y==23170);else assert(p.x==32767&&p.y==0);
   prepare583(p,h545,3*MS,0,0);
   assert(!directionAxis580(p));
   assert(!orderedDirection580(p,10*MS,BTN_R));
   assert(orderedDirection580(p,100*MS,0)==BTN_R&&!directionAxis580(p));
   updates++;
   assert(orderedDirection580(p,129*MS,0)==BTN_R&&!directionAxis580(p));
   assert(orderedDirection580(p,130*MS,0)==BTN_R&&directionAxis580(p));
   assert(orderedDirection580(p,160*MS,0)==BTN_R&&directionAxis580(p));
   updates++;
   assert(orderedDirection580(p,161*MS,0)==(BTN_R|key[(act-SW_DX561)%3])&&directionAxis580(p));
   assert(p.until==231*MS);
   assert(orderedDirection580(p,230*MS,0)==p.buttons&&p.until==231*MS);
   Pulse late=p;late.step580=1;
   assert(orderedDirection580(late,100*MS,0)==BTN_R&&!directionAxis580(late));
   assert(orderedDirection580(late,300*MS,0)==BTN_R&&directionAxis580(late));
   assert(orderedDirection580(late,400*MS,0)==late.buttons);
   Pulse normal{};normal.buttons=BTN_A|BTN_R;
   assert(orderedDirection580(normal,1,0)==normal.buttons&&directionAxis580(normal));
   assert(orderedDirection580(normal,2,BTN_A)==BTN_R);
   actions[slot]=old;
 }

 assert(gestureMask556(25)==(BTN_R|BTN_A|BTN_B));
 assert(gestureMask556(26)==(BTN_R|BTN_Y));
 for(int i:{0,2,4,6})for(int exit:{0,1}){
    State s{};Finger f{};f.ctl=i%4?C_HEAVY:C_LIGHT;f.drawn544=drawn601=i<4;f.radial_stage=1;
    int old=actions[i],out=actions[i+1];actions[i]=SW_HOLDXA559;actions[i+1]=SW_RY559;
    clicks=sent=0;
    for(int k=1;k<=500;k++)assert(radial_input(s,f,k*MS,false)==(BTN_X|BTN_A));
    assert(!clicks&&!sent);
    if(exit){f.radial_stage=2;f.radial_sent=0;assert(!radial_input(s,f,501*MS,false)&&last==(BTN_R|BTN_Y));}
    assert(!radial_input(s,f,502*MS,true)&&sent==exit&&clicks==exit);
    actions[i]=old;actions[i+1]=out;
 }
 for(int ctl:{C_LIGHT,C_HEAVY})for(bool drawn:{true,false})for(int ms:{100,400,401})for(int mode=0;mode<6;mode++){
 State s{};Finger finger{};Finger *f=&finger;f->ctl=ctl;f->single=ctl==C_LIGHT?BTN_X:BTN_A;f->t0=10*MS;f->drawn544=drawn601=drawn;
 int i=(drawn?0:4)+(ctl==C_HEAVY?2:0),old=actions[i],outer=actions[i+1];
 actions[i]=mode==2?16:mode>=3&&mode<=4?22:ctl==C_LIGHT?4:6;actions[i+1]=0;
 clicks=sent=last=0;values545[0]=mode==3?99:100;
 uint64_t event_ns=(ms+10)*MS,held=ms>400?f->single:0;
 if(held)assert(radial_input(s,*f,event_ns,false)==held);
 int initial=clicks;
 auto cross=[&](int stage){
 """+t[t.index('f->holdInner558=stage==1'):t.index('                if(f->ctl==C_SHEATHE)\n                    fprintf(stderr,"[Xth] Y579 cross')]+r"""
 f->radial_sent=0;};
 if(mode!=5){
 cross(1);
 for(int k=0;k<5;k++)assert(radial_input(s,*f,event_ns+k*MS,false)==held);
 assert(!sent&&clicks==initial);
 }
 if(mode==1||mode==5){cross(2);assert(!radial_input(s,*f,event_ns,false)&&sent==1&&last==BTN_R);}
 auto mask=radial_input(s,*f,event_ns,true);
 assert(mask==(mode==0?(held|(ctl==C_LIGHT?BTN_A:BTN_X)):0));
 if(mode==4)assert(last==(16|held));
 assert(!radial_input(s,*f,event_ns,true));
 assert(sent==(mode==1||mode==4||mode==5)&&clicks==initial+(mode!=2&&mode!=3));
 actions[i]=old;actions[i+1]=outer;values545[0]=100;
 }
 for(int side:{0,1})for(int action=0;action<27;action++){
   State s{};Finger f{};Event e{};clicks=sent=last=0;
   selectedEdge[side]=action==16?0:action+1;
   f.kind=F_EDGE;f.part=side;f.ctl=action;f.btn=edge_key(selectedEdge[side]);
   float dx=side?100:-100;
   assert(edge556(s,&f,&e,-dx,0)&&!clicks);
   if(action==SW_OFF556){assert(!f.kind&&!f.btn&&!sent&&!s.edge_mask[side]);continue;}
   assert(edge556(s,&f,&e,dx,0));
   assert(edge556(s,&f,&e,dx,0));
   assert(clicks==(action!=16));
   if(action>=22 && action<=24)assert(sent==1&&last==(16<<(action-22))&&!s.edge_mask[side]);
   else assert(s.edge_mask[side]==gestureMask556(action));
   e.type=SDL_EVENT_FINGER_UP;assert(edge556(s,&f,&e,dx,0)&&!f.kind);
 }
 for(int i=0;i<3;i++){
   values545[i]=0;State s{};sent=clicks=0;
   assert(!gestureArt556(s,22+i,false)&&!sent&&!clicks);
   values545[i]=values545[i+3];
 }

 const int starts[][2]={{1247,285},{1224,279},{1196,298},{1204,291},{1208,296},{1199,298},{1200,290},{1211,297},{1202,303},{1222,284},{1206,285},{1207,314},{1235,291},{1227,279},{1194,290},{1225,278},{1208,289},{1217,256},{1195,260}};
 for(float scale:{1.f,1.5f,2.f})for(auto &point:starts)for(int dir:{-1,1}){
  float x=scale*(point[0]-1242), y=scale*(point[1]-378);
  assert(arcHit543(x,y,56.16f*scale,380,125));
  State s{};s.h=720*scale;Finger f{};f.kind=F_ARC543;f.x0=x;f.y0=y;
  Event e{};pulses=0;
  assert(move546(s,&f,&e,x+dir*350*scale,y)&&pulses==1&&last==BTN_R&&s.arcDir543==dir);
  assert(move546(s,&f,&e,x,y+300*scale)&&pulses==1);
  e.type=SDL_EVENT_FINGER_UP;
  assert(move546(s,&f,&e,x,y)&&!f.kind&&pulses==1);
 }
 assert(!arcHit543(0,-55,56.16f,380,125));
 assert(!arcHit543(150,0,56.16f,380,125));
 assert(!arcHit543(0,-250,56.16f,380,125));

assert(!weapon_art_ready545(-1)&&!weapon_art_ready545(3));
h545=0;assert(!weapon_art_ready545(0));h545=0x8000000;
for(int slot=0;slot<3;slot++)for(int drawn:{0,1})for(int mode:{0,1,2,3,4}){
 State s{};Finger f{};f.ctl=slot?C_HEAVY:C_LIGHT;f.drawn544=drawn601=drawn;f.single=f.ctl;
 f.moved=true;f.radial_h=1000;f.x=20;sent=0;clicks=0;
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
 assert(!radial_input(s,f,700*MS,true)&&!sent && clicks==0);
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
 State s{}; Finger f{};f.single=f.ctl=key;f.drawn544=drawn601=drawn;sent=0;
 clicks=0; assert(radial_input(s,f,1,false)==key && clicks==1);
 assert(radial_input(s,f,2,true)==key && clicks==1);
 f.radial_stage=range_stage(0,1.2f*r,r,4.4f*r);
 assert(radial_input(s,f,900*MS,false)==0 && sent==0 && clicks==1);
 if(outer){
 f.radial_stage=range_stage(1,4.5f*r,r,4.4f*r);
 assert(radial_input(s,f,999*MS,false)==0 && sent==1);
 }
 f.radial_stage=range_stage(f.radial_stage,0,r,4.4f*r);
 auto result=radial_input(s,f,1000*MS,true);
 assert(clicks==2);
 if(outer)assert(!result && sent==1 && last==(key==1?16:64));
 else if(key==2)assert(!result && sent==1 && last==32);
 else assert(!sent && result==(drawn?3:7));
 }
}
const int expected[]={17,22,23,24,18,22,23,24,0,0};
for(int i=0;i<10;i++)assert(actions[i]==expected[i]);
assert(gestureMask556(17)==3&&gestureMask556(18)==7&&gestureMask556(19)==5&&gestureMask556(20)==6&&gestureMask556(21)==516);
for(int i=0;i<10;i++)for(int action=0;action<27;action++){
 State s{};Finger f{};Event e{};clicks=sent=pulses=last=0;
 actions[i]=action;
 uint64_t key=gestureMask556(action);
 if(i<8){
  f.drawn544=drawn601=i<4;f.ctl=(i%4>=2)?C_HEAVY:C_LIGHT;f.radial_stage=1+i%2;
  assert(radialChoice556(f)==action);
  auto a=radial_input(s,f,100*MS,false);
  assert(!a);if(!(i%2))assert(!clicks&&!sent);
  auto b=radial_input(s,f,200*MS,true);
  if(i%2)assert(!b);else assert(b==key);
  assert(!radial_input(s,f,210*MS,true));
 }else{
  f.kind=F_ARC543;float dx=i==8?-200:200;
  assert(move546(s,&f,&e,dx,0)&&f.done);
  assert(move546(s,&f,&e,-dx,0));
  assert(pulses==int(key!=0));
 }
 assert(clicks==int(action!=SW_OFF556));
 if(action>=22 && action<=24)assert(sent==1&&last==(16<<(action-22)));
 else if(key && (i%2 || i>=8))assert(last==key);
 actions[i]=expected[i];
}
for(float h:{720.f,1080.f,1440.f}){
 assert(edge_step(.036f*h,.04f*h,h)&&!edge_step(-.05f*h,0,h));
 assert(!edge_step(.03f*h,0,h)&&!edge_step(.04f*h,.2f*h,h));
 for(int side:{-1,1})assert(arcStep544(side*.021f*h,.025f*h,h));
 assert(!arcStep544(.019f*h,0,h)&&!arcStep544(.025f*h,.1f*h,h));
}

 for(int stage:{1,2})for(int choice:{SW_PRE_HOLD_X617,SW_HOLD_X617}){
  State s{};Finger f{};f.ctl=C_SHEATHE;f.radial_stage=stage;f.drawn544=drawn601=true;
  int old=actions[9+stage];actions[9+stage]=choice;group582=0;
  bool pre=choice==SW_PRE_HOLD_X617;
  assert(radial_input(s,f,100*MS,false)==BTN_X);
  assert(radial_input(s,f,200*MS,false)==BTN_X);updates++;
  for(int k=0;k<1000;k++)assert(radial_input(s,f,(300+k)*MS,false)==BTN_X);
  assert(!radial_input(s,f,1500*MS,true));assert(!f.holdX617.phase);
  actions[9+stage]=old;
 }
}
"""
for a,b in [('if(f->kind==F_ARC543) {','if (f->kind==F_BUTTON && f->radial)'),('if (f->kind == F_EDGE) {','if (f->kind == F_WHEEL) {')]:
 block=t[t.index(a):t.index(b,t.index(a))]
 assert 'F_CAMERA' not in block and 'return true;' in block
base=Path(__file__).with_name('run_detail541.py').read_text('utf8')
exec(base[base.index("(out/'test.cpp').write_text"):])

