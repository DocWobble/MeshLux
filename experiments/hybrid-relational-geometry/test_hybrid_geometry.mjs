import * as api from './hybrid_geometry.mjs';
const run=function run(api){
 const {compile,Hybrid}=api,rows=[];
 const N=[[1,0,0],[-1,0,0],[0,1,0],[0,-1,0],[0,0,1],[0,0,-1]];
 const key=p=>p.join(","),assert=(v,m)=>{if(!v)throw Error(m)};
 const grid=(n,f)=>{let p=[];for(let x=0;x<n;x++)for(let y=0;y<n;y++)for(let z=0;z<n;z++)if(f(x,y,z))p.push([x,y,z]);return p};
 let seed=999;const rand=n=>{seed=(Math.imul(seed,1664525)+1013904223)>>>0;return seed%n};
 function verify(v,P){let a=new Set(P.map(key)),c=0n,f=0n;for(const p of P){assert(v.contains(...p),"missing point "+p);for(const d of N)if(!a.has(key(p.map((x,i)=>x+d[i]))))f++}
  assert(v.count()===BigInt(a.size),"count");assert(v.surfaceCount()===f,"faces");return f}
 function dag(points){
  if(!points.length)return 8;const min=[0,1,2].map(i=>Math.min(...points.map(p=>p[i]))),max=[0,1,2].map(i=>Math.max(...points.map(p=>p[i])));let size=1;while(size<Math.max(...max.map((n,i)=>n-min[i]+1)))size*=2;
  const table=[],map=new Map(),u=n=>n<128?1:1+u(Math.floor(n/128));
  function rec(p,x,y,z,n){if(!p.length)return 0;if(p.length===n**3)return 1;const h=n/2,g=Array.from({length:8},()=>[]);for(const q of p)g[(q[0]>=x+h?4:0)+(q[1]>=y+h?2:0)+(q[2]>=z+h?1:0)].push(q);const c=g.map((p,i)=>rec(p,x+(i&4?h:0),y+(i&2?h:0),z+(i&1?h:0),h)),k=c.join(",");if(!map.has(k)){map.set(k,table.length+2);table.push(c)}return map.get(k)}
  const root=rec(points,...min,size);return 4+min.reduce((s,x)=>s+u(x>=0?2*x:-2*x-1),0)+max.reduce((s,x,i)=>s+u(x-min[i]+1),0)+u(size)+u(table.length)+table.reduce((s,c)=>s+c.reduce((s,x)=>s+u(x),0),0)+u(root)
 }
 const n=24;
 const examples=[
 ["cube",grid(16,()=>true)],
 ["square bore",grid(n,(x,y,z)=>!(x>=6&&x<17&&y>=7&&y<19))],
 ["sphere",grid(21,(x,y,z)=>(x-10)**2+(y-10)**2+(z-10)**2<=100)],
 ["sphere with cylindrical bore",grid(21,(x,y,z)=>(x-10)**2+(y-10)**2+(z-10)**2<=100&&(x-10)**2+(y-10)**2>9)],
 ["closed box shell",grid(18,(x,y,z)=>x<3||x>=15||y<3||y>=15||z<3||z>=15)],
 ["two components",grid(20,(x,y,z)=>x<7&&y<7&&z<7||x>=12&&y>=12&&z>=12)],
 ["torus",grid(25,(x,y,z)=>(Math.hypot(x-12,y-12)-8)**2+(z-12)**2<=6.25)],
 ["irregular random",grid(10,()=>rand(13)<4)]
 ];
 const noisy=new Map(examples[1][1].map(p=>[key(p),p]));for(let i=0;i<35;i++){const p=[rand(n),rand(n),rand(n)],k=key(p);if(noisy.has(k))noisy.delete(k);else noisy.set(k,p)}
 examples.push(["square bore with defects",[...noisy.values()]]);
 for(const [name,p] of examples){let t=Date.now();const {volume:v,stats}=compile(p),ms=Date.now()-t,d=Hybrid.decode(v.encode());const f=verify(d,p);rows.push({name,points:p.length,hybrid_bytes:v.encode().length,dag_bytes:dag(p),residual_fibers:stats.residualFibers,residual_voxels:stats.residualVoxels,base_nodes:stats.baseNodes,compile_ms:ms,faces:String(f),candidates:stats.examined})}
 let booleanCases=0;
 for(let i=0;i<12;i++){
   const A=grid(7,()=>rand(9)<5),B=grid(7,()=>rand(9)<4),a=compile(A).volume,b=compile(B).volume,sa=new Set(A.map(key)),sb=new Set(B.map(key));
   for(const op of ["union","intersection","difference","xor"]){
    const p=[...new Set([...sa,...sb])].filter(k=>op==="union"||op==="intersection"&&sa.has(k)&&sb.has(k)||op==="difference"&&sa.has(k)&&!sb.has(k)||op==="xor"&&sa.has(k)!==sb.has(k)).map(k=>k.split(",").map(Number));verify(Hybrid.decode(a.operation(b,op).encode()),p);booleanCases++;
   }
 }
 const A=compile(examples[1][1]).volume,B=compile(examples[8][1]).volume;
 let edit=A.edit(0,0,0,false).edit(6,7,0,true);
 assert(edit.count()===A.count(),"edit volume");
 const ep=examples[1][1].filter(p=>key(p)!=="0,0,0");ep.push([6,7,0]);verify(edit,ep);
 const P=examples[1][1],Q=new Set(examples[8][1].map(key));const cut=A.operation(B,"difference");verify(cut,P.filter(p=>!Q.has(key(p))));
 return {rows,booleanCases,local_edit_verified:true,defect_difference_verified:true}
};
const result=run(api);
const P=[];for(let x=-12;x<=12;x++)for(let y=-12;y<=12;y++)for(let z=-12;z<=12;z++)if(x*x+y*y+z*z<=122)P.push([x,y,z]);
const p=api.compile(P),d=api.Hybrid.decode(p.volume.encode());
if(d.count()!==BigInt(P.length)||P.some(v=>!d.contains(...v)))throw Error("phi roundtrip");
console.log(JSON.stringify({...result,phi:{points:P.length,bytes:p.volume.encode().length,model:p.volume.base?.encode(),residual:p.volume.residual.size}},null,2));
