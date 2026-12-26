from pathlib import Path
import subprocess,json
r=Path(__file__).resolve().parents[1];out=r/'build/payload656';out.mkdir(parents=True,exist_ok=True)
jdk=r.parent/'apk_work/tools/jdk/jdk-17.0.20.1+1/bin'
files={
'android/content/Context.java':'''package android.content;public class Context {private java.io.File root;public Context(java.io.File r){root=r;}public java.io.File getNoBackupFilesDir(){return root;}}''',
'android/util/Log.java':'''package android.util;public class Log {public static int w(String a,String b,Throwable c){return 0;}}''',
'com/mhgu/xth/RetiredPayload656.java':(r/'src/android/app/src/main/java/com/mhgu/xth/RetiredPayload656.java').read_text('utf8'),
'com/mhgu/xth/Test656.java':r'''package com.mhgu.xth;
import java.nio.file.*;import java.io.*;
public class Test656 {
 static void check(boolean b){if(!b)throw new AssertionError();}
 public static void main(String[] args)throws Exception{
  Path p=Paths.get(args[0]);Files.createDirectories(p);
  Path no=p.resolve("no_backup"),root=no.resolve("fsr4"),outside=p.resolve("player-files");
  Files.createDirectories(root.resolve("hash/models"));Files.createDirectories(outside);
  Path dll=outside.resolve("Lossless.dll"),mod=outside.resolve("mod.zip"),config=no.resolve("settings.ini");
  Files.writeString(dll,"keep");Files.writeString(mod,"keep");Files.writeString(config,"keep");
  Files.writeString(root.resolve("hash/models/model.wpack"),"retired");
  Files.writeString(root.resolve("hash/cache.bin"),"retired");
  boolean symlinks=false;
  try{Files.createSymbolicLink(root.resolve("external"),outside.toAbsolutePath());symlinks=true;}catch(IOException|UnsupportedOperationException|SecurityException e){}
  RetiredPayload656.remove(root);check(!Files.exists(root));
  check(Files.readString(dll).equals("keep")&&Files.readString(mod).equals("keep")&&Files.readString(config).equals("keep"));
  RetiredPayload656.remove(root);
  Files.createDirectories(root);RetiredPayload656.remove(root);check(!Files.exists(root));
  Files.createDirectories(root.resolve("old"));Files.writeString(root.resolve("old/graph.bin"),"retired");
  RetiredPayload656.clean(new android.content.Context(no.toFile()));
  for(int i=0;i<200&&Files.exists(root);i++)Thread.sleep(10);
  check(!Files.exists(root)&&Files.exists(dll)&&Files.exists(mod)&&Files.exists(config));
  System.out.println("PASS missing/empty/nested cache, async cleanup, protected siblings; symlink exercised="+symlinks);
 }
}'''}
for name,text in files.items():
 p=out/name;p.parent.mkdir(parents=True,exist_ok=True);p.write_text(text,'utf8')
p=subprocess.run([str(jdk/'javac.exe'),'-encoding','UTF-8','-d',str(out/'classes'),*[str(out/n) for n in files]],capture_output=True);(out/'compile.log').write_bytes(p.stdout+p.stderr);assert not p.returncode,p.stdout+p.stderr
p=subprocess.run([str(jdk/'java.exe'),'-cp',str(out/'classes'),'com.mhgu.xth.Test656',str(out/'fixture')],capture_output=True,timeout=10);(out/'test.log').write_bytes(p.stdout+p.stderr);assert not p.returncode,p.stdout+p.stderr
s=files['com/mhgu/xth/RetiredPayload656.java'];assert 'FileVisitOption.FOLLOW_LINKS' not in s and '.resolve("fsr4")' in s and 'getNoBackupFilesDir()' in s
result=dict(nested_cache_deleted=True,missing_and_empty_safe=True,async_cleanup_tested=True,player_files_dll_settings_preserved=True,symlink_test_exercised=b'exercised=true' in p.stdout,walk_does_not_follow_links=True)
(out/'results.json').write_text(json.dumps(result,indent=2),'utf8');print(p.stdout.decode(),result)

