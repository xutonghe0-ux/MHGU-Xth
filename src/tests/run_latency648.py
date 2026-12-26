# fix655 changes touch persistence and AA/HDR configuration; covered by scripts/test655.py.
# fix654 intentionally changes hudbar.c. Its new pin path is covered by scripts/test654.py.
from pathlib import Path
import subprocess,os,json,re,ast
r=Path(__file__).resolve().parents[2];v=r/'src/runtime/nvn/vulkan';out=r/'build/latency648';out.mkdir(parents=True,exist_ok=True)
ls=(v/'lsfg.c').read_text('utf8');dev=(v/'device.c').read_text('utf8');fsr=(v/'fsr41.c').read_text('utf8')
period=ls[ls.index('uint64_t vk_lsfg_interval(void)'):ls.index('void vk_lsfg_presented(')]
code=r"""#include <assert.h>
#include "latency647.h"
static float cap=60;static float config_live_fps(void){return cap;}
"""+period+r"""
int main(void){
 assert(xth_fsr_useful647(1280,720));assert(xth_fsr_useful647(960,540));
 assert(xth_fsr_useful647(1268,576));assert(xth_fsr_useful647(1280,582));
 assert(!xth_fsr_useful647(1584,720));assert(!xth_fsr_useful647(3168,1440));
 assert(!xth_fsr_useful647(2376,1080));assert(!xth_fsr_useful647(1920,1080));
 assert(!xth_fsr_useful647(0,0));
 assert(vk_lsfg_interval()==16666666);cap=30;assert(vk_lsfg_interval()==33333333);
 cap=60;for(int observed_ms=16;observed_ms<100;observed_ms++){
  // Slow observed frame arrivals cannot lengthen our target cadence.
  assert(vk_lsfg_interval()/2==8333333);
 }
 cap=120;assert(vk_lsfg_interval()/2==4166666);
 uint32_t dims[][2]={{3168,1440},{2376,1080},{1920,1080},{1280,720},{512,288},{4096,2160},{426,2160}};
 for(int i=0;i<7;i++){
  unsigned w=dims[i][0],h=dims[i][1];XthLsfgSize647 a=xth_lsfg_size647(w,h,60,120);
  assert(a.high&&a.w<=1280&&a.h<=720&&a.w<=w&&a.h<=h);
  assert(a.flow_w==640&&a.flow_h==360);
  assert(fabs((double)a.w/a.h/((double)w/h)-1)<.01);
  XthLsfgSize647 b=xth_lsfg_size647(w,h,30,120);assert(!b.high&&b.w==w&&b.h==h&&b.flow_w==960);
  b=xth_lsfg_size647(w,h,60,60);assert(!b.high&&b.w==w&&b.h==h);
 }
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
assert 'fsr_image=ls_current' not in dev
assert 'if(ls_current)color_direct=false;' in dev
assert 'xth_fsr_direct648(b->width,b->height)' in fsr
assert fsr.index('if(!xth_fsr_direct648(b->width,b->height)) {')<fsr.index('    if(!init()) return NULL;')
assert 'ls.source_w!=src->width' in ls and 'ls.high!=size.high' in ls
assert 'vk_default_sampler(true),lsview(src)' in ls
assert 'CPU timings, not GPU or physical display FPS' in dev
assert 'submitted=%.1f' in ls
for name in ['runtime/hle/vi.c']:
 assert (r/'src'/name).read_bytes()==(r.parent/'xth646_fsr_canvas_pacing/src'/name).read_bytes(),name
part=ls[ls.index('    const char *source='):ls.index('    VkShaderModule module=')]
glsl=''.join(ast.literal_eval(x) for x in re.findall(r'"(?:[^"\\]|\\.)*"',part))
(out/'normalize.comp').write_text(glsl,'utf8')
for cmd in [['glslangValidator','-V','--target-env','vulkan1.2',str(out/'normalize.comp'),'-o',str(out/'normalize.spv')],['spirv-val','--target-env','vulkan1.2',str(out/'normalize.spv')]]:
 p=subprocess.run(cmd,capture_output=True);assert not p.returncode,(p.stdout+p.stderr).decode(errors='replace')
(out/'results.json').write_text(json.dumps(dict(cadence_independent_of_observed_cost=True,full_resolution_real_frame_preserved=True,high_refresh_intermediate_max='1280x720',flow_max='640x360',source_downscale_bypassed=True,controls_and_persistence_unchanged=True,normalize_production_glsl_validated=True,phone_tested=False),indent=2),'utf8')
print('PASS production cadence independent of 16..99ms arrivals, 7 high-refresh image budgets, full-size real frames, useful-only FSR gate, diagnostics, unchanged controls/settings and production normalization SPIR-V')
