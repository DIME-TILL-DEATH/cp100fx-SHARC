# A2-Full FX slots and reusable effects

## Current profile

A2-Full has two selectable FX positions, FX1 mono before NAM and FX2 stereo after IR, plus dedicated EQ1 and EQ2 positions and a reserved RV position. Do not place individual effect types directly in the chain or select them with build flags. Gate detection is raw ADC L only, gain is applied to mono L after NAM before IR. NAM, Gate and IR algorithms stay unchanged; DSP3 addresses them by slot. RV is outside this task.

The chain contains EQ1 -> FX1 -> NAM -> Gate -> IR -> EQ2 -> FX2 -> RV (reserved). All four EQ/FX positions start empty; no default Chorus/Flanger binding. Each integrated effect now owns its algorithm and framework callbacks directly in `sharc-cces/source/modules/<name>/`. The CCES project compiles native source files, without an effect-library link or generic adapter. The root library contains only unintegrated effects. Former standalone wrappers are retained as frozen host-only reference.

## Implemented callbacks

The four EQ/FX positions (internal IDs are not wire IDs) use the same `cp100fx_dsp_ops_t` and `cp100fx_dsp_module_t` binding as NAM/IR/Gate. There is no separate FX operations descriptor. An algorithm supplies distinct MONO/STEREO implementations and storage sizes as needed; MONO_STEREO supports mono-in/stereo-out processing such as IR. The chain selects at binding and supplies right=NULL to mono callbacks. NAM consumes L only, including monitor/fades; Gate uses raw L only. R ADC is not read by the A2-Full processing chain. The mono stage stays mono through Gate and expands only when needed at IR/EQ2/FX2 or DAC. Empty/faulted/bypassed NAM does not restore ADC R.

`cp100fx_dsp_assign(slot, ops)` is the foreground runtime assignment entry, after chain init. NULL ops detaches. The manager allocates a separate correctly aligned instance from shared SRAM, validates shape/capacity, and will not replace a fixed module. No live graph edits or general-purpose heap. Empty slots return idle/dry; integer mono gain-only path remains. Baked NAM and comparative profile omit assignable positions and the pool.

All ten compact native FX types expose `cp100fx_<name>_mono` and `cp100fx_<name>_stereo` operations with distinct `cp100fx_<name>_mono_instance_t` and `cp100fx_<name>_instance_t` contexts. Both shapes use the same local control encoding and preparation; the algorithm state and snapshot publication live in one typed context. No public standalone runtime API. A type has no global working state. Controls are prepared in foreground, published through two control snapshots and a generation word, and applied at block boundary; history and phase remain ISR-owned. Existing 128-frame bypass and unchanged-block fault fallback retained. FX1 runs only L, with one-plane scratch and one channel of algorithm work; it neither downmixes nor calls the stereo processor. Storage manager is implemented. Type lookup and slot assignment use DSP3. No production effect binding is made at startup.

| Type | Local controls | Stereo channel contract |
|---|---|---|
| EQ | 0..6 gains/cuts, 7..11 signed frequency, 12..16 signed Q | independent L/R |
| Master EQ | 0..2 gains, frequency Hz | independent L/R |
| Chorus | 0..5, six types | mono wet input, stereo wet/dry |
| Flanger | 0..6 | independent L/R |
| Phaser | 0..6 | independent L/R |
| Tremolo | 0..3, 6, time ms | stereo/linked per control |
| Resonance Filter | 0..12, time ms | independent L/R |

Internal generic parameter IDs retain ENABLE=0, FX_BASE+position, FX_TIME_MS, FX_FREQUENCY_HZ. Effect type IDs are separate from slot IDs; DSP3 defines the shared wire enum and parameter mapping.

## Paired control architecture

See [DSP3 SPI contract](spi-control.md): 16 profile-local slots; A2-Full uses EQ1, FX1, NAM, Gate, IR, EQ2, FX2, RV. TYPE/ENABLE and local scalars U16. TYPE is acknowledged with SLOT_STATUS; NAM/IR use existing bulk container lifecycle. The profile admits only the menu types; host tests still cover general mono/stereo modules. STM32 owns requested parameters and replays scalar configuration after reconnect; object reload is distinct.

## Common context interface — implemented

