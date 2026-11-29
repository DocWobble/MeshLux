import * as rgp from '../implicit-phi-geometry/implicit_phi_geometry.mjs';
import * as gpl from '../golden-planar-lattice/golden_planar_lattice.mjs';
const API=(function hybridFactory(rgp,gpl){
 const {Arena,Scalar,phi,pack,unpack}=rgp;
 const key=(q,r)=>q+","+r;
 const opTest=(x,y,op)=>op==="union"?!!(x||y):op==="intersection"?!!(x&&y):op==="difference"?!!(x&&!y):!!x!==!!y;
 const ops=["union","intersection","difference","xor"];
 const empty=[];
 function combine(a,b,op){
   const ev=[];for(const [i,s] of [[0,a],[1,b]])for(const [l,h] of s)ev.push([l,i,1],[h,i,-1]);
   ev.sort((a,b)=>a[0]-b[0]);const v=[0,0],out=[];let start=0;
   for(let i=0;i<ev.length;){const p=ev[i][0],old=opTest(...v,op);while(i<ev.length&&ev[i][0]===p){v[ev[i][1]]+=ev[i][2];i++}const next=opTest(...v,op);if(!old&&next)start=p;if(old&&!next)out.push([start,p]);}
   return out
 }
 const len=a=>a.reduce((s,[l,h])=>s+BigInt(h)-BigInt(l),0n);
 const int=n=>{if(!Number.isSafeInteger(n)||Math.abs(n)>1000000)throw Error("Integer coordinate outside supported domain");return n};
 function cloud(points){
   const m=new Map(),lo=[Infinity,Infinity,Infinity],hi=[-Infinity,-Infinity,-Infinity],seen=new Set();
   for(const p of points){if(p.length!==3)throw Error("Invalid sample");const [x,y,z]=p.map(int),k=key(x-z,y-z);if(!m.has(k))m.set(k,new Set());m.get(k).add(z);
     const s=p.join(",");if(!seen.has(s)){seen.add(s);p.forEach((v,i)=>{lo[i]=Math.min(lo[i],v);hi[i]=Math.max(hi[i],v+1)})}}
   const fibers=new Map();for(const [k,v] of m){const a=[];for(const h of [...v].sort((x,y)=>x-y)){if(a.length&&a.at(-1)[1]===h)a.at(-1)[1]++;else a.push([h,h+1])}fibers.set(k,a)}
   return {fibers,points:seen,bounds:seen.size?lo.flatMap((v,i)=>[v,hi[i]]):null}
 }
 const scalarNum=x=>{const p=x.p;if(p[1]||p[2]||p[3]||2n*p[0]%x.e)return null;const v=2n*p[0]/x.e;return v>-10000000n&&v<10000000n?Number(v):null};
 // Compile rational half-integer primitives to exact integer predicates.
 // Other algebraic primitives fall back to the existing exact RGP interpreter.
 function fastModel(v){
   if(!v)return {bounds:null,fiber:()=>[],at:()=>false};
   const nodes=v.a.nodes, memo=new Map();
   function visit(id){if(memo.has(id))return memo.get(id);const n=nodes[id];let f=null;
     if(n.tag==="box"){
       const b=n.args.map(scalarNum);if(b.every(x=>x!==null)){const e=b.map(x=>Math.ceil(x/2));
         f={at:(x,y,z)=>x>=e[0]&&x<e[1]&&y>=e[2]&&y<e[3]&&z>=e[4]&&z<e[5],
            fiber:(q,r)=>{const l=Math.max(e[0]-q,e[2]-r,e[4]),h=Math.min(e[1]-q,e[3]-r,e[5]);return l<h?[[l,h]]:[]}}}
     }else if(n.tag==="ball"||n.tag==="cylinder"){
       const [c,rad,z0,z1]=n.args,a=c.map(scalarNum),R=Number(rad.mul(2).square().floor()),z=c.length===2?[scalarNum(z0),scalarNum(z1)]:null;
       if(a.every(x=>x!==null)&&Number.isSafeInteger(R)&&R>=0&&R<1e14&&(!z||z.every(x=>x!==null))){
         const k=a.length,rr=R,extent=Math.ceil(Math.sqrt(R));
         const at=(x,y,h)=>{if(z&&(2*h<z[0]||2*h>=z[1]))return false;return (2*x-a[0])**2+(2*y-a[1])**2+(k===3?(2*h-a[2])**2:0)<=rr};
         const fiber=(q,r)=>{
           let lo=z?Math.ceil(z[0]/2):Math.ceil((a[2]-extent)/2),hi=z?Math.ceil(z[1]/2):Math.floor((a[2]+extent)/2)+1;
           if(lo>=hi)return [];
           // Convex integer quadratic along depth. Vertex rounded and clamped.
           const mid=Math.max(lo,Math.min(hi-1,Math.floor((a.reduce((s,x)=>s+x,0)-2*q-2*r)/(2*k)+.5)));
           const ok=h=>at(q+h,r+h,h);
           if(!ok(mid))return [];
           let l=lo,h=mid;while(l<h){const m=l+Math.floor((h-l)/2);if(ok(m))h=m;else l=m+1}const first=l;
           l=mid;h=hi;while(h-l>1){const m=l+Math.floor((h-l)/2);if(ok(m))l=m;else h=m}return [[first,h]]
         };f={at,fiber}
       }
     }else if(ops.includes(n.tag)){const a=visit(n.args[0]),b=visit(n.args[1]);if(a&&b)f={at:(x,y,z)=>opTest(a.at(x,y,z),b.at(x,y,z),n.tag),fiber:(q,r)=>combine(a.fiber(q,r),b.fiber(q,r),n.tag)}}
     memo.set(id,f);return f
   }
   const bounds=v.gridBounds(1),f=bounds.every(x=>Math.abs(x)<=10000000)?visit(v.id):null;
   const [x,X,y,Y,z,Z]=bounds;
   if(!f)return {bounds,at:(x,y,z)=>v.contains(x,y,z),fiber:(q,r)=>v.fiber(q,r)};
   return {...f,bounds,fiber:(q,r)=>q<x-Z+1||q>=X-z||r<y-Z+1||r>=Y-z?[]:f.fiber(q,r)}
 }
 function varints(){
   const out=[];const uv=n=>{n=BigInt(n);if(n<0n)throw Error("negative");while(n>=128n){out.push(Number(n&127n)|128);n>>=7n}out.push(Number(n))};
   const sv=n=>{n=BigInt(n);uv(n<0n?-2n*n-1n:2n*n)};return {out,uv,sv}
 }
 function residualBytes(m){
   const {out,uv,sv}=varints(),rows=[...m].map(([k,v])=>[...k.split(",").map(Number),v]).sort((a,b)=>a[0]-b[0]||a[1]-b[1]);
   uv(rows.length);let q=0,r=0;for(const [x,y,v] of rows){sv(x-q);sv(y-r);q=x;r=y;uv(v.length);let h=0;for(const [l,u] of v){sv(l-h);uv(u-l);h=u}}
   return Uint8Array.from(out)
 }

 function denseResidual(m){
   if(!m.size)return null;
   let q=Infinity,Q=-Infinity,r=Infinity,R=-Infinity,h=Infinity,H=-Infinity;
   for(const [k,v] of m){const [x,y]=k.split(",").map(Number);q=Math.min(q,x);Q=Math.max(Q,x+1);r=Math.min(r,y);R=Math.max(R,y+1);for(const [a,b] of v){h=Math.min(h,a);H=Math.max(H,b)}}
   const w=Q-q,d=R-r,z=H-h,N=w*d*z;
   if(!Number.isSafeInteger(N)||N>8000000)return null;
   const {out,uv,sv}=varints();for(const x of [q,r,h])sv(x);for(const x of [w,d,z])uv(x);
   const bits=new Uint8Array(Math.ceil(N/8));for(const [k,v] of m){const [x,y]=k.split(",").map(Number),base=((x-q)*d+y-r)*z-h;for(const [a,b] of v){let l=base+a,u=base+b;while(l<u&&l%8){bits[l>>3]|=1<<(l&7);l++}const end=u-u%8;if(end>l){bits.fill(255,l>>3,end>>3);l=end}while(l<u){bits[l>>3]|=1<<(l&7);l++}}}
   const b=new Uint8Array(out.length+bits.length);b.set(out);b.set(bits,out.length);return b
 }
 function boundsOf(b,e){
   let a=b?b.slice():[Infinity,-Infinity,Infinity,-Infinity,Infinity,-Infinity];
   for(const [k,v] of e){const [q,r]=k.split(",").map(Number);for(const [l,h] of v){a[0]=Math.min(a[0],q+l);a[1]=Math.max(a[1],q+h);a[2]=Math.min(a[2],r+l);a[3]=Math.max(a[3],r+h);a[4]=Math.min(a[4],l);a[5]=Math.max(a[5],h)}}
   return a[0]===Infinity?null:a
 }
 class Hybrid{
   constructor(base,residual=new Map()){this.base=base;this.residual=residual;this.model=fastModel(base);this.bounds=boundsOf(this.model.bounds,residual)}
   fiber(q,r){return combine(this.model.fiber(q,r),this.residual.get(key(q,r))||empty,"xor")}
   contains(x,y,z){return this.fiber(x-z,y-z).some(([l,h])=>z>=l&&z<h)}
   operation(other,op){
     if(!ops.includes(op))throw Error("Bad operation");
     const a=new Arena(),copy=(v)=>{if(!v)return null;const j=JSON.parse(v.encode()),ids=[];for(const [tag,p] of j.nodes){let id;
       if(tag==="box")id=a.box(p);else if(tag==="ball")id=a.ball(...p);else if(tag==="cylinder")id=a.cylinder(...p);
       else if(tag==="transform")id=a.transform(ids[p[0]],...p.slice(1));else id=a.op(tag,ids[p[0]],ids[p[1]]);ids.push(id)}return ids[j.root]};
     const x=copy(this.base),y=copy(other.base);
     const id=x===null?(op==="union"||op==="xor"?y:null):y===null?(op==="intersection"?null:x):x===y&&(op==="difference"||op==="xor")?null:a.op(op,x,y);
     const base=id===null?null:a.volume(id),out=new Map(),model=fastModel(base);
     for(const k of new Set([...this.residual.keys(),...other.residual.keys()])){
       const [q,r]=k.split(",").map(Number),v=combine(combine(this.fiber(q,r),other.fiber(q,r),op),model.fiber(q,r),"xor");if(v.length)out.set(k,v)
     }
     return new Hybrid(base,out)
   }
   edit(x,y,z,on){[x,y,z].forEach(int);const q=x-z,r=y-z,k=key(q,r),f=combine(this.fiber(q,r),[[z,z+1]],on?"union":"difference"),e=combine(f,this.model.fiber(q,r),"xor"),m=new Map(this.residual);if(e.length)m.set(k,e);else m.delete(k);return new Hybrid(this.base,m)}
   *fibers(limit=2000000){
     if(!this.bounds)return;if(!this.base){if(this.residual.size>limit)throw Error("Projected enumeration budget");for(const [k,v] of this.residual){const [q,r]=k.split(",").map(Number);yield [q,r,v]}return}const [x,X,y,Y,z,Z]=this.bounds,q=x-Z+1,Q=X-z,r=y-Z+1,R=Y-z;
     if((Q-q)*(R-r)>limit)throw Error("Projected enumeration budget");
     for(let i=q;i<Q;i++)for(let j=r;j<R;j++){const v=this.fiber(i,j);if(v.length)yield [i,j,v]}
   }
   count(){
     const base=this.base?.boxStats();if(!this.base||base){let c=base?.voxels||0n;for(const [k,e] of this.residual){const [q,r]=k.split(",").map(Number),a=this.model.fiber(q,r);c+=len(combine(a,e,"xor"))-len(a)}return c}
     let c=0n;for(const [, ,v] of this.fibers())c+=len(v);return c
   }
   surfaceCount(){
     const base=this.base?.boxStats();
     // Only edges incident on changed fibers can change the surface count.
     if(!this.base||base){
       let v=6n*(this.count()-(base?.voxels||0n))+(base?.faces||0n);
       for(const [dq,dr,dh] of [[1,0,0],[0,1,0],[-1,-1,1]]){
         const keys=new Set();for(const k of this.residual.keys()){const [q,r]=k.split(",").map(Number);keys.add(k);keys.add(key(q-dq,r-dr))}
         for(const k of keys){const [q,r]=k.split(",").map(Number),shift=a=>a.map(([l,h])=>[l-dh,h-dh]);
           const a=len(combine(this.fiber(q,r),shift(this.fiber(q+dq,r+dr)),"intersection"));
           const b=len(combine(this.model.fiber(q,r),shift(this.model.fiber(q+dq,r+dr)),"intersection"));v-=2n*(a-b)}
       }return v
     }
     let s=0n;for(const [q,r,a] of this.fibers()){s+=6n*len(a);for(const [dq,dr,dh] of [[1,0,0],[0,1,0],[-1,-1,1]])s-=2n*len(combine(a,this.fiber(q+dq,r+dr).map(([l,h])=>[l-dh,h-dh]),"intersection"))}return s
   }
   toGPL(limit=2000000){const a=new gpl.Arena();if(!this.bounds)return a.fromFibers([0,0,1,1],[]);const [x,X,y,Y,z,Z]=this.bounds;return a.fromFibers([x-Z+1,y-Z+1,X-x+Z-z-1,Y-y+Z-z-1],this.fibers(limit))}
   encode(){const b=this.base?pack(this.base):new Uint8Array(),s=residualBytes(this.residual),d=denseResidual(this.residual),use=d&&d.length<s.length,e=use?d:s,{out,uv}=varints();out.push(72,82,71,50);uv(b.length);const bytes=new Uint8Array(out.length+b.length+1+e.length);bytes.set(out);bytes.set(b,out.length);bytes[out.length+b.length]=use?1:0;bytes.set(e,out.length+b.length+1);return bytes}
   static decode(data){
     let i=0;const byte=()=>{if(i>=data.length)throw Error("truncated hybrid");return data[i++]};
     if([72,82,71].some(x=>byte()!==x))throw Error("signature");const version=byte();if(version!==49&&version!==50)throw Error("version");
     const uv=()=>{let n=0,m=1;for(let k=0;k<8;k++){const b=byte();n+=(b&127)*m;if(!Number.isSafeInteger(n))throw Error("varint overflow");if(b<128)return n;m*=128}throw Error("varint")};
     const sv=()=>{const n=uv();return n%2?-(n+1)/2:n/2};
     const size=uv();if(size>data.length-i)throw Error("base length");const base=size?unpack(data.slice(i,i+size)):null;i+=size;
     const mode=version===50?byte():0,e=new Map();if(mode===1){const q=sv(),r=sv(),h=sv(),w=uv(),d=uv(),z=uv(),N=w*d*z;if(!w||!d||!z||!Number.isSafeInteger(N)||N>8000000||data.length-i!==Math.ceil(N/8))throw Error("bitmap dimensions");for(let x=0;x<w;x++)for(let y=0;y<d;y++){const a=[];let start=-1;for(let k=0;k<=z;k++){const j=(x*d+y)*z+k,on=k<z&&(data[i+(j>>3)]&(1<<(j&7)));if(on&&start<0)start=k;if(!on&&start>=0){a.push([h+start,h+k]);start=-1}}if(a.length)e.set(key(q+x,r+y),a)}return new Hybrid(base,e)}if(mode!==0)throw Error("residual mode");const n=uv();let q=0,r=0;if(n>data.length)throw Error("residual count");
     for(let j=0;j<n;j++){const prev=[q,r];q+=sv();r+=sv();if(j&&(q<prev[0]||q===prev[0]&&r<=prev[1]))throw Error("noncanonical fiber");
       const k=uv(),a=[];let h=0;if(!k||k>data.length)throw Error("band count");
       for(let t=0;t<k;t++){const l=h+sv(),u=l+uv();if(l>=u||t&&l<=h)throw Error("invalid band");a.push([l,u]);h=u}e.set(key(q,r),a)}
     if(i!==data.length)throw Error("trailing data");return new Hybrid(base,e)
   }
 }
 function residualFor(base,c){
   if(!base)return new Map(c.fibers);
   const m=fastModel(base),b=boundsOf(m.bounds,c.fibers),[x,X,y,Y,z,Z]=b;
   const q=x-Z+1,Q=X-z,r=y-Z+1,R=Y-z;
   if((Q-q)*(R-r)>2000000)throw Error("Candidate projected budget");
   const e=new Map();for(let i=q;i<Q;i++)for(let j=r;j<R;j++){
     const k=key(i,j),v=combine(c.fibers.get(k)||empty,m.fiber(i,j),"xor");if(v.length)e.set(k,v)
   }return e
 }
 // Infer candidate primitive from bounding box and observed radial extent.
 // Every candidate is scored by actual encoded bytes, including exact residual.
 function primitives(a,b,pts=null,robust=true){
   const result=[a.box(b)],center=b.filter((_,i)=>!(i%2)).map((x,i)=>(x+b[i*2+1]-1)/2),span=center.map((x,i)=>Math.max(x-b[2*i],b[2*i+1]-1-x));
   const sc=x=>new Scalar(BigInt(Math.round(x*2)),0,0,0,2n);
   const r=(k)=>{let R=Math.max(...span.slice(0,k));if(pts?.length){let max=0;for(const p of pts)max=Math.max(max,p.slice(0,k).reduce((s,x,i)=>s+(x-center[i])**2,0));R=Math.sqrt(max)}
     const candidates=[Math.floor(R*2)/2,Math.ceil(R*2)/2,Math.ceil(R)];
     if(pts?.length){const v=k===3?Math.cbrt(3*pts.length/(4*Math.PI)):Math.sqrt(pts.length/(Math.PI*(b[5]-b[4])));
       const t=Math.round(v*2)/2;candidates.push(t-.5,t,t+.5);}
     return [...new Set(candidates)].filter(x=>x>0)};
   if(Math.max(...span)-Math.min(...span)<=2){for(const R of r(3))result.push(a.ball(center.map(sc),sc(R)));for(let n=-2;n<=30;n++){const R=phi(n);if(R.cmp(sc(Math.max(...span)-.5))>=0&&R.cmp(sc(Math.max(...span)+1.5))<=0)result.push(a.ball(center.map(sc),R));}}
   if(Math.abs(span[0]-span[1])<=2)for(const R of r(2))result.push(a.cylinder(center.slice(0,2).map(sc),sc(R),b[4],b[5]));

   // Robust support: ignore thin extreme slices when proposing geometry,
   // but never discard them from the exact residual.
   if(robust&&pts&&pts.length>=32){
     for(const fraction of [.15,.01]){const bb=b.slice();let changed=false;
     for(let i=0;i<3;i++){const counts=new Map();for(const p of pts)counts.set(p[i],(counts.get(p[i])||0)+1);
       let peak=0;for(const n of counts.values())peak=Math.max(peak,n);
       const keep=[...counts].filter(([,n])=>n>=Math.max(2,peak*fraction)).map(([x])=>x);
       if(keep.length){bb[2*i]=Math.min(...keep);bb[2*i+1]=Math.max(...keep)+1;
         if(bb[2*i]!==b[2*i]||bb[2*i+1]!==b[2*i+1])changed=true;}
     }
     if(changed){const inside=pts.filter(p=>p.every((v,i)=>v>=bb[2*i]&&v<bb[2*i+1]));result.push(...primitives(a,bb,inside,false));}}
   }
   return [...new Set(result)]
 }
 function compile(points,opts={}){
   const c=cloud(points),a=new Arena();let best=new Hybrid(null,c.fibers),bestSize=best.encode().length,examined=0;
   const trace=[];if(!c.bounds)return {volume:best,stats:{examined,trace}};
   const b=c.bounds,dim=b.filter((_,i)=>!(i%2)).map((x,i)=>b[2*i+1]-x),dense=dim.reduce((x,y)=>x*y,1),p=[...c.points].map(k=>k.split(",").map(Number));
   const score=(id,label)=>{let v;try{const base=a.volume(id);v=new Hybrid(base,residualFor(base,c))}catch(e){if(e.message.includes("budget"))return;throw e}
     const n=v.encode().length;examined++;trace.push({label,bytes:n,exceptions:v.residual.size});if(n<bestSize){best=v;bestSize=n}return {id,v,n}};
   // Disconnected components discovered from input occupancy, not supplied labels.
   function comps(list){
     const remain=new Set(list.map(p=>p.join(","))),out=[];
     while(remain.size){const k=remain.values().next().value;remain.delete(k);const group=[],queue=[k.split(",").map(Number)];
       for(let i=0;i<queue.length;i++){const p=queue[i];group.push(p);for(let j=0;j<3;j++)for(const d of [-1,1]){const q=p.slice();q[j]+=d;if(remain.delete(q.join(",")))queue.push(q)}}
       out.push(group)}return out.sort((a,b)=>b.length-a.length)
   }
   const bbox=list=>{const lo=[Infinity,Infinity,Infinity],hi=[-Infinity,-Infinity,-Infinity];for(const p of list)for(let i=0;i<3;i++){lo[i]=Math.min(lo[i],p[i]);hi[i]=Math.max(hi[i],p[i]+1)}return lo.flatMap((x,i)=>[x,hi[i]])};
   const candidates=primitives(a,b,p),ranked=candidates.map(id=>score(id,"outer "+a.nodes[id].tag)).filter(Boolean).sort((a,b)=>a.n-b.n);
   if(p.length<=(opts.componentLimit||200000)){
     const groups=comps(p).filter(g=>g.length>=8);
     if(groups.length===1&&groups[0].length<p.length){const g=groups[0];for(const id of primitives(a,bbox(g),g))score(id,"dominant connected component");}
     if(groups.length>1&&groups.length<=32){
       const models=[];for(const g of groups){const bb=bbox(g);let win=null;const C=cloud(g);
         for(const id of primitives(a,bb,g)){let n;try{const m=a.volume(id),v=new Hybrid(m,residualFor(m,C));n=v.encode().length}catch(e){if(e.message.includes("budget"))continue;throw e}if(!win||n<win.n)win={id,n}}
         if(win)models.push(win.id)}
       if(models.length)score(models.reduce((x,y)=>a.op("union",x,y)),"disconnected components")
     }
   }
   // Discover holes/bore geometry by segmenting the negative space of
   // promising enclosing primitives. Fit the missing point cloud too.
   if(dense<=(opts.denseLimit||2000000)){
     for(const item of ranked.slice(0,3)){
       const f=fastModel(a.volume(item.id)),missing=[];
       for(let x=b[0];x<b[1];x++)for(let y=b[2];y<b[3];y++)for(let z=b[4];z<b[5];z++)if(f.at(x,y,z)&&!c.points.has([x,y,z].join(",")))missing.push([x,y,z]);
       if(!missing.length||missing.length>p.length*3)continue;
       const groups=comps(missing).filter(g=>g.length>=8).slice(0,8);let root=item.id;
       for(const g of groups){const bb=bbox(g),C=cloud(g);let win=null;
         for(const id of primitives(a,bb,g)){let n;try{const m=a.volume(id),v=new Hybrid(m,residualFor(m,C));n=v.encode().length}catch(e){if(e.message.includes("budget"))continue;throw e}if(!win||n<win.n)win={id,n}}
         if(!win)continue;root=a.op("difference",root,win.id);score(root,"negative-space component");
       }
     }
   }
   return {volume:best,stats:{examined,trace,sourcePoints:p.length,baseNodes:best.base?JSON.parse(best.base.encode()).nodes.length:0,residualFibers:best.residual.size,residualVoxels:String([...best.residual.values()].reduce((s,v)=>s+len(v),0n)),bytes:bestSize}}
 }
 return {Hybrid,compile,cloud,combine,fastModel}
})(rgp,gpl);
export const {Hybrid,compile,cloud,combine,fastModel}=API;
