from pathlib import Path
import os,subprocess
root=Path(__file__).resolve().parents[1]
out=root.parent/'build/clean570';out.mkdir(exist_ok=True)
rt=root/'runtime'
def block(s,a,b):
 i=s.index(a);return s[i:s.index(b,i)]
c=(rt/'cheats.c').read_text('utf8')
source=r"""
#include <cassert>
#include <cstdio>
#include <cstdint>
#include <cstring>
#include "modorder.h"
#define LOG(...) ((void)0)
#define __atomic_load_n(x,y) (*(x))
#define __atomic_store_n(x,y,z) (*(x)=(y))
struct Cheat{bool master,on,ran,stopping;const char *name;};
Cheat a{true,false,true},b{false,true,true};Cheat *cheats[]={&a,&b};
int count(){return 2;}
int undos,runs,g_present_count=1,cheats_mu;
void pthread_mutex_lock(int*){} void pthread_mutex_unlock(int*){}
void undo(Cheat*){undos++;}
void run(Cheat*){runs++;}
"""+block(c,'static int paused570;', 'static void run_all(void)')+block(c,'static void run_all(void)','\n}')+'\n}\n'+block(c,'void cheats_pause570','void cheats_rescan')+r"""
enum {NI_ADV_SIZE=618,NI_ADV=620,NI_NODE_MAX=102,NI_BSSID=0,ST_STATION=1,R_INVALID_STATE=1,R_CONNECT_NOT_FOUND=2,R_CONNECT_FAILURE=3};
uint16_t rd16(const uint8_t*p){return p[0]+256*p[1];}
int loaded,saved,notices,joins,nfound=1;bool saveOK=true,enabled=true,fail=false;
struct {int state=1;}L;
struct {uint8_t info[1024],bssid[6];}found[1];
bool config_live_clean_join570(){return enabled;}
int mods_loaded(const char**,int){return loaded;}
int mods_installed(ModEntry *m,int){m[0].on=m[1].on=true;return 2;}
bool mods_save_order(ModEntry *m,int n,char*,size_t){assert(n==2&&!m[0].on&&!m[1].on);saved++;return saveOK;}
void overlay_notice(const char*,const char*){notices++;}
#include "net/clean_join570.h"
uint32_t join_scanned570(int,const uint8_t*,uint16_t){
 ++joins;if(enabled&&public_target570(found[0].info))assert(cheats_paused570()&&!a.ran&&!b.ran);
 return fail?3:0;
}
"""
for backend in ['a','r']:
 s=(rt/'net'/(backend+'_ldn.c')).read_text('utf8')
 fn=block(s,'static uint32_t connect_network(','\n}')
 assert fn.index('prepare_public570()')<fn.index('join_scanned570(')
 assert 'if(clean && result)cheats_pause570(false)' in fn
 if backend=='r':source+=fn+'\n}\n'
source+=r"""
int main(){
 auto x=found[0].info;
 auto join=[&](){return connect_network(x,nullptr,1);};
 x[NI_ADV_SIZE]=194;x[NI_NODE_MAX]=4;
 assert(!join()&&joins==1&&!cheats_paused570());
 x[NI_ADV+192]=x[NI_ADV+193]=255;
 x[NI_NODE_MAX]=2;x[NI_ADV+28]=255;assert(!public_target570(x));
 x[NI_NODE_MAX]=4;x[NI_ADV_SIZE]=193;assert(!public_target570(x));
 x[NI_ADV_SIZE]=194;loaded=1;enabled=false;assert(!join()&&joins==2&&!saved);
 enabled=true;assert(join()==3&&joins==2&&saved==1&&notices==1);
 saveOK=false;assert(join()==3&&joins==2&&saved==2&&notices==2);
 loaded=0;fail=true;assert(join()==3&&joins==3&&!cheats_paused570()&&undos==2);
 run_all();assert(runs==2);
 fail=false;assert(!join()&&joins==4&&undos==4&&cheats_paused570());
 run_all();assert(runs==2);cheats_pause570(false);run_all();assert(runs==4);
 puts("PASS clean public join, mod gate, master and ordinary cheat suspension, failed join and resume");
}
"""
driver=(root/'tests/run_detail541.py').read_text('utf8')
driver=driver.replace("'/nologo'","'/nologo','/utf-8'")
exec(driver[driver.index("(out/'test.cpp').write_text"):])
