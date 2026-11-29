/* Implicit golden generator: no floating phi constant in the geometry or evaluator. */
const API=(function moduleFactory(){
  const abs=a=>a<0n?-a:a, sign=a=>a<0n?-1:a>0n?1:0;
  const gcd=(a,b)=>{a=abs(a);b=abs(b);while(b)[a,b]=[b,a%b];return a};
  const mulPhi=([a,b],[c,d])=>[a*c+b*d,a*d+b*c+b*d];
  const sPhi=([a,b])=>{
    const u=2n*a+b,v=b,A=sign(u),B=sign(v);
    if(!A)return B;if(!B||A===B)return A;
    return A*sign(u*u-5n*v*v);
  };
  // Algebraic field Q(t,s), t²=t+1, s²=t+t^-2=2, t>1,s>0.
  // Coefficients [a,b,c,d,e] mean (a+b*t+(c+d*t)*s)/e.
  class Scalar{
    constructor(a=0n,b=0n,c=0n,d=0n,e=1n){
      let p=[a,b,c,d].map(BigInt);e=BigInt(e);
      if(!e)throw Error("Zero denominator");
      if(e<0n){e=-e;p=p.map(x=>-x)}
      const g=p.reduce(gcd,e);this.p=Object.freeze(p.map(x=>x/g));this.e=e/g;Object.freeze(this)
    }
    static of(v){
      if(v instanceof Scalar)return v;
      if(Array.isArray(v)&&v.length===5)return new Scalar(...v);
      if(typeof v==="number"&&!Number.isSafeInteger(v))throw Error("Supply an exact scalar");
      if(typeof v==="string"&&v.includes("/")){const t=v.split("/");if(t.length!==2)throw Error("Bad fraction");return new Scalar(t[0],0,0,0,t[1])}
      return new Scalar(v)
    }
    add(v){v=S(v);return new Scalar(...this.p.map((x,i)=>x*v.e+v.p[i]*this.e),this.e*v.e)}
    neg(){return new Scalar(...this.p.map(x=>-x),this.e)}
    sub(v){return this.add(S(v).neg())}
    mul(v){
      v=S(v);const [a,b]=[this.p.slice(0,2),this.p.slice(2)], [c,d]=[v.p.slice(0,2),v.p.slice(2)];
      const ac=mulPhi(a,c),bd=mulPhi(b,d),ad=mulPhi(a,d),bc=mulPhi(b,c);
      return new Scalar(...ac.map((x,i)=>x+2n*bd[i]),...ad.map((x,i)=>x+bc[i]),this.e*v.e)
    }
    divInt(n){return new Scalar(...this.p,this.e*BigInt(n))}
    square(){return this.mul(this)}
    sgn(){
      const a=this.p.slice(0,2),b=this.p.slice(2),sa=sPhi(a),sb=sPhi(b);
      if(!sa)return sb;if(!sb||sa===sb)return sa;
      const aa=mulPhi(a,a),bb=mulPhi(b,b);
      return sa*sPhi(aa.map((x,i)=>x-2n*bb[i]))
    }
    cmp(v){return this.sub(v).sgn()}
    floor(){
      if(this.p.slice(1).every(x=>x===0n)){let a=this.p[0]/this.e;if(this.p[0]<0n&&this.p[0]%this.e)a--;return a}
      let l=0n,r=1n;
      if(this.sgn()<0){l=-1n;r=0n;while(this.cmp(l)<0)l*=2n}else while(this.cmp(r)>=0)r*=2n;
      while(r-l>1n){const m=(l+r)>>1n;if(this.cmp(m)>=0)l=m;else r=m}
      return l
    }
    ceil(){return -this.neg().floor()}
    toJSON(){return [...this.p,this.e].map(String)}
  }
  const S=Scalar.of,Z=S(0),O=S(1),t=new Scalar(0,1),s=new Scalar(0,0,1),lambda=s.sub(1).divInt(2);
  const power=(a,inv,n)=>{
    if(!Number.isSafeInteger(n)||Math.abs(n)>100000)throw Error("Exponent out of supported range");
    let p=n<0?inv:a,r=O;for(let k=Math.abs(n);k;k=Math.floor(k/2)){if(k%2)r=r.mul(p);if(k>1)p=p.square()}return r
  };
  const phi=n=>power(t,t.sub(1),n),lam=n=>power(lambda,s.add(1).mul(2),n);
  // Sum of rational coefficients times arbitrary signed powers of t.
  const poly=terms=>terms.reduce((r,[coefficient,n])=>r.add(S(coefficient).mul(phi(n))),Z);
  const min=(a,b)=>a.cmp(b)<=0?a:b,max=(a,b)=>a.cmp(b)>=0?a:b;
  const num=n=>{const v=Number(n);if(!Number.isSafeInteger(v))throw Error("Sample address out of range");return v};
  const dot=(a,b)=>a.reduce((r,x,i)=>r.add(x.mul(b[i])),Z);
  function combine(a,b,op){
    const es=[];for(const [k,ls] of [[0,a],[1,b]])for(const [l,r] of ls)es.push([l,k,1],[r,k,-1]);
    es.sort((a,b)=>a[0]-b[0]);
    const f=(x,y)=>op==="union"?!!(x||y):op==="intersection"?!!(x&&y):op==="difference"?!!(x&&!y):!!x!==!!y;
    let v=[0,0],start=0,out=[];
    for(let i=0;i<es.length;){const p=es[i][0],old=f(...v);while(i<es.length&&es[i][0]===p){v[es[i][1]]+=es[i][2];i++}const cur=f(...v);if(!old&&cur)start=p;if(old&&!cur)out.push([start,p])}
    return out
  }
  // Clip integer samples to a convex polynomial inequality.
  function linear([l,r],a,b,strict=false){
    if(l>=r)return [l,l];const k=a.sgn(),ok=x=>strict?a.mul(x).add(b).sgn()<0:a.mul(x).add(b).sgn()<=0;
    if(!k)return ok(l)?[l,r]:[l,l];
    if(k>0){if(!ok(l))return [l,l];if(ok(r-1))return [l,r];let u=l,v=r;while(v-u>1){const m=u+Math.floor((v-u)/2);if(ok(m))u=m;else v=m}return [l,v]}
    if(ok(l))return [l,r];if(!ok(r-1))return [l,l];let u=l,v=r-1;while(v-u>1){const m=u+Math.floor((v-u)/2);if(ok(m))v=m;else u=m}return [v,r]
  }
  function quadratic([l,r],a,b,c){
    if(l>=r)return [l,l];if(!a.sgn())return linear([l,r],b,c);
    if(a.sgn()<0)throw Error("Expected convex primitive");
    const inc=x=>a.mul(2n*BigInt(x)+1n).add(b).sgn()>=0;
    const ok=x=>a.mul(BigInt(x)**2n).add(b.mul(x)).add(c).sgn()<=0;
    let u=l,v=r-1;while(u<v){const m=u+Math.floor((v-u)/2);if(inc(m))v=m;else u=m+1}
    const m=u;if(!ok(m))return [l,l];
    u=l;v=m;while(u<v){const k=u+Math.floor((v-u)/2);if(ok(k))v=k;else u=k+1}const first=u;
    u=m;v=r;while(v-u>1){const k=u+Math.floor((v-u)/2);if(ok(k))u=k;else v=k}return [first,v]
  }
  const half=s.divInt(2),cos=[O,half,Z,half.neg(),O.neg(),half.neg(),Z,half],sin=[Z,half,O,half,Z,half.neg(),O.neg(),half.neg()];
  const ops=["union","intersection","difference","xor"];
  class Arena{
    constructor(){this.nodes=[];this.keys=new Map()}
    add(tag,args,bounds){const key=JSON.stringify([tag,args]);if(this.keys.has(key))return this.keys.get(key);const id=this.nodes.length;this.nodes.push({tag,args,bounds});this.keys.set(key,id);return id}
    box(bounds){
      const b=bounds.map(S);if(b.length!==6||[0,2,4].some(i=>b[i].cmp(b[i+1])>=0))throw Error("Invalid box");return this.add("box",b,b)
    }
    ball(center,r){center=center.map(S);r=S(r);if(center.length!==3||r.sgn()<=0)throw Error("Invalid ball");return this.add("ball",[center,r],center.flatMap(x=>[x.sub(r),x.add(r)]))}
    cylinder(center,r,z0,z1){center=center.map(S);r=S(r);z0=S(z0);z1=S(z1);if(center.length!==2||r.sgn()<=0||z0.cmp(z1)>=0)throw Error("Invalid cylinder");return this.add("cylinder",[center,r,z0,z1],[...center.flatMap(x=>[x.sub(r),x.add(r)]),z0,z1])}
    op(op,a,b){
      if(!ops.includes(op)||!this.nodes[a]||!this.nodes[b])throw Error("Invalid Boolean");
      if(a===b&&(op==="union"||op==="intersection"))return a;
      const x=this.nodes[a].bounds,y=this.nodes[b].bounds;
      return this.add(op,[a,b],op==="difference"?x:x.map((v,i)=>op==="intersection"?(i%2?min(v,y[i]):max(v,y[i])):(i%2?max(v,y[i]):min(v,y[i]))))
    }
    // Exponents, rotation and translation only. No stored numeric scale.
    transform(id,n=0,m=0,turn=0,shift=[0,0,0],planar=false){
      if(!this.nodes[id]||!Number.isInteger(turn))throw Error("Invalid transform");
      const k=((turn%8)+8)%8,c=cos[k],d=sin[k],scale=phi(n).mul(lam(m)),p=this.nodes[id].bounds;
      const v=shift.map(S);if(v.length!==3)throw Error("Invalid shift");
      const xy=[];for(const x of p.slice(0,2))for(const y of p.slice(2,4))xy.push([c.mul(x).sub(d.mul(y)).mul(scale).add(v[0]),d.mul(x).add(c.mul(y)).mul(scale).add(v[1])]);
      const zscale=planar?O:scale;
      return this.add("transform",[id,n,m,k,v,!!planar],[xy.map(p=>p[0]).reduce(min),xy.map(p=>p[0]).reduce(max),xy.map(p=>p[1]).reduce(min),xy.map(p=>p[1]).reduce(max),p[4].mul(zscale).add(v[2]),p[5].mul(zscale).add(v[2])])
    }
    fourCircles(depth){
      if(!Number.isSafeInteger(depth)||depth<0||depth>100)throw Error("Bad depth");
      const box=this.box([-2,2,-2,2,0,1]);
      const disks=[[-1,-1],[-1,1],[1,-1],[1,1]].map(p=>this.cylinder(p,1,0,1)).reduce((a,b)=>this.op("union",a,b));
      let solid=disks;
      for(let i=0;i<depth;i++)solid=this.op("union",disks,this.transform(solid,0,1,1,[0,0,0],true));
      return {solid,voids:this.op("difference",box,solid),box}
    }
    ray(id,p,v,rr,memo=new Map()){
      if(rr[0]>=rr[1])return [];
      const key=JSON.stringify([id,p,v,rr]);if(memo.has(key))return memo.get(key);
      const n=this.nodes[id];if(!n)throw Error("Invalid node");let result;
      // Conservative exact bounding clip makes deep recursive queries local.
      for(let i=0;i<3&&rr[0]<rr[1];i++){
        rr=linear(rr,v[i].neg(),n.bounds[2*i].sub(p[i]));
        rr=linear(rr,v[i],p[i].sub(n.bounds[2*i+1]))
      }
      if(rr[0]>=rr[1])result=[];
      else if(n.tag==="box"){
        for(let i=0;i<3&&rr[0]<rr[1];i++)rr=linear(rr,v[i],p[i].sub(n.args[2*i+1]),true);
        result=rr[0]<rr[1]?[rr]:[]
      }else if(n.tag==="ball"||n.tag==="cylinder"){
        const [center,r,z0,z1]=n.args,k=center.length;
        if(k===2)rr=linear(rr,v[2],p[2].sub(z1),true);
        const u=p.slice(0,k).map((x,i)=>x.sub(center[i])),w=v.slice(0,k);
        rr=quadratic(rr,dot(w,w),dot(u,w).mul(2),dot(u,u).sub(r.square()));
        result=rr[0]<rr[1]?[rr]:[]
      }else if(n.tag==="transform"){
        const [child,a,b,k,shift,planar]=n.args,inv=phi(-a).mul(lam(-b)),c=cos[k],d=sin[k];
        const rot=([x,y,z])=>[c.mul(x).add(d.mul(y)).mul(inv),c.mul(y).sub(d.mul(x)).mul(inv),planar?z:z.mul(inv)];
        result=this.ray(child,rot(p.map((x,i)=>x.sub(shift[i]))),rot(v),rr,memo)
      }else result=combine(this.ray(n.args[0],p,v,rr,memo),this.ray(n.args[1],p,v,rr,memo),n.tag);
      memo.set(key,result);return result
    }
    volume(id){return new Volume(this,id)}
    encode(id){
      const remap=new Map(),out=[];
      const visit=i=>{if(remap.has(i))return remap.get(i);const {tag,args}=this.nodes[i];const a=args.slice();
        if(ops.includes(tag)){a[0]=visit(a[0]);a[1]=visit(a[1])}else if(tag==="transform")a[0]=visit(a[0]);
        const j=out.length;out.push([tag,a]);remap.set(i,j);return j};
      const root=visit(id);return JSON.stringify({version:1,root,nodes:out})
    }
    static decode(str){
      const j=JSON.parse(str);if(j.version!==1||!Array.isArray(j.nodes)||j.nodes.length>100000)throw Error("Invalid relational stream");
      const a=new Arena(),ids=[],ref=i=>{if(!Number.isInteger(i)||i<0||i>=ids.length)throw Error("Invalid reference");return ids[i]};
      for(const [tag,args] of j.nodes){let id;
        if(tag==="box")id=a.box(args);
        else if(tag==="ball")id=a.ball(...args);
        else if(tag==="cylinder")id=a.cylinder(...args);
        else if(tag==="transform")id=a.transform(ref(args[0]),...args.slice(1));
        else if(ops.includes(tag))id=a.op(tag,ref(args[0]),ref(args[1]));
        else throw Error("Unknown node");ids.push(id)}
      return a.volume(ref(j.root))
    }
  }
  class Volume{
    constructor(a,id){if(!a.nodes[id])throw Error("Invalid root");this.a=a;this.id=id}
    gridBounds(res=1){
      if(!Number.isSafeInteger(res)||res<=0)throw Error("Bad sample resolution");
      return this.a.nodes[this.id].bounds.map((v,i)=>num(i%2?v.mul(res).floor()+1n:v.mul(res).ceil()))
    }
    fiber(q,r,res=1){
      if(![q,r,res].every(Number.isSafeInteger)||res<1)throw Error("Bad address");
      const b=this.gridBounds(res),l=Math.max(b[4],b[0]-q,b[2]-r),u=Math.min(b[5],b[1]-q,b[3]-r);
      if(l>=u)return [];
      return this.a.ray(this.id,[S(q).divInt(res),S(r).divInt(res),Z],Array(3).fill(O.divInt(res)),[l,u])
    }
    contains(x,y,z,res=1){return this.fiber(x-z,y-z,res).some(([a,b])=>z>=a&&z<b)}
    encode(){return this.a.encode(this.id)}
    domain(res=1){const [a,b,c,d,e,f]=this.gridBounds(res);return [a-f+1,c-f+1,Math.max(1,b-a+f-e-1),Math.max(1,d-c+f-e-1)]}
    *fibers(res=1,limit=1000000){
      const [a,b,w,h]=this.domain(res);if(w*h>limit)throw Error("Projected sample budget");
      for(let q=a;q<a+w;q++)for(let r=b;r<b+h;r++){const v=this.fiber(q,r,res);if(v.length)yield [q,r,v]}
    }
    *voxels(res=1,limit=1000000){
      let n=0;for(const [q,r,bands] of this.fibers(res,limit))for(const [l,u] of bands)for(let h=l;h<u;h++){if(++n>limit)throw Error("Voxel budget");yield [q+h,r+h,h]}
    }
    toGPL(arena,res=1,limit=1000000){return arena.fromFibers(this.domain(res),this.fibers(res,limit))}
    // Orthogonal arrangement, not voxel sampling: exact counts for box CSG.
    boxStats(res=1,limit=2000000){
      const axes=[new Set(),new Set(),new Set()],seen=new Set(),bounds=new Map(),nodes=this.a.nodes;
      if(!Number.isSafeInteger(res)||res<1)throw Error("Bad sample resolution");
      function collect(id){if(seen.has(id))return true;seen.add(id);const n=nodes[id];
        if(n.tag==="box"){const b=n.args.map(v=>num(v.mul(res).ceil()));bounds.set(id,b);for(let i=0;i<3;i++){axes[i].add(b[2*i]);axes[i].add(b[2*i+1])}return true}
        return ops.includes(n.tag)&&n.args.every(collect)}
      if(!collect(this.id))return null;
      const c=axes.map(s=>[...s].sort((a,b)=>a-b)),d=c.map(a=>a.length-1),[X,Y,Z]=d,N=X*Y*Z;
      if(N>limit)throw Error("Arrangement budget");const occ=new Uint8Array(N),ix=(i,j,k)=>(i*Y+j)*Z+k;
      const evalNode=(id,p,m)=>{if(m.has(id))return m.get(id);const n=nodes[id];let v;
        if(n.tag==="box"){const b=bounds.get(id);v=p.every((x,i)=>x>=b[2*i]&&x<b[2*i+1])}
        else{const a=evalNode(n.args[0],p,m),b=evalNode(n.args[1],p,m);v=n.tag==="union"?a||b:n.tag==="intersection"?a&&b:n.tag==="difference"?a&&!b:a!==b}m.set(id,v);return v};
      let voxels=0n,faces=0n;
      for(let i=0;i<X;i++)for(let j=0;j<Y;j++)for(let k=0;k<Z;k++){if(evalNode(this.id,[c[0][i],c[1][j],c[2][k]],new Map()))occ[ix(i,j,k)]=1}
      for(let i=0;i<X;i++)for(let j=0;j<Y;j++)for(let k=0;k<Z;k++)if(occ[ix(i,j,k)]){
        const p=[i,j,k],w=p.map((v,a)=>BigInt(c[a][v+1])-BigInt(c[a][v]));voxels+=w[0]*w[1]*w[2];
        for(let a=0;a<3;a++)for(const sign of [-1,1]){const q=p.slice();q[a]+=sign;if(q[a]<0||q[a]>=d[a]||!occ[ix(...q)])faces+=w[(a+1)%3]*w[(a+2)%3]}
      }
      return {voxels,faces,arrangementCells:N}
    }
  }

  // Compact instruction stream. Small rational integers occupy one byte.
  // General scalars carry only nonzero polynomial coefficients and denominator.
  // The implicit generators are interpreter rules, never numeric payloads.
  const tags=["box","ball","cylinder","union","intersection","difference","xor","transform"];
  function pack(volume){
    const j=JSON.parse(volume.encode()),out=[82,71,80,49];
    const uv=x=>{x=BigInt(x);if(x<0n)throw Error("Negative unsigned integer");while(x>=128n){out.push(Number(x%128n)|128);x>>=7n}out.push(Number(x))};
    const sv=x=>{x=BigInt(x);uv(x<0n?-2n*x-1n:2n*x)};
    const scalar=x=>{x=S(x);const [a,b,c,d]=x.p,e=x.e;
      if(e===1n&&!b&&!c&&!d&&a>=-64n&&a<=63n){out.push(Number(a<0n?-2n*a-1n:2n*a));return}
      const mask=x.p.reduce((v,k,i)=>k?v|(1<<i):v,0);
      out.push(128|mask|(e!==1n?16:0));
      for(let i=0;i<4;i++)if(mask&(1<<i))sv(x.p[i]);if(e!==1n)uv(e)
    };
    uv(j.nodes.length);
    for(const [tag,a] of j.nodes){out.push(tags.indexOf(tag));
      if(tag==="box")a.forEach(scalar);
      else if(tag==="ball"){a[0].forEach(scalar);scalar(a[1])}
      else if(tag==="cylinder"){a[0].forEach(scalar);a.slice(1).forEach(scalar)}
      else if(tag==="transform"){uv(a[0]);sv(a[1]);sv(a[2]);out.push(a[3]|(a[5]?8:0));a[4].forEach(scalar)}
      else{uv(a[0]);uv(a[1])}
    }
    uv(j.root);return Uint8Array.from(out)
  }
  function unpack(data){
    let i=0;const byte=()=>{if(i>=data.length)throw Error("Truncated relational stream");return data[i++]};
    if([82,71,80,49].some(x=>byte()!==x))throw Error("Bad relational signature");
    const uv=()=>{let r=0n,s=0n;for(let k=0;k<65536;k++){const b=byte();r|=BigInt(b&127)<<s;if(!(b&128))return r;s+=7n}throw Error("Oversized varint")};
    const sv=()=>{const n=uv();return n%2n?-(n+1n)/2n:n/2n};
    const scalar=()=>{const b=byte();if(b<128)return S(b%2?-(b+1)/2:b/2);if(b>=160)throw Error("Invalid scalar header");
      const p=[0n,0n,0n,0n];for(let k=0;k<4;k++)if(b&(1<<k))p[k]=sv();return new Scalar(...p,b&16?uv():1n)};
    const n=num(uv()),a=new Arena(),ids=[];if(n>100000||n<1)throw Error("Invalid node count");
    const ref=()=>{const j=num(uv());if(j>=ids.length)throw Error("Invalid reference");return ids[j]};
    const arr=n=>Array.from({length:n},scalar);
    for(let k=0;k<n;k++){const t=byte();let id;
      if(t===0)id=a.box(arr(6));
      else if(t===1)id=a.ball(arr(3),scalar());
      else if(t===2)id=a.cylinder(arr(2),scalar(),scalar(),scalar());
      else if(t===7){const child=ref(),p=num(sv()),q=num(sv()),flags=byte();if(flags>=16)throw Error("Invalid transform");id=a.transform(child,p,q,flags&7,arr(3),!!(flags&8))}
      else if(t>=3&&t<=6)id=a.op(tags[t],ref(),ref());else throw Error("Invalid instruction");
      ids.push(id)
    }
    const root=ref();if(i!==data.length)throw Error("Trailing relational data");return a.volume(root)
  }
  return {Scalar,phi,poly,Arena,Volume,pack,unpack}
})();
export const {Scalar,phi,poly,Arena,Volume,pack,unpack}=API;
