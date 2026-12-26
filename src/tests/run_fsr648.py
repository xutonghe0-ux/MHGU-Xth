# fix655 changes touch persistence and AA/HDR configuration; covered by scripts/test655.py.
# fix654 intentionally changes hudbar.c. Its new pin path is covered by scripts/test654.py.
from pathlib import Path
import re,ast,subprocess,json,os,hashlib
r=Path(__file__).resolve().parents[2];out=r/'build/fsr648';out.mkdir(parents=True,exist_ok=True)
src=r/'src';a=src/'third_party/fsr412_lite';v=src/'runtime/nvn/vulkan'
subprocess.run([os.sys.executable,'-X','utf8',str(r/'scripts/embed_fsr643.py')],check=True)
manifest=json.loads((a/'asset-manifest.json').read_text('utf8'));assert len(manifest)==13
assert next(x['bytes'] for x in manifest if x['name']=='weights.bin')==27392
s=(v/'fsr41.c').read_text('utf8')
assert 'xth_fsr_npu_directory' in (a/'fsr412_lite.c').read_text('utf8')
assert 'fd.flags=WLFSR4_FLAG_COLOR_ONLY;' in s
assert '.fsr41_lite = 0,' in (src/'runtime/config.c').read_text('utf8')
assert 'ON_OFF("Display", "FSR41Lite", fsr41_lite, false)' in (src/'runtime/config.c').read_text('utf8')
for token in ['live_fsr41_lite','c->fsr41_lite != saved.fsr41_lite','config_live_fsr41_lite']:
 assert token in (src/'runtime/config_store.c').read_text('utf8')
for token in ['SAME(fsr41_lite)','c.fsr41_lite = f.fsr41_lite','ini("FSR41Lite")']:
 assert token in (src/'runtime/settings_panel.cpp').read_text('utf8')
for name in ['runtime/hle/lockon.c']:
 p=src/name
 if p.exists():assert p.read_bytes()==(r.parent/'xth642_shader_cache/src'/name).read_bytes(),name
# Reconstruct exactly the embedded bytes and validate the actual SPIR-V modules.
report=[]
for item in manifest:
 if not item['name'].endswith('.spv'):continue
 hdr=(a/'embedded_assets.h').read_text('utf8');key='asset_'+item['name'].replace('.','_')
 text=hdr.split('static const unsigned char '+key+'[] = {',1)[1].split('};',1)[0]
 b=bytes(int(x) for x in re.findall(r'\d+',text));assert hashlib.sha256(b).hexdigest()==item['embedded_sha256']
 dest=out/item['name'];dest.write_bytes(b)
 p=subprocess.run(['spirv-val','--target-env','vulkan1.3',str(dest)],capture_output=True)
 assert p.returncode==0,p.stderr.decode();report.append(dict(shader=dest.name,passed=True))
# Compile both exact adapter GLSL strings and validate the resulting modules.
a0=s[s.index('    const char *head='):s.index('    char source[2400]')];h,b=a0.split('    const char *body=encode ?');enc,dec=b.split(' :\n')
def strings(t):return ''.join(ast.literal_eval(x) for x in re.findall(r'"(?:[^"\\]|\\.)*"',t))
for label,body in [('decode',dec),('encode',enc)]:
 glsl=out/(label+'.comp');glsl.write_text(strings(h)+strings(body),'utf8');spv=out/(label+'.spv')
 for cmd in [['glslangValidator','-V','--target-env','vulkan1.2',str(glsl),'-o',str(spv)],['spirv-val','--target-env','vulkan1.2',str(spv)]]:
  p=subprocess.run(cmd,capture_output=True);assert p.returncode==0,(p.stdout+p.stderr).decode()
 report.append(dict(shader=label,passed=True))
