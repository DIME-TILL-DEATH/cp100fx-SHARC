# MONO legacy feedback, tuner, meters, LED and SPI return

> Historical MONO firmware research, not a current implementation guide. Old research source paths, scripts, build commands and test results below describe the original investigation only; those files are not retained in dev. Maintained code and runnable tests: [effect-library](../../sharc-cces/effect-library/README.md). Current decisions: [library-decisions.md](library-decisions.md). Numerical estimates are not target measurements.

2026-12-25. OWNER requests explicitly include LED blinking, smooth fade, signal/status relationship, DSP↔STM32 audio link for screen meters/tuner and actual use of SPI MISO. Keep these tasks alongside module reconstruction, not as optional extras. [Coarse binary map](firmware-map.md), [board](mono-hardware.md).

## STM32 evidence: separate audio sideband

Source: [serial.cc](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx/blob/dev/src/application/periphery/serial.cc), [tuner_task.cc](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx/blob/dev/src/application/tasks/tuner_task.cc), [tuner_task.h](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx/blob/dev/src/application/tasks/tuner_task.h), [display_task.cc](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx/blob/dev/src/application/tasks/display_task.cc), [sharc.h](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx/blob/dev/src/application/periphery/sharc.h).

- HW_I2sInit(): SPI3/I2S3ext, slave TX + full-duplex RX, Phillips, 32-bit slots, external clocks. DMA1 Stream2 RX, Stream7 TX; circular 8 halfwords, HT/TC ISR selects one frame of two 32-bit words. 48k config field is not actual Fs in slave.
- DMA1_Stream2_IRQHandler(): increment tap_temp (until 131071); set PC5 LED4G; cr=ror16(adc_data[index].left.sample), cl=ror16(adc_data[index].right.sample); arithmetic shift each signed value >>8 to signed 24-bit values ccr/ccl; call DisplayTask->VolIndRoutine(ccl,ccr), then TunerTask->IsrRoutine(ccl). Outside tuner, write ror16(cr) to both TX channels; tuner early return skips these writes. Thus there is MCU→DSP I2S data as well as DSP→MCU. SHARC use of returned samples is **not established**.
- Schematic PN_FX Rev 2B sheet 1: I2S_CK DAI_P01→STM32 PB3, I2S_WS DAI_P06→PA15, I2S_EXT_SD DAI_P19→PB4 (I2S3ext RX), I2S_SD PB5→DAI_P13 (SPI3 TX). Verify legacy SRU destinations and clock generation; distinct from AK4621 DAI P05/P09/P10/P20/P08. Direction inferred from STM32 peripheral mode.
- TTunerTask constants Fs=3999.91 Hz, N=512, n=256. Initial SHARC PCG/SRU decode now establishes shared 48 kHz clocks. The previous ~4 kHz physical stream hypothesis is superseded; tuner Fs discrepancy remains. Check runtime clock changes and decimation/filter, slot order and meaning; see [audio-link-and-usb](audio-link-and-usb.md).
- VolIndRoutine takes absolute peak of both channels, counts 4000 ISR calls then issues GUI command and resets peaks when active. At initial 48 kHz approximately 83.35 ms refresh (4001 calls in normal counter path); verify runtime Fs and mode-specific behavior. Off/LED modes return before reset. Not DSP-computed peak telemetry.
- Tuner runs on STM32: scale signed sample by 0.000000119f, COMP_Out, LPF 500 Hz, collect two overlapping 512-sample frames offset 256, Hann, FFT, find_tone, estimate Hz/note/cents. Peak >1500 gate for note display; GUI lights LED_TAP_GREEN when 62 < arrowPosition < 66. Tuner enable mutes codec, sends module 14 param 0 (comment: blinking TAP off), module 15 param 9 value 0; disable sends module 14 param 1 and unmutes codec. No evidence that SHARC calculates pitch or FFT for this tuner.

### Monitor selector

DSP_ADDRESS_IND_SRC=15; SetIndicator sends first word selector (parameter field, value=0), second word 15. Source enum: 0 OUT, 1 CAB1, 2 AMP, 3 CAB2, 4 FLANGER, 5 CHORUS, 6 TREMOLO, 7 PHASER, 8 PREAMP, 9 IN. Trace this dispatch in 1259BC / associated tables, then all reads of stored selector, candidate tap buffers and conversion to 24-bit output. These are semantic anchors for actual module functions, not processing order. Check whether each channel contains different taps or input/output. Commands module 14 TUNER_PROCESS and module 32 GLOBAL_TEMPO are further LED/timing anchors.