The chain owns the bindings and typed fixed contexts (nam_ctx, ir_ctx, gate_ctx), passes the state through every callback, and gives foreground loaders the same context by slot ID. All ten compact native mono/stereo module pairs use this common descriptor. Channel shape is a property of the selected implementation, not a per-sample switch. Fixed NAM ASM symbols and IR/FIRA hardware ownership are unchanged. Existing individually aligned NAM/IR buffers are allocated by the chain owner in their previous sections; storage_size for those fixed ops describes metadata, not the externally backed hardware buffers. No per-effect singleton instance; no duplicate legacy lifecycle state. Live retirement and shared allocator are implemented. The slot manager owns the instance; loaders of fixed modules use explicit typed contexts as before.

## Additional native modules

| Module | Local controls | Scope |
|---|---|---|
| Compressor | 0..4, linked peak detector in stereo; mono L only | Target batch optimization; DSP3/menu mapping not yet added |
| Preamp | 0,1,3..5, six DF-II sections and original asymmetric clip | CLASSIC only; no performance optimization |
| Power Amp | 0 master, 2 level; internal CP100FX_DSP_PARAM_FX_TYPE selects 0..22 (8 Flat) | CLASSIC only; no performance optimization |

All use native typed contexts and the framework operations, with control-only snapshots and block-boundary application. Power Amp retains all 22 immutable 1024-tap banks (exact original words), off-only bank selection and history reset while fully idle, foreground-only. No bank copy in ISR; stereo has independent histories, mono only one. CLASSIC-only types are rejected by the current A2-Full assignment code; their source directories are excluded from all current target configurations, including TestBench, to avoid reserving their data before CLASSIC memory/layout decisions. Host tests exercise all 23 selector values, including Flat, bank scaling and exact reference parity. This is native source migration, not activation of CLASSIC or extension of the wire ABI.

### Early Reflections (spatial)

Native stereo ops in `source/modules/early_reflections/` preserve the 24 kHz mono-fed tap network, two 64-tap return FIRs, separate dry stereo, dual-voice geometry transitions, tail threshold and 3 s quiet timer. Two external caller-owned 16384-word rings are bound before init; typed state (including FIR histories) stays in SRAM. The foreground initializes only a spare ring, publishes scalar control and voice generation, and the audio callback switches voices at a block boundary. A second geometry request before acknowledgement/retirement is rejected; no ring clear or allocation in the callback. Tail-off retirement uses the existing 128-frame ramps. The current compact A2-Full assignment rejects this external-backed type; actual routing and memory admission are not changed. Owner approved SDRAM ring placement for production spatial effects, not only TestBench. TestBench measures this placement on DEV_BOARD; production resource/timing qualification remains pending. Frozen host reference checks stereo parity, interleaved instances, geometry and tail transitions. No algorithm optimization in this migration.

## Memory and optimization

Owner-approved spatial memory policy: long ER, Delay and Reverb (including Spring) delay/FDN/predelay buffers belong to the qualified external SDRAM pool. Internal SRAM is prioritized for NAM; compact metadata, short filter state and scratch may remain internal subject to MAP. Allocate/prepare/release outside the ISR, with explicit ownership and retirement acknowledgement. Measure external accesses, simultaneous voices and combined-chain peak cycles; capacity is not proof of real-time admission.

Dynamic sharing is implemented in `source/memory/fx_pool.h/.c`. Two disjoint SRAM regions form one logical pool; each allocation is contiguous within one physical bank. The initial budget is 5632 + 3072 32-bit words (34 KiB), not a measured MAP result. See [memory placement](nam/production-memory.md). Out-of-band extent metadata supports up to 16 allocations (one per nonzero slot ID). Best-fit scans live extents, implicitly coalescing adjacent gaps upon release. Allocation rounds up to two float32 words, aligned to even word addresses on SHARC. Current contexts do not require greater alignment; future SIMD/accelerator types may need a larger explicit alignment contract. The allocator never reads or clears raw storage; each module initializes its own state. Capacity, used, largest free and allocation count are queryable by `cp100fx_fx_pool_stats` in C sizeof units (not wire octets). No allocator in ISR, no moving active state, no allocations spanning banks.

