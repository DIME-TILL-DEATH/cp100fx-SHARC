#!/usr/bin/env python3
"""Check CCES elfsyms addresses against the CP100FX word-addressed layout; accepts MAP XML or DXE via elfsyms."""
import argparse
import re
import subprocess
import xml.etree.ElementTree as ET


def check(values, external, require_fx_pool=False):
    def within(name, first, last):
        value = values.get(name)
        if value is None:
            raise ValueError(f"{name} missing from symbol table")
        if not first <= value <= last:
            raise ValueError(f"{name} = {value:#x}, expected {first:#x}..{last:#x}")
        return value

    fixed = {
        "_NAM_IN": 0xC0000, "_NAM_OUT": 0xC0001, "_NAM_N": 0xC0002,
        "nam_model_reservation": 0xC0100, "nam_model_reservation_length": 696,
        "nam_pool1_reservation": 0xB2000, "nam_pool1_reservation_length": 32768,
        "nam_pool3_reservation": 0xE0000, "nam_pool3_reservation_length": 32768,
        "nam_abi_start": 0xC03B8, "cp_dma_start": 0xC0400,
    }
    for name, value in fixed.items():
        within(name, value, value)
    within("nam_scratch_limit", 0xC0000 + 198, 0xC0100)
    within("nam_abi_limit", 0xC03B8 + 51, 0xC03F8)
    # SPORT RX/TX, TCBs, and four callback vectors. SPI can be dead-stripped.
    within("cp_dma_limit", 0xC0400 + 400, 0xC0600)
    for symbol in ("_nam_process", "_nam_reset", "_nam_process_c", "_nam_reset_c"):
        within(symbol, 0x8C200, 0x8C7FF)
    for symbol in ("_nam_pipeline_load", "_nam_pipeline_staging"):
        addr = within(symbol, 0x8C0A8, 0x13BFFF)
        if not (addr <= 0x8C0FF or 0x8C800 <= addr <= 0x93FFF or addr >= 0x125800):
            raise ValueError(f"{symbol} outside application code: {addr:#x}")
    if external:
        within("_nam_workspace", 0x200000, 0x200000)
    else:
        within("_nam_workspace", 0xC0600, 0xC8000 - 12789)
    lengths = {}
    for item, base in (("stack", 0xBA000), ("heap", 0xBC000)):
        start = within(f"ldf_{item}_space", base, base + 8192 - 2048)
        end = within(f"ldf_{item}_end", start + 2046, base + 8190)
        within(f"ldf_{item}_length", end - start, end - start)
        lengths[item] = end - start
    # Linker boundaries may include one padding word before the aligned
    # input array. Do not treat the unused CRT heap as an FX arena.
    for region, base, limit, words in (("primary", 0xBC000, 0xBE000, 5632),
                                        ("secondary", 0xC0600, 0xC8000, 3072)):
        start = values.get(f"cp_fx_{region}_start")
        end = values.get(f"cp_fx_{region}_limit")
        if start is None or end is None or start == end:
            if require_fx_pool:
                raise ValueError(f"FX {region} arena missing/empty")
            continue
        if not (base <= start < end <= limit and words <= end-start <= words+1):
            raise ValueError(f"invalid FX {region} placement {start:#x}..{end:#x}")
        if region == "primary":
            heap_start, heap_end = values["ldf_heap_space"], values["ldf_heap_end"] + 2
            if start < heap_end and heap_start < end:
                raise ValueError("FX primary overlaps CRT heap")
        lengths[f"fx_{region}"] = words
    return lengths


def map_values(root):
    """Read MAP symbols and validate actual input intervals in each bank."""
    values = {s.attrib["name"]: int(s.attrib["address"], 16)
              for s in root.iter("SYMBOL")}
    for memory in root.iter("MEMORY"):
        first = int(memory.attrib["start_address"], 16)
        limit = int(memory.attrib["end_address"], 16) + 1
        ranges = []
        if memory.attrib["name"] == "mem_sdram_free":
            if first != 0x203200 or limit != 0xA00000:
                raise ValueError("invalid SDRAM runtime pool bounds")
            if int(memory.attrib["words_used"], 16):
                raise ValueError("static allocation in SDRAM runtime pool")
        for section in memory.findall("./OUTPUT_SECTIONS/OUTPUT_SECTION"):
            for item in section.findall("./INPUT_SECTIONS/INPUT_SECTION"):
                size = int(item.attrib["size"], 16)
                start = int(item.attrib["start_address"], 16)
                if size:
                    if memory.attrib["name"] == "mem_sdram_free":
                        raise ValueError("input section in SDRAM runtime pool")
                    if not first <= start < start + size <= limit:
                        raise ValueError("input section outside " + memory.attrib["name"])
                    ranges.append((start, start + size))
        ranges.sort()
        if any(a[1] > b[0] for a, b in zip(ranges, ranges[1:])):
            raise ValueError("overlapping inputs in " + memory.attrib["name"])
    return values


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("dxe", help="CCES .dxe or .map.xml")
    parser.add_argument("--external", action="store_true")
    parser.add_argument("--fx-pool", action="store_true", help="require both normal-runtime FX arenas")
    parser.add_argument("--elfsyms", default="elfsyms")
    args = parser.parse_args()
    if args.dxe.lower().endswith(".xml"):
        try:
            root = ET.parse(args.dxe).getroot()
            values = map_values(root)
        except (ET.ParseError, OSError, ValueError, KeyError) as exc:
            parser.error(str(exc))
        for memory in root.iter("MEMORY"):
            print(memory.attrib["name"], "used/free words",
                  int(memory.attrib["words_used"], 16),
                  int(memory.attrib["words_unused"], 16))
    else:
        output = subprocess.check_output([args.elfsyms, args.dxe], text=True)
        values = {key: int(value, 16) for key, value in re.findall(
            r"(?m)^\s*(\w+)\s*=\s*(0[xX][0-9a-fA-F]+)", output)}
    try:
        lengths = check(values, args.external, args.fx_pool)
    except ValueError as exc:
        parser.error(str(exc))
    print("Linker lengths in words", lengths)
    print("CP100FX symbol placement OK. DM word addresses:")
    for symbol in ("nam_pool1_reservation", "ldf_stack_space", "ldf_heap_space",
                   "_NAM_IN", "nam_model_reservation", "nam_abi_start",
                   "cp_dma_start", "nam_pool3_reservation", "_nam_workspace"):
        print(f"  {symbol:24} 0x{values[symbol]:08X}")


if __name__ == "__main__":
    main()
