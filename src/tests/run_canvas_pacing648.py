# fix655 changes touch persistence and AA/HDR configuration; covered by scripts/test655.py.
# fix654 intentionally changes hudbar.c. Its new pin path is covered by scripts/test654.py.
from pathlib import Path
import subprocess,os,json
r=Path(__file__).resolve().parents[2];s=r/'src';v=s/'runtime/nvn/vulkan';out=r/'build/canvas646';out.mkdir(parents=True,exist_ok=True)
store=(s/'runtime/config_store.c').read_text('utf8');ls=(v/'lsfg.c').read_text('utf8');dev=(v/'device.c').read_text('utf8');ui=(s/'runtime/ui.c').read_text('utf8');java=(s/'android/app/src/main/java/com/mhgu/xth/GameActivity.java').read_text('utf8')
part=store[store.index('static SDL_AtomicInt lsfg_runtime_active, display_refresh;'):store.index('void config_set_live_fps(')]
code=r"""#include <assert.h>
#include <stdint.h>
#include <string.h>
#include <math.h>
#include "fsr_canvas646.h"
typedef int SDL_AtomicInt;
static SDL_AtomicInt live_fps;static int enabled;
static int SDL_GetAtomicInt(SDL_AtomicInt *p){return *p;}
static void SDL_SetAtomicInt(SDL_AtomicInt *p,int n){*p=n;}
static float get_float(SDL_AtomicInt *p){float f;memcpy(&f,p,4);return f;}
static void set_float(SDL_AtomicInt *p,float f){memcpy(p,&f,4);}
static int config_live_lsfg(void){return enabled;}
"""+part+r"""
int main(void){
 set_float(&live_fps,120);config_set_display_hz(120.65f);assert(config_live_fps()==120);
 enabled=1;assert(config_live_fps()==120);config_set_lsfg_runtime(1);assert(config_live_fps()==60);assert(config_requested_fps()==120);
 config_set_display_hz(60.3f);assert(config_live_fps()==30);config_set_display_hz(119.8f);assert(config_live_fps()==60);
 set_float(&live_fps,30);assert(config_live_fps()==30);set_float(&live_fps,60);assert(config_live_fps()==60);
 enabled=0;set_float(&live_fps,120);assert(config_live_fps()==120);enabled=1;config_set_lsfg_runtime(0);assert(config_live_fps()==120);
 unsigned dims[][2]={{3168,1440},{2376,1080},{1280,720},{1920,1080},{960,720},{4096,2160},{426,240},{426,2160}};
 for(int i=0;i<8;i++){
  XthFsrCanvas a=xth_fsr_canvas(dims[i][0],dims[i][1]);assert(a.cw==1280&&a.ch==720);
  assert(a.w>0&&a.w<=1280&&a.h>0&&a.h<=720&&a.x>=0&&a.y>=0);
  assert(a.x*2+a.w==1280&&a.y*2+a.h==720);
  assert(a.ow==a.w*1.5f&&a.oh==a.h*1.5f);
  float aspect=(float)dims[i][0]/dims[i][1];assert(fabsf((float)a.ow/a.oh/aspect-1)<.008f);
 }
 XthFsrCanvas a=xth_fsr_canvas(3168,1440);assert(a.ow==1920&&a.oh==873&&a.y==69);
 return 0;
}
"""
(out/'gate.c').write_text(code,'utf8')
vc=r'C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat'
p=subprocess.run(f'call "{vc}" >nul && set',shell=True,capture_output=True,text=True,check=True);env=os.environ.copy()
for line in p.stdout.splitlines():
 k,sep,val=line.partition('=')
 if sep:env[k]=val
cc=Path(next(x for k,x in env.items() if k.lower()=='vctoolsinstalldir'))/'bin/Hostx64/x64/cl.exe'
p=subprocess.run([str(cc),'/nologo','/std:c11','/utf-8','/I'+str(v),str(out/'gate.c'),'/Fe'+str(out/'gate.exe'),'/Fo'+str(out)+'\\'],env=env,capture_output=True)
(out/'compile.log').write_bytes(p.stdout+p.stderr);assert not p.returncode,(p.stdout+p.stderr).decode(errors='replace')
subprocess.run([str(out/'gate.exe')],check=True)
assert 'config_requested_fps() * (config_live_lsfg() ? 2.0f : 1.0f)' in ui
assert 'nativeScreenRefresh' in java and 'postDelayed(this::reportScreenRefresh,1000)' in java
assert 'if(!g_vk.display_timing && due>now' in dev
assert ls.index('config_set_lsfg_runtime(1);')<ls.index('ls.interval<g_vk.display_cycle_ns*18/10')
assert 'requested=%.1f base_cap=%.1f display=%.1fHz' in ls
assert 'config_set_lsfg_runtime(0);' in ls
fsr=(v/'fsr41.c').read_text('utf8');assert 'fd.render_w=b->width;fd.render_h=b->height;' in fsr and 'f.canvas.ow,f.canvas.oh' in fsr
assert 'vk_default_sampler(true)' in fsr and 'VkPushConstantRange range={VK_SHADER_STAGE_COMPUTE_BIT,0,20}' in fsr
for name in ['runtime/hle/vi.c']:
 assert (s/name).read_bytes()==(r.parent/'xth645_fsr_lsfg_compat/src'/name).read_bytes()
(out/'results.json').write_text(json.dumps(dict(canvas_cases=8,requested_fps_preserved=True,runtime_base_30_at_60hz=True,runtime_base_60_at_120hz=True,disable_restores_requested=True,refresh_request_doubled=True,display_timing_no_cpu_double_wait=True,phone_tested=False),indent=2),'utf8')
print('PASS eight fitted canvas geometries, 30/60 and 60/120 pacing, requested settings preserved, disabled restoration, high-refresh request, GPU scheduling without duplicate CPU waits')
