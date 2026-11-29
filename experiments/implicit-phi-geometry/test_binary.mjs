import {Arena,Scalar,phi,pack,unpack} from './implicit_phi_geometry.mjs';
const a=new Arena(),bore=a.volume(a.op("difference",a.box([0,8,0,8,0,8]),a.box([2,6,2,6,0,8]))),circle=a.volume(a.fourCircles(4).voids),t=a.volume(a.transform(a.ball([phi(-5),new Scalar(1,-4,2,3,7),0],phi(5)),-3,2,7,[0,phi(-2),-3]));
for(const v of [bore,circle,t]){
 const b=pack(v),r=unpack(b);
 if(r.encode()!==v.encode())throw Error("pack roundtrip");
 for(let i=-5;i<6;i++)for(let j=-5;j<6;j++)if(JSON.stringify(v.fiber(i,j,3))!==JSON.stringify(r.fiber(i,j,3)))throw Error("fiber roundtrip");
 for(const bad of [b.slice(0,-1),Uint8Array.from([...b,0])]){let passed=false;try{unpack(bad);passed=true}catch{}if(passed)throw Error("Accepted invalid stream")}
}
console.log(JSON.stringify({bore_bytes:pack(bore).length,four_circle_depth4_bytes:pack(circle).length,transformed_algebraic_ball_bytes:pack(t).length,huge_bore_count:String(unpack(pack(bore)).boxStats(1000000000).voxels),huge_bore_faces:String(unpack(pack(bore)).boxStats(1000000000).faces)},null,2));
