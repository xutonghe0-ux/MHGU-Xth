from pathlib import Path
import subprocess,os
root=Path(__file__).resolve().parents[1]
out=root.parent/'build/skip-tests';out.mkdir(exist_ok=True)
t=(root/'runtime/touch.cpp').read_text('utf8')
source=r'''
#include <atomic>
#include <cassert>
#include <cstdint>
#include <cstdio>
#include "village_touch512.h"
#include "hub_detail571.h"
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
bool quest=true,camera=false;bool presence_in_quest(){return quest;}
bool event_camera542(){return camera;}
#include <mutex>
std::mutex menuFooter533Mutex;
std::atomic<uint64_t> skip507;
const int BTN_B=1;
struct Footer{uint64_t seen;int button;float y;}menuFooter533[1];
'''+t[t.index('static bool results538()'):t.index('// Remember which shortcut')]+t[t.index('static bool meal_skip542'):t.index('static int ingredient_hit542')]+t[t.index('static bool hunter_out540'):t.index('static bool hidden465()')]+r'''
int main(){
 assert(!hunter_out540(500,120,880,400));
 assert(!hunter_out540(728,355,880,400));
 assert(hunter_out540(225,360,880,400));
 assert(hunter_out540(421,275,880,400));
 assert(hunter_out540(850,110,880,400));
 assert(finish_hit539(600,366,3168,1440));
 assert(!finish_hit539(600,300,3168,1440));
 assert(!connection_out538(2500,230,3168,1440));
 assert(connection_out538(1400,400,3168,1440));
 assert(!advance539());now+=300*MS;assert(advance539());
 now+=90000*MS;assert(advance539());prompt=true;assert(!advance539());
 prompt=false;assert(!advance539());
 quest=false;g_town_ns=now;skip507=now;
 assert(!meal_skip542());camera=true;assert(meal_skip542());now+=200*MS;assert(!meal_skip542());
 menuFooter533[0]={now,2,662};assert(meal_skip542());prompt=true;assert(!meal_skip542());
 prompt=false;quest=true;assert(!meal_skip542());
 puts("PASS: event camera and B skip gate");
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