## SPI reverse channel

STM32 sharc.cc legacy calls SHARC_SendData (wait TXE, write SPI2), wait BSY at end; no SPI RX reads in SHARC transactions in this file. READY is separate DAI_P07 → PB9 edge handshake. Hardware MISO wired; roles are reversed at boot (STM32 slave sends LDR to DSP master), so do not equate unused runtime reply with physically unused wire. No decoded application reply expected by inspected MCU routines. Other SPI devices share bus; do not generalize to their read paths.

Binary scan of initialized SW region: direct candidate SPIA status 1002 and RXSPI 1004 accesses (see map), init writes 12D57B (1000), 12D580 (1084), 12D583 (1005), 12D588 (1001), 12D58E/12D594 (1000). No contiguous SW parcels 0000 1003 or 0000 2803 (candidate TXSPI/TXSPIB addresses) in any INIT_L16 data. No direct absolute TX register access or full-width literal of that form found; does not exclude short immediate, indirect pointers, boot kernel, DMA, hardware zero/stale replies or other bus behavior. Thus runtime MISO payload likely unused, not proven electrically disabled. Need decode SPICTL/SENDZ/TIMOD, SRU2 MISO buffer enable and DMA configuration; inspect all pointer-based TX writes. Confirm on original board only if needed.

## LED code anchors

SCHEMATIC: LED1G DAI P04; LED1R P18; LED2G P17; LED2R P16; LED3R P14. MCU [led.h](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx/blob/dev/src/application/periphery/led.h) explicitly comments TAP_RED and FX_GREEN controlled by SHARC; LED_TAP_GREEN handled by MCU PB11 in MONO led.cc. Do not assign net LED1/2 functions until physical front-panel mapping verified.

