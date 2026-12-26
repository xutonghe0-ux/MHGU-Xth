from pathlib import Path
import os,subprocess
root=Path(__file__).resolve().parents[1];out=root.parent/'build/meld-tests';out.mkdir(parents=True,exist_ok=True)
s=(root/'runtime/hle/menuptr.c').read_text('utf8')
code=s[s.index('static _Atomic uint64_t meld_seen524;'):s.index('static void keeper_96006c')]
code=code.replace('_Atomic ','').replace('atomic_store(', 'store(').replace('atomic_exchange(', 'exchange(').replace('atomic_load(', 'load(')
source=r"""
#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include "village_touch512.h"
template<class T,class V> void store(T*p,V v){*p=(T)v;}
template<class T> T load(T*p){return *p;}
template<class T,class V> T exchange(T*p,V v){T a=*p;*p=(T)v;return a;}
static uint8_t mem[0x4000000];
static uint8_t* ptr(uint32_t a){return mem+(a>=0x8000000?a-0x8000000+0x2000000:a);}
#define LD8(a) (*ptr(a))
#define LD16(a) (*(uint16_t*)ptr(a))
#define LD32(a) (*(uint32_t*)ptr(a))
#define ST8(a,v) (LD8(a)=(v))
#define ST16(a,v) (LD16(a)=(v))
#define ST32(a,v) (LD32(a)=(v))
#define BIT_LEFT 0x80u
#define BIT_RIGHT 0x20u
static uint64_t g_present_count=1,keeper465,clock_ns=1000000000;
uint64_t plat_now_ns(){return clock_ns;}
bool menu_recent(uint64_t*p,uint64_t n){return *p && n-*p<100000000;}
struct Cpu{uint32_t r[16];};
static uint32_t obj=0x8100000,pad=0x8000000;
static int grants,sales,refreshes,appraisals,finishes;
static bool full=false,compact=false;
void fnhook_call_original(Cpu*c,uint32_t fn){
 assert(fn==0x8df3e8);unsigned stage=LD8(obj+5),key=LD32(pad+0x6bfc);
 if(stage==0 && (key&0x2000)){appraisals++;ST8(obj+5,1);}
 else if(stage==8 && (key&0x2000)){finishes++;}
 else if(stage==3 && (key&0x2000)){
  if(LD8(obj+0xd1)==1){sales++;ST8(obj+5,6);}else ST8(obj+5,4);
 }else if(stage==4){
  int col=LD8(obj+0x120);
  if(key&0x80){ST8(obj+0x120,(col+9)%10);refreshes++;}
  if(key&0x20){ST8(obj+0x120,(col+1)%10);refreshes++;}
  if(key&0x2000){int i=LD8(obj+0x120)+10*LD8(obj+0x121);
   if(!full && LD32(obj+0x448+i*60)==2){grants++;ST32(obj+0x448+i*60,3);
    if(compact){for(int j=i;j<9;j++)memcpy(ptr(obj+0x440+j*60),ptr(obj+0x440+(j+1)*60),60);ST32(obj+0x448+9*60,0);}
   }
  }
 }
}
"""+code+r"""
void tick(Cpu &c){clock_ns+=16000000;g_present_count++;meld_update524(&c);assert(LD32(pad+0x6bfc)==0);}
void setup(Cpu &c,int n){
 memset(ptr(obj),0,0x2000);ST8(obj+5,3);ST8(obj+0x122,10);ST8(obj+0x123,7);ST16(obj+0x128,70);
 ST32(0x1a3931c,0x1a39000);ST32(0x1a39000,pad);c.r[0]=obj;
 for(int i=0;i<n;i++){ST32(obj+0x440+i*60,i+100);ST32(obj+0x444+i*60,i);ST32(obj+0x448+i*60,2);}
 grants=sales=refreshes=appraisals=finishes=0;full=compact=false;meld_cancel524();tick(c);
}
void menu433_map(int,bool,float*m){m[0]=1.075f*16/9/2.2f;m[1]=640*(1-m[0]);m[2]=1.075f;m[3]=140*(1-m[2]);}
static int cart587"""+(root/'runtime/touch.cpp').read_text('utf8').split('static int cart587',1)[1].split('static int keeperHit585',1)[0]+r"""
int main(){
 for(int i=0;i<3;i++)assert(cart587(2040,320+266*i,3168,1440,2.2f)==i);
 assert(cart587(2250,320,3168,1440,2.2f)==-1);
 assert(box587(0,2110,246,3168,1440)==-4 && box587(3,2400,680,3168,1440)==-2);
 assert(box587(8,2110,246,3168,1440)==-1 && box587(0,600,300,3168,1440)==-1);

 Cpu c{};
 setup(c,10);ST8(obj+5,0);tick(c);meld_pick524(-4);tick(c);assert(appraisals==1);
 ST8(obj+5,2);tick(c);ST8(obj+5,3);for(int i=0;i<200;i++)tick(c);assert(grants==10 && !sales);
 setup(c,10);ST8(obj+5,0);tick(c);meld_pick524(-4);tick(c);meld_cancel524();tick(c);
 ST8(obj+5,3);for(int i=0;i<200;i++)tick(c);assert(!grants && !sales);

 setup(c,10);ST8(obj+5,0);tick(c);assert(meld_ready524());
 meld_pick524(-3);tick(c);assert(!appraisals && !sales);
 meld_pick524(-2);tick(c);assert(appraisals==1 && LD8(obj+5)==1 && !grants && !sales);
 for(int i=0;i<20;i++)tick(c);assert(appraisals==1 && !grants);
 setup(c,0);ST8(obj+5,8);tick(c);assert(meld_ready524());
 meld_pick524(-2);tick(c);assert(finishes==0);
 meld_pick524(-3);tick(c);assert(finishes==1 && !sales && !grants);
 setup(c,10);ST8(obj+5,0);tick(c);meld_pick524(-2);ST8(obj+5,3);tick(c);
 assert(!appraisals && !grants && LD8(obj+5)==3); // reject a queued request from the old stage
 for(int stage:{1,2,5,6,7}){ST8(obj+5,stage);tick(c);assert(!meld_ready524());}
 for(int stage:{0,8})for(float y:{100.f,110.f,133.f,134.f,150.f,167.f})for(float x:{28.f,200.f,391.f}){
  int h=meld_hit526(stage,x,y);
  assert(h==(stage==0?(y<134?-2:-1):(y>=134?-3:-1)));
 }
 assert(meld_hit526(0,900,110)==-1 && meld_hit526(8,900,110)==-1);
 for(float aspect:{4.f/3,16.f/9,2.2f,2.4f}){
  float sx=fminf(1,(16.f/9)/aspect),sy=fminf(1,aspect/(16.f/9));
  float k=fminf(1.075f,(1280.f/sx-4)/1252.f),mx=sx*k,my=sy*k;
  float tx=640*(1-mx),ty=360-220*sy-140*my;
  for(int stage:{0,8})for(float x:{29.f,200.f,391.f}){
   float y=stage==0?117.f:151.f;
   float px=(mx*x+tx)*(1440*aspect/1280),py=(my*y+ty)*2;
   assert(meld_hit526(stage,(px/(1440*aspect/1280)-tx)/mx,(py/2-ty)/my)==(stage==0?-2:-3));
  }
 }

 setup(c,10);meld_pick524(-2);for(int i=0;i<200;i++)tick(c);assert(grants==10 && sales==0 && refreshes==10);
 setup(c,10);compact=true;meld_pick524(-2);for(int i=0;i<200;i++)tick(c);assert(grants==10 && sales==0);
 setup(c,10);full=true;meld_pick524(-2);for(int i=0;i<100;i++)tick(c);assert(grants==0 && refreshes==1 && sales==0);
 setup(c,10);meld_pick524(7);for(int i=0;i<50;i++)tick(c);assert(grants==1 && LD32(obj+0x448+7*60)==3 && sales==0);
 setup(c,10);meld_pick524(-2);tick(c);meld_cancel524();for(int i=0;i<100;i++)tick(c);assert(grants==0);
 setup(c,10);meld_pick524(-2);tick(c);ST8(obj+5,6);for(int i=0;i<100;i++)tick(c);assert(grants==0 && sales==0);
 setup(c,10);meld_pick524(-3);tick(c);assert(sales==1);
 assert(meld_hit524(40,110)==-2 && meld_hit524(390,130)==-2 && meld_hit524(40,145)==-3);
 assert(meld_hit524(896,110)==0 && meld_hit524(1247,351)==69 && meld_hit524(870,110)==-1);
 for(float a:{1.333333f,1.777778f,2.2f,2.4f}){
  float sx=fminf(1,(16.f/9)/a),sy=fminf(1,a/(16.f/9));
  for(float x:{210.f,300.f,410.f})for(float y:{230.f,270.f,315.f}){
   float mx=1.12f*sx,my=1.12f*sy,tx=640+(18-640)*sx-18*mx,ty=360+(48-360)*sy-48*my;
   assert(count_hit520(3,((mx*x+tx)-tx)/mx,((my*y+ty)-ty)/my));
  }
 }
 puts("PASS: appraisal and finish stages, stale request rejection, disabled rows, native collect, compaction, full box, cancel, sell isolation, four aspects");
}
"""
source=source.replace('#include <cstring>','#include <cstring>\n#include <initializer_list>')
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
p.check_returncode()
p=subprocess.run([str(out/'test.exe')],capture_output=True);print((p.stdout+p.stderr).decode(errors='replace'));(out/'result.log').write_bytes(p.stdout+p.stderr);p.check_returncode()
