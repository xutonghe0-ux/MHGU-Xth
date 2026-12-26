"""Exercise both production choice adapters and the hub/town input gate."""
from pathlib import Path
import os,subprocess,json,sys,struct
root=Path(__file__).resolve().parents[1]
out=root.parent/'build/choice-tests';out.mkdir(parents=True,exist_ok=True)
def fn(text,signature):
    start=text.index(signature);p=text.index('{',start);end=p+1;depth=1
    while depth:
        depth+=(text[end]=='{')-(text[end]=='}');end+=1
    return text[start:end]
menu=(root/'runtime/hle/menuptr.c').read_text('utf8')
touch=(root/'runtime/touch.cpp').read_text('utf8')
layout=menu[menu.index('typedef struct { uint32_t fn, row'):menu.index('static const Layout LIST')]
definitions=menu[menu.index('#define FN_CHOICE_UPDATE'):menu.index('static int page_of')]
code=r'''
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#define _Atomic
#define atomic_load(p) (*(p))
#define atomic_store(p,v) (*(p)=(v))
typedef struct {uint32_t r[16];} Cpu;
static uint64_t now=1000000000;
uint64_t plat_now_ns(){return now;}
''' + layout + definitions + r'''
static unsigned calls;
static uint32_t actual_fn,actual_lr,buttons;
static unsigned char selection;
static void cursor_update_as(Cpu *c,const Layout *layout){
    assert(layout->fixed==2 && layout->masks);
    actual_fn=layout->fn;actual_lr=c->r[14];buttons=c->r[1];calls++;
    if(buttons&c->r[2])selection=0;
    if(buttons&c->r[3])selection=1;
    c->r[0]=(buttons&0x2000)?selection+1:0;
}
uint64_t g_town_ns;
static void prompt_input529(Cpu*){}
''' + fn(menu,'static void choice_update(') + fn(menu,'static void choice_alt513(') + r'''
#define MS 1000000ull
static bool cursor518=false;
bool menuptr_cursor_ran(uint64_t){return cursor518;}
uint64_t menuptr_quantity476(){return 0;}
static bool hub_open=false,in_quest=false,menu_open=false;
bool hubak_touch510(int *p,int *r,int *e){*p=0;*r=0;*e=1;return hub_open;}
bool presence_in_quest(){return in_quest;}
bool menuptr_open(){return menu_open;}
int quest428_mode(){return 0;}
''' + fn(touch,'extern "C" bool town_touch504(') + r'''
#define atomic_exchange(p,v) exchange522(p,v)
#define atomic_fetch_add(p,v) (*(p)+=(v))
int exchange522(int *p,int v){int old=*p;*p=v;return old;}
uint64_t bottom520;
char keys522[16];int count522;
bool host_input_press(const char *name,unsigned){keys522[count522++]=name[0];return true;}
''' + menu[menu.index('static _Atomic int row522'):menu.index('static bool bottom_active520')] + r'''
int main(){
    for(unsigned engine=0;engine<2;engine++)for(unsigned selected=0;selected<2;selected++){
        Cpu c={};c.r[14]=engine?0x84be04:0x84bd18;c.r[2]=0x80;c.r[3]=0x20;
        c.r[1]=selected?0x20:0x80;
        (engine?choice_alt513:choice_update)(&c);
        assert(selection==selected && actual_fn==(engine?0x74fd94:0x74fbb0));
        c.r[1]=0x2000;(engine?choice_alt513:choice_update)(&c);
        assert(c.r[0]==selected+1 && actual_lr==(engine?0x84be04:0x84bd18));
        assert(menuptr_choice513());now+=200000000;assert(!menuptr_choice513());
    }
    g_town_ns=now;bottom520=now;choice_frame522(1);
    unsigned epoch=choice_epoch522();
    choose522(0,epoch);choice_frame522(1);
    assert(count522==1 && keys522[0]=='L');
    choice_frame522(0);choice_frame522(0);
    assert(count522==2 && keys522[1]=='A');
    choose522(1,epoch);assert(keys522[2]=='R');
    choice_frame522(-1);choice_frame522(1);choose522(0,epoch);
    assert(count522==3);
    choose522(0,choice_epoch522());now+=500000000;choice_frame522(0);
    assert(count522==4);
    puts("PASS: highlight-gated confirm, stale tap and timeout");
    g_town_ns=now;assert(town_touch504());hub_open=true;assert(!town_touch504());
    hub_open=false;cursor518=true;assert(!town_touch504());cursor518=false;choice513_seen=now;assert(!town_touch504());
    puts("PASS: original and previously missing choice hooks route Yes/No independently");
    puts("PASS: selection then confirmation yields native result 1/2");
    puts("PASS: choice visibility expires and cannot hold a stale dialog");
    puts("PASS: hub editor and dialog win over generic town input routing");
}
'''
(out/'test.cpp').write_text(code,'utf8')
vc=r'C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat'
p=subprocess.run(f'call "{vc}" >nul && set',shell=True,capture_output=True,text=True,check=True)
env=os.environ.copy()
for line in p.stdout.splitlines():
    k,sep,v=line.partition('=')
    if sep:env[k]=v
env['TEMP']=env['TMP']=str(out)
vctools=next(v for k,v in env.items() if k.lower()=='vctoolsinstalldir')
p=subprocess.run([str(Path(vctools)/'bin/Hostx64/x64/cl.exe'),'/nologo','/std:c++17','/EHsc',str(out/'test.cpp'),'/Fe'+str(out/'test.exe'),'/Fo'+str(out/'test.obj')],env=env,capture_output=True)
(out/'compile.log').write_bytes(p.stdout+p.stderr)
if p.returncode:print((p.stdout+p.stderr).decode(errors='replace'))
p.check_returncode()
p=subprocess.run([str(out/'test.exe')],capture_output=True)
(out/'result.log').write_bytes(p.stdout+p.stderr);print((p.stdout+p.stderr).decode(errors='replace'));p.check_returncode()
sys.path.insert(0,str(root/'tools'))
from nso import Nso
n=Nso(str(root.parents[1]/'exefs/main'));sites=[]
for off in range(n.text[0],sum(n.text),4):
    w=n.u32(off)
    if w>>24!=0xeb:continue
    imm=w&0xffffff
    if imm&(1<<23):imm-=1<<24
    target=0x200000+off+8+imm*4
    if target in (0x74fd94,0x74fbb0):sites.append(dict(caller=f'{0x200000+off+4:08x}',engine=f'{target:08x}'))
record=dict(passed=True,device_tested=False,call_sites=sites,
    original_calls=sum(s['engine']=='0074fbb0' for s in sites),
    additional_calls=sum(s['engine']=='0074fd94' for s in sites),
    limitation='Call-site audit and host adapter tests; individual in-game screens not exercised.')
(out/'result.json').write_text(json.dumps(record,indent=2),'utf8')
print('Choice call-site audit:',record['original_calls'],'original,',record['additional_calls'],'additional')

