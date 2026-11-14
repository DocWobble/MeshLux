#!/usr/bin/env python3
"""Build a test-only mapped-image fixture; never run the PE entrypoint."""
from pathlib import Path
import hashlib,struct,sys,json
r=Path(__file__).resolve().parents[1]
b=(r/'evidence/installed/meshmixer.exe').read_bytes()
assert hashlib.sha256(b).hexdigest()=='73a5b989e2b5dfae4577f85a15c2d95668249f4759179bf4717d82fdef69e03b'
pe=struct.unpack_from('<I',b,0x3c)[0];opt=pe+24
n=struct.unpack_from('<H',b,pe+6)[0];osize=struct.unpack_from('<H',b,pe+20)[0]
base=struct.unpack_from('<Q',b,opt+24)[0]
size,headers=struct.unpack_from('<II',b,opt+56)
image=bytearray(size);image[:headers]=b[:headers]
sections=[]
for i in range(n):
 o=opt+osize+40*i
 vs,va,rs,raw=struct.unpack_from('<IIII',b,o+8)
 flags=struct.unpack_from('<I',b,o+36)[0]
 image[va:va+rs]=b[raw:raw+rs]
 sections.append({'rva':va,'size':max(vs,rs),'flags':flags})
def string(rva):return bytes(image[rva:image.index(0,rva)]).decode('ascii')
imports=[]
rva,_=struct.unpack_from('<II',b,opt+112+8)
while True:
 original,stamp,forward,name,iat=struct.unpack_from('<IIIII',image,rva)
 if not any((original,stamp,forward,name,iat)):break
 dll=string(name)
 for i in range(100000):
  thunk=struct.unpack_from('<Q',image,(original or iat)+i*8)[0]
  if not thunk:break
  label=f'ordinal:{thunk&0xffff}' if thunk>>63 else string(thunk+2)
  imports.append((iat+i*8,dll,label))
 rva+=20
out=Path(sys.argv[1]);out.mkdir(parents=True,exist_ok=True)
(out/'image.bin').write_bytes(image)
(out/'imports.tsv').write_text(''.join(f'{rva:x}\t{dll}\t{label}\n' for rva,dll,label in imports))
(out/'layout.txt').write_text(f'{base:x} {size:x}\n'+''.join(f"{s['rva']:x} {s['size']:x} {s['flags']:x}\n" for s in sections))
(out/'provenance.json').write_text(json.dumps({'source_sha256':hashlib.sha256(b).hexdigest(),'image_sha256':hashlib.sha256(image).hexdigest(),'base':hex(base),'size':size,'imports':len(imports),'entrypoint_run':False},indent=2)+'\n')
print('Mapped-image test fixture:',size,'bytes,',len(imports),'imports')
for rva,dll,label in imports:
 if rva in (0xd2a070,0xd2a2a0) or label in ('memcpy','memmove','memset','free','malloc'):print(hex(rva),dll,label)
