#!/usr/bin/env python3
"""Run the Phase 4 matrix (adapted for the Phase 7 re-measurement) serially, checking equal workload digests before analysis."""
import argparse
import csv
import json
import os
import platform
import statistics
import subprocess
from pathlib import Path


BACKENDS = [("brute", 0), ("grid", 0)] + [("parallel", n) for n in (1, 2, 4, 8)]
SEED = 42


def workloads():
    yield "normal", 0, 128, 30, 180
    for count in (25, 50, 100):
        yield "normal", count, 128, 30, 180
        # Phase 7 re-measurement: the Phase 4 "carcasses" fixture no longer exists in
        # benchmarks/benchmark.cpp (the tool rejects it), so it is not run here.
        for distribution in ("uniform", "clustered", "dense"):
            yield distribution, count, 128, 20, 90
    for count in (500, 1000, 2000, 5000):
        yield "uniform", count, 128, 5, 16 if count <= 2000 else 10
        if count <= 2000:
            yield "clustered", count, 128, 5, 16
        if count <= 1000:
            yield "dense", count, 128, 3, 12
    for count in (100, 1000):
        for cell in (64, 256):
            yield "uniform", count, cell, 15 if count == 100 else 5, 60 if count == 100 else 16


def report(rows, path):
    grouped = {}
    for row in rows:
        if row["mode"] != "timing":
            continue
        key = (row["distribution"], int(row["requested_agents"]), int(row["cell_size"]))
        engine = (row["backend"], int(row["workers"]))
        grouped.setdefault(key, {}).setdefault(engine, []).append(row)

    with path.open("w", newline="") as stream:
        table = csv.writer(stream, lineterminator="\n")
        table.writerow(("distribution", "requested_agents", "cell_size", "backend", "workers",
                        "trials", "mean_ns_median", "mean_ns_min", "mean_ns_max", "p95_ns_median",
                        "ticks_per_second_from_median", "speedup_vs_brute", "speedup_vs_grid", "efficiency"))
        for key, engines in grouped.items():
            medians = {engine: statistics.median(float(row["mean_ns"]) for row in trials)
                       for engine, trials in engines.items()}
            for engine, trials in engines.items():
                mean = medians[engine]
                times = [float(row["mean_ns"]) for row in trials]
                p95 = statistics.median(float(row["p95_ns"]) for row in trials)
                speed = medians[("grid", 0)] / mean
                metrics = (mean, min(times), max(times), p95, 1e9 / mean, medians[("brute", 0)] / mean, speed)
                table.writerow((*key, *engine, len(times), *(f"{v:.5f}" for v in metrics),
                                f"{speed / engine[1]:.5f}" if engine[1] else ""))
    return grouped


def chart(grouped, path):
    labels = ("Official world", "Uniform 100", "Clustered 100", "Dense 100", "Uniform 500", "Uniform 5000")
    cases = (("normal", 0, 128), ("uniform", 100, 128), ("clustered", 100, 128), ("dense", 100, 128),
             ("uniform", 500, 128), ("uniform", 5000, 128))
    engines = [("grid", 0), ("parallel", 1), ("parallel", 2), ("parallel", 4), ("parallel", 8)]
    palette = ("#187c8b", "#c86632", "#9b5dc1", "#31805b", "#3b61cb")
    ratios = []
    for case in cases:
        values = {key: statistics.median(float(row["mean_ns"]) for row in group)
                  for key, group in grouped[case].items()}
        ratios.append([values[("brute", 0)] / values[key] for key in engines])
    scale = 560 / max(1.0, *(v for group in ratios for v in group))
    lines = ['<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 870 603" role="img">',
             '<title>Median speedup relative to sequential brute force</title>',
             '<rect width="870" height="603" fill="#fbfcfc"/>',
             '<g font-family="sans-serif" fill="#172d3b">',
             '<text x="26" y="34" font-size="22" font-weight="bold">Tick speedup relative to V0</text>',
             '<text x="26" y="56" font-size="13">Median of five independent Release trials; larger is faster.</text>']
    for i, name in enumerate(("V1 Grid", "V2 · 1 worker", "V2 · 2", "V2 · 4", "V2 · 8")):
        x = 30 + i * 157
        lines.append(f'<rect x="{x}" y="72" width="11" height="11" fill="{palette[i]}"/>')
        lines.append(f'<text x="{x + 16}" y="82" font-size="12">{name}</text>')
    for i, (label, values) in enumerate(zip(labels, ratios)):
        y = 107 + i * 79
        lines.append(f'<text x="25" y="{y + 22}" font-size="13">{label}</text>')
        for j, value in enumerate(values):
            width = value * scale
            top = y + j * 12
            lines.append(f'<rect x="160" y="{top}" width="{width:.2f}" height="9" fill="{palette[j]}"/>')
            lines.append(f'<text x="{166 + width:.2f}" y="{top + 8}" font-size="10">{value:.2f}×</text>')
    marker = 160 + scale
    lines.append(f'<line x1="{marker:.2f}" x2="{marker:.2f}" y1="99" y2="566" stroke="#172d3b" stroke-dasharray="3 4"/>')
    lines.append('</g></svg>')
    path.write_text("\n".join(lines) + "\n", encoding="utf-8")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("binary", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    args.output.mkdir(parents=True, exist_ok=True)
    binary = args.binary.resolve()
    metadata = {"platform": f"{platform.system()} {platform.release()} {platform.machine()}",
                "logical_cpus": os.cpu_count(), "load_start": os.getloadavg()}
    if hasattr(os, "sched_getaffinity"):
        metadata["allowed_cpus"] = sorted(os.sched_getaffinity(0))
    proc_stat = Path("/proc/stat")
    if proc_stat.exists():
        metadata["cpu_ticks_start"] = proc_stat.read_text().splitlines()[0].split()[1:]
    rows = []
    with (args.output / "trials.csv").open("w", newline="") as stream:
        writer = None
        for distribution, count, cell, warmup, ticks in workloads():
            digest = None
            matrix = BACKENDS if cell == 128 else BACKENDS[:2]
            print(f"{distribution} agents={count} cell={cell}", flush=True)
            for trial in range(1, 7):
                # Counterbalance ordering. Trial 6 is diagnostic, excluded from timings.
                shift = (trial - 1) % len(matrix)
                for backend, workers in matrix[shift:] + matrix[:shift]:
                    cmd = [str(binary), backend, distribution, str(count), str(workers), str(cell),
                           str(warmup), str(ticks), "1", str(SEED)]
                    if trial == 6:
                        cmd.append("profile")
                    result = subprocess.run(cmd, check=True, text=True, capture_output=True)
                    row, = csv.DictReader(result.stdout.splitlines())
                    if digest is not None and row["digest"] != digest:
                        raise RuntimeError(f"Unequal final states in {cmd}: {digest} != {row['digest']}")
                    digest = row["digest"]
                    if writer is None:
                        writer = csv.DictWriter(stream, row.keys(), lineterminator="\n")
                        writer.writeheader()
                    row["trial"] = str(trial if trial != 6 else 1)
                    writer.writerow(row)
                    stream.flush()
                    rows.append(row)
    metadata["load_end"] = os.getloadavg()
    if proc_stat.exists():
        metadata["cpu_ticks_end"] = proc_stat.read_text().splitlines()[0].split()[1:]
    (args.output / "environment.json").write_text(json.dumps(metadata, indent=2) + "\n")
    chart(report(rows, args.output / "summary.csv"), args.output / "speedup.svg")


if __name__ == "__main__":
    main()
