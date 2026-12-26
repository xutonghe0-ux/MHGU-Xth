from pathlib import Path
import subprocess,json
R=Path(__file__).resolve().parents[2];OUT=R/'analysis/fix353/tests';OUT.mkdir(parents=True,exist_ok=True)
s=(R/'src/runtime/nvn/vulkan/exec.c').read_text();t=(R/'src/runtime/nvn/vulkan/textures.c').read_text()
def fn(src,sig):
 a=src.index(sig);b=src.index('{',a);d=0
 for e in range(b,len(src)):
  d+=(src[e]=='{')-(src[e]=='}')
  if not d:return src[a:e+1]
 raise AssertionError(sig)
recycle=fn(s,'static void recycle_color_backing(')
retire=fn(t,'static void retire_view_slot(')
a=t.index('static void views_forget(TexBackend *b) {');forget=fn(t[a:],'static void views_forget(')
header=r'''
typedef unsigned uint32_t;typedef unsigned long long uint64_t;
typedef struct{uint64_t image,mem;uint32_t view_head;}TexBackend;
typedef struct{TexBackend*b;uint64_t k1,k2,view,identity;uint32_t prev,next;}ViewEnt;
static ViewEnt view_tab[8];static unsigned retired,released;
static struct{TexBackend backing;uint64_t retire_seq;}color_backings[3];
uint64_t vk_pending_seq(void){return 9;}
void vk_defer_view(uint64_t v){retired++;}
'''
mid='''
void vk_views_forget(TexBackend*b){views_forget(b);}
void vk_release_color_backing(TexBackend*b){views_forget(b);*b=(TexBackend){0};released++;}
'''
body=r'''
static void attach(TexBackend*b,unsigned slot){
ViewEnt*e=&view_tab[slot];*e=(ViewEnt){.b=b,.view=slot+20,.next=b->view_head};
if(b->view_head)view_tab[b->view_head-1].prev=slot+1;b->view_head=slot+1;
}
int run_tests(void){
for(unsigned n=0;n<10000;n++){
for(int i=0;i<8;i++)view_tab[i]=(ViewEnt){0};
for(int i=0;i<3;i++)color_backings[i].backing=(TexBackend){0};
retired=released=0;TexBackend detached={10,12,0},other={11,13,0};
attach(&detached,0);attach(&other,1);attach(&detached,2);
if(n&1)retire_view_slot(&view_tab[2]);
unsigned before=retired;
if(n%3==0)for(int i=0;i<3;i++)color_backings[i].backing=(TexBackend){100+i,200+i,0};
recycle_color_backing(&detached);
// Old code transfers links but leaves entries attached to the zeroed record.
for(int i=0;i<8;i++)if(view_tab[i].b==&detached)return 101;
if(retired!=2||other.view_head!=2||view_tab[1].b!=&other)return 102;
if(n%3==0){if(released!=1)return 103;}
else{
TexBackend spare=color_backings[0].backing;color_backings[0].backing=(TexBackend){0};
if(spare.view_head||!spare.image||detached.image)return 104;
views_forget(&spare);
attach(&spare,0);attach(&spare,2);views_forget(&spare);
if(spare.view_head||retired!=4)return 105;
}
views_forget(&other);if(other.view_head||view_tab[1].b)return 106;
}
return 0;
}
'''
tool=R.parent/'ndk/android-ndk-r26d/toolchains/llvm/prebuilt/windows-x86_64/bin'
node=Path.home()/'.cache/codex-runtimes/codex-primary-runtime/dependencies/node/bin/node.exe'
result={}
for mode in ('old','fixed'):
 code=recycle.replace('    vk_views_forget(backing);\n','') if mode=='old' else recycle
 p=OUT/(mode+'.c');p.write_text(header+retire+forget+mid+code+body)
 obj=p.with_suffix('.o');wasm=p.with_suffix('.wasm')
 subprocess.run([str(tool/'clang.exe'),'--target=wasm32','-O0','-ffreestanding','-c',str(p),'-o',str(obj)],check=True)
 subprocess.run([str(tool/'ld.lld.exe'),'-flavor','wasm','--no-entry','--export=run_tests',str(obj),'-o',str(wasm)],check=True)
 js=p.with_suffix('.cjs');js.write_text("const fs=require('fs');WebAssembly.instantiate(fs.readFileSync("+json.dumps(str(wasm))+" )).then(({instance})=>console.log(instance.exports.run_tests())).catch(e=>{console.error(e);process.exitCode=1;});")
 v=subprocess.run([str(node),str(js)],check=True,capture_output=True,text=True);result[mode]=int(v.stdout.strip())
assert result=={'old':101,'fixed':0},result
(OUT/'results.json').write_text(json.dumps({'old_dangling_view_reproduced':True,'fixed_cycles':10000,'result':result},indent=2))
print('PASS: old production ownership bug reproduced; fixed 10000 linked-view eviction/recycle/move/reuse sequences')
