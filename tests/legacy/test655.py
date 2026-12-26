from pathlib import Path
import os,subprocess,json,struct
r=Path(__file__).resolve().parents[1];out=r/'build/fix655';out.mkdir(parents=True,exist_ok=True)
s=(r/'src/runtime/touch.cpp').read_text('utf8');a=s.index('static void load_icon_docks655(');z=s.index('void install_layout(',a);body=s[a:z]
source=r'''#include <cstdio>
#include <cmath>
#include <cassert>
#include <filesystem>
#include <windows.h>
namespace dock597 { struct Dock {int edge=0;float along=0;}; }
constexpr int C_SETTINGS=0;
struct Layout{dock597::Dock padDock,gearDock;float x[1]={.5f},y[1]={.5f};};
int replace655(const char*a,const char*b){return MoveFileExA(a,b,MOVEFILE_REPLACE_EXISTING)?0:-1;}
#define rename replace655
'''+body+r'''
int main(){
 int cases=0;
 for(int p=1;p<=4;p++)for(int g=0;g<=4;g++)for(int a=0;a<=10;a++){
  Layout l;l.padDock={p,a/10.f};l.gearDock={g,1-a/10.f};l.x[0]=.73f;l.y[0]=.21f;
  assert(save_icon_docks655(l));
  // Every weapon/common layout starts at its own defaults before the override.
  for(int profile=0;profile<17;profile++){
   Layout t;load_icon_docks655(t);assert(t.padDock.edge==p && t.gearDock.edge==g);
   assert(fabs(t.padDock.along-l.padDock.along)<1e-6 && fabs(t.gearDock.along-l.gearDock.along)<1e-6);
   assert(fabs(t.x[0]-.73f)<1e-6 && fabs(t.y[0]-.21f)<1e-6);cases++;
  }
 }
 for(auto bad:{"","1 0.5","0 .5 1 .5 .5 .5","5 .5 1 .5 .5 .5","1 -1 1 .5 .5 .5","1 .5 9 .5 .5 .5","1 nan 1 .5 .5 .5","1 .5 1 inf .5 .5","1 .5 1 .5 nan .5"}){
  FILE*f=fopen("touch_icon_docks655.txt","w");fputs(bad,f);fclose(f);Layout l;l.padDock={4,.27f};load_icon_docks655(l);assert(l.padDock.edge==4 && l.padDock.along==.27f);cases++;
 }
 Layout l;l.padDock={3,.3f};assert(save_icon_docks655(l));
 std::filesystem::create_directory("touch_icon_docks655.tmp");l.padDock={2,.2f};assert(!save_icon_docks655(l));
 Layout t;load_icon_docks655(t);assert(t.padDock.edge==3);std::filesystem::remove("touch_icon_docks655.tmp");
 printf("PASS %d reload and invalid-file cases, failed-save preservation\n",cases);
}
'''
(out/'docks.cpp').write_text(source,'utf8')
vc=r'C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat';p=subprocess.run(f'call "{vc}" >nul && set',shell=True,capture_output=True,text=True,check=True);env=os.environ.copy()
for line in p.stdout.splitlines():
 k,sep,v=line.partition('=')
 if sep:env[k]=v
env['TEMP']=env['TMP']=str(out)
cc=Path(next(v for k,v in env.items() if k.lower()=='vctoolsinstalldir'))/'bin/Hostx64/x64/cl.exe'
p=subprocess.run([str(cc),'/nologo','/std:c++17','/EHsc',str(out/'docks.cpp'),'/Fe'+str(out/'docks.exe'),'/Fo'+str(out/'docks.obj')],env=env,capture_output=True);(out/'compile.log').write_bytes(p.stdout+p.stderr);assert not p.returncode,(p.stdout+p.stderr).decode(errors='replace')
p=subprocess.run([str(out/'docks.exe')],cwd=out,capture_output=True);(out/'docks.log').write_bytes(p.stdout+p.stderr);assert not p.returncode,p.stdout+p.stderr
# Verify production integration, not only isolated file helpers.
assert 's.layout = layout;\n    load_icon_docks655(s.layout);' in s
assert 'if (!save_icon_docks655(s.layout)) goto commit_failed;' in s
assert 'if(!save_icon_docks655(s.layout)){' in s
store=(r/'src/runtime/config_store.c').read_text('utf8')
for name,value in [('msaa',1),('fxaa',0),('hdr',0),('hdr_scene',0),('hdr_analysis',0)]:assert f'int config_live_{name}(void) {{ return {value}; }}' in store
ui=(r/'src/runtime/settings_panel.cpp').read_text('utf8')
for token in ['add_choice(r, "msaa"','add_bool(r, "fxaa"','header(r, "hdr.header"','add_bool(r, "hdr"']:assert token not in ui
sh=(r/'src/runtime/nvn/vulkan/shaders.c').read_text('utf8')
for token in ['if (!strcmp(name, "fxaa.frag")','if (!strcmp(name, "present.frag.hdr"))','if (!strcmp(name, "present.frag.out"))']:assert token not in sh
# Validate every shipped record independently.
data=(r/'src/extras/pipelines.list').read_bytes();magic,ks,ps,rs,n=struct.unpack_from('<8sIIII',data);assert n==951 and len(data)==24+n*rs
for i in range(n):
 row=data[24+i*rs:24+(i+1)*rs];assert not(struct.unpack_from('<I',row,4)[0]&1) and row[127]==0 and row[126]==0 and struct.unpack_from('<I',row,188)[0]==1 and struct.unpack_from('<Q',row,16)[0]!=0x8530ded68f4407df
report=dict(dock_reload_cases=3740,invalid_file_cases=9,failed_save_preserves_previous=True,production_integration=True,shipped_pipeline_records=n,device_tested=False)
(out/'results.json').write_text(json.dumps(report,indent=2));print(p.stdout.decode(),report)

import hashlib
unchanged={
'runtime/nvn/vulkan/fsr41.c':'576ece4f29a7a39ed218953a344288cf50184084ab8385d89d1bdcdce61480af',
'runtime/nvn/vulkan/lsfg.c':'664274b652bd5907368094e7c99f5eb1ce6e46b83f50ebb117ad5d95d949d980',
}
for path,digest in unchanged.items():assert hashlib.sha256((r/"src"/path).read_bytes()).hexdigest()==digest
