# Virtual amplifier research — 12AX7 stage 1

Independent research based on dev 9123ea450a603a43d70017a9637b8ed9a8392609. No production or tone-stack integration. Nominal 48 kHz; DEV_BOARD 48828.125 Hz at 400 MHz (8192 cycles/sample). Owner permits NAM/VA exclusive per preset, shared hot data SRAM subject to lifecycle/MAP; full VA target 30–50% of DSP peak budget (2458–4096 cycles/sample on DEV_BOARD), not a measurement. Production PM remains a separate constraint. Later LTP, push-pull EL34/6L6GC; tone stack is developed independently.

## Physics and topology

Dempwolf & Zölzer, [DAFx-2011](https://dafx.de/paper-archive/2011/Papers/76_e.pdf), eqs 10–12 and Table 1: Ik = G softplus(Vgk + Vak/mu,C)^gamma; Ig = Gg softplus(Vgk,Cg)^xi + Ig0; Ia = Ik - Ig. Three published fits (RSD1/RSD2/EHX1). Analytic derivative and numerically stable softplus. IMPORTANT: published measurements cover Vak 20–300 V, Vgk -5..3 V; low plate voltage/positive grid may yield nonphysical Ia. No silent clamp; stress counters report excursions. Need compare alternative low-plate model (Koren/Cohen-Hélie or measured fit) before production.

Five linear nodes x,g,a,k,o; source coupling cap or ideal x; grid stopper Rs (parallel Cs), grid leak Rg (parallel Cg), plate Ra (parallel Ca) or stiff B+ (Ra=0), Rk/Ck, coupling Cin/Cout, load Rload, interelectrode Cga/Cgk/Cak. Output A or K. Rs>0; zero capacitors mean absent, except Cin/Cout=0 bypass coupling. Single stage with prescribed input and resistive load, not yet bidirectionally coupled stages. DC follower is biased by external source. DC operating point initializes cap history. BE/TR integration, all linear inverses prepared outside step; nonlinear unknowns z=(Vgk+Vak/mu,Vgk). Nodal voltage v=v0+L*[Ik,Ig]; solve F=z-z0-K*[Ik,Ig] with exact 2x2 Jacobian. Damped double precision Newton is reference only; maximum 50 Newton steps and up to 20 line search evaluations per step, not real-time safe. Explicit state per instance.

## Candidate optimization

Unlike a 2D plate-current LUT, the Dempwolf current equations are separable into TWO 1D curves. Shared cubic Hermite values and slopes in float32; interpolation derivative computed consistently. Domain -16..16 V, step 1/32 V, 1025 points per curve, 16400 bytes total. Analytic fallback outside domain is diagnostic only; production must bound or handle tails without libm. DC initialization misses and runtime misses counted separately. Candidate reference compares identical integration and solver with/without LUT, not float32 runtime parity. Need evaluate linear vs cubic LUT, adaptive knots, polynomial and bounded 2–3 iteration solver; WDF as comparator. Do not equate host time to SHARC cycles.

## Reproduction

Node.js ES modules: `node test.mjs` in this directory. No dependencies. Regression executed in V8 during initial development; JSON in results-stage1.json. Runs 4096 samples/case, two sample rates, five circuits, four rising amplitudes; analytic vs LUT outputs, peak/relative RMS, iteration and validity counters; finite-difference derivative check. No real amplifier audio, independent SPICE validation, oversampling filters, target C/CCES or listening yet. The initial prototype is JS double precision deliberately as a runnable host oracle; next port C99 once cross-checked. Reference results are not physical accuracy or production performance claims.

Next: independent SPICE/ngspice netlists and Koren comparison (especially Vak<20 V); BE/TR and high-rate reference sweeps; C99 implementation with fixed runtime iteration budget, scaled units and caller-owned state; compare error and failure policy, PM/DM/SRAM/cycles in isolated CCES bench. No integration until owner approval.
