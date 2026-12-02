"""Validate the frozen Phase 4/5 CSVs and render the Phase 6 research figures."""

import argparse
import csv
import math
from collections import defaultdict
from dataclasses import dataclass
from pathlib import Path
from statistics import median
from xml.sax.saxutils import escape


ROOT = Path(__file__).resolve().parents[1]
PHASE4 = ROOT / "docs/evidence/phase-4"
PHASE5 = ROOT / "docs/evidence/phase-5/release.csv"
COLORS = ("#687585", "#006983", "#a24712", "#663c98", "#1e7650")
HISTORY = "Phase 4 · 1f8bc41 · Ubuntu 22.04 x86-64 KVM · Xeon E5-2660 v2, 8 vCPU · GCC 11.4 Release"


def read(path):
    with path.open(newline="", encoding="utf-8") as stream:
        return list(csv.DictReader(stream))


def group(rows, *fields):
    merged = defaultdict(list)
    for row in rows:
        merged[tuple(row[field] for field in fields)].append(row)
    return merged


def require(condition, details):
    if not condition:
        raise ValueError(details)


@dataclass(frozen=True)
class Timing:
    mean: float
    p95: float
    low: float
    high: float


def timings(rows, fields):
    results = {}
    for key, trials in group(rows, *fields).items():
        require({row["trial"] for row in trials} == set("12345") and len(trials) == 5, key)
        averages = [float(row["mean_ns"]) for row in trials]
        p95 = [float(row["p95_ns"]) for row in trials]
        require(all(math.isfinite(x) and x > 0 for x in averages + p95), key)
        results[key] = Timing(median(averages), median(p95), min(averages), max(averages))
    return results


def validate_digests(rows, *fields):
    for key, trials in group(rows, *fields).items():
        require(len({row["digest"] for row in trials}) == 1, ("digest mismatch", key))


def load_evidence():
    trials = read(PHASE4 / "trials.csv")
    phase4 = [row for row in trials if row["mode"] == "timing"]
    profile = [row for row in trials if row["mode"] == "profile"]
    phase5 = read(PHASE5)
    require((len(phase4), len(profile), len(phase5)) == (790, 158, 90), "Unexpected archive size")
    require(all(row["mode"] == "timing" for row in phase5), "Phase 5 includes a diagnostic run")
    fields = ("distribution", "requested_agents", "cell_size", "backend", "workers")
    validate_digests(trials, *fields[:3], "seed", "warmup_ticks", "measured_ticks")
    validate_digests(phase5, "version", *fields[:3], "seed", "warmup_ticks", "measured_ticks")
    history = timings(phase4, fields)
    spot = timings(phase5, ("version", *fields))
    summary = read(PHASE4 / "summary.csv")
    require(len(summary) == len(history) == 158 and len(spot) == 18, "Unexpected summary size")
    profile_by_key = group(profile, *fields)
    require(set(profile_by_key) == set(history) and all(len(rows) == 1 for rows in profile_by_key.values()),
            "Expected one independent profile run per Phase 4 setting")
    require({tuple(row[field] for field in fields) for row in summary} == set(history), "Summary keys mismatch")
    for row in summary:
        key = tuple(row[field] for field in fields)
        timing = history[key]
        brute = history[(*key[:3], "brute", "0")].mean
        grid = history[(*key[:3], "grid", "0")].mean
        expected = {
            "mean_ns_median": timing.mean,
            "mean_ns_min": timing.low,
            "mean_ns_max": timing.high,
            "p95_ns_median": timing.p95,
            "ticks_per_second_from_median": 1e9 / timing.mean,
            "speedup_vs_brute": brute / timing.mean,
            "speedup_vs_grid": grid / timing.mean,
        }
        if row["backend"] == "parallel":
            expected["efficiency"] = grid / timing.mean / int(row["workers"])
        require(row["trials"] == "5" and all(
            math.isclose(float(row[column]), value, rel_tol=1e-10, abs_tol=0.00001)
            for column, value in expected.items()
        ), ("archived summary mismatch", key))
    normal_profile = profile_by_key["normal", "0", "128", "brute", "0"][0]
    return history, spot, normal_profile


