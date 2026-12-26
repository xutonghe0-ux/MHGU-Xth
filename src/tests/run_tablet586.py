from pathlib import Path
import subprocess,os
root=Path(__file__).resolve().parents[1]
out=root.parent/'build/tablet586';out.mkdir(exist_ok=True)
t=(root/'runtime/touch.cpp').read_text('utf8')
source="""
#include <cmath>
#include <cassert>
#include <algorithm>
#include <cstdio>
struct Layout{float bar_dx,bar_dy;};
"""+t[t.index("static float travel586"):t.index("static float zoneX586")]+t[t.index("struct BarGeom"):t.index("ImU32 fade(ImU32 col,float a);")]+"""
int main(){
 float sizes[][2]={{3040,1904},{1920,1203},{2048,1536},{2560,1600},{1920,1080},{3168,1440}};
 for(auto &s:sizes){
 float w=s[0],h=s[1],a=w/h,anchor=fminf(a,16.f/9.f);
 float shift=mapOffset586(198,a,anchor);
 if(a<=16.f/9.f)assert(shift==0);
 if(a>2.15f)assert(shift==198 && travel586(w,h)==h);
 assert(mapOffset586(-50,a,anchor)==-50);
 float px=.49f*travel586(w,h);
 assert(fabsf((px+20)/travel586(w,h)-(.49f+20/travel586(w,h)))<.00001f);
 for(float d:{-2.f,0.f,2.f}){
 auto g=item_bar_geom({d,d},w,h);
 assert(g.fx0>=-.001f && g.fx1<=w+.001f && g.fy0>=0 && g.fy1<=h+.001f);}
 }
 puts("PASS tablet586");
}
"""
driver=(root/'tests/run_detail541.py').read_text('utf8')
exec(driver[driver.index("(out/'test.cpp').write_text"):])
