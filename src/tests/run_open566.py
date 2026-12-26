from pathlib import Path
import subprocess,os
root=Path(__file__).resolve().parents[1]
out=root.parent/'build/open566';out.mkdir(exist_ok=True)
def body(path,key):
 s=(root/'runtime'/path).read_text('utf8')
 i=s.index(key)
 return s[i:s.index('\n}',i)+2]
net=body('net/r_ldn.c','static bool open_hub566(void)')
panel=body('settings_panel.cpp','void revert566(){')
touch=(root/'runtime/touch.cpp').read_text('utf8')
i=touch.index('        const bool restoreR566=')
load=touch[i:touch.index('        return 0;',i)]
source=r"""
#include <cassert>
#include <cstdio>
#include <cstdint>
#include <cstring>
enum {NI_ADV_SIZE=618,NI_ADV=620,NI_NODE_MAX=102,ST_AP_CREATED=1};
struct{int state=1;uint8_t info[1024]{};}L;
bool enabled=true;
bool config_live_autokick(){return enabled;}
uint16_t rd16(const uint8_t*p){return p[0]+256*p[1];}
struct Config{int swap_screens=1;} g_config;
struct{Config draft,saved;const char*error;}s;
int swapUntil566=1,previous566=0,changes,saves;
void config_second_display_request(){changes++;}
bool config_save(Config*c,char*,int){assert(!c->swap_screens);saves++;return true;}
"""+net+panel+r"""
struct Input {bool toggleR566=true,toggleZL570=true,in_quest=true;};
bool host_input_mouse_free(){return false;}bool stick;
bool zoneStick557(Input&){return stick;}
void reset_touch_input(Input&s){s.toggleR566=s.toggleZL570=false;}
void zoneInput557(Input&s,int,int){reset_touch_input(s);}
void loading(Input&s){bool typing=false;int lx=0,ly=0;
"""+load+r"""
}
int main(){
 auto a=L.info+NI_ADV;
 for(int pass=0;pass<65536;pass++){
   L.info[NI_ADV_SIZE]=200;a[192]=pass;a[193]=pass>>8;
   assert(open_hub566()==(pass==65535));
 }
 for(int n=0;n<194;n++){L.info[NI_ADV_SIZE]=n;assert(!open_hub566());}
 L.info[NI_ADV_SIZE]=200;enabled=false;assert(!open_hub566());enabled=true;
 L.state=0;assert(!open_hub566());L.state=1;
 L.info[NI_NODE_MAX]=2;a[28]=255;assert(!open_hub566());
 revert566();revert566();assert(!g_config.swap_screens&&!s.saved.swap_screens&&!s.draft.swap_screens&&changes==1&&saves==1);
 Input t;loading(t);assert(t.toggleR566&&t.toggleZL570);stick=true;loading(t);assert(t.toggleR566&&t.toggleZL570);
 t.toggleR566=false;loading(t);assert(!t.toggleR566);
 puts("PASS open hubs, swap rollback, R across loads");
}
"""
driver=(root/'tests/run_detail541.py').read_text('utf8')
exec(driver[driver.index("(out/'test.cpp').write_text"):])
