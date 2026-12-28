# Legacy MONO audio link: SPORT, DMA, clocks and USB Audio feasibility

> Historical MONO firmware research, not a current implementation guide. Old research source paths, scripts, build commands and test results below describe the original investigation only; those files are not retained in dev. Maintained code and runnable tests: [effect-library](../../sharc-cces/effect-library/README.md). Current decisions: [library-decisions.md](library-decisions.md). Numerical estimates are not target measurements.

2026-12-25. BINARY source: Pangaea_CP100FX_1.ldr blob 8eaf2addc9f3caf84e311ba364ee6e7546ccd4e6; same source as [binary-analysis](binary-analysis.md). SW addresses are 16-bit code words, DM addresses normal words. Selective manual decoding and scans, not complete CFG or target measurements. Register definitions: [ADI ADSP-214xx HRM](https://www.analog.com/media/en/dsp-documentation/processor-manuals/adsp-214xx_hwr_rev1.1.pdf), [readable mirror](https://www.scribd.com/document/120404108/SHARC-Processor-Hardware-Reference-Manual), Appendix A/B, SRU tables A-67/A-79, SPCTL A-84; compare with [Ghidra ISA/VISA](https://github.com/roblg/ghidra-sharc). Schematic pin names in [mono-hardware](mono-hardware.md). Names below are working interpretations, not original symbols.

## 1. Initial clock tree

Initial DM globals: E49C8=18, E49C9=4, E49CA=256. PLL sequence at 129F92–129FD7: PMCTL RMW includes (R2 & signextend(FEC0)) | 8012 at 129FB2 vicinity, then clears PLLBP bit 15; final mask FFE3FF3F OR 00040200 selects PLLD=00 (/2) and DIVEN. From 24.576 MHz CLKIN, PLLM=18, INDIV=0: CCLK=24.576*2*18/2=442.368 MHz; PCLK=221.184 MHz. Calculated configuration, not measured. This frequency must NOT be copied to modern hardware without speed grade, voltage and thermal validation.

| SW write / range | IOP DM | Value / interpretation |
|---|---|---|
| 12D2B1 | 24C1 PCG_CTLA1 | 18 from E49C8; clock divisor |
| 12D2B7 | 24C0 PCG_CTLA0 | 80000000, clock enable |
| 12D2BC | 24C5 PCG_SYNC1 | 4, CLKA_SOURCE_IOP |
| 12D2C9 | 24C2 PCG_CTLB0 | C0000100, enable clock/FS, FS divisor 256 |
| 12D2DC | 24C3 PCG_CTLB1 | C0200004, external source clock/FS, clock divisor 4, phase 2 |
| 12D2E0–12D2EA | SRU_CLK4 | PCG_EXTB_I source=28 (PCG A) |
| 12D39D–12D3A4 | SRU_PIN0 | P01=39 hex PCG_CLKB |
| 12D385–12D38F | SRU_PIN1 | P05=39 hex PCG_CLKB |
| 12D3C6–12D3CF | SRU_PIN1 | P06=3B hex PCG_FSB |
| 12D3B2–12D3BC | SRU_PIN2 | P09=3B hex PCG_FSB |
| 12D36D–12D377 | SRU_PIN1 | P08=38 hex PCG_CLKA |

Result: MCLK=12.288 MHz, BCLK=3.072 MHz, LRCLK=48 kHz, shared by codec and STM32, 64 clocks per stereo frame. This supersedes previous 4 kHz sideband clock hypothesis. Additional writes to PCG_CTLA1 at 126B6E and 126B7B and E49C8 at 126B5A may change clocks in runtime; trace before claiming constant Fs in every mode.

Independent STM32 evidence: [system.cc](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx/blob/dev/src/application/system.cc) uses tap_temp <= 2730*48 (comment 48kHz dma) and tap_temp/48 milliseconds. [serial.cc](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx/blob/dev/src/application/periphery/serial.cc) increments tap_temp for each RX DMA half/full frame. Tuner Fs=3999.91 in tuner_task.h conflicts with 48 kHz initial physical stream; no verified /12 decimator identified yet. Check source history, all tuner sample selection and runtime clock changes. No claim tuner is correct/incorrect until resolved.

## 2. Routes and SPORT configuration

| Signal | SHARC path | DAI |
|---|---|---|
| codec ADC | SPORT1A RX | P10 |
| codec DAC | SPORT0A TX | P20 |
| STM32 TX | SPORT1B RX | P13 |
| STM32 RX | SPORT0B TX | P19 |
| additional output | SPORT3A TX candidate S/PDIF path; exact encoding/routing to verify | P03 candidate |
| shared BCLK | PCG B | P01/P05 |
| shared FS | PCG B | P06/P09 |
| codec MCLK | PCG A | P08 |

Evidence: 12D435–12D44? SRU_PIN4 sets P20 field (bits 21..27) to 14 hex and P19 (14..20) to 15 hex; 12D44A–12D45E SRU_DAT0 sets SPORT1A input source 9 (P10) in bits 12..17 and SPORT1B source 12 (P13) in bits 18..23. P13 input buffer direction established during SRU setup. Check exact P03 route independently.

| SW write | SPORT control | Value |
|---|---|---|
| 12D539 | SPCTL1 0C00 | 013C09F1, RX A+B, 32-bit I2S, chained DMA |
| 12D53F | SPCTL0 0800 | 033C09F1, TX A+B, 32-bit I2S, chained DMA |
| 12D545 | SPCTL3 0400 | 020C09F1, TX A, 32-bit I2S, chained DMA |

## 3. DMA chains and buffer evidence

TCBs in initial DM E49A8–E49C7 are four words (chain pointer, count, modify, index). Every count=2, modify=1. Code takes low 19 bits of descriptor tail address and sets bit 19 when writing CPSP. Chain addresses below expressed as decoded normal-word addresses.

| CPSP write SW | IOP | Chain start tail | TCB bases | Buffer(s) |
|---|---|---|---|---|
| 12D4DB | 0C4B SPORT1A | E49AF | E49A8/E49AC ping-pong | E4BCC/E4BCE |
| 12D4F3 | 0C4F SPORT1B | E49B3 | E49B0 self-loop | E4BD0 |
| 12D505 | 0C43 SPORT0A | E49BB | E49B4/E49B8 ping-pong | E4BD2/E4BD4 |
| 12D51D | 0C47 SPORT0B | E49C3 | E49BC/E49C0 ping-pong | E4BD6/E4BD8 |
| 12D530 | 044B SPORT3A | E49C7 | E49C4 self-loop | E4BDA |

B78E6..B78EB initial pointer table: E4BCE E4BCC E4BD4 E4BD2 E4BD8 E4BD6. Matches ADC/DAC/STM32 TX pairs. No E4BD0 pointer there. Scan all initialized SW words for adjacent 000E 4BD0 finds no direct full-address code reference. Initial descriptor E49B0 establishes a real incoming DMA transfer from STM32, not merely physical wiring. **Probable unused consumer**: no direct evidence of DSP computation consuming returned samples. This does not exclude base+offset accesses, indirect pointers, other aliases or generated addresses. Trace DAG/register definitions, pointer arithmetic, memory aliases and accesses in complete audio ISR and helpers, then if necessary perform controlled distinct L/R stimulus and inspect buffer versus output on MONO. Do not call unused conclusively.

DMA count implies one stereo frame per descriptor and points toward per-frame interrupt rather than modern 32-frame callback. Verify actual SPORT completion interrupt (PICR, mask and handler entry) and ISR cadence before asserting. Five DMA chains total including additional output.

## 4. USB Audio feasibility (new feature, not legacy reconstruction)

Existing physical 48 kHz stereo full-duplex I2S and STM32F405 USB FS are suitable. Current firmware [usb_task.cc](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx/blob/dev/src/application/tasks/usb_task.cc) selects CDC/MSC, initializes USB_OTG_FS_CORE_ID; no existing UAC. See [STM32F405/407 RM0090](https://www.st.com/resource/en/reference_manual/rm0090-stm32f407-advanced-armbased-32bit-mcus-stmicroelectronics.pdf) and USB 2.0 FS isochronous transfer requirements. USB FS 12 Mbit/s, max 1023 bytes/isochronous endpoint/frame. Calculated stereo 48 kHz payload:

| USB sample width | Nominal bytes/ms per direction | Worst 49-frame packet | Aggregate payload Mbit/s |
|---|---:|---:|---:|
| 16 | 192 | 196 | 3.072 |
| 24 packed | 288 | 294 | 4.608 |
| 32 | 384 | 392 | 6.144 |

Bandwidth plausible including overhead, not benchmarked. 32-bit I2S slots carry 24-bit samples; keep slots unchanged. Start with separate UAC1 16-bit stereo mode; target packed 24-bit. SHARC remains audio clock master; USB SOF differs, require asynchronous playback feedback (FS UAC1 10.14, 3 bytes), variable capture packet sizes and buffering; fixed 48 samples per SOF alone eventually overruns/underruns. Handle endpoint restart, discontinuities, mute, drift and underruns. 47/48/49-frame example for near-nominal 48 kHz.

STM32 changes: add UAC descriptors/control/alternate settings, ISO IN+OUT+feedback endpoints, schedule USB IRQ and DMA; review usbd_conf.h endpoint/interface limits and usb_conf.h FIFO (currently FS RX128 + TX0 64 + TX1 128 =320 words, TX2/3 zero). Rebalance and validate FIFO capacity/endpoint assignment; composite CDC+UAC may exceed available nonzero IN endpoints, so do not start with composite. Convert current circular 8-halfword DMA with per-frame HT/TC to block DMA, e.g. 32 or 48 stereo frames/half, with DMA-visible SRAM not CCM, ring buffers and initial 4–8 ms latency budget to tune. Maintain meter/tuner/TAP timing explicitly; resolve tuner decimation first. Measure CPU/ISR time, SRAM, USB scheduling, latency, clock drift and audio integrity under UI/SD/MIDI loads.

SHARC changes for a later separately agreed feature: connect SPORT1B RX to block buffers; explicit route USB playback to DAC or reamp through DSP; select dry/wet/stereo/DI output on SPORT0B; preserve legacy monitor selector semantics or supply alternate telemetry; prevent feedback loops and clipping, synchronized mode switches. Digital stereo does not give MONO two analog input channels. No board change appears necessary for MONO already equipped with operational USB port, but firmware and physical verification required. No USB code, board/CCES tests, or production changes in this milestone.

## 5. Acceptance of stage 1

Initial physical routes, register values and descriptor topology reconstructed. Still open: exact use of returned samples, runtime rate/mode changes, IRQ cadence, tuner discrepancy, real tap signals, SPDIF data path, full CFG. USB Audio is feasibility only, not implementation authorization. See [plan](reconstruction-plan.md).

## Follow-up — bounded stage-1 closure

Tuner frequency discrepancy resolved by static evidence: DM command table 660008+14=660016 points to SW 125B44, calling 126B52. This routine writes 216 (0xD8) to E49C8 at 126B5A and to PCG_CTLA1 at 126B6E; alternate path writes 18 at 126B77/126B7B. MCU TUNER_PROCESS enable parameter 0 and disable parameter 1 correlate with these paths. STM32 SpectrumBuffsUpdate stores consecutive calls, no /12 decimator. Since PCG B derives from PCG A and both codec and MCU share clocks, nominal rates switch 48k→4k→48k. Exact 3999.91 Hz, clock transition timing and codec behavior not measured. USB Audio implementation must handle tuner transition (e.g. retain 48k and decimate tuner input, or suspend/reconfigure streaming); design decision deferred.

RX consumer bounded follow-up: scan all 39930 initialized SW parcels and initialized NW data including external memory for E4BD0/E4BD1 and plausible LW/SW aliases (725E8, 1C97A0..3); only pointer E49B3=E4BD0 in DMA descriptor, no new consumer. Absence of indirect use not proven; physical DMA configured but not target-measured. Owner explicitly allows deferral; do not block DSP reconstruction. Stage 1 closed for current scope, unresolved RX consumer retained. [SPI/IRQ stage](spi-and-interrupts.md), [dispatch](command-dispatch.md).
