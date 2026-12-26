from pathlib import Path
import os,subprocess
root=Path(__file__).resolve().parents[1]
out=root.parent/'build/menu567';out.mkdir(exist_ok=True)
t=(root/'runtime/touch.cpp').read_text('utf8')
m=(root/'runtime/hle/menuptr.c').read_text('utf8')
def part(s,a,b):
 i=s.index(a);return s[i:s.index(b,i)]
source=r"""
#include <cmath>
#include <cstdio>
#include <cstdint>
#include <cassert>
#include <algorithm>
#include <unordered_map>
#include <atomic>
#define _Atomic
#define OPEN_NS 150000000ull
#define LOG(...)
#define LD32(x) ram[x]
#define LD8(x) ram[x]
#define ST32(x,y) ram[x]=(y)
#define atomic_store(p,x) *(p)=(x)
#define atomic_load(p) (*(p))
#define atomic_exchange(p,x) std::exchange(*(p),x)
#include <utility>
std::unordered_map<unsigned,unsigned>ram;
uint64_t now=1000000000;
uint64_t plat_now_ns(){return now;}
struct Cpu{uint32_t r[16];};
int presses,target;
void fnhook_call_original(Cpu*c,unsigned fn){
 assert(fn==0x88916c);
 presses=ram[0x10000+0x6bfc];target=ram[0x3000+0x78];
}
"""+part(t,'static int keeperHit585','static std::atomic<uint64_t> padTap554')+part(m,'static _Atomic uint64_t language567_seen','void menuptr_init(')+part(m,'static _Atomic uint64_t options567_seen','static _Atomic uint32_t front_choice507')+r"""
bool download585;
#define atomic_load(p) (*(p))
struct Cursor584{int lr,cols,cells;};
struct MenuGeom{int lr;int x,y,w,h,dy;int cols;bool builtin;};
bool panel584(Cursor584 c,MenuGeom*out){
"""+part(m,'    // The housekeeper','    if(c.lr==0x8e563c')+r"""
return false;}
int hit584(int cells,float x,float y){
 download585=cells==2; Cursor584 c{0x98a85c,1,cells}; MenuGeom g{};
 constexpr int MENUPTR_NONE=-1;
 if(!panel584(c,&g))return -1;
"""+part(m[m.index('int menuptr_hit(float'):],'    if(c.lr==0x98a85c && c.cols==1','    if(c.lr==0x98a85c && c.cells==7')+r"""
 return -1;}
int main(){
 auto k=[](int panel,int x,int y){return keeperHit585(panel,x,y,3168,1440,2.2f);};
 assert(k(2,2350,236)==0 && k(2,2350,310)==1 && k(3,2350,310)==2);
 assert(k(1,1880,310)==0 && k(1,1880,385)==1);
 assert(k(2,1880,310)==-1 && k(1,2350,310)==-1);
 for(int i=0;i<10;i++)assert(k(4,2440,234+i*72)==i);
 assert(k(4,2556,164)==100 && k(4,2770,164)==101 && k(4,1650,310)==-1);

 for(float w:{3168.f,2560.f,1920.f,1600.f}){
 float h=1440,scale=std::min(w/1280,h/720),k=std::min(1.075f,(w/scale-4)/1252);
 auto tap=[&](int n,float x,float y){return hit584(n,640+(x-w/2)/scale/k,140+((y-h/2)/scale+220)/k);};
 if(w==3168){
 assert(tap(3,2595,233)==1 && tap(3,2595,308)==2);
 assert(tap(2,2007,308)==0 && tap(2,2007,385)==1);
 assert(tap(2,2595,308)==-1 && tap(7,2595,308)==-1);}
 for(int n:{2,3})for(int i=0;i<n;i++)
 assert(tap(n,w/2+((n==2?832:1110)-640)*scale*k,h/2+((n==2?14:-58)+36*i)*scale*k-220*scale)==i);
 }
 Cpu c{{0x1000}};ram[0x1006]=1;ram[0x1005]=5;ram[0x1034]=0x2000;ram[0x2008]=0x3000;ram[0x1a3931c]=0x4000;ram[0x4000]=0x10000;
 language567_update(&c);assert(language567_active());
 for(float w:{3168.f,2560.f,3200.f,1920.f,1600.f}){
 float h=1440,k=std::min(w/1280,h/720);
 auto hit=[&](float x,float y){return languageHit567(w/2+(x-640)*k,h/2+(y-360)*k,w,h,w/h);};
 for(int i=0;i<5;i++)for(int j=0;j<2;j++){
 int id=hit(j?920:360,185+i*84);
 assert(id==(j?(i<2?7+i:0):i+1));
 language567_pick(id?id:-1);language567_update(&c);
 assert(presses==(id?8192:16384));if(id)assert(target==id);
 assert(!ram[0x10000+0x6bfc]);
 assert(hit(j?920:360,227+i*84)==0);
 }
 assert(!hit(640,180)&&!hit(950,600)&&hit(54,54)==-1);
 }
 language567_pick(-1);language567_update(&c);assert(presses==16384);
 language567_pick(3);ram[0x1006]=2;language567_update(&c);assert(!presses&&!language567_active());
 options567_seen=now;assert(options567_active());now+=OPEN_NS;assert(!options567_active());
 puts("PASS: seven languages, empty cells, spacing, back, modal guard and options expiry");
}
"""
source=source.replace("(MenuGeom){","MenuGeom{")
driver=(root/'tests/run_detail541.py').read_text('utf8').replace('c++17','c++20')
exec(driver[driver.index("(out/'test.cpp').write_text"):])
