#!/usr/bin/env python3
"""Read a closed Linux little-endian V7 flight log as chronological JSON Lines."""
import argparse
import json
import math
import struct
from pathlib import Path

ROW = struct.Struct("<qd4i3d96s160fq")
EVENT = struct.Struct("<q248s")


def name(raw):
    return raw.split(b"\0", 1)[0].decode(errors="replace")


def read(path):
    data = Path(path).read_bytes()
    if len(data) != 1500 * ROW.size + 32 * EVENT.size:
        raise ValueError("unexpected V7 log length")
    records = []
    for i in range(1500):
        ts, ms, n, policy, frame, axis, value, lo, hi, entry, *values = ROW.unpack_from(data, i*ROW.size)
        if not ts or ts != values[-1] or not 0 <= n <= 32:
            continue
        control = i < 1250
        r = dict(ns=ts, kind="control" if control else "inference", policy=policy,
                 frame=frame, entry=name(entry))
        if not control:
            r["inference_ms"] = ms
        if axis < 0:
            r["target_available"] = False
        if axis > 0:
            r.update(joint_1based=axis, measured=value, lower=lo, upper=hi)
        for k, key in enumerate(("q", "dq", "effort_feedback", "target_q", "filtered_q")):
            if (k == 4 and not control) or (k == 3 and axis):
                continue
            r[key] = values[k*32:k*32+n]
        records.append(r)
    for ts, text in EVENT.iter_unpack(data[1500*ROW.size:]):
        if ts:
            records.append(dict(ns=ts, kind="event", message=name(text)))
    return sorted(records, key=lambda row: row["ns"])


def finite(x):
    if isinstance(x, list):
        return [finite(v) for v in x]
    return str(x) if isinstance(x, float) and not math.isfinite(x) else x


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("path")
    parser.add_argument("--events", action="store_true", help="only events and joint faults")
    args = parser.parse_args()
    for row in read(args.path):
        if not args.events or row["kind"] == "event" or "joint_1based" in row:
            print(json.dumps({k: finite(v) for k, v in row.items()}, allow_nan=False))
