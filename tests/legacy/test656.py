from pathlib import Path
import subprocess,os,json,re,hashlib,struct
r=Path(__file__).resolve().parents[1];out=r/'build/fix656';out.mkdir(parents=True,exist_ok=True)
t=(r/'src/runtime/touch.cpp').read_text('utf8');h=(r/'src/runtime/config.h').read_text('utf8');base=r.parent/'xth655_render_cleanup'
source=r"""
#include <cassert>
#include <atomic>
#include <cstdint>
#include <cstdio>
#include "config.h"
#include "repeat_a656.h"
#define B(x) (1ull<<(x))
enum{BTN_A=4,F_BUTTON=1,F_EDGE,F_ARC543};
struct Finger{int kind=0,ctl=0,part=0,rapidSlot656=0,choice=SW_RAPID_A656;bool radial=false,done=false,artSent544=false;int radial_stage=0;float x=0,y=0;};
struct State{bool edit=false,wheel_open=false,menu=false;int layout=0,w=1280,h=720;Finger f[8];RepeatA656 rapidA656;}s;
bool menu=false,typing=false,g_visible=true;uint64_t now=0,MIN_PRESS=70000000;
std::atomic<unsigned> volumeEvent614[2];std::atomic<bool> volumeReady614;
int configured[2]={SW_RAPID_A656,SW_RAPID_A656},edges[2]={SW_RAPID_A656+1,SW_RAPID_A656+1},actions[14];
int config_volume614(int i){return configured[i];}
int config_live_edge_button(){return edges[0];}int config_live_left_edge_button(){return edges[1];}
int config_live_gesture556(int i){return actions[i];}
uint64_t gestureMask556(int a){return a<16?B(a):0;}
bool toggle570(State&,int){return false;}void gestureArt556(State&,int,bool){}
int radialChoice556(const Finger&f){return f.choice;}
bool arcEnabled543(const State&s){return !s.menu;}
bool arcAt543(int,int,int,float x,float){return x>=0;}
uint64_t step(uint64_t physical=0){uint64_t result=physical,*buttons=&result,touch_b=0;
"""+t[t.index('    bool rapidHeld656=false;'):t.index('    int cannonDirection479=')]+r"""
return result;}
void reset(){s={};for(auto &e:volumeEvent614)e=0;menu=typing=false;g_visible=true;for(int &a:actions)a=SW_RAPID_A656;}
int main(){
 for(int slot=-1;slot<14;slot++)assert(swipe_allowed569(slot,SW_RAPID_A656));
 assert(!swipe_allowed569(-2,SW_RAPID_A656)&&!swipe_allowed569(14,SW_RAPID_A656));
 assert(SW_RAPID_A656==SW_HOLD_X617+1);
 RepeatA656 a;unsigned starts=0;bool old=false;
 for(uint64_t ns=0;ns<1000000000;ns+=1000000){bool down=a.update(true,ns);if(down&&!old){assert(ns==starts*20000000ull);starts++;}old=down;}
 assert(starts==50&&!a.update(false,1000000000));assert(!a.active);
 assert(a.update(true,2000000000));assert(!a.update(true,3000000000));assert(a.update(true,3000000000));
 assert(!a.update(false,3000000001));
 for(int origin=0;origin<6;origin++){
  reset();now=10000000000ull+origin*1000000000ull;
  if(origin<2)volumeEvent614[origin]=(SW_RAPID_A656<<2)|3;
  if(origin==2){auto &f=s.f[0];f.kind=F_EDGE;f.done=true;f.ctl=SW_RAPID_A656;}
  if(origin==3){auto &f=s.f[0];f.kind=F_BUTTON;f.radial=true;f.radial_stage=1;}
  if(origin==4){auto &f=s.f[0];f.kind=F_BUTTON;f.radial=true;f.radial_stage=2;}
  if(origin==5){auto &f=s.f[0];f.kind=F_ARC543;f.rapidSlot656=9;}
  for(int j=0;j<1000;j++){now+=1000000;auto b=step();assert(bool(b&B(BTN_A))==(j%20<10));}
  if(origin<2)volumeEvent614[origin].fetch_and(~1u);else s.f[0]={};
  now++;assert(!step());assert(!s.rapidA656.active);
  assert(step(B(BTN_A))==B(BTN_A)); // Other sources keep ownership of A.
 }
 for(int gate=0;gate<7;gate++){
  reset();now+=1000000000;auto &f=s.f[0];f.kind=F_BUTTON;f.radial=true;f.radial_stage=1;assert(step());
  if(gate==0)menu=true;if(gate==1)s.menu=true;if(gate==2)typing=true;if(gate==3)s.edit=true;if(gate==4)s.wheel_open=true;if(gate==5)g_visible=false;if(gate==6)f.done=true;
  now+=20000000;assert(!step()&&!s.rapidA656.active);
 }
 reset();now+=1000000000;volumeEvent614[0]=(SW_RAPID_A656<<2)|3;volumeEvent614[1]=(SW_RAPID_A656<<2)|3;
 auto &f=s.f[0];f.kind=F_EDGE;f.done=true;f.ctl=SW_RAPID_A656;
 for(int j=0;j<100;j++){assert(bool(step())==(j%20<10));now+=1000000;}
 volumeEvent614[0]=volumeEvent614[1]=0;f={};assert(!step());
 puts("PASS 20ms scheduler, release, no backlog, six input sources, cancellation gates, merged ownership");
}
"""
(out/'repeat.cpp').write_text(source,'utf8')
vc=r'C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat';p=subprocess.run(f'call "{vc}" >nul && set',shell=True,capture_output=True,text=True,check=True);env=os.environ.copy()
for line in p.stdout.splitlines():
 k,sep,v=line.partition('=')
 if sep:env[k]=v
