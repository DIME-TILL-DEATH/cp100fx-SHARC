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
MODULES = ["", "EQ", "Master EQ", "Chorus", "Flanger", "Phaser", "Tremolo", "Resonance Filter", "Gate", "NAM", "IR", "Compressor", "Early Reflections", "Delay", "Reverb Classic", "Reverb Spatial", "Reverb Nonlinear", "Legacy Spring", "Spring Parametric", "Spring Hybrid CPU FIR"]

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
            data["mean_budget_pct"] = 100.0 * data["mean_ticks"] / h["budget_cycles"] if data["mean_ticks"] is not None and h["budget_cycles"] else None
            data["max_budget_pct"] = 100.0 * data["max_ticks"] / h["budget_cycles"] if h["budget_cycles"] else None
            data["peak"] = struct.unpack("<f", struct.pack("<I", data["peak_bits"]))[0]
            rows.append(dict(row, module_name=MODULES[row["module"]], phase=phase, **data))
    return h, rows

def compare(baseline, current, common_cases=False):
    """Match complete runs only; return per-case/phase deltas, no invented tolerance."""
    bh, ch = baseline["header"], current["header"]
    for h in (bh, ch):
        if h["rows_written"] != h["expected_rows"] or (not common_cases and (h["status"] != 2 or h["failed_rows"])) or h["status"] not in (2,3):
            raise ValueError("comparison requires two complete, unflagged reports")
    for field in ("version", "clock_kind", "core_hz", "budget_cycles", "pmctl",
                  "mode1", "frames", "sample_rate_rounded") + (() if common_cases else ("expected_rows",)):
        if bh[field] != ch[field]:
            raise ValueError(f"incompatible baseline: {field}")
    if ch["clock_kind"] != 1:
        raise ValueError("fake-clock host reports are not target benchmarks")

    def index(rows):
        result = {}
        for r in rows:
            key = (r["module"], r["channels"], r["variant"], r["phase"])
            if key in result:
                raise ValueError(f"duplicate case/phase: {key}")
            if not common_cases and (r["flags"] or not r["blocks"] or r["mean_ticks"] is None):
                raise ValueError(f"incomplete or flagged case/phase: {key}")
            result[key] = r
        return result

    b, c = index(baseline["rows"]), index(current["rows"])
    if len(b) != bh["expected_rows"] * len(PHASES) or len(c) != ch["expected_rows"] * len(PHASES) or (not common_cases and b.keys() != c.keys()):
        raise ValueError("case/phase set mismatch")
    keys = b.keys() & c.keys()
    if not keys:
        raise ValueError("no shared cases")
    delta = []
    for key, row in c.items():
        if key not in keys:
            continue
        prev = b[key]
        if any(r["flags"] or not r["blocks"] or r["mean_ticks"] is None for r in (prev,row)):
            raise ValueError(f"incomplete or flagged shared case: {key}")
        for field in ("blocks", "fixture_crc"):
            if prev[field] != row[field]:
                raise ValueError(f"incompatible case {key}: {field}")
        item = {field: row[field] for field in
                ("module", "module_name", "channels", "variant", "phase")}
        item.update(
            baseline_max_ticks=prev["max_ticks"],
            current_max_ticks=row["max_ticks"],
            max_delta_ticks=row["max_ticks"] - prev["max_ticks"],
            max_delta_pct=(100.0 * (row["max_ticks"] / prev["max_ticks"] - 1.0)
                           if prev["max_ticks"] else None),
            baseline_mean_ticks=prev["mean_ticks"],
            current_mean_ticks=row["mean_ticks"],
            mean_delta_ticks=row["mean_ticks"] - prev["mean_ticks"],
            state_delta_words=row["state_words"] - prev["state_words"],
            setter_max_delta_ticks=row["setter_max_ticks"] - prev["setter_max_ticks"],
            hash_changed=row["hash"] != prev["hash"],
            calls_changed=row["calls"] != prev["calls"],
            changed_blocks_delta=row["changed"] - prev["changed"],
            clips_delta=row["clips"] - prev["clips"],
            current_max_budget_pct=100.0 * row["max_ticks"] / ch["budget_cycles"],
            current_mean_budget_pct=100.0 * row["mean_ticks"] / ch["budget_cycles"],
        )
        delta.append(item)
    return delta

def chorus_probe_pairs(report):
    """Same-run triple-voice candidate variants 6/7 and 8/9 vs reference 2/3.
    Keep partial/flagged reports inspectable; do not imply acceptance."""
    rows = report["rows"]
    ref = {(r["channels"], r["variant"], r["phase"]): r for r in rows
           if r["module"] == 3 and r["variant"] in (2, 3)}
    pairs = []
    for candidate in rows:
        if candidate["module"] != 3 or candidate["variant"] not in (6, 7, 8, 9):
            continue
        key = (candidate["channels"], candidate["variant"]-(6 if candidate["variant"]>=8 else 4), candidate["phase"])
        baseline = ref.get(key)
        comparable = baseline is not None and not any(
            r["flags"] or not r["blocks"] or r["mean_ticks"] is None
            for r in (baseline, candidate))
        if comparable:
            comparable = all(baseline[k] == candidate[k] for k in ("blocks", "fixture_crc"))
        pair = dict(channels=key[0], reference_variant=key[1],
                    candidate_variant=candidate["variant"], phase=key[2],
                    comparable=comparable)
        if comparable:
            for field in ("mean_ticks", "max_ticks", "mean_budget_pct", "max_budget_pct"):
                pair["reference_"+field] = baseline[field]
                pair["candidate_"+field] = candidate[field]
            pair.update(hash_equal=baseline["hash"] == candidate["hash"],
                        peak_equal=baseline["peak_bits"] == candidate["peak_bits"],
                        calls_equal=baseline["calls"] == candidate["calls"],
                        changed_equal=baseline["changed"] == candidate["changed"],
                        clips_equal=baseline["clips"] == candidate["clips"])
        pairs.append(pair)
    return pairs

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("dump", type=Path)
    parser.add_argument("--binary-le", action="store_true")
    parser.add_argument("--csv", type=Path)
    parser.add_argument("--baseline", type=Path, help="decoded JSON of a complete target baseline")
    parser.add_argument("--common-cases", action="store_true", help="compare only matching unflagged cases after benchmark expansion")
    parser.add_argument("--delta-csv", type=Path, help="write baseline comparison CSV")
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
    report = {"header": h, "rows": rows}
    probes = chorus_probe_pairs(report)
    if probes:
        report["chorus_probe_pairs"] = probes
    if args.delta_csv and not args.baseline:
        parser.error("--delta-csv requires --baseline")
    if args.baseline:
        try:
            delta = compare(json.loads(args.baseline.read_text()), report, args.common_cases)
        except (ValueError, KeyError) as exc:
            parser.error(str(exc))
        report["comparison"] = delta
        report["comparison_summary"] = {
            "common_cases_only": args.common_cases,
            "compared_phases": len(delta),
            "phase_max_regressions": sum(r["max_delta_ticks"] > 0 for r in delta),
            "phase_max_improvements": sum(r["max_delta_ticks"] < 0 for r in delta),
            "phase_hash_changes": sum(r["hash_changed"] for r in delta),
        }
        if args.delta_csv and delta:
            with args.delta_csv.open("w", newline="", encoding="utf-8") as out:
                writer = csv.DictWriter(out, fieldnames=list(delta[0]))
                writer.writeheader()
                writer.writerows(delta)
    print(json.dumps(report,indent=2))

if __name__ == "__main__":
    main()
