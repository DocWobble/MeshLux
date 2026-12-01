import * as api from './executable_field.mjs';
import * as hrg from './hybrid_geometry.mjs';
const run=function run(api,hrg){
 const {FieldArena,ExecutableState,fromHybrid,C,W,opp,equilibrium}=api;
 const assert=(b,m)=>{if(!b)throw Error(m)};
 const D=[[1,0,0],[-1,0,0],[0,1,0],[0,-1,0],[-1,-1,1],[1,1,-1]];
 const P=C.map(([x,y,z])=>[x-z,y-z,z]);
 const tile=(q,r,h)=>h!==0&&h!==7&&!(q===3&&r===4&&h===3)?1:0;
 const initial=(q,r,h)=>tile(q,r,h)?BigInt((q+2*r+h)%5-2):0n;
 const fluidInit=(q,r,h)=>tile(q,r,h)?equilibrium(1+0.001*((q+r)%3),[.025+.002*h,.003*((r%3)-1),0]):Array(19).fill(0);
 const pts=[];for(let q=0;q<8;q++)for(let r=0;r<8;r++)for(let h=0;h<8;h++)if(tile(q,r,h))pts.push([q+h,r+h,h]);
 const model=hrg.compile(pts).volume;
 function state(depth,kind,defect=true){
   const a=new FieldArena(depth),m=a.repeat(fromHybrid(a,model,[0,0,0],3),depth-3);
   let roots=kind==="wave"?[m,a.repeat(a.fromFunction(initial,3),depth-3),a.Z]:[m,...Array.from({length:19},(_,i)=>a.repeat(a.fromFunction((q,r,h)=>fluidInit(q,r,h)[i],3),depth-3))];
   let s=new ExecutableState(a,kind,roots,0,1.1);if(defect)s=s.edit([11,13,12],false);return s
 }
 // Independent explicit implementation, with identical physical coordinates.
 function dense(n,kind,steps){
   const size=n*n*n,m=new Uint8Array(size),idx=(q,r,h)=>(q*n+r)*n+h;
   const neighbors=(q,r,h,d)=>idx((q+d[0]+n)%n,(r+d[1]+n)%n,(h+d[2]+n)%n);
   let u=new Float64Array(size),prev=new Float64Array(size),f=kind==="fluid"?Array.from({length:19},()=>new Float64Array(size)):null;
   for(let q=0;q<n;q++)for(let r=0;r<n;r++)for(let h=0;h<n;h++){const i=idx(q,r,h),a=q%8,b=r%8,c=h%8;m[i]=tile(a,b,c);if(q===11&&r===13&&h===12)m[i]=0;if(!m[i])continue;
    if(f){const v=fluidInit(a,b,c);for(let j=0;j<19;j++)f[j][i]=v[j]}else u[i]=Number(initial(a,b,c))}
   const start=Date.now();
   for(let t=0;t<steps;t++){
    if(kind==="wave"){const next=new Float64Array(size);for(let q=0;q<n;q++)for(let r=0;r<n;r++)for(let h=0;h<n;h++){const i=idx(q,r,h);if(m[i]){let x=12*u[i]-36*prev[i];for(const d of D){const j=neighbors(q,r,h,d);if(m[j])x+=u[j]-u[i]}next[i]=x}}prev=u;u=next}
    else{const post=Array.from({length:19},()=>new Float64Array(size)),next=Array.from({length:19},()=>new Float64Array(size));
     for(let i=0;i<size;i++)if(m[i]){let rho=0,ux=0,uy=0,uz=0;for(let k=0;k<19;k++){const v=f[k][i];rho+=v;ux+=v*C[k][0];uy+=v*C[k][1];uz+=v*C[k][2]}ux/=rho;uy/=rho;uz/=rho;const uu=ux*ux+uy*uy+uz*uz;
      for(let k=0;k<19;k++){const cu=C[k][0]*ux+C[k][1]*uy+C[k][2]*uz,eq=W[k]*rho*(1+3*cu+4.5*cu*cu-1.5*uu);post[k][i]=f[k][i]+1.1*(eq-f[k][i])}}
     for(let q=0;q<n;q++)for(let r=0;r<n;r++)for(let h=0;h<n;h++){const i=idx(q,r,h);if(m[i])for(let k=0;k<19;k++){const j=neighbors(q,r,h,P[k].map(x=>-x));next[k][i]=m[j]?post[k][j]:post[opp[k]][i]}}f=next}
   }return {m,fields:f||[u,prev],ms:Date.now()-start}
 }
 const rows=[];
 for(const [kind,steps] of [["wave",5],["fluid",3]]){
   const s=state(6,kind),mass0=kind==="fluid"?s.roots.slice(1).reduce((v,id)=>v+s.arena.sum(id),0):null;
   let t=Date.now();const out=s.advance(steps),ms=Date.now()-t;
   const reference=dense(64,kind,steps);let error=0,checks=0;
   const recovered=ExecutableState.decode(out.encode());
   for(let q=0;q<64;q++)for(let r=0;r<64;r++)for(let h=0;h<64;h++){const i=(q*64+r)*64+h,v=recovered.at([q,r,h]);assert(v[0]===reference.m[i],"mask");for(let j=1;j<v.length;j++){error=Math.max(error,Math.abs(Number(v[j])-reference.fields[j-1][i]));checks++}}
   assert(error<1e-12,"full field mismatch "+kind+" "+error);
   const mass1=kind==="fluid"?out.roots.slice(1).reduce((v,id)=>v+out.arena.sum(id),0):null;
   if(kind==="fluid")assert(Math.abs(mass1-mass0)/mass0<1e-13,"mass");
   const cont=recovered.advance(1),direct=out.advance(1);
   for(let i=0;i<100;i++){const p=[(i*31)%64,(i*23)%64,(i*19)%64];assert(cont.at(p).every((x,j)=>x===direct.at(p)[j]),"resume")}
   rows.push({kind,steps,fullFieldValuesVerified:checks,error,compressedAdvanceMs:ms,denseAdvanceMs:reference.ms,denseFieldBytes:64**3*(1+8*(kind==="wave"?2:19)),massRelativeError:mass0===null?null:Math.abs(mass1-mass0)/mass0,...out.stats()});
   // Full field on a billion-site domain with one unique defect; local
   // comparisons against the complete smaller reference with matching causal past.
   const big=state(10,kind),b0=kind==="fluid"?big.roots.slice(1).reduce((v,id)=>v+big.arena.sum(id),0):null;
   t=Date.now();const b=big.advance(steps),bm=Date.now()-t;
   let checked=0,max=0;for(let q=0;q<32;q++)for(let r=0;r<32;r++)for(let h=0;h<32;h++){if(q<2*steps||r<2*steps||h<steps)continue;const v=b.at([q,r,h]),w=out.at([q,r,h]);v.forEach((x,i)=>{max=Math.max(max,Math.abs(Number(x)-Number(w[i])));checked++})}
   assert(max<1e-12,"big causal check");
   // Far-away regular motif check: independently evolve a defect-free tile.
   const reg=state(3,kind,false).advance(steps);
   for(let q=0;q<8;q++)for(let r=0;r<8;r++)for(let h=0;h<8;h++){const v=b.at([512+q,512+r,512+h]),w=reg.at([q,r,h]);v.forEach((x,i)=>{assert(x===w[i],"far motif");checked++})}
   const b1=kind==="fluid"?b.roots.slice(1).reduce((v,id)=>v+b.arena.sum(id),0):null;
   if(b0!==null)assert(Math.abs(b1-b0)/b0<1e-13,"big mass");
   rows.push({kind,steps,checkedValues:checked,error:max,compressedAdvanceMs:bm,denseFieldBytes:1024**3*(1+8*(kind==="wave"?2:19)),massRelativeError:b0===null?null:Math.abs(b1-b0)/b0,...b.stats()});
 }
 return {hrgInputPoints:pts.length,hrgBytes:model.encode().length,rows};
};
console.log(JSON.stringify(run(api,hrg),null,2));
