// CP100FX independent research; SI units. Dempwolf & Zölzer DAFx-2011 eq. 10–12, table 1.
const models={
  "RSD1": {
    "G": 0.002242,
    "mu": 103.2,
    "gamma": 1.26,
    "C": 3.4,
    "Gg": 0.0006177,
    "xi": 1.314,
    "Cg": 9.901,
    "Ig0": 8.025e-8
  },
  "RSD2": {
    "G": 0.002173,
    "mu": 100.2,
    "gamma": 1.28,
    "C": 3.19,
    "Gg": 0.0005911,
    "xi": 1.358,
    "Cg": 11.76,
    "Ig0": 4.527e-8
  },
  "EHX1": {
    "G": 0.001371,
    "mu": 86.9,
    "gamma": 1.349,
    "C": 4.56,
    "Gg": 0.0003263,
    "xi": 1.156,
    "Cg": 11.99,
    "Ig0": 3.917e-8
  }
};
const defaults={
  "B": 300,
  "Ra": 100000,
  "Rk": 1500,
  "Rg": 1000000,
  "Rs": 68000,
  "Rload": 1000000,
  "Cin": 2.2e-8,
  "Cout": 2.2e-8,
  "Ck": 0.000025,
  "Ca": 0,
  "Cs": 0,
  "Cg": 0,
  "Cga": 2.4e-12,
  "Cgk": 2.3e-12,
  "Cak": 9e-13,
  "out": "a",
  "dc": 0
};
function curve(x,G,C,p,offset=0){
 const t=C*x,e=Math.exp(-Math.abs(t)),s=(Math.max(t,0)+Math.log1p(e))/C,d=t>=0?1/(1+e):e/(1+e);
 return [G*Math.pow(s,p)+offset,G*p*Math.pow(s,p-1)*d];
}

function analytic(m){return [x=>curve(x,m.G,m.C,m.gamma),x=>curve(x,m.Gg,m.Cg,m.xi,m.Ig0)];}

function hermite(fn,lo=-16,hi=16,step=1/32){
 const n=Math.round((hi-lo)/step)+1,data=new Float32Array(2*n);
 for(let i=0;i<n;i++){const [v,d]=fn(lo+i*step);data[2*i]=v;data[2*i+1]=d;}
 let misses=0;
 const evalAt=x=>{
  if(x<lo||x>hi){misses++;return fn(x);}
  const q=(x-lo)/step,i=Math.min(n-2,Math.floor(q)),t=q-i,a=data[2*i],b=data[2*i+2],da=data[2*i+1]*step,db=data[2*i+3]*step;
  const c=3*(b-a)-2*da-db,d=2*(a-b)+da+db;
  return [a+t*(da+t*(c+t*d)),(da+t*(2*c+3*t*d))/step];
 };
 return {evalAt,bytes:data.byteLength,misses:()=>misses};
}

function dot(a,b){return a.reduce((s,x,i)=>s+x*b[i],0);}

function inverse(A){
 const n=A.length,M=A.map((r,i)=>[...r,...Array.from({length:n},(_,j)=>+(i===j))]);
 for(let j=0;j<n;j++){
  let k=j;for(let i=j+1;i<n;i++)if(Math.abs(M[i][j])>Math.abs(M[k][j]))k=i;
  [M[j],M[k]]=[M[k],M[j]];const q=M[j][j];if(Math.abs(q)<1e-20)throw Error("singular circuit");
  for(let l=0;l<2*n;l++)M[j][l]/=q;
  for(let i=0;i<n;i++)if(i!==j){const t=M[i][j];for(let l=0;l<2*n;l++)M[i][l]-=t*M[j][l];}
 }
 return M.map(r=>r.slice(n));
}

