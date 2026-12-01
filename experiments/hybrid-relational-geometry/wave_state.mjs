import * as rgp from '../implicit-phi-geometry/implicit_phi_geometry.mjs';
import * as hrg from './hybrid_geometry.mjs';
const API=(function waveModule(rgp,hrg){
 const {Hybrid}=hrg;
 const Z=0n,O=1n,S=6n;
 const key=p=>p.join(",");
 const inside=(p,b)=>p.every((x,i)=>x>=b[2*i]&&x<b[2*i+1]);
 const dirs=[[1,0,0],[-1,0,0],[0,1,0],[0,-1,0],[0,0,1],[0,0,-1]];
 const check=(v,m)=>{if(!v)throw Error(m)};
 const point=p=>{check(Array.isArray(p)&&p.length===3&&p.every(x=>Number.isSafeInteger(x)&&Math.abs(x)<=10000000),"Bad point");return p.slice()};
 const bounds=b=>{check(Array.isArray(b)&&b.length===6&&b.every(x=>Number.isSafeInteger(x)&&Math.abs(x)<=10000000)&&[0,2,4].every(i=>b[i]<b[i+1]),"Bad bounds");return b.slice()};
 const intersect=(a,b)=>{const c=a.map((x,i)=>i%2?Math.min(x,b[i]):Math.max(x,b[i]));return [0,2,4].every(i=>c[i]<c[i+1])?c:null};
 const add=(a,b)=>a.map((x,i)=>x+b[i]);
 const neg=a=>a.map(x=>-x);
 class Kernel{
  constructor(b,T){
   this.b=b;this.T=T;this.d=[b[1]-b[0],b[3]-b[2],b[5]-b[4]];
   this.C=[];this.P=[];for(let n=0;n<=2*T;n++){
    const c=[O];for(let j=1;j<=n;j++)c.push(c[j-1]*BigInt(n-j+1)/BigInt(j));this.C.push(c);
    let s=Z;this.P.push([Z,...c.map(x=>s+=x)]);
   }
   this.F=Array.from({length:T+1},(_,t)=>{let p=O;return Array.from({length:Math.floor(t/2)+1},(_,k)=>{const c=this.C[t-k][k]*p;p*=-36n;return c})});
   this.isolated=Array.from({length:T+1},(_,t)=>BigInt(t+1)*S**BigInt(t));
   this.zero=Array(T+1).fill(Z);this.one=new Map();this.two=new Map();this.three=new Map();
  }
  // Matrix M_x=4I-L_path. Neumann extension about half-grid boundaries.
  // The infinite-line kernel of M_x^m is binomial(2m,m+displacement).
  axis(n,p,a,b){
   // reflection canonicalization; no floating coefficients.
   if(p>n-1-p){p=n-1-p;[a,b]=[n-b,n-a]}
   const k=[n,p,a,b].join(",");if(this.one.has(k))return this.one.get(k);
   const r=[];
   for(let m=0;m<=this.T;m++){
    let sum=Z;
    for(const [l,h] of [[a,b],[-b,-a]]){
     const period=2*n,j0=Math.ceil((p-m-h+1)/period),j1=Math.floor((p+m-l)/period);
     for(let j=j0;j<=j1;j++){const L=Math.max(l+j*period,p-m),H=Math.min(h+j*period,p+m+1);
      if(L<H)sum+=this.P[2*m][m+p-L+1]-this.P[2*m][m+p-H+1];}
    }
    r.push(sum);
   }
   const v={k,r};this.one.set(k,v);return v
  }
  convolution(a,b){const c=[];for(let m=0;m<=this.T;m++){let s=Z;for(let i=0;i<=m;i++)if(a[i]&&b[m-i])s+=this.C[m][i]*a[i]*b[m-i];c.push(s)}return c}
  block(p,region){
   // Source is a uniform rectangular excitation in the original generated body.
   if(!inside(p,this.b))return inside(p,region)?this.isolated:this.zero;
   const a=intersect(region,this.b);if(!a)return this.zero;
   const xs=this.d.map((n,i)=>this.axis(n,p[i]-this.b[2*i],a[2*i]-this.b[2*i],a[2*i+1]-this.b[2*i])).sort((x,y)=>x.k<y.k?-1:x.k>y.k?1:0);
   const k=xs.map(x=>x.k).join(";");if(this.three.has(k))return this.three.get(k);
   const k2=xs.slice(0,2).map(x=>x.k).join(";");let m=this.two.get(k2);if(!m){m=this.convolution(xs[0].r,xs[1].r);this.two.set(k2,m)}
   const moment=this.convolution(m,xs[2].r),r=this.F.map((a,t)=>a.reduce((s,c,j)=>s+c*moment[t-2*j],Z));
   this.three.set(k,r);return r
  }
  pair(p,q){if(inside(p,this.b)!==inside(q,this.b))return this.zero;if(!inside(p,this.b))return key(p)===key(q)?this.isolated:this.zero;return this.block(p,q.flatMap(x=>[x,x+1]))}
 }
 const intervalContains=(p,b)=>inside(p,b);
 function inspect(volume,maxDefects){
   const base=volume.base;check(base,"Wave interpreter requires generated orthogonal body");
   const n=base.a.nodes[base.id];check(n.tag==="box","Wave interpreter requires one base box");
   const b=n.args.map(x=>Number(x.ceil()));bounds(b);
   // HRG stores symmetric difference at planar addresses. Expand only exceptions.
   const changed=new Map();
   for(const [k,vs] of volume.residual){const [q,r]=k.split(",").map(Number);for(const [l,h] of vs){
    check(h-l<=maxDefects-changed.size,"Physical exception budget");
    for(let z=l;z<h;z++){const p=point([q+z,r+z,z]);changed.set(key(p),p)}
   }}
   const occupied=p=>inside(p,b)!==changed.has(key(p));
   const edges=new Map();
   for(const p of changed.values())for(const dir of dirs){
    const q=add(p,dir),ka=key(p),kb=key(q),id=ka<kb?ka+"|"+kb:kb+"|"+ka;
    const before=inside(p,b)&&inside(q,b),after=occupied(p)&&occupied(q);
    if(before!==after)edges.set(id,{a:ka<kb?p:q,b:ka<kb?q:p,sign:before?O:-O})
   }
   return {b,changed,occupied,edges:[...edges.values()]}
 }
 const sumVectors=(x,y,sign=O)=>x.map((v,i)=>v+sign*y[i]);
 const fromPoint=p=>p.flatMap(x=>[x,x+1]);
 class WaveState{
   constructor(volume,sources,T=32,options={}){
    check(volume instanceof Hybrid,"Supply HRG geometry");check(Number.isInteger(T)&&T>=0&&T<=192,"Horizon must be 0..192");
    this.geometry=volume;this.T=T;this.sources=sources.map(s=>({region:bounds(s.region),amplitude:BigInt(s.amplitude??1)}));
    check(this.sources.length<=64,"Source budget");const I=inspect(volume,options.maxDefects??64);
    this.body=I.b;this.occupied=I.occupied;this.edges=I.edges;this.changed=I.changed;
    check(this.edges.length<=96,"Interaction budget");
    this.kernel=new Kernel(this.body,T);
    // Base excitations clipped to original body, then exact occupancy corrections.
    this.initial=this.sources.flatMap(s=>{const r=intersect(s.region,this.body);return r?[{region:r,amplitude:s.amplitude}]:[]});
    this.pointInitial=[];
    for(const p of this.changed.values()){
     let v=Z;for(const s of this.sources)if(inside(p,s.region))v+=s.amplitude;
     if(v)this.pointInitial.push({p,amplitude:inside(p,this.body)?-v:v});
    }
    this.history=this.solve();
   }
   static impulse(volume,p,T=32,amplitude=O){return new WaveState(volume,[{region:fromPoint(point(p)),amplitude}],T)}
   base(p){
    const k=this.kernel,r=Array(this.T+1).fill(Z);
    if(inside(p,this.body))for(const s of this.initial){const v=k.block(p,s.region);for(let i=0;i<r.length;i++)r[i]+=s.amplitude*v[i]}
    for(const {p:q,amplitude} of this.pointInitial){const v=k.pair(p,q);for(let i=0;i<r.length;i++)r[i]+=amplitude*v[i]}
    return r
   }
   solve(){
    const es=this.edges,k=this.kernel,T=this.T;
    if(!es.length)return [];
    // w_e(t) = b_e^T v(t). Volterra system over changed interactions only.
    const src=es.map(e=>sumVectors(this.base(e.a),this.base(e.b),-O));
    const M=es.map(e=>es.map(f=>{
     const v=sumVectors(sumVectors(k.pair(e.a,f.a),k.pair(e.a,f.b),-O),sumVectors(k.pair(e.b,f.a),k.pair(e.b,f.b),-O),-O);
     return v.map(x=>x*f.sign)
    }));
    const w=es.map(()=>Array(T+1).fill(Z));
    for(let t=0;t<=T;t++)for(let i=0;i<es.length;i++){
     let v=src[i][t];for(let j=0;j<es.length;j++)for(let s=0;s<t;s++)if(w[j][s]&&M[i][j][t-1-s])v+=M[i][j][t-1-s]*w[j][s];
     w[i][t]=v
    }return w
   }
   trace(p){
    p=point(p);if(!this.occupied(p))return Array(this.T+1).fill(Z);
    const out=this.base(p),k=this.kernel;
    for(let j=0;j<this.edges.length;j++){
     const e=this.edges[j],a=k.pair(p,e.a),b=k.pair(p,e.b),w=this.history[j];
     for(let t=1;t<=this.T;t++)for(let s=0;s<t;s++)if(w[s]&&a[t-1-s]!==b[t-1-s])out[t]+=e.sign*(a[t-1-s]-b[t-1-s])*w[s];
    }return out
   }
   at(p,t){check(Number.isInteger(t)&&t>=0&&t<=this.T,"Bad time");return {numerator:this.trace(p)[t],denominator:S**BigInt(t)}}
   sample(q,r,h,t){return this.at([q+h,r+h,h],t)}
   // Encode the *state expression*, not a field snapshot or time history.
   encode(){
    const g=this.geometry.encode(),out=[87,71,83,49],uv=x=>{x=BigInt(x);check(x>=Z,"unsigned");while(x>=128n){out.push(Number(x&127n)|128);x>>=7n}out.push(Number(x))},sv=x=>{x=BigInt(x);uv(x<Z?-2n*x-1n:2n*x)};
    uv(g.length);for(const b of g)out.push(b);uv(this.T);uv(this.sources.length);
    for(const s of this.sources){for(const x of s.region)sv(x);sv(s.amplitude)}
    return Uint8Array.from(out)
   }
   static decode(data){
    let i=0;const byte=()=>{check(i<data.length,"Truncated wave state");return data[i++]};
    check([87,71,83,49].every(x=>byte()===x),"Bad wave signature");
    const uv=()=>{let x=Z,s=Z;for(let k=0;k<8192;k++){const b=byte();x|=BigInt(b&127)<<s;if(!(b&128))return x;s+=7n}throw Error("Oversized integer")},sv=()=>{const x=uv();return x%2n?-(x+O)/2n:x/2n},num=x=>{const y=Number(x);check(Number.isSafeInteger(y),"Unsafe integer");return y};
    const n=num(uv());check(n<=data.length-i,"Truncated geometry");const geometry=Hybrid.decode(data.slice(i,i+n));i+=n;
    const T=num(uv()),N=num(uv());check(N<=64,"Source budget");const s=[];
    for(let j=0;j<N;j++)s.push({region:Array.from({length:6},()=>num(sv())),amplitude:sv()});check(i===data.length,"Trailing wave state");
    return new WaveState(geometry,s,T)
   }
   stats(){return {geometryBytes:this.geometry.encode().length,stateBytes:this.encode().length,changedSites:this.changed.size,changedInteractions:this.edges.length,distinctAxisKernels:this.kernel.one.size,distinctSpatialKernels:this.kernel.three.size,horizon:this.T}}
 }
 return {WaveState,Kernel}
})(rgp,hrg);
export const {WaveState,Kernel}=API;
