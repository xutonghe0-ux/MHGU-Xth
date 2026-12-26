from pathlib import Path
import os,subprocess
root=Path(__file__).resolve().parents[1]
out=root.parent/'build/haptic551';out.mkdir(exist_ok=True)
t=(root/'runtime/touch.cpp').read_text('utf8')
h=(root/'runtime/haptics.c').read_text('utf8')
source=r"""
#include <cassert>
#include <cstdint>
#include <mutex>
#define TAP_NS 25000000ull
"""+h[h.index('static bool accept_click'):h.index('static int rumble_amp')]+r"""
int clicks=0;
std::mutex lock551;
void haptics_swipe561(int,int){}
void haptics_tap(uint64_t key){
 assert(lock551.try_lock()); lock551.unlock();
 if(accept_click(key,0))++clicks;
}
"""+t[t.index('static uint64_t gesture_key'):t.index('static void strong561')]+r"""
int main(){
 auto a=control_key(1,0),b=control_key(2,0);
 {TapAfterUnlock taps;std::lock_guard<std::mutex> l(lock551);
 tap_due(a);tap_due(b);tap_due(a);assert(!clicks);}
 assert(clicks==2);
 assert(!accept_click(a,TAP_NS-1));
 assert(accept_click(a,TAP_NS));
 assert(accept_click(control_key(1,1),TAP_NS));
 assert(accept_click(3,TAP_NS));
 assert(!accept_click(3,TAP_NS+1));
}
"""
assert 'call(env, m_tap)' not in h[h.index('void haptics_prepare'):h.index('void haptics_tap')]
base=Path(__file__).with_name('run_detail541.py').read_text('utf8')
exec(base[base.index("(out/'test.cpp').write_text"):])