class Figure:
    def __init__(self, title, source, note):
        self.parts = [
            '<svg xmlns="http://www.w3.org/2000/svg" width="1000" height="530" viewBox="0 0 1000 530" role="img">',
            f"<title>{escape(title)}</title>",
            f"<desc>{escape(source + '. ' + note)}</desc>",
            '<rect width="1000" height="530" fill="white"/>',
            '<g font-family="system-ui, sans-serif" fill="#142635">',
        ]
        self.text(36, 42, title, size=26)
        self.text(36, 67, source, size=13)
        self.text(36, 508, note, size=13)

    def text(self, x, y, content, size=14, anchor="start"):
        self.parts.append(f'<text x="{x:.2f}" y="{y:.2f}" font-size="{size}" '
                          f'text-anchor="{anchor}">{escape(str(content))}</text>')

    def line(self, x1, y1, x2, y2, color, width=1):
        self.parts.append(f'<line x1="{x1:.2f}" y1="{y1:.2f}" x2="{x2:.2f}" y2="{y2:.2f}" '
                          f'stroke="{color}" stroke-width="{width}"/>')

    def rect(self, x, y, width, height, color):
        self.parts.append(f'<rect x="{x:.2f}" y="{y:.2f}" width="{width:.2f}" height="{height:.2f}" fill="{color}"/>')

    def dot(self, x, y, color, radius=4):
        self.parts.append(f'<circle cx="{x:.2f}" cy="{y:.2f}" r="{radius}" fill="{color}"/>')

    def legend(self, labels):
        for i, label in enumerate(labels):
            x = 100 + i * 212
            self.rect(x, 84, 14, 10, COLORS[i])
            self.text(x + 20, 94, label, size=13)

    def save(self, folder, filename):
        (folder / f"{filename}.svg").write_text("\n".join((*self.parts, "</g>", "</svg>", "")), encoding="utf-8")


def vertical_axes(figure, labels, ticks, unit, transform):
    left, right, top, bottom = 108, 962, 133, 421
    lower, upper = transform(ticks[0]), transform(ticks[-1])

    def y(value):
        return bottom - (transform(value) - lower) * (bottom - top) / (upper - lower)

    width = (right - left) / len(labels)
    centers = [left + width * (i + 0.5) for i in range(len(labels))]
    figure.text(left, 119, unit)
    for value in ticks:
        figure.line(left, y(value), right, y(value), "#d4dde4")
        figure.text(left - 12, y(value) + 5, f"{value:g}", anchor="end")
    figure.line(left, top, left, bottom, "#718291")
    for x, label in zip(centers, labels):
        figure.text(x, bottom + 22, label, anchor="middle")
    return centers, y, bottom


def lines(figure, labels, series, ticks, unit, transform=float):
    figure.legend([name for name, _ in series])
    centers, y, _ = vertical_axes(figure, labels, ticks, unit, transform)
    for i, (_, values) in enumerate(series):
        points = [(x, y(value)) for x, value in zip(centers, values)]
        for start, end in zip(points, points[1:]):
            figure.line(*start, *end, COLORS[i], 2.5)
        for point in points:
            figure.dot(*point, COLORS[i])


def bars(figure, labels, series, ticks, unit):
    figure.legend([name for name, _ in series])
    centers, y, bottom = vertical_axes(figure, labels, ticks, unit, float)
    width = min(54, 540 / (len(labels) * len(series)))
    for i, (_, values) in enumerate(series):
        for center, value in zip(centers, values):
            x = center + (i - (len(series) - 1) / 2) * (width + 9)
            if isinstance(value, Timing):
                mean, p95 = value.mean / 1000, value.p95 / 1000
                low, high = value.low / 1000, value.high / 1000
                figure.rect(x - width / 2, y(mean), width, bottom - y(mean), COLORS[i])
                figure.line(x, y(low), x, y(high), "#142635")
                figure.line(x - 5, y(low), x + 5, y(low), "#142635")
                figure.line(x - 5, y(high), x + 5, y(high), "#142635")
                figure.dot(x, y(p95), "#142635")
            else:
                figure.rect(x - width / 2, y(value), width, bottom - y(value), COLORS[i])
                figure.text(x, y(value) - 6, f"{value:.1f}", size=12, anchor="middle")


