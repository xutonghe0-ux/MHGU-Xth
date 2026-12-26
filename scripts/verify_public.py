from pathlib import Path
import hashlib,json,re,subprocess,zipfile,zlib,struct
r=Path(__file__).resolve().parents[1]
files=subprocess.check_output(['git','-C',str(r),'ls-files','-z']).decode().split(chr(0))
files=[x for x in files if x]
assert files
for name in files:
 p=r/name
 assert p.suffix.lower() not in {'.so','.dll','.apk','.nro','.nso','.nca','.nsp','.xci','.keystore','.jks','.pem','.key','.p12'},name
 assert not any(x in p.parts for x in ['jniLibs','__pycache__','.git','local']),name
 if p.suffix.lower() in {'.py','.java','.c','.cpp','.h','.inc','.sh','.gradle','.md','.txt','.json'}:
  s=p.read_text('utf8',errors='replace')
  assert not re.search(r'gh[pousr]_[A-Za-z0-9]{30,}|github_pat_[A-Za-z0-9_]{40,}|-----BEGIN (?:RSA |EC |OPENSSH )?PRIVATE KEY-----',s),name
for row in json.loads((r/'deps/SOURCE-ARCHIVES.json').read_text('utf8')):assert hashlib.sha256((r/row['file']).read_bytes()).hexdigest()==row['sha256']
assert not (r/'src/runtime/item_icons.h').exists()
assert (r/'src/runtime/encyclopedia_data.h').stat().st_size<5000
s=(r/'src/android/app/src/main/java/com/mhgu/xth/ModFiles.java').read_text('utf8');assert 'import com.github.junrar' not in s
s=(r/'src/android/app/build.gradle').read_text('utf8');assert 'com.github.junrar:' not in s
for name in ['wheel_items_atlas.h','prowler_icons.h','hud_icons.h','hud_corners.h','item_tex.h']:assert (r/'src/runtime'/name).read_text('utf8').startswith('// Generic geometric placeholder pixels')
# Validate the public notice using the production database format.
s=(r/'src/runtime/encyclopedia_data.h').read_text('utf8')
m=re.search(r'encyclopedia_blob\[\] = \{([^}]+)\}',s)
b=bytes(int(x) for x in m.group(1).split(','));assert b[:8]==b'MHGUEZ1\0'
raw=zlib.decompress(b[16:]);assert len(raw)==struct.unpack_from('<I',b,8)[0]
assert raw[:8]==b'MHGUEB1\0' and struct.unpack_from('<3I',raw,8)==(2,1,1)
assert b'This public source edition excludes' in raw
print(json.dumps({'tracked_files':len(files),'sensitive_file_and_token_checks':True,'source_archives_verified':True,'game_pixel_headers_replaced':True,'encyclopedia_dataset_removed':True,'public_notice_database_valid':True,'junrar_dependency_removed':True},indent=2))
