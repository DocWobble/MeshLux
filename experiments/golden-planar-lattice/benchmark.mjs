import * as api from './golden_planar_lattice.mjs';
import {deflateSync} from 'node:zlib';
const benchmark=function benchmark(api,compress=null){
 const {Arena,Volume}=api;
 const timer=()=>Date.now();
 const assert=(ok,msg)=>{if(!ok)throw Error(msg)};
 const uv=(out,n)=>{while(n>=128){out.push(n%128+128);n=Math.floor(n/128)}out.push(n)};
 const sv=(out,n)=>uv(out,n<0?-2*n-1:2*n);
 function xyzBounds(pts){const lo=[Infinity,Infinity,Infinity],hi=[-Infinity,-Infinity,-Infinity];for(const p of pts)for(let i=0;i<3;i++){lo[i]=Math.min(lo[i],p[i]);hi[i]=Math.max(hi[i],p[i])}return [lo,hi.map((v,i)=>v-lo[i]+1)]}
 function planarBounds(pts){let q0=Infinity,q1=-Infinity,r0=Infinity,r1=-Infinity;for(const [x,y,z] of pts){q0=Math.min(q0,x-z);q1=Math.max(q1,x-z);r0=Math.min(r0,y-z);r1=Math.max(r1,y-z)}return [q0,r0,q1-q0+1,r1-r0+1]}
 // Actual compact, hash-consed 3D octree serialization. A uniform solid is
 // represented by one full leaf. 8 child IDs per distinct mixed motif.
 function svdag(points){
   const [lo,lens]=xyzBounds(points);let dim=1;while(dim<Math.max(...lens))dim*=2;
   const table=[null,null],keys=new Map();
   const visit=(ps,size,x,y,z)=>{
     if(!ps.length)return 0;if(ps.length===size**3)return 1;
     const h=size/2,groups=Array.from({length:8},()=>[]);
     for(const p of ps)groups[(p[0]>=x+h?4:0)+(p[1]>=y+h?2:0)+(p[2]>=z+h?1:0)].push(p);
     const cs=groups.map((g,i)=>visit(g,h,x+(i&4?h:0),y+(i&2?h:0),z+(i&1?h:0)));
     const key=cs.join(",");if(keys.has(key))return keys.get(key);
     const id=table.length;table.push(cs);keys.set(key,id);return id;
   };
   const root=visit(points,dim,...lo),out=[83,86,68,49];for(const n of lo)sv(out,n);for(const n of lens)uv(out,n);uv(out,dim);uv(out,table.length-2);
   for(const cs of table.slice(2))for(const id of cs)uv(out,id);uv(out,root);
   // Decode independently, compare the same original occupancy.
   let expanded=new Set();const expand=(id,size,x,y,z)=>{
     if(!id)return;if(id===1){for(let i=x;i<x+size;i++)for(let j=y;j<y+size;j++)for(let k=z;k<z+size;k++)expanded.add([i,j,k].join(","));return}
     const h=size/2;table[id].forEach((c,i)=>expand(c,h,x+(i&4?h:0),y+(i&2?h:0),z+(i&1?h:0)));
   };
   expand(root,dim,...lo);assert(expanded.size===points.length&&points.every(p=>expanded.has(p.join(","))),"3D DAG baseline mismatch");
   return {bytes:Uint8Array.from(out),nodes:table.length-2};
 }
 function bitmap(points){
   const [lo,lens]=xyzBounds(points),[a,b,c]=lens,n=a*b*c;
   if(n>100000000)throw Error("Bitmap too large for baseline");
   const hdr=[66,77,80,49];for(const v of lo)sv(hdr,v);for(const v of lens)uv(hdr,v);
   const buf=new Uint8Array(hdr.length+Math.ceil(n/8));buf.set(hdr);
   for(const [x,y,z] of points){const i=((x-lo[0])*b+y-lo[1])*c+z-lo[2];buf[hdr.length+(i>>3)]|=1<<(i&7)}
   return buf;
 }
 function make(name){
   const ps=[],s=new Set(),add=(x,y,z)=>{const k=[x,y,z].join(",");if(!s.has(k)){ps.push([x,y,z]);s.add(k)}};
   const grid=(a,b,c,fn)=>{for(let x=a[0];x<=a[1];x++)for(let y=b[0];y<=b[1];y++)for(let z=c[0];z<=c[1];z++)if(fn(x,y,z))add(x,y,z)};
   if(name==="cube")grid([0,4],[0,4],[0,4],()=>true);
   if(name==="sphere")grid([-8,8],[-8,8],[-8,8],(x,y,z)=>x*x+y*y+z*z<=64);
   if(name==="torus")grid([-9,9],[-9,9],[-4,4],(x,y,z)=>(Math.hypot(x,y)-6)**2+z*z<=7.5);
   if(name==="shell")grid([0,6],[0,6],[0,6],(x,y,z)=>!(x>=2&&x<=4&&y>=2&&y<=4&&z>=2&&z<=4));
   if(name==="overlap"){grid([0,2],[0,2],[0,2],()=>true);grid([9,11],[9,11],[9,11],()=>true);}
   if(name==="linked"){grid([-9,9],[-9,9],[-3,3],(x,y,z)=>(Math.hypot(x,y)-6)**2+z*z<=2.1);grid([-3,3],[-9,9],[-9,9],(x,y,z)=>(Math.hypot(y-5,z)-6)**2+x*x<=2.1);}
   return ps;
 }
 const old={cube:[183,115,18,58],sphere:[1318,550,266,360],torus:[631,244,136,263],shell:[532,213,33,96],overlap:[97,68,31,45],linked:[882,412,201,282]};
 const rows=[];
 for(const name of [...Object.keys(old),"fibonacci_depth10"]){
   const points=name.startsWith("fibonacci")?[...new Arena().fibonacci(10,13,[[0,4],[6,9]],[[1,6]]).voxels()]:make(name);
   const arena=new Arena(),d=planarBounds(points);
   let t=timer(),g=arena.fromVoxels(d,points),encode_ms=timer()-t;
   const data=g.toBytes(),decoded=Volume.fromBytes(data);assert(decoded.count()===BigInt(points.length)&&points.every(p=>decoded.contains(...p)),"Benchmark roundtrip");
   t=timer();const dag=svdag(points),svdag_ms=timer()-t,bit=bitmap(points);
   const row={shape:name,voxels:points.length,gpl_motifs:g.reachable().length,gpl_bytes:data.length,svdag_nodes:dag.nodes,svdag_bytes:dag.bytes.length,bitmap_bytes:bit.length,encode_ms,svdag_ms};
   if(old[name])Object.assign(row,{old_rblc_raw:old[name][0],old_rblc_zlib:old[name][1],old_bitmap_zlib:old[name][2],old_octree_zlib:old[name][3]});
   if(compress)Object.assign(row,{gpl_zlib:compress(data).length,svdag_zlib:compress(dag.bytes).length,bitmap_zlib:compress(bit).length});
   rows.push(row);
 }
 const large=[];
 for(const depth of [15,20,25,30,35]){
   const a=new Arena(),height=144;let t=timer(),F=a.fibonacci(depth,height,[[0,4],[6,9]],[[1,6]]),build_ms=timer()-t;
   const [,,w,h]=F.domain;let l=1n,s=0n;for(let i=0;i<depth;i++)[l,s]=[l+s,l];
   assert(F.count()===(7n*l+5n*s)*BigInt(height),"Analytic Fibonacci volume");
   const B=a.fibonacci(depth,height,[[2,3],[7,8]],[[2,4]]);
   a.stats={pairs:0,hits:0,leafAlgebra:0,splits:0};
   t=timer();const C=F.operation(B,"difference"),boolean_ms=timer()-t;
   assert(C.count()===F.count()-B.count(),"Repeated Boolean");
   const stats={...a.stats};
   t=timer();const faces=C.surfaceCount(),surface_ms=timer()-t;
   const before=a.nodes.length; t=timer();const edit=C.edit(0,0,0,false),edit_ms=timer()-t;
   assert(edit.count()===C.count()-1n,"Large persistent edit");
   const data=C.toBytes();assert(Volume.fromBytes(data).count()===C.count(),"Large roundtrip");
   large.push({depth,width:w,height:h,voxels:String(F.count()),input_bytes:F.toBytes().length,result_voxels:String(C.count()),result_bytes:data.length,result_motifs:C.reachable().length,build_ms,boolean_ms,unique_boolean_pairs:stats.pairs,cache_hits:stats.hits,surface_faces:String(faces),surface_ms,overlap_pairs:a.stats.overlapPairs,edit_ms,new_arena_nodes_after_edit:a.nodes.length-before,edited_bytes:edit.toBytes().length});
 }
 const solid=[];
 for(const n of [64,256,1024]){
   const a=new Arena(),d=[-(n-1),-(n-1),2*n-1,2*n-1],lo=n/4,hi=3*n/4;
   let t=timer();const A=a.box(d,[0,n,0,n,0,n]),B=a.box(d,[lo,hi,lo,hi,0,n]),build_ms=timer()-t;
   t=timer();const C=A.operation(B,"difference"),boolean_ms=timer()-t;
   assert(C.count()===BigInt(n)**3n-BigInt(n)*BigInt(hi-lo)**2n,"Through-hole volume");
   t=timer();const faces=C.surfaceCount(),surface_ms=timer()-t;
   const expected=6n*BigInt(n)**2n-2n*BigInt(hi-lo)**2n+4n*BigInt(hi-lo)*BigInt(n);
   assert(faces===expected,"Analytic through-hole surface");
   solid.push({side:n,voxels:String(A.count()),cut_voxels:String(C.count()),cut_faces:String(faces),input_bytes:A.toBytes().length,cut_bytes:C.toBytes().length,cut_motifs:C.reachable().length,build_ms,boolean_ms,surface_ms});
 }
 return {ordinary:rows,generated_fibonacci:large,analytic_through_hole:solid,notes:["All sizes are actual serialized uncompressed bytes unless labelled zlib. Old RBLC figures are from committed benchmark_results.json for exactly the same solids.","Fibonacci cases are generated from two motifs, not from arbitrary dense input; ordinary comparisons all start from explicit identical voxel sets.","Times are local millisecond-resolution measurements. The 3D DAG baseline timing includes independent validation; do not interpret as a fair speed comparison.","3D DAG is a simple hash-consed octree with varint child IDs, not an optimized state-of-the-art implementation."]};
};
console.log(JSON.stringify(benchmark(api,b=>deflateSync(b,{level:9})),null,2));
