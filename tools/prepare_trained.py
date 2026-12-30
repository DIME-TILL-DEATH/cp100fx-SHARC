#!/usr/bin/env python3
"""Generate a local CCES trained A2-Full fixture from .nam and independent C oracle."""
import argparse
import hashlib
import json
from pathlib import Path
import struct
import subprocess
import sys

TOOLS = Path(__file__).resolve().parent
PROJECT = TOOLS.parent / "sharc-cces"
NAM = PROJECT / "source" / "modules" / "nam"
HERE = PROJECT / "tests" / "nam"
sys.path.insert(0, str(TOOLS))
import nam_a2_convert as convert
import nam_a2_full_pack as pack

N = 7168

def probe(i):
    if i >= N - 512:
        return 0.0
    if i < 512:
        return {0: 0.5, 256: -0.5}.get(i, 0.0)
    x = i + 1
    x ^= (x << 13) & 0xffffffff
    x ^= x >> 17
    x ^= (x << 5) & 0xffffffff
    return ((x & 65535) - 32768) / (131072 if i < 4096 else 32768)

def words(data):
    return [w for w, in struct.iter_unpack("<I", data)]

def array(name, values):
    lines = ["#pragma section(\"nam_test_init\")",
             f"static const unsigned long dm {name}[{len(values)}] = {{"]
    for i in range(0, len(values), 8):
        lines.append("    " + ", ".join(f"0x{v:08x}ul" for v in values[i:i+8]) + ",")
    return "\n".join(lines + ["};"])

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("model", type=Path)
    args = parser.parse_args()
    raw = args.model.read_bytes()
    blob, info = convert.convert_model(json.loads(raw), "full")
    weights = blob[convert.HEADER_SIZE:]
    if info["channels"] != 8 or len(weights) != 12146 * 4:
        parser.error("expected A2-Full")
    image = pack.encode_image(*pack.place(list(struct.unpack("<12146f", weights)), 8, pack.MODEL_BASE))
    packed = words(image)
    if len(packed) != 12639:
        parser.error("unexpected N2P1 size")
    exe = HERE / ("test_profile.exe" if sys.platform == "win32" else "test_profile")
    if not exe.is_file():
        parser.error("run make test-c first")
    input_data = weights + struct.pack(f"<{N}f", *(probe(i) for i in range(N)))
    result = subprocess.run([str(exe), "--reference-words"],
                            input="".join(f"{w:x}\n" for w in words(input_data)),
                            text=True, capture_output=True, check=True)
    ref = [int(s, 16) for s in result.stdout.split()]
    if len(ref) != N or any((w & 0x7f800000) == 0x7f800000 for w in ref):
        parser.error("invalid oracle output")
    target = NAM / "fixtures" / "nam_trained_fixture.h"
    digest = hashlib.sha256(raw).hexdigest()
    header = (f"/* Generated locally; model SHA256 {digest}; N2P1 CRC {packed[6]:08x}. */\n"
              + array("trained_image", packed) + "\n"
              + array("trained_reference", ref) + "\n")
    target.write_text(header, encoding="ascii")
    print(f"Model SHA256 {digest}; Core CRC32 {info['crc32']}; N2P1 CRC32 {packed[6]:08x}")
    print(f"{N} reference samples; {target}")

if __name__ == "__main__":
    main()
