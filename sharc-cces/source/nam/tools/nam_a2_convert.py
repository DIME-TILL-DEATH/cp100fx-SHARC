#!/usr/bin/env python3
"""Convert a supported NAM A2 WaveNet or SlimmableContainer submodel to CP100FX N2."""

from __future__ import annotations

import argparse
import json
import math
import pathlib
import struct
import sys
import zlib

MAGIC = b"CPN2"
FORMAT_VERSION = 1
HEADER_SIZE = 40
ARCH_A2_WAVENET = 1
SAMPLE_RATE = 48000
LAYER_COUNT = 23
HEAD_TAPS = 16
KERNEL_SIZES = [6] * 14 + [15, 15] + [6] * 7
DILATIONS = [1, 3, 7, 17, 41, 101, 239] * 2 + [1, 13] + [1, 3, 7, 17, 41, 101, 239]
LEAKY_SLOPE = 0.01
EXPECTED_WEIGHTS = {3: 1871, 8: 12146}
HEADER = struct.Struct("<4s9I")


class ModelError(ValueError):
    """The input model is not supported by this converter."""


def _number(value: object) -> bool:
    return isinstance(value, (int, float)) and not isinstance(value, bool)


def _is_sample_rate(value: object) -> bool:
    if not _number(value):
        return False
    try:
        return math.isfinite(float(value)) and float(value) == SAMPLE_RATE
    except (OverflowError, ValueError):
        return False


def _all_none_strings(value: object) -> bool:
    return isinstance(value, list) and all(item == "none" for item in value)


def _all_null(value: object) -> bool:
    return isinstance(value, list) and all(item is None for item in value)


def _film_inactive(layer: dict, key: str) -> bool:
    value = layer.get(key)
    if value is None:
        return True
    if isinstance(value, bool):
        return not value
    if isinstance(value, dict):
        return not bool(value.get("active", False))
    return False


