from pathlib import Path
import os,subprocess,zipfile,shutil,hashlib,json,re
ROOT=Path(__file__).resolve().parents[1];SRC=ROOT/'src';B=ROOT/'build/apk';B.mkdir(parents=True,exist_ok=True)
(ROOT/'release').mkdir(parents=True,exist_ok=True)
BUILD_TAG=os.environ.get('MHGU_RELEASE_TAG','fix657')
VERSION_CODE=os.environ.get('MHGU_VERSION_CODE','65700')
VERSION_NAME=os.environ.get('MHGU_VERSION_NAME','0.2.8')
TOOLS=Path(r'E:\BaiduNetdiskDownload\MHGU\apk_work\tools');BT=TOOLS/'bt/android-14';JDK=TOOLS/'jdk/jdk-17.0.20.1+1/bin';SDK=Path(r'E:\mhgu-build-relink\sdk');MAIN=SRC/'android/app/src/main'
def run(args,name):
 p=subprocess.run([str(x) for x in args],capture_output=True);(B/(name+'.log')).write_bytes(p.stdout+p.stderr)
 if p.returncode: print((p.stdout+p.stderr).decode('utf8',errors='replace')[-5000:]);raise RuntimeError(name+' failed')
 print(name,'OK')
run([BT/'aapt2.exe','compile','--dir',MAIN/'res','-o',B/'resources.zip'],'resources')
run([BT/'aapt2.exe','link','-o',B/'base.apk','-I',SDK/'platform/android-35/android.jar','--manifest',MAIN/'AndroidManifest.xml','--java',B/'gen','--min-sdk-version','28','--target-sdk-version','35','--version-code',VERSION_CODE,'--version-name',VERSION_NAME,'--auto-add-overlay','-R',B/'resources.zip'],'resource-link')
classes=B/('classes-'+BUILD_TAG);classes.mkdir(exist_ok=True)
sources=list((MAIN/'java').rglob('*.java'))+list((B/'gen').rglob('*.java'))
(B/'sources.txt').write_text('\n'.join('"'+str(p).replace('\\','/')+'"' for p in sources),encoding='utf8')
libs=[SDK/'lib/junrar-8.1.2.jar',SDK/'lib/slf4j-api-2.0.17.jar',SDK/'lib/slf4j-nop-2.0.17.jar']
libs += sorted((SRC/'android/app/libs').glob('*.jar'))
cp=';'.join(str(x) for x in [SDK/'platform/android-35/android.jar',*libs,BT/'core-lambda-stubs.jar'])
run([JDK/'javac.exe','-encoding','UTF-8','-source','17','-target','17','-nowarn','-Xlint:none','-d',classes,'-cp',cp,'@'+str(B/'sources.txt')],'javac')
run([JDK/'jar.exe','cf',B/'classes.jar','-C',classes,'.'],'classes-jar')
dex=B/('dex-'+BUILD_TAG);dex.mkdir(exist_ok=True)
# Android 14's bundled D8 fails on anonymous-class debug metadata in Junrar.
# Strip optional class debug metadata in a build-local copy; all executable instructions are preserved.
run([JDK/'javac.exe','--add-exports','java.base/jdk.internal.org.objectweb.asm=ALL-UNNAMED','-d',B,ROOT/'scripts/StripClassMetadata.java'],'metadata-tool')
cleanlibs=[]
for lib in libs:
    clean=B/(lib.stem+'-clean.jar')
    run([JDK/'java.exe','--add-exports','java.base/jdk.internal.org.objectweb.asm=ALL-UNNAMED','-cp',B,'StripClassMetadata',lib,clean],lib.stem+'-metadata')
    cleanlibs.append(clean)
