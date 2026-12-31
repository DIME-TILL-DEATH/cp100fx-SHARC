# Prepared measured Hybrid test fixtures

The immutable coefficient headers and their JSON source/hash/preparation metadata are used by host tests and the standalone target benchmark only; the runtime has no built-in IR dependency. Both [original CC0 WAVs](../raw/README.md) are retained for independent reproduction. See [reverb document](../../../../../docs/reverb.md) for analysis, gain cautions, test settings and results.

From `effect-library/tools/spring-listen` on Windows:

```powershell
.\build_windows.bat
.\.venv\Scripts\python.exe verify_ir_banks.py
ctest --test-dir build-win -C Release --output-on-failure
```

From repository root: `make -C effect-library test-spring-ir`. The verifier checks raw/header hashes and all taps against the exporter. Use `test_banks.h` only from test translation units. Do not install uncalibrated fixtures into production.
