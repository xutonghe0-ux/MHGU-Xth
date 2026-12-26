"""Exercise production lazy-image alias/rotation/rollback code with fake images."""
from pathlib import Path
import subprocess
ROOT=Path(__file__).resolve().parents[2]
OUT=ROOT/'analysis/fix350/tests'; OUT.mkdir(parents=True,exist_ok=True)
s=(ROOT/'src/runtime/nvn/vulkan/exec.c').read_text()
def fn(signature):
 a=s.index(signature);b=s.index('{',a);d=0
 for e in range(b,len(s)):
  d+=(s[e]=='{')-(s[e]=='}')
  if d==0:return s[a:e+1]
 raise AssertionError(signature)
header=r'''
typedef unsigned uint32_t;typedef unsigned long long uint64_t;typedef unsigned size_t;typedef int bool;
#define true 1
#define false 0
#define NULL ((void*)0)
void*memcpy(void*d,const void*s,size_t n){char*x=d;const char*y=s;for(size_t i=0;i<n;i++)x[i]=y[i];return d;}
void*memset(void*d,int v,size_t n){char*x=d;for(size_t i=0;i<n;i++)x[i]=v;return d;}
typedef uint64_t VkCommandBuffer;typedef uint64_t VkImage;typedef uint64_t VkSampler;
typedef struct{VkSampler sampler;uint64_t imageView;unsigned imageLayout;}VkDescriptorImageInfo;
typedef struct TexBackend{VkImage image;uint64_t mem;unsigned width,height;bool gpu_owned;}TexBackend;
typedef struct{TexBackend*target,*source;TexBackend detached;VkDescriptorImageInfo sample;float exponent,uv[4];bool identity;}DeferredColor;
static DeferredColor deferred_colors[3];
static struct{TexBackend backing;uint64_t retire_seq;}color_backings[3];
static struct{TexBackend*active;DeferredColor*record;}identity_rotation;
static struct{uint64_t discarded,rotated,backing_reused,backing_allocated;}game_color_stats;
static struct{bool rt_dirty;}st;
static TexBackend*hold_color_access;
static struct{TexBackend*target,*source;}pending_scene_copy;
static TexBackend*hold_scene_copy;
static uint64_t pixels[128],next_image=10,pending=1,completed;
static bool fail_rotate;static unsigned replayed,allocations,release_count;
static bool g_fsr_on,g_hdr_out;
static struct{unsigned msaa;}g_vk={1};
bool forge_plugins_have_nvn_render(void){return false;}
void vk_views_forget(TexBackend*b){(void)b;}
#define LOG(...) ((void)0)
#define VK_IMAGE_ASPECT_COLOR_BIT 1
#define VK_IMAGE_LAYOUT_GENERAL 1
typedef struct{unsigned aspectMask,mipLevel,baseArrayLayer,layerCount;}Sub;
typedef struct{Sub srcSubresource;int srcOffset[3];Sub dstSubresource;int dstOffset[3];struct{unsigned width,height,depth;}extent;}VkImageCopy;
uint64_t vk_pending_seq(void){return pending;}
uint64_t vk_completed_seq(void){return completed;}
void vk_end_pass(void){}VkCommandBuffer vk_cmd(void){return 1;}void vk_full_barrier(VkCommandBuffer cb){}
void vkCmdCopyImage(VkCommandBuffer cb,VkImage a,unsigned al,VkImage b,unsigned bl,unsigned n,VkImageCopy*r){pixels[b]=pixels[a];}
void vk_release_color_backing(TexBackend*b){release_count++;*b=(TexBackend){0};}
bool vk_create_color_backing(TexBackend*like,TexBackend*out){*out=*like;out->image=next_image++;out->mem=out->image;pixels[out->image]=0;allocations++;return true;}
bool vk_rotate_color_backing(TexBackend*active,TexBackend*spare,TexBackend*detached){if(fail_rotate||!active->image||!spare->image||detached->image)return false;*detached=*active;active->image=spare->image;active->mem=spare->mem;*spare=(TexBackend){0};return true;}
void vk_replay_game_color(TexBackend*target,const VkDescriptorImageInfo*sample,float exponent,float*uv){pixels[target->image]=pixels[sample->imageView];replayed++;}
void materialize_scene_copy(void){pending_scene_copy.target=pending_scene_copy.source=NULL;}
'''
parts=[header]
for name in ['static void recycle_color_backing(', 'static DeferredColor *find_deferred_color(',
 'static TexBackend *identity_color_source(', 'static void identity_color_mark(',
 'static void release_deferred_color(', 'static void discard_deferred_color_target(',
 'static void rotate_deferred_color_source(', 'static void identity_rotation_begin(',
 'static void identity_rotation_finish(', 'void vk_game_color_before_access(']:
 # Forward declarations precede definitions for some helpers.
 start=s.index(name)
 while s.find(';',start)<s.find('{',start):start=s.index(name,start+len(name))
 temp=s;s=s[start:];parts.append(fn(name));s=temp
