#!/usr/bin/env node
import {readFileSync,writeFileSync} from 'node:fs';
import {inflateSync} from 'node:zlib';
import {Arena,Volume} from './golden_planar_lattice.mjs';
import {importRBLC} from './rblc_import.mjs';
const [cmd,...args]=process.argv.slice(2);
const a=new Arena();
const read=path=>{
  let raw=readFileSync(path);
  if(raw.subarray(0,4).toString()==='RBLZ')raw=inflateSync(raw.subarray(4),{maxOutputLength:128*1024*1024});
  if(raw.subarray(0,4).toString()==='RBLC')return importRBLC(raw,a);
  return Volume.fromBytes(raw,a);
};
const write=(v,path)=>writeFileSync(path,v.toBytes());
const info=v=>({domain:v.domain,voxels:String(v.count()),motifs:v.reachable().length,bytes:v.toBytes().length});
const exactArgs=(n)=>{if(args.length!==n)throw Error('Incorrect arguments for '+cmd)};
try{
  if(cmd==='import-rblc'){exactArgs(2);const v=read(args[0]);write(v,args[1]);console.log(JSON.stringify(info(v)));}
  else if(cmd==='from-fibers'||cmd==='from-voxels'){
    exactArgs(2);const j=JSON.parse(readFileSync(args[0],'utf8'));
    const v=cmd==='from-fibers'?a.fromFibers(j.domain,j.fibers):a.fromVoxels(j.domain,j.voxels);write(v,args[1]);console.log(JSON.stringify(info(v)));
  }else if(cmd==='boolean'){
    exactArgs(4);const [op,p,q,out]=args;let A=read(p),B=read(q);
    const [x,y,w,h]=A.domain,[u,v,m,n]=B.domain;
    const left=Math.min(x,u),bottom=Math.min(y,v),domain=[left,bottom,Math.max(x+w,u+m)-left,Math.max(y+h,v+n)-bottom];
    if(A.domain.some((n,i)=>n!==domain[i]))A=A.reframe(domain);
    if(B.domain.some((n,i)=>n!==domain[i]))B=B.reframe(domain);
    const C=A.operation(B,op);write(C,out);console.log(JSON.stringify(info(C)));
  }else if(cmd==='inspect'){
    if(args.length<1||args.length>2||args.length===2&&args[1]!=='--surface')throw Error('inspect input.gpl [--surface]');
    const v=read(args[0]);const j=info(v);if(args[1])j.exposedFaces=String(v.surfaceCount());console.log(JSON.stringify(j,null,2));
  }else if(cmd==='mesh'){
    if(args.length<2||args.length>3)throw Error('mesh input.gpl output.obj [maximum faces]');
    writeFileSync(args[1],read(args[0]).toOBJ(args[2]===undefined?1000000:Number(args[2])));
  }else if(cmd==='edit'){
    exactArgs(6);const [p,out,x,y,z,on]=args;if(on!=='0'&&on!=='1')throw Error('Edit state must be 0 or 1');
    const v=read(p).edit(Number(x),Number(y),Number(z),on==='1');write(v,out);console.log(JSON.stringify(info(v)));
  }else if(cmd==='translate'){
    exactArgs(5);const [p,out,x,y,z]=args;const v=read(p).translateUnclipped(Number(x),Number(y),Number(z));write(v,out);console.log(JSON.stringify(info(v)));
  }else{
    console.error('Commands:\n  import-rblc in.rblc out.gpl\n  from-fibers in.json out.gpl\n  from-voxels in.json out.gpl\n  boolean union|intersection|difference|xor A.gpl B.gpl out.gpl\n  inspect in.gpl [--surface]\n  mesh in.gpl out.obj [maxFaces]\n  edit in.gpl out.gpl x y z 0|1\n  translate in.gpl out.gpl dx dy dz');
    process.exitCode=cmd?1:0;
  }
}catch(e){console.error(e.message);process.exitCode=1;}
