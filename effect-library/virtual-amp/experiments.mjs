// Research only. Run: node experiments.mjs
import {models,defaults,analytic,hermite,createStage} from './reference.mjs';
const cases=[
  [
    "clean",
    {}
  ],
  [
    "crunch",
    {
      "Rk": 2700,
      "Ck": 6.8e-7
    }
  ],
  [
    "cold",
    {
      "Rk": 10000,
      "Ck": 0
    }
  ],
  [
    "cold39k",
    {
      "Rk": 39000,
      "Ck": 0
    }
  ],
  [
    "follower",
    {
      "Ra": 0,
      "Rk": 100000,
      "Ck": 0,
      "Cin": 0,
      "Rs": 1000,
      "dc": 150,
      "out": "k"
    }
  ]
];
function linear(fn,lo=-16,hi=16,step=1/32){
 const n=Math.round((hi-lo)/step)+1,data=new Float32Array(n);
 for(let i=0;i<n;i++)data[i]=fn(lo+i*step)[0];
 let misses=0;
 return {bytes:data.byteLength,misses:()=>misses,evalAt(x){
  if(x<lo||x>hi){misses++;return fn(x);}
  const q=(x-lo)/step,i=Math.min(n-2,Math.floor(q)),d=data[i+1]-data[i];
  return [data[i]+(q-i)*d,d/step];
 }};
}

function signal(i,fs,p){
 const t=i/fs,band=Math.min(3,Math.floor(t/.012)),amp=[.1,1,4,8][band];
 return (p.dc||0)+amp*(.8*Math.sin(2*Math.PI*733*t)+.2*Math.sin(2*Math.PI*1379*t));
}

function lutStudy(){
 const modes=[];
 for(const kind of ["linear","hermite"])for(const step of [1/4,1/8,1/16,1/32]){
  modes.push({kind,step,bytes:0,maxRelativeRms:0,maxPeakV:0,maxIterations:0,misses:0,failures:[],worstCase:""});
 }
 const envelope=[];
 for(const fs of [48828.125,4*48828.125])for(const [name,p] of cases){
  const n=Math.floor(.048*fs),s=createStage(p,fs),ref=new Float64Array(n),hist=Array(51).fill(0);
  let minIa=0,maxIa=0,minVak=Infinity,minVgk=Infinity,maxVgk=-Infinity,energy=0;
  for(let i=0;i<n;i++){
   const x=s.step(signal(i,fs,p));ref[i]=x.out;energy+=x.out*x.out;
   minIa=Math.min(minIa,x.ik-x.ig);maxIa=Math.max(maxIa,x.ik-x.ig);minVak=Math.min(minVak,x.vak);minVgk=Math.min(minVgk,x.vgk);maxVgk=Math.max(maxVgk,x.vgk);hist[x.iters]++;
  }
  envelope.push({fs,name,n,minIa,maxIa,minVak,minVgk,maxVgk,iterations:hist.slice(0,hist.findLastIndex(x=>x>0)+1)});
  for(const mode of modes){
   const f=mode.kind==="linear"?linear:hermite,tables=analytic(models.RSD1).map(fn=>f(fn,-16,16,mode.step));
   mode.bytes=tables.reduce((a,t)=>a+t.bytes,0);
   try{
    const b=createStage(p,fs,"TR",models.RSD1,tables.map(t=>t.evalAt));
    let err=0,peak=0,maxIter=0;
    for(let i=0;i<n;i++){const y=b.step(signal(i,fs,p)),e=y.out-ref[i];err+=e*e;peak=Math.max(peak,Math.abs(e));maxIter=Math.max(maxIter,y.iters);}
    const rr=Math.sqrt(err/Math.max(1e-30,energy));
    if(rr>mode.maxRelativeRms){mode.maxRelativeRms=rr;mode.worstCase=`${name}@${fs}`;}
    mode.maxPeakV=Math.max(mode.maxPeakV,peak);mode.maxIterations=Math.max(mode.maxIterations,maxIter);
   }catch(e){mode.failures.push({fs,name,error:String(e)});}
   mode.misses+=tables.reduce((a,t)=>a+t.misses(),0);
  }
 }
 return {modes,envelope};
}

function korenPlate(vg,va){
 // Original Koren 12AX7 plate-current formula; no grid current comparison here.
 const t=600*(1/100+vg/Math.sqrt(300+va*va)),sp=Math.max(t,0)+Math.log1p(Math.exp(-Math.abs(t))),E=Math.max(0,va*sp/600);
 return 2*Math.pow(E,1.4)/1060;
}

function physicsStudy(){
 const f=analytic(models.RSD1),rows=[];
 for(const va of [0,5,20,100,300])for(const vg of [-2,0,1,3]){
  const ik=f[0](vg+va/models.RSD1.mu)[0],ig=f[1](vg)[0];rows.push({va,vg,dempwolfIa:ik-ig,dempwolfIg:ig,korenIa:korenPlate(vg,va)});
 }
 const stress=[];
 for(const dc of [0,2,5,10,20,40]){
  const p={B:250,Ra:100e3,Rk:820,Ck:25e-6,Cin:0,Rs:1000,dc};
  try{const x=createStage(p).bias,vg=x.v[1]-x.v[3],va=x.v[2]-x.v[3];stress.push({dc,va,vg,ia:x.ik-x.ig,ig:x.ig});}catch(e){stress.push({dc,error:String(e)});}
 }
 return {rows,stress};
}
console.log(JSON.stringify({lut:lutStudy(),physics:physicsStudy()},null,2));
