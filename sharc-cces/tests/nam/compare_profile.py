#!/usr/bin/env python3
"""Compare packed float32 schedules on a local .nam model. Needs NumPy and make test-c."""
import argparse
import json
from pathlib import Path
import struct
import subprocess
import sys

import numpy as np

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parents[1] / "source" / "nam" / "tools"))
import nam_a2_convert as convert  # noqa: E402
import nam_a2_full_pack as pack  # noqa: E402


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("model", type=Path)
    args = parser.parse_args()
    blob, info = convert.convert_model(json.loads(args.model.read_text(encoding="utf-8")), "full")
    if info["channels"] != 8:
        parser.error("expected A2-Full")
    weights = blob[convert.HEADER_SIZE:]
    image = pack.encode_image(*pack.place(list(struct.unpack("<12146f", weights)), 8, pack.MODEL_BASE))
    exe = HERE / ("test_profile.exe" if sys.platform == "win32" else "test_profile")
    if not exe.is_file():
        parser.error("run make test-c in sharc-cces/tests/nam first")
    print("Core float32 CRC32", info["crc32"], flush=True)
    t = np.arange(12000) / 48000
    impulses = np.zeros(12000)
    impulses[::3000] = [0.5, -0.5, 0.05, -0.05]
    sweep = 0.25 * np.sin(2 * np.pi * (50*t + 0.5 * (12000-50) / 0.25 * t*t))
    noise = np.random.default_rng(21489).uniform(-0.25, 0.25, 12000)
    probes = np.concatenate((impulses, sweep, noise, np.zeros(12000)))
    stress = np.random.default_rng(144).uniform(-1, 1, 48000)
    for name, signal in [("impulses/sweep/noise/silence", probes), ("full-range noise", stress)]:
        print(name, flush=True)
        data = weights + image + signal.astype("<f4").tobytes()
        words = "".join(f"{word:x}\n" for word, in struct.iter_unpack("<I", data))
        subprocess.run([str(exe), "--compare"], input=words, text=True, check=True)


if __name__ == "__main__":
    main()
