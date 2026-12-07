#!/usr/bin/env python3
"""Measure Lullaby on the benchmark scenes, optionally against another build.

    bench/run.py --build build/output/Release --json result.json
    bench/run.py --build new/ --baseline old/ --markdown table.md

A build is a folder that holds bin/lullaby-render and bin/lullaby-bench, or two
launcher scripts with those names. With a baseline, both builds take turns on
the same machine, so differences between machines do not count. Exits with 1
when a measure got more than 10% worse.
"""
import argparse
import json
import os
import re
import statistics
import subprocess
import sys
import tempfile
from pathlib import Path

import make_scenes

REPO = Path(__file__).resolve().parent.parent
LIMIT = 0.10
# Below this difference timer and scheduler noise dominates.
NOISE_MS = 3.0
WORK_AREA_WIDTH = 960
MEASURES = {"open_ms": "Open", "render_ms": "Final frame", "viewport_ms": "Work area"}

# name -> (file, or None when synthetic; frames in the final render; work area frames)
SCENES = {
    "sita": (REPO / "bench/scenes/sita/sita.sif", 12, 12),
    "walk": (REPO / "synfig-core/examples/walk/walk.sif", 24, 7),
    "pirates": (REPO / "synfig-core/examples/pirates.sif", 1, 3),
    "cutout-200": (None, 48, 60),
    "images-4k": (None, 4, 60),
    "blurs": (None, 4, 20),
}


def find_program(build, name):
    for folder in (build / "bin", build):
        for suffix in ("", ".exe"):
            path = folder / (name + suffix)
            if path.is_file():
                return str(path.resolve())
    sys.exit(f"{name} not found in {build}")


def call(*command):
    # LANGUAGE/LC_ALL: the output is parsed, so it must not be translated.
    env = {**os.environ, "LC_ALL": "C", "LANGUAGE": "C"}
    result = subprocess.run([str(part) for part in command], env=env, capture_output=True,
                            encoding="utf-8", errors="replace", check=False)
    if result.returncode:
        sys.exit(f"Failed: {' '.join(map(str, command))}\n{result.stdout}{result.stderr}")
    return result.stdout


def measure(build, scene, frames, work_area_frames):
    """Run one scene once and return its three measures in milliseconds."""
    output = call(find_program(build, "lullaby-bench"), scene, WORK_AREA_WIDTH, work_area_frames)
    values = json.loads(next(line for line in output.splitlines() if line.startswith('{"open_ms"')))
    # Frames start at 0, so N frames end at N-1. The null target writes nothing,
    # but the renderer insists on an output name in a writable folder.
    output = call(find_program(build, "lullaby-render"), "-i", scene, "-t", "null",
                  "-o", Path(tempfile.gettempdir()) / "lullaby-bench.null",
                  "--begin-time", "0f", "--end-time", f"{frames - 1}f", "--benchmarks")
    total = re.search(r"Average time per render: ([\d.e+]+) ms", output)
    if not total:
        sys.exit(f"No benchmark line from lullaby-render:\n{output}")
    values["render_ms"] = float(total.group(1)) / frames
    return values


def median(runs):
    return {key: round(statistics.median(run[key] for run in runs), 2) for key in MEASURES}


def worse(old, new):
    """Names of the measures that regressed."""
    return [key for key in MEASURES
            if new[key] > old[key] * (1 + LIMIT) and new[key] - old[key] > NOISE_MS]


def benchmark(builds, scene, frames, work_area_frames, runs):
    """Median of each build; a suspected regression is measured again to confirm it."""
    samples = [[] for _ in builds]

    def rounds(count):
        for number in range(count):
            # Swap the order so that neither build always runs first.
            order = list(zip(builds, samples))
            for build, sample in order[::-1] if number % 2 else order:
                sample.append(measure(build, scene, frames, work_area_frames))

    rounds(runs)
    if len(builds) == 2 and worse(median(samples[0]), median(samples[1])):
        rounds(runs + 1)
    return [median(sample) for sample in samples]


def table(new, old=None):
    """Markdown table; returns (text, list of regressions)."""
    lines = ["| Scene | " + " | ".join(f"{title} (ms)" for title in MEASURES.values()) + " |",
             "| --- |" + " ---: |" * len(MEASURES)]
    regressions = []
    for name, values in new.items():
        cells = []
        bad = worse(old[name], values) if old else []
        for key, title in MEASURES.items():
            if not old:
                cells.append(f"{values[key]:.1f}")
                continue
            change = (values[key] / old[name][key] - 1) * 100 if old[name][key] else 0
            mark = " ❌" if key in bad else ""
            cells.append(f"{old[name][key]:.1f} → {values[key]:.1f} ({change:+.0f}%){mark}")
            if key in bad:
                regressions.append(f"{name}: {title} {change:+.0f}%")
        lines.append(f"| {name} | " + " | ".join(cells) + " |")
    return "\n".join(lines) + "\n", regressions


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--build", type=Path, required=True)
    parser.add_argument("--baseline", type=Path)
    parser.add_argument("--runs", type=int, default=3)
    parser.add_argument("--scene", action="append", choices=SCENES, help="only this scene (repeatable)")
    parser.add_argument("--json", type=Path, help="write the results here")
    parser.add_argument("--markdown", type=Path, help="write the table here")
    args = parser.parse_args()

    builds = [args.baseline, args.build] if args.baseline else [args.build]
    results = [{} for _ in builds]
    with tempfile.TemporaryDirectory() as folder:
        make_scenes.make(folder)
        for name in args.scene or SCENES:
            path, frames, work_area_frames = SCENES[name]
            path = path or Path(folder) / f"{name}.sif"
            print(f"Measuring {name}", file=sys.stderr, flush=True)
            for result, values in zip(results, benchmark(builds, path, frames, work_area_frames, args.runs)):
                result[name] = values

    text, regressions = table(results[-1], results[0] if args.baseline else None)
    print(text)
    if args.markdown:
        args.markdown.write_text(text, encoding="utf-8")
    if args.json:
        data = {"build": results[-1], **({"baseline": results[0]} if args.baseline else {})}
        args.json.write_text(json.dumps(data, indent=2) + "\n", encoding="utf-8")
    if regressions:
        sys.exit("More than 10% slower: " + "; ".join(regressions))


if __name__ == "__main__":
    main()
