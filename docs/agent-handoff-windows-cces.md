# Windows AI-Agent Handoff: CP100FX Rev. 3A CCES Project

## Goal

On a Windows machine with CrossCore Embedded Studio (CCES), the cc21k compiler, ADSP-21489 support, and the relevant examples installed, complete the source scaffold as an ADSP-21489 project. The goal is a CCES project that builds a `.dxe`, can produce an `.ldr` compatible with the actual board, and processes AK4621 audio with master-volume control. Do not claim that boot, clocks, SDRAM, codec format, or the audio path work without a successful build and bench measurements.

Work in the existing project checkout; do not create another worktree.

## Project materials

**Reference documents:**

- `docs/sharc-electrical-and-firmware-guide.md` — Rev. 3A connections, AK4621, boot, audio path, memory, bring-up plan, and separation of confirmed facts from hypotheses.
- `docs/sharc-dsp.md` — STM32 runtime protocol and preset/IR data streams.
- `docs/cces-project-setup.md` — cc21k ABI, source scaffold, STM32 protocol, and unfinished hardware integration.
- `docs/PN_FXS_V3A-circuit.PDF` — original three-sheet schematic; visually verify nets and pins before making hardware decisions.

**Source scaffold:**

| Path | Purpose and status |
| --- | --- |
| `sharc-cces/source/cp100fx_app.c` | `main()` entry point, startup/runtime pair handling, and audio-DMA callback. It depends on unimplemented functions declared in `cp100fx_platform.h`, so it cannot yet link into a complete executable. |
| `sharc-cces/source/cp100fx_platform.h` | Hardware-layer interface for safe initialization, arming pair reception and asserting ready, checking SSEL, waiting for SPI completion, and starting audio DMA. The implementation is missing. |
| `sharc-cces/source/cp100fx_protocol.c/.h` | Parses the startup preset stream and runtime primary/secondary IR and parameter packets. Unknown effects are ignored while their payload is consumed. The parser does not generate the ready signal; that belongs to the unimplemented platform driver. |
| `sharc-cces/source/cp100fx_audio.c/.h` | Q1.23 stereo processing with separate master and expression-volume state. Low-level SPORT/DMA setup is not implemented. |
| `sharc-cces/source/cp100fx_sru_data_routes.c/.h` | SRU data routes DAI_P10 → SPORT3 RX and SPORT0 TX → DAI_P20; configures DAI_P07 as a ready output, idle high with an active-low pulse. |
| `sharc-cces/source/cp100fx_sru_spi_routes.c/.h` | Runtime SPIA SRU2 routes to DPI_P01…P04. Does not program `SPI_CTL`, SPI DMA, the ROM boot mux, or master timing. |
| `sharc-cces/source/cp100fx_memory_guard.h` | Blocks builds that define `CP100FX_USE_EXTERNAL_SDRAM` without `CP100FX_SDRAM_TIMING_VERIFIED`. Does not configure SDRAM startup or LDF sections. |
| `sharc-cces/tests/test_cp100fx_audio.c` | Host tests for Q1.23 processing and independent volume controls. |
| `sharc-cces/tests/test_cp100fx_protocol.c` | Host tests for startup/runtime packets, independent volume state, and truncated bulk packets. |

## Confirmed STM32 protocol and behavior

The following are confirmed in the STM32 source in `DIME-TILL-DEATH/pangaea_cp100fx` (branch `dev`; use as a read-only reference):

