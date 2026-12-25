// Limited original-LDR ER straight-line interpreter. Not a SHARC CPU simulator.
// Usage: node sharc-cces/tests/legacy/verify_er.mjs path/to/Pangaea_CP100FX_1.ldr
// See docs/legacy_firmware/modulation-er-reconstruction.md.
import { readFileSync } from 'node:fs';
import { createHash } from 'node:crypto';
function verifyEr(b){
 const u=p=>(b[p]+b[p+1]*256+b[p+2]*65536+b[p+3]*16777216)>>>0;
 let m={},d={},p=1536;while(p<0x2b4b8){let t=u(p),n=u(p+4),a=u(p+8);if(t===3)for(let i=0;i<n;i++)m[a+i]=b[p+12+2*i]+256*b[p+13+2*i];if(t===4)for(let i=0;i<n;i++)d[a+i]=u(p+12+4*i);p+=12+(t===3?Math.ceil(n/2)*4:t===4?n*4:0)}
 const v=new DataView(new ArrayBuffer(4)),U=f=>{v.setFloat32(0,f);return v.getUint32(0)},F=u=>{v.setUint32(0,u);return v.getFloat32(0)},h=n=>n.toString(16);
 const sx=(n,k)=>n>=2**(k-1)?n-2**k:n,base=0xb7e7e,taps=Array.from({length:30},(_,i)=>d[0xb7e58+i]),weights=[[17,14,7,11,11,6,5,8,4,4,7,4,4,3,3],[15,13,12,6,10,6,8,5,5,4,4,4,4,6,3]];
 if(b.length!==178884||p!==0x2b4b8||taps.some(x=>!Number.isInteger(x)))throw Error("unexpected LDR");
 function run(seed,scale){
  let mem={},R=new Uint32Array(128),cursor=(seed*173)%16384,N=0;R[37]=0;R[38]=1;R[39]=0xffffffff;R[22]=0x1000000;mem[0xffffff]=0x123456; // synthetic caller's saved register
  for(let i=0;i<16384;i++)mem[base+i]=U(Math.sin(i*1.738+seed)*0.25);
  mem[0xbbe7e]=cursor;mem[0xbbe7f]=U(.12*seed);let ts=taps.map(t=>Math.trunc(t*scale));for(let i=0;i<30;i++)mem[0xbbe86+i]=ts[i];let expected={...mem};
  let pc=0x12764f;const read=a=>{if(!Object.hasOwn(mem,a))throw Error("uninitialized DM "+h(a)+" at "+h(pc));return mem[a]};const write=(a,x)=>{mem[a]=x>>>0};
  function comp(c,z,old,newR){
   if(c===63)return;let n=z>>8&15,x=z>>4&15,y=z&15,g=c&15,o=z>>12,unit=c>>4&3,a=old[x],b=old[y],f=F(a),q=F(b);
   if(c&64){let mul=F(old[z>>6&3])*F(old[4+(z>>4&3)]),ax=F(old[8+(z>>2&3)]),ay=F(old[12+(z&3)]);newR[o]=U(mul);if((c&63)===24)newR[n]=U(ax+ay);else if((c&63)===25)newR[n]=U(ax-ay);else throw Error("multifunc "+h(pc));return}
   if(unit===1&&g===3&&o===0){newR[n]=U(f*q);return}
   if(unit!==0)throw Error("unit "+h(pc));
   switch(g*16+o){case 0x01:newR[n]=a+b;break;case 0x02:newR[n]=a-b;break;case 0x81:newR[n]=U(f+q);break;case 0x82:newR[n]=U(f-q);break;case 0xa1:newR[n]=a;break;case 0xa2:newR[n]=U(-f);break;case 0x21:newR[n]=a;break;case 0x22:newR[n]=-a;break;case 0xca:newR[n]=U(a|0);break;case 0xcd:newR[n]=Math.trunc(f);break;default:throw Error("comp "+h(pc)+" "+h(g*16+o))}
  }
  while(pc<0x1278d9){
   let w=m[pc],y=m[pc+1]??0,z=m[pc+2]??0,a=(w*65536+y)>>>0,old=R.slice(),nr=R.slice(),n=1;
   if(w===1){}
   else if((w&0xff00)===0x0f00){n=w&128?2:3;nr[w&127]=n===2?sx(y,16):y*65536+z;}
   else if((w&0xfe00)===0x1000){n=3;let ad=y*65536+z,k=w&127;if(w&256)write(ad,old[k]);else nr[k]=read(ad)}
   else if((w&0xff00)===0x0100){if(w&128){n=2;comp(w&127,y,old,nr)}else{n=3;if((w>>1&31)!==31)throw Error("conditional compute");comp(y&127,z,old,nr)}}
   else if(w===0x023e){n=3;let len=((y>>11)&15)*4+(z>>14),sh=(z>>8)&63;if((y&63)!==0x10)throw Error("shift "+h(pc));nr[z>>4&15]=(old[z&15]>>>sh)&(2**len-1)}
   else if((w&0xf800)===0x7000){n=(y&127)===63?2:3;let src=((a>>>22)&31)*4+((a>>>15)&3),dest=a>>>7&127;if(((a>>>17)&31)!==31)throw Error("cond "+h(pc));comp(y&127,z,old,nr);nr[dest]=old[src]}
   else if((w&0xe000)===0x4000){n=(y&127)===63?2:3;let idx=16+(w>>9&7)+(w&1?8:0),mod=32+(w>>6&7)+(w&1?8:0),reg=a>>>7&127,post=!!(w&0x1000),ad=post?old[idx]:(old[idx]+old[mod])>>>0;comp(y&127,z,old,nr);if(y&0x8000)write(ad,old[reg]);else nr[reg]=read(ad);if(post)nr[idx]=old[idx]+old[mod]}
   else if((w&0xf000)===0x6000){n=(y&127)===63?2:3;let idx=16+(w>>9&7),off=sx(a>>>11&63,6),reg=a>>>7&15,post=!!(w&64),ad=post?old[idx]:(old[idx]+off)>>>0;comp(y&127,z,old,nr);if(w&128)write(ad,old[reg]);else nr[reg]=read(ad);if(post)nr[idx]=old[idx]+off}
   else if((w&0xf000)===0xc000){let o=w>>8&15,n=w>>4&15,x=w&15;switch(o){case 0:nr[n]=old[n]+old[x];break;case 1:nr[n]=old[n]-old[x];break;case 2:nr[n]=old[x];break;case 8:nr[n]=U(F(old[n])+F(old[x]));break;case 9:nr[n]=U(F(old[n])-F(old[x]));break;case 10:nr[n]=U(old[x]|0);break;case 15:nr[n]=U(F(old[n])*F(old[x]));break;default:throw Error("short "+h(pc))}}
   else throw Error("instruction "+h(pc));R=nr;pc+=n;N++;
  }
  if(pc!==0x1278d9||N!==236||m[pc]!==0x0720||m[pc+3]!==0x1108||m[pc+6]!==0x1108)throw Error("end "+h(pc));mem[0xbbe7f]=R[8];mem[0xbbe82]=R[8];
  const rd=o=>F(expected[base+((cursor+o)&0x3fff)]),wr=(o,a)=>{expected[base+((cursor+o)&0x3fff)]=U(a)};
  let acc=F(expected[0xbbe7f]),g=F(U(89/127));for(let [rdp,wrp] of [[16240,16137],[16320,16241],[16370,16321]]){acc-=rd(rdp)*g;wr(wrp,acc);acc*=g;acc+=rd(rdp)}wr(2,acc);
  let outs=[];for(let j=0;j<2;j++){acc=0;for(let i=0;i<15;i++)acc+=rd(ts[15*j+i])*F(U(weights[j][i]/127));wr(16377,acc);acc*=F(U(39/127));acc+=rd(j?16375:16372)*F(U(98/127));wr(j?16374:16371,acc);acc+=acc;wr(16377,acc);acc+=acc*F(U(64/127));outs.push(acc)}
  let actual=[F(mem[0xbbe81]),F(mem[0xbbe82])],maxMem=0;
  for(let i=0;i<16384;i++)maxMem=Math.max(maxMem,Math.abs(F(mem[base+i])-F(expected[base+i])));
  let maxOut=Math.max(...actual.map((x,i)=>Math.abs(x-outs[i])));
  if(!(maxOut<1e-6&&maxMem<1e-6))throw Error("comparison failed "+seed);
  return {N,actual,maxOut,maxMem};
 }
 const fixture=run(1,1);let maxOut=0,maxMem=0;for(let i=1;i<=10;i++){let q=run(i,.3+i*.35);maxOut=Math.max(maxOut,q.maxOut);maxMem=Math.max(maxMem,q.maxMem)}
 return {fixture,states:10,instructionsPerState:236,maxOut,maxMem};
}
const bytes=readFileSync(process.argv[2]);
const sha=createHash('sha1').update('blob '+bytes.length+'\0').update(bytes).digest('hex');
if(sha!=='8eaf2addc9f3caf84e311ba364ee6e7546ccd4e6')throw Error('wrong LDR git blob '+sha);
console.log(JSON.stringify(verifyEr(bytes),null,2));
