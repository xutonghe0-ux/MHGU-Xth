from pathlib import Path
import subprocess,os,sys,hashlib,json
r=Path(__file__).resolve().parents[1];o=r/'build/lsfg645-host';o.mkdir(parents=True,exist_ok=True);s=r/'src/tests/lsfg645_host';a=r/'src/third_party/lsfg'
if '--wide' in sys.argv:o=o/'wide';o.mkdir(exist_ok=True)
dll=Path(sys.argv[1] if len(sys.argv)>1 else os.environ['XTH_LOSSLESS_DLL'])
vc=r'C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat'
p=subprocess.run(f'call "{vc}" >nul && set',shell=True,capture_output=True,text=True,check=True);env=os.environ.copy()
for line in p.stdout.splitlines():
 k,sep,v=line.partition('=')
 if sep:env[k]=v
compiler=r.parent/'ndk/android-ndk-r26d/toolchains/llvm/prebuilt/windows-x86_64/bin/clang-cl.exe'
vk=Path('C:/VulkanSDK/1.4.341.1')
cmd=[str(compiler),'/nologo','/std:c11','/utf-8','/Od','/I'+str(r/'src/tests/fsr643_host'),'/I'+str(vk/'Include'),str(s/'test.c'),str(a/'lsfg_chain.c'),str(a/'lsfg_dll.c'),'/c','/Fo'+str(o)+'\\']
if '--wide' in sys.argv:cmd.extend(['/DXTH_TEST_W=3168','/DXTH_TEST_H=1440'])
p=subprocess.run(cmd,env=env,capture_output=True);(o/'compile.log').write_bytes(p.stdout+p.stderr)
if p.returncode:print((p.stdout+p.stderr).decode(errors='replace'))
p.check_returncode()
link=Path(next(v for k,v in env.items() if k.lower()=='vctoolsinstalldir'))/'bin/Hostx64/x64/link.exe'
p=subprocess.run([str(link),'/NOLOGO','/OUT:'+str(o/'test.exe'),str(o/'test.obj'),str(o/'lsfg_chain.obj'),str(o/'lsfg_dll.obj'),str(vk/'Lib/vulkan-1.lib')],env=env,capture_output=True)
(o/'link.log').write_bytes(p.stdout+p.stderr)
if p.returncode:print((p.stdout+p.stderr).decode(errors='replace'))
p.check_returncode()
p=subprocess.run([str(o/'test.exe'),str(dll)],cwd=o,env=env,capture_output=True,timeout=240);(o/'gpu.log').write_bytes(p.stdout+p.stderr);print((p.stdout+p.stderr).decode(errors='replace'));p.check_returncode()
(o/'results.json').write_text(json.dumps(dict(user_dll_sha256=hashlib.sha256(dll.read_bytes()).hexdigest(),dll_distributed=False,real_gpu_execution=True,android_device_test=False),indent=2),'utf8')
