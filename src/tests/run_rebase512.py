from pathlib import Path
import os, subprocess, json, hashlib

root=Path(__file__).resolve().parents[1]
out=root.parent/'build/rebase-tests'
out.mkdir(parents=True,exist_ok=True)
def function(text,signature):
    start=text.index(signature);pos=text.index('{',start);end=pos+1;depth=1
    while depth:
        depth+=(text[end]=='{')-(text[end]=='}');end+=1
    return text[start:end]
touch=(root/'runtime/touch.cpp').read_text('utf8')
hub=(root/'runtime/hle/hubak.c').read_text('utf8')
menu=(root/'runtime/hle/menuptr.c').read_text('utf8')
guide=touch[touch.index('struct Guide512'):touch.index('static std::atomic<uint64_t> skip507')]
guide=guide.replace(function(guide,'static bool outside_menu518('),'')
pad=function(hub,'static void pad_update(Cpu *c)')
source=r'''
#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <mutex>
#include "village_touch512.h"
enum {BTN_A,BTN_B,BTN_X,BTN_Y,BTN_LSTICK,BTN_RSTICK,BTN_L,BTN_R,BTN_ZL,BTN_ZR};
constexpr uint64_t MS=1000000;
static uint64_t clock_ns=1000000000;
uint64_t plat_now_ns(){return clock_ns;}
static float g_render_aspect=16.f/9;
''' + guide + r'''
struct Cpu {uint32_t r[16];};
static unsigned char mem[0x8000];
#define LD32(a) (*(uint32_t *)(mem+(a)))
#define ST32(a,v) (LD32(a)=(v))
#define LD8(a) mem[(a)]
#define PAD_HELD 0x6bf4
#define PAD_PRESSED 0x6bfc
#define PAD_REPEAT 0x6c34
#define SC_EDITING 0x32c
#define FN_PAD_UPDATE 0x5ddf1c
#define B_A 0x2000
#define LOG(...) ((void)0)
#define atomic_load(p) (*(p))
#define atomic_exchange(p,v) exchange(p,v)
template<class T> T exchange(T *p,T v){T old=*p;*p=v;return old;}
static int touch510_turn,touch510_edit;
static uint64_t touch510_seen;
static struct {bool on,press;uint64_t seen_ns;uint32_t screen;} g;
static void fnhook_call_next(Cpu *,uint32_t){}
''' + pad + r'''
#define atomic_store(p,v) (*(p)=(v))
#define CALL_QUEST_RANK 1
#define CALL_QUEST_STARS 2
#define CALL_QUEST_LIST 3
static uint64_t q428_list,q428_counter,q428_prompt,q432_pick;
''' + function(menu,'static void q432_seen(') + r'''
int main(){
    assert(!outside518(0x92e478,500,160)&&outside518(0x92e478,100,450));
    assert(!outside518(0x8e563c,520,370)&&outside518(0x8e563c,710,400));
    assert(!outside518(0,362,669)&&outside518(0,630,669));
    const int screens[][2]={{3168,1440},{2400,1080},{1920,1080},{2560,1600},{2048,1536},{2340,1080},{1366,768}};
    const int scales[]={25,33,50,67,75,90,100};
    for(auto &screen:screens)for(int percent:scales){
        float w=screen[0],h=screen[1],aspect=w/h,t[4];
        unsigned rw=roundf(w*percent/100),rh=roundf(h*percent/100);
        assert(village_target517(rw,rh,1,rh,rw,rh));
        assert(village_target517(rw,rh,1,1080,rw,rh));
        assert(!village_target517(64,64,1,rh,rw,rh));
        meal_map519(aspect,t);
        assert(t[1]>=-.001 && 1280*t[0]+t[1]<=1280.001 && 470*t[2]+t[3]<600);
        for(float x=18;x<1260;x+=17){
            float q[16]={};q[12]=x;q[13]=100;apply519(q,t);
            assert(fabsf((q[12]-t[1])/t[0]-x)<.001);
        }
        dialogue518(aspect,t);
        for(int target=0;target<2;target++){
            float x=(t[0]*(362+target*140)+t[1])*w/1280;
            float y=(t[2]*680+t[3])*h/720;
            assert(choice_hit522(x,y,w,h,aspect)==target);
            assert(choice_hit522(w*.5f,h*.5f,w,h,aspect)==-1);
        }
        assert(fabsf(312*t[0]+t[1]-640)<.001 && fabsf(650*t[2]+t[3]-360)<.001);
        village_map517(aspect,true,t);
        for(int panel=1;panel<=2;panel++){
            float x=panel==1?802:698,y=panel==1?227:268;
            float px=(x*t[0]+t[1])*rw/1280,py=(y*t[2]+t[3])*rh/720;
            assert(count_hit520(panel,(roundf(px)*1280/rw-t[1])/t[0],(roundf(py)*720/rh-t[3])/t[2]));
        }
        for(int row=0;row<8;row++){
            float x=row?960:480,y=55+row*68;
            float box[16]={},label[16]={};
            box[12]=x;box[13]=y;box[14]=97;
            label[12]=x+12;label[13]=y+8;label[14]=101;
            assert(village_panel_piece517(box)&&village_panel_piece517(label));
            village_canvas512(box,aspect,true);village_canvas512(label,aspect,true);
            assert(fabsf(label[12]-box[12]-12*t[0])<.001f);
            assert(fabsf(label[13]-box[13]-8*t[2])<.001f);
            float gx,gy;
            village_point512(roundf(label[12]*rw/1280)*w/rw,roundf(label[13]*rh/720)*h/rh,w,h,aspect,&gx,&gy);
            assert(fabsf(1280+(gx-1280)/1.25f-x-12)<2.1f && fabsf(gy/1.25f-y-8)<2.1f);
        }
    }
    puts("PASS: 49 display/target combinations, 392 panel and label pairs");
    const float ratios[]={16.f/9,22.f/9,16.f/10,4.f/3};
    for(float a:ratios){
        g_render_aspect=a;float w=720*a,h=720;
        clock_ns+=300*MS;
        touch_left_guide516(25,BTN_A);touch_left_guide516(67,BTN_B);
        touch_left_guide516(109,BTN_L);touch_left_guide516(109,BTN_R);
        float lx[4]={32,32,53,75},ly[4]={37,79,121,121};
        int expected[4]={BTN_A,BTN_B,BTN_L,BTN_R};
        for(int i=0;i<4;i++){
            float q[16]={};q[12]=lx[i];q[13]=ly[i];float left[4];left_map519(a,left);apply519(q,left);
            assert(left_guide_hit516(q[12]/1280*w,q[13]/720*h,w,h)==expected[i]);
        }
        assert(left_guide_hit516(w*.5f,h*.5f,w,h)==-1);
        float frame[16]={},label[16]={};
        frame[0]=200;frame[5]=17;frame[12]=872;frame[13]=102;
        label[0]=100;label[5]=12;label[12]=900;label[13]=110;
        village_canvas512(frame,a,true);village_canvas512(label,a,true);
        float msx=fminf(1,(16.f/9)/a),msy=fminf(1,a/(16.f/9));
        assert(fabsf(label[12]-frame[12]-28*1.25f*msx)<.001f);
        assert(fabsf(label[13]-frame[13]-8*1.25f*msy)<.001f);
        assert(fabsf(frame[0]-250*msx)<.001f && fabsf(label[0]-125*msx)<.001f);
        clock_ns+=300*MS;
        const int buttons[]={BTN_ZL,BTN_X,BTN_Y};
        for(int row=0;row<3;row++){
            float y=27+42*row;touch_guide512(y,buttons[row]);
            float q[16]={};q[0]=100;q[5]=20;q[12]=1050;q[13]=y;
            village_canvas512(q,a,true);
            float sx=fminf(1,(16.f/9)/a),sy=fminf(1,a/(16.f/9));
            assert(fabsf(q[0]-125*sx)<.001f && fabsf(q[5]-25*sy)<.001f);
            assert(guide_hit512(q[12]/1280*w,q[13]/720*h,w,h)==buttons[row]);
        }
        clock_ns+=300*MS;touch_guide512(27,BTN_L);touch_guide512(69,BTN_Y);
        assert(guide_info512());
        float gx,gy;
        float q[16]={};q[12]=600;q[13]=350;village_canvas512(q,a,false);
        village_point512(q[12]/1280*w,q[13]/720*h,w,h,a,&gx,&gy);
        assert(fabsf(gx-600)<.001f && fabsf(gy-350)<.001f);
        assert(!info_outside512(q[12]/1280*w,q[13]/720*h,w,h));
        assert(info_outside512(w*.1f,h*.4f,w,h));
        clock_ns+=300*MS;
        const int online[]={BTN_ZL,BTN_L,BTN_X,BTN_Y};
        for(int row=0;row<4;row++){
            float q[16]={};q[12]=1050;q[13]=27+42*row;
            touch_guide512(q[13],online[row]);village_canvas512(q,a,true);
            assert(guide_hit512(q[12]/1280*w,q[13]/720*h,w,h)==online[row]);
        }
    }
    for(int row=0;row<10;row++)assert(village_hub_hit512(1100,119+36*row,0)==row);
    assert(village_hub_hit512(1140,500,0)==-2);
    Cpu cpu={};g.screen=0x100;touch510_seen=clock_ns;touch510_edit=1;
    touch510_turn=1;pad_update(&cpu);
    assert((LD32(PAD_HELD)&0xf0)==0x20 && (LD32(PAD_PRESSED)&0xf0)==0x20 && (LD32(PAD_REPEAT)&0xf0)==0x20);
    memset(mem,0,sizeof mem);touch510_turn=-1;pad_update(&cpu);
    assert((LD32(PAD_HELD)&0xf0)==0x80 && (LD32(PAD_PRESSED)&0xf0)==0x80 && (LD32(PAD_REPEAT)&0xf0)==0x80);
    q432_seen(0x904974,clock_ns,true);assert(!q428_prompt);
    q432_seen(CALL_QUEST_LIST,clock_ns,false);
    q432_seen(0x904974,clock_ns+1000000,true);assert(q428_prompt);
    puts("PASS: 1.25x guides and native glyph hits at four screen ratios");
    puts("PASS: dynamic L/Y info controls and inside/outside classification");
    puts("PASS: all ten rows plus separate Create Hub action");
    puts("PASS: real pad hook delivers LEFT/RIGHT while editing");
    puts("PASS: village dialog is not classified as a quest popup");
    puts("PASS: left A/B and separate L/R guide hits at four screen ratios");
    puts("PASS: menu frame and label retain the same enlarged transform and relative position");
}
'''
start=touch.index('if(!f->done && e->type==SDL_EVENT_FINGER_MOTION')
gesture=touch[start:touch.index('\n            if(e->type==SDL_EVENT_FINGER_UP',start)]
fixture=r'''
enum {SDL_EVENT_FINGER_MOTION=1};
struct Event514 {int type;};
struct Finger514 {bool done;float swipe,x0,y0;};
struct State514 {float h;};
static int hub_target509,turns514;
static bool hubak_touch510(int *p,int *r,int *e){*p=0;*r=0;*e=1;return true;}
static void hubak_page510(int){turns514++;}
static void motion514(Finger514 *f,float x,float y){
    Event514 event={SDL_EVENT_FINGER_MOTION};Event514 *e=&event;
    State514 s={720};int page,row,editing;
''' + gesture + r'''
}
static void test514(){
    Finger514 finger={false,100,100,100};turns514=0;
    motion514(&finger,105,100);assert(turns514==0);
    motion514(&finger,140,100);assert(turns514==1);
    motion514(&finger,250,100);motion514(&finger,30,100);assert(turns514==1);
    finger={false,100,100,100};motion514(&finger,60,100);assert(turns514==2);
    puts("PASS: one swipe produces one step despite continued movement or reversal; new finger can step again");
}
'''
rows518=menu[menu.index('    {.lr=0x92e478'):menu.index('    {.lr=0x88f3b0')]
import re
rows518=re.sub(r'\.\w+=','',rows518)
hit518=menu[menu.index('    if(menuptr_dialogue518())',menu.index('int menuptr_hit(')):menu.index('    if(c.lr==0x9a4bec && x>=28')]
fixture+=r"""
static uint64_t stubTime520=1000000000, g_town_ns=1000000000;
static bool hunt520=false,open520=false;
static bool saving538;
static bool prompt_window_visible537(){return saving538;}
static bool prompt_active529(){return false;}
static int visible_choice522(){return -1;}
static bool presence_in_quest(){return hunt520;}
static bool menuptr_open(){return open520;}
static bool menuptr_cursor_ran(uint64_t){return false;}
static bool menuptr_quantity476(){return false;}
static int quest428_mode(){return 0;}
static bool menuptr_dialogue518(){return false;}
""" + function(touch,'static bool town_hidden520(').replace('plat_now_ns()','stubTime520') + r"""
static void transition520(){
    assert(town_hidden520());stubTime520+=700*MS;open520=true;assert(town_hidden520());
    open520=false;stubTime520+=120*MS;assert(town_hidden520());
    hunt520=true;assert(!town_hidden520());hunt520=false;stubTime520+=500*MS;assert(!town_hidden520());
    saving538=true;assert(town_hidden520());saving538=false;
    stubTime520+=11000*MS;assert(town_hidden520());
    stubTime520+=5000*MS;assert(!town_hidden520());
    puts("PASS: transition gap stays hidden, quest and timeout release");
}
"""
fixture+=r'''
struct Finger {float swipe_y;int simple_mode;bool moved;};
''' + function(touch,'static void quantity476_motion(') + r'''
struct MenuGeom {unsigned lr;float x,y,w,h,dy;int cols;bool builtin;};
static MenuGeom builtin[]={
''' + rows518 + r'''
};
enum {MENUPTR_NONE=-1,MENUPTR_PAGE_LEFT=-2,MENUPTR_PAGE_RIGHT=-3};
struct Cursor518{unsigned lr;int cells,pages;};
static int hitTest518(Cursor518 c,float x,float y){
    auto menuptr_dialogue518=[&](){return c.lr==0x931e84;};
''' +hit518+r'''
    return -1;
}
static void check518(){
    Finger f={220,0,false};
    quantity476_motion(f,218,720);assert(!f.moved);
    quantity476_motion(f,180,720);assert(f.moved && f.simple_mode==1);
    quantity476_motion(f,230,720);assert(f.simple_mode==-1);
    Cursor518 arena={0x8e563c,8,2},shop={0x92e478,8,10},choice={0x931e84,2,1};
    for(int i=0;i<8;i++){
        assert(hitTest518(arena,1050,221+i*42)==i);
        assert(hitTest518(arena,1050,242+i*42)==-1);
        assert(hitTest518(shop,1060,118+i*36)==i);
    }
    assert(choice_hit522(1713,795,3168,1440,2.2f)==0);
    assert(choice_hit522(2062,795,3168,1440,2.2f)==1);
    assert(choice_hit522(1030,1360,3168,1440,2.2f)==-2);
    puts("PASS: centered Yes/No and original screenshot coordinates");
    Cursor518 last={0x92e478,1,10};
    assert(hitTest518(last,1000,118)==0 && hitTest518(last,1000,250)==-1);
    assert(swipe_blank520(last.lr,last.pages,false,outside518(last.lr,1000,250)));
    assert(!swipe_blank520(last.lr,1,false,false) && !swipe_blank520(last.lr,10,true,false));
    assert(!swipe_blank520(last.lr,10,false,true));
    assert(count_hit520(1,803,227) && count_hit520(2,698,268));
    assert(!count_hit520(1,1000,227) && !count_hit520(2,1100,268));
    puts("PASS: last page blank swipe, modal guard, quantity hit bounds");
    Cursor518 sell={0x92ea4c,8,4},categories={0x8e46f0,3,1};
    for(int i=0;i<8;i++)assert(hitTest518(sell,1000,118+i*36)==i);
    for(int i=0;i<3;i++){
        assert(hitTest518(categories,1050,164+i*50)==i);
        assert(hitTest518(categories,1050,189+i*50)==-1);
    }
    assert(hitTest518(sell,1240,80)==-3);
    assert(hitTest518(arena,500,220)==-1 && hitTest518(shop,500,150)==-1);
    assert(hitTest518(arena,1160,164)==-2 && hitTest518(shop,1240,80)==-3);
    assert(hitTest518(choice,362,669)==0 && hitTest518(choice,502,669)==1);
    assert(hitTest518(choice,362,620)==-1);
    puts("PASS: quantity, arena gaps and rows, shop, arrows, dialogue");
}
'''
source=source.replace('int main(){',fixture+'\nint main(){transition520();check518();test514();')
assert '(hub_hidden514() || title_screen506() || town_touch504())' in touch
assert 'return hunter540() || town_hidden520() || results538() || connection538() || prompt_window_visible537() || saving533() || prompt_active529() || hub_hidden514() || title_screen506()' in touch
(out/'test.cpp').write_text(source,encoding='utf8')
vc=r'C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat'
p=subprocess.run(f'call "{vc}" >nul && set',shell=True,capture_output=True,text=True,check=True)
env=os.environ.copy()
for line in p.stdout.splitlines():
    k,sep,v=line.partition('=')
    if sep:env[k]=v
