// Legacy FIR software exchange, ordinary PA/Cab route and PCM ingress.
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






function verifyFirExchange(b,run,parse){
 const {m,d,U,F}=parse(b,run),f=Math.fround;let count=0,checks=0,max=0;
 for(let seed=0;seed<8;seed++){
  const mem=new Map(d),ringA=Float32Array.from({length:4119},(_,i)=>Math.sin(i*.07+seed)*.4),ringC=Float32Array.from({length:4119},(_,i)=>Math.cos(i*.02+seed)*.3),ringB=Float32Array.from({length:1047},(_,i)=>Math.sin(i*.03-seed)*.2);
  ringA.forEach((v,i)=>mem.set(0xe0040+i,U(v)));ringC.forEach((v,i)=>mem.set(0xe2070+i,U(v)));ringB.forEach((v,i)=>mem.set(0xe40a0+i,U(v)));
  let ca=[0,4118,4115,4096,23,1000,4119-24,2048][seed],cb=[0,1046,1043,1024,23,100,1047-24,512][seed],vol=f([0,.1,.8,1,.5,.75,1,1][seed]);
  const out=[],amp=[];
  for(let i=0;i<24;i++){
   let caIn=f(Math.sin(i*.071+seed)),ampIn=f(Math.cos(i*.093+seed)),a=f(.3-i*.001),c=f(-.2+i*.013),bb=f(.5-i*.023);
   for(let [ad,v] of [[0xb7b40,ampIn],[0xb7b28,caIn],[0xe1058,a],[0xe3088,c],[0xe44b8,bb],[0xb7b70,0],[0xb7b58,0]])mem.set(ad+i,U(v));
   out.push(f(f(f(a+c)*.5)*vol));amp.push(bb);
  }
  mem.set(0xb78d3,ca);mem.set(0xb78d4,cb);mem.set(0xb7b0c,U(vol));
  for(let i=0;i<24;i++){ringC[ca]=ringA[ca];ringA[ca]=F(mem.get(0xb7b28+i));ringB[cb]=F(mem.get(0xb7b40+i));ca=(ca+1)%4119;cb=(cb+1)%1047;}
  run(m,mem,0x12602e,0x126090,{16:0xb7b40,17:0xb7b28,37:0,38:1,39:0xffffffff,45:0,46:1,47:0xffffffff},[0,0],0x126090);
  for(let [ad,arr] of [[0xe0040,ringA],[0xe2070,ringC],[0xe40a0,ringB],[0xb7b70,out],[0xb7b58,amp]])for(let i=0;i<arr.length;i++){
   let e=Math.abs(F(mem.get(ad+i))-arr[i]);if(e!==0)throw Error("exchange "+seed+" "+(ad+i).toString(16));max=Math.max(e,max);checks++;
  }
  if(mem.get(0xb78d3)!==ca||mem.get(0xb78d4)!==cb)throw Error("cursor");checks+=2;count++;
 }
 return {count,checks,max};
}
function verifyAmpCabRoute(b,run,parse){
 const {m,d,U,F}=parse(b,run),f=Math.fround;let count=0,checks=0,max=0;
 const ov={0x126815:({pc,old,nr})=>{if(m[pc]!==0x07be||m[pc+3]!==0x0f01||m[pc+6]!==0x0188||m[pc+7]!==0x1821)throw Error("amp divide");let k=F(m[pc+4]*65536+m[pc+5]);let den=f(F(old[2])+k);nr[1]=U(k);nr[8]=U(den);nr[0]=U(F(old[4])/den);return 8}};
 for(let on of [0,1])for(let flat of [0,1])for(let cabOn of [0,1])for(let wet of [0,1])for(let x0 of [-1,-.2,0,.1,.2,1]){
  const mem=new Map(d),x=f(x0),master=f(1.3),level=f(.7),comp=f(.8),paRet=f(.31),cabRet=f(.67),paHold=f(.12),cabHold=f(-.15);
  for(let [ad,v] of [[0xb7b08,master],[0xb7b09,level],[0xb7b0b,comp],[0xb7df4,paRet],[0xb7df3,cabRet],[0xb7e02,paHold],[0xb7e03,cabHold],[0xb7b0e,.7],[0xfffffe,x]])mem.set(ad,U(v));
  mem.set(0xb7902,on);mem.set(0xb78d6,flat);mem.set(0xb7903,cabOn);mem.set(0xb78ef,wet);mem.set(0xb78d2,0);mem.set(0xffffff,0x123456);
  let u=f(x*master),a=Math.abs(u),y;
  if(a<F(0x3e25aee6))y=f(a*F(0x40896964));
  else {let z=f(a-F(0x3de147ae));y=f(f(F(0x3f4f5c29)*f(z/f(Math.abs(z)+F(0x3d072b02))))+F(0x3e4ccccd))}
  if(u<0)y=-y;
  let stage=f(f(y*level)*comp),after=on?(flat?stage:paRet):x,cabStage=cabOn?after:cabHold,output=cabOn&&wet?cabRet:after;
  run(m,mem,0x1261ce,0x126238,{2:U(x)},[0,0],0x126829,ov);
  for(let [ad,v] of [[0xb7e02,on?stage:paHold],[0xb7e03,cabStage],[0xfffffe,output]]){
   let e=Math.abs(F(mem.get(ad))-v);if(e>1e-7)throw Error(JSON.stringify({on,flat,cabOn,wet,x,ad:ad.toString(16),actual:F(mem.get(ad)),v,e}));max=Math.max(e,max);checks++;
  }
  count++;
 }
 return {count,checks,max};
}
function verifyPcm24(b,run,parse){
 const {m,d,U,F}=parse(b,run),f=Math.fround;let count=0,max=0;
 const ov={0x125e46:({pc,old,nr,flags})=>{if(m[pc]!==0x023e||m[pc+1]!==0x7801||m[pc+2]!==0xf822)throw Error("ASHIFT");nr[2]=old[2]>>8;flags.sz=nr[2]===0;flags.sv=false;return 3}};
 for(let pcm of [-8388608,-8388607,-1234567,-1,0,1,1234567,8388606,8388607])for(let ignored of [0,1,255]){
  let mem=new Map(d);mem.set(0x1004,((pcm<<8)|ignored)>>>0);
  run(m,mem,0x125e43,0x125e4c,{8:0x33ff8cf1,20:0x1000000,38:1},[0,0],0x125e4c,ov);
  let expected=f(f(pcm)*F(0x33ff8cf1)),actual=F(mem.get(0x1000000)),e=Math.abs(actual-expected);if(e!==0)throw Error("PCM "+pcm+" "+actual);count++;max=Math.max(e,max);
 }
 return {count,max};
}
const b=readFileSync(process.argv[2]);
if(createHash('sha1').update('blob '+b.length+'\0').update(b).digest('hex')!=='8eaf2addc9f3caf84e311ba364ee6e7546ccd4e6')throw Error('wrong blob');
console.log(JSON.stringify({exchange:verifyFirExchange(b,visaWindow,verifyReverb),route:verifyAmpCabRoute(b,visaWindow,verifyReverb),pcm:verifyPcm24(b,visaWindow,verifyReverb)},null,2));
