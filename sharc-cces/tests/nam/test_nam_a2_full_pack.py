#!/usr/bin/env python3
"""Host invariants for the HX-style A2-Full ring and memory layout."""

import pathlib
import re
import struct
import subprocess
import sys
import unittest
import xml.etree.ElementTree as ET
import zlib

PROJECT = pathlib.Path(__file__).resolve().parents[2]
TOOLS = PROJECT.parent / "tools"
sys.path.insert(0, str(TOOLS))
import check_memory  # noqa: E402
import nam_a2_full_pack as packer  # noqa: E402


def synthetic_weights():
    return [((i % 251) - 125) * 0.00031 for i in range(12146)]


class FullPipelinePackTests(unittest.TestCase):
    def test_ring_geometry_and_dilated_history(self):
        for taps, dilation in ((6, 1), (6, 239), (15, 1), (15, 13)):
            length, step = packer.ring_places(taps, dilation)
            self.assertEqual(length, (taps - 1) * dilation + 1)
            self.assertEqual(step, (taps - 1) * (dilation - 1) + 1)
            ring = [None] * length
            write = 0
            for frame in range(length * 2 + 17):
                ring[write] = frame
                first = (write + step) % length
                actual = [ring[(first + tap) % length] for tap in range(taps)]
                expected = [
                    frame - (taps - 1 - tap) * dilation
                    if frame - (taps - 1 - tap) * dilation >= 0 else None
                    for tap in range(taps)
                ]
                self.assertEqual(actual, expected, (taps, dilation, frame))
                write = (write + step) % length

    def test_pair_packing_order_and_padding(self):
        weights = synthetic_weights()
        (blocks, pres), head, head_bias, scale = packer._layers(weights, 8, True)
        self.assertEqual(len(blocks), 23)
        self.assertEqual(len(pres), 23)
        self.assertEqual(len(head), 128)
        self.assertIsInstance(head_bias, float)
        self.assertIsInstance(scale, float)

        # Core layout [output][input][tap] -> HX [pair][tap][input][PE pair].
        source_conv = 8
        self.assertEqual(blocks[0][0], weights[source_conv])
        self.assertEqual(blocks[0][1], weights[source_conv + 48])
        self.assertEqual(blocks[0][2], weights[source_conv + 6])
        self.assertEqual(blocks[0][3], weights[source_conv + 54])
        self.assertEqual(pres[0][0], weights[400])  # mixin channel 0
        self.assertEqual(pres[0][1], weights[401])  # mixin channel 1
        self.assertEqual(pres[0][2], weights[392])  # bias channel 0
        self.assertEqual(pres[0][3], weights[393])  # bias channel 1

    def test_adsp21489_placement_is_disjoint_and_bank_aware(self):
        segments, rings = packer.place(synthetic_weights(), 8, packer.MODEL_BASE)
        self.assertEqual(len(segments), 25)
        self.assertEqual(len(rings), 25)
        self.assertEqual(segments[-1][1][-2:], [0.0, 0.0])

        ranges = []
        for address, words in segments:
            self.assertEqual(address & 1, 0)
            ranges.append((address, address + len(words), "segment"))
        for address, count in rings:
            self.assertEqual(address & 1, 0)
            self.assertEqual(count & 1, 0)
            ranges.append((address, address + count, "ring"))
        ranges.sort()
        for left, right in zip(ranges, ranges[1:]):
            self.assertLessEqual(left[1], right[0], (left, right))

        layer_words = sum(
            packer.ring_places(k, d)[0] * 8
            for k, d in zip(packer.KERNEL, packer.DILATION)
        )
        self.assertEqual(layer_words, 50832)
        self.assertEqual(sum(count for _, count in rings), 50832 + 128 + 8)

        for layer, ((ring_base, _), (weight_base, _)) in enumerate(
            zip(rings[1:-1], segments[2:])
        ):
            ring_pool = 0 if packer.BLOCK3[0] <= ring_base < packer.BLOCK3[1] else 1
            weight_pool = 0 if packer.BLOCK3[0] <= weight_base < packer.BLOCK3[1] else 1
            self.assertNotEqual(ring_pool, weight_pool, layer)

    def test_nam_source_layout(self):
        module = PROJECT / "source" / "modules" / "nam"
        self.assertTrue((module / "nam.c").is_file())
        self.assertTrue((module / "nam_update.c").is_file())
        self.assertTrue((module / "fixtures" / "README.md").is_file())
        self.assertTrue((PROJECT.parent / "effect-library" / "Makefile").is_file())
        self.assertFalse((PROJECT / "effect-library" / "Makefile").exists())
        for stem in ("nam_a2_ref", "nam_a2_blob", "nam_a2_scalar"):
            for ext in (".c", ".h"):
                self.assertTrue((module / "reference" / (stem + ext)).is_file())
        self.assertFalse(any((PROJECT / "source" / "nam").rglob("*.c")))
        self.assertFalse(any((PROJECT / "source").rglob("nam_a2_*.py")))
        for script in ("nam_a2_convert.py", "nam_a2_full_pack.py",
                       "prepare_audio.py", "prepare_trained.py", "check_memory.py"):
            self.assertTrue((TOOLS / script).is_file())

    def test_pipeline_in_cces_builds(self):
        root = ET.parse(PROJECT / ".cproject").getroot()
        configs = root.findall(".//configuration")
        self.assertCountEqual([c.get("name") for c in configs], ["Debug", "Release", "SDRAM"])
        for config in configs:
            source = config.find("sourceEntries/entry[@name='source']")
            self.assertEqual(set(source.get("excluding", "").split("|")),
                             {"modules/nam/reference"})
            ldf = config.find(".//option[@superClass='linker.option.ldfprocessing.ldffile']")
            self.assertEqual(ldf.get("value"), '"${ProjDirPath}/memory.ldf"')
            self.assertEqual(config.find(".//option[@superClass='linker.option.gensymbolmap']").get("value"), "true")
            probe = config.find(".//listOptionValue[@value='CP100FX_SDRAM_TEST=1']")
            self.assertEqual(probe is not None, config.get("name") == "SDRAM")
            for flag in ("CP100FX_NAM_AUDIO_TEST", "CP100FX_NAM_PROFILE", "CP100FX_NAM_TRAINED"):
                self.assertFalse(any(
                    v.get("value", "") == flag or v.get("value", "").startswith(flag + "=") and v.get("value", "") != flag + "=0"
                    for v in config.findall(".//listOptionValue")),
                    (config.get("name"), flag))


    def test_physical_placement(self):
        ldf = (PROJECT / "memory.ldf").read_text()
        regions = re.findall(r"(mem_\w+)\s+\{[^}]*?START\((0x\w+)\) END\((0x\w+)\) WIDTH\((\d+)\)", ldf)
        self.assertEqual(len(regions), 14)
        spans = []
        for name, lo, hi, width in regions:
            start, end = int(lo, 16), int(hi, 16) + 1
            self.assertGreater(end, start)
            if int(width) == 48:
                # Translate NW to SW16 in Block 0 before comparing aliases.
                start, end = [0x124000 + 3 * (a - 0x8c000) for a in (start, end)]
            spans.append((start, end, name))
        spans.sort()
        for left, right in zip(spans, spans[1:]):
            self.assertLessEqual(left[1], right[0], (left, right))
        self.assertIn((0x200000, 0x203200, "mem_sdram_cold"), spans)
        self.assertRegex(ldf, r"nam_external\s+NO_INIT\s*\{\s*INPUT_SECTIONS\( \$OBJECTS\(nam_ext\) \)\s*\} > mem_sdram_cold")
        self.assertEqual(ldf.count("> mem_sdram_cold"), 1)
        for symbol in ("nam_process_c", "nam_reset_c", "nam_pipeline_load",
                       "nam_pipeline_staging", "nam_workspace"):
            self.assertIn(f"KEEP(_{symbol})", ldf)

    def test_pipeline_application_memory_reservations(self):
        project = PROJECT / "source" / "modules" / "nam" / "pipeline"
        asm = (project / "nam_a2_full_pipeline.asm").read_text()
        ldf = (PROJECT / "memory.ldf").read_text()
        self.assertIn(".SECTION/DM namscr;", asm)
        self.assertIn(".SECTION/PM/NW namcode;", asm)
        self.assertNotIn(".equ", asm.lower())
        self.assertNotIn(".space", asm.lower())
        self.assertIn("START(0x0008C200) END(0x0008C7FF)", ldf)
        self.assertIn("START(0x000C0000) END(0x000C00FF)", ldf)
        self.assertIn("START(0x000C0100) END(0x000C03B7)", ldf)
        self.assertIn("START(0x000C03B8) END(0x000C03F7)", ldf)
        self.assertIn("START(0x000C0400) END(0x000C05FF)", ldf)
        self.assertIn("START(0x000C0600) END(0x000C7FFF)", ldf)
        self.assertIn("START(0x000B2000) END(0x000B9FFF)", ldf)
        self.assertIn("START(0x000E0000) END(0x000E7FFF)", ldf)
        self.assertIn("START(0x000BA000) END(0x000BBFFF)", ldf)
        self.assertIn("START(0x000BC000) END(0x000BDFFF)", ldf)
        self.assertIn("nam_model_reservation_length = 696", ldf)
        for bank in (1, 3):
            self.assertIn(f"nam_pool{bank}_reservation_length = 32768", ldf)
            self.assertIn(f"}} > mem_nam_pool{bank}", ldf)
        self.assertIn(".VAR _NAM_N[2];", asm)
        segments, rings = packer.place(synthetic_weights(), 8, packer.MODEL_BASE)
        self.assertEqual(len(segments[0][1]), 568)
        self.assertEqual(rings[0], (packer.MODEL_BASE + 568, 128))
        self.assertEqual(rings[0][0] + rings[0][1], 0xC03B8)
        hot_ranges = [(a, len(w)) for a, w in segments[1:]] + rings[1:]
        for address, length in hot_ranges:
            self.assertTrue(any(lo <= address and address + length <= hi
                                for lo, hi in (packer.BLOCK1, packer.BLOCK3)))
        self.assertEqual(sum(n for a, n in hot_ranges
                             if packer.BLOCK1[0] <= a < packer.BLOCK1[1]), 30218)
        self.assertEqual(sum(n for a, n in hot_ranges
                             if packer.BLOCK3[0] <= a < packer.BLOCK3[1]), 32586)
        self.assertTrue((project / "nam_pipeline_abi.asm").is_file())
        self.assertTrue((project / "nam_pipeline_loader.c").is_file())
        self.assertEqual(len(packer.encode_image(segments, rings)), 50556)

    def test_symbol_checker(self):
        symbols = {
            "_NAM_IN": 0xc0000, "_NAM_OUT": 0xc0001, "_NAM_N": 0xc0002,
            "nam_model_reservation": 0xc0100, "nam_model_reservation_length": 696,
            "nam_pool1_reservation": 0xb2000, "nam_pool1_reservation_length": 32768,
            "nam_pool3_reservation": 0xe0000, "nam_pool3_reservation_length": 32768,
            "nam_abi_start": 0xc03b8, "nam_abi_limit": 0xc03eb,
            "cp_dma_start": 0xc0400, "cp_dma_limit": 0xc0592, "nam_scratch_limit": 0xc00c6,
            "_nam_process": 0x8c200, "_nam_reset": 0x8c260,
            "_nam_process_c": 0x8c300, "_nam_reset_c": 0x8c400,
            "_nam_pipeline_load": 0x125800, "_nam_pipeline_staging": 0x126000,
            "ldf_stack_space": 0xba500, "ldf_stack_end": 0xbbffe, "ldf_stack_length": 0x1afe,
            "ldf_heap_space": 0xbc000, "ldf_heap_end": 0xbdffe, "ldf_heap_length": 0x1ffe,
            "_nam_workspace": 0xc0600,
        }
        check_memory.check(symbols, False)
        with self.assertRaises(ValueError):
            check_memory.check(symbols, True)
        symbols["_nam_workspace"] = 0x200000
        check_memory.check(symbols, True)
        for key in ("cp_dma_start", "nam_pool1_reservation", "ldf_heap_space", "_nam_reset_c"):
            with self.assertRaises(ValueError):
                check_memory.check({**symbols, key: 0xc0100}, True)

    def test_map_input_ranges(self):
        # Input size, not output word_size, determines the actual address
        # interval when linker alignment creates holes between objects.
        root = ET.fromstring("""
        <DOCUMENT><MEMORY name="bank" start_address="0x100" end_address="0x11f"
          words_used="0x8" words_unused="0x18">
          <OUTPUT_SECTIONS><OUTPUT_SECTION word_size="0x8">
            <INPUT_SECTIONS>
              <INPUT_SECTION start_address="0x100" size="0x4"/>
              <INPUT_SECTION start_address="0x110" size="0x4"/>
            </INPUT_SECTIONS>
          </OUTPUT_SECTION></OUTPUT_SECTIONS>
          <SYMBOL name="example" address="0x110"/>
        </MEMORY></DOCUMENT>""")
        self.assertEqual(check_memory.map_values(root), {"example": 0x110})
        second = root.findall(".//INPUT_SECTION")[1]
        second.set("start_address", "0x103")
        with self.assertRaisesRegex(ValueError, "overlapping"):
            check_memory.map_values(root)
        second.set("start_address", "0x11e")
        with self.assertRaisesRegex(ValueError, "outside"):
            check_memory.map_values(root)

    def test_staged_n2p1_load(self):
        binary = pathlib.Path(__file__).with_name("test_memory.exe" if sys.platform == "win32" else "test_memory")
        if not binary.exists():
            self.skipTest("build test_memory with make test")
        image = packer.encode_image(*packer.place(synthetic_weights(), 8, packer.MODEL_BASE))
        words = "".join(f"{word:x}\n" for word, in struct.iter_unpack("<I", image))
        subprocess.run([str(binary.resolve()), "--image"], input=words, text=True, check=True)

    def test_n2p1_header_and_crc(self):
        segments, rings = packer.place(synthetic_weights(), 8, packer.MODEL_BASE)
        image = packer.encode_image(segments, rings, packer.MODEL_BASE)
        magic, version, model, segment_count, ring_count, payload_bytes, crc = struct.unpack(
            "<4s6I", image[:28]
        )
        payload = image[28:]
        self.assertEqual(magic, b"N2P1")
        self.assertEqual(version, 1)
        self.assertEqual(model, packer.MODEL_BASE)
        self.assertEqual(segment_count, len(segments))
        self.assertEqual(ring_count, len(rings))
        self.assertEqual(payload_bytes, len(payload))
        self.assertEqual(crc, zlib.crc32(payload) & 0xFFFFFFFF)


if __name__ == "__main__":
    unittest.main()
