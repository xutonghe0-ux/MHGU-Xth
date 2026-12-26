from pathlib import Path
import os,subprocess
root=Path(__file__).resolve().parents[1];out=root.parent/'build/outside-tests';out.mkdir(parents=True,exist_ok=True)
touch=(root/'runtime/touch.cpp').read_text('utf8')
code=touch[touch.index('static OutsideGuard529 outsideGuard529;'):touch.index('static std::mutex primary525_lock;')]
source=r"""
#include <cassert>
#include <cstdint>
#include <cstdio>
#include "outside_guard529.h"
static uint64_t sdl_now=100000000000ull, platform_now=123456789000000ull;
static uint64_t menu_id=42;
static int mode,choice=-1,pressed,prompt_epoch=1,choice_epoch=1;
static bool opened=true,prompt,guide,hub;
uint64_t SDL_GetTicksNS(){return sdl_now;}
uint64_t plat_now_ns(){return platform_now;}
struct PanelStub{uint64_t epoch=1;};
constexpr int BTN_Y=3;int sheet539(){return -1;}
int help541=0;int detail_live541(){return help541;}
int page540=0;bool connection538(){return page540==1;}
bool hunter540(){return page540==2;}
bool panel_active536(){return false;}
PanelStub panel_snapshot536(){return {};}
bool menuptr_open(){return opened;}
int quest428_mode(){return mode;}
uint64_t menuptr_menu_id(){return menu_id;}
bool prompt_active529(){return prompt;}
int visible_choice522(){return choice;}
bool guide_info512(){return guide;}
bool hubak_touch510(int*,int*,int*){return hub;}
unsigned prompt_epoch529(){return prompt_epoch;}
unsigned choice_epoch522(){return choice_epoch;}
struct Finger{uint64_t t0,outside_epoch529;};
bool host_input_press(const char *key,unsigned frames){assert(key[0]=='B'&&frames==2);++pressed;return true;}
"""+code+r"""
int main(){
 for(uint64_t offset:{0ull,10000000000000ull,123456789000000ull}){
  outsideGuard529={};sdl_now=100000000000ull;platform_now=sdl_now+offset;
  opened=true;menu_id=42;mode=0;prompt=false;choice=-1;
  outside_update529();uint64_t start=sdl_now;
  assert(outsideGuard529.since==start);
  Finger early{start+299999999,outsideGuard529.epoch};
  sdl_now=early.t0;platform_now=sdl_now+offset;assert(!outside_press529(early,"B",2));
  sdl_now=start+900000000;platform_now=sdl_now+offset;assert(!outside_press529(early,"B",2));
  Finger ready{start+300000000,outsideGuard529.epoch};assert(outside_press529(ready,"B",2));
  for(int i=0;i<20;i++){sdl_now+=33000000;platform_now=sdl_now+offset;outside_update529();}
  assert(outsideGuard529.since==start);ready={sdl_now,outsideGuard529.epoch};assert(outside_press529(ready,"B",2));
  menu_id=43;sdl_now+=1000000;outside_update529();assert(!outside_press529(ready,"B",2));
  Finger next{ sdl_now,outsideGuard529.epoch};sdl_now+=500000000;assert(!outside_press529(next,"B",2));
  next={sdl_now,outsideGuard529.epoch};assert(outside_press529(next,"B",2));
  prompt=true;sdl_now+=1000000;outside_update529();next={sdl_now,outsideGuard529.epoch};
  sdl_now+=600000000;assert(!outside_press529(next,"B",2));
  next={sdl_now,outsideGuard529.epoch};assert(outside_press529(next,"B",2));
  opened=prompt=false;menu_id=0;outside_update529();assert(!outside_press529(next,"B",2));
 }
 for(page540=1;page540<=3;page540++){
  help541=page540==3?3:0;
  outside_update529();auto start=sdl_now;Finger early{start+299999999,outsideGuard529.epoch};
  menu_id++;mode++;sdl_now+=400000000;outside_update529();
  assert(!outside_press529(early,"B",2));
  assert(outside_press529({sdl_now,outsideGuard529.epoch},"B",2));
 }
 puts("PASS: actual outside-B wrapper with three independent clock epochs, 300ms edge, early-down/late-release, stable frames, new submenu/dialog and closed screen");
}
"""
source=source.replace('#include <cstdio>','#include <cstdio>\n#include <initializer_list>')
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

assert 'plat_now_ns()' not in code
assert 'SDL_GetTicksNS()' in code
assert 'f->t0 = now' in touch and 'uint64_t now = SDL_GetTicksNS();' in touch
assert 'f->kind=F_MENU;return true;' in touch
print('PASS: guard opening/down/release use SDL time; early outside touch remains swallowed')
