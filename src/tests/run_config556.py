from pathlib import Path
import os,subprocess,re
root=Path(__file__).resolve().parents[1]
out=root.parent/'build/config556';out.mkdir(exist_ok=True)
rt=root/'runtime'
cfg=(rt/'config.c').read_text('utf8')
ui=(rt/'settings_panel.cpp').read_text('utf8')
h=(rt/'config.h').read_text('utf8')
def func(start):
 i=cfg.index(start);return cfg[i:cfg.index('\n}',i)+2]+'\n'
choices=re.search(r'#define SW_NAMES556 "([^"]+)"',cfg)[1]
assert choices.split(',')[:16]==['R','L','ZR','ZL','A','B','X','Y','L3','R3','Plus','Minus','Up','Down','Left','Right']
assert len(choices.split(','))==27
assert '右侧边缘侧滑' not in ui and '左侧边缘侧滑' not in ui and '超范围划动2组合键' not in ui
assert re.search(r'if\(c.touch_button_camera==TOUCH_DRAG_RADIUS\)\{\s+action\(r,"tf.gestures"',ui)
for i in range(14):assert cfg.count('F(gesture556[%d])'%i)==1
assert cfg.count('edge_values570, false, ERR_MISC')==2
source="""#include <cstdio>
#include <cstring>
#include <cctype>
#include <cassert>
"""+func('static void squash(')+func('static bool spelled(')+func('static void choice_name(')+h[h.index('enum { SW_OFF556'):h.index('enum { TOUCH_DRAG_COMBO_WINDOW')]+'''
int main(){
 const char *names="'''+choices+',HoldX+A,DirX,DirA,DirB,ReleaseDirX,ReleaseDirA,ReleaseDirB,ToggleR,PreR,PreX,PreA,PreXA,PreRB,PreRX,ArcRX,ArcRA,ToggleZL,PreXAStick,XAStick'+'''";
 int defaults[]=SW_DEFAULTS556;
 const char *expected[]={"X+A","Art1","Art2","Art3","R+X+A","Art1","Art2","Art3","R","R","X+A","R","Off","Off"};
 for(int i=0;i<SW_COUNT556;i++){
   char buf[96];int idx=-1;choice_name(names,i,buf,sizeof buf);squash(buf);
   assert(spelled(names,buf,&idx)&&idx==i);
 }
 for(int i=0;i<14;i++){
   char buf[96];choice_name(names,defaults[i],buf,sizeof buf);assert(!strcmp(buf,expected[i]));
 }
 puts("PASS 46 choices, 14 defaults, legacy ordering");
}
'''
base=Path(__file__).with_name('run_detail541.py').read_text('utf8')
exec(base[base.index("(out/'test.cpp').write_text"):])
