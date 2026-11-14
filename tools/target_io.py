#!/usr/bin/env python3
"""Locate RIP-relative diagnostic candidates, bounded by PE unwind function ranges."""
import runpy,re,struct,bisect,json
from pathlib import Path
r=Path(__file__).resolve().parents[1]
m=runpy.run_path(str(r/'tools/recover_rtti.py'))
b,base,sections,off=m['b'],m['base'],m['sections'],m['off']
pdata=next(s for s in sections if s['name']=='.pdata')
ranges=[]
for p in range(pdata['raw'],pdata['raw']+pdata['size']-11,12):
 start,end,unwind=struct.unpack_from('<III',b,p)
 if start and end>start:ranges.append((start,end))
ranges.sort();starts=[x[0] for x in ranges]
strings={}
for match in re.finditer(rb'[\x20-\x7e]{6,}',b):
 s=match.group().decode()
 if 'MeshIO::' in s or s.endswith('\\MeshIO.cpp'):
  strings[base+m['rva_for_file'](match.start())]=s
hits=[];targets=set()
text=next(s for s in sections if s['name']=='.text')
for p in range(text['raw'],text['raw']+text['size']-7):
 if b[p] not in (0x48,0x4c) or b[p+1]!=0x8d or b[p+2]&0xc7!=0x05:continue
 va=base+m['rva_for_file'](p)
 to=va+7+struct.unpack_from('<i',b,p+3)[0]
 if to not in strings:continue
 i=bisect.bisect_right(starts,va-base)-1
 if i<0 or va-base>=ranges[i][1]:continue
 fn=base+ranges[i][0];targets.add(fn)
 hits.append(dict(reference=hex(va),target=hex(to),function=hex(fn),text=strings[to]))
for c in m['locators']:
 if c['type'] in ['.?AVMeshIO@rms@@','.?AVVFTriangleMesh@rms@@','.?AVGSurface@rms@@']:
  for v in c['vftables']:targets.update(int(x,16) for x in v['entries'])
i=bisect.bisect_right(starts,0x5ba3bd)-1
targets.add(base+ranges[i][0])
(r/'analysis/targeted-addresses.txt').write_text('\n'.join(f'{x:x}' for x in sorted(targets))+'\n')
(r/'analysis/io-rip-candidates.json').write_text(json.dumps(hits,indent=2)+'\n')
print(len(hits),'diagnostic LEA candidates;',len(targets),'target functions')
print(sorted(set(x['function'] for x in hits)))