1. The schematic straps `BOOT_CFG[2:0]` to `001`, which selects **SPI Master Boot**. The SHARC is the SPI master and the external boot-stream source is the slave; those roles are compatible. The STM32 response required by the ROM loader has not been confirmed.
2. `SHARC_StartupLoad()` configures STM32 SPI2 as a slave and writes zero dummy words and the entire `.ldr` to its TX FIFO, but does not handle the master's read command/address or show how the master-boot header is returned. `ADSP_CS` is shared. `HW_GpioInit()` configures PA1 as a push-pull output and holds it high. Verify the ROM SSEL route and possible output contention before attempting boot on hardware.
3. After boot, `SHARC_LoadAllData()` holds PA1 low and sends data using ready pacing. For each stored preset it sends `(i,i)`, 4096 primary-IR pairs, 4096 secondary-IR pairs, and 512 module-byte pairs; the stream ends with `(100,100)`. Each IR sample uses two 16-bit SPI words; each module byte is sent as `(0, byte)`. Skipped preset slots have no packets. Ready is required before each two-word pair.
4. `DSP_SendParameter(module, parameter, value)` sends the pair `parameter | (value << 8)`, then `module`, in a separate transaction with CS low. In stereo mode, `DSP_SendPrimaryData()` sends header `(preset,2)`, 4096 IR pairs, and 512 module-byte pairs; `DSP_SendCab2Data()` sends header `(preset,18)` and 4096 IR pairs. With a null cab, `DSP_SendPrimaryData()` sends `0x7fffff00` as the first IR coefficient and zeros for the rest, so `eraseCab1()` does **not** send an all-zero IR. `eraseCab2(nullptr)` does not start a packet.
5. Ready is the falling edge on STM32 PB9, connected to SHARC DAI_P07. The STM32 starts SPI clocks only after that edge. The SHARC receiver must be armed for both 16-bit words before the edge. SPI is full duplex, so the SHARC also shifts data out on MISO; preload safe zero words even though the current STM32 code does not read MISO.
6. `DSP_ADDRESS_MASTER = 19` and `DSP_ADDRESS_MASTER_VOLUME_CONTROL = 21`. The master-volume UI sends `(volume,19)`; the expression setter sends `(adc_bu2,21)`, with values from 0 to 127. When expression persistence is disabled, the STM32 sends `(127,21)`. The scaffold stores the controls separately: module 19 updates master volume, while module 21 updates the expression multiplier; 127 restores unity expression gain without changing master volume. This is a new choice, not a reconstruction of the old SHARC transfer curve.
7. The runtime SPIA SRU routes connect DPI_P02 to MOSI input, MISO output to DPI_P03, DPI_P04 to SCK input, and DPI_P01 to SPI data-select input. Verify the SRU2 and SPIA control settings against the installed CCES/HRM and measure the nets. Runtime routing does not change STM32 GPIO configuration.
8. The schematic connects codec MCLKI to DAI_P08, BICK to DAI_P05, LRCK to DAI_P09, SDTO to DAI_P10, and SDTI to DAI_P20. The AK4621 datasheet specifies BICK as an input and LRCK as an input/output. STM32 I2S3 is configured as a slave and does not provide MCLK; the SHARC/PCG must provide at least MCLK and BICK. Determine and measure the LRCK source, clock frequencies, and slot format on the board.

### Boot: distinguish SPI roles and prevent contention

`BOOT_CFG=001` selects SPI Master Boot: the SHARC generates SCK and the read command, while the STM32 responds as an SPI slave. ADSP-214xx HRM chapter 23 and ADI's explanation of master boot describe a fixed 24-bit read sequence containing `0xC0` in LSB-first order; the ROM then expects the `0xA5` header byte before continuing. Use the HRM's `Master Header Information` and `SPI Boot Packing` sections, together with the loader settings for the installed CCES release, to determine the exact packing and word width. The current `SHARC_StartupLoad()` only writes dummy zeroes and the `.ldr` to the STM32 SPI-slave TX FIFO; it does not handle the MOSI read command/address or show an explicit `0xA5` response. Therefore, `.ldr` boot has not been verified, even though the master/slave roles are compatible.

