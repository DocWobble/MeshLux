import * as api from './executable_field.mjs';
const run=function run(api){
 const {FieldArena,ExecutableState,C,W,opp}=api;
 const rows=[],omega=1.1; const assert=(x,m)=>{if(!x)throw Error(m)};
 for(const [d,kind,steps] of [[4,"random",3],[5,"random",3],[5,"repeat",3],[6,"repeat",3]]){
  const n=2**d,N=n**3,mask=new Uint8Array(N),f=Array.from({length:19},()=>new Float64Array(N)),a=new FieldArena(d);
  let seed=325213;const rand=()=>{seed=(Math.imul(seed,1664525)+1013904223)>>>0;return seed/4294967296};
  const tileN=kind==="repeat"?4:n,local=Array.from({length:tileN**3},()=>{const m=rand()>.12?1:0;return [m,...W.map(w=>m?w*(.95+.1*rand()):0)]});
  const ix=(x,y,z)=>((x*n+y)*n+z),tile=(x,y,z)=>local[((x%tileN)*tileN+y%tileN)*tileN+z%tileN];
  for(let x=0;x<n;x++)for(let y=0;y<n;y++)for(let z=0;z<n;z++){const i=ix(x,y,z),v=tile(x,y,z);mask[i]=v[0];for(let k=0;k<19;k++)f[k][i]=v[k+1]}
  // Break exact periodicity without manufacturing a reduced spatial resolution.
  mask[ix(2,2,2)]=0;for(const v of f)v[ix(2,2,2)]=0;
  const initial=Array.from({length:20},(_,k)=>{if(kind==="random")return a.fromFunction((x,y,z)=>k?f[k-1][ix(x,y,z)]:mask[ix(x,y,z)]);const root=a.repeat(a.fromFunction((x,y,z)=>tile(x,y,z)[k],2),d-2);return a.edit(root,[2,2,2],0)});
  let st=new ExecutableState(a,"fluid",initial,0,omega);
  // Explicit typed-array stencil, no inner allocation, precomputed streamed addresses,
  // one collision/stream pass per step, no calls into the compressed evaluator.
  const offsets=C.map(([x,y,z])=>[x-z,y-z,z]);
  const nbr=offsets.map(([u,v,w])=>{const ar=new Uint32Array(N);for(let x=0;x<n;x++)for(let y=0;y<n;y++)for(let z=0;z<n;z++)ar[ix(x,y,z)]=ix((x+u+n)%n,(y+v+n)%n,(z+w+n)%n);return ar});
  const denseRun=()=>{let p=f.map(v=>v.slice()),q=f.map(v=>new Float64Array(N));const t=Date.now();for(let s=0;s<steps;s++){for(let i=0;i<N;i++)if(mask[i]){let rho=0,x=0,y=0,z=0;for(let k=0;k<19;k++){const v=p[k][i];rho+=v;x+=C[k][0]*v;y+=C[k][1]*v;z+=C[k][2]*v}x/=rho;y/=rho;z/=rho;const uu=x*x+y*y+z*z;for(let k=0;k<19;k++){const c=C[k],cu=((0+c[0]*x)+c[1]*y)+c[2]*z,e=W[k]*rho*(1+3*cu+4.5*cu*cu-1.5*uu),post=p[k][i]+omega*(e-p[k][i]);const j=nbr[k][i];if(mask[j])q[k][j]=post;else q[opp[k]][i]=post}}[p,q]=[q,p]}return {p,ms:Date.now()-t}};
  const ref=denseRun();const t=Date.now();st=st.advance(steps);const ms=Date.now()-t;
  const packed=st.encode(),decoded=ExecutableState.decode(packed);let count=0,err=0;
  for(let x=0;x<n;x++)for(let y=0;y<n;y++)for(let z=0;z<n;z++){const i=ix(x,y,z),v=decoded.at([x,y,z]);assert(v[0]===mask[i],"mask");for(let k=0;k<19;k++){err=Math.max(err,Math.abs(v[k+1]-ref.p[k][i]));count++}}
  assert(err===0,"mismatch "+err);
  rows.push({kind,side:n,sites:N,steps,values:count,maxAbsoluteError:err,compressedMs:ms,denseMs:ref.ms,serializedBytes:packed.length,rawFieldBytes:N*153,retainedArenaNodes:a.nodes.length,liveNodes:a.reachable(st.roots).size,localEvaluations:a.stats.leaves});
 }
 return rows
};
console.log(JSON.stringify(run(api),null,2));