env['TEMP']=env['TMP']=str(out)
vcroot=next(v for k,v in env.items() if k.lower()=='vctoolsinstalldir')
compiler=Path(vcroot)/'bin/Hostx64/x64/cl.exe'
p=subprocess.run([str(compiler),'/nologo','/std:c++17','/EHsc','/I'+str(root/'runtime'),str(out/'test.cpp'),'/Fe'+str(out/'test.exe'),'/Fo'+str(out/'test.obj')],env=env,capture_output=True)
(out/'compile.log').write_bytes(p.stdout+p.stderr)
if p.returncode:print((p.stdout+p.stderr).decode(errors='replace'))
p.check_returncode()
p=subprocess.run([str(out/'test.exe')],capture_output=True)
(out/'result.log').write_bytes(p.stdout+p.stderr)
print((p.stdout+p.stderr).decode(errors='replace'))
p.check_returncode()
# Verify the create gesture's actual release path, not just its hit rectangle.
release=touch[touch.index('if(f->ctl==23)'):touch.index('if(f->ctl==22)')]
assert 'f->simple_mode==-2' in release and 'host_input_press("X",3)' in release
assert 'f->done=true' in release and 'hubak_page510' in release
record=dict(passed=True,device_tested=False,base='fix511',groups=6,
            source_sha256={n:hashlib.sha256((root/n).read_bytes()).hexdigest() for n in
                ['runtime/touch.cpp','runtime/hle/hubak.c','runtime/nvn/vulkan/exec.c','runtime/village_touch512.h']})
(out/'result.json').write_text(json.dumps(record,indent=2),encoding='utf8')
print('PASS: release sends native X; swipe has no duplicate release step')
