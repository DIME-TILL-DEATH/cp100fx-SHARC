// Restricted 48k time-effect return FIR window.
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

function verifyReturn(b,run,parse){
 const {m,d,U,F}=parse(b,run),f=Math.fround;
 let max=0,cases=0;
 const co=Array.from({length:64},(_,i)=>F(d.get(0xc0000+i)));
 for(let seed of [0,1,2])for(let cursor of [0,1,31,63]){
  const mem=new Map(d),base=0xb7c64,ring=Float32Array.from({length:64},(_,i)=>seed?Math.sin(i*.071+seed)*.4:0),x=f(.12*(seed+1));
  mem.set(base,cursor===0?0:base+1+cursor);ring.forEach((v,i)=>mem.set(base+1+i,U(v)));mem.set(0x1000001,64);
  let q=run(m,mem,0x12542a,0x125450,{4:U(x),8:0xc0000,12:base,22:0x1000000,45:0,46:1,47:0xffffffff},[0,0],0x125450);
  ring[cursor]=x;let next=(cursor+1)%64;
  let e=0;for(let i=0;i<64;i++)e=f(e+f(co[i]*ring[(next+i)%64]));
  let actual=F(q.R[0]);max=Math.max(max,Math.abs(actual-e));if(Math.abs(actual-e)>1e-7||mem.get(base)!==base+1+next||ring.some((v,i)=>F(mem.get(base+1+i))!==v))throw Error(JSON.stringify({seed,cursor,actual,e,ptr:mem.get(base),expectedPtr:base+1+next,regs:[q.R[20],q.R[28],q.R[52],q.R[68]],steps:q.steps}));
  cases++;
 }
 return {cases,max,coeffSum:co.reduce((a,b)=>a+b,0),first:co[63],peak:co[32],last:co[0]};
}
function verifyReturnFilters(b,run,parse){
 const {m,d,U,F}=parse(b,run);let count=0,max=0,dryChecks=0,mixChecks=0;
 const hp=[.82,-.82,.64].map(Math.fround),lp=[.17,.17,.66].map(Math.fround);
 function ref(x,c,x1,y1){return c[0]*x+c[1]*x1+c[2]*y1}
 for(let seed of [0,1,2,3]){
  let x=Math.fround((seed-1.5)*.24),hx=Math.fround(.12),hy=Math.fround(-.04),lx=Math.fround(-.19),ly=Math.fround(.09);
  let expectedH=ref(x,hp,hx,hy),expectedL=ref(Math.fround(expectedH),lp,lx,ly);
  const pairs=[{hpStart:0x125f79,hpEnd:0x125f9d,lpStart:0x125fa7,lpEnd:0x125fcb,hx:0xb7bd3,hy:0xb7bd7,lx:0xb7bd1,ly:0xb7bd5},
  {hpStart:0x125f1d,hpEnd:0x125f41,lpStart:0x125f4b,lpEnd:0x125f6f,hx:0xb7bdb,hy:0xb7bdf,lx:0xb7bd9,ly:0xb7bdd}];
  for(let p of pairs){
   let mem=new Map(d);mem.set(0xffffff,0x123456);for(let i=0;i<3;i++){mem.set(0xc0054+i,U(hp[i]));mem.set(0xc0050+i,U(lp[i]))}
   for(let [a,y] of [[p.hx,hx],[p.hy,hy],[p.lx,lx],[p.ly,ly]])mem.set(a,U(y));
   let q=run(m,mem,p.hpStart,p.hpEnd,{4:U(x)},[0,0]);let h=F(q.R[0]);q=run(m,mem,p.lpStart,p.lpEnd,{4:q.R[0]},[0,0]);let l=F(q.R[0]);
   let e=Math.max(Math.abs(h-expectedH),Math.abs(l-expectedL));max=Math.max(e,max);
   if(e>1e-7||F(mem.get(p.hx))!==x||F(mem.get(p.hy))!==h||F(mem.get(p.lx))!==h||F(mem.get(p.ly))!==l)throw Error('RV return filters');count++;
  }
  let mem=new Map(d);for(let i=0;i<3;i++){mem.set(0xc0044+i,U(hp[i]));mem.set(0xc0040+i,U(lp[i]))}
  for(let [a,y] of [[0xb7bc3,hx],[0xb7bc7,hy],[0xb7bc1,lx],[0xb7bc5,ly],[0xbd7f0,x]])mem.set(a,U(y));
  let q=run(m,mem,0x126335,0x126378,{23:0x1000000,1:U(hp[0])},[0,0]);let h=F(mem.get(0xb7bc7)),l=F(q.R[4]);
  let e=Math.max(Math.abs(h-expectedH),Math.abs(l-expectedL));max=Math.max(e,max);
  if(e>1e-7||F(mem.get(0xb7bc3))!==x||F(mem.get(0xb7bc1))!==h||F(mem.get(0xb7bc5))!==l)throw Error(JSON.stringify({seed,h,l,expectedH,expectedL}));count++;
 }
 for(let v of [0,62,63,64,100,127])for(let [start,end,addr,limit] of [[0x12677e,0x126405,0x78265e,0x126797],[0x126745,0x126539,0x80a2f1,0x12675f]]){
  let mem=new Map(d);
  run(m,mem,start,end,{2:127-v,15:64},[0,0],limit);
  let e=Math.min(1,((127-v)/64)**2);
  if(F(mem.get(addr))!==e)throw Error('dry '+v+' '+start.toString(16)+' '+F(mem.get(addr))+' '+e);dryChecks++;
 }
 for(let seed of [1,2,3,4]){
  let mem=new Map(d),v=[.1,.2,-.12,.13,.41,-.5,.65].map(x=>Math.fround(x*seed/4)),[a,b,dlA,dlB,rvA,rvB,ramp]=v,g=Math.fround(.8);
  for(let [ad,x] of [[0x80a2f1,g],[0xb7e06,a],[0xb7e07,b],[0xb78d8,ramp],[0xb7e00,rvA],[0xb7dfc,dlA],[0xb7dfd,dlB]])mem.set(ad,U(x));
  mem.set(0xb790b,1);
  let q=run(m,mem,0x126536,0x126558,{0:U(rvB)},[0,0]);
  let e=Math.max(Math.abs(F(q.R[1])-(a*g+dlA+rvA*ramp)),Math.abs(F(q.R[12])-(b*g+dlB+rvB*ramp)));
  max=Math.max(max,e);if(e>1e-7)throw Error('mix '+seed);mixChecks++;
 }
 return {cases:count,dryChecks,mixChecks,max};
}
const b=readFileSync(process.argv[2]);
if(createHash('sha1').update('blob '+b.length+'\0').update(b).digest('hex')!=='8eaf2addc9f3caf84e311ba364ee6e7546ccd4e6')throw Error('wrong blob');
console.log(JSON.stringify({fir:verifyReturn(b,visaWindow,verifyReverb),filters:verifyReturnFilters(b,visaWindow,verifyReverb)},null,2));
