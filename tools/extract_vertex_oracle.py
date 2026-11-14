#!/usr/bin/env python3
"""Extract two audited relocation-free leaf routines for local differential tests."""
from pathlib import Path
import hashlib,struct,sys
r=Path(__file__).resolve().parents[1]
b=(r/'evidence/installed/meshmixer.exe').read_bytes()
assert hashlib.sha256(b).hexdigest()=='73a5b989e2b5dfae4577f85a15c2d95668249f4759179bf4717d82fdef69e03b'
pe=struct.unpack_from('<I',b,0x3c)[0]
n=struct.unpack_from('<H',b,pe+6)[0];size=struct.unpack_from('<H',b,pe+20)[0]
for i in range(n):
 o=pe+24+size+40*i
 if b[o:o+8].rstrip(b'\0')==b'.text':
  vs,rva,length,raw=struct.unpack_from('<IIII',b,o+8)
  start=raw+0x5cb900-rva
  code=b[start:start+0xdb]
  assert code[0x50]==0xc3 and code[0xda]==0xc3
  p=Path(sys.argv[1]) if len(sys.argv)>1 else r/'build/vertex-oracle.bin';p.parent.mkdir(parents=True,exist_ok=True)
  p.write_bytes(code);print(p,hashlib.sha256(code).hexdigest())
  # Additional audited leaf methods: triangle/vertex high-water sizes,
  # direct triangle vertex pointer, and triangle vertex copy.
  start=raw+0xf0e20-rva
  span=b[start:start+0x88]
  tri_start=raw+0x5cab10-rva
  tri=b[tri_start:tri_start+0x34]
  assert span[0x2c]==0xc3 and span[0x5c]==0xc3 and span[-1]==0xc3 and tri[-1]==0xc3
  p=p.with_name('mesh-oracle.bin')
  p.write_bytes(span+b'\xcc'*8+tri)
  print(p,hashlib.sha256(p.read_bytes()).hexdigest())
  start=raw+0x5d9070-rva
  code=b[start:start+0xf9]
  assert code[0x75]==0xc3 and code[0x78]==0xc3 and code[0xf5]==0xc3 and code[0xf8]==0xc3
  p=p.with_name('slot-oracle.bin');p.write_bytes(code)
  print(p,hashlib.sha256(code).hexdigest());break
else:raise RuntimeError('missing text section')
