// Standalone numerical experiment; no firmware integration.
// Run: node research.js
"use strict";
function research(mode) {
  const models = {
    Marshall:{rt:220e3,rb:1e6,rm:22e3,rs:33e3,ct:470e-12,cb:22e-9,cm:22e-9,source:1e3,load:1e6,split:true,taperT:1,taperM:1},
    Fender:{rt:250e3,rb:250e3,rm:10e3,rs:100e3,ct:250e-12,cb:100e-9,cm:47e-9,source:40e3,load:1e6,split:false,taperT:2.5,taperM:2.5},
    Mark:{rt:250e3,rb:250e3,rm:10e3,rs:100e3,ct:250e-12,cb:100e-9,cm:47e-9,source:45e3,load:1e6,split:false,taperT:2.5,taperM:1}
  };
  const fs=48000, scale=1000, f32=Math.fround, I=n=>Array.from({length:n},(_,i)=>Array.from({length:n},(_,j)=>+(i===j)));
  const dot=(a,b)=>a.reduce((s,v,i)=>s+v*b[i],0), mv=(a,b)=>a.map(r=>dot(r,b));
  const mm=(a,b)=>a.map(r=>b[0].map((_,j)=>r.reduce((s,v,k)=>s+v*b[k][j],0)));
  const det=m=>m[0][0]*(m[1][1]*m[2][2]-m[1][2]*m[2][1])-m[0][1]*(m[1][0]*m[2][2]-m[1][2]*m[2][0])+m[0][2]*(m[1][0]*m[2][1]-m[1][1]*m[2][0]);
  const assert=(cond,msg)=>{if(!cond)throw Error(msg)};
  function solve(A,B) {
    const n=A.length, a=A.map((r,i)=>r.concat(B[i]));
    for(let i=0;i<n;i++){
      let k=i;for(let j=i+1;j<n;j++)if(Math.abs(a[j][i])>Math.abs(a[k][i]))k=j;
      [a[k],a[i]]=[a[i],a[k]];const p=a[i][i];assert(Math.abs(p)>1e-20,"singular");
      for(let j=i;j<a[i].length;j++)a[i][j]/=p;
      for(let k=0;k<n;k++)if(k!==i){let q=a[k][i];for(let j=i;j<a[k].length;j++)a[k][j]-=q*a[i][j]}
    }
    return a.map(r=>r.slice(n));
  }
  function network(m,p) {
    assert(p.length===3&&p.every(v=>Number.isInteger(v)&&v>=0&&v<=20),"control range");
    const [bass,mid,treble]=p.map(v=>v/20);
    const n=m.split?7:6,G=I(n).map(r=>r.map(()=>0)),B=Array.from({length:n},()=>[0,0,0,0]);
    const r=(i,j,R)=>{const g=1/Math.max(1,R);G[i][i]+=g;if(j>=0){G[j][j]+=g;G[i][j]-=g;G[j][i]-=g}};
    r(0,-1,m.source);B[0][0]=1/m.source;r(0,1,m.rs);
    const t=Math.pow(treble,m.taperT), md=Math.pow(mid,m.taperM);
    r(2,3,m.rt*(1-t));r(3,4,m.rt*t);r(3,-1,m.load);
    r(4,5,m.rb*Math.pow(bass,2.5));
    if(m.split){r(5,6,m.rm*(1-md));r(6,-1,m.rm*md)}else r(5,-1,m.rm*md);
    const caps=[[0,2,m.ct],[1,4,m.cb],[1,m.split?6:5,m.cm]];
    caps.forEach(([i,j],k)=>{B[i][k+1]=1;B[j][k+1]=-1});
    return {G,B,caps};
  }
  function poly(m,p) {
    const {G,B,caps}=network(m,p), V=solve(G,B);
    const u=caps.map(([i,j])=>V[i][0]-V[j][0]);
    const M=caps.map(([i,j])=>caps.map((c,k)=>(V[i][k+1]-V[j][k+1])*c[2]*scale));
    const k=caps.map((c,i)=>-V[3][i+1]*c[2]*scale);
    const a1=M[0][0]+M[1][1]+M[2][2];
    let a2=0;for(let i=0;i<3;i++)for(let j=i+1;j<3;j++)a2+=M[i][i]*M[j][j]-M[i][j]*M[j][i];
    const a3=det(M), Mu=mv(M,u), M2u=mv(M,Mu);
    const b=[dot(k,u),dot(k,u.map((v,i)=>a1*v-Mu[i])),dot(k,u.map((v,i)=>a2*v-a1*Mu[i]+M2u[i]))];
    assert(Math.abs(V[3][0])<1e-10,"DC not zero");
    return {a:[1,a1,a2,a3],b};
  }
  function absH(p,w){const [b0,b1,b2]=p.b,[,a1,a2,a3]=p.a;return w*Math.hypot(b0-b2*w*w,b1*w)/Math.hypot(1-a2*w*w,a1*w-a3*w*w*w)}
  // Independent frequency-domain nodal solve, represented as a real 2N system.
  function nodal(m,p,w){
    const {G,B,caps}=network(m,p),n=G.length,C=I(n).map(r=>r.map(()=>0));
    for(const [i,j,c] of caps){const v=w*scale*c;C[i][i]+=v;C[j][j]+=v;C[i][j]-=v;C[j][i]-=v}
    const A=G.map((r,i)=>r.concat(C[i].map(v=>-v))).concat(G.map((r,i)=>C[i].concat(r)));
    const x=solve(A,B.map(r=>[r[0]]).concat(B.map(()=>[0])));
    return Math.hypot(x[3][0],x[n+3][0]);
  }
  // Factor denominator into real RC time constants by solving for roots of
  // t^3-a1*t^2+a2*t-a3. Bracket by stationary points, use scaled bisection.
  function factors(a){
    const [,sum,pair,prod]=a, b=pair/(sum*sum),c=prod/(sum*sum*sum);
    const d=Math.sqrt(Math.max(0,1-3*b)),lo=b/(1+d),hi=(1+d)/3;
    const f=x=>((x-1)*x+b)*x-c;
    const roots=[[0,lo],[lo,hi],[hi,1]].map(([l,h],i)=>{
      for(let j=0;j<58;j++){const v=(l+h)/2;if((f(v)>0)===(i!==1))h=v;else l=v}
      return (l+h)/2*sum;
    });
    assert(roots.every(x=>x>0&&Number.isFinite(x)),"RC pole");
    assert(Math.abs(roots[0]*roots[1]*roots[2]/prod-1)<1e-5,"RC factor product");
    return roots;
  }
  function sections(target,ref){
    const t=factors(target.a),r=factors(ref.a),tb=target.b,rb=ref.b;
    assert(rb[0]>0&&rb[1]>0&&rb[2]>0,"inverse not Hurwitz");
    // Match similar pole/zero frequencies. Constant term normalization.
    return [
      {b:tb.map(v=>v/rb[0]),a:rb.map(v=>v/rb[0])},
      {b:[1,r[0]+r[1],r[0]*r[1]],a:[1,t[0]+t[1],t[0]*t[1]]},
      {b:[1,r[2]],a:[1,t[2]]}
    ];
  }
  function sos(s){
    const k=2*fs/scale, [b0,b1,b2=0]=s.b,[,a1,a2=0]=s.a;
    const den=1+a1*k+a2*k*k;
    return s.a.length===2?{b:[(b0+b1*k)/den,(b0-b1*k)/den].map(f32),a:[1,f32((1-a1*k)/den)]}:
      {b:[b0+b1*k+b2*k*k,2*(b0-b2*k*k),b0-b1*k+b2*k*k].map(v=>f32(v/den)),
       a:[1,f32(2*(1-a2*k*k)/den),f32((1-a1*k+a2*k*k)/den)]};
  }
  function tpt(s){
    const [b0,b1,b2=0]=s.b,[,a1,a2=0]=s.a;
    const w=a2?1/Math.sqrt(a2):1/a1;
    return {g:f32(w*scale/(2*fs)),k:f32(a2?a1*w:1),mix:[b0,b1*w,b2*w*w].map(f32),order:s.a.length-1};
  }
  function sosTick(c,z,x){
    const y=f32(f32(c.b[0]*x)+z[0]);
    z[0]=f32(f32(f32(c.b[1]*x)-f32(c.a[1]*y))+(z[1]||0));
    if(c.a.length===3)z[1]=f32(f32(c.b[2]*x)-f32(c.a[2]*y));
    return y;
  }
  function tptTick(c,z,x){
    const g=c.g,k=c.k,[b0,b1,b2]=c.mix;
    if(c.order===1){
      const v=f32(f32(g*f32(x-z[0]))/f32(1+g)),lp=f32(z[0]+v);
      z[0]=f32(lp+v);
      return f32(f32(b0*lp)+f32(b1*f32(x-lp)));
    }
    const hp=f32(f32(f32(x-f32(f32(k+g)*z[0]))-z[1])/f32(1+f32(g*f32(k+g))));
    const bp=f32(z[0]+f32(g*hp)),lp=f32(z[1]+f32(g*bp));
    z[0]=f32(bp+f32(g*hp));z[1]=f32(lp+f32(g*bp));
    return f32(f32(f32(b0*lp)+f32(b1*bp))+f32(b2*hp));
  }
  function mag(s,w){const [b0,b1,b2=0]=s.b,[,a1,a2=0]=s.a;return Math.hypot(b0-b2*w*w,b1*w)/Math.hypot(1-a2*w*w,a1*w)}
  // Exact analog section peak (including DC and infinity). Ratio of
  // quadratics in x=w^2; evaluate stationary points of its magnitude squared.
  function sectionPeak(s){
    const [b0,b1,b2=0]=s.b,[,a1,a2=0]=s.a;
    const P=[b0*b0,b1*b1-2*b0*b2,b2*b2],Q=[1,a1*a1-2*a2,a2*a2];
    let best=Math.max(Math.abs(b0),a2?Math.abs(b2/a2):Math.abs(b1/a1));
    const A=P[2]*Q[1]-P[1]*Q[2], B=2*(P[2]-P[0]*Q[2]), C=P[1]-P[0]*Q[1];
    let roots=[];
    if(A===0){if(B!==0)roots=[-C/B]}
    else {const disc=B*B-4*A*C;if(disc>=0){const z=-0.5*(B+(B>=0?1:-1)*Math.sqrt(disc));roots=z===0?[-B/(2*A)]:[z/A,C/z]}}
    for(const x of roots)if(x>0&&Number.isFinite(x))best=Math.max(best,mag(s,Math.sqrt(x)));
    return best;
  }
  // Tighten the product bound using the full magnitude-squared ratio.
  // x=w^2=t/(1-t), t in [0,1]. Multiplying by (1-t)^degree gives
  // Bernstein coefficients p_i / choose(degree,i) and q_i / choose(degree,i).
  // With positive q_i the rational Bernstein curve is a weighted average
  // of p_i/q_i. Subdivision makes this bound tighter without root searches.
  function cascadePeak(s){
    function conv(a,b){const r=Array(a.length+b.length-1).fill(0);for(let i=0;i<a.length;i++)for(let j=0;j<b.length;j++)r[i+j]+=a[i]*b[j];return r}
    const product=s.reduce((v,c)=>v*sectionPeak(c),1);
    let P=[1],Q=[1];
    for(const c of s){
      const sq=a=>a.length===2?[a[0]**2,a[1]**2]:[a[0]**2,a[1]**2-2*a[0]*a[2],a[2]**2];
      P=conv(P,sq(c.b));Q=conv(Q,sq(c.a));
    }
    const n=P.length-1;
    let choose=1;for(let i=0;i<=n;i++){P[i]/=choose;Q[i]/=choose;choose=choose*(n-i)/(i+1)}
    function split(a){
      let row=a.slice(),left=[row[0]],right=[row[n]];
      for(let j=0;j<n;j++){row=row.slice(0,-1).map((v,i)=>(v+row[i+1])*0.5);left.push(row[0]);right.unshift(row[row.length-1])}
      return [left,right];
    }
    let lower=Math.max(P[0]/Q[0],P[n]/Q[n]),upper=lower,nodes=0;
    const pending=[[P,Q,0]];
    while(pending.length){
      const [p,q,depth]=pending.pop();
      if(++nodes>2048)return product;
      const positive=q.every(v=>v>0);
      const bound=positive?Math.max(...p.map((v,i)=>v/q[i])):Infinity;
      lower=Math.max(lower,p[0]/q[0],p[n]/q[n]);
      if(bound<=lower*1.00001){upper=Math.max(upper,bound);continue}
      if(depth===40){if(!positive)return product;upper=Math.max(upper,bound);continue}
      const [pl,pr]=split(p),[ql,qr]=split(q);
      lower=Math.max(lower,pl[n]/ql[n]);
      pending.push([pl,ql,depth+1],[pr,qr,depth+1]);
    }
    return Math.min(product,Math.sqrt(Math.max(upper,lower))*1.000001);
  }
  function guard(s,limitDb){
    const bound=cascadePeak(s);
    const limit=10**(limitDb/20);
    const alpha=bound>limit?(limit-1)/(bound-1):1;
    return {bound,alpha,limit};
  }
  function sosMag(s,w){const [b0,b1,b2=0]=s.b,[,a1,a2=0]=s.a;return Math.hypot(b0+b1*Math.cos(w)+b2*Math.cos(2*w),b1*Math.sin(w)+b2*Math.sin(2*w))/Math.hypot(1+a1*Math.cos(w)+a2*Math.cos(2*w),a1*Math.sin(w)+a2*Math.sin(2*w))}
  function tptMag(c,w){const g=c.g;return mag({b:c.order===1?c.mix.slice(0,2):c.mix,a:c.order===1?[1,1]:[1,c.k,1]},Math.tan(w/2)/g)}
  const db=v=>20*Math.log10(v);
  const freqs=Array.from({length:81},(_,i)=>20*Math.pow(1000,i/80));
  const ws=freqs.map(f=>2*fs*Math.tan(Math.PI*f/fs)/scale);
  const digital=freqs.map(f=>2*Math.PI*f/fs);
  if(mode==='helpers') return {models,poly,sections,mag,cascadePeak,guard,sos,sosMag,tpt,tptMag,absH,fs,scale};
  let report={fs,grid:21**3,frequencyBins:freqs.length,models:{}};
  for(const [name,m] of Object.entries(models)){
    const ref=poly(m,[10,10,10]), min=ws.map(()=>Infinity),max=ws.map(()=>0), argmin=ws.map(()=>null),argmax=ws.map(()=>null);
    let errSOS=0,errTPT=0,errFact=0,errNodal=0,peakCenter=-Infinity,worstCenter=null,over18=0,over24=0,guardedCenter=0,centerFullBandBound=-Infinity;
    for(let b=0;b<=20;b++)for(let mid=0;mid<=20;mid++)for(let t=0;t<=20;t++){
      const p=[b,mid,t],v=poly(m,p), sec=sections(v,ref), S=sec.map(sos),T=sec.map(tpt);
      assert(v.b.every(x=>x>0&&Number.isFinite(x)), 'inverse not Hurwitz '+name+' '+p);
      // Schur stability for the rounded SOS denominators.
      for(const s of S){const [,a1,a2=0]=s.a;assert(Math.abs(a2)<1&&1+a1+a2>0&&1-a1+a2>0,"rounded SOS unstable "+name+" "+p)}
      let peak=-Infinity;
      for(let i=0;i<ws.length;i++){
        const w=ws[i],h=absH(v,w),ratio=h/absH(ref,w);
        if(h<min[i]){min[i]=h;argmin[i]=p}if(h>max[i]){max[i]=h;argmax[i]=p}
        peak=Math.max(peak,db(ratio));
        errFact=Math.max(errFact,Math.abs(db(sec.reduce((x,s)=>x*mag(s,w),1)/ratio)));
        errSOS=Math.max(errSOS,Math.abs(db(S.reduce((x,s)=>x*sosMag(s,digital[i]),1)/ratio)));
        errTPT=Math.max(errTPT,Math.abs(db(T.reduce((x,s)=>x*tptMag(s,digital[i]),1)/ratio)));
      }
      const gd=guard(sec,18);assert(10**(peak/20)<=gd.bound*(1+1e-8),'center peak bound '+name+' '+p);if(gd.alpha<1)guardedCenter++;centerFullBandBound=Math.max(centerFullBandBound,db(gd.bound));
      if(peak>peakCenter){peakCenter=peak;worstCenter=p}if(peak>18)over18++;if(peak>24)over24++;
      if([0,10,20].includes(b)&&[0,10,20].includes(mid)&&[0,10,20].includes(t))for(const w of [0.125,1,6.28,30,125])errNodal=Math.max(errNodal,Math.abs(db(absH(v,w)/nodal(m,p,w))));
    }
    const spreads=max.map((v,i)=>db(v/min[i])),worst=Math.max(...spreads),idx=spreads.indexOf(worst);
    // Compare both *sample-processing* kernels on a bounded sinusoid, not just
    // coefficient responses. Use the worst reference/target pair plus center.
    let sampleErrorSOS=0,sampleErrorTPT=0, peakOut=0,guardedPeakOut=0,guards=[];
    for(const pair of [[worstCenter,[10,10,10]],[argmax[idx],argmin[idx]]]){
      const target=poly(m,pair[0]),reference=poly(m,pair[1]),s=sections(target,reference),g=guard(s,18);
      let gridPeak=0;for(const w of ws)gridPeak=Math.max(gridPeak,s.reduce((v,c)=>v*mag(c,w),1));
      assert(gridPeak<=g.bound*(1+1e-9),'peak bound');
      guards.push({target:pair[0],reference:pair[1],boundDb:db(g.bound),alpha:g.alpha,guardedBoundDb:db(1-g.alpha+g.alpha*g.bound)});
      for(const f of [32,250,1000,6000]){
        const omega=2*Math.PI*f/fs, expected=absH(target,2*fs*Math.tan(omega/2)/scale)/absH(reference,2*fs*Math.tan(omega/2)/scale);
        for(const [coeff,tick,kind] of [[s.map(sos),sosTick,0],[s.map(tpt),tptTick,1]]){
          const z=coeff.map(()=>[0,0]);let ss=0,cc=0;
          for(let j=0;j<48000;j++){let x=f32(0.01*Math.sin(omega*j)),y=x;for(let l=0;l<3;l++)y=tick(coeff[l],z[l],y);if(j>=24000)guardedPeakOut=Math.max(guardedPeakOut,Math.abs((1-g.alpha)*x+g.alpha*y));assert(Number.isFinite(y),"nonfinite");peakOut=Math.max(peakOut,Math.abs(y));if(j>=24000){ss+=y*Math.sin(omega*j);cc+=y*Math.cos(omega*j)}}
          const e=Math.abs(db(Math.hypot(ss,cc)/(12000*0.01)/expected));
          if(kind===0)sampleErrorSOS=Math.max(sampleErrorSOS,e);else sampleErrorTPT=Math.max(sampleErrorTPT,e);
        }
      }
    }
    assert(errNodal<1e-5&&errFact<1e-5,'oracle mismatch '+name);
    report.models[name]={errNodal,errFact,errSOS,errTPT,peakCenter,worstCenter,over18,over24,guardedCenter,centerFullBandBound,allReferencePeak:worst,atHz:freqs[idx],reference:argmin[idx],target:argmax[idx],sampleErrorSOS,sampleErrorTPT,peakOut,guardedPeakOut,guards};
  }
  // Gain: candidates only; fixed clamp prevents extreme reference differences.
  report.gain=[1.2,1.8,2.4].map(dbPerUnit=>({dbPerUnit,centerRange:5*dbPerUnit,fullDifference:10*dbPerUnit,step:dbPerUnit/2,clampDb:12}));
  return report;
}
if (require.main === module) console.log(JSON.stringify(research(), null, 2));
module.exports = research;
