"""Compare aligned, identically calibrated NAM renders; no gain normalization."""
import argparse
import json
from pathlib import Path

import numpy as np
from scipy.io import wavfile
from scipy.signal import welch


def load(path):
    rate, x = wavfile.read(path)
    if x.ndim != 1 or rate != 48000:
        raise ValueError(f"{path}: expected mono 48000 Hz WAV")
    if np.issubdtype(x.dtype, np.signedinteger):
        x = x.astype(np.float64) / (1 << (x.dtype.itemsize * 8 - 1))
    elif x.dtype == np.uint8:
        x = (x.astype(np.float64) - 128) / 128
    elif np.issubdtype(x.dtype, np.floating):
        x = x.astype(np.float64)
    else:
        raise ValueError(f"{path}: unsupported PCM type")
    if not np.all(np.isfinite(x)):
        raise ValueError(f"{path}: nonfinite audio")
    return x


def metrics(target, actual):
    if target.shape != actual.shape or target.size < 4096:
        raise ValueError("equal aligned render lengths >= 4096 required")
    energy = np.dot(target, target)
    if energy <= 0:
        raise ValueError("silent target")
    diff = actual - target
    esr = np.dot(diff, diff) / energy
    level = 10 * np.log10(max(np.dot(actual, actual) / energy, 1e-30))
    f, p = welch(target, fs=48000, nperseg=4096)
    _, q = welch(actual, fs=48000, nperseg=4096)
    # Ignore bins more than 60 dB below the target spectral peak.
    mask = (f >= 40) & (f <= 10000) & (p >= p.max() * 1e-6)
    floor = max(p.max() * 1e-10, 1e-30)
    spectral = 10 * np.log10(np.maximum(q[mask], floor) / np.maximum(p[mask], floor))
    return {"esr": float(esr), "level_error_db": float(level),
            "spectral_rmse_db": float(np.sqrt(np.mean(spectral**2))) if spectral.size else None}


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("target", type=Path)
    p.add_argument("candidates", nargs="+", type=Path)
    p.add_argument("--skip", type=int, default=24000, help="discard equal startup samples")
    args = p.parse_args()
    if args.skip < 0:
        p.error("--skip must be nonnegative")
    target = load(args.target)[args.skip:]
    results = [{"file": str(path), **metrics(target, load(path)[args.skip:])}
               for path in args.candidates]
    print(json.dumps(sorted(results, key=lambda x: x["esr"]), indent=2, allow_nan=False))


if __name__ == "__main__":
    main()
