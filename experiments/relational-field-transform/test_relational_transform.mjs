import * as a from './relational_transform.mjs';
const test=function test(a){
 const assert=(c,m)=>{if(!c)throw Error(m)};
 let seed=1474;const rand=()=>{seed=(Math.imul(seed,1664525)+1013904223)>>>0;return BigInt((seed>>>16)%101-50)};
 let checks=0;
 for(let j=0;j<16;j++){
  const n=[4,3,4],v=Array.from({length:48},rand),p=a.transform(n,(x,y,z)=>v[(x*3+y)*4+z]);
  for(let x=0;x<4;x++)for(let y=0;y<3;y++)for(let z=0;z<4;z++){assert(a.at(p,[x,y,z])===v[(x*3+y)*4+z],"inverse");checks++}
  const q=a.transform([3,3,3],()=>rand()),s=a.shift(p,[-2,1,3]),m=a.product(p,q);
  for(let k=0;k<10;k++){const x=[k%4-2,k%3,k%2];assert(a.at(s,x)===a.at(p,[x[0]-2,x[1]+1,x[2]+3]),"shift");assert(a.at(m,x)===a.at(p,x)*a.at(q,x),"product");checks+=2}
 }
 // Arbitrary coefficient data, high-degree, mixed terms, arbitrary signed coordinates.
 let waveChecks=0;
 for(let j=0;j<5;j++){
  const p=a.transform([3,3,3],()=>rand());
  for(let t=0;t<=8;t++){const u=a.wave(p,new Map(),t),v=a.waveClosed(p,t);for(const x of [[0,0,0],[1,2,3],[-2,3,0]]){assert(a.at(u,x)*v.den===a.at(v.num,x)*6n**BigInt(t),"wave time");waveChecks++}}
 }
 // Independent dense reference on a causal crop for degree-six data.
 // Exact BigInt at all sites in the central crop, with no shared polynomial code.
 const T=5,L=13,I=(x,y,z)=>(x*L+y)*L+z,fn=(x,y,z)=>BigInt(x*x*y*y*z*z+3*x*y-5*z+7);
 const p=a.transform([3,3,3],fn),V=a.waveClosed(p,T);
 let curr=Array.from({length:L**3},(_,i)=>fn(Math.floor(i/L**2)-6,Math.floor(i/L)%L-6,i%L-6)),prev=curr.map(()=>0n);
 for(let t=0;t<T;t++){const next=curr.map(()=>0n);for(let x=t+1;x<L-t-1;x++)for(let y=t+1;y<L-t-1;y++)for(let z=t+1;z<L-t-1;z++){const i=I(x,y,z);next[i]=6n*curr[i]-36n*prev[i]+curr[I(x-1,y,z)]+curr[I(x+1,y,z)]+curr[I(x,y-1,z)]+curr[I(x,y+1,z)]+curr[I(x,y,z-1)]+curr[I(x,y,z+1)]}[prev,curr]=[curr,next]}
 let denseChecks=0;for(let x=5;x<8;x++)for(let y=5;y<8;y++)for(let z=5;z<8;z++){assert(curr[I(x,y,z)]*V.den===a.at(V.num,[x-6,y-6,z-6])*6n**BigInt(T),"dense oracle");denseChecks++}
 const f=(x,y,z)=>BigInt(x+100*x*x+10000*y+1000000*y*y+100000000*z+10000000000*z*z);
 const F=a.transform([3,3,3],f),time=1000000000,start=Date.now(),U=a.waveClosed(F,time),ms=Date.now()-start;
 assert(a.waveClosed(new Map(),time).den===1n,"zero");
 // All distinct on 0..9^3 using separate base-100 digit ranges?
 // Instead use strictly increasing separated mixed-radix linear data and
 // quadratic x with a range 0..99^2+99, followed by base-10000 y,z.
 const unique=(x,y,z)=>BigInt(x*x+x)+10000n*BigInt(y)+1000000n*BigInt(z);
 const G=a.transform([3,2,2],unique),t=1000000000,R=a.waveClosed(G,t);
 assert(a.at(a.lap(G),[0,0,0])===2n,"laplacian");
 assert(a.at(R.num,[99,99,99])*3n===R.den*(3n*BigInt(t+1)*unique(99,99,99)+a.choose(t+2,3)),"closed formula");
 return {arbitraryTransformShiftProductChecks:checks,waveAlgebraChecks:waveChecks,independentDenseChecks:denseChecks,quadraticExample:{coefficients:F.size,time,terms:U.terms,queryMs:ms},nonrepeatingExample:{distinctSites:1000000,initialCoefficients:G.size,time,terms:R.terms,finalCoefficients:R.num.size,denominator:String(R.den),sampleNumerator:String(a.at(R.num,[99,99,99]))}}
};
console.log(JSON.stringify(test(a),null,2));
