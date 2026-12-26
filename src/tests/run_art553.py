from pathlib import Path
import os,subprocess
root=Path(__file__).resolve().parents[1]
out=root.parent/'build/art553';out.mkdir(exist_ok=True)
t=(root/'runtime/touch.cpp').read_text('utf8')
assert 'a.arts553 == b.arts553' in t and 'key.arts553 = artBits553(s,i)' in t
source=r"""
#include <cassert>
using ImU32=unsigned;
#define IM_COL32(r,g,b,a) ((r<<16)|(g<<8)|b)
enum { C_LIGHT=1,C_HEAVY=2,GOLD=3,GLOW=4,INK=5 };
struct State {bool edit=false,menu=false,in_quest=true;int detected_weapon=0;unsigned readyArts553=0;};
unsigned full;
bool weapon_art_ready545(int slot){return full&(1u<<slot);}
"""+t[t.index('static unsigned artBits553'):t.index('void disc(ImDrawList')]+r"""
void update(State &s,int weapon=0){
 bool quest=s.in_quest,hunter=true;
"""+t[t.index('    s.readyArts553 = 0;'):t.index('    const int desired_profile = equipped568')]+r"""
}
int main(){
 State s;
 for(int m=7;m>=0;--m){
 full=m;update(s);
 unsigned x=artBits553(s,C_LIGHT),a=artBits553(s,C_HEAVY);
 assert(artRing553(x)==((m&1)?ART_RED553:GOLD));
 assert(artRing553(a)==((m&4)?ART_RED553:GOLD));
 assert(artCenter553(a,false)==((m&2)?ART_RED553:INK));
 assert(artCenter553(a,true)==((m&2)?ART_RED553:GLOW));
 assert(artCenter553(x,false)==INK && !artBits553(s,9));
 }
 full=7;update(s);s.menu=true;assert(!artBits553(s,C_LIGHT));
 s.menu=false;s.edit=true;assert(!artBits553(s,C_HEAVY));
 s.edit=false;update(s,15);assert(!s.readyArts553);
 s.in_quest=false;update(s);assert(!s.readyArts553);
}
"""
base=Path(__file__).with_name('run_detail541.py').read_text('utf8')
exec(base[base.index("(out/'test.cpp').write_text"):])
