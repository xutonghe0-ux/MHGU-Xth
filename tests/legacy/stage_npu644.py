from pathlib import Path
import hashlib,zipfile,json,urllib.request,shutil
r=Path(__file__).resolve().parents[1]; audit=r.parent/'fsr41_compatibility_audit/android_emulators/asterwake'
url='https://repo.maven.apache.org/maven2/com/qualcomm/qti/qnn-runtime/2.52.0/qnn-runtime-2.52.0.aar'
sha='02fb79bc70368e86a27c4d26f54cb030f51575f18ee1cc9bd5f2fdf195b30f6c'
f=audit/'qnn-runtime-2.52.0.aar'
if not f.exists():
 f=r/'build/qnn-runtime-2.52.0.aar';f.parent.mkdir(parents=True,exist_ok=True)
 if not f.exists():urllib.request.urlretrieve(url,f)
assert hashlib.sha256(f.read_bytes()).hexdigest()==sha
main=r/'src/android/app/src/main'; assets=main/'assets';jni=main/'jniLibs/arm64-v8a';jni.mkdir(parents=True,exist_ok=True)
records=[]
with zipfile.ZipFile(f) as z:
 for name in ['System','Htp','HtpPrepare',*[f'HtpV{n}Stub' for n in [68,69,73,75,79,81,85]]]:
  dest=jni/f'libQnn{name}.so';data=z.read('jni/arm64-v8a/'+dest.name);dest.write_bytes(data)
  records.append(dict(path='lib/arm64-v8a/'+dest.name,bytes=len(data),sha256=hashlib.sha256(data).hexdigest()))
 for n in [68,69,73,75,79,81,85]:
  dest=assets/f'fsr4/adsp/libQnnHtpV{n}Skel.so';dest.parent.mkdir(parents=True,exist_ok=True);data=z.read('jni/arm64-v8a/'+dest.name);dest.write_bytes(data)
  records.append(dict(path=dest.relative_to(assets).as_posix(),bytes=len(data),sha256=hashlib.sha256(data).hexdigest()))
 for name in ['LICENSE.pdf','NOTICE.txt']:
  dest=assets/'licenses/qnn'/name;dest.parent.mkdir(parents=True,exist_ok=True);dest.write_bytes(z.read(name))
for name in ['fsr412_lite_zc_s8.wpack','fsr412_lite_zc_i8.wpack']:
 dest=assets/'fsr4/fsr412_lite'/name;dest.parent.mkdir(parents=True,exist_ok=True)
 src=audit/name
 if not src.exists():
  url2='https://raw.githubusercontent.com/michaelisomer-cyber/Winlator-NeuralScale/fbd2a01a044bbab3d866f79d72311931bd11d2fd/app/src/main/assets/fsr4/fsr412_lite/'+name
  data=urllib.request.urlopen(url2,timeout=30).read()
 else:data=src.read_bytes()
 assert hashlib.sha256(data).hexdigest()=={'fsr412_lite_zc_s8.wpack':'f45ab49039ad27041ebc6edd76de54d14246693445e53362d94b4a9514ae65a7','fsr412_lite_zc_i8.wpack':'5a00ff5e9a444708ce66b17a12fa8ffc2a3bdbd798399a0d26807de121ab2140'}[name]
 dest.write_bytes(data);records.append(dict(path=dest.relative_to(assets).as_posix(),bytes=len(data),sha256=hashlib.sha256(data).hexdigest()))
(assets/'fsr4/payload.json').write_text(json.dumps(dict(runtime='QNN-2.52.0',aar_sha256=sha,files=records),indent=2),'utf8')
print('staged',len(records),'runtime resources')

