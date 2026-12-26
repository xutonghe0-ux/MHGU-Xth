from pathlib import Path
import subprocess,os
root=Path(__file__).resolve().parents[1]
out=root.parent/'build/detail-tests';out.mkdir(exist_ok=True)
t=(root/'runtime/touch.cpp').read_text('utf8')
c=(root/'runtime/hle/menuptr.c').read_text('utf8')
code=c[c.index('static _Atomic uint64_t detail_seen541'):c.index('// A separate epoch keeps a touch')].replace('_Atomic uint64_t','std::atomic<uint64_t>')
source=r'''
#include <atomic>
#include <initializer_list>
#include <cassert>
#include <cstdint>
#include <cstdio>
#include "village_touch512.h"
static uint64_t seen=1000000000,now=seen,g_town_ns=0,MS=1000000;
float g_render_aspect=2.2f;
uint64_t reward_last538(){return seen;}
uint64_t plat_now_ns(){return now;}
bool prompt=false;
bool prompt_active529(){return prompt;}
int visible_choice522(){return -1;}
bool menuptr_choice513(){return false;}
bool saving533(){return false;}
bool prompt_window_visible537(){return false;}
bool menuptr_open(){return false;}
bool presence_in_quest(){return true;}
'''+t[t.index('static bool results538()'):t.index('// Remember which shortcut')]+t[t.index('static bool hunter_out540'):t.index('static std::atomic<uint64_t> hubSeen571')]+r'''
#include "palico_touch527.h"
struct Cpu{unsigned r[16];};
#define LD32(a) 6
'''+code+t[t.index('static bool detail_hit541'):t.index('extern "C" bool event_camera542')]+t[t.index('static int ingredient_hit542'):t.index('static OutsideGuard529 outsideGuard529')]+t[t.index('static int swipe434('):t.index('static bool toggle570(')]+r'''
int main(){
 assert(detail_hit541(1,700,920,3168,1440));
 assert(!detail_hit541(1,2700,1100,3168,1440));
 assert(detail_hit541(2,710,460,3168,1440));
 assert(!detail_hit541(2,2300,430,3168,1440));
 assert(!detail_hit541(3,1600,710,3168,1440));
 assert(detail_hit541(3,270,310,3168,1440));
 assert(!swipe434(3,110,1440));
 for(unsigned lr:{0x920cb0u,0x924d78u,0x924e40u,0x925544u,0x923f3cu,0x921af8u})assert(detail_kind541(lr)==2);
 for(float a:{3040.f/1904,4.f/3,1.7777778f,2.2f,2.4f,1.6f}){
   g_render_aspect=a;float h=1904,w=h*a,t[4];meal_map519(a,t);
   auto hit=[&](float x,float y){return ingredient_hit542((x*t[0]+t[1])*w/1280,(y*t[2]+t[3])*h/720,w,h);};
   assert(t[1]>=-.001f && 1280*t[0]+t[1]<=1280.001f);
   assert(t[3]>=0 && 510*t[2]+t[3]<720);
   for(int i=0;i<8;i++)for(float x:{910.f,1090.f,1254.f})assert(hit(x,116+36*i)==i);
   assert(hit(1127,80)==8 && hit(1234,80)==9 && hit(640,360)==-1);
 }
 g_render_aspect=2.2f;
 Cpu cpu={};
 for(int k=1;k<=2;k++){
  now+=300000000;unsigned lr=k==1?0x921804:0x921af8;
  detail_update541(&cpu,lr,0);assert(detail_live541()==k);
  int page=0,n=k==1?5:2;
  for(int i=0;i<6;i++){
   detail_swipe541(k,swipe434(i%2?-120:120,4,1440));
   detail_update541(&cpu,lr,0);assert(cpu.r[1]==(i%2?0x80000:0x20000));
   page=(page+n+(i%2?-1:1))%n;assert(page==(i%2?0:1));
   cpu.r[1]=0;detail_update541(&cpu,lr,0);assert(!cpu.r[1]);
  }
 }
 detail_swipe541(2,1);detail_update541(&cpu,0x7aaf70,0);assert(detail_live541()==3);
 detail_update541(&cpu,0x921af8,0);assert(!cpu.r[1]);
 puts("PASS: two detail panels, one step per swipe, last page return, no sale, help takes priority");
 assert(!hunter_out540(500,120,880,400));
 assert(!hunter_out540(728,355,880,400));
 assert(hunter_out540(225,360,880,400));
 assert(hunter_out540(421,275,880,400));
 assert(hunter_out540(850,110,880,400));
 assert(finish_hit539(600,366,3168,1440));
 assert(!finish_hit539(600,300,3168,1440));
 assert(!connection_out538(2500,230,3168,1440));
 assert(connection_out538(1400,400,3168,1440));
 seen=now;assert(!advance539());now+=300*MS;assert(advance539());
 now+=90000*MS;assert(advance539());prompt=true;assert(!advance539());
 prompt=false;assert(!advance539());
 puts("PASS: Finish, connection panel, result advance and save stop");
}
'''
(out/'test.cpp').write_text(source,'utf8')
vc=r'C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat'
p=subprocess.run(f'call "{vc}" >nul && set',shell=True,capture_output=True,text=True,check=True);env=os.environ.copy()
for line in p.stdout.splitlines():
 k,sep,v=line.partition('=')
 if sep:env[k]=v
env['TEMP']=env['TMP']=str(out)
compiler=Path(next(v for k,v in env.items() if k.lower()=='vctoolsinstalldir'))/'bin/Hostx64/x64/cl.exe'
p=subprocess.run([str(compiler),'/nologo','/std:c++17','/EHsc','/I'+str(root/'runtime'),str(out/'test.cpp'),'/Fe'+str(out/'test.exe'),'/Fo'+str(out/'test.obj')],env=env,capture_output=True)
(out/'compile.log').write_bytes(p.stdout+p.stderr)
if p.returncode:print((p.stdout+p.stderr).decode(errors='replace'))
p.check_returncode();p=subprocess.run([str(out/'test.exe')],capture_output=True)
(out/'result.log').write_bytes(p.stdout+p.stderr);print((p.stdout+p.stderr).decode(errors='replace'));p.check_returncode()