function prepare(p,fs,method,dc=false){
 // Node indices x,g,a,k,o; external nodes -1=ground,-2=B+,-3=Vin.
 const A=Array.from({length:5},()=>Array(5).fill(0)),known=[null,null,null,null,null],ext=[],caps=[],out=p.out==="k"?3:2;
 function stamp(i,j,g){
  if(g===0)return;
  if(i>=0){A[i][i]+=g;if(j>=0)A[i][j]-=g;else ext.push([i,j,g]);}
  if(j>=0){A[j][j]+=g;if(i>=0)A[j][i]-=g;else ext.push([j,i,g]);}
 }
 const R=(i,j,r)=>{if(!(r>0))throw Error("expected positive resistance");stamp(i,j,1/r);};
 const C=(i,j,c)=>{if(c>0){const g=dc?0:c*fs*(method==="TR"?2:1);stamp(i,j,g);caps.push({i,j,g,v:0,iold:0});}};
 if(p.Cin>0)C(0,-3,p.Cin);else known[0]=-3;
 R(0,1,p.Rs);R(1,-1,p.Rg);C(0,1,p.Cs);C(1,-1,p.Cg);
 if(p.Ra===0)known[2]=-2;else R(2,-2,p.Ra);
 C(2,-2,p.Ca);R(3,-1,p.Rk);C(3,-1,p.Ck);
 C(1,2,p.Cga);C(1,3,p.Cgk);C(2,3,p.Cak);
 if(p.Cout>0){C(out,4,p.Cout);R(4,-1,p.Rload);}else{known[4]=-1;R(out,-1,p.Rload);}
 const injections=[[0,0,-1,1,0],[0,-1,1,0,0]];
 for(let i=0;i<5;i++)if(known[i]!==null){A[i].fill(0);A[i][i]=1;for(const b of injections)b[i]=0;}
 const inv=inverse(A),L=injections.map(b=>inv.map(r=>dot(r,b)));
 return {p,fs,method,known,ext,caps,inv,L,out:p.Cout>0?4:out};
}

function createStage(opts={},fs=48000,method="TR",m=models.RSD1,curves=analytic(m)){
 const p={...defaults,...opts};
 if(!["TR","BE"].includes(method)||!(fs>0))throw Error("invalid method/rate");
 const weights=[[0,1,1/m.mu,-1-1/m.mu,0],[0,1,0,-1,0]],project=v=>weights.map(w=>dot(w,v));
 const c=prepare(p,fs,method),d=prepare(p,fs,method,true),K=c.L.map(project),Kd=d.L.map(project);
 // K[column][row]. F=z-z0-K*[Ik,Ig]. All voltages V, currents A.
 function solve(sys,km,u,z){
  const extV=j=>j===-2?p.B:j===-3?u:0,rhs=Array(5).fill(0);
  for(const [i,j,g] of sys.ext)rhs[i]+=g*extV(j);
  for(const cap of sys.caps){
   const h=cap.g*cap.v+(method==="TR"?cap.iold:0);
   if(cap.i>=0)rhs[cap.i]+=h;if(cap.j>=0)rhs[cap.j]-=h;
  }
  for(let i=0;i<5;i++)if(sys.known[i]!==null)rhs[i]=extV(sys.known[i]);
  const v0=sys.inv.map(r=>dot(r,rhs)),z0=project(v0);
  function ev(x){
   const [ik,dk]=curves[0](x[0]),[ig,dg]=curves[1](x[1]),f=x.map((v,i)=>v-z0[i]-km[0][i]*ik-km[1][i]*ig);
   return {ik,ig,dk,dg,f,n:Math.max(...f.map(Math.abs))};
  }
  let e=ev(z),iters=0;
  while(e.n>1e-10&&iters<50){
   const a=1-km[0][0]*e.dk,b=-km[1][0]*e.dg,cc=-km[0][1]*e.dk,dd=1-km[1][1]*e.dg,det=a*dd-b*cc;
   if(!Number.isFinite(det)||Math.abs(det)<1e-14)throw Error("singular nonlinear Jacobian");
   const dx=(dd*e.f[0]-b*e.f[1])/det,dy=(a*e.f[1]-cc*e.f[0])/det;
   let accepted=false;
   for(let j=0;j<20;j++){
    const s=2**(-j),zz=[z[0]-s*dx,z[1]-s*dy],ee=ev(zz);
    if(ee.n<e.n){z=zz;e=ee;accepted=true;break;}
   }
   if(!accepted)throw Error("Newton line search failed");
   iters++;
  }
  if(!(e.n<=1e-10))throw Error("Newton residual "+e.n);
  const v=v0.map((v,i)=>v+sys.L[0][i]*e.ik+sys.L[1][i]*e.ig),get=j=>j>=0?v[j]:extV(j);
  for(const cap of sys.caps){
   const cv=get(cap.i)-get(cap.j);
   cap.iold=cap.g*(cv-cap.v)-(method==="TR"?cap.iold:0);cap.v=cv;
  }
  return {z,v,ik:e.ik,ig:e.ig,iters,residual:e.n};
 }
 // Start in ordinary conducting region, even for a DC-coupled follower.
 const dc=solve(d,Kd,p.dc,[0,-1]);let last=dc;
 const ext0=j=>j>=0?dc.v[j]:j===-2?p.B:j===-3?p.dc:0;
 for(const cap of c.caps)cap.v=ext0(cap.i)-ext0(cap.j);
 return {bias:dc,step(u){last=solve(c,K,u,last.z);return {...last,out:last.v[c.out],vak:last.v[2]-last.v[3],vgk:last.v[1]-last.v[3]};}};
}

