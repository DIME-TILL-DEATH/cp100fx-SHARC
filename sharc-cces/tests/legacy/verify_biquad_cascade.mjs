// Original shared biquad cascade, restricted loop after argument setup.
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




function verifyBiquads(b,run,parse){
 const {m,d,U,F}=parse(b,run),f=Math.fround;let count=0,max=0,checks=0,steps=[999,0];
 // PM immediate post-modify was not supported by previous window interpreter.
 // Restrict correction to this exact instruction, rather than silently changing old tests.
 const ov={0x12541b:({pc,m,old,nr,read,comp})=>{
  if(m[pc]!==0x6b7e||m[pc+1]!==0x3258||m[pc+2]!==0x8041)throw Error("PM opcode");
  comp(0x58,0x8041,old,nr);nr[4]=read(old[29]);nr[29]=old[29]+6;return 3;
 }};
 for(let n=1;n<=6;n++)for(let seed=0;seed<12;seed++){
  const mem=new Map(d),coeff=[],state=[];let x=f([0,.3,-.2,1,-1,.0001][seed%6]),y=x;
  for(let i=0;i<n;i++){
   let c=[.1+.01*i,.2-.01*i,.7+.01*seed,-.12+.01*i,.25+.005*seed].map(f),w=[.03*Math.sin(i+seed),.05*Math.cos(i-seed)].map(f);
   coeff.push(c);state.push(w);c.forEach((v,j)=>mem.set(0x2000+5*i+j,U(v)));w.forEach((v,j)=>mem.set(0x1000+2*i+j,U(v)));
   let v=f(f(y+f(w[0]*c[3]))+f(w[1]*c[4]));
   y=f(f(f(w[0]*c[0])+f(w[1]*c[1]))+f(v*c[2]));state[i]=[w[1],v];
  }
  mem.set(0x1000+2*n,U(.123));mem.set(0x2000+5*n+3,U(.456)); // speculative final read
  const q=run(m,mem,0x12540d,0x125424,{8:U(x),12:n,20:0x1000,29:0x2003,44:0xfffffffc,45:0,46:1,47:0xffffffff,37:0,38:1,39:0xffffffff},[0x1000,0x2100],0x125424,ov);
  let e=Math.abs(F(q.R[8])-y);for(let i=0;i<n;i++)for(let j=0;j<2;j++)e=Math.max(e,Math.abs(F(mem.get(0x1000+2*i+j))-state[i][j]));
  if(e>1e-7)throw Error(JSON.stringify({n,seed,e,actual:F(q.R[8]),y,events:q.events.slice(-20)}));
  if(mem.get(0x1000+2*n)!==U(.123))throw Error("sentinel overwritten");
  checks+=2*n+2;count++;max=Math.max(e,max);steps=[Math.min(steps[0],q.steps),Math.max(steps[1],q.steps)];
 }
 return {count,checks,max,steps};
}
function verifyEqPost(b,run,parse){
 const {m,d,U,F}=parse(b,run),f=Math.fround;let count=0,max=0;
 for(let pre of [0,1])for(let enabled of [0,1])for(let seed=0;seed<8;seed++){
  const mem=new Map(d),x=f([.23,-.5,0,1,.1,.25,-.1,.8][seed]),hx=f(.12),hy=f(-.04),lx=f(.21),ly=f(-.03),hp=[.8,-.8,.6].map(f),lp=[.2,.2,.6].map(f),c=[.1,.2,.7,-.12,.25].map(f);
  for(let [a,v] of [[0xb7bbb,hx],[0xb7bbf,hy],[0xb7bb9,lx],[0xb7bbd,ly],[0xc004c,hp[0]],[0xc004d,hp[1]],[0xc004e,hp[2]],[0xc0048,lp[0]],[0xc0049,lp[1]],[0xc004a,lp[2]]])mem.set(a,U(v));mem.set(0xb78da,pre);mem.set(0xb7904,enabled);
  let hist=Array.from({length:10},(_,i)=>f(Math.sin(i+seed)*.05));for(let i=0;i<10;i++)mem.set(0xbd788+i,U(hist[i]));for(let i=0;i<5;i++)c.forEach((v,j)=>mem.set(0xc0076+5*i+j,U(v)));mem.set(0xbd792,U(.123));mem.set(0xc0092,U(.456));
  let h=f(f(f(x*hp[0])+f(hx*hp[1]))+f(hy*hp[2])),mid=h,expectHist=hist.slice();
  if(!pre){for(let i=0;i<5;i++){let [w2,w1]=hist.slice(i*2,i*2+2),v=f(f(mid+f(w2*c[3]))+f(w1*c[4]));mid=f(f(f(w2*c[0])+f(w1*c[1]))+f(v*c[2]));expectHist[2*i]=w1;expectHist[2*i+1]=v;}}
  let lpY=f(f(f(mid*lp[0])+f(lx*lp[1]))+f(ly*lp[2])),ov={};
  ov[0x12627f]=({pc,old,nr,mem})=>{
   if(m[pc]!==0x070e||m[pc+2]!==0x054d||m[0x1267d6]!==0x1804||m[0x1267d8]!==0x53f6)throw Error("post call anchor");
   if(!pre){let q=run(m,mem,0x12540d,0x125424,{8:old[0],12:5,20:0xbd788,29:0xc0079,44:0xfffffffc,45:0,46:1,47:0xffffffff,37:0,38:1,39:0xffffffff},[0,0],0x125424,{0x12541b:({pc,m,old,nr,read,comp})=>{if(m[pc]!==0x6b7e||m[pc+1]!==0x3258||m[pc+2]!==0x8041)throw Error("PM opcode");comp(0x58,0x8041,old,nr);nr[4]=read(old[29]);nr[29]=old[29]+6;return 3}});nr[0]=q.R[8];}return 3;
  };
  run(m,mem,0x126252,0x1262b1,{0:U(x)},[0,0],0x1262b1,ov);
  let actual=[F(mem.get(0xb7e05)),F(mem.get(0xb7bbf)),F(mem.get(0xb7bbd)),...Array.from({length:10},(_,i)=>F(mem.get(0xbd788+i)))],exp=[enabled?lpY:x,h,lpY,...expectHist];let err=Math.max(...actual.map((v,i)=>Math.abs(v-exp[i])));if(err>1e-7)throw Error(JSON.stringify({pre,enabled,seed,actual,exp,err}));
  count++;max=Math.max(max,err);
 }
 return {count,checks:count*13,max};
}
const b=readFileSync(process.argv[2]);
if(createHash('sha1').update('blob '+b.length+'\0').update(b).digest('hex')!=='8eaf2addc9f3caf84e311ba364ee6e7546ccd4e6')throw Error('wrong blob');
console.log(JSON.stringify({cascade:verifyBiquads(b,visaWindow,verifyReverb),eqPost:verifyEqPost(b,visaWindow,verifyReverb)},null,2));