run([JDK/'java.exe','-cp',BT/'lib/d8.jar','com.android.tools.r8.D8','--release','--min-api','28','--lib',SDK/'platform/android-35/android.jar','--output',dex,B/'classes.jar',*cleanlibs],'dex')
# Match Java and JNI; reuse only unchanged packaged dependencies/assets from the Relink build.
assets=B/'assets';shutil.copytree(Path(r'E:\mhgu-build-relink\apkbuild\assets'),assets,dirs_exist_ok=True)
shutil.copytree(MAIN/'assets/forge-v2.0.0',assets/'forge-v2.0.0',dirs_exist_ok=True)
shutil.copy2(MAIN/'assets/hub_chat.png',assets/'hub_chat.png')
subprocess.run([os.sys.executable, str(ROOT/'scripts/pack_pipelines642.py')], check=True)
shutil.copy2(MAIN/'assets/pipelines.list',assets/'pipelines.list')
shutil.copytree(MAIN/'assets/licenses',assets/'licenses',dirs_exist_ok=True)
# Keep initial cache seeding compatible with Relink translator; the runtime key itself is unique to this merge.
(assets/'gamelib_id.txt').write_text((MAIN/'assets/gamelib_id.txt').read_text(encoding='ascii'),encoding='ascii')
(assets/'merge-build.txt').write_text(f'MHGU Xth {VERSION_NAME}; {BUILD_TAG}; offline speech.\n',encoding='utf8')
for name in ('changelog.zh.txt','changelog.en.txt'):
 shutil.copy2(MAIN/'assets'/name,assets/name)
(assets/'licenses/A265-NOTICES.txt').write_text((ROOT.parent/'audit_A265/a265/THIRD_PARTY_NOTICES').read_text('utf8'),encoding='utf8')
native=B/'libs/arm64-v8a';native.mkdir(parents=True,exist_ok=True)
orig=Path(r'E:\mhgu-build-relink\apkbuild\libs\arm64-v8a')
for p in orig.glob('*.so'):
 if p.name in ('libmain.so','libmhgugame.so') or p.name.startswith('libQnn'):continue
 shutil.copyfile(p,native/p.name)
shutil.copyfile(ROOT/'build/native/libmain.so',native/'libmain.so')
strip=Path(r'E:\BaiduNetdiskDownload\MHGU\ndk\android-ndk-r26d\toolchains\llvm\prebuilt\windows-x86_64\bin\llvm-strip.exe')
run([strip,'--strip-unneeded',native/'libmain.so'],'strip')
unsigned=B/'unsigned.apk'
with zipfile.ZipFile(B/'base.apk') as zin, zipfile.ZipFile(unsigned,'w',zipfile.ZIP_DEFLATED,compresslevel=9) as z:
 for i in zin.infolist():z.writestr(i,zin.read(i.filename))
 for p in sorted(dex.glob('*.dex')):z.write(p,p.name)
 for p in sorted(native.glob('*.so')):
  if p.name != 'libmhgugame.so' and not p.name.startswith('libQnn'): z.write(p,'lib/arm64-v8a/'+p.name)
 for p in sorted(assets.rglob('*')):
  if p.is_file() and p.relative_to(assets).parts[0] not in ('asr','forge-v1.5.1','fsr4') and not any(x.lower() in ('fsr412_lite','qnn') for x in p.relative_to(assets).parts):
   z.write(p,'assets/'+p.relative_to(assets).as_posix())
with zipfile.ZipFile(unsigned) as check:
 assert check.read('lib/arm64-v8a/libmain.so') == (native/'libmain.so').read_bytes()
 assert check.read('assets/changelog.zh.txt') == (MAIN/'assets/changelog.zh.txt').read_bytes()
 assert VERSION_NAME.encode() in check.read('lib/arm64-v8a/libmain.so')
 assert (VERSION_NAME+'-'+BUILD_TAG).encode() in check.read('lib/arm64-v8a/libmain.so')