`cp100fx_dsp_assign`: validates descriptor and shape; preflights contiguous capacity including the previous slot extent; returns OK (same ops/empty detach), PENDING (accepted), INVALID, BUSY, NO_MEMORY or DISABLE_FAILED. One pending assignment globally prevents another request invalidating preflight. Existing instance fades to OFF; the ISR acknowledges only when needs_process is false. Foreground `cp100fx_dsp_service` (called by idle SPI control service) releases the old extent, allocates, initializes/resets and publishes the new binding OFF, or reports INIT_FAILED/NO_MEMORY and leaves slot empty. During transition reject writes and context access for that slot; the other slot stays active. Do not retain a slot context across service. Poll `cp100fx_dsp_assignment_status` for accepted operations. DSP3 SLOT_STATUS reports assignment result and bound type; STM32 owns the desired state. Fixed NAM/IR/Gate retain separate backing and hardware ownership. Currently CPU-only FX; future DMA effects require verified idle semantics. Memory admission does not imply CPU admission.

Independent slots share only immutable code/tables, not history. Two Chorus delay rings need 4096 words plus state/controls, mono+stereo Flanger rings 6144 words plus state/controls; these are source-derived counts, not measured target sizes or certified simultaneous CPU loads. Mono EQ/Master EQ, Flanger, Phaser and Resonance Filter retain one channel of history; Tremolo retains one phase and gain and computes one waveform (its stereo control is accepted but does not affect mono L). Chorus already uses a single 2048-word wet ring in stereo, so mono has the same state size but computes only the L wet output, omitting unused taps and stereo mixing. Mono output follows stereo L for identical input planes; this is a regression oracle, not the production execution path. Future IR8192 / stereo IR must revisit bank budget rather than silently overwrite the pool.

Previously implemented optimizations retained: symmetric Detune window saves 1024 words (4 KiB) without numerical approximation; compact shared immutable sine LUT; FL/PH prepare common stereo coefficients once; comparison-only bypass ramp. Further candidates: SIMD stereo DF2/all-pass, circular ring addressing, common LFO calculations, precomputed Tremolo shape LUT instead of per-sample powf; qualify IIRA transfer overhead for short blocks before use. No FIRA reserved by these modules. Historical [compute budget](legacy_firmware/compute-budget.md) estimates are not new measured cycles. The moved algorithms use nominal 48 kHz, actual DEV_BOARD 48828.125 Hz; retuning must be qualified.

## Console and remote editor (future STM32 interface)

Unlike the paired SPI transport, a remote client may not have the same schema/version as the device. Query current slot type, enabled/assignment status and parameter values from STM32's runtime model; no routine SPI round-trip for type discovery. Reuse the same descriptor/setter path for panel, Console, MIDI and remote clients. Provide stable slot/type/local parameter IDs and a versioned schema. A generic web editor could additionally query metadata (name, value encoding/range, step, unit, enum labels, default and optional visibility) from STM32, only if needed. Avoid transmitting metadata on every change; request on connect/type change and notify applied changes. Names, commands, serialization and compatibility with PangaeaApps are future design work. Do not expose legacy preset binary layout as the external API.

## Verification

Run `make -C sharc-cces/tests/fx test`, `word-test`, `sanitize`, and the standalone library tests. Ten stereo modules are tested against frozen pre-migration reference instances and interleaved separate contexts of the same type. Each mono module is tested for exact L parity with a dual-mono stereo reference, valid/invalid local controls, mode changes, partial blocks, bypass reversal and unchanged-block fault handling. Mono context size must be smaller than stereo except for Chorus, whose wet ring is shared in both shapes, and Compressor, whose detector and controls are shared in both shapes. Chain test assigns a mono/stereo callback pair with the same type ID, verifies independent state and routing, wrong shape and failed preflight, then replaces a real stereo Chorus with Flanger after fade/ISR acknowledgement. Also tests busy, idempotent assignment, init failure, detach and preservation of the other slot. Pool test covers alignment, metadata exhaustion, fragmented gaps, coalescing, replacement preflight, data isolation across 4000 deterministic allocation/release operations and zero-capacity baked build. The chain test also exercises real dual Chorus with independent controls and live mono Chorus-to-Flanger replacement, then 42 real mono/stereo pairs using the shared allocator with both EQ positions resident. Real Gate tests additionally verify independent contexts and raw R rejection. Empty slots preserve integer mono L bypass. Historical pre-migration host CI including paired protocol passed; new native-module CI and CCES build, MAP and real-time resource admission remain pending. Host tests do not establish cycle costs or target memory placement.


