import * as api from './golden_planar_lattice.mjs';
const checks=function checks(api){
 const {Arena,Volume}=api;
 const key=p=>p.join(",");
 const eq=(x,y,label)=>{if(x!==y)throw Error(label+": "+x+" != "+y)};
 const seteq=(actual,expected,label)=>eq([...actual].sort().join("|"),[...expected].sort().join("|"),label);
 const N=[[1,0,0],[-1,0,0],[0,1,0],[0,-1,0],[0,0,1],[0,0,-1]];
 const oracle=points=>{const s=new Set(points.map(key)),f=new Set();for(const p of points)for(let d=0;d<6;d++){const q=p.map((n,i)=>n+N[d][i]);if(!s.has(key(q)))f.add(key([...p,d]))}return f};
 const vox=(x)=>new Set([...x.voxels()].map(key));
 const D=[-8,-8,17,17];
 let configurations=0,booleans=0;
 for(let bits=0;bits<256;bits++){
   const a=new Arena(),p=[];for(let i=0;i<8;i++)if(bits&(1<<i))p.push([i&1,(i>>1)&1,(i>>2)&1]);
   const x=a.fromVoxels(D,p);
   eq(x.count(),BigInt(p.length),"count");seteq(vox(Volume.fromBytes(x.toBytes())),new Set(p.map(key)),"roundtrip");
   eq(x.surfaceCount(),BigInt(oracle(p).size),"surface count");
   if(bits%17===0)seteq(new Set([...x.faces()].map(key)),oracle(p),"surface faces");
   configurations++;
 }
 let seed=7331;const rng=()=>{seed=(Math.imul(seed,1664525)+1013904223)>>>0;return seed/4294967296};
 for(let i=0;i<300;i++){
   const a=new Arena(),p=[],q=[];
   for(let x=-2;x<=2;x++)for(let y=-2;y<=2;y++)for(let z=-2;z<=2;z++){if(rng()<.27)p.push([x,y,z]);if(rng()<.27)q.push([x,y,z]);}
   const A=a.fromVoxels(D,p),B=a.fromVoxels(D,q),P=new Set(p.map(key)),Q=new Set(q.map(key));
   seteq(vox(Volume.fromBytes(A.toBytes())),P,"random roundtrip");eq(A.surfaceCount(),BigInt(oracle(p).size),"random surface");
   for(const op of ["union","intersection","difference","xor"]){
     const actual=A.operation(B,op),out=new Set([...P,...Q].filter(k=>op==="union"?P.has(k)||Q.has(k):op==="intersection"?P.has(k)&&Q.has(k):op==="difference"?P.has(k)&&!Q.has(k):P.has(k)!==Q.has(k)));
     seteq(vox(actual),out,"random "+op);eq(actual.count(),BigInt(out.size),"Boolean count");booleans++;
   }
   const E=A.edit(0,0,0,true);P.add("0,0,0");seteq(vox(E),P,"persistent edit");
   const T=A.translate(1,-1,1);seteq(vox(T),new Set(p.map(([x,y,z])=>key([x+1,y-1,z+1]))),"shift");
   configurations++;
 }
 // Boxes of independently randomized positions/sizes, including clipped affine bands.
 for(let i=0;i<60;i++){
   const a=new Arena(),p=[],q=[],boxes=[];
   for(let j=0;j<2;j++){const lo=Array.from({length:3},()=>Math.floor(rng()*5)-2),hi=lo.map(x=>x+1+Math.floor(rng()*4));boxes.push([lo[0],hi[0],lo[1],hi[1],lo[2],hi[2]]);
     const target=j?q:p;for(let x=lo[0];x<hi[0];x++)for(let y=lo[1];y<hi[1];y++)for(let z=lo[2];z<hi[2];z++)target.push([x,y,z]);}
   const A=a.box(D,boxes[0]),B=a.box(D,boxes[1]),P=new Set(p.map(key)),Q=new Set(q.map(key));
   seteq(vox(A),P,"analytic box");
   for(const op of ["union","intersection","difference","xor"]){
     const actual=A.operation(B,op),out=new Set([...P,...Q].filter(k=>op==="union"?P.has(k)||Q.has(k):op==="intersection"?P.has(k)&&Q.has(k):op==="difference"?P.has(k)&&!Q.has(k):P.has(k)!==Q.has(k)));
     seteq(vox(actual),out,"affine "+op);booleans++;
   }
   eq(A.surfaceCount(),BigInt(oracle(p).size),"box area");
 }
 // Fibonacci word against explicit substitution, plus one point edit and face oracle.
 const a=new Arena();let L="L",S="S";for(let i=0;i<9;i++){const p=[],F=a.fibonacci(i,5,[[0,4],[6,9]],[[1,6]]);
   for(let x=0;x<L.length;x++)for(let y=0;y<5;y++)for(const [lo,hi] of L[x]==="L"?[[0,4],[6,9]]:[[1,6]])for(let z=lo;z<hi;z++)p.push([x+z,y+z,z]);
   seteq(vox(F),new Set(p.map(key)),"Fibonacci word");eq(F.surfaceCount(),BigInt(oracle(p).size),"Fibonacci surface");[L,S]=[L+S,L];}
 const cube=a.box(D,[0,4,0,4,0,4]),hole=a.box(D,[1,3,1,3,0,4]),cut=cube.operation(hole,"difference");
 const m=cut.mesh();eq(m.quads.length,Number(cut.surfaceCount()),"mesh face count");
 const edges=new Map();for(const q of m.quads)for(let i=0;i<4;i++){const a=q[i],b=q[(i+1)%4],k=[Math.min(a,b),Math.max(a,b)].join(",");edges.set(k,(edges.get(k)||0)+1)}
 if([...edges.values()].some(x=>x!==2))throw Error("Closed through-hole mesh edge incidence");
 let rejected=0;for(const bytes of [new Uint8Array(),cut.toBytes().slice(0,-1),Uint8Array.from([...cut.toBytes(),1])])try{Volume.fromBytes(bytes)}catch{rejected++}
 eq(rejected,3,"invalid input rejection");
 return {configurations,booleans,analyticBoxPairs:60,fibonacciDepths:9,meshQuads:m.quads.length,invalidStreamsRejected:rejected};
};
const extendedChecks=function extendedChecks(api){
 const a=new api.Arena(),p=a.fromFibers([-2,-1,4,3],[[-2,-1,[[0,6],[8,9]]],[1,1,[[-4,3]]]]);
 if(p.count()!==14n||!p.contains(-2,-1,0)||p.contains(4,4,5))throw Error("fiber bridge");
 const q=p.translateUnclipped(10,-8,4);
 if(q.count()!==p.count()||![...p.voxels()].every(([x,y,z])=>q.contains(x+10,y-8,z+4)))throw Error("Unclipped translation");
 if(q.reframe([q.domain[0]-2,q.domain[1]-2,q.domain[2]+4,q.domain[3]+4]).count()!==q.count())throw Error("Reframe");
 const motifs=[[[0,6],[8,11]],[[1,5]],[[2,8]],[[0,3],[5,7]]];
 let L="L",S="S";
 for(let depth=0;depth<8;depth++){
   const F=a.fibonacci2D(depth,depth,motifs);
   const expected=new Set();
   for(let x=0;x<L.length;x++)for(let y=0;y<L.length;y++)for(const [lo,hi] of motifs[(L[x]==="S"?2:0)+(L[y]==="S"?1:0)])for(let z=lo;z<hi;z++)expected.add([x+z,y+z,z].join(","));
   const actual=new Set([...F.voxels()].map(p=>p.join(",")));
   if(actual.size!==expected.size||[...actual].some(k=>!expected.has(k)))throw Error("2D Fibonacci reconstruction");
   const N=[[1,0,0],[-1,0,0],[0,1,0],[0,-1,0],[0,0,1],[0,0,-1]];
   let area=0n;for(const key of expected){const p=key.split(",").map(Number);for(const d of N)if(!expected.has(p.map((v,i)=>v+d[i]).join(",")))area++}
   if(F.surfaceCount()!==area)throw Error("2D Fibonacci surface");
   [L,S]=[L+S,L];
 }
 return {fiberBridge:true,unclippedTranslation:true,reframe:true,twoDimensionalFibonacciDepths:8};
};
console.log(JSON.stringify({...checks(api),...extendedChecks(api)},null,2));
