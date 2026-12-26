// Resonance Filter restricted original windows, random-library calls abstracted.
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


function verifyRF(b,run,parse){
 const {m,d,U,F}=parse(b,run),f=Math.fround;let count=0,max=0,steps=[9999,0],randomEvents=0,fixtures=[];
 const near=(a,b,label)=>{let e=Math.abs(a-b);max=Math.max(e,max);if(!(e<=1e-7))throw Error(label+" actual="+a+" expected="+b)};
 const bt=({pc,old,nr,flags})=>{if(m[pc]!==0x023e||m[pc+1]!==0x0032)throw Error("BTGL");let z=m[pc+2],dest=z>>4&15,src=z&15;nr[dest]=old[src]^(1<<(z>>8));flags.sz=nr[dest]===0;flags.sv=false;return 3};
 const end=0x129dd1;
 for(let mode=0;mode<3;mode++)for(let filter=0;filter<3;filter++)for(let lfo=0;lfo<(mode===0?7:1);lfo++)for(let seed=0;seed<8;seed++){
  const mem=new Map(d),x=f([.23,-.27,.1,.4,-.01,0,.8,-.4][seed]),phase=f([.31,.99999,.5,1,0,.9,.7,.13][seed]),step=f(seed===4?0:.0001),acc=f([.01,.8,.125,.25,.5,.16666667,.33333334,1.1][seed]),held=f([.35,.2,.4,.1,.001,0,.5,.499][seed]),target=f([.4,.1,.4,.5,0,.1,.2,.3][seed]),env=f([.2,.1,.4,.01,-.1,0,.1,-.2][seed]),ext=f([.31,0,.5,.1,.25,.4,.3,.2][seed]),hp=f([.12,.02,.26,.12,.02,.15,.23,.04][seed]),lp=f([.01,.001,.02,.005,.01,.001,.021,.015][seed]),res=f([.6,.1,.9,.4,.8,.3,.5,.7][seed]),attack=f(.9),release=f(.99),threshold=f([1.3,1,8.1,.1,2,4,8,2][seed]),dry=f(.7),wet=f(.6),vol=f(.8),old=[.03,-.08,.13,.04,.05].map(f),randomWord=[0x60000000,0x10000000,0x7fffffff,0,0x40000000,0x50000000,0x30000000,0x20000000][seed];
  for(let [a,v] of [[0xbd748,step],[0xbd749,res],[0xbd74a,vol],[0xbd7ce,env],[0xbd7cf,ext],[0xbd7d2,old[0]],[0xbd7d3,old[1]],[0xbd7d4,old[2]],[0xbd7d5,old[3]],[0xbd7d6,old[4]],[0xbd7dc,hp],[0xbd7dd,lp],[0xbd7de,attack],[0xbd7df,release],[0xbd7e0,threshold],[0xbd7e1,dry],[0xbd7e2,wet],[0xbd7e3,phase],[0xbd7e4,acc],[0xbd7e7,held],[0xbd7e8,target]])mem.set(a,U(v));
  for(let a of [0xbd7d0,0xbd7d1,0xbd7d9,0xbd7da,0xbd7db])mem.set(a,0);
  mem.set(0xbd74b,mode);mem.set(0xbd74c,filter);mem.set(0xbd7e6,lfo);mem.set(0xbd7e5,12345);mem.set(0xffffff,0x123456);for(let i=0;i<32;i++)mem.set(0x1000000-i,0);
  let calls=0,ov={};for(let p of [0x129b3f,0x129b48,0x129be3,0x129be9])ov[p]=bt;
  ov[0x129c11]=({pc})=>{if(m[pc]!==0x9c08)throw Error("restore");return 2};
  ov[0x129c16]=({pc})=>{if(m[pc]!==0x083f||m[pc+1]!==0x343f)throw Error("epilogue");return end-pc};
  ov[0x129c8a]=({pc,old,flags})=>{if(m[pc]!==0x083f||m[pc+1]!==0x2808||m[pc+2]!==0xa01e)throw Error("indirect jump");flags.z=F(old[1])===F(old[14]);flags.n=F(old[1])<F(old[14]);return old[28]+old[45]-pc};
  for(let pc=0x129cc4;pc<end;pc++)if(m[pc]===0x1804&&m[pc+1]===0x12){if(m[pc+2]===0x4d73)ov[pc]=({old})=>{if(old[4]!==12345)throw Error("seed "+old[4]);return 7};if(m[pc+2]===0x4d43)ov[pc]=({nr})=>{calls++;nr[0]=randomWord;return 7}}
  let p=phase,e=env,a=acc,h=held,t=target,trigger=false,mod;
  if(mode===0){
   p=f(p+step);if(p>1)p=0;
   if(lfo===0)mod=p>.5?f(1-p):p;
   else{
    trigger=lfo===1?p===0:a>f(1/[1,1,2,3,4,6,8][lfo]);
    if(trigger){t=f((randomWord|0)*2**-32);if(lfo!==1)a=0;}
    h=h<t?f(h+f(.001)):h>t?Math.max(0,f(h-f(.001))):h;
    a=f(a+step);mod=h;
   }
  }else if(mode===1){let alpha=e>=x?release:attack;e=f(f(e*alpha)+f(x*f(1-alpha)));mod=Math.min(.5,f(e*threshold));}
  else mod=ext;
  let coef=f(f(f(mod*mod)*f(hp*4))+lp),rcoef=f(1-coef),rounded=f(1-rcoef);
  let k=f(f(f(f(5.6)*rcoef)*rcoef)+rounded),q=f(k*f(.5*rcoef));
  let g=f(f(f(.8)*rounded)*rcoef),fb=f(res*f(1+q));
  g=f(g+coef);let v=f(x-f(old[4]*fb)),pole=f(f(g+g)-1);
  let y1=f(f(g*f(v+old[0]))-f(old[1]*pole));
  let y2=f(f(g*f(old[1]+y1))-f(old[2]*pole));
  let y3=f(f(g*f(old[2]+y2))-f(old[3]*pole));
  let y4=f(f(g*f(old[3]+y3))-f(old[4]*pole));
  y4=f(y4-f(f(y4*f(y4*y4))*F(0x3e2aaac1)));
  let out=filter===0?y4:filter===1?f(v-y4):f(f(y3-y4)*3);
  out=f(f(f(out*wet)-f(f(x*dry)*.5))*vol);
  let actual=run(m,mem,0x129b33,end,{4:U(x)},[0,0],end,ov);
  let label=`${mode}/${filter}/${lfo}/${seed}`;
  if(calls!==+trigger)throw Error(label+" RNG calls "+calls+" "+trigger);
  for(let [ad,val,n] of [[0xbd7ce,e,"env"],[0xbd7e3,p,"phase"],[0xbd7e4,a,"acc"],[0xbd7e7,h,"held"],[0xbd7e8,t,"target"],[0xbd7d0,old[3],"previous3"],[0xbd7d1,old[2],"previous2"],[0xbd7d2,v,"input"],[0xbd7d3,y1,"y1"],[0xbd7d4,y2,"y2"],[0xbd7d5,y3,"y3"],[0xbd7d6,y4,"y4"],[0xbd7d9,fb,"feedback"],[0xbd7da,g,"coefficient"],[0xbd7db,pole,"pole"]])near(F(mem.get(ad)),val,label+" "+n);
  near(F(actual.R[0]),out,label+" output");
  if(mem.get(0xbd7e5)!==(trigger?randomWord:12345))throw Error(label+" seed");
  if(seed===0&&lfo===0)fixtures.push({mode,filter,out,states:[v,y1,y2,y3,y4],e,p,h,t});
  count++;randomEvents+=calls;steps=[Math.min(steps[0],actual.steps),Math.max(steps[1],actual.steps)];
 }
 return {count,checks:count*17,max,randomEvents,steps,fixtures};
}
const b=readFileSync(process.argv[2]);
if(createHash('sha1').update('blob '+b.length+'\0').update(b).digest('hex')!=='8eaf2addc9f3caf84e311ba364ee6e7546ccd4e6')throw Error('wrong blob');
console.log(JSON.stringify(verifyRF(b,visaWindow,verifyReverb),null,2));
