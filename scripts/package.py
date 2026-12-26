from pathlib import Path
import os,subprocess,zipfile,shutil,urllib.request
r=Path(__file__).resolve().parents[1];b=r/'build/apk';b.mkdir(parents=True,exist_ok=True)
sdk=Path(os.environ['ANDROID_HOME']);bt=Path(os.environ.get('ANDROID_BUILD_TOOLS',str(sdk/'build-tools/35.0.0')))
jdk=Path(os.environ['JAVA_HOME'])/'bin';ext='.exe' if os.name=='nt' else '';main=r/'src/android/app/src/main'
def run(cmd):subprocess.run([str(x) for x in cmd],check=True)
run([bt/('aapt2'+ext),'compile','--dir',main/'res','-o',b/'resources.zip'])
run([bt/('aapt2'+ext),'link','-o',b/'base.apk','-I',sdk/'platforms/android-35/android.jar','--manifest',main/'AndroidManifest.xml','--java',b/'gen','--min-sdk-version','28','--target-sdk-version','35','--version-code','65800','--version-name','0.2.8','--auto-add-overlay','-R',b/'resources.zip'])
coords=['com/squareup/okhttp3/okhttp/4.12.0/okhttp-4.12.0.jar','com/squareup/okio/okio-jvm/3.6.0/okio-jvm-3.6.0.jar','org/jetbrains/kotlin/kotlin-stdlib/1.9.10/kotlin-stdlib-1.9.10.jar','org/jetbrains/kotlin/kotlin-stdlib-jdk7/1.9.10/kotlin-stdlib-jdk7-1.9.10.jar','org/jetbrains/kotlin/kotlin-stdlib-jdk8/1.9.10/kotlin-stdlib-jdk8-1.9.10.jar','org/jetbrains/annotations/13.0/annotations-13.0.jar']
libs=b/'java-libs';libs.mkdir(exist_ok=True)
for c in coords:
 p=libs/c.split('/')[-1]
 if not p.exists():p.write_bytes(urllib.request.urlopen('https://repo.maven.apache.org/maven2/'+c,timeout=60).read())
classes=b/'classes';classes.mkdir(exist_ok=True)
cp=os.pathsep.join(str(x) for x in [sdk/'platforms/android-35/android.jar',*libs.glob('*.jar'),bt/'core-lambda-stubs.jar'])
sources=list((main/'java').rglob('*.java'))+list((b/'gen').rglob('*.java'))
(b/'sources.txt').write_text('\n'.join('"'+str(p).replace(chr(92),'/')+'"' for p in sources),encoding='utf8')
run([jdk/('javac'+ext),'-encoding','UTF-8','-source','17','-target','17','-d',classes,'-cp',cp,'@'+str(b/'sources.txt')])
run([jdk/('jar'+ext),'cf',b/'classes.jar','-C',classes,'.'])
dex=b/'dex';dex.mkdir(exist_ok=True)
run([jdk/('java'+ext),'-cp',bt/'lib/d8.jar','com.android.tools.r8.D8','--release','--min-api','28','--lib',sdk/'platforms/android-35/android.jar','--output',dex,b/'classes.jar',*libs.glob('*.jar')])
unsigned=b/'unsigned.apk'
with zipfile.ZipFile(b/'base.apk') as src,zipfile.ZipFile(unsigned,'w',zipfile.ZIP_DEFLATED) as z:
 for i in src.infolist():z.writestr(i,src.read(i.filename))
 for p in dex.glob('*.dex'):z.write(p,p.name)
 for p in (main/'jniLibs/arm64-v8a').glob('*.so'):
  assert p.name!='libmhgugame.so';z.write(p,'lib/arm64-v8a/'+p.name)
 for p in (main/'assets').rglob('*'):
  if p.is_file():z.write(p,'assets/'+p.relative_to(main/'assets').as_posix())
release=r/'release';release.mkdir(exist_ok=True);aligned=release/'MHGU-Xth-0.2.8-fix658-public-unsigned.apk'
run([bt/('zipalign'+ext),'-f','-p','4',unsigned,aligned])
# Signing is optional and requires the builder's own keystore. Secrets are read by apksigner from the environment.
if os.environ.get('XTH_KEYSTORE'):
 target=release/'MHGU-Xth-0.2.8-fix658-public.apk'
 run([jdk/('java'+ext),'-jar',bt/'lib/apksigner.jar','sign','--ks',os.environ['XTH_KEYSTORE'],'--ks-key-alias',os.environ['XTH_KEY_ALIAS'],'--ks-pass','env:XTH_STORE_PASSWORD','--key-pass','env:XTH_KEY_PASSWORD','--out',target,aligned])
 run([jdk/('java'+ext),'-jar',bt/'lib/apksigner.jar','verify','--verbose',target])
 print(target)
else:print(aligned)
