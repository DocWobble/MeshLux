import * as api from './implicit_phi_geometry.mjs';
import * as gpl from '../golden-planar-lattice/golden_planar_lattice.mjs';
const run=function run(api,gpl){
 const {Scalar,phi,poly,Arena}=api;
 const check=(p,m)=>{if(!p)throw Error(m)};
 const key=p=>p.join(",");
 const same=(a,b,m)=>check(a.size===b.size&&[...a].every(k=>b.has(k)),m);
 const vox=(v,res=1)=>new Set([...v.voxels(res)].map(key));
 const a=new Arena();
 for(let n=-100;n<=100;n++){check(phi(n+2).cmp(phi(n+1).add(phi(n)))===0,"recurrence");check(phi(n).mul(phi(-n)).cmp(1)===0,"inverse")}
 check(poly([[1,1],[1,-2]]).cmp(2)===0,"2");
 check(poly([[1,2],[1,-2]]).cmp(3)===0,"3");
 check(poly([[1,3],[-1,-3]]).cmp(4)===0,"4");
 const s=new Scalar(0,0,1);check(s.square().cmp(poly([[1,1],[1,-2]]))===0,"radical");
 let state=92342;const rnd=n=>{state=(Math.imul(state,1664525)+1013904223)>>>0;return state%n};
 // Verify exact signs and floors with a floating oracle on bounded
 // random values only when well separated from numerical boundaries.
 let scalarChecks=0;
 const T=(1+Math.sqrt(5))/2;
 for(let i=0;i<1000;i++){const p=Array.from({length:4},()=>rnd(201)-100),d=rnd(20)+1,x=new Scalar(...p,d);
   const f=(p[0]+p[1]*T+Math.sqrt(2)*(p[2]+p[3]*T))/d;
   if(Math.abs(f)>1e-8){check(x.sgn()===Math.sign(f),"scalar sign");scalarChecks++}
   if(Math.abs(f-Math.round(f))>1e-8){check(x.floor()===BigInt(Math.floor(f)),"scalar floor");scalarChecks++}
 }
 const ops=["union","intersection","difference","xor"];
 let boolChecks=0;
 for(let i=0;i<40;i++){
   const A=Array.from({length:3},()=>rnd(5)-2),B=Array.from({length:3},()=>rnd(5)-2),ra=rnd(3)+1,rb=rnd(3)+1;
   const p=a.ball(A,ra),q=a.ball(B,rb);
   for(const op of ops){const v=a.volume(a.op(op,p,q)),actual=vox(v),expected=new Set();
     for(let x=-5;x<=5;x++)for(let y=-5;y<=5;y++)for(let z=-5;z<=5;z++){
       const u=[x,y,z].reduce((v,c,i)=>v+(c-A[i])**2,0)<=ra**2,w=[x,y,z].reduce((v,c,i)=>v+(c-B[i])**2,0)<=rb**2;
       if(op==="union"?u||w:op==="intersection"?u&&w:op==="difference"?u&&!w:u!==w)expected.add(key([x,y,z]));
     }
     same(actual,expected,"sphere Boolean "+op);boolChecks++
   }
 }
 const box=a.box([0,8,0,8,0,8]),hole=a.box([2,6,2,6,0,8]),v=a.volume(a.op("difference",box,hole));
 const sizes=[];
 for(const resolution of [1,128,1000000,1000000000]){
   const t=Date.now(),r=v.boxStats(resolution);
   check(r.voxels===384n*BigInt(resolution)**3n&&r.faces===480n*BigInt(resolution)**2n,"analytic bore");
   sizes.push({resolution,voxels:String(r.voxels),faces:String(r.faces),arrangement_cells:r.arrangementCells,bytes:v.encode().length,ms:Date.now()-t})
 }
 const G=v.toGPL(new gpl.Arena());
 same(new Set([...G.voxels()].map(key)),vox(v),"GPL bridge");
 check(G.surfaceCount()===v.boxStats().faces,"GPL surface");
 const mesh=G.mesh();check(mesh.quads.length===480,"mesh export");
 const f=a.fourCircles(4),v2=a.volume(f.voids),enc=v2.encode(),dec=Arena.decode(enc);
 // Independent geometric oracle: explicit transformed disks, evaluated
 // away from rounding ambiguities. No planar interval code used.
 const disks=[];let scale=1,angle=0,lambda=(Math.sqrt(2)-1)/2;
 for(let i=0;i<=4;i++){for(const x of [-1,1])for(const y of [-1,1])disks.push([scale*(Math.cos(angle)*x-Math.sin(angle)*y),scale*(Math.sin(angle)*x+Math.cos(angle)*y),scale]);scale*=lambda;angle+=Math.PI/4}
 let checked=0,solidCount=0;
 const fsolid=a.volume(f.solid),g=16;
 // Sample one z-plane; test boundary separately at exact circle tangencies.
 for(let x=-2*g;x<=2*g;x++)for(let y=-2*g;y<=2*g;y++){
   const distances=disks.map(([cx,cy,r])=>(x/g-cx)**2+(y/g-cy)**2-r*r);
   if(distances.some(d=>Math.abs(d)<1e-10))continue;
   const u=distances.some(d=>d<0),w=x<2*g&&y<2*g&&!u;
   check(fsolid.contains(x,y,0,g)===u,"rotated disks");
   check(v2.contains(x,y,0,g)===w&&dec.contains(x,y,0,g)===w,"negative space");
   checked++;if(u)solidCount++
 }
 check(fsolid.contains(0,16,0,16),"exact tangency");
 // Golden-radius annulus: exact integer samples and exact algebraic area factor.
 const disk=a.cylinder([0,0],phi(1),0,1),inner=a.cylinder([0,0],1,0,1),ring=a.volume(a.op("difference",disk,inner));
 const ringV=vox(ring,5);const expected=new Set();for(let x=-9;x<=9;x++)for(let y=-9;y<=9;y++)for(let z=0;z<5;z++){const k=x*x+y*y;if(k>25&&k<25*T*T)expected.add(key([x,y,z]))}
 same(ringV,expected,"golden annulus");
 check(phi(1).square().sub(1).cmp(phi(1))===0,"annulus area/pi");
 return {recurrences:201,scalarChecks,booleanCases:boolChecks,bore:sizes,gplBridge:{voxels:String(G.count()),faces:String(G.surfaceCount()),quads:mesh.quads.length},fourCircle:{depth:4,bytes:enc.length,independentPoints:checked,solidSamplesExcludingBoundary:solidCount},goldenAnnulus:{samples:ringV.size}}
};
console.log(JSON.stringify(run(api,gpl),null,2));
