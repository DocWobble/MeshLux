#!/usr/bin/env python3
"""Run the native executable and compare its persisted output to the PE oracle."""
from pathlib import Path
import hashlib,json,subprocess
r=Path(__file__).resolve().parents[1]
source=r/'build/stl-exports/colored.stl'
reference=source.with_name(source.name+'.transcoded.reference')
output=r/'analysis/samples/colored-native-roundtrip.stl'
output.parent.mkdir(parents=True,exist_ok=True)
command=[str(r/'build/meshmixer-core'),'convert-stl',str(source),str(output),'--no-weld']
run=subprocess.run(command,capture_output=True,text=True)
assert run.returncode==0,run.stderr
actual=output.read_bytes();expected=reference.read_bytes()
assert actual==expected,'native executable output differs from original reader/writer pair'
assert actual!=source.read_bytes(),'color fixture must exercise actual import conversion'
receipt={'argv':command,'exit_code':run.returncode,'stdout':run.stdout.strip(),'output':str(output),
         'output_sha256':hashlib.sha256(actual).hexdigest(),'reference_sha256':hashlib.sha256(expected).hexdigest(),
         'input_sha256':hashlib.sha256(source.read_bytes()).hexdigest(),'matches_original_transcode':True,'output_differs_from_input':True}
(r/'analysis/native-cli.json').write_text(json.dumps(receipt,indent=2)+'\n')
print(json.dumps(receipt,indent=2))
