from pathlib import Path
import os,subprocess
root=Path(__file__).resolve().parents[1];out=root.parent/'build/footer-tests';out.mkdir(parents=True,exist_ok=True)
touch=(root/'runtime/touch.cpp').read_text('utf8')
a=touch.index('struct PalicoFooter528');b=touch.index('struct Footer444',a)
record=touch[a:b]
a=touch.index('        if(f->ctl==32)');b=touch.index('        if(f->ctl==30',a)
release=touch[a:b]
source=r"""
#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <mutex>
#include <vector>
#include <string>
#include <initializer_list>
static uint64_t clock_ns=1000000000;
static unsigned epoch=1;
static bool active=true;
static float g_render_aspect=2.2f;
constexpr uint64_t MS=1000000;
bool palico_active527(){return active;}
unsigned palico_epoch_get527(){return epoch;}
uint64_t menuptr_menu_id(){return epoch;}
uint64_t plat_now_ns(){return clock_ns;}
"""+record+r"""
enum {SDL_EVENT_FINGER_UP,SDL_EVENT_FINGER_MOTION,SDL_EVENT_FINGER_CANCELED,F_NONE};
struct Finger {int kind=5;float x0,y0;bool moved=false;unsigned part,btn;int ctl=32;};
struct Event {int type;};
struct State {float w=3168,h=1440;bool edit=false,typing=false;};
static std::vector<std::string> keys;
bool host_input_press(const char*k,unsigned){keys.push_back(k);return true;}
bool overlay_menu_open(){return false;}
bool release(Finger*f,const Event*e,float x,float y,State&s){
"""+release+r"""
return false;}
int main(){
 for(float a:{4.f/3,16.f/9,2.2f,2.4f}){
  g_render_aspect=a;float w=1440*a,h=1440;
  float sx=fminf(1,(16.f/9)/a),sy=fminf(1,a/(16.f/9));
  for(int row=0;row<7;row++){
   float x=640+(1040-640)*sx,y=360+(510+row*28-360)*sy;
   touch_palico_footer528(x,y,230*sx,24*sy,1<<(row%12));
   float px=(x+100*sx)*w/1280,py=(y+12*sy)*h/720;
   assert(palico_footer_hit528(px,py,w,h)==(1<<(row%12)));
  }
  epoch++;
 }
 g_render_aspect=2.2f;
 touch_palico_footer528(900,600,220,40,(1<<2)|(1<<6));
 State s;float x=1000*s.w/1280,y=620*s.h/720;
 Finger f{5,x,y,false,epoch,(1<<2)|(1<<6)};Event e{SDL_EVENT_FINGER_UP};
 release(&f,&e,x,y,s);assert(keys.size()==2&&keys[0]=="X"&&keys[1]=="L");
 keys.clear();f={5,x,y,false,epoch,(1<<2)|(1<<6)};epoch++;
 release(&f,&e,x,y,s);assert(keys.empty());
 touch_palico_footer528(900,600,220,40,1<<10);f={5,x,y,false,epoch,1<<10};
 release(&f,&e,x,y,s);assert(keys.size()==1&&keys[0]=="PLUS");keys.clear();
 f={5,x,y,false,epoch,1<<10};release(&f,&e,x+100,y,s);assert(keys.empty());
 epoch++;touch_palico_footer528(900,600,220,40,(1<<12)|(1<<14));
 assert(palico_footer_hit528(910*s.w/1280,610*s.h/720,s.w,s.h)==(1<<12));
 assert(palico_footer_hit528(930*s.w/1280,610*s.h/720,s.w,s.h)==(1<<14));
 clock_ns+=151*MS;assert(palico_footer_hit528(x,y,s.w,s.h)==-1);
 active=false;
 for(float a:{4.f/3,16.f/9,2.2f,2.4f}){
  g_render_aspect=a;float w=1440*a,h=1440;
  for(int button:{3,11}){
   ++epoch;touch_menu_footer533(950,610,270,45,1<<button);
   assert(menu_footer_hit533(1100*w/1280,630*h/720,w,h)==(1<<button));
   assert(menu_footer_hit533(800*w/1280,630*h/720,w,h)==-1);
   clock_ns+=151*MS;assert(menu_footer_hit533(1100*w/1280,630*h/720,w,h)==-1);
  }
 }
 puts("PASS: generic Y/Help footers at four aspect ratios; stale menu identity rejected");
 puts("PASS: 28 changing footer positions at four aspect ratios, full labels, PLUS and chords, stale rows, stage changes, drag cancellation");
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
p=subprocess.run([str(compiler),'/nologo','/std:c++17','/EHsc',str(out/'test.cpp'),'/Fe'+str(out/'test.exe'),'/Fo'+str(out/'test.obj')],env=env,capture_output=True)
(out/'compile.log').write_bytes(p.stdout+p.stderr)
if p.returncode:print((p.stdout+p.stderr).decode(errors='replace'))
p.check_returncode();p=subprocess.run([str(out/'test.exe')],capture_output=True)
(out/'result.log').write_bytes(p.stdout+p.stderr);print((p.stdout+p.stderr).decode(errors='replace'));p.check_returncode()
