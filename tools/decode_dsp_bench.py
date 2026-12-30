#!/usr/bin/env python3
"""Decode explicit flat DSP Bench v1 word streams; never infer debugger format."""
import argparse
import csv
import json
import struct
from pathlib import Path

HEADER = "magic version status header_words row_words capacity rows_written expected_rows core_hz budget_cycles pmctl mode1 frames sample_rate_rounded empty_ticks failed_rows clock_kind".split()
ROW = "module channels variant state_words flags init_ticks reset_ticks enable_ticks disable_ticks fixture_crc jobs misses".split()
PHASE = "blocks calls changed min_ticks max_ticks max_at sum_low sum_high over_budget setter_max_ticks hash peak_bits clips nonfinite mode1_failures late_pace".split()
PHASES = ["warm", "dense", "silence", "change", "release", "off"]
MODULES = ["", "EQ", "Master EQ", "Chorus", "Flanger", "Phaser", "Tremolo", "Resonance Filter", "Gate", "NAM", "IR"]

def decode(words):
    if len(words) < len(HEADER):
        raise ValueError("short header")
    h = dict(zip(HEADER, words))
    if (h["magic"], h["version"], h["header_words"], h["row_words"]) != (0x44534231, 1, 17, 108):
        raise ValueError("unsupported report layout")
    n = h["rows_written"]
    if n > h["capacity"] or n > h["expected_rows"] or len(words) != 17 + 108*n:
        raise ValueError("report word count mismatch")
    rows = []
    for i in range(n):
        pos = 17 + 108*i
        row = dict(zip(ROW, words[pos:pos+12]))
        if not 1 <= row["module"] < len(MODULES):
            raise ValueError("unknown module ID")
        for j, phase in enumerate(PHASES):
            off = pos + 12 + j*16
            data = dict(zip(PHASE, words[off:off+16]))
            total = data["sum_low"] + (data["sum_high"] << 32)
            data["mean_ticks"] = total/data["blocks"] if data["blocks"] else None
            data["peak"] = struct.unpack("<f", struct.pack("<I", data["peak_bits"]))[0]
            rows.append(dict(row, module_name=MODULES[row["module"]], phase=phase, **data))
    return h, rows

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("dump", type=Path)
    parser.add_argument("--binary-le", action="store_true")
    parser.add_argument("--csv", type=Path)
    args = parser.parse_args()
    if args.binary_le:
        raw = args.dump.read_bytes()
        if len(raw)%4:
            parser.error("binary input must contain whole 32-bit words")
        words = [x[0] for x in struct.iter_unpack("<I", raw)]
    else:
        words = [int(x,16) for x in args.dump.read_text().split()]
    if any(not 0 <= x <= 0xffffffff for x in words):
        parser.error("word outside uint32")
    h, rows = decode(words)
    if args.csv and rows:
        with args.csv.open("w",newline="",encoding="utf-8") as out:
            writer=csv.DictWriter(out,fieldnames=list(rows[0]))
            writer.writeheader()
            writer.writerows(rows)
    print(json.dumps({"header":h,"rows":rows},indent=2))

if __name__ == "__main__":
    main()
