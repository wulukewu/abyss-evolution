"""Require identical Grid traces across all four CI toolchains."""

import hashlib
import sys
from itertools import zip_longest
from pathlib import Path

PLATFORMS = ("linux-glibc", "linux-musl", "macos-arm64", "windows-x64")

directory = Path(sys.argv[1])
print("| Seed | Victory tick | Recorded ticks | Trace SHA-256 (LF) |")
print("| --- | ---: | ---: | --- |")

for seed in (20261130, 73):
    # Windows stdout uses CRLF. Compare records independently of the line endings.
    traces = {
        platform: (directory / f"trace-{platform}" / f"{seed}.trace").read_text(encoding="utf-8").splitlines()
        for platform in PLATFORMS
    }
    baseline = traces["linux-glibc"]
    for platform in PLATFORMS[1:]:
        for line, (expected, actual) in enumerate(zip_longest(baseline, traces[platform]), 1):
            if actual != expected:
                sys.exit(f"Seed {seed}, {platform}, line {line}: expected {expected!r}, got {actual!r}")

    victory = [line for line in baseline if line.startswith(f"seed={seed} victory_tick=")]
    if len(victory) != 1:
        sys.exit(f"Seed {seed}: expected exactly one victory record")
    victory_tick = int(victory[0].split("=")[-1])
    ticks = [int(line.split()[1].split("=")[-1]) for line in baseline if line.startswith(f"seed={seed} tick=")]
    if ticks != list(range(victory_tick + 241)):
        sys.exit(f"Seed {seed}: expected every tick from 0 through {victory_tick + 240}")
    digest = hashlib.sha256(("\n".join(baseline) + "\n").encode("utf-8")).hexdigest()
    print(f"| {seed} | {victory_tick} | {len(ticks)} | `{digest}` |")
