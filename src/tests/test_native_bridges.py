"""Exercise real bridge/dispatch functions against legacy hook behavior in WASM.

No Android state is touched. The fixtures substitute game bodies, mod callbacks
and registry initialization; hook routing/continuations are production code.
"""
from pathlib import Path
import re, subprocess, json

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / 'analysis/fix347/tests'
OUT.mkdir(parents=True, exist_ok=True)
dispatch = (ROOT / 'src/runtime/dispatch.c').read_text()
bridge = (ROOT / 'src/runtime/native_bridges.c').read_text()
entries = re.findall(r'NATIVE_BRIDGE\((\d+),\s*(0x[0-9a-f]+)\)',
                     (ROOT / 'src/runtime/native_bridge_entries.inc').read_text())

def extract(signature):
    start = dispatch.index(signature)
    brace = dispatch.index('{', start)
    depth = 0
    for end in range(brace, len(dispatch)):
        depth += (dispatch[end] == '{') - (dispatch[end] == '}')
        if depth == 0:
            return dispatch[start:end+1]
    raise AssertionError(signature)

prelude = r'''
typedef unsigned char uint8_t;
typedef unsigned uint32_t;
typedef unsigned long long uint64_t;
typedef unsigned size_t;
typedef int bool;
#define true 1
#define false 0
#define NULL ((void*)0)
typedef int pthread_mutex_t;
#define PTHREAD_MUTEX_INITIALIZER 0
static void pthread_mutex_lock(pthread_mutex_t*p){}
static void pthread_mutex_unlock(pthread_mutex_t*p){}
typedef struct Cpu { uint32_t r[16],pc; uint8_t _pad[128]; uint32_t vfp[64]; } Cpu;
typedef void (*GuestFn)(Cpu*);
typedef GuestFn HostFn;
void *memcpy(void*d,const void*s,size_t n){uint8_t*x=d;const uint8_t*y=s;for(size_t i=0;i<n;i++)x[i]=y[i];return d;}
void *memset(void*d,int v,size_t n){uint8_t*x=d;for(size_t i=0;i<n;i++)x[i]=(uint8_t)v;return d;}
int memcmp(const void*a,const void*b,size_t n){const uint8_t*x=a,*y=b;for(size_t i=0;i<n;i++)if(x[i]!=y[i])return x[i]-y[i];return 0;}
#define CPU_HOOK_BYPASS 48
#define CPU_BYPASS CPU_HOOK_BYPASS
#define NATIVE_BRIDGE_COUNT 27
static bool capability;
bool gamelib_has_native_bridges(void){return capability;}
uint8_t g_fnhook[0x2000000/32];
volatile int g_fnprof;
static unsigned profiler_hits;
void fnprof_hit(uint32_t a,uint32_t lr,uint32_t r0,uint32_t r1,uint32_t r2){profiler_hits++;}
static struct {uint32_t addr,detour,outer;} hooks[64];
static int nhooks;
static GuestFn host[32];static unsigned host_count;
static unsigned lookup_calls,dispatch_calls,body_calls,callback_calls;
static uint32_t interpreted_address;
bool interpreted(uint32_t a){return interpreted_address==a;}
void interp_run(Cpu*c){c->r[0]+=101;c->pc=c->r[14];}
void FATAL(const char*s,uint32_t a){__builtin_trap();}
typedef struct {const uint32_t*addrs;const GuestFn*fns;uint32_t count,lo,hi;} FnTable;
static FnTable tables[2];
void rt_dispatch(Cpu*c);
int fnhook_enter(Cpu*c,uint32_t a);
bool fnhook_set(uint32_t a,uint32_t d);
bool fnhook_set_outer(uint32_t a,uint32_t d);
void fnhook_call_original(Cpu*c,uint32_t a);
void fnhook_call_next(Cpu*c,uint32_t a);
bool native_bridge_original(Cpu*c,uint32_t a);
uint32_t hle_register(const char*n,GuestFn f){host[host_count]=f;return 0x10000000u+16*host_count++;}
'''
parts = [prelude]
for sig in ['GuestFn dispatch_lookup(', 'static inline uint32_t hook_bypass(',
            'static inline void set_hook_bypass(', 'uint32_t fnhook_get(',
            'static uint32_t fnhook_outer(', 'bool fnhook_builtin_shadowed(',
            'int fnhook_enter(', 'void fnhook_call_next(', 'void fnhook_call_original(']:
    fn = extract(sig)
    if sig.startswith('GuestFn dispatch_lookup'):
        fn = fn.replace('{', '{ lookup_calls++;', 1)
    parts.append(fn)
