"""Build and run settings persistence and translation checks with the installed host toolchain."""
from pathlib import Path
import os
import shutil
import subprocess
import sys

project = Path(__file__).resolve().parents[1]
workspace = Path(os.environ.get('MHGU_TEST_WORKSPACE', str(Path(__file__).resolve().parents[1])))
deps = Path(os.environ.get('MHGU_TEST_DEPS', str(workspace / 'analysis' / 'host-test-deps')))
output = Path(os.environ.get('MHGU_SETTINGS_HOST_OUTPUT', workspace / 'analysis/relink-compatible-build/host-settings'))
output.mkdir(parents=True, exist_ok=True)
vcvars = os.environ.get('VCVARS64', r'C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat')
setup = subprocess.run(f'call "{vcvars}" >nul && set', shell=True, capture_output=True, text=True, check=True)
env = os.environ.copy()
for line in setup.stdout.splitlines():
    key, sep, value = line.partition('=')
    if sep and key:
        env[key] = value
compiler = Path(os.environ.get('ANDROID_NDK_HOME', str(Path(os.environ.get('LOCALAPPDATA', '')) / 'Android/Sdk/ndk/27.0.12077973'))) / 'toolchains/llvm/prebuilt/windows-x86_64/bin/clang.exe'
sdl = deps / 'SDL3-3.4.18'
exe = output / 'test-settings.exe'
args = [str(compiler), '--target=x86_64-pc-windows-msvc', '-fuse-ld=link', '-std=c17',
        '-D_CRT_SECURE_NO_WARNINGS', '-D_CRT_NONSTDC_NO_DEPRECATE', '-DW_OK=2', '-Wno-deprecated-declarations',
        '-I' + str(deps), '-I' + str(project / 'runtime'), '-I' + str(sdl / 'include'),
        str(project / 'tests' / 'test_merge399_settings.c'), str(project / 'runtime' / 'config.c'),
        str(project / 'runtime' / 'config_store.c'), str(sdl / 'lib' / 'x64' / 'SDL3.lib'), '-o', str(exe)]
subprocess.run([r'C:/Program Files (x86)/Microsoft Visual Studio/2022/BuildTools/VC/Tools/MSVC/14.44.35207/bin/Hostx64/x64/lib.exe','/nologo','/machine:x64','/def:'+str(deps/'SDL3-3.4.18/lib/x64/SDL3.def'),'/out:'+str(deps/'SDL3-3.4.18/lib/x64/SDL3.lib')],env=env,check=True,capture_output=True)
build = subprocess.run(args, env=env, cwd=output, capture_output=True, timeout=60)
(output / 'settings-build.log').write_bytes(build.stdout + build.stderr)
print((build.stdout + build.stderr).decode('utf-8', errors='replace'), end='')
build.check_returncode()
shutil.copy2(sdl / 'lib' / 'x64' / 'SDL3.dll', output / 'SDL3.dll')
result=subprocess.run([str(exe),str(output/'merge399.ini')],env=env,cwd=output,capture_output=True,timeout=30)
(output/'merge399.log').write_bytes(result.stdout+result.stderr)
print(result.stdout.decode('utf8',errors='replace'));result.check_returncode()
# Pure SGSR2 layout/math checks using the same host environment.
subprocess.run([str(compiler),'--target=x86_64-pc-windows-msvc','-fuse-ld=link',str(project/'tests/test_sgsr2.c'),'-o',str(output/'sgsr2.exe')],env=env,check=True)
subprocess.run([str(output/'sgsr2.exe')],env=env,check=True)
