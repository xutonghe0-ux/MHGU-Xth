from pathlib import Path
import os,subprocess
r=Path(__file__).resolve().parents[1];w=r.parent;out=r/'build';out.mkdir(exist_ok=True)
version=os.environ.get('MHGU_VERSION_NAME','0.2.8-fix657')
cm=w/'apk_work/tools/cmake322/bin/cmake.exe'
args=[str(cm),'-S',str(r/'src/native'),'-B',str(out/'native'),'-G','Ninja',
 '-DCMAKE_MAKE_PROGRAM='+str(cm.with_name('ninja.exe')),
 '-DCMAKE_TOOLCHAIN_FILE='+str(w/'ndk/android-ndk-r26d/build/cmake/android.toolchain.cmake'),
 '-DANDROID_ABI=arm64-v8a','-DANDROID_PLATFORM=android-28','-DCMAKE_BUILD_TYPE=Release',
 '-DMHGU_SRC='+str(r/'src'),
 '-DDEPS=E:/BaiduNetdiskDownload/apk/BaiduSyncdisk/MHGU/apk_work/gq_test-016/src/relink-0.2.4/deps/out/arm64-v8a',
 '-DMHGU_GP_DIAGNOSTIC='+os.environ.get('MHGU_GP_DIAGNOSTIC','OFF'),
 '-DGAMELIB_ID='+(r/'src/android/app/src/main/assets/gamelib_id.txt').read_text(encoding='ascii').strip(),'-DSHADER_ID=a265024c00000006','-DMHGU_VERSION='+version]
env=os.environ.copy();env['TEMP']=str(out/'tmp');env['TMP']=env['TEMP']
args=[a.replace('\\','/') for a in args]
for name,cmd in [('configure',args),('compile',[str(cm),'--build',str(out/'native'),'--target','main','--','-j6'])]:
 p=subprocess.run(cmd,env=env,capture_output=True);(out/(name+'.log')).write_bytes(p.stdout+p.stderr)
 print(name,p.returncode)
 if p.returncode:print((p.stdout+p.stderr).decode('utf8',errors='replace')[-6000:]);p.check_returncode()



