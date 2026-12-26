// Preamp nonlinear window after six-section tone helper; pinned MONO LDR.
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





function verifyPreamp(b,run,parse){
 const {m,d,U,F}=parse(b,run),f=Math.fround;let count=0,max=0,steps=[999,0],fixtures=[];
 const div=({pc,old,nr})=>{
  if(m[pc]!==0x07be||m[pc+3]!==0x0f01||m[pc+6]!==0x0188||m[pc+7]!==0x1821)throw Error("preamp divide slots");
  let k=F(m[pc+4]*65536+m[pc+5]),den=f(F(old[2])+k);nr[1]=U(k);nr[8]=U(den);nr[0]=U(F(old[4])/den);return 8
 };
 const end=0x12689f;
 const ov={0x12685b:div,0x126888:div,0x126871:({pc})=>{if(m[pc]!==0x9d08)throw Error("stack");return 2},0x126873:({pc,old,mem})=>{if(m[pc]!==0x073e||m[pc+3]!==0x1102||m[pc+4]!==0xb||m[pc+5]!==0x7df5)throw Error("return slot");mem.set(0xb7df5,old[2]);return end-pc}};
 for(let x0 of [-4,-2,-1,-.8,-F(0x3f3631fa),-F(0x3f3631f9),-F(0x3f3631f8),-.7,-.3,-.001,0,.001,.1,F(0x3e5e2d61),F(0x3e5e2d62),F(0x3e5e2d63),.22,.5,1,2,4])for(let vol0 of [0,.5,.8,1]){
  const mem=new Map(d),x=f(x0),vol=f(vol0);mem.set(0xbd747,U(vol));mem.set(0xffffff,0x123456);
  let y=x;
  if(x>=F(0x3e5e2d62)){let t=f(x-F(0x3df5c28f));y=f(f(F(0x3f0a3d71)*f(t/f(Math.abs(t)+F(0x3cf5c28f))))-F(0x3e4821af))}
  else if(x<=-F(0x3f3631f9)){let t=f(-x-F(0x3f07ae14));y=f(-f(f(F(0x3f4ccccd)*f(t/f(Math.abs(t)+F(0x3dcccccd))))+F(0x3e4862f6)))}
  y=f(y*vol);
  let q=run(m,mem,0x126843,end,{0:U(x),15:0},[0,0],end,ov);
  let a=F(q.R[2]),tap=F(mem.get(0xb7df5)),e=Math.max(Math.abs(a-y),Math.abs(tap-y));
  if(e>1e-7)throw Error(JSON.stringify({x,vol,a,tap,y,e}));
  if(vol0===1&&[-2,-1,-.8,-.7,0,.1,.22,.5,1,2].includes(x0))fixtures.push([x,a]);
  count++;max=Math.max(e,max);steps=[Math.min(steps[0],q.steps),Math.max(steps[1],q.steps)];
 }
 return {count,checks:count*2,max,steps,fixtures};
}
function verifyAmpBanks(b,run,parse){
 const {m,d,U,F}=parse(b,run);let count=0,words=0,scaledWords=0;
 for(let type=0;type<23;type++){
  let mem=new Map(d);mem.set(0xffffff,0x123456);for(let i=0;i<1024;i++)mem.set(0xe44d0+i,U(.123));
  let start=d.get(0xe0029+type);
  if(type===8){
   run(m,mem,start,start+5,{38:1},[0,0],start+5);
   if(mem.get(0xb78d6)!==1)throw Error("flat flag");for(let i=0;i<1024;i++)if(mem.get(0xe44d0+i)!==U(.123))throw Error("flat copy");count++;words+=1024;continue;
  }
  let bank=0xb20d0+(type-(type>8?1:0))*1024,scaled=type===2||type===3,a=scaled?start+9:type===0?start:start+6,end=scaled?start+23:a+9;
  run(m,mem,a,end,scaled?{20:bank,21:0xe44d0,1:U(1.5)}:{21:bank,20:0xe44d0},[0,0],end);
  for(let i=0;i<1024;i++){let expected=scaled?U(F(d.get(bank+i))*1.5):d.get(bank+i);if(mem.get(0xe44d0+i)!==expected)throw Error("bank "+type+" "+i);words++;scaledWords+=+scaled;}
  count++;
 }
 return {count,words,scaledWords};
}
const b=readFileSync(process.argv[2]);
if(createHash('sha1').update('blob '+b.length+'\0').update(b).digest('hex')!=='8eaf2addc9f3caf84e311ba364ee6e7546ccd4e6')throw Error('wrong blob');
console.log(JSON.stringify({preamp:verifyPreamp(b,visaWindow,verifyReverb),ampBanks:verifyAmpBanks(b,visaWindow,verifyReverb)},null,2));
