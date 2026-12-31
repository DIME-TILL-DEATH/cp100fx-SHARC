#!/usr/bin/env python3
"""Decode stopped-audio biquad core comparison (not full EQ timing)."""
import argparse
import json
import struct
from pathlib import Path

def decode(words):
    if len(words) < 10 or words[:2] != [0x42495131, 1]:
        raise ValueError("not a BIQ1 report")
    magic, version, status, header, row, count, frames, sections, blocks, budget = words[:10]
    if (header, row, frames, sections, blocks) != (10, 8, 32, 3, 128) or not budget or count > 6 or len(words) != header+row*count:
        raise ValueError("invalid BIQ1 geometry")
    rows = []
    for i in range(count):
        method, channels, mn, mx, low, high, err, flags = words[header+i*row:header+(i+1)*row]
        if method > 2 or channels not in (1, 2):
            raise ValueError("invalid method/channels")
        # A MODE1 failure aborts the row early: its denominator is unknown.
        mean = ((high << 32)+low)/blocks if not flags & 2 else None
        rows.append(dict(method=["C", "ADI biquad vector", "ASM"][method],
                         channels=channels, min_cycles=mn, mean_cycles=mean, max_cycles=mx,
                         mean_dsp_pct=None if mean is None else 100*mean/budget,
                         peak_dsp_pct=100*mx/budget,
                         mean_cycles_per_channel_section_sample=None if mean is None else mean/(frames*sections*channels),
                         max_abs_error=struct.unpack("<f",struct.pack("<I",err))[0],
                         flags=flags))
    return dict(status=status, rows_written=count, frames=frames, sections=sections,
                blocks=blocks, budget_cycles=budget, rows=rows)

if __name__ == "__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("dump", type=Path)
    args=p.parse_args()
    print(json.dumps(decode([int(x,16) for x in args.dump.read_text().split()]), indent=2))