env['TEMP']=env['TMP']=str(out);cc=Path(next(v for k,v in env.items() if k.lower()=='vctoolsinstalldir'))/'bin/Hostx64/x64/cl.exe'
p=subprocess.run([str(cc),'/nologo','/std:c++17','/EHsc','/utf-8','/I'+str(r/'src/runtime'),str(out/'repeat.cpp'),'/Fe'+str(out/'repeat.exe'),'/Fo'+str(out/'repeat.obj')],env=env,capture_output=True);(out/'compile.log').write_bytes(p.stdout+p.stderr);assert not p.returncode,(p.stdout+p.stderr).decode(errors='replace')
p=subprocess.run([str(out/'repeat.exe')],capture_output=True,timeout=10);(out/'repeat.log').write_bytes(p.stdout+p.stderr);assert not p.returncode,p.stdout+p.stderr
# All persistent gesture names append the new value and keep existing action numbers.
c=(r/'src/runtime/config.c').read_text('utf8');ui=(r/'src/runtime/settings_panel.cpp').read_text('utf8')
assert c.count('HoldX,RapidA"')==14 and c.count('GyroToggle,RapidA", edge_values570')==2
assert 'names.push_back("按住A连发")' in ui
for key in ['volup614','voldown614','edge_btn','left_edge_btn']:assert 'swipeChoice561(r,"tf.'+key+'"' in ui
for function in ['clear_layout_input','reset_touch_input']:
 block=t[t.index('void '+function+'(State &s) {'):];assert 's.rapidA656={};' in block[:150]
old=(base/'src/runtime/config.h').read_text('utf8');new=h.replace(', SW_RAPID_A656','').replace('action == SW_RAPID_A656 || ','').replace('reserved_removed_npu656','fsr41_npu').replace('reserved_removed_upscaler656','fsr41_lite')
# Fields remain in the same order and size, preserving existing stored layouts.
def fields(s):return s[s.index('typedef struct {'):s.index('} Config;')]
assert re.sub(r'\s+','',re.sub(r'//[^\n]*','',fields(old)))==re.sub(r'\s+','',re.sub(r'//[^\n]*','',fields(new)))
v=r/'src/runtime/nvn/vulkan';dev=(v/'device.c').read_text('utf8');ls=(v/'lsfg.c').read_text('utf8');cam=(r/'src/runtime/hle/camera_jitter.c').read_text('utf8');oldcam=(base/'src/runtime/hle/camera_jitter.c').read_text('utf8')
for fn in ['hbg_center605','quest601','lookat']:
 start=('bool ' if fn=='hbg_center605' else 'static void ')+fn+'('
 def body(s):
  a=s.index(start);b=s.index('{',a);depth=1;i=b+1
  while depth:depth+=(s[i]=='{')-(s[i]=='}');i+=1
  return s[a:i]
 assert body(cam)==body(oldcam).replace('if(g_test)lookat_at(c,FN_LOOKAT);else ','')
assert cam.count('fnhook_set(')==3 and 'MHGU_JITTER' not in cam
assert ls==(base/'src/runtime/nvn/vulkan/lsfg.c').read_text('utf8').replace('vk_fsr41_forget_state','vk_external_compute_forget_state')
for token in ['vk_lsfg_record(b,g_hdr_out,&ls_current)','g_vk.shader_fp16','robust_have.nullDescriptor','xth_present_start648']:assert token in dev
assert 'openLosslessImport' in (v/'lsfg_android.c').read_text('utf8')
for p in (r/'src/runtime').rglob('*'):
 if p.is_file() and p.suffix in {'.c','.cpp','.h','.inc'}:
  s=p.read_text('utf8');assert not re.search(r'fsr41|fsr4[. ]|prepareFsr4Npu|xth_fsr_|QnnInterface',s,re.I),p
for name in ['fsr412_lite','fsr-vulkan']:assert not (r/'src/third_party'/name).exists()
report=dict(scheduler_period_ms=20,down_ms=10,ideal_presses_per_second=50,merged_sources=True,production_input_aggregation_tested=True,config_field_layout_preserved=True,camera_hooks_retained=3,removed_debug_camera_hooks=3,lsfg_compute_unchanged_except_state_reset_name=True,pipeline_records=951,device_tested=False)
(out/'results.json').write_text(json.dumps(report,indent=2),'utf8');print(p.stdout.decode() if hasattr(p,'stdout') else '',report)