bridge = re.sub(r'^#include .*$', '', bridge, flags=re.M)
start = bridge.index('static const uint32_t entries')
end = bridge.index('};', start) + 2
bridge = bridge[:start] + 'static const uint32_t entries[27] = {' + ','.join(a for _,a in entries) + '};' + bridge[end:]
parts.append(bridge)
parts.append(r'''
static bool bind_hook(uint32_t a,uint32_t d,bool outer){
 int i=0;while(i<nhooks&&hooks[i].addr!=a)i++;
 if(i==nhooks)hooks[nhooks++].addr=a;
 if(outer)hooks[i].outer=d;else hooks[i].detour=d;
 g_fnhook[a>>5]|=1u<<((a>>2)&7);return true;
}
bool fnhook_set(uint32_t a,uint32_t d){return bind_hook(a,d,false);}
bool fnhook_set_outer(uint32_t a,uint32_t d){return bind_hook(a,d,true);}
void rt_dispatch(Cpu*c){dispatch_calls++;if(c->pc>=0x10000000u){host[(c->pc-0x10000000u)/16](c);return;}GuestFn f=dispatch_lookup(c->pc);if(!f)__builtin_trap();f(c);}
static bool nested,copy_query,early;
static uint64_t events;
static void event(unsigned x){events=events*10+x;}
static void body1(Cpu*c){body_calls++;event(4);c->r[0]+=11;c->r[3]^=0x11223344u;c->vfp[1]^=0xabcd;c->pc=c->r[14];}
static void wrapper1(Cpu*c){if(g_native_bridge_active[23]){mhgu_native_entry(c,23,body1);return;}if((g_fnhook[0x36919c>>5]>>( (0x36919c>>2)&7))&1)if(fnhook_enter(c,0x36919c))return;body1(c);}
static void body0(Cpu*c){
 body_calls++;event(2);c->r[0]+=3;c->r[2]^=0x12345678u;c->vfp[0]^=0x55aa;
 if(nested)wrapper1(c);c->pc=c->r[14];
}
static void wrapper0(Cpu*c){if(g_native_bridge_active[0]){mhgu_native_entry(c,0,body0);return;}if((g_fnhook[0x5de064>>5]>>((0x5de064>>2)&7))&1)if(fnhook_enter(c,0x5de064))return;body0(c);}
static void body2(Cpu*c){body_calls++;event(6);c->r[0]+=17;c->pc=c->r[14];}
static void wrapper2(Cpu*c){if(g_native_bridge_active[25]){mhgu_native_entry(c,25,body2);return;}if((g_fnhook[0x4f7f38>>5]>>((0x4f7f38>>2)&7))&1)if(fnhook_enter(c,0x4f7f38))return;body2(c);}
static void adapter0(Cpu*c){
 callback_calls++;event(1);c->r[0]+=2;
 if(copy_query){Cpu q=*c;if(native_bridge_original(&q,0x5de064))__builtin_trap();fnhook_call_original(&q,0x5de064);c->r[5]=q.r[0];}
 if(early)return;
 fnhook_call_next(c,0x5de064);event(3);c->r[0]*=2;
}
static void adapter1(Cpu*c){callback_calls++;event(5);if(early)return;fnhook_call_original(c,0x36919c);c->r[0]+=13;}
static void adapter2(Cpu*c){callback_calls++;event(7);fnhook_call_original(c,0x4f7f38);c->r[0]+=19;}
static uint32_t mod_addr;
static void mod(Cpu*c){event(8);c->r[0]+=23;fnhook_call_original(c,mod_addr);c->r[0]+=29;}
static void outer_mod(Cpu*c){event(9);fnhook_call_next(c,mod_addr);c->r[0]+=31;}
static uint32_t addresses[72695];static GuestFn functions[72695];
static void reset(bool cap){
 capability=cap;memset(hooks,0,sizeof hooks);nhooks=0;host_count=0;
 memset(bindings,0,sizeof bindings);memset(g_native_bridge_active,0,sizeof g_native_bridge_active);memset(g_fnhook,0,sizeof g_fnhook);
 addresses[0]=0x36919c;functions[0]=wrapper1;addresses[1]=0x4f7f38;functions[1]=wrapper2;addresses[2]=0x5de064;functions[2]=wrapper0;
 for(unsigned i=3;i<72695;i++){addresses[i]=0x1000000u+4*i;functions[i]=body0;}
 tables[0]=(FnTable){addresses,functions,72695,addresses[0],addresses[72694]};tables[1]=(FnTable){0};
 // Dummy hooks make misses exercise the real linear registry lookup.
 for(unsigned i=0;i<32;i++)bind_hook(0x10000+4*i,0,false);
 native_bridge_bind(0x5de064,"pad",adapter0,true);
 native_bridge_bind(0x36919c,"combat",adapter1,false);
 native_bridge_bind(0x4f7f38,"item",adapter2,false);
 lookup_calls=dispatch_calls=body_calls=callback_calls=profiler_hits=0;
 events=0;nested=copy_query=early=false;interpreted_address=0;g_fnprof=0;
}
static void init_cpu(Cpu*c){memset(c,0,sizeof *c);for(unsigned i=0;i<16;i++)c->r[i]=i+1;c->r[14]=0x12345678;for(unsigned i=0;i<64;i++)c->vfp[i]=i*12345;}
static void scenario(Cpu*c,unsigned which){
 if(which==1)nested=true;
 if(which==2)copy_query=true;
 if(which==3)early=true;
 if(which==4){mod_addr=0x5de064;fnhook_set(mod_addr,hle_register("mod",mod));}
 if(which==5){mod_addr=0x36919c;fnhook_set(mod_addr,hle_register("mod",mod));}
 if(which==6){mod_addr=0x5de064;fnhook_set_outer(mod_addr,hle_register("outer",outer_mod));}
 if(which==7){mod_addr=0x5de064;fnhook_set(mod_addr,hle_register("mod",mod));fnhook_set_outer(mod_addr,hle_register("outer",outer_mod));}
 if(which==8)interpreted_address=0x5de064;
 if(which==9)g_fnprof=1;
 if(which==10)set_hook_bypass(c,0x5de064);
 if(which==11){wrapper2(c);return;}
 if(which==12){early=true;wrapper1(c);return;}
 if(which==13){mod_addr=0x4f7f38;fnhook_set(mod_addr,hle_register("mod",mod));wrapper2(c);return;}
 if(which==5){wrapper1(c);return;}
 wrapper0(c);
}
int run_tests(void){
 for(unsigned test=0;test<14;test++){
  Cpu old,new;uint64_t old_events;unsigned old_body,old_cb;init_cpu(&old);new=old;
  reset(false);scenario(&old,test);old_events=events;old_body=body_calls;old_cb=callback_calls;
  reset(true);scenario(&new,test);
  if(memcmp(&old,&new,sizeof old))return 100+test;
  if(events!=old_events||body_calls!=old_body||callback_calls!=old_cb)return 200+test;
 }
 reset(true);Cpu c;init_cpu(&c);
 for(unsigned i=0;i<10000;i++)wrapper0(&c);
 if(lookup_calls||dispatch_calls||callback_calls!=10000||body_calls!=10000)return 300;
 return 0;
}
uint32_t benchmark(unsigned cap,unsigned iterations){reset(cap!=0);Cpu c;init_cpu(&c);for(unsigned i=0;i<iterations;i++)wrapper0(&c);return c.r[0]^c.r[2];}
uint32_t benchmark_group(unsigned cap,unsigned group,unsigned iterations){reset(cap!=0);Cpu c;init_cpu(&c);for(unsigned i=0;i<iterations;i++){if(group==0)wrapper0(&c);else if(group==1)wrapper1(&c);else wrapper2(&c);}return c.r[0]^c.r[2];}
unsigned lookups(void){return lookup_calls;}
unsigned dispatches(void){return dispatch_calls;}
''')
(OUT/'test.c').write_text('\n'.join(parts))
tool = ROOT.parent / 'ndk/android-ndk-r26d/toolchains/llvm/prebuilt/windows-x86_64/bin'
subprocess.run([str(tool/'clang.exe'),'--target=wasm32','-O2','-ffreestanding','-c',str(OUT/'test.c'),'-o',str(OUT/'test.o')],check=True)
subprocess.run([str(tool/'ld.lld.exe'),'-flavor','wasm','--no-entry','--export=run_tests','--export=benchmark',
                '--export=benchmark_group','--export=lookups','--export=dispatches',str(OUT/'test.o'),'-o',str(OUT/'test.wasm')],check=True)