## A2-Full extension — dedicated EQ positions

The approved A2-Full chain includes dedicated EQ1/EQ2 and reserves RV without reverb in CCES: EQ1 (mono) → FX1 (mono) → NAM → Gate gain (raw ADC L detector) → IR → EQ2 (stereo) → FX2 (stereo) → RV (reserved, no ops) → master/DAC. DSP3 wire slots follow order 0..7; internal nonzero IDs remain allocator keys. EQ1/EQ2 accept only EQ or detach, start empty and allocate from the existing pool on assignment. Resonance Filter is only assignable to mono FX1; host-only stereo oracle remains for regression/research, not A2-Full admission. EQ/Master EQ remain in internal generic FX regression coverage, but the FX menu offers only NONE, Chorus, Flanger, Phaser, Tremolo, and (FX1 only) Resonance Filter. Sidechain always refers to raw ADC input, never a processed signal; only Gate uses it now. Target memory and CPU with both EQs remain to be qualified. DSP3 maps the existing bulk and slot APIs; see the paired STM32 integration.

### Optimization pass 1 (measured)

Settled unity bypass loops for eight compact effects omit repeated ramp checks while retaining the transition path and exact mix expression. EQ/Master EQ use inline fixed-length DF2/first-order hot paths, with original kernel reference left unchanged. ER uses immutable normalized tap weights, one read per unchanged all-pass tap, local ring/cursor access and same-order FIR64 two-span accumulation. No algorithm approximation or change to memory policy. Gate/NAM/IR and CLASSIC-only modules unchanged. See [hardware baseline and acceptance](dsp-testbench-baseline0.md); [Pass 1 hardware report](dsp-testbench-pass1.md) confirms all 390 phase hashes and improved EQ/ER timing, with remaining compact transition peaks nearly unchanged.

### Optimization pass 2 (measured)

Native Flanger/Phaser/Resonance Filter per-sample inline kernels preserve original arithmetic and controls; ER paired FIR64 retains per-channel sum order with fallback for unequal cursors. No context or topology change, no explicit SIMD or approximation. See [Pass 1 report and Pass 2 acceptance](dsp-testbench-pass1.md). [Pass 2 hardware report](dsp-testbench-pass2.md) confirms all 390 phase hashes and reduced FL/PH/RF/ER peaks. Host verification remains separate.

### Optimization pass 3 (candidate)

Inline Chorus/Tremolo/Compressor exact scalar paths. Linked Tremolo skips the unused B waveform while preserving separate gain smoothing; ER skips only settled enabled tail ramps. No context or topology change, no explicit SIMD or approximation. See [Pass 2 report and Pass 3 acceptance](dsp-testbench-pass2.md). Host and target verification pending.

### Owner performance criteria

See [per-effect CPU targets](dsp-effect-cpu-targets.md). Modulation ≤2%, EQ ~1%, reverb ~5%, with continued clean optimizations below target; the objective is individual effect efficiency. No all-effects-simultaneous A2-Full requirement. Keep separate mono/stereo measurements and transition maxima; actual supported chain admission is a separate task.


Owner approved consolidation of all remaining effects and first implementation of shared FIRA resources. Delay and six Reverb families are now staged under source/modules/spatial and source/modules/spring, with all remaining tests/assets in tests/spatial; effect-library is removed. Native runtime ops and external-memory binding for these staged kernels are pending; current CCES excludes their source directories to avoid duplicate common symbols and large SRAM state. Use qualified SDRAM for long delay lines and preserve existing test oracles. FIRA/IIRA use one mutually exclusive hardware domain; generic resource request/handle/retirement APIs, only FIRA backend implemented. Tail transition: overlap only with qualified CPU, memory and same-accelerator schedule; otherwise wait for old tail and DMA retirement, no silent fallback or forced cutoff. See docs/design/fira-resource-manager.md. Keep the compact TestBench case list unchanged until spatial ops qualify. No merge to dev before target/host qualification.
