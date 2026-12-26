from pathlib import Path
import os,subprocess
root=Path(__file__).resolve().parents[1]
out=root.parent/'build/smith550';out.mkdir(exist_ok=True)
source=r"""
#include <cassert>
#include <cmath>
#include <initializer_list>
#include <cstdio>
#include "smith_layout550.h"
struct Rect550{float l,t,r,b;};
static Rect550 region(float a,float l,float t,float r,float b){
 float m[4];int k=smith_piece550(l,t,97,(r-l)*.5f,(b-t)*.5f);assert(k>=0);
 smith_map550(a,k,m);return {m[0]*l+m[1],m[2]*t+m[3],m[0]*r+m[1],m[2]*b+m[3]};
}
int main(){
 for(float a:{4.f/3,1.6f,16.f/9,2.f,2.2f,20.f/9,21.f/9,2.5f}){
  Rect550 p[]={region(a,18,52,434,525),region(a,460,52,850,264),
    region(a,460,300,850,494),region(a,862,52,1262,494),region(a,16,600,606,702),
    region(a,1100,605,1256,634),region(a,1100,639,1256,668),region(a,1100,673,1256,702),
    region(a,460,17,740,46),region(a,1105,17,1260,46)};
  for(int i=0;i<10;i++){
   auto b=p[i];assert(b.l>=0 && b.r<=1280 && b.t>=0 && b.b<=720);
   for(int j=0;j<i;j++){
    auto c=p[j];assert(b.l>=c.r||b.r<=c.l||b.t>=c.b||b.b<=c.t);
   }
  }
  float m[4];smith_map550(a,1,m);
  for(float h:{720.f,864.f,1080.f,1260.f,1440.f}){
   float w=a*h;
   for(int row=0;row<8;row++){
    float px=roundf((m[0]*950+m[1])*w/1280),py=roundf((m[2]*(118+36*row)+m[3])*h/720);
    float x=(px*1280/w-m[1])/m[0],y=(py*720/h-m[3])/m[2];
    assert(x>=872&&x<1252&&int((y-101)/36)==row);
   }
  }
  if(a>=2.2f)assert(fabsf(m[2]-1.25f)<.001f);
  printf("%.3f: preview gap %.1f, help gap %.1f, footer gap %.1f\n",a,p[1].l-p[0].r,p[4].t-p[2].b,p[6].t-p[3].b);
 }
}
"""
base=Path(__file__).with_name('run_detail541.py').read_text('utf8')
exec(base[base.index("(out/'test.cpp').write_text"):])
