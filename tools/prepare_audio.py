#!/usr/bin/env python3
"""Generate local baked A2-Full N2P1 listening fixture from NAMs.zip or .nam."""
import argparse
import hashlib
import json
from pathlib import Path
import struct
import sys
import zipfile

TOOLS = Path(__file__).resolve().parent
NAM = TOOLS.parent / "sharc-cces" / "source" / "modules" / "nam"
sys.path.insert(0, str(TOOLS))
from nam_a2_convert import convert_model, HEADER_SIZE
from nam_a2_full_pack import place, encode_image, MODEL_BASE

DEFAULT_MEMBER = "NAMs/Full Rig Peavey 5150 No boost Mesa OS SM57 - jp_is_out_of_tune.nam"
OUTPUT = NAM / "fixtures" / "nam_audio_fixture.h"

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("--member", default=DEFAULT_MEMBER)
    args = parser.parse_args()
    if args.source.suffix.lower() == ".zip":
        with zipfile.ZipFile(args.source) as archive:
            raw = archive.read(args.member)
        name = args.member
    else:
        raw = args.source.read_bytes()
        name = args.source.name
    blob, info = convert_model(json.loads(raw), "full")
    assert info["channels"] == 8 and info["weight_count"] == 12146
    weights = list(struct.unpack("<12146f", blob[HEADER_SIZE:]))
    image = encode_image(*place(weights, 8, MODEL_BASE), MODEL_BASE)
    words = struct.unpack("<12639I", image)
    sha = hashlib.sha256(raw).hexdigest()
    crc = words[6]
    with OUTPUT.open("w", encoding="utf-8", newline="\n") as out:
        safe_name = name.replace("*/", "* /").replace("\n", " ")
        out.write(f"/* Local listening fixture: {safe_name}\n"
                  f" * SHA256 {sha}; Core CRC32 {info['crc32']}; N2P1 CRC32 {crc:08X}. */\n")
        out.write("#ifndef NAM_AUDIO_FIXTURE_H\n#define NAM_AUDIO_FIXTURE_H\n")
        out.write(f"#define NAM_AUDIO_FIXTURE_CRC 0x{crc:08x}ul\n")
        out.write('#pragma section("nam_test_init")\n')
        out.write("static const unsigned long dm nam_audio_image[12639] = {\n")
        for i in range(0, len(words), 8):
            out.write("    " + ", ".join(f"0x{x:08x}ul" for x in words[i:i+8]) + ",\n")
        out.write("};\n#endif\n")
    print(f"{name}\nSHA256 {sha}\nCore CRC32 {info['crc32']}\nN2P1 CRC32 {crc:08X}\n{OUTPUT}")

if __name__ == "__main__":
    main()
