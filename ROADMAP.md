# CP100FX — Roadmap

## Current baseline

**DEV_BOARD PN_EB_V1A audio path is operational.** The owner confirmed audible audio at the headphone output after programming STM32 and running SHARC standalone from CCES.

This milestone establishes the basic AK4621 ADC → ADSP-21489 → AK4621 DAC path. It does not by itself establish production boot, runtime STM32↔SHARC integration, long-duration stability, or all MONO/STEREO hardware variants.

## Development stages

1. **Base audio path — complete**
   - DEV_BOARD clock ownership and physical routing are configured.
   - AK4621 is initialized by STM32.
   - SHARC SPORT3 RX / SPORT0 TX and DMA pass audio through to the codec DAC.
   - Audible output has been confirmed by the owner.

2. **DSP audio pipeline**
   - Establish the intended signal-processing graph and sample representation.
   - Review gain staging and define the expected unity/bypass behavior.
   - Add and validate processing blocks incrementally on the working audio path.

3. **STM32 ↔ SHARC runtime integration**
   - Reconcile standalone operation with the normal SHARC boot and SPI protocol.
   - Define the transition from CCES-loaded development firmware to STM32-controlled startup.
   - Keep packet layout, READY/handshake and runtime parameter semantics synchronized across repositories.

4. **Production hardware variants**
   - Verify MONO_MODEL and STEREO_MODEL mappings against their corresponding schematics.
   - Validate board-specific clocks, codec control and audio routing before enabling the variants as supported hardware targets.

5. **Reliability and release**
   - Establish repeatable build configurations and target memory/linker checks.
   - Validate sustained audio operation, channel integrity, clipping/noise and DMA timing on target hardware.
   - Document release and programming procedures.

## Scope discipline

Do not treat DEV_BOARD success as proof of production boot or MONO/STEREO compatibility. Keep board-specific facts explicit and preserve cross-repository compatibility.
