#!/usr/bin/env python3
"""Compares two sets of NeoBeat renders (tools/RenderPresets.cpp), preset by preset.

    python3 tools/compare_renders.py <before> <after> [--threshold -120]

Each preset's after render is subtracted from its before render. A preset counts as unchanged when
every sample of that difference stays below the threshold: -120 dBFS by default, far below anything
audible (24-bit audio only resolves down to about -138 dBFS). Prints one line for each preset that
changed, saying by how much, then one sentence per category. Exit code 0 when nothing changed, 1 when
something did, 2 when a render is missing or unreadable.

Needs numpy.
"""
import argparse
import math
import os
import struct
import sys

import numpy as np


def read_wav(path):
    """The samples of a PCM (16, 24 or 32 bit) or 32-bit float WAV, as float64 in [-1, 1], shape (frames, channels)."""
    with open(path, "rb") as f:
        data = f.read()
    if data[:4] != b"RIFF" or data[8:12] != b"WAVE":
        raise ValueError("not a WAV file")
    pos, fmt, raw = 12, None, None
    while pos + 8 <= len(data):
        cid, size = data[pos:pos + 4], struct.unpack("<I", data[pos + 4:pos + 8])[0]
        body = data[pos + 8:pos + 8 + size]
        if cid == b"fmt ":
            fmt = struct.unpack("<HHIIHH", body[:16])
        elif cid == b"data":
            raw = body
        pos += 8 + size + (size & 1)
    if fmt is None or raw is None:
        raise ValueError("no fmt or data chunk")
    tag, channels, _, _, _, bits = fmt
    if tag == 3 and bits == 32:
        x = np.frombuffer(raw, dtype="<f4").astype(np.float64)
    elif tag in (1, 0xFFFE) and bits == 16:
        x = np.frombuffer(raw, dtype="<i2").astype(np.float64) / 32767.0
    elif tag in (1, 0xFFFE) and bits == 24:
        b = np.frombuffer(raw[: len(raw) // 3 * 3], dtype=np.uint8).reshape(-1, 3).astype(np.int32)
        v = b[:, 0] | (b[:, 1] << 8) | (b[:, 2] << 16)
        v = np.where(v >= 1 << 23, v - (1 << 24), v)
        x = v.astype(np.float64) / 8388607.0
    elif tag in (1, 0xFFFE) and bits == 32:
        x = np.frombuffer(raw, dtype="<i4").astype(np.float64) / 2147483647.0
    else:
        raise ValueError(f"unsupported format (tag {tag}, {bits} bits)")
    return x[: len(x) // channels * channels].reshape(-1, channels)


def db(x, floor=-200.0):
    return 20.0 * math.log10(x) if x > 0.0 else floor


def read_index(folder):
    rows = []
    with open(os.path.join(folder, "index.tsv"), encoding="utf-8") as f:
        head = f.readline().rstrip("\r\n").split("\t")
        for line in f:
            if line.strip():
                rows.append(dict(zip(head, line.rstrip("\r\n").split("\t"))))
    return rows


def main():
    ap = argparse.ArgumentParser(description="Compare two folders of NeoBeat renders, preset by preset.")
    ap.add_argument("before")
    ap.add_argument("after")
    ap.add_argument("--threshold", type=float, default=-120.0, help="dBFS below which a difference does not count")
    a = ap.parse_args()

    before, after = read_index(a.before), {r["file"]: r for r in read_index(a.after)}
    per_cat, changed, problems = {}, [], []
    for row in before:
        cat, rel = row["category"], row["file"]
        stats = per_cat.setdefault(cat, {"total": 0, "identical": 0, "below": 0, "changed": 0})
        stats["total"] += 1
        label = f"{cat} {int(row['index']) + 1:>3} {row['name']}"
        if rel not in after:
            problems.append(f"  {label}: missing from {a.after}")
            continue
        pa, pb = os.path.join(a.before, rel), os.path.join(a.after, rel)
        with open(pa, "rb") as fa, open(pb, "rb") as fb:
            if fa.read() == fb.read():
                stats["identical"] += 1
                continue
        try:
            x, y = read_wav(pa), read_wav(pb)
        except (OSError, ValueError) as e:
            problems.append(f"  {label}: cannot read ({e})")
            continue
        n = max(len(x), len(y))
        x = np.pad(x, ((0, n - len(x)), (0, 0)))
        y = np.pad(y, ((0, n - len(y)), (0, 0)))
        d = y - x
        peak = float(np.max(np.abs(d))) if d.size else 0.0
        if db(peak) < a.threshold:
            stats["below"] += 1
            continue
        stats["changed"] += 1
        rms_x, rms_y, rms_d = (float(np.sqrt(np.mean(v * v))) for v in (x, y, d))
        changed.append((db(peak), label, db(rms_d) - db(rms_x), db(rms_y) - db(rms_x)))

    for peak, label, rel_db, level in sorted(changed, reverse=True):
        print(f"  {label}: differs by up to {peak:6.1f} dBFS; the difference sits {-rel_db:5.1f} dB under the sound; "
              f"loudness {level:+.2f} dB")
    for line in problems:
        print(line)
    for cat, s in per_cat.items():
        same = s["identical"] + s["below"]
        detail = f"{s['identical']} bit for bit" + (f", {s['below']} within {a.threshold:.0f} dBFS" if s["below"] else "")
        print(f"{cat}: {same} of {s['total']} presets sound the same ({detail})"
              + (f"; {s['changed']} changed." if s["changed"] else "."))
    if problems:
        return 2
    return 1 if changed else 0


if __name__ == "__main__":
    sys.exit(main())
