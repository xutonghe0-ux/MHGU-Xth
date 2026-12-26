import os,subprocess
from pathlib import Path
root=Path(__file__).resolve().parents[1]
out=root.parent/'build/test614';out.mkdir(exist_ok=True,parents=True)
t=(root/'runtime/touch.cpp').read_text('utf8')
source=r"""
#include <atomic>
#include <cassert>
#include <cstdint>
#include <cstdio>
#include "config.h"
struct State {bool edit=false,wheel_open=false;} s;
std::atomic<unsigned> volumeEvent614[2];std::atomic<bool> volumeReady614;
int configured[2]={0,1},toggles=0,arts=0;
int config_volume614(int i){return configured[i];}
uint64_t gestureMask556(int a){return a<16?1ull<<a:0;}
bool toggle570(State&,int a){if(a==SW_TOGGLE_R566){toggles++;return true;}return false;}
void gestureArt556(State&,int,bool){arts++;}
uint64_t now=0,MIN_PRESS=100;bool menu=false,typing=false;
uint64_t step(){uint64_t result=0,*buttons=&result,touch_b=0;bool rapidHeld656=false;
"""
source+=t[t.index('    const bool volumeOK614='):t.index('    const bool rapidOK656=')]
source+=r"""
return result;}
int main(){
 assert(swipe_allowed569(12,SW_PRE_X569)&&swipe_allowed569(13,SW_PRE_A569));
 volumeEvent614[0]=3;assert(step()==1);now=101;assert(step()==1);
 volumeEvent614[0].fetch_and(~1u);assert(step()==0);
 volumeEvent614[1]=(1<<2)|2;assert(step()==2);now+=101;assert(step()==0);
 configured[0]=SW_TOGGLE_R566;volumeEvent614[0]=(configured[0]<<2)|3;step();step();assert(toggles==1);
 menu=true;step();assert(volumeEvent614[0]==0);menu=false;assert(step()==0);
 configured[1]=1;volumeEvent614[1]=(1<<2)|3;step();configured[1]=2;assert(step()==0);
 puts("PASS 614 volume hold, tap, toggle, cancel, rebind and Y choices");}
"""
driver=(root/'tests/run_detail541.py').read_text('utf8')
exec(driver[driver.index("(out/'test.cpp').write_text"):])
