const API=(function factory(){
 const B=n=>BigInt(n);
 const key=a=>a.join(",");
 const tuple=k=>k.split(",").map(Number);
 const choose=(n,k)=>{let v=1n;for(let j=1;j<=k;j++)v=v*B(n-j+1)/B(j);return v};
 const put=(m,k,v)=>{const r=(m.get(k)||0n)+v;if(r)m.set(k,r);else m.delete(k)};
 const zero=()=>new Map();
 const constant=v=>v?new Map([["0,0,0",B(v)]]):zero();
 const plus=(a,b,scale=1n)=>{const r=new Map(a);for(const [k,v] of b)put(r,k,scale*v);return r};
 const times=(a,c)=>new Map([...a].flatMap(([k,v])=>v*c?[[k,v*c]]:[]));
 const at=(a,p)=>{let s=0n;for(const [k,v] of a){const d=tuple(k);s+=v*choose(p[0],d[0])*choose(p[1],d[1])*choose(p[2],d[2])}return s};
 // Generalized integer binomial permits negative shifts.
 function shift(a,d){const r=zero();for(const [k,v] of a){const [x,y,z]=tuple(k);for(let i=0;i<=x;i++)for(let j=0;j<=y;j++)for(let l=0;l<=z;l++){const c=v*choose(d[0],x-i)*choose(d[1],y-j)*choose(d[2],z-l);if(c)put(r,key([i,j,l]),c)}}return r}
 function product(a,b){
  const r=zero(),f=(i,j)=>{const v=[];for(let k=Math.max(i,j);k<=i+j;k++)v.push([k,choose(k,i)*choose(i,i+j-k)]);return v};
  for(const [k,u] of a)for(const [l,v] of b){const p=tuple(k),q=tuple(l);for(const [i,A] of f(p[0],q[0]))for(const [j,B] of f(p[1],q[1]))for(const [k,C] of f(p[2],q[2]))put(r,key([i,j,k]),u*v*A*B*C)}
  return r
 }
 // Exact finite tensor Newton interpolation of arbitrary integer values.
 function transform(n,fn){
  if(n.some(v=>!Number.isInteger(v)||v<1)||n.reduce((a,b)=>a*b,1)>200000)throw Error("sample budget");
  const [X,Y,Z]=n,ix=(x,y,z)=>(x*Y+y)*Z+z,a=Array.from({length:X*Y*Z},(_,i)=>B(fn(Math.floor(i/(Y*Z)),Math.floor(i/Z)%Y,i%Z)));
  // In-place forward differences: coefficients at the origin.
  for(let d=0;d<3;d++)for(let x=0;x<X;x++)for(let y=0;y<Y;y++)for(let z=0;z<Z;z++){const p=[x,y,z];if(p[d])continue;for(let k=1;k<n[d];k++)for(let j=n[d]-1;j>=k;j--){p[d]=j;const i=ix(...p);p[d]=j-1;a[i]-=a[ix(...p)]}}
  const r=zero();for(let x=0;x<X;x++)for(let y=0;y<Y;y++)for(let z=0;z<Z;z++){const v=a[ix(x,y,z)];if(v)r.set(key([x,y,z]),v)}return r
 }
 const equal=(a,b)=>a.size===b.size&&[...a].every(([k,v])=>b.get(k)===v);
 const lap=a=>{let r=times(a,-6n);for(let i=0;i<3;i++)for(const sign of [-1,1]){const d=[0,0,0];d[i]=sign;r=plus(r,shift(a,d))}return r};
 // Wave with v(t)=6^t u(t): v(t+1)=12v(t)+Lap(v(t))-36v(t-1).
 // For polynomial data on the infinite lattice, L strictly lowers degree by 2.
 // Closed polynomial in L with coefficients from the 1D time recurrence.
 function wave(a,b,t){let u=a,v=b;for(let j=0;j<t;j++)[u,v]=[plus(plus(times(u,12n),lap(u)),v,-36n),u];return u}
 // Exact unscaled u(t) at arbitrary t when u(-1)=0.
 // (1-z)^2 U(z) - z L U(z)/6 = a.
 // Numerator over 6^k for each power L^k; return common denominator.
 function waveClosed(a,t){
  if(!Number.isSafeInteger(t)||t<0)throw Error("time");
  if(!a.size)return {num:zero(),den:1n,terms:0};
  let p=a,r=zero(),den=1n,k=0;
  while(p.size&&k<=t){r=plus(times(r,6n),p,choose(t+k+1,2*k+1));den*=6n;p=lap(p);k++}
  // First term was unnecessarily multiplied by denominator 6; cancel.
  return {num:r,den:den/6n,terms:k}
 }
 return {choose,constant,plus,times,at,shift,product,transform,equal,lap,wave,waveClosed}
})();
export const {choose,constant,plus,times,at,shift,product,transform,equal,lap,wave,waveClosed}=API;
