"""Deterministic grouped pipeline records and offline open-address shader index."""
from pathlib import Path
import struct
import json

def shader_hash(a, b):
    return (a ^ (a >> 32) ^ b ^ (b >> 32)) & 0xffffffff

def pack(data):
    magic, ks, ps, rs, n = struct.unpack_from('<8sIIII', data)
    assert magic == b'MHGUPL1\0' and rs == 840 and len(data) == 24 + rs*n
    records = [data[24+i*rs:24+(i+1)*rs] for i in range(n)]
    assert all(struct.unpack_from('<I', r)[0] == 0x314c5050 for r in records)
    # Only byte-identical full records may be removed. A shared shader ID does
    # not imply interchangeable blend/depth/vertex/target state.
    records = sorted(set(records), key=lambda r: (struct.unpack_from('<QQ', r, 8), r))
    groups = []
    for r in records:
        key = struct.unpack_from('<QQ', r, 8)
        if not groups or groups[-1][0] != key:
            groups.append((key, []))
        groups[-1][1].append(r)
    slots = 1
    while slots < len(groups)*3//2: slots *= 2
    table = [0]*slots
    payload = bytearray()
    first = 0
    for index, ((a,b), rows) in enumerate(groups):
        slot = shader_hash(a,b) & (slots-1)
        while table[slot]: slot = (slot+1)&(slots-1)
        table[slot] = index+1
        payload += struct.pack('<QQII', a,b,first,len(rows))
        first += len(rows)
    payload += struct.pack('<'+'I'*slots,*table)
    for _, rows in groups:
        for r in rows:
            # magic is constant, shader ID is in the group directory.
            payload += r[4:8] + r[24:]
    header = struct.pack('<8sIIIIII',b'XTHPL2\0\0',ks,ps,rs,len(records),len(groups),slots)
    return header+payload, dict(input_records=n, unique_records=len(records), shader_ids=len(groups), hash_slots=slots,
                                source_bytes=len(data), packed_bytes=len(header)+len(payload))

if __name__ == '__main__':
    root = Path(__file__).resolve().parents[1]
    data, report = pack((root/'src/extras/pipelines.list').read_bytes())
    dest = root/'src/android/app/src/main/assets/pipelines.list'
    dest.write_bytes(data)
    (root/'release/pipeline-pack642.json').write_text(json.dumps(report,indent=2),encoding='utf8')
    print(report)
