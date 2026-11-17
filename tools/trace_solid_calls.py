#!/usr/bin/env python3
"""Find direct calls in the preserved PE and resolve chained unwind owners.

This reads the original file only. It never executes the application or copies
its machine code into the repository. Findings are leads, not runtime evidence.
"""
import argparse
import bisect
import hashlib
import json
from pathlib import Path
import struct

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('targets', nargs='+', help='hexadecimal virtual addresses')
args = parser.parse_args()
targets = {int(value, 16) for value in args.targets}
root = Path(__file__).resolve().parents[1]
data = (root / 'evidence/installed/meshmixer.exe').read_bytes()
assert hashlib.sha256(data).hexdigest() == '73a5b989e2b5dfae4577f85a15c2d95668249f4759179bf4717d82fdef69e03b'
pe = struct.unpack_from('<I', data, 0x3c)[0]
count = struct.unpack_from('<H', data, pe+6)[0]
optional_size = struct.unpack_from('<H', data, pe+20)[0]
base = struct.unpack_from('<Q', data, pe+24+24)[0]
sections = {}
for i in range(count):
    at = pe+24+optional_size+40*i
    name = data[at:at+8].rstrip(b'\0').decode()
    virtual, rva, size, raw = struct.unpack_from('<IIII', data, at+8)
    sections[name] = (rva, size, raw)

def offset(rva):
    for start, size, raw in sections.values():
        if start <= rva < start+size:
            return raw+rva-start
    raise ValueError(f'Unmapped RVA {rva:x}')

_, size, raw = sections['.pdata']
ranges = sorted(struct.unpack_from('<III', data, i)
                for i in range(raw, raw+size-11, 12)
                if struct.unpack_from('<I', data, i)[0])
starts = [item[0] for item in ranges]

def owner(rva):
    at = bisect.bisect_right(starts, rva)-1
    if at < 0 or rva >= ranges[at][1]:
        return None
    entry = ranges[at]
    visited = set()
    while entry[2] not in visited:
        visited.add(entry[2])
        info = offset(entry[2])
        flags = data[info] >> 3
        if not flags & 4:
            return base+entry[0]
        codes = data[info+2]
        chain = info+4+((codes+1)//2)*4
        entry = struct.unpack_from('<III', data, chain)
    raise ValueError('Cyclic chained unwind data')

rva, size, raw = sections['.text']
findings = []
for i in range(raw, raw+size-4):
    if data[i] != 0xe8:
        continue
    call_rva = rva+i-raw
    target = base+call_rva+5+struct.unpack_from('<i', data, i+1)[0]
    if target in targets:
        function = owner(call_rva)
        findings.append(dict(call=hex(base+call_rva), caller=hex(function) if function else None, target=hex(target)))
print(json.dumps(findings, indent=2))