The STM32 configures boot SPI2 as an 8-bit, LSB-first slave with CPOL high and CPHA on the second edge. The schematic connects PA1/`ADSP_CS` to ADSP DPI_P01, and `HW_GpioInit()` configures PA1 as a push-pull output held high. Check against the HRM, boot straps, and pin mux whether the master-boot ROM uses this net as its SSEL output. If it does, the STM32 must set PA1 to input/high-impedance before boot; runtime SRU routing cannot resolve contention before `main()` runs. Before relying on the `.ldr` files, capture SCK/MOSI/MISO/CS/RESET and verify the first MISO byte/header.

After boot, the roles reverse: STM32 SPI2 is master and SHARC SPIA is slave. Runtime SPI uses 16-bit, MSB-first words in mode 3. Do not select `SPI Slave Boot` or a generic `SPI Flash` loader just because the STM32 acts as a slave during boot.

## Volume model and ABI

`cp100fx_audio.c` maintains two separate 32-bit state values:

- master volume starts at 0 (digital mute);
- expression volume starts at 127 (unity gain);
- the combined coefficient is the rounded value of `master * expression / 127`;
- only modules 19 and 21 are accepted; the low byte of the command word is the parameter, and its high byte must be zero. Other parameter modules are ignored.

This is a deliberate new behavior: expression value 127 does not change or reset master volume. Keep the two states separate; do not merge them into one last-command-wins control. Confirm with the owner of the original SHARC firmware whether multiplying these controls matches the intended user experience.

The ADSP-21489 cc21k toolchain uses word addressing: exact-width `uint8_t`/`uint16_t` types are not supported for target code (ADI explains that the smallest addressable unit is 32 bits). Use 32-bit `int`/`unsigned int` in SHARC sources and mask physical SPI words to `0xffff`; do not rely on STM32 byte-packing casts or pointers. The scaffold has an `INT_MAX`/`UINT_MAX` compile-time guard. Check the compiler manual and the headers from the installed CCES release so all modules use a consistent ABI.

## Windows work sequence

### 1. Toolchain and project

1. Record the Windows and CCES versions, SHARC support-package version, cc21k version, `elfloader` path, silicon revision, and errata. First build a minimal, unmodified ADSP-21489 C application in internal memory.
2. In CCES, select `File > New > CrossCore Project` for `ADSP-21489`. Add the Startup Code, LDF, and Pin Multiplexing add-ins appropriate to the installed release. Add the `.c`/`.h` files from `sharc-cces/source/`; do not add host tests to the firmware project.
3. Check the linker map and startup objects. Keep code, stack, heap, and buffers out of SDRAM. `cp100fx_memory_guard.h` only guards a source macro; it does not change the LDF, which may independently place sections in external memory.
4. Add `cp100fx_app.c` to the build only after implementing every function in `cp100fx_platform.h`. Without the hardware adapter, unresolved symbols are expected. Before creating an `.ldr`, obtain a working JTAG `.dxe` with code and data in internal memory.

### 2. Implement runtime SPI and ready-paced packet handling

1. Use `def21489.h` and the ADSP-214xx HRM to identify `SPI_CTL`, `SPI_FLG`, `SPI_RDBR`/`SPI_TDBR`, and the SPI DMA/interrupt definitions. Compare them with ADI's SPI master-transmit/slave-receive DMA example; obtain the example through the CCES Example Browser or the installed BSP.
2. Configure **runtime** SPIA as a slave: 16-bit words, MSB first, CPOL high, CPHA on the second edge (mode 3), SSEL input, pair reception, and zero-word transmission. Match the control-register fields to STM32 `SHARC_SpiInit(SPI_MASTER)` and verify them with a logic-analyzer capture. Do not confuse the runtime SPI slave with boot mode `BOOT_CFG=001` (SPI Master Boot).
3. Resolve who drives PA1/`ADSP_CS` during boot. `HW_GpioInit()` holds STM32 PA1 high as a push-pull output. If the ROM drives SSEL on this net, do not attempt a hardware boot until the STM32 changes PA1 to input/high-impedance at the required time. Runtime SRU setup alone is not sufficient.
4. Implement `cp100fx_platform_ready_receive_spi_pair()`: preload zero TX words, arm reception for two words before asserting the falling ready edge on P07, and then receive exactly one pair. Handle DMA/overflow cleanup and return explicit timeout/error results; do not block the audio-DMA ISR. After a single-command transaction, wait for the STM32 master to deassert CS.
5. Call `cp100fx_startup_accept_pair()` for every pair through `(100,100)`. The platform driver, not the parser, must assert ready before each header, payload pair, and sentinel. Call the runtime parser for each parameter command and bulk packet. Track expected/received pair counts and errors for comparison with logic-analyzer traces.
6. For stereo bulk packets, the parser expects a header followed by 4608 primary or 4096 secondary pairs. It does not store IR/module data; it only counts and consumes the expected number of received pairs. The platform driver must generate each ready pulse and is not implemented yet. This is required to keep normal STM32 initialization and IR transfers from the UI from stalling before effects are implemented.

