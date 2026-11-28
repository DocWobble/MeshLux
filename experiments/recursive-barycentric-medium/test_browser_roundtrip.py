from playwright.sync_api import sync_playwright
from pathlib import Path
import os
from geometric_medium import GeometricMedium
src=Path(__file__).with_name('index.html').read_text()
with sync_playwright() as p:
 browser=p.chromium.launch(executable_path=os.environ.get('CHROMIUM_BIN') or '/usr/bin/chromium',headless=True,args=['--no-sandbox'])
 page=browser.new_page(viewport={'width':1550,'height':1050})
 errors=[]
 page.on('pageerror',lambda e:errors.append(str(e)))
 page.set_content(src)
 for name in ('sphere','torus','overlap','shell','linked','cube'):
  page.locator('#shape').select_option(name)
  jsvox=int(page.evaluate('cur.object.sites.length'))
  jsface=int(page.evaluate('cur.faces.length'))
  raw=bytes(page.evaluate('Array.from(serializeCodec(cur.geom))'))
  model=GeometricMedium.from_bytes(raw)
  print(name,jsvox,jsface,len(raw),len(model.voxels()),model.face_count())
  assert jsvox==len(model.voxels()) and jsface==model.face_count()
 # Local edit encoded in the selected plane and independent reserialization
 page.locator('#shape').select_option('cube')
 page.evaluate('selected = {q:0,r:0};document.getElementById("depth").value=0')
 # (q=0,r=0,h=0) in cube coordinate frame
 page.locator('#toggle').click()
 raw=bytes(page.evaluate('Array.from(serializeCodec(cur.geom))'))
 new=GeometricMedium.from_bytes(raw)
 assert len(new.voxels())==124,(len(new.voxels()), errors)
 print('edited voxel count',len(new.voxels()),'surface faces',new.face_count(),'status',page.locator('#stateLabel').inner_text())
 page.locator('#pulse').click()
 for _ in range(8):page.locator('#step').click()
 print('browser energy after 8 steps',page.locator('#energy').inner_text())
 assert abs(float(page.locator('#energy').inner_text())-1)<1e-6
 print('ERRORS',errors)
 assert not errors
 browser.close()
