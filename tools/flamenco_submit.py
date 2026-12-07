#!/usr/bin/env python3
"""Send a scene to the Flamenco render farm. See docs/render-farm.md.

    tools/flamenco_submit.py S:/filme/cena01.sif -o S:/renders/cena01.mp4 --manager http://farm:8080

The scene, everything it uses and the output must be on the shared storage.
"""
import argparse
import json
import os
import platform
import sys
import time
import urllib.error
import urllib.request
from pathlib import Path

from render_split import Scene, parse_frames, scene_frames


def make_job(args, stamp):
    """The job as Flamenco's API expects it."""
    scene = Scene.open(args.scene)
    first, last = args.frames or scene_frames(scene)
    output = Path(os.path.abspath(args.output))
    return {
        "name": args.name or args.scene.stem,
        "type": "lullaby-render",
        "priority": args.priority,
        "submitter_platform": platform.system().lower(),
        "settings": {
            # abspath, not resolve: a mapped drive must not turn into a \\server path.
            "scene": Path(os.path.abspath(args.scene)).as_posix(),
            "output": output.as_posix(),
            "frames_dir": output.with_name(f"{output.stem}-frames-{stamp}").as_posix(),
            "first": first, "last": last, "fps": scene.fps, "chunk_size": args.chunk,
            "width": args.width, "height": args.height, "threads": args.threads,
        },
    }


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("scene", type=Path)
    parser.add_argument("-o", "--output", type=Path, required=True, help="video to write")
    parser.add_argument("--manager", default=os.environ.get("FLAMENCO_MANAGER", "http://localhost:8080"))
    parser.add_argument("--name", help="job name (default: the scene's)")
    parser.add_argument("--priority", type=int, default=50)
    parser.add_argument("--frames", type=parse_frames, help="for example 0-119 (default: the whole scene)")
    parser.add_argument("--chunk", type=int, default=24, help="frames per task (default: 24)")
    parser.add_argument("--width", type=int, default=0)
    parser.add_argument("--height", type=int, default=0)
    parser.add_argument("--threads", type=int, default=0)
    args = parser.parse_args(argv)

    try:
        job = make_job(args, time.strftime("%Y%m%d-%H%M%S"))
        frames = Path(job["settings"]["frames_dir"])
        frames.mkdir(parents=True)
        request = urllib.request.Request(args.manager.rstrip("/") + "/api/v3/jobs", json.dumps(job).encode(),
                                         {"Content-Type": "application/json"})
        try:
            with urllib.request.urlopen(request, timeout=30) as response:
                print(json.load(response)["id"])
        except OSError as error:
            frames.rmdir()
            detail = error.read().decode(errors="replace") if isinstance(error, urllib.error.HTTPError) else ""
            sys.exit(f"Flamenco did not accept the job: {error} {detail}")
    except (OSError, ValueError) as error:
        sys.exit(str(error))


if __name__ == "__main__":
    main()
