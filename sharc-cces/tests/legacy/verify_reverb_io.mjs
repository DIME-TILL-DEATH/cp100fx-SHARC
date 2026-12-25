// Original Reverb predelay and common phase/cursor windows.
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

function verifyIO(b,run,setupFactory){
 const {m,d,U,F}=setupFactory(b,run);
 const base=0x78268a,N=16384,input=0x1001000;
 let count=0,max=0;
 for(let cur of [0,1,17,16383])for(let delay of [0,1,129,16383,16384,16385])for(let gains of [[.7,.3],[1,1]]){
  let mem=new Map(d);const ring=new Float32Array(N);
  for(let i=0;i<N;i++){ring[i]=((i*17%251)-125)/1024;mem.set(base+i,U(ring[i]))}
  const x=F(U(.123)),[size,fade]=gains.map(Math.fround);mem.set(input,U(x));mem.set(0x78668a,cur);mem.set(0x78668b,delay);mem.set(0x782667,U(size));mem.set(0x782666,U(fade));mem.set(0x782669,0);
  let q=run(m,mem,0x12acea,0x12ad26,{18:input,8:0x1001010},[base,base+N]);
  ring[cur]=Math.fround(2*x);let expected=Math.fround(Math.fround(ring[(cur+delay)&16383]*size)*fade),actual=F(mem.get(0xc00ca));
  let err=Math.abs(actual-expected);max=Math.max(max,err);if(err>1e-7||F(q.R[4])!==actual||mem.get(0x78668a)!==((cur-1)&16383))throw Error(JSON.stringify({cur,delay,gains,actual,expected,ptr:mem.get(0x78668a)}));
  for(let i=0;i<N;i++)if(F(mem.get(base+i))!==ring[i])throw Error("predelay cell "+i);
  count++;
 }
 let phases=0;
 for(let cur of [0,1,196607])for(let phase of [0,.5,1.99999,2])for(let step of [0,.000031,.1]){
  let mem=new Map(d);mem.set(0xffffff,0x123456);mem.set(0x83a478,cur);mem.set(0x83a412,U(phase));mem.set(0xc012c,U(step));
  const q=run(m,mem,0x12b4cd,0x12b4f5);
  let p=Math.fround(Math.fround(phase)+Math.fround(step));if(p>2)p=0;
  if(F(mem.get(0x83a412))!==p||q.R[2]!==(cur?cur-1:196607))throw Error(JSON.stringify({cur,phase,step,p,actual:F(mem.get(0x83a412)),pos:q.R[2]}));
  if(m[0x12b4f7]!==0x1102||m[0x12b4f8]!==0x83||m[0x12b4f9]!==0xa478)throw Error("cursor store changed");
  phases++;
 }
 return {predelayCases:count,ringWords:count*N,maxOut:max,phaseCases:phases};
}
const b=readFileSync(process.argv[2]);
if(createHash('sha1').update('blob '+b.length+'\0').update(b).digest('hex')!=='8eaf2addc9f3caf84e311ba364ee6e7546ccd4e6')throw Error('wrong blob');
console.log(JSON.stringify(verifyIO(b,visaWindow,verifyReverb),null,2));
