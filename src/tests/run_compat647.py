# fix655 changes touch persistence and AA/HDR configuration; covered by scripts/test655.py.
# fix654 intentionally changes hudbar.c. Its new pin path is covered by scripts/test654.py.
from pathlib import Path
import subprocess,os,re,json
r=Path(__file__).resolve().parents[2];v=r/'src/runtime/nvn/vulkan';out=r/'build/compat647';out.mkdir(parents=True,exist_ok=True)
dev=(v/'device.c').read_text('utf8');ls=(v/'lsfg.c').read_text('utf8');fsr=(v/'fsr41.c').read_text('utf8')
expr=dev.split('g_vk.fsr_quad =',1)[1].split(';',1)[0]
assert 'quadOperationsInAllStages' not in expr
assert 'VK_SHADER_STAGE_COMPUTE_BIT' in expr and 'VK_SUBGROUP_FEATURE_QUAD_BIT' in expr
flow=ls.split('float flow=',1)[1].split(';',1)[0]
flow=flow.replace('(float)size.flow_w','960.0f').replace('(float)size.flow_h','540.0f')
code='#include <vulkan/vulkan.h>\n#include <assert.h>\n#include <math.h>\n#include <stdint.h>\n'
code+='int quad(VkPhysicalDeviceSubgroupProperties fsr_sg){return '+expr+';}\n'
code+='float flow_scale(unsigned w,unsigned h){return '+flow+';}\n'
code+=r"""
int main(void){
 for(int all=0;all<2;all++)for(int compute=0;compute<2;compute++)for(int ops=0;ops<2;ops++){
  VkPhysicalDeviceSubgroupProperties p={.supportedStages=compute?VK_SHADER_STAGE_COMPUTE_BIT:VK_SHADER_STAGE_FRAGMENT_BIT,.supportedOperations=ops?VK_SUBGROUP_FEATURE_QUAD_BIT:VK_SUBGROUP_FEATURE_BASIC_BIT,.quadOperationsInAllStages=all};
  assert(quad(p)==(compute&&ops));
 }
 unsigned sizes[][2]={{512,288},{1280,720},{1920,1080},{2376,1080},{3168,1440},{4096,2160}};
 for(int i=0;i<6;i++){float f=flow_scale(sizes[i][0],sizes[i][1]);assert(f>0&&f<=.5f);assert(sizes[i][0]*f<=960.01f&&sizes[i][1]*f<=540.01f);}
 assert(fabsf(flow_scale(1920,1080)-.5f)<1e-6f);
 assert(fabsf(flow_scale(3168,1440)-960.f/3168.f)<1e-6f);
 return 0;
}
"""
(out/'gate.c').write_text(code,'utf8')
vc=r'C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat'
p=subprocess.run(f'call "{vc}" >nul && set',shell=True,capture_output=True,text=True,check=True);env=os.environ.copy()
for line in p.stdout.splitlines():
 k,sep,val=line.partition('=')
 if sep:env[k]=val
compiler=Path(next(v for k,v in env.items() if k.lower()=='vctoolsinstalldir'))/'bin/Hostx64/x64/cl.exe'
p=subprocess.run([str(compiler),'/nologo','/std:c11','/utf-8','/IC:/VulkanSDK/1.4.341.1/Include',str(out/'gate.c'),'/Fe'+str(out/'gate.exe'),'/Fo'+str(out)+'\\'],env=env,capture_output=True)
(out/'compile.log').write_bytes(p.stdout+p.stderr);assert p.returncode==0,(p.stdout+p.stderr).decode(errors='replace')
subprocess.run([str(out/'gate.exe')],check=True)
for t in ['src->width>4096','src->height>2160','插帧未运行','status=%s','LSFG capabilities ready=']:
 assert t in ls+dev,t
assert 'FSR/NPU 未运行，输入 %u×%u' in fsr
assert 'NPU 未启动，需要同时开启 FSR 4.1.2 Lite' in fsr
assert 'ls.last_seq=vk_pending_seq()' in ls and 'if(ls_current)vk_lsfg_mark_used();' in dev
for name in ['runtime/lock_motion530.h']:
 assert (r/'src'/name).read_bytes()==(r.parent/'xth644_npu/src'/name).read_bytes()
(out/'results.json').write_text(json.dumps(dict(quad_combinations=8,flow_sizes=6,original_game_image_size_preserved=True,zero_generated_reason_logged=True,fsr_dimensions_still_guarded=True,phone_tested=False),indent=2),'utf8')
print('PASS compute Quad with allStages=false, missing capabilities rejected, six flow budgets including 3168x1440, truthful diagnostics, original image size and existing controls preserved')
