from pathlib import Path
import subprocess,os
root=Path(__file__).resolve().parents[1]
out=root.parent/'build/hunters548-tests';out.mkdir(exist_ok=True)
c=(root/'runtime/hle/menuptr.c').read_text('utf8')
code=c[c.index('static _Atomic uint64_t hunter_seen548'):c.index('static void cursor_update_as')]
code=code.replace('_Atomic uint64_t','std::atomic<uint64_t>').replace('_Atomic unsigned','std::atomic<unsigned>').replace('_Atomic int','std::atomic<int>')
source=r"""
#include <atomic>
#include <cassert>
#include <cstdint>
#include <initializer_list>
#include "hunter_touch548.h"
#include "village_touch512.h"
#include "palico_touch527.h"
struct Cpu{uint32_t r[16]={};};
static uint64_t now=1000000000;
static uint64_t plat_now_ns(){return now;}
static int selected=-1,row=0,type=2;
static void menuptr_select(int cell,bool pick){assert(!pick);selected=cell;}
#define LD8(a) row
#define LD32(a) type
"""+code+r"""
int main(){
 for(float aspect:{1.6f,16.f/9,2.2f,2.4f}){
  float w=720*aspect,h=720;
  float sx=fminf(1.f,(16.f/9)/aspect),sy=fminf(1.f,aspect/(16.f/9));
  for(int i=0;i<3;i++)for(float gx:{330.f,640.f,950.f}){
   float gy=200+i*98,fx=640+(gx-640)*sx,fy=360+(gy-360)*sy;
   float x=fx*w/1280,y=fy*h/720,px,py;
   village_point512(x,y,w,h,aspect,&px,&py);
   assert(hunter_row548(1,px,py)==i);
  }
  float t[4];hunter_footer_map548(aspect,t);
  assert(fabsf((1280*t[0]+t[1])-(640+640*sx))<.001f);
  assert(fabsf((720*t[2]+t[3])-(360+360*sy))<.001f);
  // The glyph, text, border and hit rectangle use the same affine map.
  for(float y:{670.f,700.f}){
   float tx=1120*t[0]+t[1],ty=y*t[2]+t[3];
   assert(tx>=(1100-8)*t[0]+t[1]&&tx<(1286*t[0]+t[1]));
   assert(ty>=(y-6)*t[2]+t[3]&&ty<((y+26)*t[2]+t[3]));
  }
 }
 for(int i=0;i<3;i++){
  const float y[]={220,295,400};
  assert(hunter_row548(2,600,y[i])==i);
  assert(hunter_row548(2,530,y[i])==100+i);
  assert(hunter_row548(2,944,y[i])==110+i);
 }
 assert(hunter_row548(1,650,502)==10);
 assert(hunter_row548(2,650,502)==10);
 assert(hunter_row548(1,400,279)==-1);
 assert(hunter_row548(1,200,300)==-2);
 assert(hunter_row548(3,1100,60)==30);
 assert(hunter_row548(3,1210,60)==31);
 assert(hunter_row548(3,640,300)==20);
 Cpu cpu;hunter_cursor548(&cpu,0x995a9c,0);
 assert(hunter_mode548()==1);auto epoch=hunter_epoch_get548();
 now++;hunter_cursor548(&cpu,0x995a9c,0);assert(hunter_epoch_get548()==epoch);
 now++;hunter_cursor548(&cpu,0x99578c,0);assert(hunter_mode548()==2&&hunter_epoch_get548()!=epoch);
 for(int keyType:{1,2,6,8})for(int dir:{-1,1}){
  type=keyType;row=0;hunter_cursor548(&cpu,0x99578c,0);
  hunter_change548(2,dir);assert(selected==2);
  cpu.r[1]=0;hunter_cursor548(&cpu,0x996628,0);assert(cpu.r[1]==0);
  row=2;hunter_cursor548(&cpu,0x99578c,0);hunter_cursor548(&cpu,0x996628,0);
  uint32_t prev=0,next=0;palico_keys527(type,&prev,&next);assert(cpu.r[1]==(dir<0?prev:next));
  cpu.r[1]=0;hunter_cursor548(&cpu,0x996628,0);assert(!cpu.r[1]);
 }
 hunter_change548(2,1);now+=500000000;cpu.r[1]=0;
 hunter_cursor548(&cpu,0x996628,0);assert(!cpu.r[1]&&!hunter_mode548());
 hunter_cursor548(&cpu,0x79fbe0,0);assert(hunter_mode548()==3);
 selected=-1;hunter_change548(2,1);assert(selected==-1);
}
"""
base=Path(__file__).with_name('run_detail541.py').read_text('utf8')
exec(base[base.index("(out/'test.cpp').write_text"):])
