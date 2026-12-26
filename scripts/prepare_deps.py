from pathlib import Path
import tarfile,hashlib,json
r=Path(__file__).resolve().parents[1];dest=r/'deps/src';dest.mkdir(parents=True,exist_ok=True)
for row in json.loads((r/'deps/SOURCE-ARCHIVES.json').read_text('utf8')):
 p=r/row['file'];assert hashlib.sha256(p.read_bytes()).hexdigest()==row['sha256']
 with tarfile.open(p) as t:
  for m in t.getmembers():
   q=(dest/m.name).resolve();assert q.is_relative_to(dest.resolve())
  t.extractall(dest,filter='data')
print('Pinned source archives extracted and verified. Run deps/build_deps.sh next.')
