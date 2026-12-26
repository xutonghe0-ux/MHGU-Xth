from pathlib import Path
import math,struct,hashlib,subprocess,os
from PIL import Image,ImageDraw
root=Path(__file__).resolve().parents[1]
out=root.parent/'build/png598';(out/'touch_icons').mkdir(parents=True,exist_ok=True)
img=Image.new('RGBA',(1024,1024))
d=ImageDraw.Draw(img)
def box(r):return 512-r,512-r,512+r,512+r
def point(radius,deg):
 t=math.radians(deg)
 return (512+radius*math.cos(t),512+radius*math.sin(t))
for r in range(356,485,2):
 d.ellipse(box(r),outline=(36,231,238,int(100*((r-356)/128)**2)),width=2)
d.ellipse(box(495),outline=(8,47,53,240),width=22)
d.ellipse(box(490),outline=(111,255,255,255),width=13)
for a in range(0,360,15):
 d.line([point(457,a),point(434 if a%45==0 else 446,a)],fill=(255,227,132,255),width=8)
 if not a%45:
  d.arc(box(463),a+3,a+42,fill=(255,219,119,245),width=8)
  d.polygon([point(509,a),point(478,a+3.4),point(442,a),point(478,a-3.4)],fill=(255,225,116,255),outline=(53,38,14,255),width=6)
img=img.resize((128,128),Image.Resampling.LANCZOS)
img.save(out/'ring.png')
img=Image.open(out/'ring.png').convert('RGBA')
assert img.getpixel((64,64))[3]==0
data=b'TICO'+struct.pack('<HH',128,128)+img.tobytes()
digest=hashlib.sha256(data).hexdigest()
(out/'touch_icons'/(digest+'.rgba')).write_bytes(data)
t=(root/'runtime/touch.cpp').read_text('utf8')
source=r"""
#include <vector>
#include <cstring>
#include <cstdio>
#include <cassert>
extern "C" {
#include "updater.h"
}
"""+t[t.index('bool icon_hash_valid('):t.index('struct Swipe560')]+r"""
int main(int argc,char **argv){
 std::vector<unsigned char> rgba;int w,h;
 assert(load_icon_pixels(argv[1],rgba,&w,&h));
 assert(w==128&&h==128&&rgba.size()==65536&&rgba[4*(64*128+64)+3]==0);
 assert(!load_icon_pixels("missing",rgba,&w,&h));
 puts("PASS PNG to TICO, native loader, transparent center and missing image");
}
"""
(out/'test.cpp').write_text(source,'utf8')
driver=(root/'tests/run_detail541.py').read_text('utf8')
exec(driver[driver.index('vc=r'):driver.index("p=subprocess.run([str(compiler)")])
subprocess.run([str(compiler),'/nologo','/utf-8','/std:c++17','/EHsc','/I'+str(root/'updater'),'test.cpp',str(root/'updater/sha256.c')],cwd=out,env=env,check=True)
subprocess.run([str(out/'test.exe'),digest],cwd=out,check=True,timeout=10)
