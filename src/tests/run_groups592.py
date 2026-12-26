from pathlib import Path
import os,subprocess
root=Path(__file__).resolve().parents[1]
out=root.parent/'build/groups592';out.mkdir(exist_ok=True,parents=True)
source=r"""
#include <algorithm>
#include <cassert>
#include <cstdio>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <map>
#include <vector>
#include <string>
struct Mod {std::string name;bool on;};
struct Mods{std::vector<Mod> draft;}mods;
struct Cheat{std::vector<char> draft;}cheat_tab;
int mod_index(const std::string &n){
 for(int i=0;i<(int)mods.draft.size();i++)if(mods.draft[i].name==n)return i;
 return -1;
}
bool cheats_master(int i){return i==2;}
const char *cheats_name(int){return "same";}
const char *cheats_file(int i){return i?"b.txt":"a.txt";}
void config_path(char *b,size_t n){snprintf(b,n,"build/groups592/sample");}
#include "group_store592.inc"
int main(){
 std::remove(path592().c_str());
 mods.draft={{"a",true},{"b",false},{"c",true}};
 cheat_tab.draft={1,0,1};
 load592();
 pick592={true,true,"test group",{{"a",true},{"b",false}}};
 commit592();
 pick592={false,true,"cheat group",{{codes592[0],true},{codes592[1],false}}};
 commit592();
 assert(groups592.size()==2);
 for(auto &g:groups592){g.enabled=false;apply592(g);}
 assert(!mods.draft[0].on&&!mods.draft[1].on&&mods.draft[2].on);
 assert(!cheat_tab.draft[0]&&!cheat_tab.draft[1]&&cheat_tab.draft[2]);
 assert(persist592());
 load592();
 assert(groups592.size()==2&&!groups592[0].enabled);
 for(auto &g:groups592){g.enabled=true;apply592(g);}
 assert(mods.draft[0].on&&!mods.draft[1].on);
 assert(cheat_tab.draft[0]&&!cheat_tab.draft[1]);
 pick592={true,true,"moved",{{"a",true},{"c",true}}};commit592();
 assert(owner592(true,"a")==2&&groups592[0].members.size()==1);
 current592=2;pick592=groups592[2];pick592.members.clear();commit592();
 assert(groups592.size()==2&&owner592(true,"a")==-1);
 std::istringstream bad("Xth1 1 0 x 2");assert(!decode592(bad,groups592)&&groups592.size()==2);
 puts("PASS group persistence, mask, membership, transfer and removal");
}
"""
base=Path(__file__).with_name('run_detail541.py').read_text('utf8')
exec(base[base.index("(out/'test.cpp').write_text"):])
