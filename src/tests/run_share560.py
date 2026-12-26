from pathlib import Path
import os,subprocess
root=Path(__file__).resolve().parents[1]
out=root.parent/'build/share560';out.mkdir(exist_ok=True)
t=(root/'runtime/touch.cpp').read_text('utf8')
c=(root/'runtime/config_store.c').read_text('utf8')
def part(a,b,s=t):
 i=s.index(a);return s[i:s.index(b,i)]
source=r"""
#include "icon_dock597.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <string>
#include <cstdio>
#include <cassert>
#include <mutex>
#include <cctype>
#include "config.h"
#define B(x) 0
#define SDL_strlcpy(d,s,n) snprintf(d,n,"%s",s)
#define SDL_utf8strlcpy SDL_strlcpy
enum { TOUCH_ICON_BUTTON_COUNT=24, TOUCH_ICON_HASH_SIZE=65, TOUCH_TEMPLATE_NAME_MAX=64,
 UNIVERSAL_LAYOUT=TOUCH_UNIVERSAL_PROFILE, COMMON_BASE=19 };
enum {TZ_ITEM,TZ_ARTS,TZ_TARGET,TZ_MAP,TZ_STATUS,TZ_ROSTER,TZ_HP, TZ_STAMINA, TZ_GAUGE, TZ_COUNT };
"""+part('enum Ctl {','std::atomic<int> g_style')+part('const int ICON_CONTROLS','// Only this bounded')+part('struct Swipe560','// Geometry inheritance')+part('const char *const ZONE_KEY','void migrate_common_ammo')+part('static const char *const COMBO_NAMES','float config_live_touch_camera',c)+r"""
bool config_validate(const Config*,char*,size_t){return true;}
Config cfg{};
Config config_editable(){return cfg;}
bool ensure_layout_directory(const char*){return true;}
bool commit_layout_file(const char *a,const char *b){remove(b);return !rename(a,b);}
bool is_ammo(int){return false;}
void migrate_common_ammo(Layout&){}
Layout defaults(int profile){
 Layout l{};l.weapon_profile=profile;return l;
}
"""+part('bool save_layout_file(','void load_common_layout(')+r"""
struct State{Layout layout,editor_draft[16];int layout_profile,sel;bool edit=true,pinch,editor_draft_used[16]{};}g_s;
Config editor_combo_draft{};
bool editor_combo_draft_active=true,editor_show_draft_active=false;
std::mutex g_lock;
void ensure_loaded(State&){}
void resolve_layout_visibility_defaults(Layout&){}
int editor_draft_slot(int i){return i<15?i:15;}
bool editor_stage_profile(State&,int slot,const Layout&l,const Config&c){
 assert(slot==0);return save_layout_file(l,"pending",nullptr,&c);
}
void install_layout(State&s,const Layout&l,int target){assert(target==0);s.layout=l;}
void config_set_touch_combo_profile(int,const Config*){}
void active_layout_path(State&,char*,size_t){}
bool config_save_with_companion(const Config*,const char*,const char*,char*,size_t){abort();}
"""+part('extern "C" bool touch_layout_export','extern "C" void touch_lock_toggle')+r"""
int main(){
 auto &s=g_s;auto &l=s.layout;auto &d=editor_combo_draft;
 s.layout_profile=l.weapon_profile=6;l.inherit_common_geometry=1;
 for(int i=0;i<C_COUNT;i++){l.x[i]=DEFS[i].x;l.y[i]=DEFS[i].y;l.scale[i]=1;l.opacity[i]=.75f;}
 for(float &v:l.zscale)v=1.25f;
 l.ammoScale615=1.65f;l.reverseY614=1;l.vol614[0]=17;l.vol614[1]=16;l.reverse613=1;l.point612=1;l.gyro612=1;l.gain612=2.3f;
 l.wheelPct565=135;l.ranged_three565=1; l.touch_camera=1.2f;l.touch_button_camera=TOUCH_DRAG_RADIUS;l.lock_on=2;l.touch_auto_r=1;l.touch_floating=1;
 l.touch_show[TB_ARTS_PANEL]=1;l.arcPct543=420;l.arcDeg543=110;l.range_pct[0]=570;l.range_pct[1]=460;l.range_pct[2]=610;
 l.attack_seam=true;l.seam_dx=.1f;l.x[C_LIGHT]=.345f;l.editor_grid=2;l.zx[TZ_MAP]=50;l.zx[TZ_HP]=88;l.zy[TZ_STAMINA]=55;l.zscale[TZ_GAUGE]=1.25f;
 int a[]={27,25,27,26,27,24,27,22,41,42,35,40,33,16};memcpy(d.gesture556,a,sizeof a);
 d.edge_swipe=1;d.edge_button=43;d.left_edge_button=34;d.edge_width=45;d.left_edge_width=67;
 for(int i=0;i<6;i++){strcpy(d.touch_weapon_combo[6][i],"R+X+A");d.touch_weapon_combo_pad[6][i]=i;strcpy(d.touch_combo_name[i],"test");}
 l.gearDock={dock597::Right,.375f};l.padDock={dock597::Bottom,.625f};
 l.ring598.choice=0x1000000;
 char b[65536];size_t n;assert(touch_layout_export(b,sizeof b,&n));
 std::string data(b,n);s.layout_profile=0;d.edge_width=17;d.gesture556[0]=4;
 strcpy(d.touch_weapon_combo[6][0],"Y");strcpy(d.touch_weapon_combo[2][0],"B");
 assert(touch_layout_import(b,n));assert(l.weapon_profile==0&&!l.inherit_common_geometry&&s.editor_draft_used[0]);
 assert(!strcmp(d.touch_weapon_combo[6][0],"Y")&&!strcmp(d.touch_weapon_combo[2][0],"B"));
 for(int i=0;i<6;i++)assert(!strcmp(d.touch_weapon_combo[0][i],"R+X+A")&&d.touch_weapon_combo_pad[0][i]==i);
 Layout disk;assert(load_layout_file(&disk,"pending",nullptr,nullptr,0));
 assert(disk.zx[TZ_HP]==88&&disk.zy[TZ_STAMINA]==55&&disk.zscale[TZ_GAUGE]==1.25f);assert(disk.ring598.choice==0x1000000);
 Layout png=disk,again{};
 png.ring598.choice=-1;memset(png.ring598.hash,'e',64);png.ring598.hash[64]=0;
 assert(save_layout_file(png,"ring.txt",nullptr,&d));
 assert(load_layout_file(&again,"ring.txt",nullptr,nullptr,0));
 assert(again.ring598.choice==-1 && !strcmp(again.ring598.hash,png.ring598.hash));
 assert(disk.gearDock.edge==dock597::Right && disk.gearDock.along==.375f);
 assert(disk.padDock.edge==dock597::Bottom && disk.padDock.along==.625f);
 assert(disk.swipe.present&&disk.swipe.width==45&&disk.swipe.leftWidth==67&&disk.swipe.leftButton==34&&disk.swipe.button==43);
 assert(!memcmp(a,disk.swipe.action,sizeof a)&&!memcmp(a,d.gesture556,sizeof a));
 assert(disk.wheelPct565==135&&disk.ranged_three565==1);
 assert(fabsf(disk.ammoScale615-1.65f)<.0001f);
 assert(disk.reverseY614==1 && disk.vol614[0]==17 && disk.vol614[1]==16);
 assert(disk.reverse613==1 && disk.point612==1 && disk.gyro612==1 && fabsf(disk.gain612-2.3f)<.0001f);
 assert(disk.touch_auto_r&&disk.touch_floating&&disk.lock_on==2&&disk.arcPct543==420&&disk.arcDeg543==110);
 assert(disk.range_pct[0]==570&&disk.range_pct[1]==460&&disk.range_pct[2]==610&&disk.x[C_LIGHT]==.345f&&disk.zx[TZ_MAP]==50);
 assert(disk.attack_seam&&disk.seam_dx==.1f&&disk.touch_show[TB_ARTS_PANEL]&&!strcmp(disk.swipe.names[0],"test"));
 auto bad=data;bad.replace(bad.find("R+X+A"),5,"A+B+Y");assert(!touch_layout_import(bad.data(),bad.size()));
 bad=data;bad.replace(bad.find("27 25"),5,"27 27");assert(!touch_layout_import(bad.data(),bad.size()));
 bad=data;bad.erase(bad.find("combo_mask 1"),13);assert(!touch_layout_import(bad.data(),bad.size()));
 bad=data;bad.erase(bad.find("edge_behavior"),14);assert(!touch_layout_import(bad.data(),bad.size()));
 auto old=data;old.replace(0,17,"layout_version 17");old.erase(old.find("y_swipe"),old.find("edge_behavior")-old.find("y_swipe"));
 assert(touch_layout_import(old.data(),old.size())&&l.range_pct[2]==440);
 data.replace(0,data.find("inherit_common_geometry"),"layout_version 16\n");d.edge_width=29;d.gesture556[0]=5;
 assert(touch_layout_import(data.data(),data.size())&&d.edge_width==29&&d.gesture556[0]==5);
 assert(!l.touch_show[TB_PAD_ICON]);
 for(int i=24;i<=26;++i){
    auto pos=data.find("show_button "+std::to_string(i)+" ");
    assert(pos!=std::string::npos);data.erase(pos,data.find("\n",pos)-pos+1);
 }
 assert(touch_layout_import(data.data(),data.size()));
 assert(l.touch_show[TB_PAD_ICON] && l.touch_show[TB_ARTS_PANEL] && !l.touch_show[TB_RSTICK]);
 puts("PASS v18, v17, legacy v16, rejection, profile isolation, draft and disk roundtrip");
}
"""
os.chdir(out)
base=Path(__file__).with_name('run_detail541.py').read_text('utf8')
exec(base[base.index("(out/'test.cpp').write_text"):])


