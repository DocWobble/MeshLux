#!/usr/bin/env python3
"""Locate Make Solid diagnostic references in the preserved PE, without executing it."""
import bisect
import hashlib
import json
from pathlib import Path
import re
import struct

root = Path(__file__).resolve().parents[1]
b = (root / 'evidence/installed/meshmixer.exe').read_bytes()
assert hashlib.sha256(b).hexdigest() == '73a5b989e2b5dfae4577f85a15c2d95668249f4759179bf4717d82fdef69e03b'
pe = struct.unpack_from('<I', b, 0x3c)[0]
count = struct.unpack_from('<H', b, pe+6)[0]
opt = struct.unpack_from('<H', b, pe+20)[0]
base = struct.unpack_from('<Q', b, pe+24+24)[0]
sections = []
for i in range(count):
    at = pe+24+opt+40*i
    name = b[at:at+8].rstrip(b'\0').decode()
    virtual, rva, size, raw = struct.unpack_from('<IIII', b, at+8)
    sections.append(dict(name=name,rva=rva,size=size,raw=raw))
def address(p):
    for s in sections:
        if s['raw'] <= p < s['raw']+s['size']:
            return base+s['rva']+p-s['raw']
    return None
pdata = next(s for s in sections if s['name']=='.pdata')
ranges = sorted((a,z) for p in range(pdata['raw'],pdata['raw']+pdata['size']-11,12)
                for a,z,u in [struct.unpack_from('<III',b,p)] if a and z>a)
starts = [r[0] for r in ranges]
keys = ('minThicknessWorld','edgeCollapseThresh','closeHoles','autoRepair','transferFaceGroups','colorTransferMode','MeshToSolid::','MeshRasterizer::','[MakeSolidTool','solidResolution','solidCellSize','meshResolution','meshCellSize','create_polygonizer::','reset_polygonizer:','polygonize::','nextcwedge','init_seed_points::')
strings = {address(m.start()):m.group().decode() for m in re.finditer(rb'[\x20-\x7e]{6,}',b)
           if any(k.encode() in m.group() for k in keys)}
text = next(s for s in sections if s['name']=='.text')
hits=[]
for p in range(text['raw'],text['raw']+text['size']-7):
    if b[p] not in (0x48,0x4c) or b[p+1]!=0x8d or b[p+2]&0xc7!=5: continue
    va=address(p); target=va+7+struct.unpack_from('<i',b,p+3)[0]
    if target not in strings: continue
    i=bisect.bisect_right(starts,va-base)-1
    if i<0 or va-base>=ranges[i][1]: continue
    hits.append(dict(reference=hex(va),function=hex(base+ranges[i][0]),string_address=hex(target),text=strings[target]))
output=root/'analysis/make-solid'
output.mkdir(exist_ok=True)
(output/'diagnostic-references.json').write_text(json.dumps(dict(image_sha256=hashlib.sha256(b).hexdigest(),references=hits),indent=2)+'\n')
targets = {int(h['function'],16) for h in hits}
if (output/'targets.txt').exists():
    targets.update(int(x,16) for x in (output/'targets.txt').read_text().split())
(output/'targets.txt').write_text(''.join(f'{x:x}\n' for x in sorted(targets)))
print(json.dumps(hits,indent=2))
