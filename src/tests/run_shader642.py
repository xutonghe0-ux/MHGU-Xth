from pathlib import Path
import os,sys,struct,subprocess,importlib.util
root=Path(__file__).resolve().parents[2];src=root/'src';out=root/'build/shader642';out.mkdir(parents=True,exist_ok=True)
spec=importlib.util.spec_from_file_location('packer',root/'scripts/pack_pipelines642.py');m=importlib.util.module_from_spec(spec);spec.loader.exec_module(m)
old=(src/'extras/pipelines.list').read_bytes();packed,report=m.pack(old)
assert m.pack(old)[0]==packed
assert packed==(src/'android/app/src/main/assets/pipelines.list').read_bytes()
magic,ks,ps,rs,n,g,slots=struct.unpack_from('<8sIIIIII',packed)
assert (n,g,slots)==(951,553,1024)
groups=[struct.unpack_from('<QQII',packed,32+i*24) for i in range(g)]
table=struct.unpack_from('<'+'I'*slots,packed,32+g*24)
start=32+g*24+slots*4;rebuilt=[]
for i,(a,b,first,count) in enumerate(groups):
 at=m.shader_hash(a,b)&(slots-1)
 while table[at] and table[at]!=i+1:at=(at+1)&(slots-1)
 assert table[at]==i+1
 for j in range(first,first+count):
  row=packed[start+j*(rs-20):start+(j+1)*(rs-20)]
  rebuilt.append(struct.pack('<I',0x314c5050)+row[:4]+struct.pack('<QQ',a,b)+row[4:])
assert set(rebuilt)==set(old[24+i*rs:24+(i+1)*rs] for i in range(n))
print('PASS deterministic offline pack, 553 indexed keys, all 951 exact pipeline variants roundtrip')
execs=(src/'runtime/nvn/vulkan/exec.c').read_text()
def typ(s,name):
 end=s.index('} '+name+';')+len('} '+name+';');return s[s.rfind('typedef struct {',0,end):end]