def figures(folder, history, spot, profile):
    folder.mkdir(parents=True, exist_ok=True)

    def historical(distribution, count, backend, workers):
        return history[distribution, str(count), "128", backend, str(workers)]

    method = "Five timing trials per setting; median of trial means; seed 42, grid width 128."
    counts = (25, 50, 100, 500, 1000, 2000, 5000)
    backends = (("V0 Brute", "brute", 0), ("V1 Grid", "grid", 0),
                ("V2 Parallel / 4", "parallel", 4), ("V2 Parallel / 8", "parallel", 8))
    tick = Figure("Population vs. simulation tick time", HISTORY,
                  method + " Uniform synthetic workload; x-axis lists initial population.")
    lines(tick, counts, [(label, [historical("uniform", n, backend, w).mean / 1e6 for n in counts])
                         for label, backend, w in backends],
          (0.01, 0.1, 1, 10, 100, 1000), "Median mean tick time (ms, log scale)", math.log10)
    tick.save(folder, "population-tick")

    speed = Figure("Population vs. speedup relative to Brute", HISTORY,
                   method + " Same uniform workloads; 1× is parity, not a frame-rate metric.")
    lines(speed, counts, [(label, [historical("uniform", n, "brute", 0).mean /
                                    historical("uniform", n, backend, w).mean for n in counts])
                          for label, backend, w in backends],
          (0, 1, 5, 10, 15, 20, 25), "V0 / backend (×)")
    speed.save(folder, "population-speedup")

    spread = Figure("Spatial distribution: 100 initial agents", HISTORY,
                    method + " All four are synthetic scenarios, including carcass contention.")
    shapes = ("uniform", "clustered", "dense", "carcasses")
    bars(spread, ("Uniform", "Clustered", "Dense / one cell", "Carcass pressure"),
         [(label, [historical(shape, 100, backend, w).mean / 1000 for shape in shapes])
          for label, backend, w in backends],
         (0, 200, 400, 600, 800), "Median mean tick time (µs)")
    spread.save(folder, "spatial-distribution")

    scaling = Figure("Worker scaling relative to sequential Grid", HISTORY,
                     method + " Worker counts exclude the main thread; below 1× is slower.")
    worker_cases = (("Official start (48)", "normal", 0), ("Uniform 100", "uniform", 100),
                    ("Uniform 500", "uniform", 500), ("Uniform 5,000", "uniform", 5000))
    workers = (1, 2, 4, 8)
    lines(scaling, workers, [(label, [historical(shape, n, "grid", 0).mean /
                                     historical(shape, n, "parallel", w).mean for w in workers])
                             for label, shape, n in worker_cases],
          (0, 1, 2, 3, 4, 5), "V1 / V2 (×), x-axis = background workers")
    scaling.save(folder, "worker-scaling")

    breakdown = Figure("Profile: Brute, official start (48 → 67)", HISTORY,
                       "One independent instrumented trial, 180 measured ticks; not used for timing medians.")
    phases = [(label, int(profile[field])) for label, field in (
        ("Threat / prey", "threat_ns"), ("Boids", "boids_ns"), ("Forage search", "forage_ns"),
        ("Movement", "movement_ns"), ("Combat", "combat_ns"), ("Plankton", "plankton_ns"),
        ("Carcasses", "carcass_ns"), ("Population", "population_ns"), ("Other", "other_ns"))]
    steering = int(profile["steering_ns"]) - sum(ns for _, ns in phases[:3])
    require(steering >= 0, "Steering subtotals exceed the measured phase")
    phases.insert(3, ("Other steering", steering))
    breakdown.text(220, 110, "Instrumented µs per simulation tick")
    for i, (label, ns) in enumerate(phases):
        y = 138 + i * 33
        value = ns / int(profile["measured_ticks"]) / 1000
        breakdown.text(204, y + 14, label, anchor="end")
        breakdown.rect(220, y, value * 8.5, 19, COLORS[1])
        breakdown.text(229 + value * 8.5, y + 14, f"{value:.2f}")
    breakdown.save(folder, "profiling-breakdown")

    actual = Figure(
        "Actual starting world: headless backend comparison",
        "Left: archival GCC 11.4 (1f8bc41). Center & right: Phase 5 spot check, GCC 13.3 (1ae626d / cb16939).",
        "Bars: median of trial means; whiskers: min–max trial means; dots: median of trial P95. Units: µs.",
    )
    bars(actual, ("Phase 4 archive (180 ticks)", "Phase 4 spot (300 ticks)", "Phase 5 spot (300 ticks)"),
         [(label, [historical("normal", 0, backend, w),
                   spot["phase4", "normal", "0", "128", backend, str(w)],
                   spot["phase5", "normal", "0", "128", backend, str(w)]])
          for label, backend, w in backends[:3]],
         (0, 100, 200, 300, 400), "Simulation tick time (µs), seed 42")
    actual.text(108, 470, "48 initial fish. Host: Xeon E5-2660 v2, 8-vCPU x86-64 KVM. No rendering or FPS.", size=13)
    actual.save(folder, "gameplay-backends")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    figures(args.output, *load_evidence())
    print("Verified 790 Phase 4 timing trials, 158 profiles and 158 summaries, 90 Phase 5 trials; rendered 6 SVGs.")


if __name__ == "__main__":
    main()
