#!/usr/bin/env python3
"""Pack an A2-Full model for the CP100FX ADSP-21489 SIMD pipeline.

Placement and coefficient order follow hx-stomp-nam's GPL-3.0
nam_pack.py / nam_a2_simd.asm design. Pools are checked against the CP100FX
ADSP-21489 linker map. Output is a segmented N2P1 image; the N2 v1 runtime
loader does not consume N2P1 yet.
"""
import json
import re
import struct
import sys
import zlib

KERNEL = [6] * 14 + [15, 15] + [6] * 7
DILATION = [1, 3, 7, 17, 41, 101, 239] * 2 + [1, 13] + [1, 3, 7, 17, 41, 101, 239]
HEAD_TAPS = 16


def f2b(x):
    return struct.unpack("<I", struct.pack("<f", x))[0]


def load(path, channels=3):
    """Weight stream of a .nam file, or of a header written by tools/nam2c.py."""
    text = open(path).read()
    if path.endswith(".h"):
        body = text[text.index("{") + 1: text.rindex("}")]
        w = [float(x.rstrip("f")) for x in re.findall(r"-?\d[\d.eE+-]*f?", body)]
        return w, int(re.search(r"_CHANNELS (\d+)", text).group(1))
    d = json.loads(text)
    subs = [s["model"] for s in d["config"]["submodels"]] if d.get("architecture") == "SlimmableContainer" else [d]
    for m in subs:
        if m.get("architecture") == "WaveNet" and m["config"]["layers"][0]["channels"] == channels:
            return m["weights"], channels
    raise SystemExit(f"no {channels}-channel WaveNet in {path}")


def _layers(w, c, simd):
    """Decode weights. SIMD mode returns ((blocks, pres), head, head bias, scale)."""
    expect = c + sum(c * c * k + c + c + c * c + c for k in KERNEL) + c * HEAD_TAPS + 2
    if len(w) != expect:
        raise SystemExit(f"{len(w)} weights, an A2 model with {c} channels has {expect}")
    if simd and c & 1:
        raise SystemExit("the SIMD layout needs an even channel count")
    o = c                                             # stream offset, after the rechannel weights
    blocks, pres = [], []
    for k in KERNEL:
        conv, o = o, o + c * c * k
        bias, o = o, o + c
        mixin, o = o, o + c
        w1, o = o, o + c * c
        b1, o = o, o + c
        rows = [[w[conv + (i * c + j) * k + t] for t in range(k) for j in range(c)] for i in range(c)]
        res = [[w[w1 + i * c + j] for j in range(c)] for i in range(c)]
        blk, pre = [], []
        if simd:                                      # channel pairs interleaved, a spare pair after
            for i in range(0, c, 2):                  # each convolution row; mix-in and bias apart
                for u, v in zip(rows[i] + [0.0], rows[i + 1] + [0.0]):
                    blk += [u, v]
                pre += [w[mixin + i], w[mixin + i + 1], w[bias + i], w[bias + i + 1]]
            for i in range(0, c, 2):
                for u, v in zip(res[i] + [w[b1 + i]], res[i + 1] + [w[b1 + i + 1]]):
                    blk += [u, v]
        else:
            for i in range(c):
                blk += [w[bias + i], w[mixin + i]] + rows[i]
            for i in range(c):
                blk += [w[b1 + i]] + res[i]
        blocks.append(blk)
        pres.append(pre)
    head = [w[o + j * HEAD_TAPS + t] for t in range(HEAD_TAPS) for j in range(c)]
    return (blocks, pres) if simd else blocks, head, w[o + c * HEAD_TAPS], w[o + c * HEAD_TAPS + 1]


def pack(w, c, base):
    """Model block words for nam_a2.asm: one run of memory at `base`."""
    n = len(KERNEL)
    blocks, head, hbias, scale = _layers(w, c, False)
    head = [hbias] + head
    a_table = base + 9
    a_rech = a_table + 7 * n
    a_head = a_rech + c
    a_w = a_head + len(head)
    a_ring = a_w + sum(len(b) for b in blocks)
    table, words = [], []
    ring = a_ring + HEAD_TAPS * c                     # head ring first, then the layers'
    for k, d, blk in zip(KERNEL, DILATION, blocks):
        ln = ((k - 1) * d + 1) * c
        table += [ring, ln, ring, (d - 1) * c, k, k * c, a_w + len(words)]
        words += blk
        ring += ln
    out = [c, n, a_table, a_rech, a_head, f2b(scale), a_ring, HEAD_TAPS * c, a_ring]
    out += table + [f2b(v) for v in w[:c]] + [f2b(v) for v in head] + [f2b(v) for v in words]
    return out + [0] * (ring - a_ring)


# ADSP-21489 target pools in 32-bit words. Keep the conservative
# 0xB2000..0xB9FFF pool used by HX; the upper part of block 1 remains
# reserved for the isolated CCES runtime stack/heap (HX uses it for delay).
# The dedicated LDF reserves both complete hot pools; Block 2 contains
# scratch and the 696-word model header/table/head-ring reservation.
# The kernel reads ring through DM and weights through PM.
BLOCK1 = (0xB2000, 0xBA000)
BLOCK3 = (0xE0000, 0xE8000)
MODEL_BASE = 0xC0100


