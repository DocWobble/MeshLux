const API=(function factory(){
 const dirs=[[1,0,0],[-1,0,0],[0,1,0],[0,-1,0],[-1,-1,1],[1,1,-1]];
 const axes=[1,2,4],assert=(c,m)=>{if(!c)throw Error(m)};
 class FieldArena{
  constructor(depth){assert(Number.isInteger(depth)&&depth>=0&&depth<=20,"depth");this.depth=depth;this.N=2**depth;this.nodes=[];this.index=new Map();this.stats={maps:0,shifts:0,leaves:0};this.zero=this.leaf(0);this.one=this.leaf(1);this.Z=this.leaf(0n);}
  leaf(v){assert(typeof v==="bigint"||typeof v==="number"&&Number.isFinite(v),"invalid scalar");if(Object.is(v,-0))v=0;const key=typeof v+":"+v;if(this.index.has(key))return this.index.get(key);const id=this.nodes.length;this.nodes.push({v});this.index.set(key,id);return id}
  isLeaf(id){return !this.nodes[id].c}
  branch(c){if(c.every(x=>x===c[0])&&this.isLeaf(c[0]))return c[0];const k="b:"+c.join(",");if(this.index.has(k))return this.index.get(k);const id=this.nodes.length;this.nodes.push({c:c.slice()});this.index.set(k,id);return id}
  child(id,i){return this.nodes[id].c?.[i]??id}
  fromFunction(fn,d=this.depth,origin=[0,0,0]){if(!d)return this.leaf(fn(...origin));const h=2**(d-1);return this.branch(Array.from({length:8},(_,i)=>this.fromFunction(fn,d-1,origin.map((v,j)=>v+(i&axes[j]?h:0)))))}
  // Periodic replication of a complete field motif, without expanding it.
  repeat(id,levels){for(let i=0;i<levels;i++)id=this.branch(Array(8).fill(id));return id}
  edit(id,p,v,d=this.depth){if(!d)return this.leaf(v);const h=2**(d-1),i=axes.reduce((s,b,j)=>s+(p[j]>=h?b:0),0),cs=Array.from({length:8},(_,i)=>this.child(id,i));cs[i]=this.edit(cs[i],p.map(x=>x%h),v,d-1);return this.branch(cs)}
  get(id,p,d=this.depth){while(!this.isLeaf(id)){assert(d>0,"depth mismatch");const h=2**(--d),i=axes.reduce((s,b,j)=>s+(p[j]>=h?b:0),0);id=this.child(id,i);p=p.map(x=>x%h)}return this.nodes[id].v}
  map(ids,fn,outCount=1){
   const memo=new Map(),rec=(a,d)=>{const k=a.join(",");if(memo.has(k))return memo.get(k);this.stats.maps++;let r;
    if(a.every(i=>this.isLeaf(i))){this.stats.leaves++;const v=fn(...a.map(i=>this.nodes[i].v));r=(outCount===1?[v]:v).map(x=>this.leaf(x))}
    else{assert(d>0,"map depth");const c=Array.from({length:8},(_,i)=>rec(a.map(x=>this.child(x,i)),d-1));r=Array.from({length:outCount},(_,i)=>this.branch(c.map(x=>x[i])))}
    memo.set(k,r);return r};
   return rec(ids,this.depth)
  }
  // Pull shift: F'(p)=F(p+delta), periodic in lattice coordinates.
  shift(id,delta){
   for(let a=0;a<3;a++){let amount=delta[a];assert(Math.abs(amount)<=1,"unit shifts only");if(!amount)continue;const bit=axes[a],memo=new Map();
    const rec=(u,v,d)=>{if(this.isLeaf(u)&&u===v)return u;if(!d)return v;
     const k=u+","+v+","+d;if(memo.has(k))return memo.get(k);this.stats.shifts++;
     const c=Array.from({length:8},(_,i)=>{const across=amount>0?!!(i&bit):!(i&bit);return rec(this.child(u,i),this.child(across?v:u,i^bit),d-1)});
     const r=this.branch(c);memo.set(k,r);return r};
    id=rec(id,id,this.depth)
   }return id
  }
  sum(id,d=this.depth){const m=new Map(),rec=(x,d)=>{const k=x+","+d;if(m.has(k))return m.get(k);const n=this.nodes[x];let s;if(!n.c){const w=8n**BigInt(d);s=typeof n.v==="bigint"?n.v*w:n.v*Number(w)}else{s=n.c.map(c=>rec(c,d-1)).reduce((a,b)=>a+b)}m.set(k,s);return s};return rec(id,d)}
  reachable(roots){const s=new Set(),visit=x=>{if(s.has(x))return;s.add(x);this.nodes[x].c?.forEach(visit)};roots.forEach(visit);return s}
  // Serialization of full current state; not initial conditions or a replay log.
  encode(roots){const ids=new Map(),out=[],uv=v=>{v=BigInt(v);while(v>=128n){out.push(Number(v&127n)|128);v>>=7n}out.push(Number(v))},sv=v=>uv(v<0n?-2n*v-1n:2n*v);
   const ordered=[];const visit=x=>{if(ids.has(x))return;this.nodes[x].c?.forEach(visit);ids.set(x,ordered.length);ordered.push(x)};roots.forEach(visit);
   out.push(69,71,70,49,this.depth);uv(ordered.length);
   const buf=new ArrayBuffer(8),dv=new DataView(buf);
   for(const id of ordered){const n=this.nodes[id];if(n.c){out.push(2);n.c.forEach(c=>uv(ids.get(c)))}else if(typeof n.v==="bigint"){out.push(1);sv(n.v)}else if(Number.isSafeInteger(n.v)){out.push(3);sv(BigInt(n.v))}else{out.push(0);dv.setFloat64(0,n.v,true);for(let i=0;i<8;i++)out.push(dv.getUint8(i))}}
   uv(roots.length);roots.forEach(x=>uv(ids.get(x)));return Uint8Array.from(out)
  }
  static decode(data){let i=0;const b=()=>{assert(i<data.length,"truncated");return data[i++]},uv=()=>{let n=0n,s=0n;for(let j=0;j<10000;j++){const v=b();n|=BigInt(v&127)<<s;if(!(v&128))return n;s+=7n}throw Error("varint")},sv=()=>{const n=uv();return n&1n?-(n+1n)/2n:n/2n};assert([69,71,70,49].every(x=>b()===x),"magic");const a=new FieldArena(b()),n=Number(uv()),ids=[],height=[],dv=new DataView(new ArrayBuffer(8));assert(n<=data.length,"count");for(let j=0;j<n;j++){let t=b(),id,h=0;if(t===2){const cs=Array.from({length:8},()=>Number(uv()));assert(cs.every(c=>c<j),"reference");h=1+Math.max(...cs.map(c=>height[c]));id=a.branch(cs.map(c=>ids[c]))}else if(t===1)id=a.leaf(sv());else if(t===3){const v=Number(sv());assert(Number.isSafeInteger(v),"integer");id=a.leaf(v)}else if(t===0){for(let k=0;k<8;k++)dv.setUint8(k,b());id=a.leaf(dv.getFloat64(0,true))}else throw Error("tag");ids.push(id);height.push(h)}
   const k=Number(uv());assert(k<=data.length,"roots");const roots=Array.from({length:k},()=>{const j=Number(uv());assert(j<n&&height[j]<=a.depth,"root");return ids[j]});assert(i===data.length,"trailing");return {arena:a,roots}}
 }
 // Coordinate conversion from physical Cartesian velocity to planar-depth address.
 const lift=c=>[c[0]-c[2],c[1]-c[2],c[2]];
 function waveStep(a,mask,u,prev){
  const ns=dirs.map(d=>[a.shift(u,d),a.shift(mask,d)]);
  const [next]=a.map([mask,u,prev,...ns.flat()],(m,x,y,...v)=>{if(!m)return 0n;let z=12n*x-36n*y;for(let i=0;i<6;i++)if(v[2*i+1])z+=v[2*i]-x;return z});
  return [next,u]
 }
 const C=[];for(let x=-1;x<=1;x++)for(let y=-1;y<=1;y++)for(let z=-1;z<=1;z++){const n=x*x+y*y+z*z;if(n<=2)C.push([x,y,z])}
 const W=C.map(c=>{const n=c.reduce((a,b)=>a+b*b,0);return n===0?1/3:n===1?1/18:1/36}),opp=C.map(c=>C.findIndex(d=>d.every((v,i)=>v===-c[i])));
 // General shift permits displacement of 2 in projected axes for diagonal velocities.
 function stream(a,id,d){for(let i=0;i<3;i++)for(let j=0;j<Math.abs(d[i]);j++){const v=[0,0,0];v[i]=Math.sign(d[i]);id=a.shift(id,v)}return id}
 function equilibrium(rho,u){const uu=u.reduce((s,x)=>s+x*x,0);return C.map((c,i)=>{const cu=c.reduce((s,x,j)=>s+x*u[j],0);return W[i]*rho*(1+3*cu+4.5*cu*cu-1.5*uu)})}
 function collide(f,omega){let rho=0,u=[0,0,0];for(let i=0;i<C.length;i++){rho+=f[i];for(let j=0;j<3;j++)u[j]+=C[i][j]*f[i]}if(rho<=0)throw Error("nonpositive density");u=u.map(x=>x/rho);const e=equilibrium(rho,u);return f.map((x,i)=>x+omega*(e[i]-x))}
 function fluidStep(a,mask,fields,omega=1){
   const post=a.map([mask,...fields],(m,...f)=>m?collide(f,omega):Array(19).fill(0),19);
   return C.map((c,i)=>{const d=lift(c).map(x=>-x),incoming=stream(a,post[i],d),neighbor=stream(a,mask,d);return a.map([mask,neighbor,incoming,post[opp[i]]],(m,n,v,r)=>m?(n?v:r):0)[0]})
 }

 // Import the exact occupied set using the existing HRG planar-depth lift.
 // Generic import is bounded; large repeated volumes are composed by repeat().
 function fromHybrid(a,volume,origin=[0,0,0],depth=a.depth){
  assert(depth<=7&&depth<=a.depth,"Explicit import budget");
  return a.fromFunction((q,r,h)=>{const p=[q+origin[0],r+origin[1],h+origin[2]];return volume.contains(p[0]+p[2],p[1]+p[2],p[2])?1:0},depth)
 }
 class ExecutableState{
  constructor(arena,kind,roots,time=0,omega=1){
   assert(kind==="wave"||kind==="fluid","kind");assert(roots.length===(kind==="wave"?3:20),"roots");assert(Number.isSafeInteger(time)&&time>=0&&time<=0xffffffff,"time");assert(Number.isFinite(omega)&&omega>0&&omega<2,"omega");
   this.arena=arena;this.kind=kind;this.roots=roots.slice();this.time=time;this.omega=omega
  }
  advance(n=1){
   assert(Number.isSafeInteger(n)&&n>=0,"steps");
   const a=this.arena,m=this.roots[0];let r=this.roots.slice(1);
   for(let i=0;i<n;i++)r=this.kind==="wave"?waveStep(a,m,...r):fluidStep(a,m,r,this.omega);
   return new ExecutableState(a,this.kind,[m,...r],this.time+n,this.omega)
  }
  at(p){assert(p.length===3&&p.every(x=>Number.isInteger(x)&&x>=0&&x<this.arena.N),"address");return this.roots.map(r=>this.arena.get(r,p))}
  edit(p,occupied,values=null){
   const a=this.arena;this.at(p);const v=occupied?(values??(this.kind==="wave"?[0n,0n]:equilibrium(1,[0,0,0]))):Array(this.roots.length-1).fill(this.kind==="wave"?0n:0);
   assert(v.length===this.roots.length-1,"edit values");return new ExecutableState(a,this.kind,[a.edit(this.roots[0],p,occupied?1:0),...this.roots.slice(1).map((r,i)=>a.edit(r,p,v[i]))],this.time,this.omega)
  }
  encode(){const b=this.arena.encode(this.roots),out=new Uint8Array(17+b.length);out.set([69,71,83,49,this.kind==="wave"?0:1]);const dv=new DataView(out.buffer);dv.setUint32(5,this.time,true);dv.setFloat64(9,this.omega,true);out.set(b,17);return out}
  static decode(bytes){assert(bytes.length>=17&&[69,71,83,49].every((v,i)=>bytes[i]===v)&&bytes[4]<=1,"state signature");const v=new DataView(bytes.buffer,bytes.byteOffset,bytes.byteLength),{arena,roots}=FieldArena.decode(bytes.slice(17));return new ExecutableState(arena,bytes[4]?"fluid":"wave",roots,v.getUint32(5,true),v.getFloat64(9,true))}
  stats(){return {sites:(BigInt(this.arena.N)**3n).toString(),occupied:String(this.arena.sum(this.roots[0])),time:this.time,nodes:this.arena.reachable(this.roots).size,bytes:this.encode().length,localEvaluations:this.arena.stats.leaves,tupleVisits:this.arena.stats.maps,shiftVisits:this.arena.stats.shifts}}
 }
 return {FieldArena,ExecutableState,fromHybrid,waveStep,fluidStep,C,W,opp,lift,collide,equilibrium,dirs}
})();
export const {FieldArena,ExecutableState,fromHybrid,waveStep,fluidStep,C,W,opp,lift,collide,equilibrium,dirs}=API;
