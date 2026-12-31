#!/usr/bin/env python3
"""Decode FIRA stopped-audio timing probe, not audio CPU utilization."""
import argparse
import csv
import json
import struct
from pathlib import Path

HEADER = "magic version status header_words row_words rows_written expected_rows budget_cycles clock_kind failed_rows".split()
ROW = "case_id taps0 frames0 taps1 frames1 blocks submit_max_ticks poll_call_max_ticks first_max_ticks elapsed_min_ticks elapsed_max_ticks elapsed_sum_low elapsed_sum_high over_period max_polls mismatches flags max_error_bits".split()

def decode(words):
    if len(words) < 10:
        raise ValueError("short FIRA header")
    h = dict(zip(HEADER, words))
    if (h["magic"], h["version"], h["header_words"], h["row_words"]) != (0x46495231, 1, 10, 18):
        raise ValueError("unsupported FIRA report")
    if h["expected_rows"] != 6 or h["rows_written"] > 6 or len(words) != 10+18*h["rows_written"] or not h["budget_cycles"]:
        raise ValueError("invalid FIRA report length/budget")
    rows = []
    for i in range(h["rows_written"]):
        r = dict(zip(ROW, words[10+18*i:28+18*i]))
        if r["case_id"] != i:
            raise ValueError("unexpected FIRA case ID")
        r["elapsed_mean_ticks"] = (r["elapsed_sum_low"]+(r["elapsed_sum_high"]<<32))/r["blocks"] if r["blocks"] else None
        r["elapsed_mean_period_pct"] = 100*r["elapsed_mean_ticks"]/h["budget_cycles"] if r["elapsed_mean_ticks"] is not None else None
        r["elapsed_max_period_pct"] = 100*r["elapsed_max_ticks"]/h["budget_cycles"]
        r["submit_max_cpu_budget_pct"] = 100*r["submit_max_ticks"]/h["budget_cycles"]
        r["poll_call_max_cpu_budget_pct"] = 100*r["poll_call_max_ticks"]/h["budget_cycles"]
        r["max_error"] = struct.unpack("<f",struct.pack("<I",r["max_error_bits"]))[0]
        rows.append(r)
    return h,rows

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("dump",type=Path)
    p.add_argument("--csv",type=Path)
    p.add_argument("--binary-le",action="store_true")
    args=p.parse_args()
    if args.binary_le:
        raw=args.dump.read_bytes()
        if len(raw)%4:p.error("binary input must contain whole words")
        words=[x[0] for x in struct.iter_unpack("<I",raw)]
    else:
        words=[int(x,16) for x in args.dump.read_text().split()]
    if any(not 0<=x<=0xffffffff for x in words):p.error("word outside uint32")
    h,rows=decode(words)
    if args.csv and rows:
        with args.csv.open("w",newline="",encoding="utf-8") as out:
            w=csv.DictWriter(out,fieldnames=list(rows[0]));w.writeheader();w.writerows(rows)
    print(json.dumps({"header":h,"rows":rows},indent=2))
if __name__=="__main__":
    main()
