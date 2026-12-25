#!/usr/bin/env python3
"""Static comparison for the CP100FX A2-Full NW sample loops (not a simulator).

See ADI SHARC Programming Reference Rev 2.4, §§4-80..87 and 4-119.
Model the dynamic n+3 fetch on a PM data access, including loop exits, with
16 two-way LRU sets. Approximate short-loop startup separately. No DMA,
ABI, branch refill, DAG stalls, speculative fetches or linker changes.
"""
from pathlib import Path
import re
import sys

NAM = Path(__file__).resolve().parents[2] / "source" / "nam"
sys.path.insert(0, str(NAM / "tools"))
from nam_a2_full_pack import KERNEL  # noqa: E402


def sample_trace(source, folded=False):
    """Expand one sample of the two known schedules. Each NW word is one PC."""
    code, labels = [], {}
    for statement in re.sub(r"//[^\n]*", "", source).split(";"):
        if ":" in statement:
            label, statement = statement.split(":")
            labels[label.strip()] = len(code)
        if statement.strip():
            code.append(statement.strip())
    start = next(i for i, op in enumerate(code) if op.startswith("LCNTR = R0, DO ")) + 1
    end = labels[code[start - 1].split()[4]] + 1
    counts = {"R1": 23, "R11": 4, "M5": 8, "R10": 64}
    trace = []
    stalls = 0

    def execute(pc, stop, layer):
        nonlocal stalls
        while pc < stop:
            op = code[pc]
            trace.append(pc)
            pc += 1
            if op.startswith("LCNTR"):
                register, label = re.fullmatch(r"LCNTR = (\w+), DO (\w+) UNTIL LCE", op).groups()
                n = int(register) if register.isdigit() else counts.get(register)
                if register == "R13":
                    n = 6 if folded and layer == 0 else 8 * KERNEL[layer]
                last = labels[label] + 1
                stalls += int(last - pc in (1, 2, 4))
                for j in range(n):
                    current = {"layer": j, "fast_layer": j + 1}.get(label, layer)
                    execute(pc, last, current)
                pc = last
            elif op == "IF NE JUMP fast_scalar":
                if folded:
                    pc = labels["fast_scalar"]
            elif op == "JUMP fast_ready":
                pc = labels["fast_ready"]
            elif "JUMP" in op or "CALL" in op:
                raise ValueError(op)

    execute(start, end, 0)
    return code, trace, stalls


def estimate(source, folded=False):
    code, trace, stalls = sample_trace(source, folded)
    cache = [[] for _ in range(16)]
    targets = [trace[(pos + 3) % len(trace)] for pos, pc in enumerate(trace) if "PM(" in code[pc]]
    for _ in range(2):  # report a warm pass
        misses = 0
        for address in targets:
            ways = cache[address % 16]
            if address in ways:
                ways.remove(address)
            else:
                misses += 1
                if len(ways) == 2:
                    ways.pop(0)
            ways.append(address)
    return len(trace), stalls, misses


def schedules():
    pipeline = NAM / "pipeline"
    base = (pipeline / "nam_process.inc").read_text()
    fast = (pipeline / "nam_fast.inc").read_text()
    # Model the measured comparative profile, not the folded-only build.
    fast = re.sub(r"(?ms)^#if CP100FX_NAM_PROFILE\n(.*?)^#else\n.*?^#endif\n", r"\1", fast)
    return {"baseline": estimate(base), "scheduled": estimate(fast), "folded": estimate(fast, True)}


if __name__ == "__main__":
    print("path           NW ops  short stalls  PM misses  subtotal")
    for name, cost in schedules().items():
        print(f"{name:12} {cost[0]:8} {cost[1]:13} {cost[2]:10} {sum(cost):9}")