### 3. Configure the codec audio path, SPORT, SRU, and DMA

1. Preserve the data routes in `cp100fx_sru_data_routes.c`: codec SDTO → DAI_P10 → SPORT RX; SPORT TX → DAI_P20 → codec SDTI. Verify that the P20 output buffer is enabled and P10 is configured as an input; do not reverse the data-pin directions.
2. ADI's published SPORT/TDM example uses SPORT0 TX and SPORT3 RX with PCG clocks in TDM mode; it does not establish an I2S format or sample rate for CP100FX. Use this pair only as a candidate if the installed CCES headers/HRM confirm compatibility. Record the pin mux, SRU sources/destinations, and SPORT register values.
3. Determine the clocking: the schematic routes MCLK to P08, BICK to P05, and LRCK to P09. For the AK4621, BICK is an input and LRCK is an input/output; STM32 I2S3 is configured as a slave and does not provide MCLK. Do not copy PCLK/PCG dividers from an EZ-KIT or another board. Use the clock straps and CCES startup configuration to determine valid dividers; match codec CKS/DFS settings to MCLK/LRCK/BICK, then measure frequency, polarity/phase, and slot length.
4. Configure SPORT RX/TX for the measured 24-bit I2S stream. The SPORT API sets data width, clocking, frame-sync polarity, and DMA; the scaffold expects signed, right-aligned 24-bit samples. Implement RX unpacking and TX repacking explicitly, then verify sign and left/right channel order with test words. The STM32 writes `0xA265` to the AK4621: if the MCLK ratio is accepted as 256× and MCLK is 24.576 MHz, the conditional result is 96 kHz. Verify the register configuration and clocks on the board before choosing SPORT/PCG dividers.
5. Place RX/TX ping-pong DMA buffers in internal SRAM. Configure ISR/half-transfer/full-transfer handling and prevent reads from the active RX half, overruns, and underruns. Pass each completed block to `cp100fx_audio_dma_callback()` from the ISR. Start muted, then use a quiet test signal/pass-through; measure latency and CPU headroom. Do not send PCM to the output until AK4621 clocks, reset, and soft-mute state are confirmed.
6. STM32 `CODEC_Start()` writes `0xA103`, `0xA381`, and `0xA265`. The hardware guide flags questions about the clock-register update order and SMUTE/unmute behavior. Trace the three-wire CSN/CCLK/CDTI interface and measure SDTO/LRCK. Do not add competing codec-register control from the SHARC without a specific reason.

### 4. SDRAM, linker, loader, and acceptance criteria