def ring_places(k, d):
    """Places in a layer's ring and how many a write moves on: see the kernel."""
    return (k - 1) * d + 1, (k - 1) * (d - 1) + 1


def place(w, c, model, x=None, pools=(BLOCK3, BLOCK1)):
    """Lay a model out for nam_a2_simd.asm. `model` is the kernel's MODEL.
    Returns ([(address, words)] to load, [(base, length)] of every ring). The
    rings are not loaded: nam_reset clears them."""
    n = len(KERNEL)
    (blocks, pres), head, hbias, scale = _layers(w, c, True)
    blocks[-1] = blocks[-1] + [0, 0]                  # the loops read one pair ahead
    lens = [ring_places(k, d)[0] * c for k, d in zip(KERNEL, DILATION)]
    first = [f2b(v) for v in w[:c] + head] + [0, 0]

    # Which pool gets each layer's ring (its weights go to the other): the
    # largest rings first, each to the side with more room left, backing up
    # when something does not fit.
    cap = [b - a for a, b in pools]
    order = sorted(range(n), key=lambda i: -lens[i])
    side = {}

    def fit(j, used):
        if j == n:
            return any(u + len(first) + c + 2 <= cp for u, cp in zip(used, cap))
        i = order[j]
        need = lens[i] + (lens[i] & 1), len(blocks[i]) + (len(blocks[i]) & 1)
        for p in sorted((0, 1), key=lambda p: used[p] - cap[p]):
            u = list(used)
            u[p] += need[0]
            u[1 - p] += need[1]
            if u[0] <= cap[0] and u[1] <= cap[1]:
                side[i] = p
                if fit(j + 1, u):
                    return True
        return False

    if not fit(0, [0, 0]):
        raise SystemExit("no room for the model in " + ", ".join(f"{a:#x}..{b - 1:#x}" for a, b in pools))
    free = [list(p) for p in pools]

    def alloc(ln, p=None):                            # even addresses: a pair never straddles a ring's end
        for q in ((p,) if p is not None else (0, 1)):
            a = free[q][0] + (free[q][0] & 1)
            if a + ln <= free[q][1]:
                free[q][0] = a + ln
                return a
        raise SystemExit(f"no room for {ln} more words")

    rings = {i: alloc(lens[i], side[i]) for i in order}
    a_w = {i: alloc(len(blocks[i]), 1 - side[i]) for i in order}
    a_rech = alloc(len(first))
    a_head = a_rech + c
    rings[n] = alloc(c)                               # where the final 1x1 output goes
    lens.append(c)
    step = [2 + (ring_places(k, d)[1] - 1) * c for k, d in zip(KERNEL, DILATION)] + [2]
    a_table = model + 11
    table = [rings[0], lens[0], step[0], rings[0], 0]
    for i, k in enumerate(KERNEL):
        table += [k * c, -(k * c + 1) & 0xFFFFFFFF, a_w[i]] + [f2b(v) for v in pres[i]]
        table += [rings[i + 1], lens[i + 1], step[i + 1], rings[i + 1], 0]
    hring = a_table + len(table)
    hring += hring & 1
    hdr = [c, n, a_table, a_rech, a_head, f2b(scale), hring, HEAD_TAPS * c, hring, 0, f2b(hbias)]
    return ([(model, hdr + table), (a_rech, first)] + [(a_w[i], [f2b(v) for v in blocks[i]]) for i in range(n)],
            [(hring, HEAD_TAPS * c)] + [(rings[i], lens[i]) for i in range(n + 1)])


def encode_image(segments, rings, model=MODEL_BASE):
    """Encode the target load plan as N2P1 (little-endian host octets).

    Header: magic, version, model base, segment count, ring count,
    payload byte count, CRC32(payload). Each segment is address, word count,
    then 32-bit words. Each ring is base, length in 32-bit words.
    """
    payload = bytearray()
    for address, words in segments:
        payload.extend(struct.pack("<II", address, len(words)))
        if words:
            payload.extend(struct.pack("<%dI" % len(words), *words))
    for address, length in rings:
        payload.extend(struct.pack("<II", address, length))
    header = struct.pack("<4s6I", b"N2P1", 1, model, len(segments),
                         len(rings), len(payload), zlib.crc32(payload) & 0xFFFFFFFF)
    return header + payload


def main():
    import argparse
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("model", help="NAM JSON or nam2c weights header")
    parser.add_argument("-o", "--output", required=True, help="output N2P1 segmented image")
    parser.add_argument("--channels", type=int, default=8, choices=(8,),
                        help="A2-Full only; the paired SIMD kernel requires 8 channels")
    parser.add_argument("--base", type=lambda x: int(x, 0), default=MODEL_BASE)
    args = parser.parse_args()
    weights, channels = load(args.model, args.channels)
    if channels != 8:
        raise SystemExit("the CP100FX SIMD pipeline supports A2-Full (8 channels) only")
    segments, rings = place(weights, channels, args.base)
    image = encode_image(segments, rings, args.base)
    with open(args.output, "wb") as stream:
        stream.write(image)
    print(f"A2-Full: {len(weights)} source weights -> {len(segments)} load segments, "
          f"{len(rings)} rings, {len(image)} octets (N2P1)")


if __name__ == "__main__":
    main()
