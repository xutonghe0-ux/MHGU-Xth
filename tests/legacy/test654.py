from pathlib import Path
import sys,struct,zlib,subprocess,os,json,hashlib,re
r=Path(__file__).resolve().parents[1];out=r/'build/fix654';out.mkdir(parents=True,exist_ok=True)
sys.path[:0]=[str(r/'src/tools'),str(r.parent/'bow_xth_work/deps')]
from nso import Nso
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM
from unicorn.arm_const import *
n=Nso(r.parent/'exefs/main');u=Uc(UC_ARCH_ARM,UC_MODE_ARM);u.mem_map(0x200000,n.size);u.mem_write(0x200000,bytes(n.image));u.mem_map(0x8000000,0x4000)
cases=0
for st in [0,1,2,16,0x80,0x8001]:
 for no in range(0,256):
  for code in [0,9,0x4d,0x4e,0x4f,0x9c]:
   u.mem_write(0x8002506,struct.pack('<H',st));u.mem_write(0x800250a,struct.pack('<H',no));u.reg_write(UC_ARM_REG_R0,0x8000000);u.reg_write(UC_ARM_REG_R1,code);u.reg_write(UC_ARM_REG_LR,0x8003000)
   u.emu_start(0x4fae10,0x8003000,count=30)
   expected=code==0x4e and st==0x80 and (no>17 or bool((0x1fe7c>>no)&1))
   assert bool(u.reg_read(UC_ARM_REG_R0))==expected;(cases:=cases+1)
audio=(r/'src/runtime/hle/se_sound.c').read_text('utf8')
assert not (r/'src/runtime/hle/se_switch.h').exists() and not (r/'src/runtime/hle/se_mix_success.h').exists()
# Extract local members only into the build's test directory, never source or release.
f=(r.parent/'romfs/nativeNX/loc/arc/resident.arc').open('rb');head=f.read(12);count=struct.unpack_from('<H',head,6)[0];members={}
for i in range(count):
 f.seek(12+i*80);e=f.read(80);name=e[:64].split(b'\0')[0].decode()
 for wanted in ['sys_cursor','sys_mix_success']:
  if name=='sound\\se\\system\\wav\\'+wanted:
   ty,cs,size,off=struct.unpack_from('<4I',e,64);f.seek(off);raw=zlib.decompress(f.read(cs));(out/(wanted+'.asrc')).write_bytes(raw);members[wanted]=raw
