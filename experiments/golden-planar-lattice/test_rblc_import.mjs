import {readFileSync} from 'node:fs';
import {Arena,Volume} from './golden_planar_lattice.mjs';
import {importRBLC} from './rblc_import.mjs';
const html=readFileSync(new URL('../recursive-barycentric-medium/index.html',import.meta.url),'utf8');
const scenes=JSON.parse(html.match(/const SCENES=(\{[^\n]*\});/)[1]);
const rows=[];
for(const [name,s] of Object.entries(scenes)){
  const v=importRBLC(Buffer.from(s.payload,'base64'),new Arena());
  if(v.count()!==BigInt(s.expectedVoxels)||v.surfaceCount()!==BigInt(s.expectedFaces))throw Error('Fixture '+name);
  const d=Volume.fromBytes(v.toBytes());
  if(d.count()!==v.count()||[...v.voxels()].some(p=>!d.contains(...p)))throw Error('Roundtrip '+name);
  rows.push({name,voxels:String(d.count()),faces:String(d.surfaceCount()),exact:true});
}
console.log(JSON.stringify(rows,null,2));
