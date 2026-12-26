from pathlib import Path
import subprocess,os
root=Path(__file__).resolve().parents[1]
out=root.parent/'build/wheel564-tests';out.mkdir(exist_ok=True)
t=(root/'runtime/touch.cpp').read_text('utf8')

o=(root/'runtime/overlay.cpp').read_text('utf8')
b=(root/'runtime/hle/itembar.c').read_text('utf8')
source=r'''
#include <cmath>
#include <cstdint>
#include <cassert>
#include <cstdio>
enum {F_NONE,F_WHEEL,SDL_EVENT_FINGER_MOTION,SDL_EVENT_FINGER_UP,MS=1};
constexpr float PI=3.14159265f;
struct State {struct {int wheelPct565=100;} layout;int wheel_open=1,wheel_cat=0,detected_weapon=0,menu=0,wheel_binding=-1,h=1000,wheel_page[2]{},wheel_mode=0,wheel_tap=0;uint16_t wheel_items[2][3][8]{};} s;
struct Finger {int kind=F_WHEEL,part=-1,done=0,wheel_rotated=0,step_at=0,t0=0;float item_cx=0,item_cy=0,x0=0,y0=0,wheel_turn=0,wheel_angle=0;} finger;
struct Event{int type;};
int idout,modeout;
bool overlay_menu_open(){return false;}
void save_wheel(State&){} void se_switch_trigger(){} void tap_due(int){} int gesture_key(int,int){return 0;}
bool hudbar_prowler_copy(uint16_t*a,void*){a[0]=9;return true;}
void hudbar_prowler_use(int i,int id){idout=id;}
void submit_wheel_item(int id,int mode){idout=id;modeout=mode;}
bool move564(float x,float y,int type=SDL_EVENT_FINGER_UP){
Event ev{type}; auto e=&ev;auto f=&finger;int now=100;
'''+t[t.index('if (f->kind == F_WHEEL) {'):t.index('if(f->kind==F_AMMO_GESTURE)',t.index('if (f->kind == F_WHEEL) {'))]+'''
return false;}
int g_forge_open=1,g_settings_open,g_forge_over,ImGuiInputTextFlags_ReadOnly=1,ImGuiMouseButton_Left;
struct {int ActiveId=1,ActiveIdIsAlive=1;struct{int ID=1,Flags=0;}InputTextState;struct{bool WantTextInput=true;}PlatformImeData;}g;
bool kb;int clicks;
bool encyclopedia_visible(){return false;}namespace ImGui{bool IsMouseClicked(int){return true;}}
void textinput_forge_keyboard(bool v){kb=v;}void textinput_menu_reopen(){clicks++;}
void check(){
'''+o[o.index('const bool editForge564'):o.index('#endif',o.index('const bool editForge564'))]+'''
}
struct Cpu{uint32_t r[1];};
int hud,frames,nativeCalls,customCalls,g_seen_ns,HUNTER;
enum{HUD_WHEEL=2,VF_PROWLER_BAR=10,FN_PROWLER_BAR=90,FN_ITEM_BAR=99};
int config_live_touch_hud(){return hud;}bool hud_has_bar(int m){return m&1;}
bool sane(int p){return p!=0;}int LD32(int x){return x;}int weapon_hunter(){return 1;}
void mousecam_bow_charge_tick(Cpu*){}int plat_now_ns(){return 1;}
void custom_itembar_frame(Cpu*){customCalls++;}void fnhook_call_original(Cpu*,int){nativeCalls++;}
void reticle_lift_update(Cpu*,int){}void mousecam_lock_shot(){}void turn(Cpu*,int,int*){}
void hudbar_frame(Cpu*,int){frames++;}
'''+b[b.index('static void item_bar(Cpu *c) {'):b.index('static void prowler_bar(Cpu *c) {')]+'''
void reset(){finger=Finger{};s.wheel_open=1;idout=0;}
struct Contact{bool r;float x0=10,y0=20;};
bool scoped_r_control(Contact c){return c.r;}

int ranged=1;int weapon_ranged(int){return ranged;}
void verifyAim(bool enabled,bool isR,bool anchored){
 struct {struct {bool ranged_three565;}layout;bool in_quest=true,menu=false,edit=false;}s{{enabled}};
 Contact contact{isR};auto f=&contact;float x=150,y=250;
'''+t[t.index('    if(s.layout.ranged_three565'):t.index('    if (e->type == SDL_EVENT_FINGER_MOTION)',t.index('    if(s.layout.ranged_three565'))]+'''
 assert(x==(anchored?10:150)&&y==(anchored?20:250));
}
int main(){
 for(ranged=0;ranged<=2;ranged++){
 verifyAim(true,true,ranged!=0);verifyAim(true,false,false);verifyAim(false,true,false);
 }
Cpu c{{1}};for(hud=0;hud<4;hud++)item_bar(&c);assert(frames==1&&nativeCalls==2&&customCalls==2);
hud=2;c.r[0]=2;item_bar(&c);assert(frames==1);
for(int m=0;m<3;m++)for(int i=0;i<8;i++){
 reset();s.wheel_mode=m;s.wheel_items[0][0][i]=i+1;
 float a=(i-2)*PI/4;move564(150*cosf(a),150*sinf(a));assert(idout==i+1&&modeout==m);}
reset();s.layout.wheelPct565=200;move564(150,0);assert(!idout);reset();move564(210,0);assert(idout==3);reset();s.layout.wheelPct565=60;move564(70,0);assert(idout==3);s.layout.wheelPct565=100;
reset();move564(150,0,2);move564(0,0);assert(!idout);
reset();move564(150,0,2);move564(150,0,9);assert(!idout);
reset();move564(15,0);reset();move564(12,0);assert(s.wheel_mode==0);
reset();finger.done=1;finger.part=2;s.wheel_binding=2;move564(150,0);assert(!idout&&s.wheel_open);
reset();s.wheel_cat=1;s.detected_weapon=15;s.wheel_items[1][0][2]=9;move564(150,0);assert(idout==9);
check();check();assert(kb&&clicks==2);g.InputTextState.Flags=1;check();assert(!kb);
g.InputTextState.Flags=0;g.ActiveIdIsAlive=0;check();assert(!kb);g.ActiveIdIsAlive=1;g_forge_open=0;check();assert(!kb&&clicks==2);
puts("wheel and Forge OK");}
'''
(out/'test.cpp').write_text(source,'utf8')
vc=r'C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat'
p=subprocess.run(f'call "{vc}" >nul && set',shell=True,capture_output=True,text=True,check=True);env=os.environ.copy()
for line in p.stdout.splitlines():
 k,sep,v=line.partition('=')
 if sep:env[k]=v
env['TEMP']=env['TMP']=str(out)
compiler=Path(next(v for k,v in env.items() if k.lower()=='vctoolsinstalldir'))/'bin/Hostx64/x64/cl.exe'
p=subprocess.run([str(compiler),'/nologo','/std:c++17','/EHsc','/utf-8','/I'+str(root/'runtime'),str(out/'test.cpp'),'/Fe'+str(out/'test.exe'),'/Fo'+str(out/'test.obj')],env=env,capture_output=True)
(out/'compile.log').write_bytes(p.stdout+p.stderr)
if p.returncode:print((p.stdout+p.stderr).decode(errors='replace'))
p.check_returncode();p=subprocess.run([str(out/'test.exe')],capture_output=True)
(out/'result.log').write_bytes(p.stdout+p.stderr);print((p.stdout+p.stderr).decode(errors='replace'));p.check_returncode()



