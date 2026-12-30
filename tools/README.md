# Host tools

Utilities run on the development computer, never in the SHARC firmware. From the repository root:

- `python3 tools/nam_a2_full_pack.py model.nam -o model.n2p1` — production A2-Full packer.
- `python3 tools/nam_a2_convert.py --help` — N2 v1 converter for reference and test use.
- `python3 tools/prepare_audio.py model.nam` — local baked listening fixture.
- `make -C sharc-cces/tests/nam test-c`, then `python3 tools/prepare_trained.py model.nam` — local comparison fixture.
- `python3 tools/check_memory.py --help` — MAP/symbol layout checks. For normal A2-Full with shared FX arenas use `--fx-pool` to require both regions and validate their boundaries.

Generated fixtures are written to sharc-cces/source/modules/nam/fixtures and ignored by Git. Never publish third-party model weights. On Windows use the installed Python and mingw32-make. See [NAM module](../sharc-cces/source/modules/nam/README.md), [N2P1](../docs/nam/a2-full-n2p1-format.md) and [memory](../docs/nam/production-memory.md).

Regenerate local fixtures or move existing ignored headers from the old pipeline directory into fixtures. Refresh and Clean the CCES project before Build.

- `decode_dsp_bench.py`: decode the unified DSP TestBench flat SDRAM report, export CSV/JSON and compare compatible target baselines. See [DSP TestBench](../docs/dsp-testbench.md).
