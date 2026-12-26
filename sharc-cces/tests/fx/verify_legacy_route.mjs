import {readFileSync} from 'node:fs';
import {createHash} from 'node:crypto';
function verifyRoute(b){
 let p=1536,m={};const u=p=>(b[p]+b[p+1]*256+b[p+2]*65536+b[p+3]*16777216)>>>0;
 if(b.length!==178884)throw Error("wrong size");
 while(p<0x2b4b8){let t=u(p),n=u(p+4),a=u(p+8);if(![1,3,4].includes(t)||!n)throw Error("record");
  let size=t===3?Math.ceil(n/2)*4:t===4?n*4:0;
  if(p+12+size>0x2b4b8)throw Error("boundary");
  if(t===3)for(let i=0;i<n;i++)m[a+i]=b[p+12+2*i]+256*b[p+13+2*i];
  p+=12+size;
 }
 let checks=0;
 function ck(pc,...w){if(w.some((v,i)=>m[pc+i]!==v))throw Error("parcel "+pc.toString(16));checks++}
 function branch(pc,cond,take,target){ck(pc,cond,m[pc+1],m[pc+2]);let off=((m[pc+1]&255)<<16)|m[pc+2];if(off&0x800000)off-=0x1000000;if(pc+off!==target)throw Error("target "+pc.toString(16));return take?target:pc+3;}
 // mode word loaded directly by ID27; register comparisons and BTGL bit2.
 ck(0x125c36,0x1104,0x000b,0x78d2);
 ck(0x1261be,0x1002,0x000b,0x78d2,0xc32d,0x0f81,0x0003);
 ck(0x1261c7,0x1002,0x000b,0x78d2,0xc321);
 ck(0x126213,0x1002,0x000b,0x78d2,0x01a8,0x8220);
 ck(0x1262b1,0x1002,0x000b,0x78d2,0xc32d);
 ck(0x1262b8,0x1002,0x000b,0x78d2,0x023e,0x0032,0x0222);
 ck(0x1262c1,0x1002,0x000b,0x7904,0x01a8,0x8220,0x0f0c,0x000b,0xd7a0);
 ck(0x1262cc,0x1002,0x000b,0x7902,0x01a8,0x8220);
 ck(0x12656b,0x1002,0x000b,0x78d2,0x01a8,0x8220);
 ck(0x126570,0x1002,0x000b,0x7902);
 ck(0x12657d,0x1002,0x000b,0x78d2,0x023e,0x0032,0x0222);
 ck(0x126586,0x1002,0x000b,0x78d2,0xc321);
 ck(0x1265cb,0x1002,0x000b,0x7903,0x01a8,0x8220);
 ck(0x1265e9,0x1002,0x000b,0x78d2,0x0f81,0x0003,0xc321,0x0f81,0x0005);
 ck(0x1265f4,0x1002,0x000b,0x78d2,0xc321);
 ck(0x1265fb,0x1002,0x000b,0x7904,0x01a8,0x8220,0x0f0c,0x000b,0xd7a0);
 ck(0x126606,0x1002,0x000b,0x7902,0x01a8,0x8220);
 ck(0x126713,0x1804,0x0012,0x53f6);
 ck(0x1267bc,0x1804,0x0012,0x53f6);
 ck(0x1267ef,0x1804,0x0012,0x53f6);
 let rows=[];
 for(let mode=0;mode<8;mode++)for(let amp=0;amp<2;amp++)for(let eq=0;eq<2;eq++)for(let cab=0;cab<2;cab++){
  let earlyAmp=branch(0x1261c4,0x0702,mode<2,0x1261ce)===0x1261ce;
  if(!earlyAmp)earlyAmp=branch(0x1261cb,0x0720,mode!==3,0x126213)===0x1261ce;
  earlyAmp=earlyAmp&&!!amp;
  let earlyCab=branch(0x12621b,0x072e,mode!==0,0x126238)===0x12621e&&!!cab;
  let earlyPresence=branch(0x1262b5,0x0702,mode<2,0x1262c1)===0x1262c1;
  if(!earlyPresence)earlyPresence=branch(0x1262be,0x0730,(mode^4)!==0,0x1262d4)===0x1262c1;
  earlyPresence=earlyPresence&&!!(amp||eq);
  let late=branch(0x126573,0x070e,mode===0,0x12660e)!==0x12660e;
  let lateAmp=false,lateCab=false,latePresence=false;
  if(late){
   if(branch(0x12657a,0x070e,amp===0,0x1265cb)!==0x1265cb){
    lateAmp=branch(0x126583,0x0710,(mode^4)===0,0x12658d)===0x12658d;
    if(!lateAmp)lateAmp=branch(0x12658a,0x0720,mode!==5,0x1265cb)===0x12658d;
   }
   lateCab=!!cab;
   latePresence=branch(0x1265f1,0x0700,mode===3,0x1265fb)===0x1265fb;
   if(!latePresence)latePresence=branch(0x1265f8,0x0720,mode!==5,0x12660e)===0x1265fb;
   latePresence=latePresence&&!!(amp||eq);
  }
  let pa=earlyAmp?"early":lateAmp?"late":"off",pr=earlyPresence?"early":latePresence?"late":"off",ca=earlyCab?"early":lateCab?"late":"off";
  if(earlyAmp&&lateAmp||earlyPresence&&latePresence||earlyCab&&lateCab)throw Error("duplicate stage");
  let expected=[amp?(mode<2||mode===3?"early":mode===4||mode===5?"late":"off"):"off",(amp||eq)?(mode<2||mode===4?"early":mode===3||mode===5?"late":"off"):"off",cab?(mode===0?"early":"late"):"off"];
  if([pa,pr,ca].some((v,i)=>v!==expected[i]))throw Error("mode "+mode);
  if(amp&&eq&&cab)rows.push({mode,pa,presence:pr,cab:ca});
 }
 return {cases:64,checks,rows};
}
const b=readFileSync(process.argv[2]);
if(createHash('sha1').update('blob '+b.length+'\0').update(b).digest('hex')!=='8eaf2addc9f3caf84e311ba364ee6e7546ccd4e6')throw Error('wrong blob');
console.log(JSON.stringify(verifyRoute(b),null,2));
