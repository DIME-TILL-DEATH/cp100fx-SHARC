# Legacy MONO — SPI runtime and interrupt architecture

> Historical MONO firmware research, not a current implementation guide. Old research source paths, scripts, build commands and test results below describe the original investigation only; those files are not retained in dev. Maintained code and runnable tests: [effect-library](../../sharc-cces/effect-library/README.md). Current decisions: [library-decisions.md](library-decisions.md). Numerical estimates are not target measurements.

2026-12-25. Same LDR blob 8eaf2addc9f3caf84e311ba364ee6e7546ccd4e6. SW = short-word code address; ISA = 48-bit boot address; DM = normal-word data address. Selected instructions manually decoded, no full CFG or hardware trace. Sources: [ADSP-214xx HRM rev1.1](https://www.analog.com/media/en/dsp-documentation/processor-manuals/ADSP-214xx_hwr_rev1.1.pdf), chapter 2 and SPI/register chapters; SHARC Programming Reference rev2.4 core register tables; [Ghidra ISA/VISA definitions](https://github.com/roblg/ghidra-sharc/blob/main/data/languages/sharc214xx.sinc); [STM32 framing](protocol-and-modules.md).

## Runtime SPI configuration

| SW | Operation / evidence |
|---|---|
| 12D57B | `1125 0000 1000`: clear SPICTL (M5=0) |
| 12D580 | `1125 0000 1084`: SPIDMAC=0 |
| 12D583 | SPIBAUD=0x64 (not slave clock source) |
| 12D588 | SPIFLG=0x80 |
| 12D58E | SPICTL=0x000C0000 (buffer flush) |
| 12D591–12D596 | `0f24 0002 4f10 1124 0000 1000`: SPICTL=0x00024F10 |

Runtime is SPI slave, 32-bit word (WL=10b), MSB first, mode 3, input slave select enabled, TIMOD=00 core receive, DMA disabled. The STM32 master clocks two consecutive 16-bit words under one CS assertion. On the SHARC they form one 32-bit word: `(value << 24) | (parameter << 16) | module`. No meaningful reply observed; no full absolute TXSPI address literal in scanned SW, no MCU runtime reply read. Electrical TX behavior, indirect TX access and complete error/overrun policy not established. Do not equate physical MISO with application return data.

## Foreground, hardware RXS versus software update flag

| SW | Evidence |
|---|---|
| 125DF6 | I5=0x1002 (SPISTAT); M5=0 from runtime setup |
| 125ECB | `1002 000b 78f1`: read DM B78F1, branch to update path depending on state |
| 125ED3 | `9b52`: R2=DM(I5,M5) |
| 125ED4 | `023e 0033 0502`: test RXS bit 5 |
| 125ED7 | conditional loop branch |
| 125EDA–125EDE | read SPISTAT, BCLR bit 5, write back; RXS is hardware status, not a software flag; do not assume writing it clears reception |
| 125EDF | CJUMP 1259BC, receive/dispatch |
| 1259C5 | R12=DM(0x1004), RXSPI read |
| 125EE9 | `112d 000b 78f1`: clear update state before call |
| 125EEC | CJUMP 12AA5E, foreground update |
| 1264B6 | `1126 000b 78f1`: write from large audio-handler window; consistent with setting deferred-update flag (M6=1) |

Thus the loop services RXS directly, not via a SPI ISR flag. A separate audio-side deferred update flag B78F1 exists: its trigger and callee semantics still need tracing. Reading RXSPI consumes received data; the redundant SPISTAT RMW is not evidence that RXS is W1C. No need to invent an interrupt-driven command queue. READY edge on DAI P07 / MCU PB9 remains separate handshake; exact timing at every path is not yet reconstructed.

## Interrupt evidence

Boot kernel (not final IVT): ISA 8C006 `0f7b00000000` clears IMASK, 8C085 clears corresponding IRPTL bit, 8C086 `140b00001000` enables IMASK bit12 (P1I, default SPI), 8C087 sets MODE1.IRPTEN, 8C090 `0f7b00000000` clears IMASK again. Boot SPI interrupt is therefore not evidence of runtime SPI interrupt. Final loader vector restoration is described in binary-analysis.md.

Runtime startup SW 124DC9 `0ffd 0000` clears LIRPTL; 124E16 `1422 0000 a078`, 124E19 `1402 0101 1800` update MODE1 including interrupt enable/nesting. Registration function candidate 12DE7E has two application call sites found by full absolute-address scan, with IDs and targets:

| SW call | Encoded ID | Target SW | Runtime mask path | Likely source |
|---|---|---|---|---|
| 125EAC | 0E00000B | 125FD0 | 12D9FC `140b 0000 4000`, IMASK bit14 | P3I, default SPORT1 |
| 125EC1 | 04001012 | 12549F | 12DA6A `140d 0000 4000`, LIRPTL mask bit14 | P10I, default Timer1 |

12DE7E calls 12DD51 and 12DD9E; latter calls 12D97F at 12DDA5. The latter is a generic mask-setting routine: extract low index, class bit12 and high-byte bit number, branch into 5-SW instruction entries at 12D9B6 (IMASK) or 12DA56 (LIRPTL mask field). Example P1I generic IMASK entry 12D9F2 `140b 0000 1000` exists but no application registration with that ID was found. Mask clearing counterparts follow. Generic vector wrappers and generic enable entries are not proof of installed/enabled handlers.

ADI default source map (HRM chapter 2; [ADI SPORT1/P3I clarification](https://ez.analog.com/dsp/sharc-processors/f/q-a/587386/multiple-interrupts-signal-routing-on-adsp-21489)) matches handler behavior: audio DMA plus Timer1/DAI LED. Strong static conclusion: runtime SPI is core polling with no evidence of an enabled SPI ISR. Boot differs. Full proof of absence of indirect registration, PICR remapping and later mask mutations would require complete CFG/target readback; defer, do not claim exhaustive proof.

## Next anchors

[Command table](command-dispatch.md) contains 33 recovered SDRAM entries. IND_SRC (15) writes B7B03; TUNER_PROCESS (14) switches PCG divisor. Next stage LED: trace reads of B7B03 in audio ISR, duty calculation, Timer1 and physical LED polarity. No code change or target run.
