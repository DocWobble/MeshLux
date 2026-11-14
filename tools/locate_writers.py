#!/usr/bin/env python3
from pathlib import Path
import runpy,re,struct,bisect,json
r=Path(__file__).resolve().parents[1]
m=runpy.run_path(str(r/'tools/target_io.py'))
b,base,sections=m['b'],m['base'],m['sections'];rva_for_file=m['m']['rva_for_file']
strings={}
for match in re.finditer(rb'[\x20-\x7e]{6,}',b):
 s=match.group().decode()
 if s.startswith('MESHMIXER-STL-BINARY') or s in ['solid ','  facet normal ','      vertex ','endsolid ','comment meshmixer generated','mtllib ']:
  strings[base+rva_for_file(match.start())]=s
hits=[];targets=set();text=next(s for s in sections if s['name']=='.text')
for p in range(text['raw'],text['raw']+text['size']-7):
 if b[p] not in (0x48,0x4c) or b[p+1]!=0x8d or b[p+2]&0xc7!=5:continue
 va=base+rva_for_file(p);to=va+7+struct.unpack_from('<i',b,p+3)[0]
 if to not in strings:continue
 i=bisect.bisect_right(m['starts'],va-base)-1
 if i<0 or va-base>=m['ranges'][i][1]:continue
 fn=base+m['ranges'][i][0];targets.add(fn)
 hits.append({'reference':hex(va),'function':hex(fn),'string_address':hex(to),'text':strings[to]})
(r/'analysis/writer-addresses.txt').write_text('\n'.join(f'{x:x}' for x in sorted(targets))+'\n')
(r/'analysis/writer-candidates.json').write_text(json.dumps(hits,indent=2)+'\n')
print(json.dumps(hits,indent=2))