Earlier provisional IOP mapping (now corroborated for the relevant registers by ADSP-214xx HRM Appendix A): related SHARC family [timer/register definitions](https://www.scribd.com/document/1007409871/Appendix-v1-0) and [SRU_PIN3](https://www.manualslib.com/manual/3222275/Analog-Devices-Sharc-Adsp-21368.html?page=240); exact ADSP-21489 def21489.h and sru.h not available here. Addresses 0x1408 TM1STAT, 0x1409 TM1CTL, 0x140B TM1PRD, 0x140C TM1W and 0x2460..2464 SRU_PIN0..4 are strongly consistent with observed code. 7-bit pin field inference from masks in binary; pin 14 field bits 7..13 of PIN3, 16 bits 21..27, 17/18 fields 0..6/7..13 PIN4, 4 bits 21..27 PIN0. HRM SRU table A-79 confirms 0x7E=LOW, 0x7F=HIGH. Verify physical LED polarity.

### Short ISR 12549F (registered P10I)

Raw words:
```
12549F 1002 0000 1408   R2 = DM(0x1408)
1254A2 023e 0030 0122   R2 = BSET R2 BY 1
1254A5 1102 0000 1408   DM(0x1408) = R2
1254A8 1002 0000 2463   R2 = DM(0x2463)
1254AB 0f81 c07f       R1 = sign_extend(0xc07f)
1254AD 4dfe 0e04 0221  compound compute/context (needs full decode)
1254B0 0f81 3f00       R1 = 0x3f00
1254B2 cd21            R2 = R2 OR R1
1254B3 1102 0000 2463   DM(0x2463) = R2
1254B6 083f 343f 1901  return idiom candidate
```
This is strong evidence for timer service that changes DAI_P14 (LED3R): likely masks field 0x3F80 and selects 0x7E (0x3F00 >>7). In big ISR 126A1B read 2463, 126A1E load 3F80, 126A20 OR, 126A21 write 2463; then 126A24 read 1408, 126A27 BSET bit 10, 126A2A write 1408. Same field can select 0x7F. Opposite pin source selections, timer arm/ack pattern: **candidate software pulse/PWM for LED3R, not yet a verified fade algorithm**. HRM confirms LOW and HIGH respectively; physical on/off polarity still to verify.

Timer init at 12D59E–12D5CA: writes 1409/1408, value 0x000FFFFF loaded and written to 140B (period candidate), period-derived value to 140C, OR 0x14 into 1409, BSET bit10 in 1408. Timer clock, duty and prescale unresolved; follow 140C writes near 127D91, 1282BE, 12A066, 12D644/12D65C. This is a concrete starting point for fade/blink/pulse width.

### Large audio ISR LED-related region

| SW address | Binary evidence / candidate |
|---|---|
| 1260E2–126102 | RMW of PIN3 field mask C07F and values 3F00/3F80, branches on DM B7B02 and 772631 |
| 126138–12614B | PIN4 references, beginning of indicator candidate branches |
| 1268E9–1269EB | PIN4, PIN0 and PIN3 RMW clusters, possible meter LED level/clip outputs |
| 1269F2–126A2C | DM B78D0/B78D1, compare constant 0x258 (600), PIN3/Timer1 control and branch to return |
| 126A4E–126AA3 | additional PIN3/PIN4 conditional writes, DM B7B06 and float constant 0x3A03126F (~0.0005), candidate status/level decay branch |
| 126B5E–126B7B | another PIN3 RMW in helper area, also 24C1 |
| 12D0FA–12D47B | initialization of SRU pin fields and enables |

Keep LED code separate from DSP effect processing, but trace state fed by audio samples and MIDI/preset/tap/mute/tuner events. Need characterize LED attack, peak hold, release/fade law, blink rate/phase, PWM timer period/duty, clipping thresholds, exact color/status mappings, behavior during startup, tuner and bypass. No measured behavior or recovered envelope formula yet. Verify whether ISR is pulse end rather than periodic timer; distinguish audio-rate updates, timer IRQ and foreground state.

## Follow-up: explicit menu switching and timing

STM32 [guimodules.cc](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx/blob/dev/src/application/gui/menus/modulesmenu/guimodules.cc) createPhaserMenu (line 297), createFlangerMenu (321), createChorusMenu (357), createTremoloMenu (546) call menu->setIndicator(LED_INDICATOR,DSP_INDICATOR_x). ParamListMenu::show → DisplayTask::SetIndicator → SharcTask::setParameter(15,source,0). Sources PH=7, FL=4, CH=5, TR=6. Delay and DelayTap menus set TAP_DELAY via setTapDestination, while Tremolo sets TAP_TREMOLO as well as LED selector. Delay does not explicitly set LED source here; do not assume default source from an uninitialized member. AbstractMenu::returnFromChildMenu selects VOL_INDICATOR_OFF, DSP_INDICATOR_OUT; ModulesMenu::show likewise restores output. Follow system.cc TAP handling, module 32 and delay time writes, plus command 15 dispatch in DSP. Tuner module 14 can override blink.

ADSP-214xx HRM confirms TM1STAT 1408, TM1W 140C, SRU_PIN3 2463, P14 field and static LOW/HIGH source values. Short ISR writes P14 LOW after timer status RMW, audio ISR tail writes HIGH and timer status control. Strong pulse-end/PWM candidate, still no recovered exact intensity law. 12673B calls 12D5F7, which computes timer width using floats (writes 12D644/12D65C); recover source and range, actual period/IRQ timing and polarity.

SPI follow-up: SPISTAT bit 5 RXS, RXSPI 1004 (HRM Appendix A). 12D580 writes zero to SPIDMAC 1084, final SPICTL write at 12D594 sets 00024F10. Direct RXS polling is visible in foreground, not a software flag. TIMOD=00 may generate a hardware interrupt request; no additional CPU ISR found yet. Exhaust PICR/IMASK/MODE1, all registration paths and runtime changes before declaring no SPI IRQ. See [plan](reconstruction-plan.md).

## Follow-up: tuner clock and selector anchor

ID14 TUNER_PROCESS → 125B44 → 126B52 switches shared audio clocks by factor 12 (48k/4k); this supersedes earlier uncertainty. ID15 IND_SRC → 125B4E → write DM B7B03 at 125B54 (parameter low byte). Next trace B7B03 reads and link source values to PWM/TAP/audio signals. See [command dispatch](command-dispatch.md), [SPI/IRQ](spi-and-interrupts.md) and [audio link](audio-link-and-usb.md). No LED behavior target-tested.

## Stage 3 — recovered LED algorithms

See [led-reconstruction.md](led-reconstruction.md): IND_SRC=4/5/6/7 selects four effect-side phase states; repeated folded-square width formula, Timer1 single-width/software edge on P14, TAP countdown B7B02/772631, separate input/output peak window and thresholds 0.0005/0.4/0.8. The earlier decay hypothesis for 0.0005 was incorrect: it is compared, not subtracted. Physical timing, polarity and detailed state branches remain untested.
