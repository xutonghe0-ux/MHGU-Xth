from pathlib import Path
import subprocess,json,shutil
r=Path(__file__).resolve().parents[1];out=r/'build/install657';out.mkdir(parents=True,exist_ok=True)
jdk=r.parent/'apk_work/tools/jdk/jdk-17.0.20.1+1/bin'
files={
'android/content/Context.java':'''package android.content;public class Context {public android.content.pm.PackageInfo info=new android.content.pm.PackageInfo();public android.content.pm.PackageManager getPackageManager(){return new android.content.pm.PackageManager(info);}public String getPackageName(){return "com.mhgu.xth";}}''',
'android/content/pm/PackageInfo.java':'''package android.content.pm;public class PackageInfo {public long firstInstallTime=1,lastUpdateTime=2,versionCode=65700;public long getLongVersionCode(){return versionCode;}}''',
'android/content/pm/PackageManager.java':'''package android.content.pm;public class PackageManager {private PackageInfo info;public PackageManager(PackageInfo i){info=i;}public PackageInfo getPackageInfo(String name,int flags){return info;}}''',
'android/util/Log.java':'''package android.util;public class Log {public static int w(String a,String b,Throwable c){System.err.println(b);return 0;}}''',
'com/mhgu/xth/HbgInstall657.java':(r/'src/android/app/src/main/java/com/mhgu/xth/HbgInstall657.java').read_text('utf8'),
'com/mhgu/xth/TestInstall657.java':r'''package com.mhgu.xth;
import java.nio.file.*;import android.content.Context;
public class TestInstall657 {
 static void check(boolean b){if(!b)throw new AssertionError();}
 public static void main(String[] args)throws Exception{
  Path root=Paths.get(args[0]);Files.createDirectories(root);Path layouts=root.resolve("touch_layouts");
  Files.createDirectories(layouts.resolve("weapon_04"));Files.createDirectories(layouts.resolve("weapon_06"));
  Path hbg=layouts.resolve("weapon_04/layout.txt"),ls=layouts.resolve("weapon_06/layout.txt"),config=root.resolve("mhgurecomp.ini");
  Files.writeString(hbg,"custom HBG");Files.writeString(ls,"custom LS");Files.writeString(config,"player preferences");
  Context c=new Context();HbgInstall657.prepare(c,root.toFile());Path marker=layouts.resolve("xth657.install");
  String first=Files.readString(marker);check(first.equals("Xth-0.2.8/65700/1/2"));
  long timestamp=Files.getLastModifiedTime(marker).toMillis();Thread.sleep(30);HbgInstall657.prepare(c,root.toFile());check(Files.getLastModifiedTime(marker).toMillis()==timestamp);
  c.info.lastUpdateTime=3;HbgInstall657.prepare(c,root.toFile());check(!Files.readString(marker).equals(first));
  c.info.versionCode=65800;HbgInstall657.prepare(c,root.toFile());check(Files.readString(marker).equals("Xth-0.2.8/65800/1/3"));
  check(Files.readString(hbg).equals("custom HBG")&&Files.readString(ls).equals("custom LS")&&Files.readString(config).equals("player preferences"));
  Path other=root.resolve("other-home");HbgInstall657.prepare(c,other.toFile());check(Files.isRegularFile(other.resolve("touch_layouts/xth657.install")));
  check(!Files.exists(layouts.resolve("xth657.install.pending")));
  System.out.println("PASS package install identity, normal-launch stability, same-version reinstall, upgrade, selected home, no layout/config writes");
 }
}'''}
for name,text in files.items():
 p=out/name;p.parent.mkdir(parents=True,exist_ok=True);p.write_text(text,'utf8')
p=subprocess.run([str(jdk/'javac.exe'),'-encoding','UTF-8','-d',str(out/'classes'),*[str(out/n) for n in files]],capture_output=True);(out/'compile.log').write_bytes(p.stdout+p.stderr);assert not p.returncode,p.stdout+p.stderr
p=subprocess.run([str(jdk/'java.exe'),'-cp',str(out/'classes'),'com.mhgu.xth.TestInstall657',str(out/'fixture')],capture_output=True,timeout=10);(out/'test.log').write_bytes(p.stdout+p.stderr);assert not p.returncode,p.stdout+p.stderr
activity=(r/'src/android/app/src/main/java/com/mhgu/xth/GameActivity.java').read_text('utf8');assert 'HbgInstall657.prepare(this,home);' in activity
result=dict(install_identity_tested=True,normal_start_does_not_rewrite=True,same_version_reinstall_detected=True,package_upgrade_detected=True,selected_home_supported=True,token_only_no_layout_or_config_writes=True,device_tested=False)
(out/'results.json').write_text(json.dumps(result,indent=2),'utf8');print(p.stdout.decode(),result)
