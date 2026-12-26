#include <cassert>
#include <cstdio>
#include <cmath>
#include <algorithm>
#include <cstdint>
struct Rect{float x0,y0,x1,y1;bool ok;bool in(float x,float y)const{return ok&&x>=x0&&x<=x1&&y>=y0&&y<=y1;}};
struct Vec{float x,y;};struct Geo{Vec c;float r;};struct Pic{float x0,y0,w,h;};
struct Layout{float ammo_dx=0,ammo_dy=0;};struct State{float w,h;Layout layout;};
struct Zones{int n[1];float gy[1][32],cx[1][32],cy[1][32];};
enum{TZ_ITEM,C_AMMO_UP=1,C_AMMO_DOWN=2};
static bool is_stale=true;
bool stale(const Zones&,int){return is_stale;}
Pic picture(float w,float h){return {0,0,w,h};}
Geo place(const Layout&,int c,float w,float h){return {{w*.715f,h*(c==C_AMMO_UP?.57f:.73f)},h*.052f};}
#include "production-ammo-geom.inc"
struct ImVec2{float x,y;ImVec2(float a=0,float b=0):x(a),y(b){}};
using ImU32=uint32_t;
#define IM_COL32(r,g,b,a) ((ImU32)((r)|((g)<<8)|((b)<<16)|((unsigned)(a)<<24)))
ImU32 fade(ImU32 c,float){return c;}
struct ImDrawList{struct Line{ImVec2 a,b;float width;};Line lines[56];int count=0;
 void AddLine(ImVec2 a,ImVec2 b,ImU32,float width){assert(count<56);lines[count++]={a,b,width};}};
#include "production-ammo-rules.inc"

int main(){
 for(float w:{2560.f,3200.f,1920.f}){
  State s={w,1440,{}};Zones z={};is_stale=true;auto g=ammo_geom(s,z);
  assert(g.row.in(w*.51f,1440*.76f));
  assert(!g.hit.in(w*.80f,1440*.65f)); // no invisible bridge over attack controls
  z.n[0]=2;z.gy[0][0]=560;z.gy[0][1]=580;z.cx[0][0]=500;z.cx[0][1]=700;z.cy[0][0]=530;z.cy[0][1]=550;is_stale=false;
  auto moved=ammo_geom(s,z);assert(moved.row.in(w*600/1280,1440*540/720));
  assert(moved.half_line==160.f);
  assert(fabsf(g.line_left-w*(3015.f/3200))<.01f&&fabsf(g.line_right-w*(3095.f/3200))<.01f);
  assert(fabsf(g.line_y-465.f)<.001f&&g.hit.in(g.line_left,306)&&g.hit.in(g.line_right,624));
  ImDrawList dl;ammo_rules(&dl,g,s.h,720000000ull,1); // full-thickness plateau
  assert(dl.count==56);
  for(const auto &line:dl.lines){assert(fabsf(line.width-s.h*.006f)<.001f);assert(line.a.x==line.b.x);}
  assert(fabsf(dl.lines[0].a.x-g.line_left)<.001f);
  assert(fabsf(dl.lines[0].a.y-305.f)<.001f&&fabsf(dl.lines[55].b.y-625.f)<.001f);
 }
 puts("PASS: production ammo geometry: upper-right screenshot marks, separated swipe/reload regions, native HUD observations, multiple aspect ratios");
}
