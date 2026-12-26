from pathlib import Path
import os,subprocess
root=Path(__file__).resolve().parents[1]
out=root.parent/'build/test600';out.mkdir(exist_ok=True,parents=True)
source=r"""
#include <cassert>
#include <cstdio>
#include "hle/hbg600.h"
#include "hle/hbg603.h"
#include "nvn/vulkan/hud_layout.h"
int main(){
 assert(hud_touch_zone_for_frame(1062,33,103,true,false)==HUD_TOUCH_STAMINA);
 assert(hud_touch_zone_for_frame(85,20,103,true,false)==HUD_TOUCH_HP);
 assert(hud_touch_zone_for_frame(122,60,103,true,false)==HUD_TOUCH_GAUGE);
 assert(hud_touch_zone_for_frame(122,60,103,true,true)==HUD_TOUCH_NONE);
 assert(hud_touch_zone_for_frame(40,30,103,true,false)==HUD_TOUCH_STATUS);
 assert(hud_touch_zone_for_frame(40,105,103,true,false)==HUD_TOUCH_ROSTER);
 float e[3]={0,0,500},t[3]={},u[3]={0,1,0},a[3],b[3];
 assert(hbg_view600(e,t,u,t,a,b));
 assert(a[0]==80&&a[2]==320&&b[2]==-1400);
 assert(!hbg_view600(e,e,u,t,a,b)&&!hbg_view600(e,t,t,t,a,b));
 uint64_t start=0;
 assert(!held602(&start,100,true)&&!held602(&start,249000100,true));
 assert(!held602(&start,249100100,false)&&start==0);
 assert(!held602(&start,300000000,true)&&held602(&start,550000000,true));
 assert(!held602(&start,550000001,false));
 float t601=0;
 for(int i=1;i<=8;i++){t601=hbg_ticks601(t601,1,true);assert(t601==i);}
 assert(hbg_view600(e,t,u,t,a,b));hbg_blend601(e,t,a,b,t601);
 assert(a[0]==40 && a[2]==410 && b[2]==-700);
 assert(hbg_ticks601(t601,2,false)==6);
 assert(hbg_ticks601(15,2,true)==16&&hbg_ticks601(1,2,false)==0);
 assert(hbg_turn603(0,false)==0 && hbg_turn603(.01f,false)==2);
 assert(hbg_turn603(90,false)==16384 && hbg_turn603(90,true)==-16384);
 assert(hbg_yaw603(0,-1)==65535 && hbg_yaw603(65535,1)==0);
 for(int step=1;step<=64;step++){
    int turn=hbg_turn603(step*.1f,false);
    assert(turn>0 && hbg_yaw603(hbg_yaw603(1234,turn),-turn)==1234);
 }
 puts("PASS HUD, hold, blend, fine yaw, inversion, stop and reversal");
}
"""
driver=(root/'tests/run_detail541.py').read_text('utf8')
driver=driver.replace("test.cpp","test.c").replace("/std:c++17","/std:c11")
source=source.replace("<cassert>","<assert.h>").replace("<cstdio>","<stdio.h>")
exec(driver[driver.index("(out/'test.c').write_text"):])
