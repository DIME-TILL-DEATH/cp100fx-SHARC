// Default control geometry and gain windows; math library calls explicitly abstracted.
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

function verifyControls(b,run,parse){
 const {m,d,U,F}=parse(b,run),f=Math.fround;
 let sizes=0,lengths=0,gains=0,maxGain=0,damp=0,maxDamp=0;
 const roundLen=x=>Math.trunc(f(x+.5));
 for(let v of [0,1,16,63,64,100,126,127]){
  const sz=Math.trunc(24+80*Math.sqrt(v/127)),exp=(sz-64)/64*(sz>64?2:1),scale=f(Math.pow(10,exp));
  let mem=new Map(d);const q=run(m,mem,0x12ac88,0x12aca0,{4:sz},[0,0]);
  if(F(mem.get(0x80a2ed))!==exp||mem.get(0x80a2e6)!==sz)throw Error('size exponent '+v);sizes++;
  for(let a=0xc00cc;a<=0xc012b;a++)mem.set(a,0xdeadbeef);mem.set(0x80a2ed,U(scale));
  run(m,mem,0x12abd4,0x12ac64,{0:1116,1:U(.5),20:0x782671,52:8,68:0x782670,45:0,46:1,47:0xffffffff,36:0},[0,0]);
  let cb=[1116,1188,1277,1356,1422,1491,1557,1617],ap=[225,341,441,556];
  for(let i=0;i<24;i++){
   let k=i<16?i%8:(i-16)%4,n=(i<16?cb:ap)[k];
   let x=f(n*scale);if((i>8&&i<16)||(i>20))x=f(x+23);x=f(x*.5);
   if(i<16)x=Math.max(10,x);let e=roundLen(x);
   if(mem.get(0xc00fc+i)!==e||mem.get(0xc0114+i)!==0)throw Error(JSON.stringify({v,i,e,a:mem.get(0xc00fc+i)}));lengths++;
   if(i<16&&(mem.get(0xc00dc+i)!==0||mem.get(0xc00ec+i)!==Math.trunc(f(e*f(.2)))))throw Error('init state '+v+' '+i);
  }
  for(let time of [0,64,127]){
   let t=f(f(Math.pow(60,time/127))-f(.97));
   // Known math call sites abstracted with standard float32 div/exp.
   const div1=({pc,old,nr,read,comp})=>{if(m[pc+3]!==0x5dbf||m[pc+4]!==0x0102||m[pc+5]!==0x18e0||m[pc+6]!==0xca42)throw Error('div1 ABI');let len=read(old[30]);nr[30]=old[30]+old[46];nr[2]=len;nr[8]=old[14];nr[4]=U(len);nr[0]=U(F(nr[4])/F(nr[8]));return 7};
   const div2=({pc,old,nr})=>{if(m[pc+3]!==0x70ff||m[pc+4]!==0x8413||m[pc+5]!==0x04d0||m[pc+6]!==1)throw Error('div2 ABI');nr[4]=U(F(old[13])*F(old[0]));nr[8]=old[15];nr[0]=U(F(nr[4])/F(nr[8]));return 7};
   const ex=({pc,old,nr})=>{if(m[pc+3]!==0x5ffe||m[pc+4]!==0x8102||m[pc+5]!==0x1400||m[pc+6]!==0x9fc0)throw Error('exp ABI');nr[4]=old[0];nr[0]=U(Math.exp(F(old[0])));return 9};
   mem.set(0xffffff,0x123456);run(m,mem,0x12ab2c,0x12ab53,{0:U(Math.log(.001)),15:U(t),30:0xc00fc,46:1,45:0,23:0x1000000},[0,0],0x12ab53,{[0x12ab36]:div1,[0x12ab3d]:div2,[0x12ab44]:ex});
   for(let i=0;i<16;i++){let e=-Math.exp(Math.log(.001)*(mem.get(0xc00fc+i)/24000)/t),a=F(mem.get(0xc00cc+i)),err=Math.abs(e-a);maxGain=Math.max(maxGain,err);if(err>2e-6)throw Error('gain '+v+' '+time+' '+i+' '+a+' '+e);gains++}
  }
 }
 // Normalized damping residual correction. MANT result unused, assume no AV
 // on finite positive normalized inputs; skip epilogue stack ops.
 for(let v of [65,66,100,115,127]){
  let mem=new Map(d);run(m,mem,0x12ab87,0x12aba5,{1:v,12:U(F(0x3c7f99c3))},[0,0],0x12aba5,{[0x12ab92]:({flags})=>{flags.av=false;return 2},[0x12ab9f]:()=>3});
  let e=(v-64)/64.1,err=Math.abs(F(mem.get(0x80a2ee))-e);maxDamp=Math.max(maxDamp,err);if(err>2e-6)throw Error('damping '+v);damp++;
 }
 return {sizes,lengths,gains,maxGain,damp,maxDamp};
}
const b=readFileSync(process.argv[2]);
if(createHash('sha1').update('blob '+b.length+'\0').update(b).digest('hex')!=='8eaf2addc9f3caf84e311ba364ee6e7546ccd4e6')throw Error('wrong blob');
console.log(JSON.stringify(verifyControls(b,visaWindow,verifyReverb),null,2));
