#!/usr/bin/env python3
"""Host invariants for the HX-style A2-Full ring and memory layout."""

import pathlib
import struct
import sys
import unittest
import xml.etree.ElementTree as ET
import zlib

TOOLS = pathlib.Path(__file__).resolve().parents[2] / "source" / "nam" / "tools"
sys.path.insert(0, str(TOOLS))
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

    def test_pending_pipeline_is_excluded_from_default_cces_builds(self):
        project_file = pathlib.Path(__file__).resolve().parents[2] / ".cproject"
        root = ET.parse(project_file).getroot()
        root_entries = root.findall(
            ".//sourceEntries/entry[@kind='sourcePath'][@name='source']"
        )
        self.assertEqual(len(root_entries), 2)  # Debug and Release
        for entry in root_entries:
            excluded = set(entry.attrib.get("excluding", "").split("|"))
            self.assertIn("nam/pipeline", excluded)

    def test_pipeline_reference_memory_reservations(self):
        project = pathlib.Path(__file__).resolve().parents[2] / "source" / "nam" / "pipeline"
        asm = (project / "nam_a2_full_pipeline.asm").read_text()
        ldf = (project / "nam_a2_full_layout.ldf").read_text()
        self.assertIn(".SECTION/DM namscr;", asm)
        self.assertIn(".SECTION/PM/NW namcode;", asm)
        self.assertNotIn(".equ", asm.lower())
        self.assertNotIn(".space", asm.lower())
        self.assertIn("START(0x0008C200) END(0x0008C7FF)", ldf)
        self.assertIn("START(0x000C0000) END(0x000C00FF)", ldf)
        self.assertIn("START(0x000C0100) END(0x000C03B7)", ldf)
        self.assertIn("START(0x000C03B8) END(0x000C7FFF)", ldf)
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
