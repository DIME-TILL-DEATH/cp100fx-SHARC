"""Prevent accidental recursive compilation of local project-root folders."""
from pathlib import Path
import xml.etree.ElementTree as ET
root = Path(__file__).resolve().parents[1]
project = ET.parse(root / "sharc-cces" / ".cproject").getroot()
configs = project.findall(".//cconfiguration")
assert len(configs) == 4
for cfg in configs:
    entries = cfg.findall(".//sourceEntries/entry")
    assert sorted(e.get("name") for e in entries) == ["source", "system"], cfg.get("id")
    source = next(e for e in entries if e.get("name") == "source")
    assert {"modules/nam/reference", "modules/preamp", "modules/power_amp"} <= set(source.get("excluding", "").split("|"))
    excluded=set(source.get("excluding","").split("|"))
    if cfg.get("id").endswith(".1830000001"):
        assert "modules/spatial" not in excluded
        assert "modules/common/eq_cascade.asm" in excluded
        assert not any(e.get("value") == "CP100FX_EQ_ASM_PROBE=1" for e in cfg.findall(".//listOptionValue"))
        assert all(any(e.get("value") == flag for e in cfg.findall(".//listOptionValue")) for flag in ("CP100FX_DSP_BENCH_EQ=0","CP100FX_MOD_SHARED_PROBE=1","CP100FX_TREMOLO_CONTROL_PROBE=1"))
        assert {"modules/spring","modules/spatial/fx_reverb_classic.c","modules/spatial/fx_reverb_legacy_spring.c","modules/spatial/fx_reverb_nonlinear.c","modules/spatial/fx_reverb_spatial.c","modules/spatial/kernels/reverb_classic.c","modules/spatial/kernels/reverb_common.c","modules/spatial/kernels/reverb_legacy_spring.c","modules/spatial/kernels/reverb_network.c","modules/spatial/kernels/reverb_nonlinear.c","modules/spatial/kernels/reverb_spatial.c"} <= excluded
        assert not {"modules/spatial/fx_delay.c", "modules/spatial/fx_delay_xfade.c", "modules/spatial/kernels/legacy_delay.c"} & excluded
        assert any(e.get("value") == "CP100FX_DSP_BENCH_REVERB=0" for e in cfg.findall(".//listOptionValue"))
        assert any(e.get("value") == "CP100FX_TREMOLO_FAST_SAW=1" for e in cfg.findall(".//listOptionValue"))
        assert any(e.get("value") == "CP100FX_TREMOLO_SINE_PROBE=1" for e in cfg.findall(".//listOptionValue"))
        assert any(e.get("value") == "CP100FX_CHORUS_TRIPLE_PROBE=1" for e in cfg.findall(".//listOptionValue"))
    else:
        assert {"modules/spatial","modules/spring","modules/common/eq_cascade.asm"} <= excluded
        assert not any(e.get("value") in {"CP100FX_TREMOLO_FAST_SAW=1","CP100FX_TREMOLO_SINE_PROBE=1","CP100FX_CHORUS_TRIPLE_PROBE=1","CP100FX_EQ_ASM_PROBE=1","CP100FX_DSP_BENCH_EQ=0","CP100FX_MOD_SHARED_PROBE=1","CP100FX_TREMOLO_CONTROL_PROBE=1"} for e in cfg.findall(".//listOptionValue"))
print("CCES source roots: source/system only in all four configurations")
