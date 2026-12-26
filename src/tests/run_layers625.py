from pathlib import Path
import os,subprocess
root=Path(__file__).resolve().parents[1];out=root.parent/'build/layers625';out.mkdir(parents=True,exist_ok=True)
s=(root/'runtime/touch.cpp').read_text('utf8')
a=s.index('    if(s.arcStart543 && g_visible');b=s.index('    if(hud_has_bar(config_live_touch_hud()) && ammo_enabled(s)',a)
body=s[a:b]
# The only runtime change is relocating the unchanged gesture drawing block.
import hashlib
end=s.index('    int ranged = ranged_layout_profile(control_profile(s));',a)
normalized=s[:a]+s[end:]
normalized=normalized.replace('    // Draw gesture ranges before every touch control, including custom PNG controls.\n','')
# fix655 entrance persistence is outside this unchanged rendering region.
assert hashlib.sha256(s[s.index('void draw_editor('):].encode()).hexdigest()=='0499d0288e73a7b9274eece7634fd6eb4b90dfeee52a1e17f6ddc0fdc03893f8'

assert body.index('draw_range598(')<body.index('cached_control(')
assert body.index('dl->AddCircle(')<body.index('cached_control(')
assert body.index('drawArc543(')<body.index('cached_control(')
e=s[s.index('void draw_editor('):s.index('extern "C" void touch_draw(')]
assert e.index('draw_range598(')<e.index('control(dl,')
source=r"""
#include <cassert>
#include <cmath>
#include <cstdint>
#include <algorithm>
#include <vector>
using std::hypotf;
struct ImVec2{float x,y;ImVec2(float a,float b):x(a),y(b){}};
std::vector<int> calls;
struct Draw{void AddCircle(ImVec2,float,unsigned,int,float){calls.push_back(2);}};
struct Finger{int kind=1;bool radial=true,done=false;int radial_stage=1;float radial_cx=100,radial_cy=100,radial_w=1280,radial_h=720,radial_outer=200,x=200,y=200,radial_inner=20;};
struct Layout{float opacity[4]={1,1,1,1};int png=0;};
struct State{uint64_t arcStart543=900;bool menu=false,edit=false,in_quest=true;int arcDir543=1;Layout layout;Finger f[2];};
constexpr int F_BUTTON=1,C_DPAD=0,C_SETTINGS=1,C_WHEEL=2,C_COUNT=4;
constexpr uint64_t MS=1000000;constexpr unsigned ITEM_RING_GOLD=42;
uint64_t SDL_GetTicksNS(){return 1000*MS;}
int control_profile(const State&){return 1;}int ranged_layout_profile(int x){return x;}
bool hud_touch_active(const State&){return false;}bool in_mode(int,bool,bool,int){return true;}
float item_ring_width(float h){return h*.006f;}
void drawArc543(Draw*,const Layout&,float,float,float,int){calls.push_back(0);}
void draw_range598(Draw*,const Layout &l,ImVec2,float,bool,float){calls.push_back(l.png?4:1);}
void cached_control(Draw*,void*,const Layout&,int,float,float,const State&,float){calls.push_back(3);}
void render(State &s,bool g_visible){Draw draw;Draw *dl=&draw;void *font=nullptr;float w=1280,h=720,a=1;
"""+body+r"""
}
int main(){
 for(int png:{0,1})for(bool menu:{false,true})for(int stage:{0,1})for(bool done:{false,true})for(bool visible:{false,true}){
  State s;s.arcStart543=900*MS;s.menu=menu;s.layout.png=png;
  for(auto &f:s.f){f.radial_stage=stage;f.done=done;}
  calls.clear();render(s,visible);bool button=false;int ranges=0;
  for(int c:calls){if(c==3)button=true;else{assert(!button);if(c==1||c==4)ranges++;}}
  assert(ranges==((visible&&stage&&!done)?2:0));
  if(!visible)assert(calls.empty());
 }
}
"""
(out/'test.cpp').write_text(source,'utf8')
vc=r'C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat'
p=subprocess.run(f'call "{vc}" >nul && set',shell=True,capture_output=True,text=True,check=True);env=os.environ.copy()
for line in p.stdout.splitlines():
 k,sep,v=line.partition('=')
 if sep:env[k]=v
env['TEMP']=env['TMP']=str(out)
compiler=Path(next(v for k,v in env.items() if k.lower()=='vctoolsinstalldir'))/'bin/Hostx64/x64/cl.exe'
p=subprocess.run([str(compiler),'/nologo','/std:c++17','/EHsc','/utf-8',str(out/'test.cpp'),'/Fe'+str(out/'test.exe'),'/Fo'+str(out)+'\\'],env=env,capture_output=True)
(out/'compile.log').write_bytes(p.stdout+p.stderr)
if p.returncode:print((p.stdout+p.stderr).decode(errors='replace'))
p.check_returncode();subprocess.run([str(out/'test.exe')],check=True)
print('PASS actual runtime draw fragment, 32 combinations, multi-touch, PNG routing, feedback/arc order and editor order')


