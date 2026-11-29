import * as api from './golden_planar_lattice.mjs';
const benchmark2D=function benchmark2D(api){
 const motif=[[[0,6],[8,11]],[[1,5]],[[2,8]],[[0,3],[5,7]]],cut=[[[2,3],[9,10]],[[2,3]],[[4,6]],[[1,2]]];
 const result=[[[0,2],[3,6],[8,9],[10,11]],[[1,2],[3,5]],[[2,4],[6,8]],[[0,1],[2,3],[5,7]]];
 // Independent substitution-word adjacency oracle. No DAG methods used.
 const make=(i)=>({counts:[i===0?1n:0n,i===1?1n:0n],pairs:[0n,0n,0n,0n],first:i,last:i});
 const concat=(a,b)=>({counts:a.counts.map((v,i)=>v+b.counts[i]),pairs:a.pairs.map((v,i)=>v+b.pairs[i]+(i===2*a.last+b.first?1n:0n)),first:a.first,last:b.last});
 const intersect=(a,b,shift=0)=>BigInt(a.reduce((sum,[l,h])=>sum+b.reduce((s,[p,q])=>s+Math.max(0,Math.min(h,q+shift)-Math.max(l,p+shift)),0),0));
 const length=a=>BigInt(a.reduce((s,[l,h])=>s+h-l,0));
 const oracle=(d,bands)=>{
   let L=make(0),S=make(1);for(let i=0;i<d;i++)[L,S]=[concat(L,S),L];
   let vol=0n,x=0n,y=0n,z=0n;
   for(let a=0;a<2;a++)for(let b=0;b<2;b++){
     vol+=L.counts[a]*L.counts[b]*length(bands[2*a+b]);
     for(let c=0;c<2;c++){
       x+=L.pairs[2*a+b]*L.counts[c]*intersect(bands[2*a+c],bands[2*b+c]);
       y+=L.counts[c]*L.pairs[2*a+b]*intersect(bands[2*c+a],bands[2*c+b]);
       for(let e=0;e<2;e++)
         z+=L.pairs[2*a+b]*L.pairs[2*c+e]*intersect(bands[2*b+e],bands[2*a+c],-1);
     }
   }
   return {vol,faces:6n*vol-2n*(x+y+z)};
 };
 const rows=[];
 for(const depth of [12,18,24,30,35]){
   const a=new api.Arena();let t=Date.now(),F=a.fibonacci2D(depth,depth,motif),B=a.fibonacci2D(depth,depth,cut),build_ms=Date.now()-t;
   const input=oracle(depth,motif),expected=oracle(depth,result);
   if(F.count()!==input.vol)throw Error("Independent input count");
   t=Date.now();const C=F.operation(B,"difference"),boolean_ms=Date.now()-t,boolean_pairs=a.stats.pairs,boolean_hits=a.stats.hits;
   if(C.count()!==expected.vol||C.count()!==F.count()-B.count())throw Error("Independent cut count");
   t=Date.now();const faces=C.surfaceCount(),surface_ms=Date.now()-t;
   if(faces!==expected.faces)throw Error("Independent large surface count "+depth+": "+faces+" != "+expected.faces);
   const data=C.toBytes(),round=api.Volume.fromBytes(data);
   if(round.count()!==C.count())throw Error("Roundtrip");
   // Exact point query oracle using random addresses in the substitution word.
   const len=[1,2];for(let i=2;i<=depth;i++)len.push(len[i-1]+len[i-2]);
   const letter=(d,i)=>d===-1?1:d===0?0:i<len[d-1]?letter(d-1,i):letter(d===1?-1:d-2,i-len[d-1]);
   let rng=12345;
   for(let i=0;i<100;i++){rng=(Math.imul(rng,1664525)+1013904223)>>>0;const q=rng%len[depth];rng=(Math.imul(rng,1664525)+1013904223)>>>0;const r=rng%len[depth];
     const bands=result[2*letter(depth,q)+letter(depth,r)];if(JSON.stringify(round.fiber(q,r))!==JSON.stringify(bands))throw Error("Pointwise large decode");}
   const before=a.nodes.length;t=Date.now();const edit=C.edit(0,0,0,false),edit_ms=Date.now()-t;
   if(edit.count()!==C.count()-1n||C.contains(0,0,0)===false||edit.contains(0,0,0))throw Error("Persistent local edit");
   rows.push({depth,width:F.domain[2],height:F.domain[3],input_voxels:String(F.count()),input_bytes:F.toBytes().length,output_voxels:String(C.count()),output_bytes:data.length,output_motifs:C.reachable().length,build_ms,boolean_ms,boolean_pairs,boolean_hits,surface_faces:String(faces),surface_ms,overlap_pairs:a.stats.overlapPairs,edit_ms,edit_new_nodes:a.nodes.length-before,edited_bytes:edit.toBytes().length,independent_volume_and_surface_verified:true,independent_fiber_queries:100});
 }
 return rows;
};
console.log(JSON.stringify(benchmark2D(api),null,2));