f.close();assert len(members)==2
# Compile the exact production decoder and mixer with a single-thread test mutex shim.
source='''#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cassert>
#include <cmath>
#include <initializer_list>
#define SE_VOICES 4
using pthread_mutex_t=int;
#define PTHREAD_MUTEX_INITIALIZER 0
int pthread_mutex_lock(int*){return 0;}int pthread_mutex_unlock(int*){return 0;}
'''+audio[audio.index('static pthread_mutex_t'):audio.index('typedef struct { int16_t *pcm;')]+audio[audio.index('typedef struct { int16_t *pcm;'):audio.index('static void prepare_local')]+audio[audio.index('static inline float clamp1'):]+'''
int main(int argc,char**argv){
 for(int k=1;k<argc;k++){
  FILE*f=fopen(argv[k],"rb");assert(f);fseek(f,0,SEEK_END);size_t n=ftell(f);rewind(f);auto*d=(uint8_t*)malloc(n);assert(fread(d,1,n,f)==n);fclose(f);
  LocalSound s=decode_local(d,n);assert(s.pcm&&s.rate==48000);assert(s.length==(k==1?13290:53251));
  if(k==2){const int16_t first[]={32,115,205,263,263,181,97,16};assert(!memcmp(s.pcm,first,sizeof first));}
  for(size_t bad=0;bad<128;bad++)assert(!decode_local(d,bad).pcm);
  auto old=d[4];d[4]=2;assert(!decode_local(d,n).pcm);d[4]=old;
  trigger(s.pcm,s.length,s.rate,.85f);float output[600]={0};se_switch_mix(output,100,48000,6);bool heard=false;for(int i=0;i<100;i++){heard|=output[i*6]!=0;assert(output[i*6]==output[i*6+1]);for(int ch=2;ch<6;ch++)assert(output[i*6+ch]==0);}assert(heard);
  for(auto &v:g_v)v.active=0;trigger(s.pcm,s.length,s.rate,.85f);memset(output,0,sizeof output);se_switch_mix(output,100,24000,6);assert(g_v[0].pos==200);for(auto &v:g_v)v.active=0;free(s.pcm);free(d);
 }
 puts("PASS exact production local DSP decoder, format bounds, mixer, stereo routing, resampling");
}
'''
h=(r/'src/runtime/hle/hudbar.c').read_text('utf8')
gate=h[h.index('    int pending654='):h.index('    // Resolve the requested HUD slot')]
source=source.replace('int main(int argc,char**argv){',r"""
#define __ATOMIC_ACQUIRE 0
#define __ATOMIC_ACQ_REL 0
#define __atomic_load_n(p,o) (*(p))
int exchange654(int*p,int v){int old=*p;*p=v;return old;}
#define __atomic_exchange_n(p,v,o) exchange654(p,v)
struct Cpu{};Cpu cpu;Cpu*c=&cpu;unsigned pl=0x8000000;
constexpr unsigned FN_PL_IS_LOCAL=0x47bcd0;constexpr int BTN_R=6,BTN_Y=3;
int g_mu=0,g_req_slot,g_snap_n=1,g_use_busy,g_bar_may,g_use_y_end_frame;
bool native_busy,drawn,run_ok,local654,native_pin654;uint64_t input_buttons;
struct TestSlot{uint16_t id;int count;};TestSlot g_snap[1];
int weapon_drawn(){return drawn;}bool weapon_auto_run_allowed(){return run_ok;}
unsigned hcall(Cpu*,unsigned fn,unsigned,unsigned code,unsigned){if(fn==FN_PL_IS_LOCAL)return local654;assert(fn==0x4fae10&&code==0x4e);return native_pin654;}
int released654;int input_y_release_frame(){return released654;}
int gate654(){
"""+gate+r"""
return req;
}
void test_gate654(){
 for(unsigned mask=0;mask<1024;mask++)for(int item:{0,20,156})for(int count:{0,1}){
  g_req_slot=0;g_snap[0]={(uint16_t)item,count};
  g_use_busy=!!(mask&1);g_bar_may=!!(mask&2);native_busy=!!(mask&4);drawn=!!(mask&8);run_ok=!!(mask&16);local654=!!(mask&32);native_pin654=!!(mask&64);
  input_buttons=((mask&128)?1ull<<BTN_R:0)|((mask&256)?1ull<<BTN_Y:0);g_use_y_end_frame=10;released654=(mask&512)?11:9;
  bool ordinary=g_bar_may&&!native_busy&&(drawn||run_ok);
  bool special=item==156&&count&&local654&&native_pin654;
  bool expected=!g_use_busy&&(ordinary||special)&&!input_buttons&&released654>10;
  int req=gate654();assert((req==0)==expected);assert(g_req_slot==(expected?-1:0));
 }
 puts("PASS 6144 production tap gate cases including restraint exception, other items, zero count, local ownership, R/Y/release and busy guards");
}
int main(int argc,char**argv){test_gate654();
""")
source=source.replace('static pthread_once_t prepare_once = PTHREAD_ONCE_INIT;','').replace('int16_t *pcm=malloc(', 'int16_t *pcm=(int16_t*)malloc(').replace('return (LocalSound){pcm,samples,rate};','return LocalSound{pcm,samples,rate};')
(out/'audio.cpp').write_text(source,'utf8')
vc=r'C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat';p=subprocess.run(f'call "{vc}" >nul && set',shell=True,capture_output=True,text=True,check=True);env=os.environ.copy()
for line in p.stdout.splitlines():
 k,sep,v=line.partition('=')
 if sep:env[k]=v
cc=Path(next(v for k,v in env.items() if k.lower()=='vctoolsinstalldir'))/'bin/Hostx64/x64/cl.exe'
p=subprocess.run([str(cc),'/nologo','/std:c++17','/EHsc',str(out/'audio.cpp'),'/Fe'+str(out/'audio.exe'),'/Fo'+str(out/'audio.obj')],env=env,capture_output=True);(out/'compile.log').write_bytes(p.stdout+p.stderr);assert not p.returncode,(p.stdout+p.stderr).decode(errors='replace')
p=subprocess.run([str(out/'audio.exe'),str(out/'sys_cursor.asrc'),str(out/'sys_mix_success.asrc')],capture_output=True);(out/'audio.log').write_bytes(p.stdout+p.stderr);assert not p.returncode,p.stdout+p.stderr
h=(r/'src/runtime/hle/hudbar.c').read_text('utf8');assert 'pending_id654==156' in h and 'hcall(c,0x4fae10u,pl,0x4e,0)' in h and '|| pin_tap654)' in h
assert 'if (!host_input_press("Y", use_frames))' in h
assert 'se_sound_prepare();' in (r/'src/runtime/services/fs.c').read_text('utf8')
result=dict(native_arm_pin_cases=cases,exact_c_decoder=True,production_tap_gate_cases=6144,local_members={k:dict(bytes=len(v),sha256=hashlib.sha256(v).hexdigest()) for k,v in members.items()},old_embedded_audio_headers_removed=True,device_tested=False)
(out/'results.json').write_text(json.dumps(result,indent=2),'utf8');print(json.dumps(result,indent=2))
