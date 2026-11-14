#!/usr/bin/env python3
"""Extract exception and module mapping from the preserved Wine minidump."""
import struct,json,hashlib
from pathlib import Path
r=Path(__file__).resolve().parents[1]
b=(r/'evidence/runtime/initial-reference.dmp').read_bytes()
assert b[:4]==b'MDMP'
count,directory=struct.unpack_from('<II',b,8)
streams={}
for i in range(count):
 typ,size,offset=struct.unpack_from('<III',b,directory+12*i)
 streams[typ]=(size,offset)
mods=[]
if 4 in streams:
 o=streams[4][1];n=struct.unpack_from('<I',b,o)[0]
 for i in range(n):
  p=o+4+108*i
  base,size,checksum,stamp,name=struct.unpack_from('<QIIII',b,p)
  length=struct.unpack_from('<I',b,name)[0]
  label=b[name+4:name+4+length].decode('utf-16-le',errors='replace')
  mods.append(dict(base=hex(base),size=size,name=label))
result=dict(sha256=hashlib.sha256(b).hexdigest(),modules=mods)
if 6 in streams:
 o=streams[6][1]
 tid=struct.unpack_from('<I',b,o)[0]
 code,flags,record,address,nparams=struct.unpack_from('<IIQQI',b,o+8)
 params=struct.unpack_from('<15Q',b,o+40)[:nparams]
 result['exception']=dict(thread_id=tid,code=hex(code),flags=flags,address=hex(address),parameters=[hex(x) for x in params])
 for m in mods:
  if int(m['base'],16)<=address<int(m['base'],16)+m['size']:
   result['exception']['module']=m['name'];result['exception']['module_offset']=hex(address-int(m['base'],16))
(r/'analysis/reference-crash.json').write_text(json.dumps(result,indent=2)+'\n')
print(json.dumps(result.get('exception'),indent=2))
