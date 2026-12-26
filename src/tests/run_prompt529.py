from pathlib import Path
import os,subprocess
root=Path(__file__).resolve().parents[1];out=root.parent/'build/prompt-tests';out.mkdir(parents=True,exist_ok=True)
menu=(root/'runtime/hle/menuptr.c').read_text('utf8');touch=(root/'runtime/touch.cpp').read_text('utf8');learn=(root/'runtime/menulearn.c').read_text('utf8')
a=menu.index('// All common popup stages');b=menu.index('// ---- geometries',a)
code=menu[a:b].replace('_Atomic ','').replace('atomic_load(', 'load(').replace('atomic_store(', 'store(').replace('atomic_exchange(', 'exchange(').replace('atomic_fetch_add(', 'add(')
source=r"""
#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include "outside_guard529.h"
template<class T>T load(T*p){return *p;}
template<class T,class V>void store(T*p,V v){*p=(T)v;}
template<class T,class V>T exchange(T*p,V v){T old=*p;*p=(T)v;return old;}
template<class T,class V>void add(T*p,V v){*p+=(T)v;}
struct Cpu {uint32_t r[16];};
static unsigned char mem[4096];
#define LD32(a) (*(uint32_t*)(mem+(a)))
#define ST8(a,v) (mem[a]=(v))
static uint64_t now=1000000000;
uint64_t plat_now_ns(){return now;}
static unsigned native_calls;
void fnhook_call_original(Cpu*,uint32_t fn){assert(fn==0x84bc40);native_calls++;}
"""+code+r"""
void open(Cpu&c,int type){
 now+=200000000;LD32(c.r[0]+0x50)=type;LD32(c.r[0]+0x4c)=2;LD32(c.r[0]+0x5c)=0;prompt_update529(&c);
}
int main(){
 Cpu c{};c.r[0]=128;open(c,1);assert(prompt_active529());unsigned e=prompt_epoch529();
 // Real frame bounds from the two supplied screenshots, native 1280x720 coordinates.
 for(float bottom:{520.f,583.f}){
  prompt_frame529(348,bottom-320,932,bottom);
  assert(prompt_hit529(570,bottom-66)==0);assert(prompt_hit529(710,bottom-66)==1);
  assert(prompt_hit529(640,bottom-66)==-1);assert(prompt_hit529(950,bottom-66)==-2);
  for(int row:{0,1}){
   prompt_choose529(row,e);Cpu input{};input.r[0]=c.r[0]+0x6c;input.r[1]=0x4000;
   prompt_input529(&input);assert(mem[input.r[0]]==row && input.r[1]==0x2000);
   input.r[1]=0;prompt_input529(&input);assert(input.r[1]==0);
  }
 }
 prompt_choose529(0,e);Cpu wrong{};wrong.r[0]=300;prompt_input529(&wrong);assert(prompt529_request);
 open(c,4);assert(prompt_epoch529()!=e);prompt_frame529(348,200,932,520);
 prompt_choose529(1,e);assert(!prompt529_request);
 for(int type:{0,2,3,5,6,7,8,9,10,11,12}){open(c,type);assert(!prompt_active529());}
 open(c,1);LD32(c.r[0]+0x5c)=2;prompt_update529(&c);assert(!prompt_active529());
 OutsideGuard529 gate;gate.update(11,now);auto epoch=gate.epoch;auto start=now;
 assert(!gate.permits(epoch,start+299999999,start+299999999));
 assert(!gate.permits(epoch,start+299999999,start+900000000)); // early DOWN cannot become a late B
 assert(gate.permits(epoch,start+300000000,start+300000000));
 assert(gate.permits(epoch,start+320000000,start+330000000));
 gate.update(12,start+340000000);assert(!gate.permits(epoch,start+320000000,start+350000000));
 gate.update(0,start+350000000);assert(!gate.permits(gate.epoch,start+700000000,start+710000000));
 gate.update(12,start+720000000);assert(!gate.permits(gate.epoch,start+730000000,start+740000000));
 for(float a:{4.f/3,16.f/9,2.2f,2.4f}){
  float sx=fminf(1,(16.f/9)/a),sy=fminf(1,a/(16.f/9));
  open(c,1);prompt_frame529(348,200,932,520);
  for(float nx:{570.f,710.f}){
   float px=nx*sx+640*(1-sx),py=454*sy+360*(1-sy);
   assert(prompt_hit529((px-640*(1-sx))/sx,(py-360*(1-sy))/sy)==(nx==570?0:1));
  }
 }
 open(c,2);assert(!prompt_active529());assert(prompt_window_visible537());
 now+=349000000;assert(prompt_window_visible537());now+=2000000;assert(!prompt_window_visible537());
 puts("PASS: shared Yes/No native selection, both dialog heights, Yes/No independently, wrong owner, stale request, animation exclusion, 300ms boundary, early press swallowed, reopen, four ratios");
}
"""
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
# All raw outside B releases use the guard; explicit footer B remains separate.
skip='if(f->ctl==42 && !f->moved && meal_skip542())host_input_press("B",3);'
assert skip in touch and 'host_input_press("B",' not in touch.replace(skip,'')
assert 'hit==-2 && f->part!=542 && !save_shape542() && !touch_loading_active() && !results538()' in touch
assert touch.index('f->part=542;')<touch.index('int footer=menu_footer_hit533')

assert 'outsideGuard529.permits(f->outside_epoch529,f->t0,now)' in touch
assert 'town_hidden520() || results538() || connection538() || prompt_window_visible537() || saving533() || prompt_active529()' in touch
assert 'if ((touch_loading_active() && !prompt_active529())' in touch
assert 'prompt_frame529(348,lo,932,hi)' in learn
print('PASS: outside B release paths guarded, generic prompt priority, controller icon during save prompt')

