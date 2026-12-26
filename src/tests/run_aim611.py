from pathlib import Path
import os,subprocess
root=Path(__file__).resolve().parents[1]
out=root.parent/'build/test611';out.mkdir(exist_ok=True,parents=True)
source=r"""
#include <cassert>
#include <cstdio>
#include "hle/aim611.h"
int main(){
 float x=0,y=0;
 for(int p=-30;p<=45;p+=5){
    ray611(.5f,.5f,1,2,float(p),&x,&y);assert(fabsf(x)+fabsf(y)<.0001f);
    ray611(.75f,.25f,1,2,float(p),&x,&y);
    float a=x/57.29578f,b=(y+p)/57.29578f,r=p/57.29578f;
    float z=cosf(b)*cosf(a)*cosf(r)+sinf(b)*sinf(r);
    assert(fabsf(sinf(a)*cosf(b)/z+.5f)<.0001f);
    assert(fabsf((sinf(b)*cosf(r)-cosf(b)*cosf(a)*sinf(r))/z-.25f)<.0001f);
 }
 Anchor611 l{};x=175;y=8;
 relative611(&l,7,8,0,165,5,1,2,&x,&y);
 for(int i=0;i<720;i++){
    float base=remainderf(165.f+i,360.f);
    relative611(&l,7,8,0,base,6,1,2,&x,&y);
    assert(fabsf(remainderf(x-base,360.f)-10)<.001f && fabsf(y-9)<.001f);
 }
 x=179;y=85;relative611(&l,7,9,0,0,0,1,2,&x,&y);
 assert(x<32 && x>30 && y<18 && y>16);
 assert(stick611(0)==0 && stick611(32767)==1 && stick611(-32767)==-1);
 x=.001f;y=.003f;assert(!rate611(&x,&y,.01f,1));
 for(int fps=30;fps<=120;fps+=30){
    float sum=0;
    for(int i=0;i<fps;i++){x=.1f;y=0;assert(rate611(&x,&y,1.f/fps,2.f));sum+=x;}
    assert(fabsf(sum-11.4591559f)<.001f);
 }
 assert(!rate611(&x,&y,.5f,1));
 puts("PASS aim611 projection, lock offset, wrap, stick, gyro");
}
"""
driver=(root/'tests/run_detail541.py').read_text('utf8')
exec(driver[driver.index("(out/'test.cpp').write_text"):])
