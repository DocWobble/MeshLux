#!/usr/bin/env python3
"""Install the pinned project-local Ghidra/JDK without system changes."""
from pathlib import Path
import hashlib,json,tarfile,urllib.request,zipfile
r=Path(__file__).resolve().parents[1]
lock=json.loads((r/'toolchain.lock.json').read_text())
t=r/'toolchain';t.mkdir(exist_ok=True)
for key,name in [('ghidra','ghidra.zip'),('jdk','jdk.tar.gz')]:
 spec=lock[key];p=t/name
 if not p.exists():
  pending=p.with_suffix(p.suffix+'.partial')
  urllib.request.urlretrieve(spec['url'],pending)
  assert hashlib.sha256(pending.read_bytes()).hexdigest()==spec['sha256'],f'{key} digest mismatch'
  pending.replace(p)
 assert hashlib.sha256(p.read_bytes()).hexdigest()==spec['sha256'],f'{key} digest mismatch'
 if key=='ghidra':
  dest=t/'ghidra_12.2_PUBLIC'
  if not dest.exists():
   with zipfile.ZipFile(p) as archive:
    for member in archive.infolist():
     target=(t/member.filename).resolve()
     if not target.is_relative_to(t.resolve()):raise ValueError('unsafe zip member')
     archive.extract(member,t)
     mode=(member.external_attr>>16)&0o777
     if mode and target.is_file():target.chmod(mode)
 else:
  if not (t/'jdk-25.0.5+8').exists():
   with tarfile.open(p) as archive:archive.extractall(t,filter='data')
 print(key,spec['sha256'],'verified')
