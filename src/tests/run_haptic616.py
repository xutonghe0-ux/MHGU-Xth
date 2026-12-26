from pathlib import Path
import os, subprocess

root=Path(__file__).resolve().parents[1]
out=root.parent/'build/haptic616';out.mkdir(parents=True,exist_ok=True)
h=(root/'runtime/haptics.c').read_text('utf8')
source=r'''
#include <cassert>
#include <cstdint>
#include <cstdio>
using JNIEnv=int;using jint=int;
constexpr uint64_t TAP_NS=25000000ull,TAP_RESUME_NS=20000000ull;
int motor,plays,stops,clicks,amp,dur,rumble_amp;
int m_rumble=1,m_stop=2,m_tap=3;
uint64_t tick,rumble_due;
bool amp_control=true,enabled=true;
uint64_t plat_now_ns(){return tick;}
bool config_live_touch_vibration(){return enabled;}
JNIEnv* jni(){return &motor;}
void call(JNIEnv*,int m,int a=0,int ms=0){if(m==1){amp=a;dur=ms;plays++;}else if(m==2)stops++;else clicks++;}
''' + h[h.index('static bool accept_click'):h.index('static int rumble_amp')] + h[h.index('static uint64_t softDue561'):h.index('void haptics_rumble(uint32_t v)')] + r'''
int main(){
 tick=1000000000ull;haptics_swipe561(1,0);assert(amp==24&&dur==100&&plays==1);
 tick+=10000000ull;haptics_swipe561(1,1);assert(amp==255&&dur==40&&plays==2);
 int charge=amp;
 for(int i=0;i<39;i++){
   tick+=1000000ull;haptics_tap(100+i);haptics_swipe561(1,0);
   assert(plays==2&&clicks==0&&amp==charge);
 }
 tick+=1000000ull;haptics_swipe561(1,0);assert(plays==3&&amp==24&&charge>10*amp);
 haptics_swipe561(0,0);assert(stops==1);
 tick+=100000000ull;haptics_tap(999);assert(clicks==1);
 amp_control=false;tick+=100000000ull;haptics_swipe561(1,0);assert(dur==4);
 haptics_swipe561(1,1);assert(dur==40&&amp==255);
 enabled=false;tick+=100000000ull;int count=plays;haptics_swipe561(1,1);assert(plays==count);
 puts("PASS sustained vibration 24 versus charge 255, 4ms fallback versus 40ms, charge cannot be interrupted by clicks");
}
'''
driver=(root/'tests/run_detail541.py').read_text('utf8')
exec(driver[driver.index("(out/'test.cpp').write_text"):])
