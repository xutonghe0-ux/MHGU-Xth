from pathlib import Path
import subprocess,struct,collections,json
R=Path(__file__).resolve().parents[2];OUT=R/'analysis/fix354/tests';OUT.mkdir(parents=True,exist_ok=True)
s=(R/'src/runtime/nvn/vulkan/exec.c').read_text(encoding='utf8');a=s.index('bool scene_opt = ');b=s.index(';',a);expr=s[a+len('bool scene_opt = '):b]
c=r'''
typedef int bool;typedef unsigned long long uint64_t;typedef unsigned size_t;
#define NULL ((void*)0)
char*strstr(const char*s,const char*t){for(;*s;s++){size_t i=0;while(t[i]&&s[i]==t[i])i++;if(!t[i])return(char*)s;}return NULL;}
typedef struct{int hdr,alpha_func,alpha_coverage;}Key;
typedef struct{int writes_depth,uses_gmem_store,uses_discard;}Info;
typedef struct{Key fkey;Info*fi;}Prog;
static int eligible(uint64_t fs_hash,unsigned flags,const char*fsrc){Info fi={(flags>>4)&1,(flags>>5)&1,(flags>>6)&1};Prog obj={{flags&1,(flags>>1)&1,(flags>>2)&1},&fi};Prog*p=&obj;int sv=!(flags&128);char*over=(flags&8)?(char*)1:NULL;return '''+expr+r''';}
int run_tests(void){uint64_t hashes[]={0xfefb016f93a51678ull,0xed2187a891ee90d6ull,0x09d873942b145eedull,0,0x585454e05f02ba70ull,0xc6e94814a2d0410bull};
for(unsigned h=0;h<6;h++)for(unsigned flags=0;flags<256;flags++){
int want=h<3&&flags==0;if(!!eligible(hashes[h],flags,"void main(){}")!=want)return 1;
}
if(eligible(hashes[0],0,"atomicAdd(x,1)"))return 2;
if(eligible(hashes[0],0,"imageStore(x)"))return 3;
if(eligible(hashes[0],0,"subgroupShuffle(x,1)"))return 4;
return 0;}
'''
p=OUT/'policy.c';p.write_text(c,encoding='utf8');tool=R.parent/'ndk/android-ndk-r26d/toolchains/llvm/prebuilt/windows-x86_64/bin'
subprocess.run([str(tool/'clang.exe'),'--target=wasm32','-O0','-ffreestanding','-c',str(p),'-o',str(p.with_suffix('.o'))],check=True)
subprocess.run([str(tool/'ld.lld.exe'),'-flavor','wasm','--no-entry','--export=run_tests',str(p.with_suffix('.o')),'-o',str(p.with_suffix('.wasm'))],check=True)
js=OUT/'run.cjs';js.write_text("const fs=require('fs');WebAssembly.instantiate(fs.readFileSync(__dirname+'/policy.wasm')).then(({instance})=>{if(instance.exports.run_tests())throw Error('policy regression');console.log('PASS: 1536 selection states and 3 side-effect exclusions');}).catch(e=>{console.error(e);process.exitCode=1;});")
node=Path.home()/'.cache/codex-runtimes/codex-primary-runtime/dependencies/node/bin/node.exe';subprocess.run([str(node),str(js)],check=True)
report={}
for h in ('fefb016f93a51678','ed2187a891ee90d6','09d873942b145eed'):
 source=R/'analysis/fix354'/(h+'.frag');text=source.read_text(encoding='utf8')
 assert not any(x in text for x in ('discard;','gl_FragDepth','gl_SampleMask','imageStore','atomic',' buffer '))
 results=[]
 for opt in (False,True):
  spv=OUT/(h+('-opt' if opt else '-base')+'.spv')
  subprocess.run([r'C:\VulkanSDK\1.4.341.1\Bin\glslc.exe','--target-env=vulkan1.2','-fshader-stage=frag',*(['-O'] if opt else []),str(source),'-o',str(spv)],check=True)
  subprocess.run([r'C:\VulkanSDK\1.4.341.1\Bin\spirv-val.exe','--target-env','vulkan1.2',str(spv)],check=True)
  d=spv.read_bytes();w=struct.unpack('<'+'I'*(len(d)//4),d);ops=collections.Counter();i=5
  while i<len(w):ops[w[i]&65535]+=1;i+=w[i]>>16
  assert not any(ops[x] for x in (99,252,4416)) # no image stores, kills or terminate
  results.append({'ops':sum(ops.values()),'samples':sum(ops[x] for x in range(87,98)),'arithmetic':sum(ops[x] for x in range(126,153))})
 assert results[0]['samples']==results[1]['samples']
 report[h]={'base':results[0],'optimized':results[1]}
(OUT/'results.json').write_text(json.dumps({'selection_cases':1539,'shader_pairs':report,'pixel_equivalence_tested':False,'device_tested':False},indent=2),encoding='utf8')
print('PASS: 3 fragment pairs compile and SPIR-V validation; image sample counts retained')
