// RBLC v1/v2 reader derived from the existing independent browser decoder.
// Compile depth intervals without expanding occupied voxels.
// The original RBLC decoder raster limit (2 million projected cells,
// maximum depth 9) is retained. RBLZ wrapping is handled by the CLI.
const ZERO=false,ONE=true,Z6=[false,false,false,false,false,false];
const key=(q,r,h)=>q+','+r+','+h;
function xorN(a,b){if(typeof a==='boolean'&&typeof b==='boolean')return a!==b;if(JSON.stringify(a)===JSON.stringify(b))return false;let aa=typeof a==='boolean'?[a,a,a,a]:a,bb=typeof b==='boolean'?[b,b,b,b]:b;let c=aa.map((v,i)=>xorN(v,bb[i]));return c.every(x=>typeof x==='boolean'&&x===c[0])?c[0]:c}
function majN(a,b,c){if(JSON.stringify(a)===JSON.stringify(b)||JSON.stringify(a)===JSON.stringify(c))return a;if(JSON.stringify(b)===JSON.stringify(c))return b;
 if([a,b,c].every(x=>typeof x==='boolean'))return Number(a)+Number(b)+Number(c)>=2;
 let aa=[a,b,c].map(n=>typeof n==='boolean'?[n,n,n,n]:n),res=[0,1,2,3].map(i=>majN(aa[0][i],aa[1][i],aa[2][i]));return res.every(x=>typeof x==='boolean'&&x===res[0])?res[0]:res;}
function decodeCodec(bytes){let pos=0;function take(){if(pos>=bytes.length)throw Error('truncated input');return bytes[pos++]}
 const sig=String.fromCharCode(...Array.from({length:4},take));const ver=take();if(sig!=='RBLC'||![1,2].includes(ver))throw Error('invalid .rblc');
 function uv(){let v=0,shift=0;while(true){let b=take();v+=(b&127)*2**shift;shift+=7;if(!(b&128))return v;if(shift>53)throw Error('overflow')}}function sv(){let v=uv();return v%2===0?v/2:-(v+1)/2}
 let [q0,r0,nq,nr,h0,levels,ncols]=Array.from({length:7},sv);if(nq<=0||nr<=0||nq*nr>2e6||levels<0||levels>9)throw Error('bad dimensions');
 const bitsPerSector=4**levels,capacity=6*bitsPerSector,records=new Map();let raster=-1;
 for(let i=0;i<ncols;i++){raster+=uv()+1;let bitcount=uv(),count=Math.ceil(bitcount/8);if(raster>=nq*nr||bitcount<6||pos+count>bytes.length)throw Error('invalid hex record');let start=pos,posBits=0;
 function bit(){if(posBits>=bitcount)throw Error('bad triangle');let b=(bytes[start+Math.floor(posBits/8)]>>(7-posBits%8))&1;posBits++;return b;}
 function node(depth){if(!bit())return false;if(!bit())return true;if(!depth)throw Error('refinement past limit');return [node(depth-1),node(depth-1),node(depth-1),node(depth-1)];}
 let sectors=Array.from({length:6},()=>node(levels));if(posBits!==bitcount)throw Error('surplus bits');pos+=count;records.set(raster,sectors)}if(pos!==bytes.length)throw Error('trailing data');
 const columns=new Map(),blank=()=>Z6.slice();function get(q,r){return columns.get(q+','+r)||blank()};
 for(let q=q0;q<q0+nq;q++)for(let r=r0;r<r0+nr;r++){
    let ix=(q-q0)*nr+(r-r0),val=records.get(ix)||blank();
    if(ver===2){let n=get(q-1,r),w=get(q,r-1),nw=get(q-1,r-1);val=val.map((node,i)=>xorN(node,majN(n[i],w[i],nw[i])))}
    if(val.some(x=>!isEmpty(x)))columns.set(q+','+r,val);
 }
 return {q0,r0,nq,nr,h0,levels,capacity,bitsPerSector,columns,originalBytes:bytes};}
function isEmpty(n){return n===false||Array.isArray(n)&&n.every(isEmpty)}

function importRBLC(bytes,arena){
  const g=decodeCodec(bytes);
  const records=[];
  for(const [xy,sectors] of g.columns){
    const [q,r]=xy.split(",").map(Number),bands=[];
    function visit(n,d,first){
      if(n===false)return;
      if(n===true){
        const last=bands.at(-1),end=first+4**d;
        if(last&&last[1]===first)last[1]=end;else bands.push([first,end]);
        return;
      }
      const width=4**(d-1);
      n.forEach((c,i)=>visit(c,d-1,first+i*width));
    }
    sectors.forEach((n,i)=>visit(n,g.levels,g.h0+i*g.bitsPerSector));
    if(bands.length)records.push([q,r,bands]);
  }
  return arena.fromFibers([g.q0,g.r0,g.nq,g.nr],records);
}
export {importRBLC};
