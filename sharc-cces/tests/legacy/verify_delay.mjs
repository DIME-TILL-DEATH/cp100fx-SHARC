// Restricted Delay instruction window; remainder helper abstracted, no full SHARC emulation.
import {readFileSync} from 'node:fs';
import {createHash} from 'node:crypto';
function verifyDelay(b){
 const u=p=>(b[p]+b[p+1]*256+b[p+2]*65536+b[p+3]*16777216)>>>0;
 let m={},p=1536;while(p<0x2b4b8){let t=u(p),n=u(p+4),a=u(p+8);if(t===3)for(let i=0;i<n;i++)m[a+i]=b[p+12+2*i]+256*b[p+13+2*i];p+=12+(t===3?Math.ceil(n/2)*4:t===4?n*4:0)}
 const v=new DataView(new ArrayBuffer(4)),U=f=>{v.setFloat32(0,f);return v.getUint32(0)},F=u=>{v.setUint32(0,u);return v.getFloat32(0)},h=n=>n.toString(16),sx=(n,k)=>n>=2**(k-1)?n-2**k:n,base=0x77264c;
 function run(t){
  const {N,w,r,k,frac,offset,reverse,hp,lp}=t;
  let R=new Uint32Array(128),mem=new Map(),pc=0x1271d7,flags={z:false,n:false,sv:false,sz:false},next=null,slots=0,steps=0,calls=[];
  const set=(a,x)=>mem.set(a,x>>>0),sf=(a,x)=>set(a,U(x)),read=a=>{if(!mem.has(a))throw Error("uninitialized DM "+h(a)+" at "+h(pc));return mem.get(a)},rf=a=>F(read(a));
  for(let i=0;i<65536;i++)sf(base+i,Math.sin(i*.071+1)*.4+Math.cos(i*.023)*.13);
  R[4]=k;R[6]=k;R[7]=U(frac);R[9]=U(.37);R[10]=U(1);R[11]=w;R[3]=U(4294967296);R[37]=0;R[38]=1;R[39]=0xffffffff;
  for(let [a,x] of [[0x782654,r],[0x772631,N],[0x772632,offset],[0x782660,reverse],[0x77263b,hp],[0x77263c,lp]])set(a,x);
  for(let [a,x] of [[0x772635,.25],[0x772637,.8],[0x772636,.7],[0x772638,.4],[0x772630,.6],[0x77262f,.35],[0x77262e,.72],[0xc005c,.82],[0xc005d,-.82],[0xc005e,.64],[0xc0058,.17],[0xc0059,.17],[0xc005a,.66],[0x782659,.12],[0x78265d,-.04],[0x782657,-.19],[0x78265b,.09]])sf(a,x);
  const old= new Map(mem),of=a=>F(old.get(a)),sval=i=>of(base+i);
  function cond(c){switch(c){case 0:return flags.z;case 1:return flags.n;case 2:return flags.n||flags.z;case 7:return flags.sv;case 8:return flags.sz;case 16:return !flags.z;case 17:return !flags.n;case 18:return !flags.n&&!flags.z;case 23:return !flags.sv;case 24:return !flags.sz;case 31:return true;default:throw Error("condition "+c+" at "+h(pc))}}
  function fl(a){flags.z=a===0;flags.n=a<0}
  function comp(c,z,old,nr){
   if(c===63)return;let n=z>>8&15,x=z>>4&15,y=z&15,g=c&15,o=z>>12,unit=c>>4&3,a=old[x],b=old[y],f=F(a),q=F(b);
   if(c&64){let mul=F(old[z>>6&3])*F(old[4+(z>>4&3)]),ax=F(old[8+(z>>2&3)]),ay=F(old[12+(z&3)]);nr[o]=U(mul);if((c&63)===24)nr[n]=U(ax+ay);else if((c&63)===25)nr[n]=U(ax-ay);else throw Error("multifunc "+h(pc));fl(F(nr[n]));return}
   if(unit===1&&g===3&&o===0){nr[n]=U(f*q);return}
   if(unit===2&&g===8&&o===8){nr[n]=Math.clz32(a);flags.sv=a===0;flags.sz=nr[n]===0;return}
   if(unit!==0)throw Error("unit "+h(pc)+" "+h(c)+" "+h(z));
   switch(g*16+o){case 0x01:nr[n]=a+b;fl(nr[n]|0);break;case 0x02:nr[n]=a-b;fl(nr[n]|0);break;case 0x0a:fl((a|0)-(b|0));break;case 0x0b:fl(a-b);break;case 0x29:nr[n]=a+1;fl(nr[n]|0);break;case 0x30:nr[n]=Math.abs(a|0);fl(nr[n]|0);break;case 0x81:nr[n]=U(f+q);fl(F(nr[n]));break;case 0x82:nr[n]=U(f-q);fl(F(nr[n]));break;case 0x8a:fl(f-q);break;case 0xa1:nr[n]=a;fl(f);break;case 0xa2:nr[n]=U(-f);fl(-f);break;case 0x21:nr[n]=a;fl(a|0);break;case 0x22:nr[n]=-a;fl(nr[n]|0);break;case 0xca:nr[n]=U(a|0);fl(F(nr[n]));break;default:throw Error("compute "+h(pc)+" "+h(g*16+o)+" "+h(z))}
  }
  while(pc!==0x127135){
   if(++steps>250||pc<0x1271d7||pc>0x127337)throw Error("PC "+h(pc));
   let w=m[pc],y=m[pc+1]??0,z=m[pc+2]??0,a=(w*65536+y)>>>0,old=R.slice(),nr=R.slice(),n=1,delayed=next!==null;
   if(w===1){}
   else if((w&0xff00)===0x0f00){n=w&128?2:3;nr[w&127]=n===2?sx(y,16):y*65536+z;}
   else if((w&0xfe00)===0x1000){n=3;let ad=y*65536+z,k=w&127;if(w&256)set(ad,old[k]);else nr[k]=read(ad)}
   else if((w&0xff00)===0x0100){if(w&128){n=2;comp(w&127,y,old,nr)}else{n=3;if(cond(w>>1&31))comp(y&127,z,old,nr)}}
   else if(w===0x023e){n=3;let op=y&63,sh=sx(z>>8,8),dst=z>>4&15,src=z&15;if(op!==0||sh!==-7)throw Error("shift "+h(pc));nr[dst]=old[src]>>>7;flags.sz=nr[dst]===0;flags.sv=false}
   else if((w&0xf800)===0x7000){n=(y&127)===63?2:3;let src=((a>>>22)&31)*4+((a>>>15)&3),dest=a>>>7&127;if(cond(a>>>17&31)){comp(y&127,z,old,nr);nr[dest]=old[src]}}
   else if((w&0xe000)===0x4000){n=(y&127)===63?2:3;let idx=16+(w>>9&7)+(w&1?8:0),mod=32+(w>>6&7)+(w&1?8:0),reg=a>>>7&127,post=!!(w&0x1000),ad=post?old[idx]:(old[idx]+old[mod])>>>0;if((a>>>17&31)!==31)throw Error("mem condition "+h(pc));comp(y&127,z,old,nr);if(y&0x8000)set(ad,old[reg]);else nr[reg]=read(ad);if(post)nr[idx]=old[idx]+old[mod]}
   else if((w&0xf000)===0xc000){let o=w>>8&15,n=w>>4&15,x=w&15;switch(o){case 0:nr[n]=old[n]+old[x];fl(nr[n]|0);break;case 2:nr[n]=old[x];fl(nr[n]|0);break;case 3:fl((old[n]|0)-(old[x]|0));break;case 5:nr[n]=old[x]+1;fl(nr[n]|0);break;case 6:nr[n]=old[x]-1;fl(nr[n]|0);break;case 8:nr[n]=U(F(old[n])+F(old[x]));fl(F(nr[n]));break;case 9:nr[n]=U(F(old[n])-F(old[x]));fl(F(nr[n]));break;case 10:nr[n]=U(old[x]|0);fl(F(nr[n]));break;case 15:nr[n]=U(F(old[n])*F(old[x]));fl(F(nr[n]));break;default:throw Error("short "+h(pc)+" "+h(w))}}
   else if(w===0x1804&&y===0x12&&z===0xd924){
    // CJUMP helper: validate return label, abstract its math as R1=R4%R8.
    let a=m[pc+3],bb=m[pc+4],cc=m[pc+5];if(a===0x5ffe){comp(bb&127,cc,old,nr);n=6}else if(a===0x9ff2){n=4}else throw Error("call slot "+h(pc));
    if(m[pc+n]!==0x9fc0||m[pc+n+1]!==0x12||m[pc+n+2]!==pc+n+2-0x120000)throw Error("return label "+h(pc));
    if(nr[8]!==N)throw Error("divisor "+nr[8]+" at "+h(pc));calls.push(nr[4]);nr[1]=nr[4]%nr[8];n+=3;
   }
   else if((w&0xff00)===0x0700){if(delayed)throw Error("branch in slot");n=3;let take=cond(w>>1&31),target=pc+sx((y&255)*65536+z,24);if(y&0x400){next=take?target:-1;slots=2}else if(take)n=target-pc}
   else throw Error("instruction "+h(pc)+" "+h(w));
   R=nr;pc+=n;if(delayed&&--slots===0){if(next>=0)pc=next;next=null}
  }
  let rev=sval(r),gap=Math.abs(w-r);if(gap<=128)rev*=gap/128;if(r<128)rev*=r/127;if(r>((N-128)>>>0))rev*=(N-r)/128;
  const interp=i=>sval(i%N)*(1-frac)+sval((i+1)%N)*frac;
  let fwd=interp(k),first=reverse?rev:fwd,second=(offset===0||offset===N)?0:interp(k+offset),fb=fwd;
  const hpy=first*of(0xc005c)+of(0x782659)*of(0xc005d)+of(0x78265d)*of(0xc005e);
  const lpy=first*of(0xc0058)+of(0x782657)*of(0xc0059)+of(0x78265b)*of(0xc005a);
  if(hp)fb=hpy;if(lp)fb=lpy;
  const exp=[rev,first,second,fb,first*of(0x772635)+second*of(0x772636)*of(0x772630),first*of(0x772637)+second*of(0x772638)*of(0x772630),F(U(.37))*of(0x77262f)+fb*of(0x77262e)];
  const act=[rf(0x782651),rf(0x78264e),rf(0x78264f),rf(0x782650),rf(0x78264c),rf(0x78264d),rf(base+w)];
  let error=Math.max(...act.map((x,i)=>Math.abs(x-exp[i])));
  if(error>1e-6||read(0x782653)!==(w+1>=N?0:w+1)||read(0x782654)!==(r===0?N-1:r-1)||JSON.stringify(calls)!==JSON.stringify([k,k+1,k+offset,k+offset+1]))throw Error(JSON.stringify({t,act,exp,error,calls,cursors:[read(0x782653),read(0x782654)],steps}));
  if(hp&&Math.abs(rf(0x78265d)-hpy)>1e-6||lp&&Math.abs(rf(0x78265b)-lpy)>1e-6)throw Error("filter history");
  return {act,error,steps,calls};
 }
 let max=0,count=0,fixture;for(let reverse=0;reverse<2;reverse++)for(let hp=0;hp<2;hp++)for(let lp=0;lp<2;lp++)for(const p of [{N:240,w:10,r:8,k:238,frac:.25,offset:60},{N:240,w:239,r:239,k:240,frac:.75,offset:240},{N:24,w:0,r:0,k:23,frac:.5,offset:0},{N:65520,w:65519,r:65499,k:65540,frac:.9,offset:32000},{N:240,w:511,r:127,k:520,frac:.1,offset:1}]){
  const result=run({...p,reverse,hp,lp});if(!fixture&&reverse&&hp&&lp)fixture={params:{...p,reverse,hp,lp},...result};max=Math.max(max,result.error);count++;
 }
 return {cases:count,max,fixture,outputs:["reverse","first","second","feedback","A","B","ring_write"]};
}
const b=readFileSync(process.argv[2]);
if(createHash('sha1').update('blob '+b.length+'\0').update(b).digest('hex')!=='8eaf2addc9f3caf84e311ba364ee6e7546ccd4e6')throw Error('wrong blob');
console.log(JSON.stringify(verifyDelay(b),null,2));
