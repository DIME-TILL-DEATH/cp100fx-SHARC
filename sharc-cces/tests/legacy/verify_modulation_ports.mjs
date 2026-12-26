// FL/PH restricted sample windows, explicit synthetic caller registers and LFO table.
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

function verifyModulation(b,run,parse){
 const {m,d,U,F}=parse(b,run),f=Math.fround;let max=0,front=0,fl=0,ph=0,flSteps=[Infinity,0],phSteps=[Infinity,0];
 const near=(a,b,label)=>{let e=Math.abs(a-b);max=Math.max(e,max);if(!(e<=1e-7))throw Error(label+" "+a+" "+b)};
 const fext=({pc,old,nr,flags})=>{let y=m[pc+1],z=m[pc+2],len=((y>>>11&15)<<2)|(z>>>14),pos=z>>>8&63,dst=z>>>4&15,src=z&15;if(y!==0x1010||len!==11)throw Error("FEXT");nr[dst]=(old[src]>>>pos)&(2**len-1);flags.sz=nr[dst]===0;flags.sv=false;return 3};
 const rampNext=(r,en)=>en?(r<1?f(r+f(.01)):r):Math.max(0,r>0?f(r-f(.01)):r);
 for(let isPh of [false,true])for(let phase of [.31,.99999,1]){
  let mem=new Map(d);const raw=f(.23),hx=f(-.17),hy=f(.09),step=f(.0001),hp=[.8,-.8,.6].map(f);
  const co=isPh?0xc00c4:0xc0072,hs=isPh?0xe48f4:0xbd6f2,ps=isPh?0xe48d0:0xbcedc,ss=isPh?0xe48d4:0xbcedd;
  hp.forEach((v,i)=>mem.set(co+i,U(v)));for(let [a,v] of [[hs,hx],[hs+1,hx],[hs+2,hy],[hs+3,hy],[ps,phase],[ss,step],[0x1001000,raw]])mem.set(a,U(v));mem.set(0xb7b03,0);
  const btgl=({pc,old,nr,flags})=>{if(m[pc+1]!==0x0032||m[pc+2]!==0x020f)throw Error("BTGL");nr[0]=old[15]^4;flags.sz=nr[0]===0;flags.sv=false;return 3};
  let q=run(m,mem,isPh?0x129ff8:0x128251,isPh?0x12a069:0x1282c1,{20:0x1001000,21:0x1001000},[0,0],isPh?0x12a069:0x1282c1,isPh?{}:{[0x12827d]:btgl});
  let h=f(f(f(raw*hp[0])+f(hx*hp[1]))+f(hy*hp[2])),p=f(f(phase)+step);if(p>1)p=0;
  near(F(q.R[isPh?1:8]),h,"HPF");near(F(mem.get(ps)),p,"phase");
  [raw,raw,h,h].forEach((v,i)=>near(F(mem.get(hs+i)),v,"HPF history"));front++;
 }
 for(let seed=0;seed<8;seed++){
  let sine=seed%2,en=seed%3!==0,p=f([0,.31,.5,.75,1,.99999,.2,.9][seed]),width=f(seed?510:0),cur=[0,2047,1,77,0,2047,33,1][seed],fb=f(.42),prev=f(.07),x=f(.23),raw=f(-.17),delay=181,dry=f(.7),wet=f(.6),ramp=f([0,.005,.01,.5,1,.999,.1,.4][seed]);
  let mem=new Map(d);for(let [a,v] of [[0xbcedc,p],[0xbcede,fb],[0xbd6e9,prev],[0xbd6ec,width],[0xbd6eb,ramp],[0xbd6ef,dry],[0xbd6f0,wet],[0x1001000,raw]])mem.set(a,U(v));mem.set(0xbd6ea,cur);mem.set(0xbd6ed,delay);mem.set(0xbd6ee,sine);mem.set(0xb7907,+en);mem.set(0xffffff,0x123456);
  let ring=Float32Array.from({length:2048},(_,i)=>Math.sin(i*.071+seed)*.4);ring.forEach((v,i)=>mem.set(0xbcee8+i,U(v)));
  let idx=Math.trunc(f(p*65535)),tab=f(.5+.5*Math.sin(idx*2*Math.PI/65535));mem.set(0x66002a+idx,U(tab));
  // Abstract only table-read helper, with verified destination and argument.
  let sineCall=({pc,old})=>{if(m[pc]!==0x1804||m[pc+2]!==0x8225||old[4]!==idx||m[0x128227]!==0x0f14||m[0x128228]!==0x0066||m[0x128229]!==0x002a||m[0x128230]!==0x1102)throw Error("sine ABI");mem.set(0xc0070,mem.get(0x66002a+idx));return 7};
  let end=0x1283bd,exit=({pc})=>{if(m[pc]!==0x9c08)throw Error("epilogue");return end-pc};
  let q=run(m,mem,0x1282c1,end,{1:U(1),8:U(x),21:0x1001000,35:0},[0,0],end,{[0x128316]:fext,[0x128319]:fext,[0x1283ad]:sineCall,[0x12835c]:exit,[0x12838c]:exit});
  ring[cur]=f(x+f(prev*fb));let lfo=sine?tab:f(p<.5?p*2:2-2*p),off=f(lfo*width),n=Math.trunc(off),frac=f(off-n),i=(cur+n+delay)&2047,y=f(f(ring[i]*f(1-frac))+f(ring[(i+1)&2047]*frac));
  let expected=en?f(f(raw*dry)+f(ramp*f(y*wet))):raw;
  near(F(mem.get(0x1001000)),expected,"FL out");near(F(mem.get(0xbd6e9)),y,"FL feedback");near(F(mem.get(0xbd6eb)),rampNext(ramp,en),"FL ramp");if(mem.get(0xbd6ea)!==((cur-1)&2047))throw Error("FL cursor");
  ring.forEach((v,i)=>near(F(mem.get(0xbcee8+i)),v,"FL ring"));fl++;flSteps=[Math.min(flSteps[0],q.steps),Math.max(flSteps[1],q.steps)];
 }
 for(let seed=0;seed<8;seed++){
  let p=f([0,.31,.5,.75,1,.99999,.2,.9][seed]),width=f([0,.7,1,.4,1,.8,0,.1][seed]),center=f([.6,.6,.1,.99,1,.6,0,.9][seed]),stages=4+seed%5,fb=f(.4),prev=f(.07),x=f(.23),raw=f(-.17),en=seed%3!==0,dry=f(.7),wet=f(.6),ramp=f([0,.005,.01,.5,1,.999,.1,.4][seed]);
  let mem=new Map(d);for(let [a,v] of [[0xe48d0,p],[0xe48d1,fb],[0xe48d2,width],[0xe48d3,center],[0xe48df,prev],[0xe48f0,.11],[0xe48e2,ramp],[0xe48f2,dry],[0xe48f3,wet],[0x1001000,raw]])mem.set(a,U(v));mem.set(0xe48d5,stages-1);mem.set(0xb7906,+en);for(let i=0;i<7;i++)mem.set(0xe48e4+i,U(.12+i*.01));mem.set(0xffffff,0x123456);
  let end=0x12a155,exit=({pc})=>{if(m[pc]!==0x9c08)throw Error("epilogue");return end-pc};
  let q=run(m,mem,0x12a069,end,{1:U(x),4:U(0),8:U(1),20:0x1001000},[0,0],end,{[0x12a10f]:exit,[0x12a142]:exit});
  let t=f(f((p<.5?p*2:2-2*p)*width)*f(.99)),a=f(Math.max(0,Math.min(f(.99),f(center-f(t*t))))),u=f(x+f(prev*fb)),stage=[f(.11),...Array.from({length:7},(_,i)=>f(.12+i*.01))];
  for(let i=0;i<stages;i++){let y=f(stage[i]-f(a*u));stage[i]=f(u+f(a*y));u=y}
  let expected=en?f(f(raw*dry)+f(ramp*f(u*wet))):raw;
  near(F(mem.get(0xe48e1)),a,"PH coefficient");near(F(mem.get(0xe48df)),u,"PH feedback");near(F(mem.get(0x1001000)),expected,"PH out");near(F(mem.get(0xe48e2)),rampNext(ramp,en),"PH ramp");
  stage.forEach((v,i)=>near(F(mem.get(i===0?0xe48f0:0xe48e4+i-1)),v,"PH state"));ph++;phSteps=[Math.min(phSteps[0],q.steps),Math.max(phSteps[1],q.steps)];
 }
 return {front,fl,ph,flRingWords:fl*2048,flSteps,phSteps,max};
}
const b=readFileSync(process.argv[2]);
if(createHash('sha1').update('blob '+b.length+'\0').update(b).digest('hex')!=='8eaf2addc9f3caf84e311ba364ee6e7546ccd4e6')throw Error('wrong blob');
console.log(JSON.stringify(verifyModulation(b,visaWindow,verifyReverb),null,2));