def detect_a2_channels(config: object) -> int:
    """Mirror the strict A2 shape detector in pinned NAM Core 0.7.0."""
    if not isinstance(config, dict):
        raise ModelError("config must be an object")

    layers = config.get("layers")
    if not isinstance(layers, list) or len(layers) != 1:
        raise ModelError("A2 requires exactly one layer array")
    if config.get("head") is not None:
        raise ModelError("post-stack head is unsupported")
    if config.get("condition_dsp") is not None:
        raise ModelError("condition_dsp is unsupported")
    if not _number(config.get("head_scale")):
        raise ModelError("config.head_scale must be numeric")
    try:
        if not math.isfinite(float(config["head_scale"])):
            raise ModelError("config.head_scale must be finite")
    except (OverflowError, ValueError) as exc:
        raise ModelError("config.head_scale must be finite") from exc
    if config.get("in_channels", 1) != 1:
        raise ModelError("A2 input must be mono")

    layer = layers[0]
    if not isinstance(layer, dict):
        raise ModelError("config.layers[0] must be an object")
    if layer.get("input_size", 0) != 1 or layer.get("condition_size", 0) != 1:
        raise ModelError("A2 input_size and condition_size must both be 1")

    channels = layer.get("channels", 0)
    bottleneck = layer.get("bottleneck", 0)
    if channels not in (3, 8) or bottleneck != channels:
        raise ModelError("only A2-Lite (3 channels) and A2-Full (8 channels) are supported")

    if layer.get("kernel_sizes") != KERNEL_SIZES:
        raise ModelError("kernel_sizes do not match the pinned A2 topology")
    if layer.get("dilations") != DILATIONS:
        raise ModelError("dilations do not match the pinned A2 topology")

    activations = layer.get("activation")
    if not isinstance(activations, list) or len(activations) != LAYER_COUNT:
        raise ModelError("activation must contain 23 LeakyReLU entries")
    for index, activation in enumerate(activations):
        if not isinstance(activation, dict) or activation.get("type") != "LeakyReLU":
            raise ModelError(f"layer activation {index} is not LeakyReLU")
        slope = activation.get("negative_slope", 0.0)
        try:
            valid_slope = _number(slope) and math.isfinite(float(slope)) and abs(float(slope) - LEAKY_SLOPE) <= 1e-7
        except (OverflowError, ValueError):
            valid_slope = False
        if not valid_slope:
            raise ModelError(f"layer activation {index} must use negative_slope=0.01")

    gating = layer.get("gating_mode")
    if gating is not None and (
        not isinstance(gating, list) or len(gating) != LAYER_COUNT or not _all_none_strings(gating)
    ):
        raise ModelError("gating is unsupported")
    if layer.get("gated") is True:
        raise ModelError("legacy gated layers are unsupported")

    secondary = layer.get("secondary_activation")
    if secondary is not None and (
        not isinstance(secondary, list) or len(secondary) != LAYER_COUNT or not _all_null(secondary)
    ):
        raise ModelError("secondary activations are unsupported")

    head1x1 = layer.get("head1x1")
    if isinstance(head1x1, dict) and head1x1.get("active", False):
        raise ModelError("head1x1 is unsupported")

    layer1x1 = layer.get("layer1x1")
    if (
        not isinstance(layer1x1, dict)
        or not layer1x1.get("active", False)
        or layer1x1.get("groups", 1) != 1
    ):
        raise ModelError("layer1x1 must be active with groups=1")

    head = layer.get("head")
    if not isinstance(head, dict):
        raise ModelError("layer-array head is required")
    if (
        head.get("out_channels") != 1
        or head.get("kernel_size") != HEAD_TAPS
        or head.get("head_dilation", 1) != 1
        or head.get("bias") is not True
    ):
        raise ModelError("head must be a biased 16-tap 1-to-1 rechannel")

    film_fields = (
        "conv_pre_film", "conv_post_film", "input_mixin_pre_film",
        "input_mixin_post_film", "activation_pre_film", "activation_post_film",
        "layer1x1_post_film", "head1x1_post_film",
    )
    if any(not _film_inactive(layer, key) for key in film_fields):
        raise ModelError("FiLM is unsupported")

    if layer.get("groups_input", 1) != 1 or layer.get("groups_input_mixin", 1) != 1:
        raise ModelError("grouped input convolutions are unsupported")
    if layer.get("slimmable") is not None:
        raise ModelError("nested slimmable models are unsupported")

    return int(channels)


def _unwrap_slimmable(model: object, variant: str | None) -> tuple[dict, str]:
    if not isinstance(model, dict):
        raise ModelError("NAM document root must be an object")

    architecture = model.get("architecture")
    if architecture == "WaveNet":
        channels = detect_a2_channels(model.get("config"))
        selected = "lite" if channels == 3 else "full"
        if variant is not None and variant != selected:
            raise ModelError(f"requested variant {variant} does not match model shape {selected}")
        return model, selected

    if architecture != "SlimmableContainer":
        raise ModelError("only architecture='WaveNet' or 'SlimmableContainer' is supported")
    if variant not in ("lite", "full"):
        raise ModelError("SlimmableContainer requires explicit --variant lite|full")

    config = model.get("config")
    submodels = config.get("submodels") if isinstance(config, dict) else None
    if not isinstance(submodels, list) or not submodels:
        raise ModelError("SlimmableContainer config.submodels must be a non-empty array")

    previous = 0.0
    candidates = []
    for index, entry in enumerate(submodels):
        if not isinstance(entry, dict):
            raise ModelError(f"submodels[{index}] must be an object")
        maximum = entry.get("max_value")
        if not _number(maximum):
            raise ModelError(f"submodels[{index}].max_value must be numeric")
        try:
            maximum = float(maximum)
        except OverflowError as exc:
            raise ModelError(f"submodels[{index}].max_value is out of range") from exc
        if not math.isfinite(maximum) or maximum <= previous:
            raise ModelError("SlimmableContainer max_value values must be finite and strictly ascending")
        previous = maximum

        child = entry.get("model")
        if not isinstance(child, dict):
            raise ModelError(f"submodels[{index}].model must be a complete NAM object")
        if child.get("architecture") != "WaveNet":
            continue
        try:
            channels = detect_a2_channels(child.get("config"))
        except ModelError:
            continue
        child_rate = child.get("sample_rate")
        if not _is_sample_rate(child_rate):
            continue
        if channels == (3 if variant == "lite" else 8):
            candidates.append((index, child))

    if previous < 1.0:
        raise ModelError("SlimmableContainer final max_value must cover 1.0")
    if len(candidates) != 1:
        raise ModelError(
            f"SlimmableContainer must contain exactly one supported A2-{variant.title()} submodel; "
            f"found {len(candidates)}"
        )
    return candidates[0][1], variant


