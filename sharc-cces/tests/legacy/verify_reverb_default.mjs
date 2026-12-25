// Default mode, two feedback routes with synthetic explicit lengths/gains.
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

function verifyDefault(b,run,setupFactory){
 const {m,d,U,F}=setupFactory(b,run),base=0x78668c,limit=0x80a2dc,N=limit-base,combLen=0x706a,apLen=0x26b6;
 function fixture(seed,flag,cur,phase,damp){
  const mem=new Map(d),ring=new Float32Array(N),short=new Float32Array(256),gains=[],history=[],pos=[],len=[],dp=[],dl=[];
  for(let i=0;i<N;i++){ring[i]=Math.sin(i*.071+seed)*.4;mem.set(base+i,U(ring[i]))}
  for(let i=0;i<16;i++){
   gains[i]=F(U(.2+.04*seed+i*.01));history[i]=F(U(.03-i*.004));len[i]=100+i*9;pos[i]=i%2?len[i]-1:13+i;
   mem.set(0xc00cc+i,U(gains[i]));mem.set(0xc00dc+i,U(history[i]));mem.set(0xc00fc+i,len[i]);mem.set(0xc0114+i,pos[i]);
  }
  for(let i=0;i<8;i++){dl[i]=25+i*5;dp[i]=i%2?dl[i]-1:7+i;mem.set(0xc010c+i,dl[i]);mem.set(0xc0124+i,dp[i])}
  for(let i=0;i<256;i++){short[i]=Math.sin(i*.07+seed)*.4;mem.set(0x80a2f6+i,U(short[i]))}
  let x=F(U(.12*seed)),step=F(U(.000031));phase=F(U(phase));damp=F(U(damp));
  for(let [a,y] of [[0x80a3f6,phase],[0xc012c,step],[0x80a2ee,damp],[0xc00ca,x]])mem.set(a,U(y));
  mem.set(0x80a3fb,cur);mem.set(0x78266f,flag);mem.set(0x80a3f8,0);mem.set(0x80a3f9,0);mem.set(0x80a3fa,0);mem.set(0xc012d,0);
  const q=run(m,mem,0x12ad26,0x12af03,{4:U(x),45:0,46:1,47:0xffffffff},[base,limit],0x12b17f);
  phase=Math.fround(phase+step);if(phase>1)phase=0;
  let p=phase>=.5?Math.fround(1-phase):phase;
  short[cur]=x;
  const interp=f=>{let i=Math.trunc(f),frac=f-i;return short[(cur+i)&255]*(1-frac)+short[(cur+i+1)&255]*frac};
  let inA=interp(Math.fround(p*255)),inB=interp(Math.fround(Math.fround(.5-p)*255)),out=[];
  for(let ch=0;ch<2;ch++){
   let a=0;
   for(let j=0;j<8;j++){
    let i=ch*8+j,k=i*combLen+pos[i],y=ring[k];a+=y;
    history[i]=Math.fround(damp*history[i]+(1-damp)*y*(flag?-1:gains[i]));ring[k]=history[i]+(ch?inB:inA);
    pos[i]++;if(pos[i]>=len[i])pos[i]=0;
   }
   for(let j=0;j<4;j++){
    let i=ch*4+j,k=16*combLen+i*apLen+dp[i],y=ring[k],u=a+F(U(.7))*y;ring[k]=u;a=y-F(U(.7))*u;dp[i]++;if(dp[i]>=dl[i])dp[i]=0;
   }
   out.push(a);
  }
  const act=[F(mem.get(0xc00c8)),F(mem.get(0xc00c9))],maxOut=Math.max(...act.map((x,i)=>Math.abs(x-out[i])));
  let maxMem=0,changed=[];for(let i=0;i<N;i++){let err=Math.abs(F(mem.get(base+i))-ring[i]);maxMem=Math.max(maxMem,err);if(err>2e-6)changed.push([i,F(mem.get(base+i)),ring[i]])}
  let maxHist=Math.max(...history.map((x,i)=>Math.abs(x-F(mem.get(0xc00dc+i))))),maxShort=Math.max(...Array.from(short,(x,i)=>Math.abs(x-F(mem.get(0x80a2f6+i)))));
  if(maxOut>2e-6||maxMem>2e-6||maxHist>2e-6||maxShort>2e-6||pos.some((x,i)=>x!==mem.get(0xc0114+i))||dp.some((x,i)=>x!==mem.get(0xc0124+i))||mem.get(0x80a3fb)!==((cur-1)&255)||F(mem.get(0x80a3f6))!==phase)throw Error(JSON.stringify({seed,flag,cur,phase,damp,act,out,maxOut,maxMem,maxHist,maxShort,changed:changed.slice(0,20),pointer:mem.get(0x80a3fb)}));
  return {act,maxOut,maxMem,maxHist,maxShort,steps:q.steps,writes:q.events.filter(x=>x[0]==="W").map(x=>[x[1]-base,x[2]]),phase,cursor:mem.get(0x80a3fb),history:Array.from({length:16},(_,i)=>F(mem.get(0xc00dc+i)))};
 }
 let results={runs:0,maxOut:0,maxMem:0,maxHist:0,maxShort:0,fixtures:[]};
 for(let flag=0;flag<2;flag++)for(let j=0;j<6;j++){
  const z=fixture(j+1,flag,[42,0,255,1,123,128][j],[.31,.5,.99999,0,.75,.49][j],[.3,0,.9,.1,.8,1][j]);
  if(j===0)results.fixtures.push(z);
  results.runs++;for(let k of ["maxOut","maxMem","maxHist","maxShort"])results[k]=Math.max(results[k],z[k]);
 }
 return results;
}
function defaultSequence(b,run,setupFactory){
 const {m,d,U,F}=setupFactory(b,run),base=0x78668c,limit=0x80a2dc;
 let out=[];
 for(let flag=0;flag<2;flag++){
  let mem=new Map(d);for(let i=base;i<limit;i++)mem.set(i,U((((i-base)*17%251)-125)/1024));
  for(let i=0;i<16;i++){mem.set(0xc00cc+i,U(.24+i*.01));mem.set(0xc00dc+i,U(.03-i*.004));mem.set(0xc00fc+i,100+i*9);mem.set(0xc0114+i,i%2?100+i*9-1:13+i)}
  for(let i=0;i<8;i++){mem.set(0xc010c+i,25+i*5);mem.set(0xc0124+i,i%2?25+i*5-1:7+i)}
  for(let i=0;i<256;i++)mem.set(0x80a2f6+i,U((i-128)/1024));
  for(let [a,x] of [[0x80a3f6,.99999],[0xc012c,.000031],[0x80a2ee,.3],[0xc00ca,0]])mem.set(a,U(x));
  mem.set(0x80a3fb,0);mem.set(0x78266f,flag);mem.set(0x80a3f8,0);mem.set(0x80a3f9,0);mem.set(0x80a3fa,0);mem.set(0xc012d,0);
  let a=[0,0,0,0,0,0,0,0],x,y;
  for(let i=0;i<1024;i++){run(m,mem,0x12ad26,0x12af03,{4:U((i%37-18)/512),45:0,46:1,47:0xffffffff},[0,0],0x12b17f);x=F(mem.get(0xc00c8));y=F(mem.get(0xc00c9));a[0]+=x;a[1]+=y;a[2]+=x*x;a[3]+=y*y}
  for(let i=base;i<limit;i++){let x=F(mem.get(i));a[4]+=x;a[5]+=x*x}a[6]=x;a[7]=y;
  out.push({flag,metrics:a,phase:F(mem.get(0x80a3f6)),cursor:mem.get(0x80a3fb)});
 }
 return out;
}
const b=readFileSync(process.argv[2]);
if(createHash('sha1').update('blob '+b.length+'\0').update(b).digest('hex')!=='8eaf2addc9f3caf84e311ba364ee6e7546ccd4e6')throw Error('wrong blob');
console.log(JSON.stringify({single:verifyDefault(b,visaWindow,verifyReverb),sequence:defaultSequence(b,visaWindow,verifyReverb)},null,2));
