from pathlib import Path
import os,subprocess,json
root=Path(__file__).resolve().parents[1];out=root.parent/'build/forge-touch-tests';out.mkdir(parents=True,exist_ok=True)
touch=(root/'runtime/touch.cpp').read_text('utf8');forge=(root/'runtime/forge.c').read_text('utf8');overlay=(root/'runtime/overlay.cpp').read_text('utf8');host=(root/'runtime/host_input.c').read_text('utf8')
def function(s,marker):
 a=s.index(marker);b=s.index('{',a);depth=1;i=b+1
 while depth:
  depth+=(s[i]=='{')-(s[i]=='}');i+=1
 return s[a:i]
primary=touch[touch.index('static std::mutex primary525_lock;'):touch.index('extern "C" bool departure_shape571(')]
reset=function(overlay,'extern "C" void overlay_mod_touch_reset(')
raw=overlay[overlay.index('    case SDL_EVENT_FINGER_DOWN:'):overlay.index('    case SDL_EVENT_MOUSE_MOTION:',overlay.index('    case SDL_EVENT_FINGER_DOWN:'))]
source=r"""
#include <cassert>
#include <cmath>
#include <cfloat>
#include <cstdio>
#include <mutex>
#include <vector>
#include "primary_touch525.h"
enum {SDL_EVENT_FINGER_DOWN=1,SDL_EVENT_FINGER_MOTION,SDL_EVENT_FINGER_UP,SDL_EVENT_FINGER_CANCELED,SDL_EVENT_WINDOW_FOCUS_LOST,SDL_EVENT_WILL_ENTER_BACKGROUND};
struct SDL_Event {int type;struct {int64_t touchID=1,fingerID=1;float x=0,y=0;} tfinger;};
struct SDL_Window{};static SDL_Window window;
static int ww=3168,wh=1440,pw=3168,ph=1440;
bool SDL_GetWindowSize(SDL_Window*,int*w,int*h){*w=ww;*h=wh;return true;}
bool SDL_GetWindowSizeInPixels(SDL_Window*,int*w,int*h){*w=pw;*h=ph;return true;}
SDL_Window*ui_window(){return &window;}
static float g_render_aspect=2.2f,g_ui_anchor_aspect=16.f/9;
struct Ev {enum {POS,BUTTON}kind;bool touch,down;int button;float x,y;};
static std::mutex g_in_lock;
static std::vector<Ev> g_in;
static PrimaryTouch525 mod_touch525;
constexpr int ImGuiMouseButton_Left=0;
static bool free_mode;
bool host_input_mouse_free(){return free_mode;}
"""+primary+function(forge,'static bool window_to_screen(')+function(forge,'static bool finger_touch525(')+reset+r"""
bool route(const SDL_Event*e){SDL_Window*w=ui_window();Ev v={};switch(e->type){
"""+raw+r"""
default:return false;}}
void event(int type,float u,float v,int64_t id=1,int64_t dev=1){
 SDL_Event e{};e.type=type;e.tfinger={dev,id,u,v};record_primary525(&e);route(&e);
}
bool near(float a,float b){return fabsf(a-b)<1.01f;}
int main(){
 float x=0,y=0;
 event(SDL_EVENT_FINGER_DOWN,.5f,.5f);assert(finger_touch525(&x,&y)&&x==640&&y==360);
 assert(g_in.empty()); // passive observation does not claim input
 event(SDL_EVENT_FINGER_DOWN,.1f,.2f,2);assert(finger_touch525(&x,&y)&&x==640);
 event(SDL_EVENT_FINGER_MOTION,.8f,.2f,2);assert(finger_touch525(&x,&y)&&x==640);
 event(SDL_EVENT_FINGER_UP,.8f,.2f,2);assert(finger_touch525(&x,&y)&&x==640);
 event(SDL_EVENT_FINGER_UP,.5f,.5f);assert(!finger_touch525(&x,&y));
 event(SDL_EVENT_FINGER_DOWN,.5f,.5f);event(SDL_EVENT_FINGER_UP,.5f,.5f);
 assert(finger_touch525(&x,&y));assert(!finger_touch525(&x,&y));
 event(SDL_EVENT_FINGER_DOWN,.5f,.5f);event(SDL_EVENT_FINGER_CANCELED,.5f,.5f);assert(!finger_touch525(&x,&y));
 event(SDL_EVENT_FINGER_DOWN,.5f,.5f);event(SDL_EVENT_WINDOW_FOCUS_LOST,0,0);assert(!finger_touch525(&x,&y));
 event(SDL_EVENT_FINGER_DOWN,.5f,.5f);event(SDL_EVENT_WILL_ENTER_BACKGROUND,0,0);assert(!finger_touch525(&x,&y));
 for(float aspect:{4.f/3,16.f/9,2.2f,2.4f})for(float anchor:{4.f/3,16.f/9,2.4f}){
  g_render_aspect=aspect;g_ui_anchor_aspect=anchor;
  for(int width:{1280,1920,3168}){
   ww=width;wh=1440;event(SDL_EVENT_FINGER_DOWN,.5f,.5f);
   assert(finger_touch525(&x,&y)&&near(x,640)&&near(y,360));event(SDL_EVENT_FINGER_UP,.5f,.5f);
  }
 }
 ww=1920;wh=1080;pw=3840;ph=2160;free_mode=true;overlay_mod_touch_reset();g_in.clear();
 event(SDL_EVENT_FINGER_DOWN,.25f,.5f);assert(g_in.size()==1&&g_in[0].kind==Ev::BUTTON&&g_in[0].down&&g_in[0].touch);
 assert(g_in[0].x==960&&g_in[0].y==1080);
 event(SDL_EVENT_FINGER_DOWN,.9f,.9f,2);event(SDL_EVENT_FINGER_UP,.9f,.9f,2);assert(g_in.size()==1);
 event(SDL_EVENT_FINGER_MOTION,.5f,.75f);assert(g_in.back().kind==Ev::POS&&g_in.back().x==1920&&g_in.back().y==1620);
 event(SDL_EVENT_FINGER_UP,.5f,.75f);assert(!g_in.back().down&&g_in.back().kind==Ev::BUTTON);
 event(SDL_EVENT_FINGER_DOWN,.25f,.5f);overlay_mod_touch_reset();assert(!g_in.back().down&&!mod_touch525.down);
 free_mode=false;g_in.clear();event(SDL_EVENT_FINGER_UP,.25f,.5f);assert(g_in.empty());
 free_mode=true;event(SDL_EVENT_FINGER_DOWN,.25f,.5f);event(SDL_EVENT_FINGER_CANCELED,.25f,.5f);assert(!g_in.back().down);
 puts("PASS: passive primary finger, quick tap, multitouch IDs, cancel/background, 36 canvas mappings, HiDPI ImGui press/drag/release, ownership reset");
}
"""
(out/'test.cpp').write_text(source,'utf8')
# Check the actual ingress and polling paths, not a replacement of every overlay condition.
assert touch.index('record_primary525(e);')<touch.index('if (e->type != SDL_EVENT_FINGER_DOWN',touch.index('extern "C" bool touch_event'))
assert 'if(host_input_mouse_free()){\n        reset_touch_input(s);\n        return false;' in touch
assert 'if ((touch_loading_active() && !prompt_active529()) || host_input_mouse_free()) {\n        const bool restoreR566=s.toggleR566 && s.in_quest && !host_input_mouse_free() && !typing;\n        const bool restoreZL570=s.toggleZL570 && s.in_quest && !host_input_mouse_free() && !typing;\n        if (!host_input_mouse_free() && !typing && zoneStick557(s)) zoneInput557(s,lx,ly);\n        else reset_touch_input(s);' in touch
assert 'overlay_mod_touch_reset();' in function(host,'void host_input_set_mouse_free(')
assert 'finger_touch525(&touch_x, &touch_y) || mouse_touch(&touch_x, &touch_y)' in forge
assert 'e->motion.which==SDL_TOUCH_MOUSEID' in overlay and 'e->button.which==SDL_TOUCH_MOUSEID' in overlay
vc=r'C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat'
p=subprocess.run(f'call "{vc}" >nul && set',shell=True,capture_output=True,text=True,check=True);env=os.environ.copy()
for line in p.stdout.splitlines():
 k,sep,v=line.partition('=')
 if sep:env[k]=v
env['TEMP']=env['TMP']=str(out)
compiler=Path(next(v for k,v in env.items() if k.lower()=='vctoolsinstalldir'))/'bin/Hostx64/x64/cl.exe'
p=subprocess.run([str(compiler),'/nologo','/std:c++17','/EHsc','/I'+str(root/'runtime'),str(out/'test.cpp'),'/Fe'+str(out/'test.exe'),'/Fo'+str(out/'test.obj')],env=env,capture_output=True)
(out/'compile.log').write_bytes(p.stdout+p.stderr)
if p.returncode:print((p.stdout+p.stderr).decode(errors='replace'))
p.check_returncode();p=subprocess.run([str(out/'test.exe')],capture_output=True)
(out/'result.log').write_bytes(p.stdout+p.stderr);print((p.stdout+p.stderr).decode(errors='replace'));p.check_returncode()
