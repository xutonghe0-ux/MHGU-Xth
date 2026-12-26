from pathlib import Path
import os,subprocess,shutil
root=Path(__file__).resolve().parents[1]
out=root.parent/'build/default563';out.mkdir(exist_ok=True)
shutil.copyfile(root/'tests/default563.txt',out/'supplied.txt')
base=(root/'tests/run_share560.py').read_text('utf8')
exec(base[:base.index('source=r"""')].replace("build/share560","build/default563"))
exec(base[base.index('source=r"""'):base.index('struct State{Layout layout')]+'"""')
source+=r"""
constexpr uint64_t MS=1000000ull;
struct ImVec2{float x,y;};
struct Geo{ImVec2 c;float r;};
"""+part('static float gearStep562','Geo place(')+part('constexpr int DEFAULT_ATTACK_RANGE','Layout defaults(')+r"""
int main(){
 Layout supplied{},factory{};
 Config c{};int actions[]=SW_DEFAULTS556;memcpy(c.gesture556,actions,sizeof actions);
 assert(load_layout_file(&supplied,"supplied.txt",nullptr,&c));
 for(int i=0;i<C_COUNT;i++){factory.x[i]=DEFS[i].x;factory.y[i]=DEFS[i].y;factory.scale[i]=factory.opacity[i]=1;}
 for(float &v:factory.zscale)v=1;
 factory.arcPct543=380;factory.arcDeg543=90;
 factory.touch_camera=1;factory.touch_combo_simultaneous=1;factory.touch_auto_r=1;factory.touch_button_camera=TOUCH_DRAG_RADIUS;factory.lock_on=1;
 village_defaults(factory);
 assert(!memcmp(actions,c.gesture556,sizeof actions)&&c.edge_width==25&&c.left_edge_width==25&&c.edge_button==0&&c.left_edge_button==1);
 assert(save_layout_file(factory,"factory.txt",nullptr,&c));
 uint64_t since=0,prev=0,tap=0;float slide=0;
 auto frame=[&](int ms,bool show=true){return slide=gearStep562(slide,show,ms*MS,tap,since,prev);};
 assert(frame(1)==0&&frame(10001)==0&&frame(10101)==.5f&&frame(10201)==1);
 for(float h:{720.f,1080.f,1264.f,1440.f})for(float scale:{.5f,1.f,2.2f}){
   Geo g{{1.1851f*h,.0486f*h},.04f*scale*h};auto hidden=gearPosition562(g,slide);
   assert(fabsf((hidden.c.y+g.r)/(2*g.r)-.2f)<.0001f&&hidden.c.x==g.c.x);
   assert(gearPosition562(g,0).c.y==g.c.y);
 }
 tap=11000*MS;assert(frame(11100)==.5f&&frame(11200)==0&&frame(21000)==0&&frame(21200)==1);
 assert(frame(21250,false)==0&&frame(30000)==0);
}
"""
os.chdir(out)
driver=(root/'tests/run_detail541.py').read_text('utf8')
exec(driver[driver.index("(out/'test.cpp').write_text"):])
def rows(f):
 return [s for s in Path(f).read_text('utf8').splitlines()]
a,b=rows('supplied.txt'),rows('factory.txt')
assert b.count('wheel_aim565 100 0')==1
b.remove('wheel_aim565 100 0')
for key in ('hp','stamina','gauge'):
 b.remove('hud_'+key+' 0.0 0.0 1')
 b.remove('hud_scale_'+key+' 1.000 0 1')
assert a==b,(set(a)-set(b),set(b)-set(a))
print('PASS',len(a),'layout rows and gear animation')

