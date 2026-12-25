// Mode layout, Spring coefficient and six core comparisons against pinned MONO LDR.
import {readFileSync} from 'node:fs';
import {createHash} from 'node:crypto';
import {visaWindow} from './visa_window.mjs';
// Candidate network comparisons. All successful modes must be independently checked.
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
function verifyAllNetworks(b,visaWindow,setupFactory){
 const {m,d,modes,setup,U,F,stats}=setupFactory(b,visaWindow);
 for(let mode of modes)for(let j=0;j<128;j++)setup(mode,Math.fround(.3+5.7*(j/127)**2));
 const layoutSweep=stats();
 const base=0x80a412,N=196608,wa=[64,-64,48,-64,48,64,-64,48,-64,48,64,-64,-64,48,49],wb=[64,-64,48,64,-64,48,-64,48,-64,64,48,-64,64,48,-64];
 const times=v=>[(127-v)/16129+1/127,21*v/16129+71/127,19*v/16129+75/127,20*v/16129+76/127,17*v/16129+83/127,16*v/16129+87/127,13*v/16129+95/127];
 let timeError=0,timeChecks=0;
 for(let v=0;v<128;v++){
  let mem=new Map(d);mem.set(0xffffff,0x123456);let q=visaWindow(m,mem,0x12caa7,0x12cb07,{4:v});
  for(let i=0;i<7;i++){let err=Math.abs(F(mem.get(0xbd7f6+i))-times(v)[i]);timeError=Math.max(timeError,err);timeChecks++;if(err>2e-6)throw Error(JSON.stringify({v,i,actual:F(mem.get(0xbd7f6+i)),expected:times(v)[i]}))}
 }
 function network(mode,seed,scale,cur,phase){
  let lay=mode===4?{mem:new Map(d)}:setup(modes.find(x=>x.type===mode),scale),{mem,plan,l,r,sh,mo}=lay;
  mem.set(0xffffff,0x123456);mem.set(0x782669,mode);
  let ref=new Float32Array(N);for(let i=0;i<N;i++){ref[i]=Math.sin(i*.071+seed)*.4;mem.set(base+i,U(ref[i]));}
  const x=F(U(.12*seed)),g=F(U(.4)),time=F(U(.55)),d1=F(U(.65)),d2=F(U(.35)),width=F(U(mode>4?0:255*scale));phase=F(U(phase));
  for(let [a,y] of [[0x83a412,phase],[0x80a400,time],[0x80a401,g],[0x80a402,d1],[0x80a403,d2],[0x80a3ff,width],[0xc00ca,x]])mem.set(a,U(y));
  mem.set(0x83a478,cur);
  const tc=times((seed*19)%128).map(Math.fround);for(let i=0;i<7;i++)mem.set(0xbd7f6+i,U(tc[i]));
  let [start,end]=({1:[0x1286bc,0x128e56],2:[0x12c133,0x12ca62],3:[0x12a462,0x12aa2f],4:[0x12cb10,0x12d0d5],5:[0x12b731,0x12bf2f],6:[0x12b731,0x12bf2f]})[mode];
  let q=visaWindow(m,mem,start,end,{4:U(x)});
  const rd=i=>ref[(cur+i)%N],wr=(i,a)=>{ref[(cur+i)%N]=a},k=n=>F(U(n/127));
  let a=x,expect;
  if(mode===4){
   const rap=(i,n)=>{a+=rd(i)*k(n)},rzp=(i,n)=>{a=rd(i)*k(n)},wzp=(i,n)=>{wr(i,a);a*=k(n)},wap=(i,n)=>{wr(i,a);a+=a*k(n)};
   a*=10;wzp(23470,44);rap(23494,-7);rap(23512,4);wzp(25172,127);rap(25166,91);wap(25165,0);
   rzp(23519,25);rap(23664,18);rap(24174,-108);wap(24161,0);
   rzp(23848,11);rap(24040,6);rap(24183,-108);wap(24175,0);
   rzp(23664,18);rap(23848,11);rap(24198,108);wap(24191,0);
   rzp(24040,6);rap(24190,-108);wap(24184,0);
   rzp(25165,127);rap(24174,25);rap(24183,-25);rap(24190,-25);rap(24202,-25);wzp(25168,127);rap(25169,-127);rap(24204,124);wzp(24203,62);rap(25161,-25);wzp(25174,127);
   rzp(25163,99);rap(25565,16);wap(25162,0);rap(25565,55);wap(25172,0);
   const p=[4323,8299,12098,15292,18097,20282],w=[2,4324,8300,12099,15293,18098];
   for(let i=0;i<6;i++){a=-rd(p[i])*(i<3?tc[0]:k(1));rap(20284+3*i,104);wap(20283+3*i,127);a-=rd(p[i])*tc[i+1];rap(25172,32);wzp(w[i],0)}
   a=[2231,5433,10095,13561,15751,18098].reduce((s,i)=>s+rd(i),0);rap(21239,-90);wzp(20301,90);rap(21239,127);rap(21903,-90);wzp(21240,90);rap(21903,127);wap(25172,127);let left=a;
   a=[2237,5253,10243,13347,15704,18165].reduce((s,i)=>s+rd(i),0);rap(22821,-90);wzp(21904,90);rap(22821,127);rap(23469,-90);wzp(22822,90);wap(25172,127);expect=[left,a];
  } else {
   let begin=[],end=[],s=13;for(let len of plan){begin.push(s);end.push(s+len);s+=len+1}const last=s;
   const c0=mode===2||mode===6?86:mode===5?80:73,c1=mode===2?125:126;
   a=x+rd(3)*k(c0);wr(2,a);a=a*k(c1)-rd(3)*k(c1)+rd(4)*k(125);wr(3,a);a*=2;
   const ap=i=>{a-=g*rd(end[i]);wr(begin[i],a);a=a*g+rd(end[i])};
   ap(0);ap(1);ap(2);wr(last,a);
   const mod=i=>{let f=(phase>1?2-phase:phase)*width,j=Math.trunc(f),r=f-j,off=begin[i]+mo[i===3?0:1]+j;return rd(off)*(1-r)+rd(off+1)*r};
   let si=0;const inj=n=>rd(last+sh[si++])*k(n),damp=(i,j)=>{wr(i,a);a=a*d1+rd(j)*d2;wr(i,a)};
   const modap=i=>{const c=a;a=mod(i);wr(11,a);a=c-g*a;wr(begin[i],a);a=g*a+rd(11)};
   const inj1=mode===2?33:46,inj2=mode===2?43:56,inj3=mode===2?82:56;
   if(mode>4){
    const iw=mode===6?[12,25,44,64]:[64,38,25,38];
    a=iw.reduce((s,n)=>s+inj(n),0);damp(5,6);modap(3);wr(begin[4],a);
    a=rd(end[4])*k(140);ap(5);wr(begin[6],a);
    a=rd(end[6])*k(120);ap(7);wr(begin[8],a);
    a=iw.reduce((s,n)=>s+inj(n),0);damp(7,8);modap(9);wr(begin[10],a);
    a=rd(end[10])*k(4)+rd(10)*k(123);wr(9,a);a*=k(-19);a+=rd(end[10])*(mode===6?F(U(1.504)):k(121));ap(11);wr(begin[12],a);
    a=rd(end[12])*k(108)+rd(end[12])*k(mode===6?83:44);ap(13);wr(begin[14],a);
   } else if(mode===3){
    a=rd(last+sh[0])*k(115)+rd(end[12])*time;damp(5,6);modap(3);wr(begin[4],a);
    a=rd(end[4])*time;ap(5);wr(begin[6],a);
    a=rd(end[6])*time;ap(7);wr(begin[8],a);
    a=rd(last+sh[0])*k(115)+rd(end[6])*time;damp(7,8);modap(9);wr(begin[10],a);
    a=rd(end[10])*k(4)+rd(10)*k(123);wr(9,a);a*=k(-19);a+=rd(end[10])*time;ap(11);wr(begin[12],a);
    a=rd(end[12])*time;ap(13);wr(begin[14],a);
   } else {
    a=inj(inj1)+inj(inj2)+rd(end[14])*time;damp(5,6);modap(3);wr(begin[4],a);
    a=inj(56)+rd(end[4])*time;ap(5);wr(begin[6],a);
    a=inj(inj3)+rd(end[6])*time;ap(7);wr(begin[8],a);
    a=inj(inj1)+inj(inj2)+rd(end[8])*time;damp(7,8);modap(9);wr(begin[10],a);
    a=rd(end[10])*k(4)+rd(10)*k(123);wr(9,a);a*=k(-19);a+=inj(56)+rd(end[10])*time;ap(11);wr(begin[12],a);
    a=inj(inj3)+rd(end[12])*time;ap(13);wr(begin[14],a);
   }
   const weights=mode===2?[wa.concat([44,-25,19,-25]),wb.concat([-44,25,-32,19])]:mode===3?[[64,-64,48,-64,48,-64,48,64,-64,48,0],[64,-64,48,64,-64,48,-64,64,48,-64,48]]:[wa,wb];
   const sum=(arr,weights)=>arr.reduce((s,j,i)=>s+rd(j)*k(weights[i]),0);
   // CP Plate: 10 left reads, 11 right reads (confirmed by unit tap probes).
   expect=[sum(l,weights[0]),sum(r,weights[1])];
  }
  const actual=[F(mem.get(0xc00c8)),F(mem.get(0xc00c9))];let maxMem=0,changed=[];for(let i=0;i<N;i++){let e=Math.abs(F(mem.get(base+i))-ref[i]);maxMem=Math.max(maxMem,e);if(e>1e-6)changed.push([(i-cur+N)%N,F(mem.get(base+i)),ref[i]])}
  const maxOut=Math.max(...actual.map((x,i)=>Math.abs(x-expect[i])));
  if(maxMem>1e-6||maxOut>1e-6)throw Error(JSON.stringify({mode,seed,scale,cur,phase,actual,expect,maxOut,maxMem,changed:changed.slice(0,20),reads:q.events.filter(x=>x[0]==="R").slice(-40).map(x=>[(x[1]-base-cur+N)%N,x[3]])}));
  const writeCells=[...new Map(q.events.filter(e=>e[0]==='W').map(e=>[(e[1]-base-cur+N)%N,F(mem.get(e[1]))])).entries()];
  return {actual,maxOut,maxMem,steps:q.steps,writes:q.events.filter(x=>x[0]==='W').length,writeCells};
 }
 let results={layoutSweep,timeChecks,timeError};
 for(let mode=1;mode<=6;mode++){let fixture=network(mode,1,1,196000,.31),maxOut=fixture.maxOut,maxMem=fixture.maxMem;for(let j=0;j<10;j++){let q=network(mode,j+2,Math.fround(.3+5.7*(j/9)**2),(j*22361)%N,j*1.99/9);maxOut=Math.max(maxOut,q.maxOut);maxMem=Math.max(maxMem,q.maxMem)}results[mode]={runs:11,maxOut,maxMem,fixture}}
 // Independently probe all allocated Plate taps at scale 1, with no decay/diffusion or input.
 const plate=setup(modes.find(x=>x.type===3),1),cur=196000,pm=plate.mem;
 pm.set(0x83a478,cur);pm.set(0x782669,3);for(let [ad,x] of [[0x83a412,.31],[0x80a400,0],[0x80a401,0],[0x80a402,0],[0x80a403,0],[0x80a3ff,255],[0xc00ca,0]])pm.set(ad,U(x));
 for(let i=0;i<N;i++)pm.set(base+i,0);
 const pw=[[64,-64,48,-64,48,-64,48,64,-64,48,0],[64,-64,48,64,-64,48,-64,64,48,-64,48]];
 let plateProbes=0;for(let ch=0;ch<2;ch++)for(let i=0;i<11;i++){let mem=new Map(pm);mem.set(base+(cur+(ch?plate.r:plate.l)[i])%N,U(1));visaWindow(m,mem,0x12a462,0x12aa2f,{4:0});let actual=[F(mem.get(0xc00c8)),F(mem.get(0xc00c9))];if(Math.abs(actual[ch]-pw[ch][i]/127)>1e-6||Math.abs(actual[1-ch])>1e-6)throw Error('Plate unit tap '+ch+' '+i);plateProbes++}
 results.plateProbes=plateProbes;return results;
}

const b=readFileSync(process.argv[2]);
if(createHash('sha1').update('blob '+b.length+'\0').update(b).digest('hex')!=='8eaf2addc9f3caf84e311ba364ee6e7546ccd4e6')throw Error('wrong blob');
console.log(JSON.stringify(verifyAllNetworks(b,visaWindow,verifyReverb),null,2));
