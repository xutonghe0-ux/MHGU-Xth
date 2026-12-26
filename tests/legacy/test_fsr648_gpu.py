from pathlib import Path
import os,subprocess,sys
r=Path(__file__).resolve().parents[1];o=r/'build/fsr648-host';
if '--half' in sys.argv:o=o/'half'
o.mkdir(parents=True,exist_ok=True);s=r/'src/tests/fsr648_host'
vc=r'C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat'
p=subprocess.run(f'call "{vc}" >nul && set',shell=True,capture_output=True,text=True,check=True);env=os.environ.copy()
for line in p.stdout.splitlines():
 k,sep,v=line.partition('=')
 if sep:env[k]=v
env['TEMP']=env['TMP']=str(o)
compiler=Path(next(v for k,v in env.items() if k.lower()=='vctoolsinstalldir'))/'bin/Hostx64/x64/cl.exe'
vk=Path('C:/VulkanSDK/1.4.341.1')
cmd=[str(compiler),'/nologo','/std:c11','/utf-8','/Od','/I'+str(s),'/I'+str(r/'src/tests/fsr643_host'),'/I'+str(vk/'Include'),str(s/'test.c'),str(vk/'Lib/vulkan-1.lib'),'/Fe'+str(o/'test.exe'),'/Fo'+str(o)+'\\']
if '--half' in sys.argv:cmd.extend(['/DXTH_SOURCE_W=1584','/DXTH_SOURCE_H=720'])
p=subprocess.run(cmd,env=env,capture_output=True);(o/'compile.log').write_bytes(p.stdout+p.stderr)
if p.returncode:print((p.stdout+p.stderr).decode(errors='replace'))
p.check_returncode()
p=subprocess.run([str(o/'test.exe')],cwd=o,env=env,capture_output=True,timeout=180);(o/'gpu.log').write_bytes(p.stdout+p.stderr);print((p.stdout+p.stderr).decode(errors='replace'));p.check_returncode()
