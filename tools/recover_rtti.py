#!/usr/bin/env python3
"""Recover MSVC x64 RTTI/vftable addresses without executing the target."""
from pathlib import Path
import struct,json,re,collections
ROOT=Path(__file__).resolve().parents[1]
b=(ROOT/'evidence/installed/meshmixer.exe').read_bytes()
pe=struct.unpack_from('<I',b,0x3c)[0]
nsec=struct.unpack_from('<H',b,pe+6)[0]
optsize=struct.unpack_from('<H',b,pe+20)[0]
opt=pe+24
base=struct.unpack_from('<Q',b,opt+24)[0]
sections=[]
for i in range(nsec):
 o=opt+optsize+i*40
 name=b[o:o+8].rstrip(b'\0').decode()
 vs,rva,size,raw=struct.unpack_from('<IIII',b,o+8)
 flags=struct.unpack_from('<I',b,o+36)[0]
 sections.append(dict(name=name,rva=rva,raw=raw,size=size,virtual_size=vs,execute=bool(flags&0x20000000)))
def off(rva):
 for s in sections:
  if s['rva']<=rva<s['rva']+s['size']:return s['raw']+rva-s['rva']
 raise ValueError(hex(rva))
def rva_for_file(o):
 for s in sections:
  if s['raw']<=o<s['raw']+s['size']:return s['rva']+o-s['raw']
 raise ValueError(o)
def executable(va):
 return any(s['execute'] and base+s['rva']<=va<base+s['rva']+s['virtual_size'] for s in sections)
types={}
for m in re.finditer(rb'\.\?A[UV][\x21-\x7e]+?\x00',b):
 try:types[rva_for_file(m.start()-16)]=m.group()[:-1].decode()
 except ValueError:pass
locators=[]
for s in sections:
 if s['execute']:continue
 for o in range(s['raw'],s['raw']+s['size']-24,4):
  sig,disp,cd,td,ch,selfrva=struct.unpack_from('<IIIIII',b,o)
  if sig!=1 or td not in types or selfrva!=rva_for_file(o):continue
  bases=[]
  try:
   _,attrs,count,arr=struct.unpack_from('<IIII',b,off(ch))
   if count>10000:continue
   for k in range(count):
    desc=struct.unpack_from('<I',b,off(arr)+k*4)[0]
    bt,contained,md,pd,vd,ba,bch=struct.unpack_from('<IIiiiII',b,off(desc))
    bases.append(dict(type=types.get(bt,hex(bt)),contained_bases=contained,member_displacement=md,
                      vbtable_displacement=pd,vbase_displacement=vd,attributes=ba))
  except (ValueError,struct.error):pass
  locators.append(dict(type=types[td],locator_va=hex(base+selfrva),object_displacement=disp,
                       constructor_displacement=cd,bases=bases,vftables=[]))
byva={int(x['locator_va'],16):x for x in locators}
for s in sections:
 if s['execute']:continue
 end=s['raw']+s['size']
 for o in range(s['raw'],end-16,8):
  ptr=struct.unpack_from('<Q',b,o)[0]
  if ptr not in byva:continue
  entries=[]
  p=o+8
  while p+8<=end:
   fn=struct.unpack_from('<Q',b,p)[0]
   if not executable(fn):break
   entries.append(hex(fn));p+=8
  if entries:byva[ptr]['vftables'].append(dict(address=hex(base+rva_for_file(o+8)),entries=entries))
out=ROOT/'analysis/rtti-map.json'
out.write_text(json.dumps(dict(image_base=hex(base),sections=sections,classes=locators),indent=2)+'\n')
with (ROOT/'analysis/vftables.tsv').open('w') as f:
 f.write('class\tobject_displacement\tvftable\tslot\tfunction\n')
 for c in locators:
  for v in c['vftables']:
   for i,fn in enumerate(v['entries']):f.write(f"{c['type']}\t{c['object_displacement']}\t{v['address']}\t{i}\t{fn}\n")
print(json.dumps(dict(type_descriptors=len(types),locators=len(locators),vftables=sum(len(c['vftables']) for c in locators)),indent=2))
for c in locators:
 if c['type'] in ['.?AVMeshIO@rms@@','.?AVVFTriangleMesh@rms@@','.?AVGSurface@rms@@','.?AVMeshBoolean@rms@@']:
  print(c['type'],[(v['address'],len(v['entries'])) for v in c['vftables']])