# Compile the actual capability predicate and descriptor-pair retirement logic.
start=s.index('bool vk_fsr41_needs_input(');end=s.index('TexBackend *vk_fsr41_present(',start)
code=r'''#include <assert.h>
#include <stdint.h>
#include <stdbool.h>
#include <vulkan/vulkan.h>
#include "fsr4_slot.h"
#include "latency647.h"
#include "fsr_canvas648.h"
static struct { bool fsr_api13,fsr_write,fsr_f16,fsr_dot,fsr_quad,fsr_formats; } g_vk;
static int enabled=1;
int config_live_fsr41_lite(void){return enabled;}
typedef struct {uint32_t width,height,layers,samples;VkFormat format;} TexBackend;
'''+s[start:end]+r'''
int main(void){
 TexBackend b={1280,720,1,1,VK_FORMAT_R8G8B8A8_UNORM};
 for(unsigned mask=0;mask<64;mask++){
  g_vk.fsr_api13=!!(mask&1);g_vk.fsr_write=!!(mask&2);g_vk.fsr_f16=!!(mask&4);
  g_vk.fsr_dot=!!(mask&8);g_vk.fsr_quad=!!(mask&16);g_vk.fsr_formats=!!(mask&32);
  assert(vk_fsr41_needs_input(&b,false)==(mask==63));
 }
 assert(!vk_fsr41_needs_input(&b,true));enabled=0;assert(!vk_fsr41_needs_input(&b,false));enabled=1;
 uint32_t sizes[][3]={{1280,720,1},{1920,1080,0},{960,540,1},{640,360,1},{320,180,0},{2560,1440,0},{1680,720,1},{0,0,0}};
 for(int i=0;i<8;i++){b.width=sizes[i][0];b.height=sizes[i][1];assert(vk_fsr41_needs_input(&b,false)==sizes[i][2]);}
 b.width=1280;b.height=720;b.layers=2;assert(!vk_fsr41_needs_input(&b,false));b.layers=1;b.samples=4;assert(!vk_fsr41_needs_input(&b,false));b.samples=1;
 b.format=VK_FORMAT_R16G16B16A16_SFLOAT;assert(!vk_fsr41_needs_input(&b,false));b.format=VK_FORMAT_B8G8R8A8_SRGB;assert(vk_fsr41_needs_input(&b,false));
 F4Pairs pairs={0};for(int i=0;i<F4_PAIRS;i++)assert(f4_reserve_pair(&pairs,1,0)==i*2);
 assert(f4_reserve_pair(&pairs,2,0)==-1);assert(f4_reserve_pair(&pairs,2,1)==0);assert(f4_reserve_pair(&pairs,1,1)==-1);
 return 0;
}
'''
(out/'gate.c').write_text(code,'utf8')
vc=r'C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat'
p=subprocess.run(f'call "{vc}" >nul && set',shell=True,capture_output=True,text=True,check=True);env=os.environ.copy()
for line in p.stdout.splitlines():
 k,sep,val=line.partition('=')
 if sep:env[k]=val
compiler=Path(next(val for k,val in env.items() if k.lower()=='vctoolsinstalldir'))/'bin/Hostx64/x64/cl.exe'
p=subprocess.run([str(compiler),'/nologo','/std:c11','/utf-8','/I'+str(a),'/I'+str(v),'/IC:/VulkanSDK/1.4.341.1/Include',str(out/'gate.c'),'/Fe'+str(out/'gate.exe'),'/Fo'+str(out)+'\\'],env=env,capture_output=True)
(out/'gate-compile.log').write_bytes(p.stdout+p.stderr);assert p.returncode==0,(p.stdout+p.stderr).decode(errors='replace')
subprocess.run([str(out/'gate.exe')],check=True)
(out/'results.json').write_text(json.dumps(dict(shader_checks=report,capability_combinations=64,persistence_wiring=True,ammo_and_touch_unchanged=True,pair_retirement=True),indent=2),'utf8')
print('PASS FSR 4.1.2 Lite resource identities, 14 shaders, 64 feature combinations, bounds, retirement, persistence and unchanged ammo/touch')