run([BT/'zipalign.exe','-f','-p','4',unsigned,B/'aligned.apk'],'zipalign')
# Read the existing authorized local build credential without logging or copying it into this project.
reference=Path(r'E:\BaiduNetdiskDownload\MHGU\handoff_a153\scripts\016_a087_pack.py').read_text('utf8')
passwords=re.findall(r'"pass:([^"\r\n]+)"',reference)
assert len(passwords)==2
release=ROOT/f'release/MHGU-Xth-{VERSION_NAME}-{BUILD_TAG}.apk'
release.parent.mkdir(parents=True,exist_ok=True)
run([JDK/'java.exe','-jar',BT/'lib/apksigner.jar','sign','--ks',TOOLS/'mhgu.keystore','--ks-key-alias','mhgu','--ks-pass','pass:'+passwords[0],'--key-pass','pass:'+passwords[1],'--out',release,B/'aligned.apk'],'sign')
run([JDK/'java.exe','-jar',BT/'lib/apksigner.jar','verify','--verbose','--print-certs',release],'verify')
run([JDK/'java.exe','-jar',BT/'lib/apksigner.jar','verify','--print-certs',Path(r'E:\mhgu-build-016\release\MHGU-0.2.0-A265.apk')],'original-cert')
a=(B/'verify.log').read_text('utf8',errors='replace');b=(B/'original-cert.log').read_text('utf8',errors='replace')
cert=lambda s:re.search(r'certificate SHA-256 digest: (\w+)',s).group(1)
report={'apk':str(release),'bytes':release.stat().st_size,'sha256':hashlib.sha256(release.read_bytes()).hexdigest(),'same_signing_certificate_as_A265':cert(a)==cert(b),'device_tested':False}
(ROOT/'release/build-result.json').write_text(json.dumps(report,ensure_ascii=False,indent=2),encoding='utf8');print(json.dumps(report,ensure_ascii=False,indent=2))

















if os.environ.get("MHGU_BUILD_MODEL_PACKS") == "1":
    model_files = [
        ("Tiny", MAIN / "assets/asr/ggml-tiny-q5_1.bin", "818710568da3ca15689e31a743197b522007872ff9576237bda97bd1b469c3d7"),
        ("Base", ROOT.parent / "语言模型/ggml-base-q5_1.bin", "422f1ae452ade6f30a004d7e5c6a43195e4433bc370bf23fac9cc591f01a8898"),
        ("Small", ROOT.parent / "语言模型/ggml-small-q5_1.bin", "ae85e4a935d7a567bd102fe55afc16bb595bdb618e11b2fc7591bc08120411bb"),
    ]
    manifest = B / "model-manifest.xml"
    for tier, model, expected in model_files:
        with model.open("rb") as stream:
            if stream.read(4) != b"lmgg":
                raise RuntimeError(f"Invalid Whisper model header: {model.name}")
            stream.seek(0)
            if hashlib.file_digest(stream, "sha256").hexdigest() != expected:
                raise RuntimeError(f"Unexpected model checksum: {model.name}")
        manifest.write_text(
            '<manifest xmlns:android="http://schemas.android.com/apk/res/android" '
            'package="com.mhgu.xth.speechmodel"><application android:hasCode="false" '
            f'android:allowBackup="false" android:label="MHGU Xth {tier} Q5"/></manifest>',
            encoding="utf8",
        )
        unsigned_model = B / "model-unsigned.apk"
        aligned_model = B / "model-aligned.apk"
        output = release.parent / f"MHGU-Xth-Speech-{tier}-Q5.apk"
        run([BT/"aapt2.exe", "link", "-o", unsigned_model, "-I", SDK/"platform/android-35/android.jar",
             "--manifest", manifest, "--min-sdk-version", "28", "--target-sdk-version", "35",
             "--version-code", "1", "--version-name", "1.0"], f"{tier}-manifest")
        entry = "assets/asr/" + model.name
        with zipfile.ZipFile(unsigned_model, "a", zipfile.ZIP_STORED) as archive:
            archive.write(model, entry)
        run([BT/"zipalign.exe", "-f", "4", unsigned_model, aligned_model], f"{tier}-align")
        run([JDK/"java.exe", "-jar", BT/"lib/apksigner.jar", "sign", "--ks", TOOLS/"mhgu.keystore",
             "--ks-key-alias", "mhgu", "--ks-pass", "pass:"+passwords[0], "--key-pass", "pass:"+passwords[1],
             "--out", output, aligned_model], f"{tier}-sign")
        run([JDK/"java.exe", "-jar", BT/"lib/apksigner.jar", "verify", "--print-certs", output], f"{tier}-verify")
        assert cert((B/f"{tier}-verify.log").read_text("utf8")) == cert(a)
        with zipfile.ZipFile(output) as archive, archive.open(entry) as stream:
            assert hashlib.file_digest(stream, "sha256").hexdigest() == expected


