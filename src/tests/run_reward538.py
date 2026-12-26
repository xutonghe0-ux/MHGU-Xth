from pathlib import Path
import subprocess,os
root=Path(__file__).resolve().parents[1]
out=root.parent/'build/reward-tests';out.mkdir(exist_ok=True)
r=(root/'runtime/hle/rewardbox.c').read_text()
source=r"""
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <atomic>
using namespace std;
struct Cpu{uint32_t r[16];};
static uint64_t now=1000000000;
static uint64_t plat_now_ns(){return now;}
static unsigned char mem[65536];
#define LD8(a) mem[a]
#define LD16(a) (*(uint16_t*)&mem[a])
#define LD32(a) (*(uint32_t*)&mem[a])
#define ST8(a,v) LD8(a)=v
#define ST32(a,v) LD32(a)=v
static uint32_t festa_pad(){return 0;}
static bool config_live_quest_hold_send(){return false;}
static void guest_call(Cpu*,uint32_t){}
static int attempts;
static bool full;
static void fnhook_call_original(Cpu*c,uint32_t){
 if(LD32(0x6bfc)!=0x2000)return;
 int o=c->r[0];
 if(LD32(o+0x44)==2){assert(LD8(o+0xad)==1);LD32(o+0x44)=4;return;}
 assert(LD32(o+0x44)==4);
 attempts++;
 if(!full)LD32(4096+4*(LD8(o+0xd8)+8*LD8(o+0xd9)))=0;
}
"""+r[r.index('#define PAD_ON'):r.index('static uint32_t festa_pad')]+r[r.index('static uint32_t call('):r.index('static void trade_update')].replace('_Atomic uint64_t','atomic<uint64_t>').replace('_Atomic unsigned','atomic<unsigned>').replace('_Atomic bool','atomic<bool>')+r"""
int main(){
 Cpu c={};int o=c.r[0]=512;
 LD32(o+0x44)=2;LD8(o+0xad)=2;LD32(o+0x5c)=4096;LD32(o+0x60)=48;
 LD8(o+0xda)=8;LD8(o+0xdb)=6;
 auto tick=[&](){now+=80000000;quest_update(&c);};
 tick();assert(reward_empty539());reward_start538(reward_page538());tick();assert(!attempts);
 LD32(4096)=1;tick();assert(!reward_empty539());assert(reward_page538());reward_start538(reward_page538());
 LD32(4096)=1;LD32(4096+47*4)=2;
 for(int i=0;i<8;i++)tick();
 assert(attempts==2 && !LD32(4096) && !LD32(4096+47*4));
 full=true;LD32(4096)=3;reward_start538(reward_page538());tick();tick();
 assert(attempts==3 && LD32(4096)==3);
 full=false;reward_start538(reward_page538());LD32(0x6bfc)=0x4000;tick();LD32(0x6bfc)=0;tick();
 assert(attempts==3);LD32(o+0x44)=5;tick();assert(!reward_page538());
 puts("PASS: send row, sparse rewards, full box, manual cancel, sell excluded");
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


