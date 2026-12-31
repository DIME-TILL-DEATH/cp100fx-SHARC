"""Verify the checked-in measured fixtures against the original WAVs.
Run in the existing Listening Lab Python environment. No file modifications.
"""
import hashlib
import json
from pathlib import Path
import re
import numpy as np
from spring_listen import prepare_ir

IR = Path(__file__).resolve().parents[2] / "experiments" / "spring" / "ir"


def verify(name):
    meta = json.loads((IR / "prepared" / (name + ".json")).read_text(encoding="utf-8"))
    raw = IR / "raw" / meta["raw_name"]
    header = IR / "prepared" / (name + ".h")
    assert hashlib.sha256(raw.read_bytes()).hexdigest() == meta["raw_sha256"], raw
    # Git stores canonical LF; Windows checkout may have CRLF.
    data = header.read_bytes().replace(b"\r\n", b"\n")
    assert hashlib.sha256(data).hexdigest() == meta["header_sha256"], header
    text = data.decode("ascii")
    body = re.search(r"\b" + name + r"_ir\[\d+\]\s*=\s*\{(.*?)\};", text, re.S)
    assert body, header
    coeff = np.array([float(v[:-1]) for v in re.findall(
        r"[-+]?\d+\.\d+e[-+]\d+f", body[1], re.I)], dtype=np.float32)
    assert coeff.size == meta["taps"] and np.isfinite(coeff).all()
    _, expected = prepare_ir(raw, meta["taps"], meta["trim_ms"], meta["fade_ms"], meta["gain_db"])
    diff = coeff.astype(np.float64) - expected
    max_abs = np.max(np.abs(diff))
    rel_rms = np.linalg.norm(diff) / np.linalg.norm(expected.astype(np.float64))
    # Independent implementations of the same Kaiser resampling may differ
    # in summation/rounding; do not require a byte-identical regenerated header.
    assert max_abs <= 2e-6 and rel_rms <= 1e-6, (name, max_abs, rel_rms)
    print(f"{name}: {coeff.size} taps, raw/header SHA256 OK, max_abs={max_abs:.8g}, relative_rms={rel_rms:.8g} PASS")


if __name__ == "__main__":
    for profile in ("fisher_k10", "roland_re301"):
        verify(profile)
