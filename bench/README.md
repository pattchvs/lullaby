# Benchmark

Measures every scene three times and keeps the median:

- **Open:** load the file and build the canvas.
- **Final frame:** time per frame at the scene's size, by `lullaby-render`.
- **Work area:** redraw one frame 960 px wide in Preview quality, the way the
  studio does. This decides whether scrubbing feels smooth.

## Scenes

| Scene | What it stands for |
| --- | --- |
| sita | Cut-out character with bones and linked files (CC0, Morevna Project) |
| walk | Walk cycle from the Synfig examples |
| pirates | Very large vector illustration (24 MB) from the Synfig examples |
| cutout-200 | 200 layers in 40 moving groups (synthetic) |
| images-4k | Three 4K bitmaps (synthetic) |
| blurs | Twelve groups with animated blurs (synthetic) |

This repository is public. Studio scenes that must stay private do not belong here.

## Running it

Configure with `-DENABLE_TESTS=ON`, build, then:

    python3 bench/run.py --build build/output/Release
    python3 bench/run.py --build new/output/Release --baseline old/output/Release

Use a Release build and close other programs. Run it once per sprint on Windows
and macOS too; CI only covers Linux.

## In CI

Every PR is compared with `main` on the same runner, and the table is posted as a
comment. A measure that gets more than 10% slower fails the check, after being
measured again to rule out noise. If the slowdown is explained and approved, add
the `bench-approved` label and run the job again.

The `main` build comes from the Actions cache, which GitHub drops after a week
without use. If the comment says there was nothing to compare with, run the
"Lullaby CI" workflow on `main` and then repeat the PR job.

## Known slow spots (for T2.1)

- Each blur stacked directly on another doubles the redraw time: 2 blurs take
  19 ms, 4 take 104 ms, 8 take 1.8 s, and 12 run out of memory.
- A 4K PNG takes about 2 s to load.
