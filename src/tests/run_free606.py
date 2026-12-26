from pathlib import Path
import os,subprocess
root=Path(__file__).resolve().parents[1]
out=root.parent/'build/test606';out.mkdir(exist_ok=True,parents=True)
source=r"""
#include <cassert>
#include <cstdio>
#include "hle/free606.h"
#include "hle/slash606.h"
int main(){
 assert(manual606(true,true,false,0,0));
 assert(!manual606(false,true,false,0,0));
 assert(!manual606(true,false,false,0,0));
 assert(!manual606(true,true,true,0,0));
 assert(!manual606(true,true,false,-5000,0));
 assert(!manual606(true,true,false,0,5000));
 Free606 a{};
 for(int i=0;i<360;i++){
    float p[]={float(i),0,float(-i)},f=i*.01745329252f;
    float e[]={p[0]-300*sinf(f),90,p[2]-300*cosf(f)},t[]={p[0],90,p[2]};
    assert(orbit606(e,t,p,&a,i?0:32,i?0:12));a.h=1;
    assert(fabsf(atan2f(t[0]-e[0],t[2]-e[2])*57.29578f-32)<.001f);
    assert(fabsf(asinf((t[1]-e[1])/300)*57.29578f-12)<.001f);
 }
 assert(sector606(0x13991fc,4,8));
 assert(sector606(0x139921c,4,8));
 assert(!sector606(0x139933c,4,8));
 assert(!sector606(0x13991fc,4,24));
 assert(angle606(50,0)==angle606(32767,0));
 assert(angle606(-50,0)==32768 && angle606(0,0)==0);
 puts("PASS free aim and slash 606");
}
"""
driver=(root/'tests/run_detail541.py').read_text('utf8')
exec(driver[driver.index("(out/'test.cpp').write_text"):])
