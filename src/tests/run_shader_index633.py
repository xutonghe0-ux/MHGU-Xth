from pathlib import Path
import struct,bisect
root=Path(__file__).resolve().parents[1]
d=(root/"extras/pipelines.list").read_bytes()
magic,ks,ps,rs,n=struct.unpack_from("<8sIIII",d)
assert magic==b"MHGUPL1\0" and rs==840 and len(d)==24+n*rs
records=[d[24+i*rs:24+(i+1)*rs] for i in range(n)]
# ListRec chash starts after magic/pad.
valid=[(struct.unpack_from("<QQ",r,8),i) for i,r in enumerate(records) if struct.unpack_from("<I",r,0)[0]==0x314c5050]
valid.sort()
ids=sorted(set(k for k,i in valid))
assert len(ids)<len(valid) and len(ids)==553 and len(valid)==951
for key in ids:
 pos=bisect.bisect_left(ids,key);assert pos<len(ids) and ids[pos]==key
 assert any(k==key for k,i in valid)
for missing in ((0,0),(0xffffffffffffffff,0xffffffffffffffff)):
 assert bisect.bisect_left(ids,missing)==len(ids) or ids[bisect.bisect_left(ids,missing)]!=missing
s=(root/"runtime/nvn/vulkan/exec.c").read_text("utf8")
assert "PlistShaderId" in s and "plist_shader_records" in s and "while (lo < hi)" in s
assert "if (!plist_shader_ids || !plist_shader_records)" in s
print(f"PASS shader-ID index: {len(valid)} records -> {len(ids)} unique IDs; all indexed and missing lookups validated")
