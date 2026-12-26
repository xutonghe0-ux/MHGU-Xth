from pathlib import Path
import os,subprocess,re,json,sys,struct
root=Path(__file__).resolve().parents[1];out=root.parent/'build/palico-tests';out.mkdir(parents=True,exist_ok=True)
menu=(root/'runtime/hle/menuptr.c').read_text('utf8');touch=(root/'runtime/touch.cpp').read_text('utf8')
def function(s,marker):
 a=s.index(marker);b=s.index('{',a);i=b+1;depth=1
 while depth:
  depth+=(s[i]=='{')-(s[i]=='}');i+=1
 return s[a:i]
def host(s):
 return s.replace('atomic_load(', 'load(').replace('atomic_store(', 'store(').replace('atomic_fetch_add(', 'fetch_add(')
palette=host(function(menu,'static void pigment_update(')).replace('atomic_exchange(', 'exchange(')
code='\n'.join(host(function(menu,x)) for x in ['static void palico_board527(', 'uint32_t palico_hit527(', 'bool palico_commit527('])
release=touch[touch.index('        if(f->ctl==30 || f->ctl==31){'):touch.index('        if(f->ctl==29){')]
source=r"""
#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <initializer_list>
#include "palico_touch527.h"
#include "village_touch512.h"
template<class T> T load(T*p){return *p;}
template<class T,class V> T exchange(T*p,V v){T old=*p;*p=(T)v;return old;}
template<class T,class V> void store(T*p,V v){*p=(T)v;}
template<class T,class V> void fetch_add(T*p,V v){*p+=(T)v;}
struct Cpu {uint32_t r[16];};
static unsigned char memory[8192];
#define LD32(a) (*(uint32_t*)(memory+(a)))
#define LD16(a) (*(uint16_t*)(memory+(a)))
#define LD8(a) memory[(a)]
#define ST32(a,v) (LD32(a)=(v))
#define ST16(a,v) (LD16(a)=(v))
#define ST8(a,v) (LD8(a)=(v))
#define FN_PALETTE_UPDATE 0x768790u
#define CALL_PALETTE_PRIMARY 0x91eabcu
#define CALL_PALETTE_SECONDARY 0x91ec80u
#define LOG(...) ((void)0)
static uint64_t appearance_palette_ns,armor450_ns,pigment_palette_ns,palico_palette_seen527;
static int pigment_target=-1;
bool menu_recent(uint64_t*p,uint64_t n){return *p && n-*p<100000000;}
struct MenuGeom {float x=0,y=0,w=0,h=0,dy=0;};
struct Cursor {uint32_t lr=0;uint64_t seen_ns=0;int cells=0,cols=1,pages=1;bool known=false;};
static uint64_t clock_ns=1000000000,palico_seen527,palico_view_since527;
static unsigned palico_epoch527;
static bool active=true,color=false,dialog=false;
static uint32_t point494_lr;
static uint64_t point494_seen;
static std::mutex g_cur_lock;
void pthread_mutex_lock(std::mutex*m){m->lock();}
void pthread_mutex_unlock(std::mutex*m){m->unlock();}
#define MAX_CURSORS 8
static Cursor g_cursors[MAX_CURSORS];
static int native_calls,turns,picks,last_dir,last_cell;
static const char* key;
uint64_t plat_now_ns(){return clock_ns;}
bool palico_active527(){return active;}
bool palico_color527(){return color;}
bool menuptr_choice513(){return dialog;}
unsigned palico_epoch_get527(){return palico_epoch527;}
void fnhook_call_original(Cpu*,uint32_t fn){assert(fn==0x946050 || fn==0x768790);native_calls++;}
int menuptr_variants(uint32_t lr,MenuGeom*g,int){*g={28,100,344,34,36};return 1;}
void menuptr_row_rect(MenuGeom*g,int i,int,float*x0,float*y0,float*x1,float*y1){*x0=g->x;*x1=g->x+g->w;*y0=g->y+i*g->dy;*y1=*y0+g->h;}
bool host_input_press(const char*k,unsigned){key=k;return true;}
void menuptr_page_turn(int dir){turns++;last_dir=dir;}
void menuptr_touch_select_at(int cell,bool,float,float){picks++;last_cell=cell;}
"""+code+palette+r"""
enum {SDL_EVENT_FINGER_UP,SDL_EVENT_FINGER_MOTION,SDL_EVENT_FINGER_CANCELED};
struct Event {int type;struct {float x,y;}tfinger;};
struct Finger {int kind=1,ctl=30;uint64_t btn=0;int part=0,simple_mode=-1;double step_at=0;float x0=0,y0=0;bool moved=false;};
struct State {bool edit=false,typing=false;float h=720;};
constexpr int F_NONE=0;
bool overlay_menu_open(){return false;}
bool host_input_menu_point(float x,float y,float*a,float*b){*a=x;*b=y;return true;}
int swipe434(float dx,float dy,float height){return fabsf(dx)>=height*.038f && fabsf(dx)>1.25f*fabsf(dy)?(dx>0?1:-1):0;}
int menuptr_pigment_cell(float,float){return -1;}
void menuptr_pigment_tap(float,float){}
bool release(Finger*f,const Event*e,float x,float y){State s;
"""+release+r"""
return false;}
void cursor(int slot,uint32_t lr,int cells,int cols,int pages){g_cursors[slot]={lr,clock_ns,cells,cols,pages,true};}
void clear(){memset(g_cursors,0,sizeof g_cursors);color=dialog=false;turns=picks=0;key=nullptr;}
int main(){
 Cpu cpu{};cpu.r[0]=128;LD32(128+0x3c)=4;LD32(128+0x48)=11;LD32(128+0x4c)=1;
 palico_board527(&cpu);assert(native_calls==1 && palico_epoch527==1 && palico_seen527==clock_ns);
 palico_board527(&cpu);assert(palico_epoch527==1);
 clear();int cell,arrow;cursor(0,0x94f750,8,1,3);
 assert(palico_hit527(100,110,&cell,&arrow)==0x94f750 && cell==0);
 assert(palico_hit527(100,387,&cell,&arrow)==0x94f750 && cell==7);
 assert(palico_hit527(100,410,&cell,&arrow)==0);
 assert(palico_hit527(350,70,&cell,&arrow)==0x94f750 && arrow==1 && cell==-1);
 assert(palico_commit527(0x94f750,1,-1,1,350,70)&&turns==1&&last_dir==1);
 assert(palico_commit527(0x94f750,1,7,0,100,387)&&picks==1&&last_cell==7);
 assert(!palico_commit527(0x94f750,0,7,0,100,387));
 clear();cursor(0,0x94c11c,100,10,10);cursor(1,0x94c154,2,1,1);
 for(int row=0;row<10;row++)for(int col=0;col<10;col++){
  float x=898+col*36,y=118+row*36;
  assert(palico_hit527(x,y,&cell,&arrow)==0x94c11c && cell==row*10+col);
 }
 assert(palico_hit527(1200,480,&cell,&arrow)==0x94c11c && cell==-1);
 assert(palico_hit527(600,240,&cell,&arrow)==0x94c154&&arrow==-1);
 assert(palico_commit527(0x94c154,1,-1,-1,600,240)&&!strcmp(key,"L"));
 for(uint32_t lr:{0x956784u,0x9571d4u}){
  clear();cursor(0,lr,1,1,5);
  assert(palico_hit527(650,150,&cell,&arrow)==lr);
  assert(palico_commit527(lr,1,-1,1,650,150)&&!strcmp(key,"R"));
  assert(palico_commit527(lr,1,-1,-1,650,150)&&!strcmp(key,"L"));
 }
 clear();cursor(0,0x94c11c,100,10,10);cursor(1,0x94c154,3,1,1);
 Finger detail;detail.btn=0x94c154;detail.part=1;detail.x0=600;detail.y0=150;
 Event de{SDL_EVENT_FINGER_MOTION,{700,150}};key=nullptr;
 release(&detail,&de,700,150);assert(key==nullptr);
 de.type=SDL_EVENT_FINGER_UP;release(&detail,&de,700,150);assert(key&&!strcmp(key,"R"));
 for(int page=0;page<10;page++){assert(palico_commit527(0x94c11c,1,-1,1,1230,75));}
 assert(turns==10); // final page still receives one native wrap/limit request
 cursor(0,0x94c11c,3,10,10);assert(palico_hit527(1006,118,&cell,&arrow)==0x94c11c&&cell==-1);
 color=true;assert(!palico_hit527(900,118,&cell,&arrow));color=false;dialog=true;
 assert(!palico_commit527(0x94c11c,1,0,0,900,118));dialog=false;
 LD32(128+0x4c)=2;clock_ns+=10000000;palico_board527(&cpu);
 assert(palico_epoch527==2 && !palico_hit527(900,118,&cell,&arrow));
 clear();cursor(0,0x94c11c,100,10,10);
 Finger f;f.btn=0x94c11c;f.part=2;f.x0=950;f.y0=200;Event e{SDL_EVENT_FINGER_MOTION,{1100,201}};
 release(&f,&e,1100,201);assert(!turns);
 release(&f,&e,1250,201);assert(!turns);
 e.type=SDL_EVENT_FINGER_UP;release(&f,&e,1250,201);assert(turns==1&&f.kind==F_NONE&&!picks);
 f={};f.btn=0x94c11c;f.part=2;f.simple_mode=0;f.x0=898;f.y0=118;e={SDL_EVENT_FINGER_UP,{898,118}};
 release(&f,&e,898,118);assert(picks==1);
 f={};f.btn=0x94c11c;f.part=1;f.simple_mode=0;f.x0=898;f.y0=118;
 release(&f,&e,898,118);assert(picks==1);
 uint32_t back=0x10,on=0x40;palico_keys527(7,&back,&on);assert(back==0x80000&&on==0x20000);
 for(int aspect=0;aspect<4;aspect++)for(int scale:{25,50,75,100,150}){
  float a=aspect==0?4.f/3:aspect==1?16.f/9:aspect==2?2.2f:2.4f;
  float sx=fminf(1,(16.f/9)/a),sy=fminf(1,a/(16.f/9));
  for(int row=0;row<10;row++)for(int col=0;col<10;col++){
   float x=898+col*36,y=118+row*36;
   float rw=1440*a*scale/100.f,rh=1440*scale/100.f;
   float px=(x*sx+640*(1-sx))*rw/1280,py=(y*sy+360*(1-sy))*rh/720;
   float gx=(px/(rw/1280)-640*(1-sx))/sx,gy=(py/(rh/720)-360*(1-sy))/sy;
   assert(palico_cell527(2,100,10,gx,gy)==row*10+col);
  }
 }
 for(unsigned caller:{0x94cd50u,0x94def8u,0x94e13cu,0x950914u,0x950a9cu}){
  Cpu pc{};pc.r[0]=2048;pc.r[14]=caller;ST32(2048+0xc4,9);ST8(2048+0x8e,3);ST16(2048+0x94,12);
  pigment_update(&pc);pigment_target=4;pc.r[1]=0;pigment_update(&pc);
  assert((pc.r[1]&0x2000)!=0 && LD8(2048+0x8c)==1 && LD8(2048+0x8d)==1);
 }
 puts("PASS: native board lifetime, 8-row/3-page sets, 100-cell/10-page box, separate detail keys, partial pages, palette/modal guards, stale taps, one swipe one turn, 20 display/scale combinations");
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
# Audit the original game callsites for all equipment and my-set grid variants.
sys.path.insert(0,str(root/'tools'))
from nso import Nso
image=Nso(str(root.parents[1]/'exefs/main')).image
source=(root/'runtime/palico_touch527.h').read_text('utf8')
for start,end in [(0x94a000,0x94d000),(0x94e800,0x953300)]:
 for a in range(start,end,4):
  word=struct.unpack_from('<I',image,a-0x200000)[0]
  if word>>24!=0xeb:continue
  imm=word&0xffffff;imm=imm-0x1000000 if imm&0x800000 else imm
  if a+8+imm*4==0x7530b8:assert f'0x{a+4:x}' in source,hex(a+4)
for lr in ['94cd50','94def8','94e13c','950914','950a9c']:assert '0x'+lr in source
assert 'palico_palette527(caller)' in menu and '(LD32(palette+0xc4)==10 || cat)' in menu
assert 'palico_keys527(LD32(cur+0x18)' in menu and 'palico_keys527(LD32(cur+0x1c)' in menu
print('PASS: all Palico equipment/set grid callsites and five native palette entry points covered')
