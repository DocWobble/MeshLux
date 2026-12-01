import * as rgp from '../implicit-phi-geometry/implicit_phi_geometry.mjs';
import * as hrg from './hybrid_geometry.mjs';
import * as wave from './wave_state.mjs';
const run=function run(rgp,hrg,wave){
 const {WaveState}=wave,dirs=[[1,0,0],[-1,0,0],[0,1,0],[0,-1,0],[0,0,1],[0,0,-1]],key=p=>p.join(",");
 const inside=(p,b)=>p.every((v,i)=>v>=b[2*i]&&v<b[2*i+1]),assert=(b,m)=>{if(!b)throw Error(m)};
 const body=(b,defects=[])=>{const a=new rgp.Arena();let v=new hrg.Hybrid(a.volume(a.box(b)));for(const [p,on] of defects)v=v.edit(...p,on);return v};
 function explicit(b,defects,sources,T,probes=null,exact=true){
  let V=new Set();for(let x=b[0];x<b[1];x++)for(let y=b[2];y<b[3];y++)for(let z=b[4];z<b[5];z++)V.add(key([x,y,z]));
  for(const [p,on] of defects){if(on)V.add(key(p));else V.delete(key(p))}
  const P=[...V].map(p=>p.split(",").map(Number)),idx=new Map(P.map((p,i)=>[key(p),i]));
  const n=P.length,N=Int32Array.from(P.flatMap(p=>dirs.map(d=>idx.get(key(p.map((v,i)=>v+d[i])))??-1))),degree=P.map((_,i)=>{let n=0;for(let j=0;j<6;j++)if(N[i*6+j]>=0)n++;return n});
  const A=P.map(p=>sources.reduce((v,s)=>v+(inside(p,s.region)?BigInt(s.amplitude??1):0n),0n));
  const Q=probes??P,indices=Q.map(p=>idx.get(key(p))),traces=Q.map(()=>[]);
  let prev=exact?Array(n).fill(0n):new Float64Array(n),u=exact?A:Float64Array.from(A,Number),next=exact?Array(n).fill(0n):new Float64Array(n),coef=degree.map(d=>exact?BigInt(12-d):(12-d)/6);
  const start=Date.now();
  for(let t=0;t<=T;t++){
   indices.forEach((j,i)=>traces[i].push(j===undefined?(exact?0n:0):u[j]));
   if(t===T)break;
   for(let i=0;i<n;i++){
    if(exact){let v=coef[i]*u[i]-36n*prev[i];for(let d=0;d<6;d++){const j=N[6*i+d];if(j>=0)v+=u[j]}next[i]=v}
    else {let v=0;for(let d=0;d<6;d++){const j=N[6*i+d];if(j>=0)v+=u[j]}next[i]=coef[i]*u[i]+v/6-prev[i]}
   }
   [prev,u,next]=[u,next,prev];
  }
  return {P,Q,traces,step_ms:Date.now()-start};
 }
 let checks=0,roundtrips=0;let seed=9721;const rnd=n=>{seed=(Math.imul(seed,1664525)+1013904223)>>>0;return (seed>>>12)%n};
 // Random small domains, including singleton dimensions and long histories that
 // traverse the entire body many times. Both removed and attached sites.
 for(let i=0;i<32;i++){
  const n=[rnd(4)+1,rnd(4)+1,rnd(4)+1],b=[-1,n[0]-1,2,n[1]+2,-2,n[2]-2],d=[];
  if(i%3!==0)d.push([[b[0]+rnd(n[0]),b[2]+rnd(n[1]),b[4]+rnd(n[2])],false]);
  if(i%2===0)d.push([[b[1],b[2],b[4]],true]);
  if(i%5===0)d.push([[b[1]+1,b[2],b[4]],true]);
  const src=[{region:[b[0]-1,b[1]+2,b[2],b[3],b[4],b[4]+1],amplitude:2n},{region:b,amplitude:-1n}],T=8+i%8;
  const v=body(b,d),w=new WaveState(v,src,T),r=explicit(b,d,src,T);
  const restored=WaveState.decode(w.encode());roundtrips++;
  for(let j=0;j<r.P.length;j++){const a=restored.trace(r.P[j]);assert(a.every((x,k)=>x===r.traces[j][k]),"random physical trace "+i+" "+r.P[j]);checks+=a.length}
 }
 const b=[0,32,0,32,0,32],d=[[[15,15,15],false],[[16,15,15],false],[[32,15,15],true]],src=[{region:[0,16,0,32,0,32],amplitude:1n},{region:[18,23,12,20,10,18],amplitude:-2n}],T=36,probes=[[0,0,0],[15,14,15],[16,15,16],[20,12,12],[31,31,31],[32,15,15],[25,16,13],[12,16,14]];
 const p=explicit(b,d,[],0).P;let start=Date.now();const compiled=hrg.compile(p),compile_ms=Date.now()-start;
 assert(compiled.volume.base.a.nodes[compiled.volume.base.id].tag==="box","discovery not box");
 assert(compiled.volume.count()===BigInt(p.length),"compile count");
 start=Date.now();const w=new WaveState(compiled.volume,src,T),init_ms=Date.now()-start;
 start=Date.now();const values=probes.map(p=>w.trace(p)),query_ms=Date.now()-start;
 const ref=explicit(b,d,src,T,probes);assert(values.every((a,i)=>a.every((x,t)=>x===ref.traces[i][t])),"benchmark exact");
 const dbl=explicit(b,d,src,T,probes,false);
 let error=0;values.forEach((a,i)=>a.forEach((x,t)=>{error=Math.max(error,Math.abs(Number(x)/6**t-dbl.traces[i][t]))}));
 const small={occupied_sites:p.length,initial_region_sites:16384+5*8*8,steps:T,probes:probes.length,checked_values:probes.length*(T+1),inverse_compile_ms:compile_ms,physical_compile_ms:init_ms,trace_ms:query_ms,explicit_bigint_step_ms:ref.step_ms,explicit_float64_step_ms:dbl.step_ms,float64_max_abs_error:error,...w.stats()};
 // A huge solid with distributed excitation and one missing site. Independent
 // explicit reference is a causally sufficient crop with matching real faces.
 const side=1000000,mid=side/2,T2=24,B=[0,side,0,side,0,side],D=[[[mid,1,1],false]],S=[{region:[0,mid,0,side,0,side],amplitude:1n}],Q=[[mid-1,0,0],[mid+1,1,1],[mid-6,2,0],[mid+9,0,3]];
 const g=body(B,D);start=Date.now();const big=new WaveState(g,S,T2),biginit=Date.now()-start;
 start=Date.now();const v=Q.map(p=>big.trace(p)),bigquery=Date.now()-start;
 const C=[mid-40,mid+40,0,32,0,32],r=explicit(C,D,S,T2,Q);
 assert(v.every((a,i)=>a.every((x,t)=>x===r.traces[i][t])),"huge reference mismatch");
 const bigresult={occupied_sites:String(g.count()),excitation_sites:String(BigInt(mid)*BigInt(side)**2n),steps:T2,probes:Q.length,checked_values:Q.length*(T2+1),physical_compile_ms:biginit,trace_ms:bigquery,causal_crop_sites:r.P.length,causal_crop_bigint_step_ms:r.step_ms,...big.stats(),example_pressure:{point:Q[0],step:T2,numerator:String(v[0][T2]),denominator:String(6n**BigInt(T2))}};
 return {random_cases:32,exact_values:checks,serialized_roundtrips:roundtrips,compiled_cloud:small,large_body:bigresult};
};
console.log(JSON.stringify(run(rgp,hrg,wave),null,2));