shader=typ((src/'runtime/nvn/maxwell/shader.h').read_text(),'ShaderKey')
pipe=typ(execs,'PipeKey');row=typ(execs,'ListRec')
base=r'''
#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>
#include <direct.h>
#define LOG(...) ((void)0)
typedef uint32_t VkFormat;
typedef uint64_t VkRenderPass;
typedef struct Prog { uint64_t chash[2]; int state; void *prewarm; } Prog;
'''+shader+'\n'+pipe+'\n'+row+r'''
#define LISTREC_MAGIC 0x314c5050u
static ListRec *plist;static int plist_n;
static uint8_t *plist_done;
typedef struct { uint64_t chash[2]; uint32_t first,count,record; } PlistShaderId;
static PlistShaderId *plist_shader_ids;
static uint32_t *plist_shader_records;
static int plist_shader_id_count,plist_shader_record_count;
'''
base+=(src/'runtime/nvn/vulkan/pipeline_pack642.inc').read_text()
base+=r'''
static int current_scene;
int presence_scene642(void) {return current_scene;}
static uint64_t g_present_count;
static uint64_t hash_words(uint64_t h,const void *v,size_t n){const unsigned char *p=v;while(n--)h=(h^*p++)*1099511628211ull;return h;}
static char cache_root642[240]="cache";
'''
dev=(src/'runtime/nvn/vulkan/device.c').read_text();a=dev.index('const char *vk_cache_path642');b=dev.index('static VkDebugUtils',a)
gpu=dev[a:b].replace('_Thread_local','__declspec(thread)').replace('mkdir("cache", 0755)','_mkdir("cache")').replace('mkdir(cache_root642, 0755)','_mkdir(cache_root642)').replace('mkdir(vk_cache_path642("spirv"), 0755)','_mkdir(vk_cache_path642("spirv"))')
base+='#define VK_UUID_SIZE 16\nstatic struct { struct { uint32_t vendorID,deviceID,driverVersion; unsigned char pipelineCacheUUID[16]; } props; } g_vk;\n'+gpu
base+=r'''
static Prog dummy;
static uint64_t prog_content_key(const uint64_t *h,const ShaderKey *v,const ShaderKey *f){return h[0];}
static Prog **progcache_slot(uint64_t k,bool make){static Prog *p=&dummy;return &p;}
#define atomic_load(p) (*(p))
#define atomic_store(p,v) (*(p)=(v))
static void load_program(void *p){}
static void run_job(void (*f)(void*),void *p){}
'''
base+=(src/'runtime/nvn/vulkan/scene_prewarm642.inc').read_text()
base+=r'''
int main(int argc,char **argv){
 assert(sizeof(ShaderKey)==52 && sizeof(PipeKey)==672 && sizeof(ListRec)==840);
 FILE *f=fopen(argv[1],"rb");assert(f);bool ok=plist_read642(f);fclose(f);
 assert(ok==(atoi(argv[2])!=0));if(!ok)return 0;
 assert(plist_n==951 && plist_shader_id_count==553);
 for(int i=0;i<553;i++)assert(plist_find642(plist_shader_ids[i].chash)==i);
 uint64_t missing[2]={0,0};assert(plist_find642(missing)==-1);
 char first[512],second[512];
 cache_branch642();strcpy(first,vk_cache_path642("programs.bin"));cache_branch642();assert(!strcmp(first,vk_cache_path642("programs.bin")));
 g_vk.props.vendorID++;cache_branch642();strcpy(second,vk_cache_path642("programs.bin"));assert(strcmp(first,second));
 g_vk.props.deviceID++;cache_branch642();assert(strcmp(second,vk_cache_path642("programs.bin")));strcpy(second,vk_cache_path642("programs.bin"));
 g_vk.props.driverVersion++;cache_branch642();assert(strcmp(second,vk_cache_path642("programs.bin")));strcpy(second,vk_cache_path642("programs.bin"));
 g_vk.props.pipelineCacheUUID[0]++;cache_branch642();assert(strcmp(second,vk_cache_path642("programs.bin")));
 current_scene=0x10001;scene_init642();assert(scene_key642==0x10001);
 uint32_t group=552;memcpy(dummy.chash,plist_shader_ids[group].chash,16);
 scene_observe642(&dummy);scene_observe642(&dummy);assert(scene_hits642[group]==1);
 g_present_count++;scene_observe642(&dummy);assert(scene_hits642[group]==2);
 scene_tick642(); // same scene leaves the queue stable while drawing
 scene_select642(0x10002);assert(scene_hits642[group]==0);
 scene_select642(0x10001);assert(scene_hits642[group]==2);
 assert(plist_find642(plist[scene_order642[0]].chash)==group);
 scene_signature642++;scene_select642(0x10002);scene_select642(0x10001);assert(scene_hits642[group]==0);
 dummy.prewarm=&dummy;dummy.state=3;assert(scene_schedule_cached642()==1);assert(scene_schedule_cached642()==0);
 puts("PASS actual C packed reader, all ID lookups, GPU/driver/UUID isolation, scene profile reload, priority, frame dedup, stale rejection and scheduling");
}
'''
(out/'test.c').write_text(base,encoding='utf8')
vc=r'C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat'
p=subprocess.run(f'call "{vc}" >nul && set',shell=True,capture_output=True,text=True,check=True);env=os.environ.copy()
for line in p.stdout.splitlines():
 k,sep,v=line.partition('=')
 if sep:env[k]=v
env['TEMP']=env['TMP']=str(out)
compiler=Path(next(v for k,v in env.items() if k.lower()=='vctoolsinstalldir'))/'bin/Hostx64/x64/cl.exe'
p=subprocess.run([str(compiler),'/nologo','/std:c11','/utf-8',str(out/'test.c'),'/Fe'+str(out/'test.exe'),'/Fo'+str(out)+'\\'],env=env,capture_output=True)
(out/'compile.log').write_bytes(p.stdout+p.stderr)
if p.returncode:print((p.stdout+p.stderr).decode(errors='replace'))
p.check_returncode()
# Fresh temporary cache tree for every run. Never reuse a previous result.
import tempfile
with tempfile.TemporaryDirectory(dir=out) as temp:
 subprocess.run([str(out/'test.exe'),str(src/'android/app/src/main/assets/pipelines.list'),'1'],cwd=temp,check=True)
 bads=[packed[:16],packed[:-1],packed+b'x']
 for offset,value in [(12,1),(20,0),(24,0),(28,3),(32+16,1),(32+g*24,g+1)]:
  b=bytearray(packed);struct.pack_into('<I',b,offset,value);bads.append(b)
 for i,b in enumerate(bads):
  path=out/f'bad{i}.bin';path.write_bytes(b)
  subprocess.run([str(out/'test.exe'),str(path),'0'],cwd=temp,check=True)
print('PASS 9 malformed resource cases rejected by actual C reader')
