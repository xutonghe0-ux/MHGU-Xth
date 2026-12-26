from pathlib import Path
import os,subprocess
root=Path(__file__).resolve().parents[1]
out=root.parent/'build/test604';out.mkdir(exist_ok=True,parents=True)
source=r"""
#include <cassert>
#include <cstdio>
#include "swipe604.h"
int main(){
 Outer604 o{};
 assert(!o.accept(120,100,1000,1,true));
 assert(!o.accept(107,100,1000,10,false));
 assert(!o.accept(130,100,1000,8000010,true));
 assert(!o.accept(110,100,1000,9000000,false));
 assert(!o.accept(101,100,1000,18000000,false));
 assert(!o.accept(110,100,1000,19000000,false));
 assert(o.accept(111,100,1000,26000000,false));
 using S=Sequence604;
 S s{S::Queued};
 s.update(4,9,1,false);assert(s.phase==S::Keys);
 s.update(11,9,2,false);assert(s.phase==S::Keys);
 s.update(15,9,3,false);assert(s.phase==S::Release);
 s.update(17,9,4,false);assert(s.phase==S::Release);
 s.update(20,9,5,false);assert(s.phase==S::Stick);
 s.update(24,9,6,false);assert(s.phase==S::Stick);
 s.update(28,9,7,false);assert(s.phase==S::Done);
 S u{S::Queued};u.update(0,9,1,false);u.update(12,9,2,false);assert(u.phase==S::Keys);
 u.update(15,10,3,false);assert(u.phase==S::Done);
 puts("PASS swipe604");
}
"""
driver=(root/'tests/run_detail541.py').read_text('utf8')
exec(driver[driver.index("(out/'test.cpp').write_text"):])
