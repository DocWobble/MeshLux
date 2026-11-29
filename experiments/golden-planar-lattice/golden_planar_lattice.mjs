/* Golden Planar Lattice — exact integer occupancy, shared affine Fibonacci motifs. */
const API = (function geometryModule() {
  // Integer Fibonacci splits: all exact Fibonacci-sized tiles split into the
  // preceding two Fibonacci lengths. No floating-point golden ratio is used.
  function split(n) {
    if (n <= 1) return n;
    let a=1,b=2;
    while (b<n) [a,b]=[b,a+b];
    return b===n?a:b>n?a:b;
  }
  function rects(w,h) {
    const a=split(w),b=split(h),out=[];
    for(const [x,m] of (w===1?[[0,1]]:[[0,a],[a,w-a]]))
      for(const [y,n] of (h===1?[[0,1]]:[[0,b],[b,h-b]]))
        out.push([x,y,m,n]);
    return out;
  }
  const zref=Object.freeze({id:0,off:0});
  const value=(p,x,y)=>p[0]*x+p[1]*y+p[2];
  const corners=(w,h)=>[[0,0],[w-1,0],[0,h-1],[w-1,h-1]];
  const shiftPlane=(p,x,y,d=0)=>[p[0],p[1],value(p,x,y)+d];
  const canonicalPlane=(p,w,h)=>[w===1?0:p[0],h===1?0:p[1],p[2]];
  const same=(a,b)=>a.id===b.id&&a.off===b.off;
  const translated=(a,d)=>a.id?{id:a.id,off:a.off+d}:zref;
  const safe=n=>{if(!Number.isSafeInteger(n)) throw Error("Unsafe integer coordinate");return n};
  const domainCheck=(d)=>{
    if(!Array.isArray(d)||d.length!==4||!d.every(Number.isSafeInteger)||d[2]<1||d[3]<1||d[2]>1e9||d[3]>1e9)throw Error("Invalid domain");
    safe(d[0]+d[2]);safe(d[1]+d[3]);
    return d.slice();
  };
  const bandsValid=(bands,w,h)=>corners(w,h).every(([x,y])=>{
    let previous=-Infinity;
    for(const [a,b] of bands){
      const lo=value(a,x,y),hi=value(b,x,y);
      if(!Number.isSafeInteger(lo)||!Number.isSafeInteger(hi)||!(previous<lo&&lo<hi))return false;
      previous=hi;
    }
    return true;
  });
  const sumPlane=(p,w,h)=>BigInt(p[0])*BigInt(h)*BigInt(w)*BigInt(w-1)/2n+BigInt(p[1])*BigInt(w)*BigInt(h)*BigInt(h-1)/2n+BigInt(p[2])*BigInt(w)*BigInt(h);
  function mergeIntervals(a,b,op) {
    const ev=[];
    for(const [k,ls] of [[0,a],[1,b]])for(const [l,r] of ls){ev.push([l,k,1],[r,k,-1]);}
    ev.sort((a,b)=>a[0]-b[0]);
    const test=(x,y)=>op==="union"?x||y:op==="intersection"?x&&y:op==="difference"?x&&!y:!!x!==!!y;
    let v=[0,0],start=null,out=[];
    for(let i=0;i<ev.length;){
      const p=ev[i][0],before=test(...v);
      while(i<ev.length&&ev[i][0]===p){v[ev[i][1]]+=ev[i][2];i++}
      const after=test(...v);
      if(!before&&after)start=p;
      if(before&&!after){out.push([start,p]);start=null}
    }
    return out;
  }
  class Arena {
    constructor(){this.nodes=[null];this.keys=new Map();this.stats={pairs:0,hits:0,leafAlgebra:0,splits:0};}
    intern(key,node){const old=this.keys.get(key);if(old!==undefined)return old;const id=this.nodes.length;this.nodes.push(node);this.keys.set(key,id);return id;}
    check(a,w,h){if(!a.id)return;if(!this.nodes[a.id]||this.nodes[a.id].w!==w||this.nodes[a.id].h!==h||!Number.isSafeInteger(a.off))throw Error("Mismatched motif dimensions");}
    leaf(w,h,bands) {
      if(!bands.length)return zref;
      bands=bands.map(p=>p.map(v=>canonicalPlane(v,w,h)));
      if(!bands.every(p=>p.length===2&&p.every(v=>v.length===3&&v.every(Number.isSafeInteger)))||!bandsValid(bands,w,h))throw Error("Invalid affine bands");
      const off=bands[0][0][2];
      const bs=bands.map(p=>p.map(v=>[v[0],v[1],safe(v[2]-off)]));
      const vol=bs.reduce((s,[l,r])=>s+sumPlane(r,w,h)-sumPlane(l,w,h),0n);
      const id=this.intern(JSON.stringify(["L",w,h,bs]),{kind:"leaf",w,h,bs,vol});
      return {id,off};
    }
    planes(a){return a.id?this.nodes[a.id].bs.map(p=>p.map(v=>shiftPlane(v,0,0,a.off))):[]}
    restrictLeaf(a,x,y,w,h){if(!a.id)return zref;return this.leaf(w,h,this.planes(a).map(p=>p.map(v=>shiftPlane(v,x,y))));}
    children(a,w,h){
      const rr=rects(w,h);
      if(!a.id)return rr.map(()=>zref);
      const n=this.nodes[a.id];
      return n.kind==="branch"?n.cs.map(c=>translated(c,a.off)):rr.map(([x,y,m,k])=>this.restrictLeaf(a,x,y,m,k));
    }
    join(w,h,cs){
      const rr=rects(w,h);
      if(w===1&&h===1||rr.length!==cs.length)throw Error("Bad branch");
      cs.forEach((c,i)=>this.check(c,rr[i][2],rr[i][3]));
      if(cs.every(c=>!c.id))return zref;
      // Infer an affine family from children and prove it agrees over all
      // child corners. This is exact, not approximate fitting.
      if(cs.every(c=>c.id&&this.nodes[c.id].kind==="leaf"&&this.nodes[c.id].bs.length===this.nodes[cs[0].id].bs.length)){
        const sample=(x,y)=>{
          const j=rr.findIndex(([u,v,m,n])=>x>=u&&y>=v&&x<u+m&&y<v+n);
          const [u,v]=rr[j];return this.planes(cs[j]).map(p=>p.map(t=>value(t,x-u,y-v)));
        };
        const o=sample(0,0),qx=sample(w>1?1:0,0),ry=sample(0,h>1?1:0);
        const fit=o.map((p,k)=>p.map((c,j)=>[qx[k][j]-c,ry[k][j]-c,c]));
        if(bandsValid(fit,w,h)&&rr.every(([x,y,m,n],i)=>corners(m,n).every(([u,v])=>{
          const real=this.planes(cs[i]);return fit.every((p,k)=>p.every((t,j)=>value(t,x+u,y+v)===value(real[k][j],u,v)));
        })))return this.leaf(w,h,fit);
      }
      const off=Math.min(...cs.filter(c=>c.id).map(c=>c.off));
      const rel=cs.map(c=>translated(c,-off));
      const vol=cs.reduce((s,c)=>s+(c.id?this.nodes[c.id].vol:0n),0n);
      return {id:this.intern(JSON.stringify(["B",w,h,rel.map(c=>[c.id,c.off])]),{kind:"branch",w,h,cs:rel,vol}),off};
    }
    build(w,h,fn,x=0,y=0){
      const ans=fn(x,y,w,h);if(ans!==null){this.check(ans,w,h);return ans;}
      if(w===1&&h===1)throw Error("Leaf classifier did not terminate");
      return this.join(w,h,rects(w,h).map(([u,v,m,n])=>this.build(m,n,fn,x+u,y+v)));
    }
    box(domain,box) {
      const [q0,r0,w,h]=domainCheck(domain),[x0,x1,y0,y1,z0,z1]=box;
      if(!box.every(Number.isSafeInteger))throw Error("Bad box");
      if(x0>=x1||y0>=y1||z0>=z1)return new Volume(this,domain,zref);
      if(x0-z1+1<q0||x1-z0>q0+w||y0-z1+1<r0||y1-z0>r0+h)throw Error("Box outside planar domain");
      const root=this.build(w,h,(q,r,m,n)=>{
        q+=q0;r+=r0;
        const low=[[0,0,z0],[-1,0,x0-q],[0,-1,y0-r]];
        const high=[[0,0,z1],[-1,0,x1-q],[0,-1,y1-r]];
        const cr=corners(m,n);
        // Exact classification by affine extrema at rectangle corners.
        if(low.some(l=>high.some(u=>cr.every(([x,y])=>value(l,x,y)>=value(u,x,y)))))return zref;
        const lo=low.find(p=>cr.every(([x,y])=>low.every(t=>value(p,x,y)>=value(t,x,y))));
        const hi=high.find(p=>cr.every(([x,y])=>high.every(t=>value(p,x,y)<=value(t,x,y))));
        if(lo&&hi&&cr.every(([x,y])=>value(lo,x,y)<value(hi,x,y)))return this.leaf(m,n,[[lo,hi]]);
        if(m===1&&n===1)return zref;
        return null;
      });
      return new Volume(this,domain,root);
    }
    fromVoxels(domain,points){
      const [q0,r0,w,h]=domainCheck(domain);
      const map=new Map();
      for(const [x,y,z] of points){[x,y,z].forEach(safe);const q=x-z-q0,r=y-z-r0;if(q<0||q>=w||r<0||r>=h)throw Error("Voxel outside planar domain");
        const key=q+","+r;if(!map.has(key))map.set(key,{q,r,hs:new Set()});map.get(key).hs.add(z);}
      const visit=(x,y,m,n,cols)=>{
        if(!cols.length)return zref;
        if(m===1&&n===1){const hs=[...cols[0].hs].sort((a,b)=>a-b);const bands=[];for(const v of hs){const last=bands.at(-1);if(last&&last[1]===v)last[1]++;else bands.push([v,v+1]);}
          return this.leaf(m,n,bands.map(([l,r])=>[[0,0,l],[0,0,r]]));}
        const rr=rects(m,n),groups=rr.map(()=>[]);
        for(const c of cols){const i=rr.findIndex(([u,v,a,b])=>c.q>=x+u&&c.r>=y+v&&c.q<x+u+a&&c.r<y+v+b);groups[i].push(c);}
        return this.join(m,n,rr.map(([u,v,a,b],i)=>visit(x+u,y+v,a,b,groups[i])));
      };
      return new Volume(this,domain,visit(0,0,w,h,[...map.values()]));
    }
    symbolic(a,b,w,h,op){
      const ev=[];
      for(const [side,ref] of [[0,a],[1,b]])for(const [l,r] of this.planes(ref))ev.push({p:l,side,d:1},{p:r,side,d:-1});
      const cr=corners(w,h);
      const center=p=>2*p[2]+p[0]*(w-1)+p[1]*(h-1);
      ev.sort((a,b)=>center(a.p)-center(b.p));
      for(let i=1;i<ev.length;i++)if(cr.some(([x,y])=>value(ev[i-1].p,x,y)>value(ev[i].p,x,y)))return null;
      const pred=(x,y)=>op==="union"?x||y:op==="intersection"?x&&y:op==="difference"?x&&!y:!!x!==!!y;
      let v=[0,0],start=null,out=[];
      for(let i=0;i<ev.length;){
        const p=ev[i].p,before=pred(...v);
        while(i<ev.length&&ev[i].p.every((n,k)=>n===p[k])){v[ev[i].side]+=ev[i].d;i++}
        const after=pred(...v);
        if(!before&&after)start=p;
        if(before&&!after){out.push([start,p]);start=null}
      }
      if(!bandsValid(out,w,h))return null;
      return this.leaf(w,h,out);
    }
    boolean(a,b,w,h,op,memo=new Map()){
      if(!["union","intersection","difference","xor"].includes(op))throw Error("Unknown Boolean op");
      if(!a.id)return op==="union"||op==="xor"?b:zref;
      if(!b.id)return op==="intersection"?zref:a;
      if(same(a,b))return op==="union"||op==="intersection"?a:zref;
      // Common depth translation is factored out of the cache key.
      const base=a.off,relative=b.off-base,key=[a.id,b.id,relative,op].join("/");
      if(memo.has(key)){this.stats.hits++;return translated(memo.get(key),base)}
      this.stats.pairs++;
      const A={id:a.id,off:0},B={id:b.id,off:relative};
      let res=null;
      if(this.nodes[a.id].kind==="leaf"&&this.nodes[b.id].kind==="leaf"){
        res=this.symbolic(A,B,w,h,op);
        if(res!==null)this.stats.leafAlgebra++;
      }
      if(res===null){
        if(w===1&&h===1)throw Error("Symbolic interval sweep failed at a cell");
        this.stats.splits++;
        const aa=this.children(A,w,h),bb=this.children(B,w,h);
        res=this.join(w,h,rects(w,h).map(([, ,m,n],i)=>this.boolean(aa[i],bb[i],m,n,op,memo)));
      }
      memo.set(key,res);return translated(res,base);
    }
    patch(a,w,h,x,y,z,on){
      if(w===1&&h===1){
        const old=this.planes(a).map(([l,r])=>[l[2],r[2]]);
        return this.leaf(1,1,mergeIntervals(old,[[z,z+1]],on?"union":"difference").map(([l,r])=>[[0,0,l],[0,0,r]]));
      }
      const rr=rects(w,h),j=rr.findIndex(([u,v,m,n])=>x>=u&&y>=v&&x<u+m&&y<v+n);
      const cs=this.children(a,w,h),[u,v,m,n]=rr[j];
      cs[j]=this.patch(cs[j],m,n,x-u,y-v,z,on);
      return this.join(w,h,cs);
    }
    // Rectangular extraction/retiling. It preserves the depth geometry, and
    // can reuse any unchanged child. Unaligned cuts can require refinement.
    crop(a,w,h,x,y,m,n,memo=new Map()){
      if(!a.id||x>=w||y>=h||x+m<=0||y+n<=0)return zref;
      if(x===0&&y===0&&w===m&&h===n)return a;
      const base=a.off,key=[a.id,w,h,x,y,m,n].join("/");
      if(memo.has(key))return translated(memo.get(key),base);
      const A={id:a.id,off:0};let result;
      if(x>=0&&y>=0&&x+m<=w&&y+n<=h&&this.nodes[A.id].kind==="leaf"){
        result=this.restrictLeaf(A,x,y,m,n);
      }else{
        const node=this.nodes[A.id];
        let done=false;
        if(node.kind==="branch"){
          const rr=rects(w,h),cs=this.children(A,w,h);
          for(let i=0;i<rr.length;i++){const [u,v,b,c]=rr[i];if(x>=u&&y>=v&&x+m<=u+b&&y+n<=v+c){result=this.crop(cs[i],b,c,x-u,y-v,m,n,memo);done=true;break}}
        }
        if(!done){
          if(m===1&&n===1)throw Error("Crop failed to locate cell");
          result=this.join(m,n,rects(m,n).map(([u,v,b,c])=>this.crop(A,w,h,x+u,y+v,b,c,memo)));
        }
      }
      memo.set(key,result);return translated(result,base);
    }

    // Direct overlap of two translated planar DAGs. Work is on overlapping
    // pairs of geometric motifs, not materialized translated rasters.
    overlap(a,b,dx,dy,dz,memo=new Map()){
      if(!a.id||!b.id)return 0n;
      const A=this.nodes[a.id],B=this.nodes[b.id];
      const x0=Math.max(0,dx),y0=Math.max(0,dy),x1=Math.min(A.w,dx+B.w),y1=Math.min(A.h,dy+B.h);
      if(x0>=x1||y0>=y1)return 0n;
      const delta=b.off+dz-a.off;
      if(a.id===b.id&&dx===0&&dy===0&&delta===0)return A.vol;
      const key=[a.id,b.id,dx,dy,delta].join("/");
      if(memo.has(key)){this.stats.overlapHits=(this.stats.overlapHits||0)+1;return memo.get(key)}
      this.stats.overlapPairs=(this.stats.overlapPairs||0)+1;
      a={id:a.id,off:0};b={id:b.id,off:delta};let total=0n;
      if(A.kind==="leaf"&&B.kind==="leaf"){
        const w=x1-x0,h=y1-y0;
        const l=this.restrictLeaf(a,x0,y0,w,h),r=this.restrictLeaf(b,x0-dx,y0-dy,w,h);
        const c=this.boolean(l,r,w,h,"intersection");
        total=c.id?this.nodes[c.id].vol:0n;
      }else if(A.kind==="branch"&&(B.kind==="leaf"||A.w*A.h>=B.w*B.h)){
        const rr=rects(A.w,A.h);
        for(let i=0;i<rr.length;i++){const [x,y]=rr[i];total+=this.overlap(A.cs[i],b,dx-x,dy-y,0,memo)}
      }else{
        const rr=rects(B.w,B.h);
        for(let i=0;i<rr.length;i++){const [x,y]=rr[i];total+=this.overlap(a,translated(B.cs[i],delta),dx+x,dy+y,0,memo)}
      }
      memo.set(key,total);return total;
    }

    // Bridge to the preceding RBLC interval representation. No depth
    // expansion: each input record is [q,r,[[lo,hi],...]].
    fromFibers(domain,records){
      const [q0,r0,w,h]=domainCheck(domain),seen=new Set(),cols=[];
      for(const [q,r,bands] of records){
        const x=q-q0,y=r-r0,k=x+","+y;
        if(!Number.isSafeInteger(x)||!Number.isSafeInteger(y)||x<0||y<0||x>=w||y>=h||seen.has(k))throw Error("Invalid or duplicate fiber");
        seen.add(k);if(!bands.length)continue;
        const ref=this.leaf(1,1,bands.map(([lo,hi])=>[[0,0,lo],[0,0,hi]]));
        cols.push({q:x,r:y,ref});
      }
      const visit=(x,y,m,n,items)=>{
        if(!items.length)return zref;
        if(m===1&&n===1)return items[0].ref;
        const rr=rects(m,n),groups=rr.map(()=>[]);
        for(const c of items){const j=rr.findIndex(([u,v,a,b])=>c.q>=x+u&&c.r>=y+v&&c.q<x+u+a&&c.r<y+v+b);groups[j].push(c)}
        return this.join(m,n,rr.map(([u,v,a,b],i)=>visit(x+u,y+v,a,b,groups[i])));
      };
      return new Volume(this,domain,visit(0,0,w,h,cols));
    }
    // Two independent Fibonacci substitutions on the planar axes, with
    // four distinct depth motifs determined by their intersections.
    fibonacci2D(dq,dr,motifs,origin=[0,0]){
      if(![dq,dr].every(d=>Number.isInteger(d)&&d>=0&&d<=40)||motifs.length!==4)throw Error("Bad 2D Fibonacci specification");
      const lens=[1,2];for(let i=2;i<=Math.max(dq,dr);i++)lens.push(lens[i-1]+lens[i-2]);
      const len=d=>d===-1?1:lens[d];
      const child=(d,pos)=>d<=0?d:pos===0?d-1:d===1?-1:d-2;
      const memo=new Map();
      const make=(a,b)=>{
        const key=a+","+b;if(memo.has(key))return memo.get(key);
        const w=len(a),h=len(b);let r;
        if(w===1&&h===1)r=this.leaf(1,1,motifs[(a===-1?2:0)+(b===-1?1:0)].map(([lo,hi])=>[[0,0,lo],[0,0,hi]]));
        else r=this.join(w,h,rects(w,h).map(([x,y])=>make(child(a,x),child(b,y))));
        memo.set(key,r);return r;
      };
      return new Volume(this,[...origin,len(dq),len(dr)],make(dq,dr));
    }
    fibonacci(depth,height,bandsL,bandsS,domainOrigin=[0,0]){
      if(!Number.isInteger(depth)||depth<0||depth>40||!Number.isSafeInteger(height)||height<1||height>1e9)throw Error("Bad Fibonacci dimensions");
      const lens=[1,2];for(let i=2;i<=depth;i++)lens.push(lens[i-1]+lens[i-2]);
      const w=lens[depth],memo=new Map();
      // depth 0 = L, depth 1 = LS. A short constituent at depth zero
      // is distinct from L. Higher motifs concatenate prior two words.
      const make=(d,short,h)=>{
        const k=[d,short,h].join("/");if(memo.has(k))return memo.get(k);
        const width=short?1:lens[d];let a;
        if(width===1)a=this.leaf(1,h,(short?bandsS:bandsL).map(([lo,hi])=>[[0,0,lo],[0,0,hi]]));
        else a=this.join(width,h,rects(width,h).map(([x,,m,n])=>x===0?make(d-1,false,n):d===1?make(0,true,n):make(d-2,false,n)));
        memo.set(k,a);return a;
      };
      return new Volume(this,[...domainOrigin,w,height],make(depth,false,height));
    }
  }
  class Volume {
    constructor(arena,domain,root){this.arena=arena;this.domain=domainCheck(domain);this.root=root;arena.check(root,domain[2],domain[3]);}
    count(){return this.root.id?this.arena.nodes[this.root.id].vol:0n}
    operation(other,op){
      if(this.arena!==other.arena||this.domain.some((n,i)=>n!==other.domain[i]))throw Error("Boolean operands require common arena and planar domain");
      return new Volume(this.arena,this.domain,this.arena.boolean(this.root,other.root,this.domain[2],this.domain[3],op));
    }
    fiber(q,r){
      let [q0,r0,w,h]=this.domain,x=q-q0,y=r-r0,a=this.root;
      if(x<0||x>=w||y<0||y>=h)return [];
      while(a.id){
        const node=this.arena.nodes[a.id];
        if(node.kind==="leaf")return node.bs.map(([l,u])=>[value(l,x,y)+a.off,value(u,x,y)+a.off]);
        const rr=rects(w,h),j=rr.findIndex(([u,v,m,n])=>x>=u&&y>=v&&x<u+m&&y<v+n);
        const [u,v,m,n]=rr[j];a=translated(node.cs[j],a.off);x-=u;y-=v;w=m;h=n;
      }
      return [];
    }
    contains(x,y,z){return this.fiber(x-z,y-z).some(([l,r])=>z>=l&&z<r)}
    edit(x,y,z,on){[x,y,z].forEach(safe);const [q,r,w,h]=this.domain,u=x-z-q,v=y-z-r;if(u<0||v<0||u>=w||v>=h)throw Error("Edit outside domain");
      return new Volume(this.arena,this.domain,this.arena.patch(this.root,w,h,u,v,z,on));}

    reframe(domain){
      domain=domainCheck(domain);const [q,r,w,h]=this.domain,[q2,r2,m,n]=domain;
      return new Volume(this.arena,domain,this.arena.crop(this.root,w,h,q2-q,r2-r,m,n));
    }
    translateUnclipped(dx,dy,dz){
      [dx,dy,dz].forEach(safe);const [q,r,w,h]=this.domain;
      return new Volume(this.arena,[q+dx-dz,r+dy-dz,w,h],translated(this.root,dz));
    }
    translate(dx,dy,dz){
      [dx,dy,dz].forEach(safe);const [q,r,w,h]=this.domain;
      return new Volume(this.arena,this.domain,translated(this.arena.crop(this.root,w,h,-dx+dz,-dy+dz,w,h),dz));
    }
    // Exposed unit square count via adjacent occupied volume intersections,
    // not through materialization of faces or voxels.
    surfaceCount(){
      let n=6n*this.count();
      for(const [x,y,z] of [[1,0,0],[0,1,0],[0,0,1]])n-=2n*this.arena.overlap(this.root,this.root,x-z,y-z,z);
      return n;
    }

    // Exposed-square stream derived from compressed Boolean face masks.
    // Materializes only output faces, never the volume interior.
    *faces(limit=1000000){
      if(this.surfaceCount()>BigInt(limit))throw Error("Surface expansion limit");
      for(const [dx,dy,dz,d] of [[1,0,0,0],[-1,0,0,1],[0,1,0,2],[0,-1,0,3],[0,0,1,4],[0,0,-1,5]]){
        const neighbor=this.translate(-dx,-dy,-dz);
        const mask=this.operation(neighbor,"difference");
        for(const [x,y,z] of mask.voxels(limit))yield [x,y,z,d];
      }
    }
    mesh(limit=1000000){
      const vertices=[],quads=[],index=new Map();
      const directions=[[1,0,0],[-1,0,0],[0,1,0],[0,-1,0],[0,0,1],[0,0,-1]];
      for(const [x,y,z,d] of this.faces(limit)){
        const p=[x,y,z],axis=Math.floor(d/2),sign=d%2?-1:1;
        if(sign>0)p[axis]++;
        const u=(axis+1)%3,v=(axis+2)%3;
        const points=[[0,0],[1,0],[1,1],[0,1]].map(([a,b])=>{const c=p.slice();c[u]+=a;c[v]+=b;return c});
        if(sign<0)points.reverse();
        quads.push(points.map(c=>{const k=c.join(",");if(!index.has(k)){index.set(k,vertices.length);vertices.push(c)}return index.get(k)}));
      }
      return {vertices,quads};
    }
    toOBJ(limit=1000000){
      const m=this.mesh(limit);
      return ["# Golden Planar Lattice exact cubical surface",...m.vertices.map(v=>"v "+v.join(" ")),...m.quads.map(q=>"f "+q.map(i=>i+1).join(" "))].join("\n")+"\n";
    }
    *voxels(limit=1000000){
      if(this.count()>BigInt(limit))throw Error("Expansion limit");
      const [q0,r0,w,h]=this.domain,stack=[[this.root,0,0,w,h]];
      while(stack.length){
        const [a,x,y,m,n]=stack.pop();if(!a.id)continue;
        const node=this.arena.nodes[a.id];
        if(node.kind==="leaf"){
          for(let i=0;i<m;i++)for(let j=0;j<n;j++)for(const [l,r] of node.bs)for(let z=value(l,i,j)+a.off;z<value(r,i,j)+a.off;z++)yield [q0+x+i+z,r0+y+j+z,z];
        }else{
          const rr=rects(m,n);
          for(let i=0;i<rr.length;i++){const [u,v,b,c]=rr[i];stack.push([translated(node.cs[i],a.off),x+u,y+v,b,c])}
        }
      }
    }
    reachable(){
      const seen=new Set(),order=[];
      const visit=id=>{if(!id||seen.has(id))return;seen.add(id);const n=this.arena.nodes[id];if(n.kind==="branch")n.cs.forEach(c=>visit(c.id));order.push(id)};
      visit(this.root.id);return order;
    }
    toBytes(){
      const order=this.reachable(),idx=new Map(order.map((id,i)=>[id,i+1])),out=[71,80,76,49]; // GPL1, golden planar lattice v1
      const uv=n=>{safe(n);if(n<0)throw Error("Negative unsigned");while(n>=128){out.push(n%128+128);n=Math.floor(n/128)}out.push(n)};
      const sv=n=>uv(n<0?-2*n-1:2*n);
      for(const n of this.domain)sv(n);uv(order.length);
      const ref=c=>{uv(c.id?idx.get(c.id):0);if(c.id)sv(c.off)};
      for(const id of order){const n=this.arena.nodes[id];out.push(n.kind==="leaf"?0:1);uv(n.w);uv(n.h);
        if(n.kind==="leaf"){uv(n.bs.length);for(const p of n.bs)for(const v of p)for(const k of v)sv(k)}
        else n.cs.forEach(ref);
      }
      ref(this.root);return Uint8Array.from(out);
    }
    static fromBytes(data,arena=new Arena()){
      let i=0;const byte=()=>{if(i>=data.length)throw Error("Truncated GPL");return data[i++]};
      if([71,80,76,49].some(n=>byte()!==n))throw Error("Bad GPL signature");
      const uv=()=>{let n=0,p=1;for(let j=0;j<8;j++){const b=byte();n+=p*(b%128);safe(n);if(b<128)return n;p*=128}throw Error("Invalid varint")};
      const sv=()=>{const n=uv();return n%2?-(n+1)/2:n/2};
      const d=domainCheck([sv(),sv(),sv(),sv()]),num=uv(),refs=[zref];
      if(num>data.length)throw Error("Invalid node count");
      const ref=()=>{const id=uv();if(id>=refs.length)throw Error("Non-topological node reference");return id?translated(refs[id],sv()):zref};
      for(let j=0;j<num;j++){
        const kind=byte(),w=uv(),h=uv();domainCheck([0,0,w,h]);
        if(w>d[2]||h>d[3])throw Error("Motif exceeds domain");
        let a;
        if(kind===0){const k=uv();if(!k||k>data.length)throw Error("Invalid band count");
          a=arena.leaf(w,h,Array.from({length:k},()=>[[sv(),sv(),sv()],[sv(),sv(),sv()]]))}
        else if(kind===1){if(w===1&&h===1)throw Error("Invalid branch");
          a=arena.join(w,h,rects(w,h).map(ref))}
        else throw Error("Invalid node tag");
        if(!a.id||a.off!==0)throw Error("Non-normalized motif");
        refs.push(a);
      }
      const root=ref();if(i!==data.length)throw Error("Trailing GPL data");return new Volume(arena,d,root);
    }
  }
  return {Arena,Volume,split,rects};
})();
export const {Arena,Volume,split,rects}=API;
