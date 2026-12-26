from pathlib import Path
import os,subprocess
root=Path(__file__).resolve().parents[1]
base=(root/'tests/run_share560.py').read_text('utf8')
exec(base[:base.index('source=r"""')].replace("build/share560","build/defaults568"))
exec(base[base.index('source=r"""'):base.index('struct State{Layout layout')]+'"""')
os.chdir(out)
Path('touch_layouts').mkdir(exist_ok=True)
Path('touch_layouts/xth585.done').unlink(missing_ok=True)
source+=r"""
Config config_defaults(){
 Config x{};int a[]=SW_DEFAULTS556;memcpy(x.gesture556,a,sizeof a);
 x.edge_width=x.left_edge_width=25;x.left_edge_button=1;x.edge_swipe=x.left_edge_swipe=1;return x;
}
bool config_save_with_companion(const Config*c,const char*a,const char*b,char*,size_t){cfg=*c;return !rename(a,b);}
void layout_path(int p,char*a,size_t n){snprintf(a,n,"p%d.txt",p);}
"""+part('const int PROFILE_WEAPON','extern "C" bool touch_weapon_layout_load_fallback').replace('const int UNIVERSAL_LAYOUT = TOUCH_UNIVERSAL_PROFILE;','')+part('static const struct { int profile, action[14];','void install_weapon_layout')+r"""
int main(){
 for(int p:{4,5,9}){char path[96];layout_path(p,path,sizeof path);FILE*fp=fopen(path,"w");fputs("ranged",fp);fclose(fp);}
 cfg.touch_vibration=7;cfg.ldn_port=1234;
 memset(cfg.touch_weapon_combo,1,sizeof cfg.touch_weapon_combo);
 assert(migrate568());
 assert(cfg.touch_vibration==0 && cfg.ldn_port==1234);
 for(int p=0;p<15;p++){
   assert(equipped568(PROFILE_WEAPON[p],0)==p);
   auto l=factory568(p); assert(l.swipe.valid());
   bool reset=p!=4 && p!=5 && p!=9;
   assert((reinterpret_cast<unsigned char*>(cfg.touch_weapon_combo[p])[0]==0)==reset);
 }
 assert(equipped568(-1,7)==7);
 FILE*f=fopen("p0.txt","a");fputs("custom",f);fclose(f);
 cfg.touch_vibration=1;assert(migrate568() && cfg.touch_vibration==1);
}
"""
driver=(root/'tests/run_detail541.py').read_text('utf8')
exec(driver[driver.index("(out/'test.cpp').write_text"):])
for p in (4,5,9):assert Path(f"p{p}.txt").read_text()=="ranged"
reference=None
for p,name in enumerate('大剑 片手剑 大锤 长枪 - - 太刀 斩击斧 铳枪 - 双剑 - 虫棍 盾斧'.split()):
 if name=='-':continue
 def fields(path):return {a[0]:a[1:] for line in path.read_text('utf8').splitlines() if (a:=line.split())}
 x=fields(Path(f'p{p}.txt'))
 y=fields(Path.home()/'Downloads'/{6:'MHGU-太刀新按键配置.txt',12:'MHGU-虫棍新按键配置 (1).txt'}.get(p,f'MHGU-{name}按键配置.txt'))
 assert x.pop('gesture_map')==y['gesture_map'] and x.pop('y_swipe')[1:]==y['y_swipe'][1:]
 if p==0:assert 'custom' in x;x.pop('custom')
 if reference is None:reference=x
 assert reference==x
print('PASS: 140 actions, shared defaults, profile mapping, one-time migration')
