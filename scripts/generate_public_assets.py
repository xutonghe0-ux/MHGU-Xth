from pathlib import Path
import re,zlib,struct
out=Path(__file__).resolve().parents[1]
rt=out/'src/runtime';changes=[]
# Replace pixel sheets with a newly generated generic diamond/checker symbol, retaining factual item-to-cell maps.
for name,var,typ,w,h,cell in [('wheel_items_atlas.h','wheel_item_rgba','uint32_t',1024,1024,96),('prowler_icons.h','prowler_icon_rgba','uint32_t',672,768,96),('hud_icons.h','hud_icon_rgba','unsigned char',768,672,48),('hud_corners.h','hud_corner_rgba','unsigned char',112,112,56),('item_tex.h','item_tex_rgba','unsigned char',1024,512,32)]:
 p=rt/name;s=p.read_text('utf8')
 pat=r'(static\s+const\s+'+typ+r'\s+'+var+r'\s*\[[^]]*\]\s*=\s*\{).*?(\};)'
 m=re.search(pat,s,re.S);assert m,name
 vals=[]
 for y in range(h):
  for x in range(w):
   xx=x%cell;yy=y%cell;d=abs(xx-cell//2)+abs(yy-cell//2);on=cell//5<=d<=cell//4
   rgba=(212,178,98,255) if on else (0,0,0,0)
   vals.extend(rgba if typ=='unsigned char' else [rgba[0]|rgba[1]<<8|rgba[2]<<16|rgba[3]<<24])
 body='\n'.join(','.join(str(v) for v in vals[i:i+32])+',' for i in range(0,len(vals),32))
 s=s[:m.start()]+m.group(1)+'\n'+body+'\n'+m.group(2)+s[m.end():]
 s=re.sub(r'^//[^\n]*\n','',s,count=1)
 p.write_text('// Generic geometric placeholder pixels generated for Xth public source. SPDX-License-Identifier: GPL-3.0-or-later\n'+s,encoding='utf8');changes.append(name)
# Unused extracted PNG header is not included in the public tree.
(rt/'item_icons.h').unlink(missing_ok=True)
# Keep the encyclopedia viewer and parser, replace the bundled database with original explanatory text.
strings=bytearray();offset=100
texts=['Public build','公开版','Encyclopedia data not bundled','未内置百科资料','This public source edition excludes the original encyclopedia database and images pending source and rights verification.','本公开源码版暂不内置原百科数据库及图片，待补齐来源和权利核查后再恢复。']
loc=[]
for s in texts:loc.append(offset+len(strings));strings+=s.encode()+b'\0'
raw=b'MHGUEB1\0'+struct.pack('<9I',2,1,1,100,0,0,0,0,0)+struct.pack('<6I',0,0,1,loc[0],loc[1],0)+struct.pack('<8I',0,0,loc[2],loc[3],loc[4],loc[5],65535,0xffffff)+strings
assert len(raw)==100+len(strings)
c=zlib.compress(raw);blob=b'MHGUEZ1\0'+struct.pack('<2I',len(raw),len(c))+c
(rt/'encyclopedia_data.h').write_text('// Original public-build notice, no game database or image payload.\n#pragma once\nstatic const unsigned char encyclopedia_blob[] = {'+','.join(str(x) for x in blob)+'};\nstatic const unsigned int encyclopedia_blob_size = sizeof(encyclopedia_blob);\n',encoding='utf8')

# Original app/chat artwork used by the public edition. Pillow is needed only to regenerate it.
from PIL import Image,ImageDraw
for p in [*(out/'src/android/app/src/main/res').rglob('*.png'),out/'src/android/app/src/main/assets/hub_chat.png']:
 im=Image.new('RGBA',(192,192),(24,27,31,255));d=ImageDraw.Draw(im)
 d.rounded_rectangle((16,16,176,176),radius=24,outline=(212,178,98),width=8)
 d.line((48,48,144,144),fill=(212,178,98),width=14);d.line((144,48,48,144),fill=(212,178,98),width=14)
 im.save(p)
