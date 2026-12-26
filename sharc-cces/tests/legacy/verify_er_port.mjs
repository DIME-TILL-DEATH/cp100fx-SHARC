// Early Reflections wrapper and routing, bounded MONO instruction windows.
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

function verifyERPort(b,run,parse){
 const {m,d,U,F}=parse(b,run),f=Math.fround;let mixCases=0,wrapperCases=0,sendCases=0,gateCases=0,max=0;
 const near=(a,b,label)=>{let e=Math.abs(a-b);max=Math.max(e,max);if(!(e<=1e-7))throw Error(label+" "+a+" "+b)};
 for(let en of [0,1])for(let mix of [0,63,64,127])for(let flag of [0,1])for(let initial of [.42,1]){
  let mem=new Map(d);const raw=[.31,-.27,.12,-.15,initial].map(f);for(let [a,x] of [[0xb7e06,raw[0]],[0xb7e07,raw[1]],[0xb7dfe,raw[2]],[0xb78d8,raw[4]]])mem.set(a,U(x));mem.set(0xb7909,en);mem.set(0xb7965,mix);mem.set(0xb78d7,flag);
  run(m,mem,0x126465,0x1264ab,{0:U(raw[3]),14:127,15:64},[0,0],0x12677e);
  let dry=en?Math.min(1,((127-mix)/64)**2):1;
  near(F(mem.get(0xbbe83)),dry,"dry");near(F(mem.get(0xb7e06)),f(f(raw[0]*dry)+raw[2]),"mix A");near(F(mem.get(0xb7e07)),f(f(raw[1]*dry)+raw[3]),"mix B");
  near(F(mem.get(0xb78d8)),flag&&raw[4]<1?f(raw[4]+f(.0001)):raw[4],"ramp");mixCases++;
 }
 for(let rv of [0,1])for(let parity of [0,1])for(let values of [[.31,-.27,.12,-.15],[.3,.4,0,.5],[.4,.3,-.25,0]]){
  let mem=new Map(d);const [a,b,l,r]=values.map(f),ad=rv?0xbd7ec:0xbd7eb,bd=rv?0xbd7ef:0xbd7ee;
  for(let [addr,x] of [[0xb7e06,a],[0xb7e07,b],[0xb7dfc,l],[0xb7dfd,r],[ad,9],[bd,8],[0xbd7f1,.1],[0xbd7f2,.1]])mem.set(addr,U(x));mem.set(0xb78e5,parity);
  run(m,mem,rv?0x1264ab:0x126412,rv?0x1264d0:0x126434,{38:1},[0,0]);
  near(F(mem.get(ad)),parity?9:f(f(a+l)+r),"send A");near(F(mem.get(bd)),parity?8:f(f(b+l)+r),"send B");sendCases++;
 }
 for(let en of [0,1])for(let ramp of [0,.005,.01,.5,1]){
  let mem=new Map(d);for(let [a,x] of [[0xbbe81,.31],[0xbbe82,-.27],[0xbbe84,.65],[0xbbe85,ramp]])mem.set(a,U(x));mem.set(0xb7909,en);mem.set(0xffffff,0x123456);
  const end=0x12797e,exit=({pc})=>{if(m[pc]!==0x9c08)throw Error("epilogue");return end-pc};
  run(m,mem,0x127927,end,{21:0x1001000,19:0x1001001},[0,0],end,{[0x12795b]:exit,[0x127977]:exit});
  near(F(mem.get(0x1001000)),f(f(f(.31)*f(.65))*f(ramp)),"wrapper A");near(F(mem.get(0x1001001)),f(f(f(-.27)*f(.65))*f(ramp)),"wrapper B");
  let a=f(ramp);a=en?(a<1?f(a+f(.001)):a):Math.max(0,a>0?f(a-f(.01)):a);
  near(F(mem.get(0xbbe85)),a,"wrapper ramp");wrapperCases++;
 }
 for(let en of [0,1]){
  let mem=new Map(d);for(let [a,x] of [[0xbd7ea,.21],[0xbd7ed,-.13],[0xbd7eb,.31],[0xbd7ee,-.27]])mem.set(a,U(x));mem.set(0xb7909,en);let called=0;
  let call=({pc,old})=>{if(m[pc]!==0x1804||m[pc+2]!==0x790d||old[4]!==0xbd7eb||old[8]!==0xbd7ee)throw Error("ER ABI");called++;mem.set(0xbd7eb,U(.55));mem.set(0xbd7ee,U(-.44));return 7};
  // SPDIF-only FIX BY31; abstraction for unrelated integer output, no SPDIF parity claim.
  const fix=({pc,old,nr})=>{let i=pc===0x12aa7e?1:0;if(m[pc]!==0x018d||m[pc+1]!== (i?0x911c:0x900c))throw Error("FIX opcode");nr[i]=Math.round(F(old[i])*2**(old[12]|0));return 2};
  run(m,mem,0x12aa6b,0x12aa9a,{},[0,0],0x12aacd,{[0x12aabe]:call,[0x12aa7e]:fix,[0x12aa80]:fix});
  if(called!==en)throw Error("ER gating");near(F(mem.get(0xbd7f1)),en?f(.55):0,"publish A");near(F(mem.get(0xbd7f4)),en?f(-.44):0,"publish B");gateCases++;
 }
 return {mixCases,wrapperCases,sendCases,gateCases,max};
}
const b=readFileSync(process.argv[2]);
if(createHash('sha1').update('blob '+b.length+'\0').update(b).digest('hex')!=='8eaf2addc9f3caf84e311ba364ee6e7546ccd4e6')throw Error('wrong blob');
console.log(JSON.stringify(verifyERPort(b,visaWindow,verifyReverb),null,2));
