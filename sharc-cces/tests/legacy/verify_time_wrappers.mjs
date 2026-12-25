// Time-effect wrappers: restricted original instruction comparisons.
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


function verifyWrappers(b,run,parse){
 const {m,d,U,F}=parse(b,run),f=Math.fround;
 let counts={phase:0,delay:0,reverb:0,offset:0},max=0;
 const eq=(x,y,label)=>{let e=Math.abs(x-y);max=Math.max(e,max);if(e>1e-7)throw Error(label+' '+x+' != '+y)};
 const set=(mem,pairs)=>pairs.forEach(([a,x])=>mem.set(a,U(x)));
 const clearDelay=({pc,old,events})=>{if(m[pc+3]!==0x5ffe||m[pc+4]!==0x8102||m[pc+5]!==0x18f0||old[4]!==0x77264c||old[12]!==65536||old[15]!==0)throw Error('clear ABI');events.push(['clear',pc]);return 9};
 const clearRv=({pc,events})=>{if(m[pc+3]!==0x9ff2||m[pc+4]!==0x9fc0)throw Error('clear ABI');events.push(['clear',pc]);return 7};
 const ends={0x1271cb:clearDelay,0x12afc4:clearRv,0x12b004:clearRv,0x12b064:clearRv};
 const up=(x,t)=>x<1?f(x+t):x,down=(x,t)=>x>0?f(x-t):x;
 for(let hold of [0,1])for(let [p,step,w,width] of [[0,0,0,0],[.31,.0001,65519,510],[1,0,239,510],[.99999,.00021,100,255]]){
  let mem=new Map(d);p=f(p);step=f(step);width=f(width);let phase=f(p+step);if(phase>1)phase=0;
  let idx=Math.trunc(f(phase*65535)),tab=f(.5*(1+Math.sin(f(idx*F(0x38c910a4)))));let pos=f(w+f(width*tab)),i=Math.trunc(pos),frac=f(pos-i);
  set(mem,[[0x782655,p],[0x772634,step],[0x772633,width],[0x1001000,.123],[0x66002a+idx,tab]]);mem.set(0x782653,w);mem.set(0x782661,hold);
  let q=run(m,mem,0x1270d4,hold?0x127135:0x1271d7,{20:0x1001000},[0,0],0x1271d7);
  eq(F(mem.get(0x782655)),phase,'phase');eq(F(mem.get(0x782663)),pos,'position');eq(F(mem.get(0x782662)),frac,'fraction');if(mem.get(0x782664)!==i||q.R[6]!==i)throw Error('index');counts.phase++;
 }
 for(let en of [0,1])for(let tailOff of [0,1])for(let [a,t] of [[0,0],[.005,.005],[.01,.01],[.015,.02],[.5,.5],[1,1]]){
  let mem=new Map(d);a=f(a);t=f(t);set(mem,[[0x78264c,.4],[0x78264d,-.3],[0x78265f,.7],[0x77263a,t],[0x77262f,a]]);mem.set(0xb7905,en);mem.set(0x772639,tailOff);
  let q=run(m,mem,0x127135,0x12716a,{20:0x1001000,19:0x1001001,10:U(1),21:0},[0,0],0x1271d7,ends);
  eq(F(mem.get(0x1001000)),f(f(f(.4)*f(.7))*t),'Delay output A');eq(F(mem.get(0x1001001)),f(f(f(-.3)*f(.7))*t),'Delay output B');
  let clear=false;if(en){a=up(a,f(.001));t=1}else{a=down(a,f(.01));if(a<0){a=0;clear=!!tailOff}if(tailOff)t=Math.max(0,down(t,f(.01)))}
  eq(F(mem.get(0x77262f)),a,'Delay input fade');eq(F(mem.get(0x77263a)),t,'Delay tail fade');if(q.events.length!==+clear)throw Error('Delay clear');counts.delay++;
 }
 for(let mode of [0,1,2,3,4])for(let [a,t,w] of [[0,.5,0],[.005,.005,.00025],[.01,.01,.0005],[.5,.5,.5],[1,1,1]])for(let en of [0,1]){
  let mem=new Map(d);a=f(a);t=f(t);w=f(w);let step=f(.0005),tailOff=1,latch=mode===4?1:0;
  set(mem,[[0xc00c8,.4],[0xc00c9,-.3],[0x80a2f2,.7],[0x782666,a],[0x78266b,t],[0x78266c,w],[0x78266d,step]]);mem.set(0xb7911,mode?1:0);mem.set(0xb790a,en);mem.set(0x78266a,tailOff);mem.set(0x78266e,mode>=2?1:0);mem.set(0x80a2f4,mode>=3?1:0);mem.set(0x80a2f3,latch);
  let q=run(m,mem,0x12af03,0x12af5e,{18:0x1001000,19:0x1001001,38:1},[0,0],0x12b08a,ends);
  eq(F(mem.get(0x1001000)),f(f(f(f(.4)*f(.7))*t)*w),'RV output A');eq(F(mem.get(0x1001001)),f(f(f(f(-.3)*f(.7))*t)*w),'RV output B');
  let clear=false;
  if(mode===0){w=up(w,f(.001));if(en){a=up(a,f(.001));t=1}else{a=down(a,f(.01));if(a<0){a=0;clear=true}t=Math.max(0,down(t,f(.01)))}}
  if(mode===1){a=up(a,f(.01));t=1;w=down(w,step);if(w<0){w=0;clear=true}}
  if(mode===2){a=down(a,f(.01));if(a<0)a=f(.01);w=up(w,f(.01))}
  if(mode===3){w=down(w,step);if(w<0){w=0;latch=1;clear=true}}
  if(mode===4){w=up(w,f(.01));a=up(a,f(.01))}
  eq(F(mem.get(0x782666)),a,'RV input '+mode);eq(F(mem.get(0x78266b)),t,'RV tail '+mode);eq(F(mem.get(0x78266c)),w,'RV wet '+mode);
  if(mem.get(0x80a2f3)!==latch||q.events.length!==+clear)throw Error('RV clear '+mode+' '+q.events+' latch '+mem.get(0x80a2f3));counts.reverb++;
 }
 // Compensated normalization in the offset setter; finite nonnegative
 // MANT result unused, AV assumed clear. Skip stack restore, check conversion.
 for(let N of [24,240,40000,65520])for(let v of [0,1,63,64,126,127]){
  let mem=new Map(d);mem.set(0x772631,N);mem.set(0x782665,v);mem.set(0xffffff,0x123456);
  run(m,mem,0x1274e1,0x127513,{2:v,23:0x1000000},[0,0],0x127513,{[0x1274e7]:()=>3,[0x1274ee]:()=>3,[0x1274f9]:({flags})=>{flags.av=false;return 2}});
  // For valid small integers, unsigned bias branches are never selected.
  let inv=F(0x3c010204),q=f(N*inv);q=f(q-f(f(f(q*127)-N)*inv));let e=Math.trunc(f(v*q));
  if(mem.get(0x772632)!==e)throw Error('offset '+N+' '+v+' '+mem.get(0x772632)+' '+e);counts.offset++;
 }
 return {counts,max};
}
const b=readFileSync(process.argv[2]);
if(createHash('sha1').update('blob '+b.length+'\0').update(b).digest('hex')!=='8eaf2addc9f3caf84e311ba364ee6e7546ccd4e6')throw Error('wrong blob');
console.log(JSON.stringify(verifyWrappers(b,visaWindow,verifyReverb),null,2));