def _float32_payload(weights: object, channels: int) -> bytes:
    expected = EXPECTED_WEIGHTS[channels]
    if not isinstance(weights, list) or len(weights) != expected:
        actual = len(weights) if isinstance(weights, list) else "non-array"
        raise ModelError(f"weights length mismatch: expected {expected}, got {actual}")

    payload = bytearray()
    for index, value in enumerate(weights):
        if not _number(value):
            raise ModelError(f"weight {index} is not a finite number")
        try:
            numeric = float(value)
        except (OverflowError, ValueError) as exc:
            raise ModelError(f"weight {index} cannot be represented as float32") from exc
        if not math.isfinite(numeric):
            raise ModelError(f"weight {index} is not a finite number")
        try:
            payload.extend(struct.pack("<f", numeric))
        except (OverflowError, struct.error) as exc:
            raise ModelError(f"weight {index} cannot be represented as float32") from exc
    return bytes(payload)


def convert_model(model: object, variant: str | None = None) -> tuple[bytes, dict]:
    selected_model, selected_variant = _unwrap_slimmable(model, variant)
    sample_rate = selected_model.get("sample_rate")
    if not _is_sample_rate(sample_rate):
        raise ModelError("A2 models must use sample_rate=48000")

    channels = detect_a2_channels(selected_model.get("config"))
    payload = _float32_payload(selected_model.get("weights"), channels)
    checksum = zlib.crc32(payload) & 0xFFFFFFFF
    header = HEADER.pack(
        MAGIC, FORMAT_VERSION, HEADER_SIZE, ARCH_A2_WAVENET, channels,
        SAMPLE_RATE, EXPECTED_WEIGHTS[channels], len(payload), checksum, 0,
    )
    result = header + payload
    return result, {
        "format": "CPN2",
        "format_version": FORMAT_VERSION,
        "architecture": "A2-WaveNet",
        "variant": "A2-Lite" if channels == 3 else "A2-Full",
        "selected_variant": selected_variant,
        "channels": channels,
        "sample_rate": SAMPLE_RATE,
        "weight_count": EXPECTED_WEIGHTS[channels],
        "payload_bytes": len(payload),
        "crc32": f"{checksum:08x}",
        "blob_bytes": len(result),
    }


def convert_file(input_path: pathlib.Path, output_path: pathlib.Path,
                 variant: str | None = None) -> dict:
    try:
        model = json.loads(input_path.read_text(encoding="utf-8"))
    except (OSError, UnicodeError, json.JSONDecodeError) as exc:
        raise ModelError(f"cannot read NAM JSON: {exc}") from exc
    blob, summary = convert_model(model, variant)
    output_path.parent.mkdir(parents=True, exist_ok=True)
    output_path.write_bytes(blob)
    return summary


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("input", type=pathlib.Path, help="input .nam JSON file")
    parser.add_argument("output", type=pathlib.Path, help="output CP100FX .n2 binary")
    parser.add_argument("--variant", choices=("lite", "full"),
                        help="required for SlimmableContainer; selects 3- or 8-channel A2")
    args = parser.parse_args(argv)
    try:
        summary = convert_file(args.input, args.output, args.variant)
    except (ModelError, OSError) as exc:
        print(f"error: {exc}", file=sys.stderr)
        return 2
    print(json.dumps(summary, indent=2))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
