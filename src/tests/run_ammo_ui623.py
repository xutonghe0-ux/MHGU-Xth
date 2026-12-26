from pathlib import Path
import os,subprocess
root=Path(__file__).resolve().parents[1]
out=root.parent/'build/ammo_ui623';out.mkdir(parents=True,exist_ok=True)
t=(root/'runtime/touch.cpp').read_text('utf8')
old=(root/'tests/fixtures/ammo622.inc').read_text('utf8')
source=r"""
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cfloat>
#include <string>
#include <algorithm>
#include <vector>
#include "xth_ui.h"
struct Rect{float x0,y0,x1,y1;bool valid;bool in(float x,float y)const{return x>=x0&&x<=x1&&y>=y0&&y<=y1;}};
struct Layout{float ammo_dx=0,ammo_dy=0,ammoScale615=1;};
struct State{float w=1920,h=1080;Layout layout;};
struct Zones{int n[1]={};float gx[1][8]{},gy[1][8]{},cx[1][8]{},cy[1][8]{};};
struct Pic{float x0=0,y0=0,w=1920,h=1080;};
constexpr int TZ_ITEM=0,WEAPON_BOWGUN=1;
int hud_mode=1,weapon=1;bool expired=true;
int config_live_touch_hud(){return hud_mode;}bool hud_has_bar(int m){return m!=0;}
int weapon_hunter(){return 0;}int weapon_ranged(int){return weapon;}
Pic picture(float w,float h){return {0,0,w,h};}bool stale(const Zones&,int){return expired;}
Zones zones(){return {};}
struct AmmoSlot617{unsigned short id,count;int shell;};
AmmoSlot617 labels[3]={{1,50,0},{2,99,0},{3,60,0}};
void hudbar_ammo617(AmmoSlot617 *out){std::copy(labels,labels+3,out);}
const char *long_label=nullptr;
const char *hud_name_lookup(int id){if(long_label)return long_label;return id==1?"LV1贯通弹":id==2?"LV2通常弹":"LV3散弹";}
ImU32 fade(ImU32 col,float a){return (col&0xffffffu)|((unsigned(std::clamp(a,0.f,1.f)*float(col>>24)))<<24);}
"""
source+=t[t.index('struct AmmoGeom {'):t.index('static bool ammo_enabled(')]
a=old.index('static void draw_ammo617(');b=len(old)
source+=old[a:b].replace('draw_ammo617','draw_old623')
source+=r"""
static void screenshot(const char *path){
 ImDrawData *data=ImGui::GetDrawData();int w=1280,h=720;
 unsigned char *texture;int tw,th;ImGui::GetIO().Fonts->GetTexDataAsRGBA32(&texture,&tw,&th);
 std::vector<unsigned char> rgb(w*h*3,0);
 for(int y=0;y<h;y++)for(int x=0;x<w;x++){int at=(y*w+x)*3;rgb[at]=25;rgb[at+1]=30;rgb[at+2]=33;}
 for(int li=0;li<data->CmdListsCount;li++){
  const ImDrawList *dl=data->CmdLists[li];
  for(const ImDrawCmd &cmd:dl->CmdBuffer){
   if(cmd.UserCallback)continue;
   for(unsigned j=0;j<cmd.ElemCount;j+=3){
    const ImDrawVert &a=dl->VtxBuffer[cmd.VtxOffset+dl->IdxBuffer[cmd.IdxOffset+j]],
     &b=dl->VtxBuffer[cmd.VtxOffset+dl->IdxBuffer[cmd.IdxOffset+j+1]],
     &c=dl->VtxBuffer[cmd.VtxOffset+dl->IdxBuffer[cmd.IdxOffset+j+2]];
    float area=(b.pos.y-c.pos.y)*(a.pos.x-c.pos.x)+(c.pos.x-b.pos.x)*(a.pos.y-c.pos.y);
    if(fabsf(area)<1e-6f)continue;
    int x0=std::max(0,int(floorf(std::min({a.pos.x,b.pos.x,c.pos.x})))),x1=std::min(w-1,int(ceilf(std::max({a.pos.x,b.pos.x,c.pos.x}))));
    int y0=std::max(0,int(floorf(std::min({a.pos.y,b.pos.y,c.pos.y})))),y1=std::min(h-1,int(ceilf(std::max({a.pos.y,b.pos.y,c.pos.y}))));
    for(int y=y0;y<=y1;y++)for(int x=x0;x<=x1;x++){
     float px=x+.5f,py=y+.5f;if(px<cmd.ClipRect.x||px>=cmd.ClipRect.z||py<cmd.ClipRect.y||py>=cmd.ClipRect.w)continue;
     float u=((b.pos.y-c.pos.y)*(px-c.pos.x)+(c.pos.x-b.pos.x)*(py-c.pos.y))/area;
     float v=((c.pos.y-a.pos.y)*(px-c.pos.x)+(a.pos.x-c.pos.x)*(py-c.pos.y))/area,z=1-u-v;
     if(u<0||v<0||z<0)continue;
     int tx=std::clamp(int((a.uv.x*u+b.uv.x*v+c.uv.x*z)*tw),0,tw-1),ty=std::clamp(int((a.uv.y*u+b.uv.y*v+c.uv.y*z)*th),0,th-1);
     float alpha=(((a.col>>24)*u+(b.col>>24)*v+(c.col>>24)*z)/255.f)*(texture[(ty*tw+tx)*4+3]/255.f);
     for(int k=0;k<3;k++){
      float col=((a.col>>(k*8))&255)*u+((b.col>>(k*8))&255)*v+((c.col>>(k*8))&255)*z;
      rgb[(y*w+x)*3+k]=(unsigned char)(col*alpha+rgb[(y*w+x)*3+k]*(1-alpha));
     }
    }
   }
  }
 }
 FILE *f=fopen(path,"wb");fprintf(f,"P6\n%d %d\n255\n",w,h);fwrite(rgb.data(),1,rgb.size(),f);fclose(f);
}
int main(int argc,char **argv){
 for(auto dim:{ImVec2(1280,720),ImVec2(1920,1080),ImVec2(2376,1080),ImVec2(3168,1440)})
 for(float scale:{.5f,1.f,1.5f,2.f}){
  State s;s.w=dim.x;s.h=dim.y;s.layout={-.225f,-.025f,scale};
  AmmoGeom g=ammo_geom(s,{});
  assert(fabsf((g.row.x1-g.row.x0)-s.h*.26f*scale)<.002f);
  assert(fabsf((g.row.y1-g.row.y0)-s.h*.21f*scale)<.002f);
  assert(fabsf((g.row.x1+g.row.x0)*.5f-(s.w*3055.f/3200+s.h*s.layout.ammo_dx))<.002f);
  assert(g.hit.in((g.row.x0+g.row.x1)*.5f,g.line_y));
  assert(!g.hit.in(g.row.x0-1,g.line_y));
  assert(g.half_line>0);
 }
 hud_mode=0;State s;AmmoGeom native=ammo_geom(s,{});
 assert(fabsf(native.row.y0-s.h*.741f)<.001f);hud_mode=1;
 ImGui::CreateContext();auto &io=ImGui::GetIO();io.DisplaySize={1280,720};io.DeltaTime=1.f/60;
 ImFontConfig cfg;cfg.SizePixels=42;
 ImFont *font=io.Fonts->AddFontFromFileTTF(argv[1],42,&cfg,io.Fonts->GetGlyphRangesChineseFull());assert(font);
 unsigned char *pixels;int fw,fh;io.Fonts->GetTexDataAsRGBA32(&pixels,&fw,&fh);io.Fonts->SetTexID((ImTextureID)1);
 ImGui::NewFrame();auto *dl=ImGui::GetBackgroundDrawList();
 s.w=1280;s.h=1080;s.layout.ammo_dy=360.f/1080-465.f/1440;
 s.layout.ammo_dx=(360.f-s.w*3055.f/3200)/1080;
 dl->AddText(font,30,{260,175},IM_COL32_WHITE,"fix622");
 // Use the old width with the old draw function for the comparison.
 // Old renderer has the same geometry function, so draw its original body with
 // a separate equivalent helper in the generated source below.
 draw_old623(dl,font,s,1280,1080,1);
 s.layout.ammo_dx=(900.f-s.w*3055.f/3200)/1080;
 dl->AddText(font,30,{800,175},IM_COL32_WHITE,"fix623");
 draw_ammo617(dl,font,s,1280,1080,1);
 // Check long labels with the real font and renderer, without changing the preview.
 for(const char *name:{"LV3贯通火炎弹","LV2硬化鬼人弹","LV3重击灭气弹"}){
  long_label=name;int first=dl->VtxBuffer.Size;
  draw_ammo617(dl,font,s,1280,1080,0);
  AmmoGeom bounds=ammo_geom(s,{});
  for(int v=first;v<dl->VtxBuffer.Size;v++){
   assert(dl->VtxBuffer[v].pos.x>=bounds.row.x0-3.f);
   assert(dl->VtxBuffer[v].pos.x<=bounds.row.x1+3.f);
  }
 }
 long_label=nullptr;
 // Fully transparent HUD must publish only transparent vertices.
 int begin=dl->VtxBuffer.Size;draw_ammo617(dl,font,s,1280,1080,0);
 for(int i=begin;i<dl->VtxBuffer.Size;i++)assert(!(dl->VtxBuffer[i].col>>24));
 for(int id=0;id<3;id++)labels[id].id=0;
 draw_ammo617(dl,font,s,1280,1080,0);
 ImGui::Render();screenshot(argv[2]);ImGui::DestroyContext();
 puts("PASS ammo623 geometry, scales, native fallback, empty slots, opacity, long labels and actual ImGui rendering");
}
"""
# Give the old renderer its unchanged geometry as well as unchanged text sizes.
g=old[old.index('struct AmmoGeom {'):old.index('#include "ammo_name617.h"')]
g=g.replace('struct AmmoGeom {','struct OldAmmoGeom {').replace('static AmmoGeom ammo_geom(','static OldAmmoGeom old_ammo_geom(')
source=source.replace('static void draw_old623(',g+'\nstatic void draw_old623(').replace('AmmoGeom geom=ammo_geom(s,zones());\n    float x0', 'AmmoGeom geom=ammo_geom(s,zones());\n    float x0',1)
a=source.index('static void draw_old623(')
source=source[:a]+source[a:].replace('AmmoGeom geom=ammo_geom(s,zones());','OldAmmoGeom geom=old_ammo_geom(s,zones());',1)
(out/'test.cpp').write_text(source,'utf8')
vc=r'C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat'
p=subprocess.run(f'call "{vc}" >nul && set',shell=True,capture_output=True,text=True,check=True);env=os.environ.copy()
for line in p.stdout.splitlines():
 k,sep,v=line.partition('=')
 if sep:env[k]=v
