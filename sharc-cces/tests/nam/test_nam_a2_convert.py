import pathlib
import struct
import sys
import unittest
import zlib

PROJECT = pathlib.Path(__file__).resolve().parents[2]
TOOLS = PROJECT.parent / "tools"
sys.path.insert(0, str(TOOLS))

import nam_a2_convert as converter


def make_model(channels):
    layer = {
        "input_size": 1,
        "condition_size": 1,
        "channels": channels,
        "bottleneck": channels,
        "kernel_sizes": converter.KERNEL_SIZES[:],
        "dilations": converter.DILATIONS[:],
        "activation": [
            {"type": "LeakyReLU", "negative_slope": 0.01}
            for _ in range(converter.LAYER_COUNT)
        ],
        "gating_mode": ["none"] * converter.LAYER_COUNT,
        "secondary_activation": [None] * converter.LAYER_COUNT,
        "head1x1": {"active": False},
        "layer1x1": {"active": True, "groups": 1},
        "head": {
            "out_channels": 1,
            "kernel_size": converter.HEAD_TAPS,
            "head_dilation": 1,
            "bias": True,
        },
        "groups_input": 1,
        "groups_input_mixin": 1,
        "slimmable": None,
    }
    return {
        "version": "0.7.0",
        "architecture": "WaveNet",
        "sample_rate": 48000,
        "config": {"head_scale": 1.0, "in_channels": 1, "layers": [layer]},
        "weights": [0.0] * converter.EXPECTED_WEIGHTS[channels],
    }


def make_container():
    return {
        "version": "0.7.0",
        "architecture": "SlimmableContainer",
        "config": {
            "submodels": [
                {"max_value": 0.5, "model": make_model(3)},
                {"max_value": 1.0, "model": make_model(8)},
            ]
        },
    }


class ConverterTests(unittest.TestCase):
    def test_lite_and_full_headers_and_crc(self):
        for channels in (3, 8):
            with self.subTest(channels=channels):
                blob, summary = converter.convert_model(make_model(channels))
                fields = converter.HEADER.unpack_from(blob)
                self.assertEqual(fields[0], b"CPN2")
                self.assertEqual(fields[1], 1)
                self.assertEqual(fields[2], 40)
                self.assertEqual(fields[3], 1)
                self.assertEqual(fields[4], channels)
                self.assertEqual(fields[5], 48000)
                self.assertEqual(fields[6], converter.EXPECTED_WEIGHTS[channels])
                self.assertEqual(fields[7], fields[6] * 4)
                self.assertEqual(fields[8], zlib.crc32(blob[40:]) & 0xFFFFFFFF)
                self.assertEqual(len(blob), 40 + fields[7])
                self.assertEqual(summary["channels"], channels)

    def test_selects_slimmable_lite_and_full_by_shape(self):
        container = make_container()
        lite_blob, lite_summary = converter.convert_model(container, "lite")
        full_blob, full_summary = converter.convert_model(container, "full")
        self.assertEqual(converter.HEADER.unpack_from(lite_blob)[4], 3)
        self.assertEqual(converter.HEADER.unpack_from(full_blob)[4], 8)
        self.assertEqual(lite_summary["selected_variant"], "lite")
        self.assertEqual(full_summary["selected_variant"], "full")

    def test_slimmable_requires_explicit_variant(self):
        with self.assertRaisesRegex(converter.ModelError, "--variant"):
            converter.convert_model(make_container())

    def test_slimmable_rejects_duplicate_or_missing_variant(self):
        container = make_container()
        container["config"]["submodels"].append(
            {"max_value": 1.5, "model": make_model(8)}
        )
        with self.assertRaises(converter.ModelError):
            converter.convert_model(container, "full")

        container = make_container()
        container["config"]["submodels"][1]["max_value"] = 0.4
        with self.assertRaises(converter.ModelError):
            converter.convert_model(container, "full")

    def test_rejects_non_wavenet(self):
        model = make_model(8)
        model["architecture"] = "LSTM"
        with self.assertRaises(converter.ModelError):
            converter.convert_model(model)

    def test_rejects_wrong_topology(self):
        model = make_model(8)
        model["config"]["layers"][0]["dilations"][0] = 2
        with self.assertRaises(converter.ModelError):
            converter.convert_model(model)

    def test_rejects_condition_dsp_and_film(self):
        model = make_model(8)
        model["config"]["condition_dsp"] = {"architecture": "Identity"}
        with self.assertRaises(converter.ModelError):
            converter.convert_model(model)
        model = make_model(8)
        model["config"]["layers"][0]["activation_pre_film"] = True
        with self.assertRaises(converter.ModelError):
            converter.convert_model(model)

    def test_rejects_wrong_weight_count_and_non_finite(self):
        model = make_model(3)
        model["weights"].pop()
        with self.assertRaises(converter.ModelError):
            converter.convert_model(model)
        model = make_model(3)
        model["weights"][4] = float("nan")
        with self.assertRaises(converter.ModelError):
            converter.convert_model(model)

    def test_rejects_huge_integer_without_traceback(self):
        model = make_model(3)
        model["weights"][4] = 10 ** 400
        with self.assertRaisesRegex(converter.ModelError, "float32"):
            converter.convert_model(model)

    def test_rejects_wrong_sample_rate_and_channels(self):
        model = make_model(8)
        model["sample_rate"] = 44100
        with self.assertRaises(converter.ModelError):
            converter.convert_model(model)
        model = make_model(8)
        model["config"]["layers"][0]["channels"] = 4
        with self.assertRaises(converter.ModelError):
            converter.convert_model(model)

    def test_float32_payload_is_little_endian(self):
        model = make_model(3)
        model["weights"][0] = 1.25
        blob, _ = converter.convert_model(model)
        self.assertEqual(struct.unpack_from("<f", blob, 40)[0], 1.25)


if __name__ == "__main__":
    unittest.main(verbosity=2)
