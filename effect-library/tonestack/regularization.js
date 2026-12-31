"use strict";
function regularizer(h) {
  const {mag,cascadePeak}=h, cap=10**(17.9/20);
  const grid=[0,...Array.from({length:121},(_,i)=>0.001*10**(i/15)),1e12];
  const audio=Array.from({length:81},(_,i)=>2*h.fs*Math.tan(Math.PI*20*1000**(i/80)/h.fs)/h.scale);
  const response=(s,w)=>s.reduce((v,c)=>v*mag(c,w),1);
  function alter(s,i,lambda){
    const c=s[i],[b0,b1,b2=0]=c.b,[a0,a1,a2=0]=c.a;
    const d0=Math.hypot(a0,Math.sqrt(lambda)*b0);
    const d2=Math.hypot(a2,Math.sqrt(lambda)*b2);
    const extra=Math.max(0,d0*d2-a0*a2-lambda*b0*b2);
    const d1=Math.sqrt(a1*a1+lambda*b1*b1+2*extra);
    const result={a:c.a.length===2?[1,d1/d0]:[1,d1/d0,d2/d0],b:c.b.map(v=>v/d0)};
    return s.map((v,j)=>j===i?result:v);
  }
  function design(s) {
    const orig=cascadePeak(s);
    if(orig<=cap)return {s,section:-1,lambda:0,bound:orig,originalBound:orig,error:0};
    const values=grid.map(w=>s.map(c=>mag(c,w)));
    const ref=audio.map(w=>Math.min(cap,response(s,w)));
    let best=null;
    for(let i=0;i<3;i++){
      let lambda=1e-12;
      for(const row of values){const m=row.reduce((x,v)=>x*v,1);lambda=Math.max(lambda,(m*m/(cap*cap)-1)/(row[i]*row[i]));}
      let candidate=alter(s,i,lambda),bound=cascadePeak(candidate),lower=0;
      for(let j=0;j<64&&bound>cap;j++){
        lower=lambda;
        lambda*=Math.max(2,Math.min(16,(bound/cap)**2));
        candidate=alter(s,i,lambda);bound=cascadePeak(candidate);
      }
      if(!(bound<=cap))continue;
      for(let j=0;j<12;j++){
        const mid=(lower+lambda)/2,c=alter(s,i,mid),b=cascadePeak(c);
        if(b<=cap){lambda=mid;candidate=c;bound=b}else lower=mid;
      }
      const error=Math.sqrt(audio.reduce((sum,w,j)=>sum+(20*Math.log10(response(candidate,w)/ref[j]))**2,0)/audio.length);
      if(!best||error<best.error)best={s:candidate,section:i,lambda,bound,originalBound:orig,error};
    }
    if(!best)throw Error("regularizer failed");
    return best;
  }
  return {design,response,grid,audio,cap};
}
function exercise(h){
  const reg=regularizer(h), {design,response,audio,cap}=reg;
  const report={limitDb:17.9,models:{}};
  const corners=[0,10,20].flatMap(b=>[0,10,20].flatMap(m=>[0,10,20].map(t=>[b,m,t])));
  for(const [name,m] of Object.entries(h.models)){
    let guarded=0,total=0,maxPeak=0,maxRounded=0,maxLoss=0,sumLoss=0,sumOld=0,worst=null,counts=[0,0,0];
    const polys=corners.map(p=>h.poly(m,p));
    for(let i=0;i<corners.length;i++)for(let j=0;j<corners.length;j++){
      if(i===j)continue;total++;
      const s=h.sections(polys[i],polys[j]),r=design(s);
      if(r.section<0)continue;
      guarded++;counts[r.section]++;
      const old=h.guard(s,18);
      let oldErr=0,newErr=0;
      const ss=r.s.map(h.sos),tt=r.s.map(h.tpt);
      for(let k=0;k<audio.length;k++){
        const w=audio[k],ideal=Math.min(cap,response(s,w)),hz=20*1000**(k/80),d=2*Math.PI*hz/h.fs;
        const actual=response(r.s,w),raw=response(s,w);
        maxPeak=Math.max(maxPeak,20*Math.log10(actual));
        maxRounded=Math.max(maxRounded,20*Math.log10(ss.reduce((a,c)=>a*h.sosMag(c,d),1)),20*Math.log10(tt.reduce((a,c)=>a*h.tptMag(c,d),1)));
        let re=1,im=0;
        for(const c of s){const [b0,b1,b2=0]=c.b,[a0,a1,a2=0]=c.a,br=b0-b2*w*w,bi=b1*w,ar=a0-a2*w*w,ai=a1*w,den=ar*ar+ai*ai,cr=(br*ar+bi*ai)/den,ci=(bi*ar-br*ai)/den;[re,im]=[re*cr-im*ci,re*ci+im*cr]}
        const oldMag=Math.hypot(1-old.alpha+old.alpha*re,old.alpha*im);
        oldErr+=(20*Math.log10(oldMag/ideal))**2;newErr+=(20*Math.log10(actual/ideal))**2;
        if(actual>raw*(1+1e-8)||actual>cap*(1+1e-7))throw Error("guard");
      }
      oldErr=Math.sqrt(oldErr/audio.length);newErr=Math.sqrt(newErr/audio.length);
      sumLoss+=newErr;sumOld+=oldErr;
      if(newErr>maxLoss){maxLoss=newErr;worst={target:corners[i],reference:corners[j],oldErr,newErr,section:r.section,lambda:r.lambda}}
    }
    report.models[name]={total,guarded,sections:counts,maxPeak,maxRounded,meanError:sumLoss/guarded,oldMeanError:sumOld/guarded,maxLoss,worst};
  }
  return report;
}
if (require.main === module) console.log(JSON.stringify(exercise(require("./research")("helpers")),null,2));
module.exports=regularizer;
