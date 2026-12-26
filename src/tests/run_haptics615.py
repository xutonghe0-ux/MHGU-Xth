from pathlib import Path
import subprocess,os
root=Path(__file__).resolve().parents[1];out=root.parent/'build/haptics615';out.mkdir(exist_ok=True,parents=True)
t=(root/'runtime/touch.cpp').read_text('utf8');a=t.index('    static uint32_t chargeOwner615;');b=t.index('    s.detected_weapon = weapon;',a);block=t[a:b]
src=r"""
#include <cassert>
#include <cstdint>
#include <cstdio>
uint32_t hunter=1;int level=0;bool quest=true;
uint32_t weapon_hunter(){return hunter;}int weapon_charge615(){return level;}
struct State{bool edit=false;}s;struct Tap{bool strong=false;}tap_after;
bool update(uint32_t h=1,bool menu=false,bool typing=false,bool edit=false,bool q=true){s.edit=edit;quest=q;tap_after.strong=false;
"""+block+r"""
return tap_after.strong;}
int main(){assert(!update());level=1;assert(update());assert(!update());level=2;assert(update());level=3;assert(update());level=2;assert(!update());level=3;assert(!update());level=0;assert(!update());level=1;assert(update());level=2;assert(!update(1,true));assert(update());level=3;assert(!update(1,false,true));assert(update());hunter=2;level=1;assert(update());puts("PASS greatsword native charge stage strong haptic once per stage, reset and context gates");}
"""
(out/'test.cpp').write_text(src,'utf8')
vc=r'C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat'
p=subprocess.run(f'call \"{vc}\" >nul && set',shell=True,capture_output=True,text=True,check=True);env=os.environ.copy()
for line in p.stdout.splitlines():
 k,sep,v=line.partition('=')
 if sep:env[k]=v
env['TEMP']=env['TMP']=str(out);compiler=Path(next(v for k,v in env.items() if k.lower()=='vctoolsinstalldir'))/'bin/Hostx64/x64/cl.exe'
p=subprocess.run([str(compiler),'/nologo','/std:c++17','/EHsc',str(out/'test.cpp'),'/Fe'+str(out/'test.exe')],env=env,capture_output=True)
if p.returncode:print((p.stdout+p.stderr).decode(errors='replace'))
p.check_returncode();p=subprocess.run([str(out/'test.exe')],capture_output=True)
print((p.stdout+p.stderr).decode(errors='replace'));p.check_returncode()
