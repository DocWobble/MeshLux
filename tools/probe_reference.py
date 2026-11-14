#!/usr/bin/env python3
"""Send only an official mm-api ListObjects query; retain the raw response."""
from pathlib import Path
import socket,subprocess,sys,json,struct,hashlib
r=Path(__file__).resolve().parents[1]
packet=r/'analysis/list-objects-request.bin'
subprocess.run([str(r/'build/mm-oracle-commands'),str(packet)],check=True)
b=packet.read_bytes()
# Independent wire check: count=1, SceneCommand=6, ListObjects=5,
# empty string/ID array, and an all-zero frame (12 floats).
expected=struct.pack('<5I12f',1,6,5,0,0,*([0.0]*12))
assert b==expected,'native serializer did not match the documented wire layout'
with socket.socket(socket.AF_INET,socket.SOCK_DGRAM) as rx, socket.socket(socket.AF_INET,socket.SOCK_DGRAM) as tx:
 rx.bind(('127.0.0.1',0xAFDF));rx.settimeout(3)
 tx.sendto(b,('127.0.0.1',0xAFCF))
 try:data,peer=rx.recvfrom(65535)
 except TimeoutError:
  print('No Meshmixer response within 3 seconds',file=sys.stderr);sys.exit(3)
 if peer[0]!='127.0.0.1':raise RuntimeError('unexpected non-loopback peer')
 (r/'analysis/list-objects-response.bin').write_bytes(data)
 receipt=dict(query='ListObjects',request_bytes=len(b),response_bytes=len(data),peer=peer,
              response_sha256=hashlib.sha256(data).hexdigest(),hex=data.hex())
 (r/'analysis/reference-probe.json').write_text(json.dumps(receipt,indent=2)+'\n')
 print(json.dumps(receipt,indent=2))
