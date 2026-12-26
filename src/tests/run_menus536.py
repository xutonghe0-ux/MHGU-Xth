from pathlib import Path
import os,subprocess
root=Path(__file__).resolve().parents[1];out=root.parent/'build/menus536-tests';out.mkdir(parents=True,exist_ok=True)
touch=(root/'runtime/touch.cpp').read_text('utf8');learn=(root/'runtime/menulearn.c').read_text('utf8');fs=(root/'runtime/services/fs.c').read_text('utf8')
save=fs[fs.index('static int g_writing;'):fs.index('typedef struct { DIR *d;')]
saving=touch[touch.index('static bool saving533(){'):touch.index('static bool hidden465()')]
scan=learn[learn.index('static void panel_frame536(void)'):learn.index('static void bounds494_publish(void)')]
source=r"""
#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <mutex>
#include <initializer_list>
static uint64_t platform=12340000000000ull,sdl=1000000000ull;
uint64_t plat_now_ns(){return platform;}uint64_t SDL_GetTicksNS(){return sdl;}
#define __ATOMIC_ACQUIRE 0
#define __ATOMIC_RELEASE 0
#define __ATOMIC_ACQ_REL 0
#define __atomic_load_n(p,m) (*(p))
#define __atomic_store_n(p,v,m) (*(p)=(v))
#define __atomic_add_fetch(p,v,m) (*(p)+=(v))
constexpr uint64_t MS=1000000ull;
static float g_render_aspect=2.2f;
"""+save+saving+r"""
struct Piece{float x,y,z,w,h;};
static Piece g_cur[32];static float *g_final[32];static int g_ncur;static bool quest;
int presence_in_quest(){return quest;}
"""+scan+r"""
int main(){
 assert(!saving533());writing(1);writing(-1);
 // Both file events finished before the next UI poll; old fs_writing polling misses this.
 assert(!fs_writing());assert(saving533());
 platform+=1999*MS;assert(saving533());platform+=MS;assert(!saving533());
 writing(1);platform+=3000*MS;assert(saving533());writing(-1);assert(saving533());
 for(float aspect:{4.f/3,16.f/9,2.2f,2.4f}){
  g_render_aspect=aspect;sdl+=500*MS;g_ncur=4;
  g_cur[0]={968,54,97,2,2};g_cur[1]={1258,54,97,2,2};
  g_cur[2]={968,176,97,2,2};g_cur[3]={1258,176,97,2,2};
  for(int i=0;i<4;i++)g_final[i]=nullptr;
  panel_frame536();assert(panel_active536());
  float w=aspect*1440,h=1440;
  assert(panel_outside536(w*.15f,h*.5f,w,h));
  auto p=panel_snapshot536();
  assert(!panel_outside536((p.x0+p.x1)*.5f*w/1280,(p.y0+p.y1)*.5f*h/720,w,h));
  auto epoch=p.epoch;sdl+=16*MS;panel_frame536();assert(panel_snapshot536().epoch==epoch);
  sdl+=251*MS;assert(!panel_active536());assert(!panel_outside536(0,0,w,h));
 }
 // Final transformed corners are used rather than deriving from cursor/learned rows.
 float f[4][16]{};for(int i=0;i<4;i++){f[i][12]=700+(i%2)*300;f[i][13]=50+(i/2)*130;g_final[i]=f[i];}
 sdl+=500*MS;panel_frame536();auto p=panel_snapshot536();assert(p.x0==700&&p.x1==1000&&p.y1==180);
 quest=true;sdl+=300*MS;panel_frame536();assert(!panel_active536());
 puts("PASS: short save-write events, independent clock epochs, save end grace, four display shapes, exact rendered panel, stable identity, expired panel, hunt exclusion");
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

v=(root/'runtime/nvn/vulkan/exec.c').read_text('utf8')
assert 'count>6 && count<=4092 && count%6==0' in v
assert 'ui_palico_footer528=vp512[12]>=950' in v
assert 'int footer=menu_footer_hit533' in touch
assert 'panel_outside536(x,y,s.w,s.h)' in touch
print('PASS: batched footer glyphs, cursor-independent observation and actual panel gesture path enabled')
