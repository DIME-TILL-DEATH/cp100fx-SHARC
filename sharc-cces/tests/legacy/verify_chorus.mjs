// Four normal Chorus modes, restricted original sample window.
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

function verifyChorus(b,run,parse){
 const {m,d,U,F}=parse(b,run),f=Math.fround;let count=0,max=0,steps=[9999,0];
 for(let type=1;type<=4;type++)for(let seed=0;seed<6;seed++){
  const mem=new Map(d),ring=Float32Array.from({length:2048},(_,i)=>Math.sin(i*.071+seed)*.4),cur=[1000,2047,0,1,77,500][seed],p0=f([.31,0,.49999,.99999,1,.75][seed]),step=f(.0001),width=f([100,0,510,100,1023,333][seed]),delay=[181,0,1024,23,200,101][seed],a=f(.23),b=f(-.17),hx=f(.12),hy=f(-.04),hp=[.8,-.8,.6].map(f),ramp=f([.5,0,.005,.01,.999,1][seed]),en=seed%3!==1,dry=f(.7),wet=f(.6);
  ring.forEach((v,i)=>mem.set(0xbbec2+i,U(v)));
  for(let [ad,v] of [[0xbceca,dry],[0xbcecb,wet],[0xbbeb0,ramp],[0xbbeae,p0],[0xbbeaf,step],[0xbcec6,width],[0xbcec2,.1],[0xbcec3,.2],[0xbcec4,.3],[0xc0064,hp[0]],[0xc0065,hp[1]],[0xc0066,hp[2]],[0xc0068,F(0x3f7f55c6)],[0xc0069,F(0xbf7f55c6)],[0xc006a,F(0x3f7eab8d)],[0xbcecc,hx],[0xbcecd,hx],[0xbcece,hy],[0xbcecf,hy],[0x1001000,a],[0x1001001,b]])mem.set(ad,U(v));
  for(let [ad,v] of [[0xbbeb2,type],[0xbcec5,cur],[0xbcec7,delay],[0xb7908,+en],[0xb7b03,0],[0xffffff,0x123456]])mem.set(ad,v);
  let p=f(p0+step);if(p>1)p=0;
  let idx=Math.trunc(f(p*65535)),tabs=Array.from({length:3},(_,j)=>f(.5+.5*Math.sin(((idx+[0,21845,43690][j])&65535)*2*Math.PI/65535)));
  tabs.forEach((v,j)=>mem.set(0x66002a+j*65536+idx,U(v)));
  const q=run(m,mem,0x127d23,0x128024,{4:0x1001000,8:0x1001001,17:0x1001000,16:0x1001001,45:0,46:1,47:0xffffffff},[0xbbec2,0xbc6c2],0x128095);
  let h=f(f(f(a*hp[0])+f(hx*hp[1]))+f(hy*hp[2]));ring[cur]=h;
  const tap=t=>{let off=f(t*width),n=Math.trunc(off),frac=f(off-n),i=(cur+n+delay)&2047;return f(f(ring[i]*f(1-frac))+f(ring[(i+1)&2047]*frac))};
  let x,y;
  if(type<=2){let t=f(p<.5?p*2:2-2*p);x=tap(t);y=type===1?x:tap(f(1-t));}
  else{let sum=0;for(let t of tabs)sum=f(sum+tap(t));x=f(.5*sum);y=type===3?x:-x}
  let ea=en?f(f(b*dry)+f(f(y*wet)*ramp)):a,eb=en?f(f(b*dry)+f(f(x*wet)*ramp)):b;
  const actual=[F(mem.get(0x1001000)),F(mem.get(0x1001001))],e=Math.max(Math.abs(actual[0]-ea),Math.abs(actual[1]-eb),Math.abs(F(mem.get(0xbbeae))-p),Math.abs(F(mem.get(0xbcecf))-h),...ring.map((v,i)=>Math.abs(v-F(mem.get(0xbbec2+i)))));
  const rampNext=en?(ramp<1?f(ramp+f(.01)):ramp):Math.max(0,ramp>0?f(ramp-f(.01)):ramp);
  if(F(mem.get(0xc0061))!==(type<=2?f(1-f(p<.5?p*2:2-2*p)):tabs[1]))throw Error("scratch "+type+" "+seed+" "+F(mem.get(0xc0061)));
  if(mem.get(0xbcec5)!==((cur-1)&2047)||F(mem.get(0xbbeb0))!==rampNext||F(mem.get(0xbcecc))!==a||F(mem.get(0xbcecd))!==a||F(mem.get(0xbcece))!==h)throw Error("state "+type+" "+seed+" "+F(mem.get(0xbbeb0))+" "+rampNext);
  if(e>1e-6)throw Error(JSON.stringify({type,seed,actual,expected:[ea,eb],p,actualPhase:F(mem.get(0xbbeae)),h,actualHP:F(mem.get(0xbcecf)),e,tabs,rw:q.events.slice(0,8),cursor:mem.get(0xbcec5),ramp:F(mem.get(0xbbeb0))}));
  max=Math.max(e,max);count++;steps=[Math.min(steps[0],q.steps),Math.max(steps[1],q.steps)];
 }
 return {count,max,steps,ringWords:count*2048};
}
function verifyChorusControls(b,run,parse){
 const {m,d,U,F}=parse(b,run),f=Math.fround;let count=0,max=0;
 for(let type=1;type<=6;type++)for(let v of [0,1,63,64,126,127]){
  const n=f(v/127),sq=f(n*n),mem=new Map(d);mem.set(0xbbeb2,type);
  // Start after scaling multiplication, with explicit synthetic base width/rate.
  let w0=f(1023*sq);
  run(m,mem,0x1280c3,0x1280d2,{2:U(w0)},[0,0]);
  const w=f(w0*(type>2?1.5:1));
  if(F(mem.get(0xbcec6))!==w)throw Error("width "+type+" "+v);
  run(m,mem,0x127c60,0x127c95,{2:U(v)},[0,0]);
  const raw=Math.trunc(f(v*F(0x41010204))),delay=type>2&&type<5?Math.trunc(raw*.5):raw;
  if(mem.get(0xbcec7)!==delay)throw Error("delay "+type+" "+v);
  run(m,mem,0x1280fd,0x128121,{0:U(sq),15:U(F(0x3951b717))},[0,0],0x128121,{[0x128113]:({pc,flags})=>{if(m[pc]!==0x018a||m[pc+1]!==0xd810)throw Error("MANT");flags.av=false;return 2}});
  let rate=f(F(0x3951b717)*sq);if(type>2){let inv=F(0x3eaaaaab),q=f(rate*inv);rate=f(q-f(f(f(q*3)-rate)*inv))}
  let e=Math.abs(F(mem.get(0xbbeaf))-rate);max=Math.max(e,max);if(e>1e-10)throw Error("rate "+type+" "+v);
  count++;
 }
 return {count,checks:count*3,max};
}
function verifyMidSide(b,run,parse){
 const {m,d,U,F}=parse(b,run),f=Math.fround;let count=0,max=0;
 for(let seed=0;seed<8;seed++){
  const mem=new Map(d),ring=Float32Array.from({length:2048},(_,i)=>Math.sin(i*.071+seed)*.4),cur=[1000,2047,0,1,77,500,1024,31][seed],p0=f([.31,0,.49999,.99999,1,.75,.9,.13][seed]),step=f(.0001),width=f([100,0,510,100,1023,333,32,1][seed]),delay=[181,0,1024,23,200,101,2047,1][seed],a=f(.23),b=f(-.17),hx=f(.12),hy=f(-.04),hp=[.8,-.8,.6].map(f),ramp=f([.5,0,.005,.01,.999,1,.25,.3][seed]),en=seed%3!==1,dry=f(.7),wet=f(.6),scratch=f([.37,0,.31,1,.33,.8,0,.5][seed]);
  const c1=[F(0x3f7f55c6),F(0xbf7f55c6),F(0x3f7eab8d)],c2=[F(0x3e434410),F(0x3e434410),F(0x3f1e5df7)],x1=f(.15),y1=f(-.12),x2=f(.21),y2=f(-.03);
  ring.forEach((v,i)=>mem.set(0xbbec2+i,U(v)));
  for(let [ad,v] of [[0xbceca,dry],[0xbcecb,wet],[0xbbeb0,ramp],[0xbbeae,p0],[0xbbeaf,step],[0xbcec6,width],[0xbcec2,.1],[0xbcec3,.2],[0xbcec4,.3],[0xc0064,hp[0]],[0xc0065,hp[1]],[0xc0066,hp[2]],[0xc0068,c1[0]],[0xc0069,c1[1]],[0xc006a,c1[2]],[0xc006c,c2[0]],[0xc006d,c2[1]],[0xc006e,c2[2]],[0xbcecc,hx],[0xbcecd,hx],[0xbcece,hy],[0xbcecf,hy],[0xbced0,x1],[0xbced1,x1],[0xbced2,y1],[0xbced3,y1],[0xbced4,x2],[0xbced5,x2],[0xbced6,y2],[0xbced7,y2],[0xc0061,scratch],[0x1001000,a],[0x1001001,b]])mem.set(ad,U(v));
  for(let [ad,v] of [[0xbbeb2,6],[0xbcec5,cur],[0xbcec7,delay],[0xb7908,+en],[0xb7b03,0],[0xffffff,0x123456]])mem.set(ad,v);
  let p=f(p0+step);if(p>1)p=0;
  let q=run(m,mem,0x127d23,0x128024,{4:0x1001000,8:0x1001001,17:0x1001000,16:0x1001001,45:0,46:1,47:0xffffffff},[0xbbec2,0xbc6c2],0x128095);
  let h=f(f(f(a*hp[0])+f(hx*hp[1]))+f(hy*hp[2])),v1=f(f(f(h*c1[0])+f(x1*c1[1]))+f(y1*c1[2])),v2=f(f(f(v1*c2[0])+f(x2*c2[1]))+f(y2*c2[2]));ring[cur]=v2;
  let off=f(scratch*width),n=Math.trunc(off),frac=f(off-n),i=(cur+n+delay)&2047,tap=f(f(ring[i]*f(1-frac))+f(ring[(i+1)&2047]*frac)),ea=en?f(f(b*dry)+f(f(tap*wet)*ramp)):a,eb=en?f(f(b*dry)+f(f(-tap*wet)*ramp)):b;
  let actual=[F(mem.get(0x1001000)),F(mem.get(0x1001001))],error=Math.max(Math.abs(actual[0]-ea),Math.abs(actual[1]-eb),Math.abs(F(mem.get(0xbbeae))-p),Math.abs(F(mem.get(0xbcecf))-h),...ring.map((v,i)=>Math.abs(v-F(mem.get(0xbbec2+i)))));
  let rn=en?(ramp<1?f(ramp+f(.01)):ramp):Math.max(0,ramp>0?f(ramp-f(.01)):ramp);
  if(mem.get(0xbcec5)!==((cur-1)&2047)||F(mem.get(0xbbeb0))!==rn||F(mem.get(0xc0061))!==scratch)throw Error("state "+seed);
  if(error>1e-6)throw Error(JSON.stringify({seed,actual,expected:[ea,eb],v1,v2,h,states:Array.from({length:8},(_,i)=>F(mem.get(0xbced0+i))),error,rw:q.events.slice(0,8)}));
  for(let [i,v] of [h,h,v1,v1,v1,v1,v2,v2].entries())if(Math.abs(F(mem.get(0xbced0+i))-v)>1e-7)throw Error("filter state "+i);
  max=Math.max(error,max);count++;
 }
 return {count,ringWords:count*2048,max};
}
function verifyDetune(b,run,parse){
 const {m,d,U,F}=parse(b,run),f=Math.fround;let count=0,max=0,steps=[9999,0];
 for(let seed=0;seed<12;seed++){
  const mem=new Map(d),ring=Float32Array.from({length:2048},(_,i)=>Math.sin(i*.071+seed)*.4),win=Float32Array.from({length:2048},(_,i)=>seed%2?Math.sin(i*.07+seed)*.4:Math.sqrt(Math.min(i,2047-i)/1023)),cur=[1000,2047,0,1,77,500,1024,31,5,39,77,0][seed],p0=f([.31,0,.49999,.99999,1,.75,.9,.13,.5,0,1,.25][seed]),step=f(seed>=8?0:.0001),width=f([100,0,510,100,1023,333,32,1,0,100,1534.5,0][seed]),delay=[181,0,1024,23,200,101,2047,1,0,1,23,10][seed],a=f(.23),b=f(-.17),hx=f(.12),hy=f(-.04),hp=[.8,-.8,.6].map(f),ramp=f([.5,0,.005,.01,.999,1,.25,.3,.2,.1,.4,.7][seed]),en=seed%3!==1,dry=f(.7),wet=f(.6),scratch=f(.37);
  ring.forEach((v,i)=>mem.set(0xbbec2+i,U(v)));win.forEach((v,i)=>mem.set(0xbc6c2+i,U(v)));
  for(let [ad,v] of [[0xbceca,dry],[0xbcecb,wet],[0xbbeb0,ramp],[0xbbeae,p0],[0xbbeaf,step],[0xbcec6,width],[0xbcec2,.1],[0xbcec3,.2],[0xbcec4,.3],[0xc0064,hp[0]],[0xc0065,hp[1]],[0xc0066,hp[2]],[0xc0068,F(0x3f7f55c6)],[0xbcecc,hx],[0xbcecd,hx],[0xbcece,hy],[0xbcecf,hy],[0xc0061,scratch],[0x1001000,a],[0x1001001,b]])mem.set(ad,U(v));
  for(let [ad,v] of [[0xbbeb2,5],[0xbcec5,cur],[0xbcec7,delay],[0xb7908,+en],[0xb7b03,0],[0xffffff,0x123456]])mem.set(ad,v);
  let p=f(p0+step);if(p>1)p=0;
  let q=run(m,mem,0x127d23,0x128024,{4:0x1001000,8:0x1001001,17:0x1001000,16:0x1001001,45:0,46:1,47:0xffffffff},[0xbbec2,0xbcec2],0x128095);
  let h=f(f(f(a*hp[0])+f(hx*hp[1]))+f(hy*hp[2]));ring[cur]=h;
  const tap=t=>{let off=f(t*2047),n=Math.trunc(off),frac=f(off-n),i=(cur+n)&2047;return f(f(f(ring[i]*f(1-frac))+f(ring[(i+1)&2047]*frac))*win[n])};
  const shifted=t=>{let p=f(t+.5);return p>1?f(p-1):p};
  let rev=f(1-p),vB=f(tap(p)+tap(shifted(p))),vA=f(tap(rev)+tap(shifted(rev)));
  let ea=en?f(f(b*dry)+f(f(vA*wet)*ramp)):a,eb=en?f(f(b*dry)+f(f(vB*wet)*ramp)):b;
  let actual=[F(mem.get(0x1001000)),F(mem.get(0x1001001))],error=Math.max(Math.abs(actual[0]-ea),Math.abs(actual[1]-eb),Math.abs(F(mem.get(0xbbeae))-p),Math.abs(F(mem.get(0xbcecf))-h),...ring.map((v,i)=>Math.abs(v-F(mem.get(0xbbec2+i)))),...win.map((v,i)=>Math.abs(v-F(mem.get(0xbc6c2+i)))));
  let rn=en?(ramp<1?f(ramp+f(.01)):ramp):Math.max(0,ramp>0?f(ramp-f(.01)):ramp);
  if(mem.get(0xbcec5)!==((cur-1)&2047)||F(mem.get(0xbbeb0))!==rn||F(mem.get(0xc0061))!==scratch)throw Error("state "+seed);
  if(error>1e-6)throw Error(JSON.stringify({seed,actual,expected:[ea,eb],p,vA,vB,error,rw:q.events.slice(0,20)}));
  max=Math.max(error,max);count++;steps=[Math.min(steps[0],q.steps),Math.max(steps[1],q.steps)];
 }
 return {count,ringWords:count*4096,max,steps};
}
function verifyWindow(b,run,parse){
 const {m,d,U,F}=parse(b,run),f=Math.fround;let mem=new Map(d),inv=f(1/f(Math.sqrt(1023)));
 const sqrt=({pc,old,nr})=>{if(m[pc]!==0x1804||m[pc+1]!==0x12||m[pc+2]!==0x501d||m[pc+3]!==0x5ffe||m[pc+4]!==0x810c||m[pc+5]!==0xa4d0)throw Error("sqrt call ABI");nr[4]=U(old[13]);nr[0]=U(Math.sqrt(old[13]));return 9};
 const q=run(m,mem,0x125caf,0x125ce2,{0:U(inv),13:0,7:U(1)},[0xbc6c2,0xbcec2],0x125ce2,{[0x125cb6]:sqrt,[0x125cd0]:sqrt});
 let max=0;for(let i=0;i<2048;i++){let expected=f(f(Math.sqrt(Math.min(i,2047-i)))*inv),err=Math.abs(F(mem.get(0xbc6c2+i))-expected);if(err!==0)throw Error("window "+i+" "+err);max=Math.max(max,err);}
 return {words:2048,max,steps:q.steps};
}
const b=readFileSync(process.argv[2]);
if(createHash('sha1').update('blob '+b.length+'\0').update(b).digest('hex')!=='8eaf2addc9f3caf84e311ba364ee6e7546ccd4e6')throw Error('wrong blob');
console.log(JSON.stringify({normal:verifyChorus(b,visaWindow,verifyReverb),controls:verifyChorusControls(b,visaWindow,verifyReverb),midside:verifyMidSide(b,visaWindow,verifyReverb),detune:verifyDetune(b,visaWindow,verifyReverb),window:verifyWindow(b,visaWindow,verifyReverb)},null,2));
