from pathlib import Path
import os,subprocess,shutil
r=Path(__file__).resolve().parents[1]
ndk=Path(os.environ['ANDROID_NDK_HOME'])
deps=Path(os.environ.get('XTH_DEPS',str(r/'deps/out/arm64-v8a')))
cm=os.environ.get('CMAKE','cmake');ninja=os.environ.get('NINJA','ninja')
b=r/'build/native';b.mkdir(parents=True,exist_ok=True)
cmd=[cm,'-S',str(r/'src/native'),'-B',str(b),'-G','Ninja','-DCMAKE_MAKE_PROGRAM='+ninja,'-DCMAKE_TOOLCHAIN_FILE='+str(ndk/'build/cmake/android.toolchain.cmake'),'-DANDROID_ABI=arm64-v8a','-DANDROID_PLATFORM=android-28','-DANDROID_STL=c++_shared','-DCMAKE_BUILD_TYPE=Release','-DMHGU_SRC='+str(r/'src'),'-DDEPS='+str(deps),'-DGAMELIB_ID='+(r/'src/android/app/src/main/assets/gamelib_id.txt').read_text().strip(),'-DSHADER_ID=a265024c00000006','-DMHGU_VERSION=0.2.9-fix771-public']
env = os.environ.copy()
env["CARGO_TARGET_ARMV7A_NONE_EABI_RUSTFLAGS"] = "-Ctarget-feature=+vfp3,+d32,-neon,-soft-float"
subprocess.run([os.environ.get("XTH_CARGO", "cargo"), "build", "--locked", "--release",
                "--manifest-path", str(r/"src/runtime/gu/Cargo.toml"),
                "--target", "armv7a-none-eabi", "--target-dir", str(r/"build/gu")], env=env, check=True)
subprocess.run([x.replace(chr(92),'/') for x in cmd],check=True)
subprocess.run([cm,'--build',str(b),'--target','main','--parallel',os.environ.get('JOBS','6')],check=True)
j=r/'src/android/app/src/main/jniLibs/arm64-v8a';j.mkdir(parents=True,exist_ok=True)
for p in [b/'libmain.so',deps/'sdl3/lib/libSDL3.so',deps/'ffmpeg/lib/libmhguffmpeg.so',*list((b/'adrenotools').rglob('*.so'))]:shutil.copy2(p,j/p.name)
host='windows-x86_64' if os.name=='nt' else 'linux-x86_64'
shutil.copy2(ndk/('toolchains/llvm/prebuilt/'+host+'/sysroot/usr/lib/aarch64-linux-android/libc++_shared.so'),j/'libc++_shared.so')
assert not (j/'libmhgugame.so').exists()
print('Native public build staged. Build the APK with Gradle from src/android.')
