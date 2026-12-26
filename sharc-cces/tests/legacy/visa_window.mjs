function visaWindow(m,mem,start,end,registers={},traceRange=[0x80a412,0x83a412],limit=end,overrides={}){
 const v=new DataView(new ArrayBuffer(4)),U=f=>{v.setFloat32(0,f);return v.getUint32(0)},F=u=>{v.setUint32(0,u);return v.getFloat32(0)},h=n=>n.toString(16),sx=(n,k)=>n>=2**(k-1)?n-2**k:n;
 let R=new Uint32Array(128),pc=start,flags={z:false,n:false,sv:false,sz:false},next=null,slots=0,steps=0,loop=null;
 R[22]=0x1000000;R[23]=0x1000000;R[37]=0;R[38]=1;R[39]=0xffffffff;for(let [k,x] of Object.entries(registers))R[k]=x;
 const advance=(old,i,delta)=>{let a=(old[i]+delta)>>>0,L=old[48+i-16],B=old[64+i-16];return L?B+((a-B)%L+L)%L:a};
 const events=[],set=(a,x)=>{mem.set(a,x>>>0);if(a>=traceRange[0]&&a<traceRange[1])events.push(["W",a,F(x),h(pc)])},read=a=>{if(!mem.has(a))throw Error("uninitialized DM "+h(a)+" at "+h(pc));let x=mem.get(a);if(a>=traceRange[0]&&a<traceRange[1])events.push(["R",a,F(x),h(pc)]);return x};
 function cond(c){switch(c){case 0:return flags.z;case 1:return flags.n;case 2:return flags.n||flags.z;case 7:return flags.sv;case 8:return flags.sz;case 16:return !flags.z;case 17:return !flags.n;case 18:return !flags.n&&!flags.z;case 20:return !flags.av;case 23:return !flags.sv;case 24:return !flags.sz;case 31:return true;default:throw Error("condition "+c+" at "+h(pc))}}
 function fl(a){flags.z=a===0;flags.n=a<0}
 function comp(c,z,old,nr){
  if(c===63||(c===0&&z===0))return;let n=z>>8&15,x=z>>4&15,y=z&15,g=c&15,o=z>>12,unit=c>>4&3,a=old[x],b=old[y],f=F(a),q=F(b);
  if(c&64){let mul=F(old[z>>6&3])*F(old[4+(z>>4&3)]),ax=F(old[8+(z>>2&3)]),ay=F(old[12+(z&3)]);nr[o]=U(mul);if((c&63)===24)nr[n]=U(ax+ay);else if((c&63)===25)nr[n]=U(ax-ay);else throw Error("multifunc "+h(pc)+" "+h(c));fl(F(nr[n]));return}
  if(unit===1&&g===3&&o===0){nr[n]=U(f*q);return}
  if(unit===1&&g===4&&o===8){nr[n]=Number((BigInt(a)*BigInt(b))>>32n);return} // UUF upper 32, no signed-fraction shift
  if(unit===1&&g===7&&o===0){nr[n]=Math.imul(a,b);return}
  if(unit===2&&g===0&&o===0){let s=b|0;nr[n]=s>=32||s<=-32?0:s>=0?a<<s:a>>>-s;flags.sz=nr[n]===0;flags.sv=false;return}
  if(unit===2&&g===8&&o===8){nr[n]=Math.clz32(a);flags.sv=a===0;flags.sz=nr[n]===0;return}
  if(unit!==0)throw Error("unit "+h(pc)+" "+h(c)+" "+h(z));
  switch(g*16+o){
   case 0x01:nr[n]=a+b;fl(nr[n]|0);break;case 0x02:nr[n]=a-b;fl(nr[n]|0);break;
   case 0x0a:fl((a|0)-(b|0));break;case 0x0b:fl(a-b);break;
   case 0x29:nr[n]=a+1;fl(nr[n]|0);break;case 0x70:nr[n]=Math.imul(a,b);break;case 0x30:nr[n]=Math.abs(a|0);fl(nr[n]|0);break;
   case 0x81:nr[n]=U(f+q);fl(F(nr[n]));break;case 0x82:nr[n]=U(f-q);fl(F(nr[n]));break;
   case 0x8a:fl(f-q);break;case 0xa1:nr[n]=a;fl(f);break;case 0xb0:nr[n]=U(Math.abs(f));fl(F(nr[n]));break;case 0xa2:nr[n]=U(-f);fl(-f);break;
   case 0x21:nr[n]=a;fl(a|0);break;case 0x22:nr[n]=-a;fl(nr[n]|0);break;
   case 0xe2:nr[n]=U(Math.max(f,q));fl(F(nr[n]));break;case 0xbd:nr[n]=U(f*2**(b|0));fl(F(nr[n]));break;case 0xca:nr[n]=U(a|0);fl(F(nr[n]));break;case 0xcd:nr[n]=Math.trunc(f);fl(nr[n]|0);break;
   default:throw Error("compute "+h(pc)+" "+h(g*16+o)+" "+h(z))}
 }
 while(pc!==end){
  if(++steps>10000||pc<start||pc>limit)throw Error("PC "+h(pc)+" expected "+h(end));
  let w=m[pc],y=m[pc+1]??0,z=m[pc+2]??0,a=(w*65536+y)>>>0,old=R.slice(),nr=R.slice(),n=1,delayed=next!==null;
  if(overrides[pc]){n=overrides[pc]({pc,m,old,nr,mem,read,set,comp,events,U,F,flags});}
  else if(w===1){}
  else if(w===0x1607||w===0x1604){n=3;let i=16+(w&7);nr[i]=old[i]+(y*65536+z|0)}
  else if((w&0xff00)===0x0f00){n=w&128?2:3;nr[w&127]=n===2?sx(y,16):y*65536+z;if((w&127)>=64&&(w&127)<80)nr[(w&127)-48]=nr[w&127];}
  else if((w&0xfe00)===0x1000){n=3;let ad=y*65536+z,k=w&127;if(w&256)set(ad,old[k]);else nr[k]=read(ad)}
  else if((w&0xff00)===0x0100){if(w&128){n=2;comp(w&127,y,old,nr)}else{n=3;if(cond(w>>1&31))comp(y&127,z,old,nr)}}
  else if(w===0x023e){n=3;let op=y&63,sh=sx(z>>8,8),dst=z>>4&15,src=z&15;if(y===0x1010){let len=(y>>11&15)*4+(z>>>14);nr[dst]=(old[src]>>>(z>>8&63))&(2**len-1);}else{if(op!==0)throw Error("shift "+h(pc)+" "+h(y));nr[dst]=sh<0?old[src]>>>-sh:old[src]<<sh;}flags.sz=nr[dst]===0;flags.sv=false}
  else if(w===0x857e&&y===0x1810&&z===0x8011){n=3;nr[1]=old[1]&16383;nr[0]=read(old[18]);nr[18]=old[18]+old[37];flags.sz=nr[1]===0;flags.sv=false}
  else if((w&0xf800)===0x7000){n=(y&127)===63?2:3;let src=((a>>>22)&31)*4+((a>>>15)&3),dest=a>>>7&127;if(cond(a>>>17&31)){comp(y&127,z,old,nr);nr[dest]=old[src];if(dest>=64&&dest<80)nr[dest-48]=nr[dest]}}
  else if((w&0xf000)===0x6000){n=(y&127)===63?2:3;let idx=16+(w>>9&7),off=sx(a>>>11&63,6),reg=a>>>7&15,post=!!(w&64),ad=post?old[idx]:(old[idx]+off)>>>0;if(cond(a>>>17&31)){comp(y&127,z,old,nr);if(w&128)set(ad,old[reg]);else nr[reg]=read(ad);if(post)nr[idx]=old[idx]+off}}
  else if((w&0xe000)===0x2000){n=(y&127)===63?2:3;let di=16+(w>>9&7),dm=32+(w>>6&7),dr=w>>1&15,pi=24+(a>>>14&7),pm=40+(a>>>11&7),pr=a>>>7&15;comp(y&127,z,old,nr);if(w&0x1000)set(old[di],old[dr]);else nr[dr]=read(old[di]);if(w&32)set(old[pi],old[pr]);else nr[pr]=read(old[pi]);nr[di]=advance(old,di,old[dm]|0);nr[pi]=advance(old,pi,old[pm]|0);}
  else if((w&0xe000)===0x4000){n=(y&127)===63?2:3;let idx=16+(w>>9&7)+(w&1?8:0),mod=32+(w>>6&7)+(w&1?8:0),reg=a>>>7&127,post=!!(w&0x1000),ad=post?old[idx]:(old[idx]+old[mod])>>>0;if(cond(a>>>17&31)){comp(y&127,z,old,nr);if(y&0x8000)set(ad,old[reg]);else nr[reg]=read(ad);if(post)nr[idx]=advance(old,idx,old[mod]|0)}}
  else if((w&0xf000)===0xc000){let o=w>>8&15,n=w>>4&15,x=w&15;switch(o){case 0:nr[n]=old[n]+old[x];fl(nr[n]|0);break;case 1:nr[n]=old[n]-old[x];fl(nr[n]|0);break;case 2:nr[n]=old[x];fl(nr[n]|0);break;case 3:fl((old[n]|0)-(old[x]|0));break;case 5:nr[n]=old[x]+1;fl(nr[n]|0);break;case 7:nr[n]=Math.imul(old[n],old[x]);break;case 6:nr[n]=old[x]-1;fl(nr[n]|0);break;case 8:nr[n]=U(F(old[n])+F(old[x]));fl(F(nr[n]));break;case 9:nr[n]=U(F(old[n])-F(old[x]));fl(F(nr[n]));break;case 10:nr[n]=U(old[x]|0);fl(F(nr[n]));break;case 11:fl(F(old[n])-F(old[x]));break;case 15:nr[n]=U(F(old[n])*F(old[x]));break;default:throw Error("short "+h(pc)+" "+h(w))}}
  else if((w&0xf000)===0xa000){n=3;let idx=16+(w>>9&7),reg=w&127,ad=(old[idx]+(y*65536+z|0))>>>0;if(w&256)set(ad,old[reg]);else nr[reg]=read(ad)}
  else if((w&0xf000)===0x9000&&((w>>2)&7)===2){n=2;let idx=16+(w>>9&7),reg=(a>>>7)&127,off=sx(y&127,7),ad=(old[idx]+off)>>>0;if(w&256)set(ad,old[reg]);else nr[reg]=read(ad)}
  else if((w&0xf000)===0x9000&&(w&16)){let idx=16+(w>>9&7),mod=32+(w>>6&7),reg=w&15,ad=old[idx];if(w&32)set(ad,old[reg]);else nr[reg]=read(ad);nr[idx]=advance(old,idx,old[mod]|0)}
  else if((w&0xff00)===0x0400){n=(y&127)===63?2:3;let idx=16+(a>>>14&7)+(w&64?8:0),mod=32+(a>>>11&7)+(w&64?8:0);if(cond(w>>1&31)){comp(y&127,z,old,nr);nr[idx]=advance(old,idx,old[mod]|0)}}
  else if(w===0x1422&&y===1&&z===0){n=3;nr[114]=old[114]&~0x10000}
  else if((w&0xff00)===0x0d00){n=3;if(loop)throw Error('nested loop');loop={start:pc+3,end:pc+sx((y&255)*65536+z,24),left:old[w&127]}}
  else if((w&0xff00)===0x0c00){n=3;if(loop)throw Error("nested loop");loop={start:pc+3,end:pc+sx((y&255)*65536+z,24),left:(w&255)*256+(y>>8)}}
  else if(w===0x083f&&(y&127)===63){n=old[24+(a>>>14&7)]+(old[40+(a>>>11&7)]|0)-pc;}
  else if((w&0xff00)===0x0700){if(delayed)throw Error("branch in slot");n=3;let take=cond(w>>1&31),target=pc+sx((y&255)*65536+z,24);if(y&0x400){next=take?target:-1;slots=2}else if(take)n=target-pc}
  else throw Error("instruction "+h(pc)+" "+h(w));
  R=nr;let prev=pc;pc+=n;if(delayed&&--slots===0){if(next>=0)pc=next;next=null}if(loop&&prev===loop.end){if(--loop.left>0)pc=loop.start;else loop=null}
 }
 return {steps,events,R};
}





















export {visaWindow};