1. Initially place all code, data, and buffers in internal SRAM. Inspect the generated LDF/linker map because `cp100fx_memory_guard.h` does not remove external-memory sections.
2. The schematic identifies the SDRAM as MT48LC16M16 (16M × 16), but the complete part suffix/speed grade is unknown. Before initialization, obtain the BOM/device marking and the exact datasheet/speed/temperature grade. Check the ADSP-2148x controller requirements, determine refresh, CAS latency, clock and timings, startup order, and linker ranges. Only then remove the compile-time guard and test the full address/data range over JTAG.
3. The target `.ldr` boot mode is BOOT_CFG=001, SPI Master Boot. Select the Master Boot kernel/header/format for the exact processor and CCES release; do not select SPI Slave Boot merely because the MCU is the slave in this pairing. Capture MOSI command/address, active SSEL, MISO header `0xA5`, initial boot blocks, and reset. Verify the `.ldr` against returned bytes, not its filename. Resolve the possible PA1/reset/GPIO high-impedance contention separately.
4. Do not rely on host tests alone: they validate the algorithms and packet counts, not cc21k. CCES acceptance criteria: the project opens, cc21k compiles every target source, the linker resolves all symbols, the linker map contains no SDRAM sections, and a `.dxe` is produced. Then run the application from internal SRAM over JTAG; verify the SPI Master Boot waveform and run a ready/packet soak test; next test clock/SPORT loopback and audio pass-through, then SDRAM, and only then effects.

## Host-side portable-code tests

The commands below use a POSIX shell and `/tmp` paths. On Windows, run them in Git Bash with a host C compiler installed. These are host tests, not CCES commands or a target-firmware build.

```sh
cc -std=c99 -Wall -Wextra -Werror -pedantic \
  sharc-cces/source/cp100fx_audio.c \
  sharc-cces/tests/test_cp100fx_audio.c \
  -o /tmp/cp100fx-audio-test
/tmp/cp100fx-audio-test

cc -std=c99 -Wall -Wextra -Werror -pedantic \
  sharc-cces/source/cp100fx_audio.c \
  sharc-cces/source/cp100fx_protocol.c \
  sharc-cces/tests/test_cp100fx_protocol.c \
  -o /tmp/cp100fx-protocol-test
/tmp/cp100fx-protocol-test
```

The last host checks run while preparing the scaffold passed both tests; host compilation of the `app`/`protocol` translation units succeeded; and defining `CP100FX_USE_EXTERNAL_SDRAM` triggered the intended `#error`. These checks are **not** a CCES build.

## Primary references

- ADI [ADSP-214xx SHARC Hardware Reference, Rev. 1.1](https://www.analog.com/media/en/dsp-documentation/processor-manuals/adsp-214xx_hwr_rev1.1.pdf?isDownload=true): SPI (chapter 16), SPORT (chapter 10), DAI/SRU pin buffers, PCG, SDRAM/external port (chapter 4), and boot (chapter 23).
- ADI [CCES SHARC compiler manual](https://www.analog.com/media/en/dsp-documentation/software-manuals/cces-SharcCompiler-manual.pdf) and [word-addressed SHARC integer-type support answer](https://ez.analog.com/dsp/sharc-processors/f/q-a/118470/error-using-stdint-h-types).
- ADI [EE-243 Expert DAI](https://www.analog.com/media/en/technical-documentation/application-notes/EE243_rev7.pdf?isDownload=true), [DAI GPIO example](https://ez.analog.com/dsp/sharc-processors/a/documents/DO26061/how-to-configure-dai-pins-as-gpio), [ADSP-21489 SPI DMA example page](https://ez.analog.com/dsp/sharc-processors/a/documents/DO26014/faq-adsp-21489-spi-example-code), [SPORT TDM example page](https://ez.analog.com/dsp/sharc-processors/a/documents/DO26052/adsp-21489-sport-example-for-tdm-mode), and [PCG example page](https://ez.analog.com/dsp/sharc-processors/a/documents/DO26015/faq-adsp-21489-pcg-example-code).
- AKM [AK4621EF datasheet](https://www.akm.com/content/dam/documents/products/audio/audio-codec/ak4621ef/ak4621ef-en-datasheet.pdf).

Use the API headers and examples installed with the selected CCES/BSP release as the final authority for code that must compile.