env['TEMP']=env['TMP']=str(out)
compiler=Path(next(v for k,v in env.items() if k.lower()=='vctoolsinstalldir'))/'bin/Hostx64/x64/cl.exe'
imgui=root/'third_party/cimgui/imgui'
cmd=[str(compiler),'/nologo','/std:c++17','/EHsc','/utf-8','/O2','/I'+str(root/'runtime'),'/I'+str(imgui),str(out/'test.cpp')]+[str(imgui/n) for n in ['imgui.cpp','imgui_draw.cpp','imgui_widgets.cpp','imgui_tables.cpp']]+['/Fe'+str(out/'test.exe'),'/Fo'+str(out)+'\\']
p=subprocess.run(cmd,env=env,capture_output=True);(out/'compile.log').write_bytes(p.stdout+p.stderr)
if p.returncode:print((p.stdout+p.stderr).decode(errors='replace'))
p.check_returncode()
p=subprocess.run([str(out/'test.exe'),str(root/'android/app/src/main/assets/cjk.ttf'),str(out/'comparison.ppm')],capture_output=True)
(out/'result.log').write_bytes(p.stdout+p.stderr);print((p.stdout+p.stderr).decode(errors='replace'));p.check_returncode()
from PIL import Image
Image.open(out/'comparison.ppm').save(out/'comparison.png')
