from pathlib import Path
import os,subprocess,json,hashlib
root=Path(__file__).resolve().parents[1]/'src';r=root.parent
base=(root/'tests/run_share560.py').read_text('utf8')
exec(base[:base.index('source=r"""')].replace('root=Path(__file__).resolve().parents[1]','').replace('build/share560','build/hbg657'))
exec(base[base.index('source=r"""'):base.index('struct State{Layout layout')]+'"""')
# The parser/writer are actual production code, with a host filesystem adapter.
source=source.replace('bool ensure_layout_directory(const char*){return true;}',r'''bool ensure_layout_directory(const char *path){std::filesystem::create_directories(std::filesystem::path(path).parent_path());return true;}''')
source=source.replace('#include "icon_dock597.h"','#include <filesystem>\n#include <fstream>\n#include "icon_dock597.h"')
source+=r'''
#undef assert
#define assert(expr) do {if(!(expr)){fprintf(stderr,"FAIL line %d: %s\n",__LINE__,#expr);exit(3);}}while(0)
Config config_defaults(){Config c{};int actions[]=SW_DEFAULTS556;memcpy(c.gesture556,actions,sizeof actions);c.edge_width=c.left_edge_width=25;return c;}
void layout_path(int p,char *path,size_t n){snprintf(path,n,"touch_layouts/weapon_%02d/layout.txt",p);}
bool layout_file_exists(const char *p){return std::filesystem::is_regular_file(p);}
bool copyFail=false,commitFail=false;
bool layout_fs_copy(const char*a,const char*b){return !copyFail&&std::filesystem::copy_file(a,b,std::filesystem::copy_options::overwrite_existing);}
bool layout_fs_rename(const char*a,const char*b){std::error_code e;std::filesystem::rename(a,b,e);if(e){std::filesystem::remove(b,e);std::filesystem::rename(a,b,e);}return !e;}
bool config_save_with_companion(const Config*c,const char*a,const char*b,char*,size_t){if(commitFail)return false;if(!layout_fs_rename(a,b))return false;cfg=*c;return true;}
int replace657(const char*a,const char*b){return layout_fs_rename(a,b)?0:-1;}
#define rename replace657
'''+part('static void load_icon_docks655','void install_layout(')+part('static const struct { int profile, action[14];','static int equipped568')+r'''
std::string read(const char*p){std::ifstream f(p,std::ios::binary);return std::string(std::istreambuf_iterator<char>(f),{});}
void write(const char*p,const std::string &s){if(!std::filesystem::path(p).parent_path().empty())std::filesystem::create_directories(std::filesystem::path(p).parent_path());std::ofstream(p,std::ios::binary)<<s;}
void sameExceptHbg(Config a,Config b){memset(a.touch_weapon_combo[4],0,sizeof a.touch_weapon_combo[4]);memset(b.touch_weapon_combo[4],0,sizeof b.touch_weapon_combo[4]);memset(a.touch_weapon_combo_pad[4],0,sizeof a.touch_weapon_combo_pad[4]);memset(b.touch_weapon_combo_pad[4],0,sizeof b.touch_weapon_combo_pad[4]);assert(!memcmp(&a,&b,sizeof a));}
int main(){
 _set_invalid_parameter_handler([](const wchar_t *e,const wchar_t *f,const wchar_t *,unsigned line,uintptr_t){fprintf(stderr,"CRT invalid parameter at %u\n",line);});
 std::filesystem::remove_all("touch_layouts");std::filesystem::create_directories("touch_layouts/weapon_04");
 cfg=config_defaults();cfg.touch_controls=0;cfg.touch_weapon_layouts=0;cfg.touch_vibration=1;cfg.lock_on=0;cfg.volume614[0]=0;cfg.volume614[1]=1;cfg.ldn_port=12345;
 for(int p=0;p<TOUCH_LAYOUT_PROFILES;p++)for(int k=0;k<TOUCH_COMBOS;k++){strcpy(cfg.touch_weapon_combo[p][k],"A+X");cfg.touch_weapon_combo_pad[p][k]=p%10;}
 strcpy(cfg.touch_combo_name[0],"player custom");Config before=cfg;
 write("touch_layouts/village/layout.txt","village untouched");
 write("touch_icon_docks655.txt","4 0.3 2 0.7 1.1 0.8");std::string docks=read("touch_icon_docks655.txt");
 for(int p=0;p<15;p++){char name[96];layout_path(p,name,sizeof name);write(name,"PLAYER PROFILE "+std::to_string(p));}
 write("touch_layouts/xth657.install","install-one");
 assert(migrate657());sameExceptHbg(cfg,before);
 for(int p=0;p<15;p++){char name[96];layout_path(p,name,sizeof name);if(p!=4)assert(read(name)=="PLAYER PROFILE "+std::to_string(p));}
 assert(read("touch_layouts/village/layout.txt")=="village untouched" && read("touch_icon_docks655.txt")==docks);
 assert(read("touch_layouts/weapon_04/pre028-layout.txt")=="PLAYER PROFILE 4");
 assert(read("touch_layouts/xth657.done")=="install-one");assert(!layout_file_exists("touch_layouts/xth585.done"));
 for(int k=0;k<TOUCH_COMBOS;k++)assert(!cfg.touch_weapon_combo[4][k][0]&&!cfg.touch_weapon_combo_pad[4][k]);
 Layout supplied,embedded,saved;Config original=before,fromMemory=before;
 assert(load_layout_file(&supplied,"supplied.txt",nullptr,&original,4));
 assert(load_layout_file(&embedded,nullptr,nullptr,&fromMemory,4,HBG_DEFAULT657));
 assert(!memcmp(&original,&fromMemory,sizeof original));
 assert(save_layout_file(supplied,"compare/file.txt",nullptr,&original));
 assert(save_layout_file(embedded,"compare/memory.txt",nullptr,&fromMemory));
 assert(read("compare/file.txt")==read("compare/memory.txt"));
 assert(read("touch_layouts/weapon_04/layout.txt")==read("compare/file.txt"));
 assert(load_layout_file(&saved,"touch_layouts/weapon_04/layout.txt",nullptr,nullptr,4));
 assert(saved.vol614[0]==SW_RAPID_A656 && saved.vol614[1]==-1 && saved.reverseY614==1 && saved.reverse613==1);
 assert(saved.gyro612==1 && saved.point612==1 && saved.lock_on==1);
 assert(fabs(saved.x[C_R]-1.565f)<.0001f && fabs(saved.scale[C_R]-1.6f)<.0001f);
 assert(fabs(saved.ammo_dx+.08031f)<.00001f && fabs(saved.ammo_dy+.20457f)<.00001f);
 assert(saved.ring598.choice==-1 && !strcmp(saved.ring598.hash,"364a9962f2f5eb02b45033dedf48bc4976faf4cb3faf808b7e1b4a86940585ca"));
 Layout factory=factory568(4);assert(save_layout_file(factory,"compare/factory.txt",nullptr,&original));assert(read("compare/factory.txt")==read("compare/file.txt"));
 // HBG docks are isolated from the common icon positions, but still persist edits.
 auto common=factory568(0);auto prior=common;load_icon_docks655(common);assert(common.padDock.edge==4);
 auto hbg=saved;load_icon_docks655(hbg);assert(hbg.padDock.edge==3&&fabs(hbg.padDock.along-.4016678f)<.00001f);
 hbg.padDock.edge=2;hbg.padDock.along=.8f;assert(save_icon_docks655(hbg));
 auto reloaded=saved;load_icon_docks655(reloaded);assert(reloaded.padDock.edge==2&&fabs(reloaded.padDock.along-.8f)<.0001f);assert(read("touch_icon_docks655.txt")==docks);
 // Normal launches preserve later customizations. Reinstall/update resets HBG only.
 write("touch_layouts/weapon_04/layout.txt","CUSTOM AFTER INSTALL");strcpy(cfg.touch_weapon_combo[4][0],"R");
 assert(migrate657()&&read("touch_layouts/weapon_04/layout.txt")=="CUSTOM AFTER INSTALL"&&!strcmp(cfg.touch_weapon_combo[4][0],"R"));
 write("touch_layouts/xth657.install","install-two");assert(migrate657());sameExceptHbg(cfg,before);
 assert(read("touch_layouts/weapon_04/layout.txt")==read("compare/file.txt")&&read("touch_layouts/xth657.done")=="install-two");
 load_icon_docks655(reloaded);assert(reloaded.padDock.edge==3);assert(read("touch_layouts/weapon_04/pre028-layout.txt")=="PLAYER PROFILE 4");
 // Commit failure keeps existing config/layout and remains pending for retry.
 write("touch_layouts/xth657.install","install-three");write("touch_layouts/weapon_04/layout.txt","KEEP ON FAILURE");Config keep=cfg;commitFail=true;
 assert(!migrate657());assert(!memcmp(&cfg,&keep,sizeof cfg)&&read("touch_layouts/weapon_04/layout.txt")=="KEEP ON FAILURE"&&read("touch_layouts/xth657.done")=="install-two");
 commitFail=false;assert(migrate657()&&read("touch_layouts/xth657.done")=="install-three");
 puts("PASS production payload parser/file equivalence, factory, install/reinstall, every non-HBG profile and shared controls, backup, failure/retry, isolated persistent HBG docks");
}
'''
(out/'supplied.txt').write_bytes((root/'runtime/hbg_default657.txt').read_bytes())
# Reject drift between the attachment and the embedded payload.
original_file=r/'src/runtime/hbg_default657.txt'
assert (root/'runtime/hbg_default657.txt').read_bytes()==original_file.read_bytes()
assert (root/'runtime/hbg_default657.inc').read_text('utf8')=='static const char HBG_DEFAULT657[]=R"XTH657('+original_file.read_text('utf8')+')XTH657";\n'
os.chdir(out)
driver=(root/'tests/run_detail541.py').read_text('utf8').replace("'/EHsc',","'/EHsc','/utf-8',").replace("str(out/'test.obj')],","str(out/'test.obj'),'/link','/STACK:16777216'],");exec(driver[driver.index("(out/'test.cpp').write_text"):])
s=t[t.index('static bool migrate657()'):t.index('static int equipped568')]
assert 'migrate568()' not in t and 'xth585.done' not in t and 'xth585.pending' not in t
assert s.count('current.touch_weapon_combo[4]')==2 and 'memcpy(current.touch_combo_name' not in s
for path in ['touch_controls','touch_weapon_layouts','gesture556','binds','pad_binds','touch_vibration']:assert 'current.'+path not in s
result=dict(attachment_sha256=hashlib.sha256(original_file.read_bytes()).hexdigest(),production_parser_file_memory_roundtrip=True,non_hbg_profiles_preserved=14,shared_control_fields_preserved=True,hbg_only_combo_reset=True,hbg_factory_matches_attachment=True,normal_launch_preserves_edits=True,install_token_change_reapplies=True,backup_preserved=True,failed_commit_retries=True,hbg_icon_docks_separate=True,device_tested=False)
(out/'results.json').write_text(json.dumps(result,indent=2),'utf8');print(result)
