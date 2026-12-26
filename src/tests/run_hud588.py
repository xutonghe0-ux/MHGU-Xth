from pathlib import Path
import os,subprocess
root=Path(__file__).resolve().parents[1]
out=root.parent/'build/hud588';out.mkdir(exist_ok=True)
t=(root/'runtime/touch.cpp').read_text('utf8')
def fn(a):
 i=t.index(a);return t[i:t.index('\n}',i)+2]
source="""
#include <cassert>
#include <cstdio>
#include "config.h"
struct State{bool in_quest,typing,edit,menu;};
int hud;
int config_live_touch_hud(){return hud;}
bool overlay_menu_open(){return false;}
"""+fn('static bool keepHud588')+fn('static bool hud_touch_active')+"""
int main(){
 for(int i=0;i<256;i++)for(int mode:{TOUCH_AUTO,TOUCH_OFF,TOUCH_ON})for(hud=HUD_OFF;hud<=HUD_BAR_WHEEL;hud++){
 State s{bool(i&1),bool(i&2),bool(i&4),bool(i&8)};
 bool result=keepHud588(i&16,mode,i&32,hud_touch_active(s),i&64);
 assert(result==((i&127)==17 && mode!=TOUCH_ON && (hud==HUD_BAR || hud==HUD_WHEEL || hud==HUD_BAR_WHEEL)));
 }
 puts("PASS controller HUD");
}
"""
source='#include <initializer_list>\n'+source
assert t.index('if(padPage554 && !hudOnly588)')<t.index('if (s.wheel_open && hud_has_wheel(bar_mode)')<t.index('if(hudOnly588)return;')
driver=(root/'tests/run_detail541.py').read_text('utf8')
exec(driver[driver.index("(out/'test.cpp').write_text"):])
