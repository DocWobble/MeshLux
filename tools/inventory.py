#!/usr/bin/env python3
"""Read-only inventory of the preserved installation; no executable is launched."""
import collections
import hashlib
import json
from pathlib import Path
import re
import subprocess

ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT / 'evidence/installed'
OUT = ROOT / 'analysis'
OUT.mkdir(exist_ok=True)
manifest = []
for path in sorted(SOURCE.rglob('*')):
    if path.is_file():
        manifest.append(dict(path=str(path.relative_to(SOURCE)), size=path.stat().st_size,
                             sha256=hashlib.sha256(path.read_bytes()).hexdigest()))
(OUT / 'manifest.json').write_text(json.dumps(manifest, indent=2) + '\n')
exe = SOURCE / 'meshmixer.exe'
# objdump -p also prints enormous unwind tables; retain only the import region.
p = subprocess.Popen(['objdump', '-p', str(exe)], stdout=subprocess.PIPE, text=True)
imports = []
for line in p.stdout:
    if 'The Function Table' in line:
        break
    imports.append(line)
p.stdout.close()
p.terminate()
p.wait()
(OUT / 'pe-imports.txt').write_text(''.join(imports))
data = exe.read_bytes()
ascii_strings = re.findall(rb'[\x20-\x7e]{6,}', data)
strings = [s.decode('ascii') for s in ascii_strings]
(OUT / 'strings-ascii.txt').write_text('\n'.join(strings) + '\n')
classes = sorted(set(s for s in strings if s.startswith(('.?AV', '.?AU'))))
(OUT / 'rtti-types.txt').write_text('\n'.join(classes) + '\n')
paths = sorted(set(s for s in strings if re.search(r'\.(?:cpp|cxx|hpp|pdb)(?:$|[^a-zA-Z])', s)))
(OUT / 'source-paths.txt').write_text('\n'.join(paths) + '\n')
summary = dict(files=len(manifest), bytes=sum(x['size'] for x in manifest),
               exe_sha256=hashlib.sha256(data).hexdigest(), rtti_types=len(classes),
               dll_imports=re.findall(r'DLL Name: (.+)', ''.join(imports)),
               extensions=dict(collections.Counter(Path(x['path']).suffix for x in manifest)))
(OUT / 'summary.json').write_text(json.dumps(summary, indent=2) + '\n')
print(json.dumps(summary, indent=2))
