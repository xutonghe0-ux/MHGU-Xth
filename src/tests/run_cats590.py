from pathlib import Path
import subprocess,os
root=Path(__file__).resolve().parents[1]
out=root.parent/'build/cats590';out.mkdir(exist_ok=True)
source=r"""
#include <cassert>
#include <initializer_list>
#include "village_touch512.h"
int main(){
 for(unsigned id:{0x3b8514u,0x3b7d88u}){
  for(int y=500;y<620;y++)assert(expedition_sheet590(24,id,y));
  for(int y:{490,620,650,680,707})assert(!expedition_sheet590(24,id,y));
  assert(!expedition_sheet590(0,id,550));
 }
 assert(!expedition_sheet590(24,0x98a85c,550));
}
"""
base=Path(__file__).with_name('run_detail541.py').read_text('utf8')
exec(base[base.index("(out/'test.cpp').write_text"):])