function runRegression(){
 const rows=[],cases=[["clean",{}],["crunch",{Rk:2700,Ck:.68e-6}],["cold",{Rk:10000,Ck:0}],["cold39k",{Rk:39000,Ck:0}],["follower",{Ra:0,Rk:100e3,Ck:0,Cin:0,Rs:1000,dc:150,out:"k"}]];
 for(const fs of [48000,48828.125])for(const [name,p] of cases){
  const tables=analytic(models.RSD1).map(fn=>hermite(fn)),a=createStage(p,fs,"TR"),b=createStage(p,fs,"TR",models.RSD1,tables.map(t=>t.evalAt)),initMisses=tables.reduce((s,t)=>s+t.misses(),0);
  let sum=0,energy=0,peak=0,maxIter=0,maxResidual=0,low=0,neg=0,gridOutside=0,plateOutside=0;
  for(let i=0;i<4096;i++){
   const amp=[.1,1,4,8][Math.floor(i/1024)],u=(p.dc||0)+amp*(.8*Math.sin(2*Math.PI*733*i/fs)+.2*Math.sin(2*Math.PI*1379*i/fs));
   const x=a.step(u),y=b.step(u),e=x.out-y.out;
   if(!Number.isFinite(e))throw Error("nonfinite");
   sum+=e*e;energy+=x.out*x.out;peak=Math.max(peak,Math.abs(e));maxIter=Math.max(maxIter,x.iters);maxResidual=Math.max(maxResidual,x.residual);
   low+=+(x.vak<20);neg+=+(x.ik<x.ig);gridOutside+=+(x.vgk< -5||x.vgk>3);plateOutside+=+(x.vak>300);
  }
  const rel=Math.sqrt(sum/Math.max(energy,1e-30)),runtimeMisses=tables.reduce((s,t)=>s+t.misses(),0)-initMisses;
  if(rel>1e-3||maxResidual>1e-9||runtimeMisses)throw Error("regression "+name+" "+rel+" runtime misses "+runtimeMisses);
  rows.push({fs,name,bias:a.bias.v.map(v=>+v.toFixed(5)),relativeRms:rel,peakV:peak,maxIter,maxResidual,lowPlate:low,negativePlateCurrent:neg,gridOutside,plateOutside,initMisses,runtimeMisses,tableBytes:tables.reduce((s,t)=>s+t.bytes,0)});
 }
 let derivativeError=0;
 for(const m of Object.values(models))for(const f of analytic(m))for(let i=-100;i<=100;i++){
  const x=i/20,h=1e-5,[v,d]=f(x),num=(f(x+h)[0]-f(x-h)[0])/(2*h);
  derivativeError=Math.max(derivativeError,Math.abs(num-d));
  if(!Number.isFinite(v)||d<0)throw Error("bad curve");
 }
 if(derivativeError>1e-9)throw Error("derivative mismatch");
 return {rows,derivativeError};
}
export {models,defaults,curve,analytic,hermite,createStage,runRegression};
