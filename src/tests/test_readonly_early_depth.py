from pathlib import Path
import subprocess,re,json
ROOT=Path(__file__).resolve().parents[2]
OUT=ROOT/'analysis/fix351/tests';OUT.mkdir(parents=True,exist_ok=True)
s=(ROOT/'src/runtime/nvn/vulkan/exec.c').read_text()
a=s.index('static bool readonly_early_depth(');b=s.index('\n}',a)+2
fn=s[a:b]
header='''typedef int bool;typedef unsigned long long uint64_t;
#define VK_COMPARE_OP_LESS 1
#define VK_COMPARE_OP_LESS_OR_EQUAL 3
typedef struct{uint64_t fs_depth_read_only;}Prog;
typedef struct{Prog*prog;int ncolor,samples,depth_test,depth_write,stencil_test,a2c,depth_op;}PipeKey;
'''
body='''int run_tests(void){Prog p={1};int cases=0;
for(int module=0;module<2;module++)for(int colors=0;colors<2;colors++)
for(int samples=1;samples<=4;samples++)for(int test=0;test<2;test++)
for(int write=0;write<2;write++)for(int stencil=0;stencil<2;stencil++)
for(int a2c=0;a2c<2;a2c++)for(int op=0;op<8;op++){
p.fs_depth_read_only=module;PipeKey k={&p,colors,samples,test,write,stencil,a2c,op};
int expected=module&&colors&&samples==1&&test&&!write&&!stencil&&!a2c&&(op==1||op==3);
if(!!readonly_early_depth(&k)!=expected)return 1;cases++;
}return cases==8192?0:2;}
'''
# 2*2*4*2*2*2*2*8 = 2048
body=body.replace('cases==8192','cases==2048')
(OUT/'policy.c').write_text(header+fn+'\n'+body)
tool=ROOT.parent/'ndk/android-ndk-r26d/toolchains/llvm/prebuilt/windows-x86_64/bin'
subprocess.run([str(tool/'clang.exe'),'--target=wasm32','-O0','-ffreestanding','-c',str(OUT/'policy.c'),'-o',str(OUT/'policy.o')],check=True)
subprocess.run([str(tool/'ld.lld.exe'),'-flavor','wasm','--no-entry','--export=run_tests',str(OUT/'policy.o'),'-o',str(OUT/'policy.wasm')],check=True)
(OUT/'run.cjs').write_text("const fs=require('fs');WebAssembly.instantiate(fs.readFileSync(__dirname+'/policy.wasm')).then(({instance})=>{let n=instance.exports.run_tests();if(n)throw Error('policy '+n);console.log('PASS: 2048 production pipeline guard cases');}).catch(e=>{console.error(e);process.exitCode=1;});")
node=Path.home()/'.cache/codex-runtimes/codex-primary-runtime/dependencies/node/bin/node.exe'
subprocess.run([str(node),str(OUT/'run.cjs')],check=True)
results=[]
for shader in sorted((ROOT/'analysis/fix351').glob('*.frag')):
 source=shader.read_text()
 # Require read-only outputs apart from colour; no lane-dependent subgroup operations.
 assert not re.search(r'\b(?:atomic\w*|imageStore|subgroup\w*)\s*\(',source)
 assert not any(x in source for x in ('gl_FragDepth','gl_SampleMask',' buffer '))
 for early in (False,True):
  text=source.replace('void main(', 'layout(early_fragment_tests) in;\nvoid main(',1) if early else source
  frag=OUT/(shader.stem+('-early' if early else '-original')+'.frag');frag.write_text(text)
  spv=frag.with_suffix('.spv')
  subprocess.run([r'C:\VulkanSDK\1.4.341.1\Bin\glslc.exe','--target-env=vulkan1.2','-fshader-stage=frag',str(frag),'-o',str(spv)],check=True)
  subprocess.run([r'C:\VulkanSDK\1.4.341.1\Bin\spirv-val.exe','--target-env','vulkan1.2',str(spv)],check=True)
  import struct
  words=struct.unpack('<'+'I'*(spv.stat().st_size//4),spv.read_bytes());i=5;found=False
  while i<len(words):
   wc=words[i]>>16;op=words[i]&65535
   if op==16 and words[i+2]==9:found=True
   assert wc;i+=wc
  assert found==early
 results.append(shader.stem)
report={'policy_cases':2048,'validated_shader_pairs':results,'spirv_environment':'Vulkan1.2','new_draws_in_historical_frame':11,'device_tested':False,'power_gain_measured':False}
(OUT/'results.json').write_text(json.dumps(report,indent=2))
print('PASS:',len(results),'original/early SPIR-V pairs compiled, validated and execution modes checked')

