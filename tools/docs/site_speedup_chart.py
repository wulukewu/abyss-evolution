#!/usr/bin/env python3
"""Draw the site's population vs. speedup chart (docs/site/img/population-speedup.svg).

Same data and method as the Phase 4 delivery chart (benchmarks/delivery_charts.py): the uniform synthetic
workload in docs/evidence/phase-4/summary.csv, Brute's median mean tick time divided by each backend's.
This version is drawn in the site's dark palette. Usage: python3 tools/docs/site_speedup_chart.py
"""
import csv
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
SOURCE = ROOT / "docs/evidence/phase-4/summary.csv"
TARGET = ROOT / "docs/site/img/population-speedup.svg"

COUNTS = (25, 50, 100, 500, 1000, 2000, 5000)
SERIES = (  # label, backend, workers, colour, dash
    ("Brute (reference)", "brute", 0, "#80A2AA", "5 5"),
    ("Grid", "grid", 0, "#70BECC", None),
    ("Parallel, 4 workers", "parallel", 4, "#E8C480", None),
    ("Parallel, 8 workers", "parallel", 8, "#80E8C4", None),
)
W, H = 880, 440
LEFT, RIGHT, TOP, BOTTOM = 64, 24, 66, 64
Y_MAX, Y_TICKS = 25, (1, 5, 10, 15, 20, 25)
FONT = "Inter, system-ui, -apple-system, 'Segoe UI', sans-serif"


def load():
    rows = {}
    with SOURCE.open(newline="", encoding="utf-8") as stream:
        for row in csv.DictReader(stream):
            if row["distribution"] == "uniform" and row["cell_size"] == "128":
                rows[int(row["requested_agents"]), row["backend"], int(row["workers"])] = float(row["mean_ns_median"])
    return {label: [rows[n, "brute", 0] / rows[n, backend, workers] for n in COUNTS]
            for label, backend, workers, _, _ in SERIES}


def main():
    data = load()
    plot_w, plot_h = W - LEFT - RIGHT, H - TOP - BOTTOM
    x = lambda i: LEFT + plot_w * i / (len(COUNTS) - 1)
    y = lambda v: TOP + plot_h * (1 - v / Y_MAX)
    out = [f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {W} {H}" role="img" '
           f'aria-labelledby="t d" font-family="{FONT}">',
           '<title id="t">Speedup over Brute by population, Phase 4 synthetic workload</title>',
           '<desc id="d">Uniform synthetic workload, 25 to 5,000 initial creatures. Brute is the 1x line. '
           + "; ".join(f"{label}: " + ", ".join(f"{n} {v:.2f}x" for n, v in zip(COUNTS, values))
                       for label, values in data.items()) + ".</desc>",
           f'<rect width="{W}" height="{H}" rx="10" fill="#08141C"/>']
    # legend
    lx = LEFT
    for label, _, _, colour, dash in SERIES:
        stroke = f' stroke-dasharray="{dash}"' if dash else ""
        out.append(f'<line x1="{lx}" y1="30" x2="{lx + 22}" y2="30" stroke="{colour}" stroke-width="3"{stroke}/>')
        out.append(f'<text x="{lx + 30}" y="34" font-size="13" fill="#DCE8EC">{label}</text>')
        lx += 30 + 8.2 * len(label) + 34
    # grid and axes
    for v in Y_TICKS:
        out.append(f'<line x1="{LEFT}" y1="{y(v):.1f}" x2="{W - RIGHT}" y2="{y(v):.1f}" stroke="#12242C"/>')
        out.append(f'<text x="{LEFT - 10}" y="{y(v) + 4:.1f}" font-size="12" fill="#80A2AA" text-anchor="end">{v}×</text>')
    for i, n in enumerate(COUNTS):
        out.append(f'<text x="{x(i):.1f}" y="{H - BOTTOM + 22}" font-size="12" fill="#80A2AA" text-anchor="middle">{n:,}</text>')
    out.append(f'<text x="{LEFT + plot_w / 2}" y="{H - 16}" font-size="12" fill="#80A2AA" text-anchor="middle">'
               'initial creatures (categories, not to scale)</text>')
    # lines
    for label, _, _, colour, dash in SERIES:
        values = data[label]
        points = " ".join(f"{x(i):.1f},{y(v):.1f}" for i, v in enumerate(values))
        stroke = f' stroke-dasharray="{dash}"' if dash else ""
        out.append(f'<polyline points="{points}" fill="none" stroke="{colour}" stroke-width="2.6" '
                   f'stroke-linejoin="round"{stroke}/>')
        if not dash:
            out += [f'<circle cx="{x(i):.1f}" cy="{y(v):.1f}" r="3.6" fill="#08141C" stroke="{colour}" stroke-width="2"/>'
                    for i, v in enumerate(values)]
    best = data["Parallel, 8 workers"][-1]
    out.append(f'<text x="{x(len(COUNTS) - 1) - 8:.1f}" y="{y(best) - 12:.1f}" font-size="13" fill="#80E8C4" '
               f'text-anchor="end" font-weight="600">{best:.1f}×</text>')
    out.append("</svg>")
    TARGET.write_text("\n".join(out) + "\n", encoding="utf-8")
    print(TARGET, {k: [round(v, 2) for v in vs] for k, vs in data.items()})


if __name__ == "__main__":
    main()
