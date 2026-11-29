import * as api from './hybrid_geometry.mjs';
const compare=function compare(api){
 const {compile,Hybrid}=api, rows=[];
 class Dag{
  constructor(n){this.n=n;this.nodes=[null,null];this.keys=new Map()}
  join(cs){if(cs.every(x=>x===cs[0])&&cs[0]<2)return cs[0];const k=cs.join(",");if(this.keys.has(k))return this.keys.get(k);const id=this.nodes.length;this.keys.set(k,id);this.nodes.push(cs);return id}
  make(p,x=0,y=0,z=0,n=this.n){if(!p.length)return 0;if(p.length===n**3)return 1;const h=n/2,g=Array.from({length:8},()=>[]);for(const v of p)g[(v[0]>=x+h?4:0)+(v[1]>=y+h?2:0)+(v[2]>=z+h?1:0)].push(v);return this.join(g.map((p,i)=>this.make(p,x+(i&4?h:0),y+(i&2?h:0),z+(i&1?h:0),h)))}
  diff(a,b,m=new Map()){if(!a||b===1||a===b)return 0;if(!b)return a;const k=a+","+b;if(m.has(k))return m.get(k);const A=a<2?Array(8).fill(a):this.nodes[a],B=b<2?Array(8).fill(b):this.nodes[b],r=this.join(A.map((v,i)=>this.diff(v,B[i],m)));m.set(k,r);return r}
  count(a,n=this.n,m=new Map()){if(!a)return 0n;if(a===1)return BigInt(n)**3n;const k=a+","+n;if(m.has(k))return m.get(k);const r=this.nodes[a].reduce((s,c)=>s+this.count(c,n/2,m),0n);m.set(k,r);return r}
  at(a,x,y,z,n=this.n){if(a<2)return !!a;const h=n/2;return this.at(this.nodes[a][(x>=h?4:0)+(y>=h?2:0)+(z>=h?1:0)],x%h,y%h,z%h,h)}
  bytes(a){const ids=new Map([[0,0],[1,1]]),order=[];const u=x=>x<128?1:1+u(Math.floor(x/128));const visit=i=>{if(ids.has(i))return;this.nodes[i].forEach(visit);ids.set(i,ids.size);order.push(i)};visit(a);return 4+3+3*u(this.n)+u(this.n)+u(order.length)+order.reduce((s,i)=>s+this.nodes[i].reduce((z,j)=>z+u(ids.get(j)),0),0)+u(ids.get(a))}
 }
 const key=p=>p.join(","),ok=(b,m)=>{if(!b)throw Error(m)};
 for(const [n,noise] of [[32,0],[64,0],[64,50]]){
   const P=[],Q=[],center=n/2,R=Math.floor(n*.42),r=Math.floor(n*.17);
   for(let x=0;x<n;x++)for(let y=0;y<n;y++)for(let z=0;z<n;z++){
     if((x-center)**2+(y-center)**2+(z-center)**2<=R**2)P.push([x,y,z]);
     if((x-center+2)**2+(y-center)**2<=r**2)Q.push([x,y,z]);
   }
   let seed=99123;const rnd=()=>{seed=(Math.imul(seed,1664525)+1013904223)>>>0;return (seed>>>16)%n};
   const map=new Map(P.map(p=>[key(p),p]));for(let i=0;i<noise;i++){const v=[rnd(),rnd(),rnd()],k=key(v);if(map.has(k))map.delete(k);else map.set(k,v)}
   const A=[...map.values()],B=Q,bs=new Set(B.map(key)),expected=new Set(A.filter(p=>!bs.has(key(p))).map(key));
   let t=Date.now();const ca=compile(A),cb=compile(B),build=Date.now()-t;
   t=Date.now();const dag=new Dag(n),da=dag.make(A),db=dag.make(B),dbuild=Date.now()-t;
   let h,dd;
   const test=(f,reps)=>{const times=[];for(let i=0;i<3;i++){const start=Date.now();for(let j=0;j<reps;j++)f();times.push((Date.now()-start)/reps)}return times.sort((a,b)=>a-b)[1]};
   h=ca.volume.operation(cb.volume,"difference");dd=dag.diff(da,db);
   const ht=test(()=>ca.volume.operation(cb.volume,"difference"),100),dt=test(()=>dag.diff(da,db),100);
   const restored=Hybrid.decode(h.encode());
   ok(restored.count()===BigInt(expected.size)&&dag.count(dd)===BigInt(expected.size),"count");
   // Complete independent pointwise oracle over common domain, not just positives.
   for(let x=0;x<n;x++)for(let y=0;y<n;y++)for(let z=0;z<n;z++){const want=expected.has(key([x,y,z]));ok(restored.contains(x,y,z)===want&&dag.at(dd,x,y,z)===want,"pointwise cut");}
   rows.push({n,noise,input_points:A.length,cutter_points:B.length,output_points:expected.size,hybrid_compile_ms:build,dag_build_ms:dbuild,hybrid_cut_ms:ht,dag_cut_ms:dt,hybrid_output_bytes:h.encode().length,dag_output_bytes:dag.bytes(dd),hybrid_input_residual_fibers:ca.volume.residual.size,hybrid_cutter_residual_fibers:cb.volume.residual.size,hybrid_output_residual_fibers:h.residual.size,pointwise_verified:n**3});
 }
 return rows;
};
console.log(JSON.stringify(compare(api),null,2));
