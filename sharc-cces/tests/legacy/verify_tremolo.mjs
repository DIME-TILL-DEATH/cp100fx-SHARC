// Tremolo original restricted windows; synthetic caller, libm calls abstracted.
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


function verifyTremolo(b,run,parse){
 const {m,d,U,F}=parse(b,run),f=Math.fround;let count=0,max=0,steps=[9999,0],fixtures=[];
 const near=(a,b,label)=>{let e=Math.abs(a-b);max=Math.max(e,max);if(!(e<=1e-7))throw Error(label+" actual="+a+" expected="+b)};
 const half=p=>{let q=f(p+.5);return q>1?f(q-1):q};
 const smooth=(x,t)=>x<t?f(x+f(.01)):x>t?Math.max(0,f(x-f(.01))):x;
 const bt=({pc,old,nr,flags})=>{if(m[pc]!==0x023e||m[pc+1]!==0x0032)throw Error("BTGL");let z=m[pc+2],dest=z>>4&15,src=z&15;nr[dest]=old[src]^(1<<(z>>8));flags.sz=nr[dest]===0;flags.sv=false;return 3};
 const div=({pc,old,nr})=>{if(m[pc]!==0x07be||m[pc+1]!==0x04ff||m[pc+3]!==0x018b||m[pc+4]!==0x0240||m[pc+5]!==0x0188||m[pc+6]!==0x18d2)throw Error("division delay slots");let den=f(F(old[13])+Math.abs(F(old[4])));nr[2]=U(Math.abs(F(old[4])));nr[8]=U(den);nr[0]=U(F(old[4])/den);return 7};
 const pow=({pc,old,nr})=>{if(m[pc]!==0x1804||m[pc+1]!==0x12||m[pc+2]!==0x4bc1)throw Error("pow");nr[0]=U(Math.pow(F(old[4]),F(old[8])));return 7};
 const end=0x12d80e,exit=({pc})=>{if(m[pc]!==0x9c08)throw Error("epilogue");return end-pc};
 const ov={[0x12d676]:bt,[0x12d67f]:bt,[0x12d7de]:div,[0x12d7f9]:div,[0x12d74f]:pow,[0x12d761]:pow,[0x12d77b]:pow,[0x12d78b]:pow,[0x12d6d2]:exit,[0x12d6f6]:exit,[0x12d727]:exit};
 for(let type=0;type<3;type++)for(let seed=0;seed<12;seed++)for(let stereo of [0,1])for(let enabled of [0,1]){
  let mem=new Map(d),p0=f([.3,0,.49999,.99999,1,.75,.2,.9,.5,0,.4,.7][seed]),step=f(seed>=8?0:.0001),depth=f([.9,0,1.5,.4,.2,1.5,.7,.5,1.5,.9,1,1.2][seed]),mod=f([.3,0,.5,.7,1,.499,.501,.8,.2,.4,.9,.6][seed]),shape=f([.4,.0005,20.0005,.1,3,.01,1,.003,.5,4,.02,.9][seed]),thr=f([.4,.1,.5,.9,.5,.8,.2,.1,.5,0,.4,.7][seed]),ga=f([.8,0,.005,1.5,.595,.6,.605,1,1.495,1.505,.1,.9][seed]),gb=f([.9,.005,0,1,.605,.6,.595,1.5,1.505,1.495,.9,.1][seed]);
  for(let [a,x] of [[0xe4be9,p0],[0xe4bdc,step],[0xe4bdf,ga],[0xe4be0,gb],[0xe4bdd,1],[0xe4bde,1],[0xe4bec,.2],[0xe4bed,.3],[0xe4bee,depth],[0xe4be1,shape],[0xe4bf1,mod],[0xe4bf2,thr]])mem.set(a,U(x));
  for(let [a,x] of [[0xe4bef,stereo],[0xe4bf0,type],[0xb790b,enabled],[0xb7b03,0]])mem.set(a,x);
  mem.set(0xffffff,0x123456);
  let p=f(p0+step);if(p>1)p=0;let q=half(p);
  const sine=t=>{let i=Math.trunc(f(t*65535)),v=f(Math.sin(i*2*Math.PI/65535));mem.set(0x69002a+i,U(v));return f(f(1+f(f(1+shape)*f(v/f(shape+Math.abs(v)))))*.5)};
  let wa,wb,threshold=thr;
  if(type===0){wa=sine(p);wb=sine(q)}
  else if(type===1){wa=+(p>=thr);wb=+(q>=thr)}
  else{threshold=mod<.5?f(1-f(mod*1.5)):f(1-f(f(mod-.5)*1.5));wa=f(Math.pow(mod<.5?f(1-p):p,threshold));wb=f(Math.pow(mod<.5?f(1-q):q,threshold))}
  let ta=f(1.5-f(depth*wa)),tb=f(1.5-f(depth*wb)),effectiveB=enabled&&!stereo?ta:tb;
  let result=run(m,mem,0x12d60a,end,{},[0,0],end,ov);
  for(let [a,v,label] of [[0xe4be9,p,"phase A"],[0xe4bea,q,"phase B"],[0xe4bec,wa,"wave A"],[0xe4bed,wb,"wave B"],[0xe4bf2,threshold,"threshold"],[0xe4bdd,ta,"target A"],[0xe4bde,effectiveB,"target B"],[0xe4bdf,enabled?smooth(ga,ta):1,"gain A"],[0xe4be0,enabled?smooth(gb,effectiveB):1,"gain B"]])near(F(mem.get(a)),v,`${type}/${seed}/${stereo}/${enabled} ${label}`);
  if(seed===0&&stereo&&enabled)fixtures.push({type,wa,wb,ta,tb,ga:F(mem.get(0xe4bdf)),gb:F(mem.get(0xe4be0)),threshold});
  steps=[Math.min(steps[0],result.steps),Math.max(steps[1],result.steps)];count++;
 }
 return {count,checks:count*9,max,steps,fixtures};
}
const b=readFileSync(process.argv[2]);
if(createHash('sha1').update('blob '+b.length+'\0').update(b).digest('hex')!=='8eaf2addc9f3caf84e311ba364ee6e7546ccd4e6')throw Error('wrong blob');
console.log(JSON.stringify(verifyTremolo(b,visaWindow,verifyReverb),null,2));