parts.append(r'''
static void reset(void){memset(deferred_colors,0,sizeof deferred_colors);memset(color_backings,0,sizeof color_backings);memset(&identity_rotation,0,sizeof identity_rotation);next_image=10;pending=1;completed=0;fail_rotate=false;replayed=allocations=release_count=0;}
static void defer(TexBackend*t,TexBackend*src){deferred_colors[0]=(DeferredColor){.target=t,.source=src,.sample={1,src->image,1},.exponent=1};identity_color_mark(t);}
int run_tests(void){
 for(unsigned i=0;i<10000;i++){
  reset();TexBackend src={1,1,32,16,true},target={2,2,32,16,true};pixels[1]=i*1234567ull+9;pixels[2]=77;
  uint64_t old=pixels[1];defer(&target,&src);
  if(identity_color_source(&target)!=&src)return 1;
  identity_rotation_begin(&src);
  TexBackend*alias=identity_color_source(&target);
  if(alias==&src||pixels[alias->image]!=old||src.image==1)return 2;
  if(i%4==0){identity_rotation_finish(false);if(src.image!=1||pixels[src.image]!=old||identity_color_source(&target)!=&src)return 3;}
  else if(i%4==1){pixels[src.image]=i+333;identity_rotation_finish(true);if(pixels[identity_color_source(&target)->image]!=old)return 4;}
  else if(i%4==2){fail_rotate=true;identity_rotation_finish(false);if(pixels[src.image]!=old)return 5;fail_rotate=false;}
  else{identity_rotation_finish(true);pixels[src.image]=9999;}
  vk_game_color_before_access(&target,false);
  if(pixels[target.image]!=old||identity_color_source(&target)||replayed!=1)return 6;
 }
 reset();TexBackend src={1,1,32,16,true},target={2,2,32,16,true};pixels[1]=66;defer(&target,&src);
 vk_game_color_before_access(&src,true);pixels[src.image]=22;
 if(pixels[target.image]!=66||identity_color_source(&target)||replayed!=1)return 7;
 reset();defer(&target,&src);discard_deferred_color_target(&target);if(identity_color_source(&target)||replayed)return 8;
 reset();defer(&target,&src);deferred_colors[0].identity=false;identity_rotation_begin(&src);if(identity_rotation.active||src.image!=1)return 9;
 reset();defer(&target,&src);deferred_colors[1]=(DeferredColor){.target=&target,.source=&src,.identity=true};identity_rotation_begin(&src);if(identity_rotation.active||src.image!=1)return 10;
 reset();defer(&target,&src);fail_rotate=true;identity_rotation_begin(&src);if(identity_rotation.active||src.image!=1)return 11;
 return 0;
}
''')
(OUT/'test.c').write_text('\n'.join(parts))
tool=ROOT.parent/'ndk/android-ndk-r26d/toolchains/llvm/prebuilt/windows-x86_64/bin'
subprocess.run([str(tool/'clang.exe'),'--target=wasm32','-O2','-ffreestanding','-c',str(OUT/'test.c'),'-o',str(OUT/'test.o')],check=True)
subprocess.run([str(tool/'ld.lld.exe'),'-flavor','wasm','--no-entry','--export=run_tests',str(OUT/'test.o'),'-o',str(OUT/'test.wasm')],check=True)
(OUT/'run.cjs').write_text("const fs=require('fs');WebAssembly.instantiate(fs.readFileSync(__dirname+'/test.wasm')).then(({instance})=>{let n=instance.exports.run_tests();if(n)throw Error('identity regression '+n);console.log('PASS: 10000 alias/rotation/commit/rollback/replay comparisons; partial-write fallback, overwrite discard, multiple consumers and failed rotation');}).catch(e=>{console.error(e);process.exitCode=1;});")
node=Path.home()/'.cache/codex-runtimes/codex-primary-runtime/dependencies/node/bin/node.exe'
r=subprocess.run([str(node),str(OUT/'run.cjs')],capture_output=True,text=True);print(r.stdout,r.stderr);(OUT/'results.txt').write_text(r.stdout+r.stderr);raise SystemExit(r.returncode)
