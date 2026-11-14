#!/usr/bin/env python3
"""Check the native outward tetrahedron with a separately installed STL consumer."""
from pathlib import Path
import hashlib,json,re,subprocess
r=Path(__file__).resolve().parents[1]
source=r/'build/stl-exports/tetrahedron-outward.stl'
sample=r/'analysis/samples/tetrahedron-native.stl'
sample.parent.mkdir(parents=True,exist_ok=True)
sample.write_bytes(source.read_bytes())
before=hashlib.sha256(sample.read_bytes()).hexdigest()
result=subprocess.run(['admesh','--exact','--normal-values',str(sample)],capture_output=True,text=True)
log=result.stdout+result.stderr
(r/'analysis/admesh-stl.txt').write_text(log)
assert result.returncode==0,log
assert hashlib.sha256(sample.read_bytes()).hexdigest()==before,'consumer changed input'
checks={
 'four_facets':bool(re.search(r'Number of facets\s*:\s*4\s+4\b',log)),
 'no_disconnected_facets':bool(re.search(r'Total disconnected facets\s*:\s*0\s+0\b',log)),
 'no_degenerate_facets':bool(re.search(r'Degenerate facets\s*:\s*0\b',log)),
 'no_normals_fixed':bool(re.search(r'Normals fixed\s*:\s*0\b',log)),
 'positive_one_sixth_volume':bool(re.search(r'Volume\s*:\s*0\.166667\b',log)),
}
assert all(checks.values()),checks
receipt={'consumer':'ADMesh 0.98.5','input':str(sample),'sha256':before,'exit_code':result.returncode,'input_unchanged':True,'checks':checks}
(r/'analysis/stl-consumer.json').write_text(json.dumps(receipt,indent=2)+'\n')
print(json.dumps(receipt,indent=2))
