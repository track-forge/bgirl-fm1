#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Gate sustained busy-SUBWAY paint regressions in five exact-parent pairs."""
import re
import sys
from pathlib import Path

ROUNDS = range(1, 6)
PAINT = re.compile(r"busy UI paint n=(\d+) p50=(\d+) p95=(\d+) p99=\d+ max=\d+ ns")


def percentiles(log):
    matches = PAINT.findall(log.read_text())
    if len(matches) != 1:
        raise ValueError(f"{log}: expected exactly one busy paint summary")
    count, p50, p95 = map(int, matches[0])
    if count <= 30 or not 0 < p50 <= p95:
        raise ValueError(f"{log}: invalid busy paint summary")
    return p50, p95


def gate(output):
    passed = True
    for large, viewport in enumerate(("NORMAL", "LARGE")):
        for scenario, prefix in (("standard", ""), ("gestures", "gestures-")):
            suffix = f"{prefix}1-{large}.log"
            pairs = [
                (
                    percentiles(output / f"round-{round_no}-parent-{suffix}"),
                    percentiles(output / f"round-{round_no}-candidate-{suffix}"),
                )
                for round_no in ROUNDS
            ]
            for index, metric in enumerate(("p50", "p95")):
                samples = [(parent[index], candidate[index]) for parent, candidate in pairs]
                # 20% of the matched parent, with a 10 µs minimum allowance.
                breaches = sum(
                    5 * (candidate - parent) > max(parent, 50_000)
                    for parent, candidate in samples
                )
                ok = breaches < 3
                passed &= ok
                values = " ".join(f"{parent}->{candidate}" for parent, candidate in samples)
                status = "PASS" if ok else "FAIL"
                print(f"paint gate {viewport} {scenario} {metric}: {status} "
                      f"({breaches}/5 over budget; parent->candidate ns: {values})")
    return passed


if __name__ == "__main__":
    try:
        sys.exit(0 if gate(Path(sys.argv[1])) else 1)
    except (OSError, ValueError) as error:
        sys.exit(f"paint gate: {error}")
