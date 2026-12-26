import {readFileSync} from 'node:fs';
import {createHash} from 'node:crypto';
import {visaWindow} from './visa_window.mjs';
function verifyReverb(b,visaWindow){
 const u=p=>(b[p]+b[p+1]*256+b[p+2]*65536+b[p+3]*16777216)>>>0;
 let m={},d=new Map(),p=1536;while(p<0x2b4b8){let t=u(p),n=u(p+4),a=u(p+8);if(t===3)for(let i=0;i<n;i++)m[a+i]=b[p+12+2*i]+256*b[p+13+2*i];if(t===4)for(let i=0;i<n;i++)d.set(a+i,u(p+12+4*i));p+=12+(t===3?Math.ceil(n/2)*4:t===4?n*4:0)}
 const v=new DataView(new ArrayBuffer(4)),U=f=>{v.setFloat32(0,f);return v.getUint32(0)},F=u=>{v.setUint32(0,u);return v.getFloat32(0)},h=n=>n.toString(16);
 const modes=[
 {type:1,start:0x1284b8,end:0x1286ad,plan:0xbd6f6,l:0xbd706,r:0xbd716,nt:15,shift:0xbd726,ns:8,mo:[195,228]},
 {type:2,start:0x12bf50,end:0x12c122,plan:0xe4968,l:0xe4978,r:0xe498c,nt:19,shift:0xe49a0,ns:8,mo:[159,189]},
 {type:3,start:0x12a290,end:0x12a451,plan:0xe48f8,l:0xe4908,r:0xe4914,nt:11,shift:0xe4920,ns:1,mo:[195,228]},
 {type:5,start:0x12b523,end:0x12b71e,plan:0xe4928,l:0xe4938,r:0xe4948,nt:15,shift:0xe4960,ns:8,mo:[195,228]},
 {type:6,start:0x12b523,end:0x12b71e,plan:0xe4928,l:0xe4938,r:0xe4948,nt:15,shift:0xe4958,ns:8,mo:[195,228]}
 ];
 let checks=0,setupRuns=0,modeSteps={};
 function setup(t,scale){
  let mem=new Map(d);mem.set(0xffffff,0x123456);mem.set(0x782669,t.type);
  for(let i=0x83a418;i<=0x83a477;i++)mem.set(i,0xdeadbeef);
  const q=visaWindow(m,mem,t.start,t.end,{4:U(scale)});setupRuns++;modeSteps[t.type]=q.steps;
  const sc=x=>Math.trunc(Math.fround(x*scale)),get=(a,n)=>Array.from({length:n},(_,i)=>d.get(a+i)),plan=get(t.plan,15).map(sc),l=get(t.l,t.nt).map(sc),r=get(t.r,t.nt).map(sc),sh=t.type===3?[sc(1953)]:get(t.shift,t.ns).map(sc);
  const expect=new Map();for(let [a,arr] of [[0x83a418,plan],[0x83a428,l],[0x83a43c,r],[0x83a450,sh]])arr.forEach((x,i)=>expect.set(a+i,x));
  let start=13;for(let i=0;i<15;i++){let end=start+plan[i];expect.set(0x83a458+2*i,end);expect.set(0x83a459+2*i,end+1);start=end+1}
  expect.set(0x83a476,sc(t.mo[0]));expect.set(0x83a477,sc(t.mo[1]));
  for(let i=0x83a418;i<=0x83a477;i++){let e=expect.get(i)??0xdeadbeef;if(mem.get(i)!==e)throw Error(JSON.stringify({type:t.type,scale,address:h(i),actual:mem.get(i),expected:e}));checks++}
  return {mem,plan,l,r,sh,mo:t.mo.map(sc)};
 }
return {m,d,modes,setup,U,F,stats:()=>({setupRuns,setupChecks:checks,modeSteps:{...modeSteps}})};
}






function verifyRng(b,run,parse){
 const {m,d}=parse(b,run);
 const check=(pc,...words)=>{if(words.some((w,i)=>m[pc+i]!==w))throw Error("opcode "+pc.toString(16))};
 let ov={
  0x124d73:({old,nr})=>{check(0x124d73,0x4dfe,0x0e02,0xa240);nr[2]=old[4]-1;return 3},
  0x124d54:({old,nr})=>{check(0x124d54,0x4dfe,0x0e14,0x0480);nr[4]=Math.imul(old[8],old[0]);return 3},
  0x124d62:({old,nr,flags})=>{check(0x124d62,0x0180,0x1242);let t=old[4]+old[2];nr[2]=t;flags.ac=t>0xffffffff;return 2},
  0x124d67:({old,nr,set,flags})=>{check(0x124d67,0x49be,0x8100,0x5201);set(old[20]+old[38],old[2]);nr[2]=old[0]+old[1]+(flags.ac?1:0);return 3},
  0x124d6a:({old,nr,set})=>{check(0x124d6a,0x897e,0xb910,0xc002);set(old[20]+old[37],old[2]);nr[0]=old[2]&0x7fffffff;return 3}
 };
 let steps=0,seeds=0,reseedSteps=0,comparisons=0;
 function init(mem,seed){
  run(m,mem,0x124d73,0x124d7e,{4:seed},[0,0],0x124d7e,ov);
  let state=BigInt((seed-1)>>>0);
  if(mem.get(0xb2081)!==Number(state)||mem.get(0xb2080)!==0)throw Error("seed "+seed);
  comparisons+=2;seeds++;return state;
 }
 function step(mem,state){
  state=BigInt.asUintN(64,state*0x5851f42d4c957f2dn+0x14057b7ef767814fn);
  let z=run(m,mem,0x124d4b,0x124d6d,{20:0xb2080},[0,0],0x124d6d,ov);
  let hi=Number(state>>32n),lo=Number(state&0xffffffffn),v=hi&0x7fffffff;
  if(mem.get(0xb2081)!==lo||mem.get(0xb2080)!==hi||z.R[0]!==v)throw Error("transition");
  comparisons+=3;steps++;return {state,v};
 }
 for(let seed of [0,1,2,3,7,0x7fffffff,0x80000000,0xffffffff,0x12345678]){
  let mem=new Map(d),state=init(mem,seed);
  for(let j=0;j<20;j++)state=step(mem,state).state;
  let next=seed;
  for(let j=0;j<20;j++){next=step(mem,init(mem,next)).v;reseedSteps++;}
 }
 return {steps,seeds,reseedSteps,comparisons,max:0};
}

const b=readFileSync(process.argv[2]);
if(createHash('sha1').update('blob '+b.length+'\0').update(b).digest('hex')!=='8eaf2addc9f3caf84e311ba364ee6e7546ccd4e6')throw Error('wrong blob');
console.log(JSON.stringify(verifyRng(b,visaWindow,verifyReverb),null,2));
