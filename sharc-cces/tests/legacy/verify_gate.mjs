// Restricted Gate state window, pinned MONO LDR.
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



function verifyGate(b,run,parse){
 const {m,d,U,F}=parse(b,run),f=Math.fround;let count=0,max=0,negative=0,steps=[999,0];
 const end=0x126f3f,ov={};
 for(let p of [0x126ea4,0x126eac,0x126eef])ov[p]=({pc,old,nr,flags})=>{if(m[pc]!==0x023e||m[pc+1]!==0x0032)throw Error("BTGL");let z=m[pc+2],dest=z>>4&15,src=z&15;nr[dest]=old[src]^(1<<(z>>8));flags.sz=nr[dest]===0;flags.sv=false;return 3};
 for(let p of [0x126ebe,0x126ee8,0x126f06,0x126f28,0x126f39])ov[p]=({pc,old,nr,mem})=>{
  if(m[pc]!==0x083f||m[pc+1]!==0x343f)throw Error("return");
  // Non-delayed return at EBE is followed by load at EC0? 083f343f
  // is delayed indirect JUMP in compiler epilogue; execute the two observed slots.
  if(p===0x126ee8||p===0x126f06||p===0x126f28){if(m[pc+2]!==0x1114||m[pc+3]!==0xb||m[pc+4]!==0x7e51)throw Error("state slot");mem.set(0xb7e51,old[20]);}
  if(p===0x126f39||p===0x126ebe){if(m[pc+2]!==0x1000||m[pc+3]!==0xb||m[pc+4]!==0x7e4c)throw Error("gain slot");nr[0]=mem.get(0xb7e4c);}
  return end-pc;
 };
 for(let mode=0;mode<=4;mode++)for(let env of [0,.15,.3])for(let x of [-.4,-.15,0,.1,.15,.3])for(let gain of [0,.005,.02,.025,.5,.99,.995,1]){
  const mem=new Map(d);let a=f(env),g=f(gain),t=f(.15),att=f(.01),dec=f(.02),state=mode,xx=f(x);
  for(let [ad,v] of [[0xb7e4a,a],[0xb7e4b,t],[0xb7e4c,g],[0xb7e4d,att],[0xb7e4f,dec]])mem.set(ad,U(v));mem.set(0xb7e51,state);mem.set(0xffffff,0x123456);
  a=Math.abs(xx)>a?Math.abs(xx):0;
  if(state===1){if(a>=t)state=2;}
  else if(state===2){g=f(g+att);if(g>=1){g=1;state=3}}
  else if(state===3){if(a<t)state=4}
  else if(state===4){g=f(g-dec);if(a>=t)state=2;else if(g<=0){g=0;state=1}}
  let q=run(m,mem,0x126e83,end,{4:U(xx)},[0,0],end,ov);
  let e=Math.max(Math.abs(F(mem.get(0xb7e4a))-a),Math.abs(F(mem.get(0xb7e4c))-g),Math.abs(F(q.R[0])-g));
  if(e!==0||mem.get(0xb7e51)!==state)throw Error(JSON.stringify({mode,env,x,gain,expected:[a,g,state],actual:[F(mem.get(0xb7e4a)),F(mem.get(0xb7e4c)),mem.get(0xb7e51),F(q.R[0])]}));
  count++;max=Math.max(e,max);negative+=+(g<0);steps=[Math.min(steps[0],q.steps),Math.max(steps[1],q.steps)];
 }
 return {count,checks:count*4,max,negative,steps};
}
function verifyCompressor(b,run,parse){
 const {m,d,U,F}=parse(b,run),f=Math.fround;let count=0,max=0,steps=[999,0],fixture;
 const log=({pc,old,nr})=>{if(m[pc]!==0x1804||m[pc+1]!==0x12||m[pc+2]!==0x4b34)throw Error("log call");nr[0]=U(Math.log(F(old[4])));return 7};
 const exp=({pc,old,nr})=>{if(m[pc]!==0x1804||m[pc+1]!==0x12||m[pc+2]!==0x4f93)throw Error("exp call");nr[0]=U(Math.exp(F(old[4])));return 7};
 const ov={[0x126d8b]:log,[0x126dc3]:exp,[0x126dd6]:({pc})=>{if(m[pc]!==0x9c08)throw Error("epilogue");return 0x126ddd-pc}};
 for(let x of [0,1e-25,.001,.1,.5,1,-.3])for(let old of [1e-25,0,.1,10,40])for(let th of [-24,-60])for(let slope0 of [0,.3,1]){
  let mem=new Map(d);const eps=f(1e-25),att=f(.9),rel=f(.99),slope=f(slope0),outGain=f(.8);
  for(let [a,v] of [[0xb7e0b,eps],[0xb7e0c,old],[0xb7e24,th],[0xb7e0d,slope],[0xb7e48,att],[0xb7e49,rel],[0xb7e2d,outGain]])mem.set(a,U(v));mem.set(0xffffff,0x123456);for(let i=0;i<32;i++)mem.set(0x1000000-i,0);
  let q=run(m,mem,0x126d83,0x126ddd,{4:U(x),14:0},[0,0],0x126ddd,ov);
  let db=f(f(Math.log(f(Math.abs(f(x))+eps)))*F(0x410af967)),target=f(Math.max(f(db-th),0)+eps),k=f(old)>=target?rel:att,env=f(target+f(k*f(f(old)-target))),reduction=f(f(env-eps)*f(slope-1)),result=f(f(x)*f(f(Math.exp(f(reduction*F(0x3debc8e3))))*outGain));
  let err=Math.max(Math.abs(F(q.R[0])-result),Math.abs(F(mem.get(0xb7e0c))-env));
  if(err>1e-7)throw Error(JSON.stringify({x,old,th,slope,result,actual:F(q.R[0]),env,actualEnv:F(mem.get(0xb7e0c)),err}));
  max=Math.max(max,err);count++;steps=[Math.min(steps[0],q.steps),Math.max(steps[1],q.steps)];
  if(x===.5&&old===10&&th===-24&&slope0===.3)fixture={output:F(q.R[0]),env:F(mem.get(0xb7e0c))};
 }
 return {count,checks:count*2,max,steps,fixture};
}
const b=readFileSync(process.argv[2]);
if(createHash('sha1').update('blob '+b.length+'\0').update(b).digest('hex')!=='8eaf2addc9f3caf84e311ba364ee6e7546ccd4e6')throw Error('wrong blob');
console.log(JSON.stringify({gate:verifyGate(b,visaWindow,verifyReverb),compressor:verifyCompressor(b,visaWindow,verifyReverb)},null,2));
