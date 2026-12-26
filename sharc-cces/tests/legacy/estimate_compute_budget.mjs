// Planning model, not benchmark. See docs/legacy_firmware/compute-budget.md.
function buildBudget(){
 const add=(...r)=>[r.reduce((s,x)=>s+x[0],0),r.reduce((s,x)=>s+x[1],0)],mul=(r,n)=>r.map(x=>x*n),half=r=>mul(r,.5);
 const retC=add(mul([5,8],128),mul([10,20],4),[12,24]);
 const retO=add(mul([1,2],64),mul([6,12],2),[12,32]);
 const rows=[];
 const row=(name,rate,ring,c,o,note,ext=0,scope="core")=>rows.push({name,rate,ring,c,o,note,ext,scope});
 const timed=(name,ring,coreC,coreO,note,ext=ring,scope="connected")=>row(name,24000,ring,add(half(coreC),retC,[12,30]),add(half(coreO),retO,[8,20]),note,ext,scope);
 timed("Delay",6,add([90,170],mul([20,80],3)),[50,110],"3 source runtime remainder expressions; reverse/2 taps/both feedback filters, phase and fades",7);
 row("ER",24000,48,add(half(add(mul([3,5],48),[100,180])),mul([5,8],128),[12,24],[12,30]),add(half(add(mul([1,2],48),[50,100])),mul([1,2],64),[12,32],[8,20]),"30 weighted taps, 3 diffusers; stereo FIR64 return only; capture/publish/mix",48,"connected");
 timed("RV Default",53,add(mul([20,36],16),mul([13,24],8),[45,90],[20,45]),add(mul([9,16],16),mul([6,12],8),[30,55],[15,30]),"16 combs +8 AP; includes short delay, predelay and fades",50);
 for(const [name,n] of [["Hall",96],["Room",104],["Plate",81],["Spring",99],["Gate",95],["Reverse",95]]){
  timed("RV "+name,n,add(mul([5,10],n),[180,360],[20,45]),add(mul([2,4],n),[80,160],[15,30]),"common rotating ring; source R/W count before compiler reuse, includes pre/post and fades",n+2);
 }
 row("Gate",48000,0,[18,40],[8,18],"one gain detector; includes output multiply; four state branches checked",0,"wire core");
 row("Compressor",48000,0,add(mul([80,250],2),[30,60]),add(mul([30,80],2),[15,35]),"one log + exp per sample; verified restricted core with libm substitution; optimized requires tested math implementation",0,"wire core, libm dependency");
 row("Flanger",48000,0,[45,90],[20,45],"one mono core incl HPF, interpolation and ramp; LFO table in fast memory; ID13 adapter",0,"wire core");
 row("Phaser (8 sections)",48000,0,add([35,65],mul([8,14],8)),add([20,40],mul([3,6],8)),"one mono core, max observed 4+v sections; ID6 adapter",0,"wire core");
 row("Chorus (2 triangle taps)",48000,5,[70,125],[28,65],"mono HPF, 2 linear taps, phase/mix/ramp, two wet outputs; modes1/2",0,"wire core");
 row("Chorus x3 (3 sine taps)",48000,7,[95,165],[40,85],"3 table reads, 3 linear taps, mono HPF and mix; modes3/4",0,"wire core");
 row("Chorus Detune (4 weighted taps)",48000,9,[125,215],[55,105],"4 interpolations, 4 window reads, no delay/width modulation, mono HPF/stereo mix",0,"wire core");
 row("Chorus MidSide Dub",48000,3,[75,135],[30,65],"3 first-order sections incl HPF, one retained-offset interpolation, opposite-sign output",0,"wire core");
 row("Tremolo Square",48000,0,[30,60],[15,30],"two phase compares, two target/ramp updates and output gains",0,"wire core");
 row("Tremolo Sin",48000,0,add([35,70],mul([25,80],2)),[22,45],"two bipolar table reads and divisions; optimized precomputed shape table, qualify rounding",0,"wire core");
 row("Tremolo Sawtooth",48000,0,add([35,70],mul([100,300],2)),[25,60],"two powf; optimized parameter-dependent LUT/interpolation approximate, qualify error near phase zero",0,"wire core");
 row("Resonance Filter",48000,0,[100,180],[45,100],"4 modulated stages, cubic feedback, Tri/Dyn/Ext or held-random update; RNG refresh extra",0,"wire core, RNG dependency");
 row("EQ (5 biquad + 2 first order)",48000,0,add(mul([18,32],5),mul([10,20],2)),add(mul([7,13],5),mul([5,10],2)),"provisional cascade cost, mono",0,"projected");
 row("Preamp (6 biquad only)",48000,0,mul([18,32],6),mul([7,13],6),"only reconstructed tone sections, mono; excludes nonlinear path",0,"projected");
 row("Master/Presence (per biquad)",48000,0,[18,32],[7,13],"per section per channel; count/routing not closed",0,"projected");
 row("Amp static clip",48000,0,add([10,20],[20,80]),[12,30],"one nonlinear sample, not the entire amp",0,"partial");
 row("Output clip",48000,0,[30,100],[12,30],"one channel nonlinear branch, not complete limiter/gain",0,"partial");
 row("Cab FIR accelerator host service",48000,0,[20,60],[10,40],"staging and descriptors estimate; separate accelerator deadline, no ready C module",0,"projected");
 const find=n=>rows.find(x=>x.name===n);
 const named=["Delay","ER","RV Room","Gate","Compressor","Flanger","Phaser (8 sections)","Chorus Detune (4 weighted taps)","Tremolo Sawtooth","Resonance Filter","EQ (5 biquad + 2 first order)","Preamp (6 biquad only)","Cab FIR accelerator host service"];
 // A planning scenario, not the full original chain: mono before stereo, two master biquads and output clips per channel.
 const c=add(...named.map(n=>find(n).c),mul(find("Master/Presence (per biquad)").c,4),mul(find("Output clip").c,2));
 const o=add(...named.map(n=>find(n).o),mul(find("Master/Presence (per biquad)").o,4),mul(find("Output clip").o,2));
 const ext=named.reduce((s,n)=>s+find(n).ext,0)/2;
 const infra=[200,500];
 const historicalFull=263099/32;
 const full=230444/32; // dev 0d772f8, measured near-return audio handler, includes NAM and existing platform
 const liteMAC=9*156+22*9+23*3+16*3+3+1;
 const fullMAC=64*156+22*64+23*8+16*8+8+1;
 // Planning scenarios only. Scalar Full historic 52933; shared loop overhead cannot be scaled by MAC ratio.
 const liteC=[8000,14000],liteO=[1800,3500];
 const scenarios=[{name:"recovered subset C",r:c},{name:"recovered subset optimized",r:o},{name:"optimized + illustrative external penalty 4..12/access + platform",r:add(o,mul([4,12],ext),infra)},{name:"Full measured handler + optimized subset/ext (new dispatch extra)",r:add([full,full],o,mul([4,12],ext))},{name:"Full measured handler + CAB host service only (contention extra)",r:add([full,full],find("Cab FIR accelerator host service").o)},{name:"Full 7000 goal + optimized subset/platform/ext",r:add([7000,7000],o,mul([4,12],ext),infra)},{name:"Lite scalar planning + C subset/platform/ext",r:add(liteC,c,mul([4,12],ext),infra)},{name:"Lite optimized planning + optimized subset/platform/ext",r:add(liteO,o,mul([4,12],ext),infra)}];
 // Owner's provisional Full profile. One independent effect per FX slot.
 // Mono processing cost in each slot until channel policy is specified.
 const fxOptions=[["Off",null,0],["CM","Compressor",0],["RF","Resonance Filter",0],["CH","Chorus Detune (4 weighted taps)",4],["FL","Flanger",1],["PH","Phaser (8 sections)",1],["EQ","EQ (5 biquad + 2 first order)",0]];
 const spatialOptions=[["Off",[]],["DL+ER",["Delay","ER"]],...rows.filter(x=>x.name.startsWith("RV ")).map(x=>[x.name,[x.name]])];
 const fixed=add(find("Gate").o,find("Cab FIR accelerator host service").o);
 const fullSlots=[];
 for(const pre of fxOptions)for(const post of fxOptions)for(const [space,ns] of spatialOptions){
  const rr=[pre[1],post[1],...ns].filter(Boolean).map(find);
  const extra=add(fixed,...rr.map(x=>x.o),mul([4,12],rr.reduce((s,x)=>s+x.ext/2,0)+pre[2]+post[2]));
  const total=add([full,full],extra);
  const clocks=[{f:400e6,fs:48000},{f:450e6,fs:48000},{f:400e6,fs:48828.125}].map(({f,fs})=>({f,fs,load:total.map(x=>100*x/(f/fs)),spare:total.map(x=>f/fs-x),within90:total[1]<=Math.floor(.9*f/fs*32)/32}));
  fullSlots.push({pre:pre[0],post:post[0],space,extra,total,clocks});
 }
 const fullSlotProfile={fixed,assumptions:"mono cost per slot; duplicate FX allowed for conservative estimate, spatial after post FX assumed; core fast ring/state, LUT external sensitivity charged; RF RNG refresh, stereo adaptation, dispatch, transitions, contention and accelerator deadline extra; no guarantee",count:fullSlots.length,fullSlots};
 const cabinet=[4096,8192].map(n=>({taps:n,coreDirectIdeal:n/2,peakFiraOccupancy48k:n*48000/800e6,peakFiraOccupancyDev:n*48828.125/800e6,idealUs32:n*32/800,exampleUs32:(n/1024)*(49+4*1024+32*(1024/4+2))/200,referenceWords:(n/4096)*(4096+4127+32)}));
 return {fullSlotProfile,retC,retO,rows,ext,c,o,chorusExtraExternalPerFrame:4,tremoloExtraExternalPerFrame:2,knownReferenceWords:1103184,liteMAC,fullMAC,liteC,liteO,scenarios,cabinet,clocks:[{f:400e6,fs:48000},{f:450e6,fs:48000},{f:400e6,fs:48828.125},{f:450e6,fs:48828.125}].map(x=>({...x,budget:x.f/x.fs,historicalNamAvg:263084/32,historicalNamMax:historicalFull,fullHandlerMax:full,fullHandlerSpare:x.f/x.fs-full,fullHandlerSpare90:Math.floor(.9*(x.f/x.fs)*32)/32-full}))};
}
console.log(JSON.stringify(buildBudget(),null,2));
