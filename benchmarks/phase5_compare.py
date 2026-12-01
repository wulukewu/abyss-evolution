#!/usr/bin/env python3
"""Repeat a small paired Phase 4 / Phase 5 Release comparison."""
import argparse
import csv
import statistics
import subprocess
from pathlib import Path


WORKLOADS = (("normal", 0, 30, 300), ("uniform", 500, 15, 90), ("carcasses", 100, 0, 90))
BACKENDS = (("brute", 0), ("grid", 0), ("parallel", 4))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("before", type=Path)
    parser.add_argument("after", type=Path)
    parser.add_argument("csv", type=Path)
    args = parser.parse_args()
    versions = (("phase4", args.before.resolve()), ("phase5", args.after.resolve()))
    results = []
    digests = {}
    for distribution, count, warmup, ticks in WORKLOADS:
        for trial in range(1, 6):
            for backend, workers in BACKENDS:
                for version, binary in versions if trial % 2 else reversed(versions):
                    command = [str(binary), backend, distribution, str(count), str(workers), "128",
                               str(warmup), str(ticks), "1", "42"]
                    completed = subprocess.run(command, text=True, stdout=subprocess.PIPE, check=True)
                    row, = csv.DictReader(completed.stdout.splitlines())
                    key = (version, distribution)
                    if digests.setdefault(key, row["digest"]) != row["digest"]:
                        raise RuntimeError(f"Inconsistent result for {version} {distribution}")
                    row["trial"] = str(trial)
                    results.append({"version": version, **row})

    with args.csv.open("w", encoding="utf-8", newline="") as stream:
        writer = csv.DictWriter(stream, results[0].keys(), lineterminator="\n")
        writer.writeheader()
        writer.writerows(results)
    for distribution, _, _, _ in WORKLOADS:
        for backend, _ in BACKENDS:
            figures = []
            for version, _ in versions:
                matching = [row for row in results if (row["version"], row["distribution"], row["backend"]) ==
                            (version, distribution, backend)]
                means = [float(row["mean_ns"]) / 1_000 for row in matching]
                p95 = statistics.median(float(row["p95_ns"]) / 1_000 for row in matching)
                figures.append(f"{statistics.median(means):.1f} [{min(means):.1f}–{max(means):.1f}], P95 {p95:.1f}")
            print(f"{distribution:9} {backend:8} {figures[0]} → {figures[1]} µs")


if __name__ == "__main__":
    main()
