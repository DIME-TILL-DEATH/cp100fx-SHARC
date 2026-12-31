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
        assert not {"modules/spatial","modules/spring"} & excluded
    else:
        assert {"modules/spatial","modules/spring"} <= excluded
print("CCES source roots: source/system only in all four configurations")