(OUT/'run.cjs').write_text('''const fs=require('fs');
WebAssembly.instantiate(fs.readFileSync(__dirname+'/test.wasm')).then(({instance})=>{
const e=instance.exports;const result=e.run_tests();if(result)throw new Error('routing regression '+result);
e.benchmark(0,20000);e.benchmark(1,20000);const samples=[];
for(let group=0;group<3;group++){e.benchmark_group(0,group,20000);e.benchmark_group(1,group,20000);
for(let i=0;i<8;i++){for(const cap of (i%2?[1,0]:[0,1])){
const start=process.hrtime.bigint();const checksum=e.benchmark_group(cap,group,100000);
samples.push({group,cap,milliseconds:Number(process.hrtime.bigint()-start)/1e6,checksum,lookups:e.lookups(),dispatches:e.dispatches()});}}}
console.log(JSON.stringify({routingScenarios:14,continuationCalls:10000,samples},null,2));
}).catch(err=>{console.error(err);process.exitCode=1;});
''')
node = Path.home()/'.cache/codex-runtimes/codex-primary-runtime/dependencies/node/bin/node.exe'
completed = subprocess.run([str(node),str(OUT/'run.cjs')],capture_output=True,text=True)
print(completed.stdout,completed.stderr)
if completed.returncode: raise SystemExit(completed.returncode)
(OUT/'results.json').write_text(completed.stdout)
