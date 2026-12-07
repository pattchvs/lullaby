#!/usr/bin/env python3
"""Render a scene in blocks of frames, several at a time, and join them into a video.

    tools/render_split.py shot.sif -o shot.mp4
    tools/render_split.py shot.sif -o shot.mp4 --jobs 4 --chunk 48 --frames 0-119

The commands here are the same ones flamenco/lullaby-render.js sends to the farm.
Change both together; tools/test_render.py compares them.
"""
import argparse
import os
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "plugins/lib"))
from lullaby_sif import Scene  # noqa: E402

PNG_END = b"IEND\xaeB`\x82"


def parse_frames(text):
    """(first, last) from "10-20" or "10"."""
    first, _, last = text.partition("-")
    first, last = int(first), int(last or first)
    if last < first:
        raise ValueError("The last frame comes before the first one")
    return first, last


def scene_frames(scene):
    return scene.frame(scene.begin), scene.frame(scene.end)


def chunks(first, last, size):
    """Blocks of at most `size` frames as (first, last)."""
    return [(start, min(start + size - 1, last)) for start in range(first, last + 1, size)]


def chunk_args(scene, folder, first, last, width=0, height=0, threads=0):
    """lullaby-render arguments for one block.

    -t png matters: by default another PNG writer may be picked, which numbers
    every block from zero. A block of one frame gets no number, so add it here.
    """
    name = "frame.png" if last > first else f"frame.{first:04d}.png"
    args = [str(scene), "-t", "png", "-o", f"{folder}/{name}", "--sequence-separator", ".",
            "--begin-time", f"{first}f", "--end-time", f"{last}f"]
    for option, value in (("--width", width), ("--height", height), ("--threads", threads)):
        if value:
            args += [option, str(value)]
    return args


def sound_args(scene, folder, last, fps):
    """lullaby-render arguments for the sound.

    Only its video target mixes sound, so make a tiny video at one frame per second.
    """
    return [str(scene), "-t", "ffmpeg", "-o", f"{folder}/sound.mkv", "--video-codec", "mpeg4",
            "--video-bitrate", "100", "--width", "32", "--height", "18", "--fps", "1",
            "--begin-time", "0s", "--end-time", f"{int(last / fps) + 1}s"]


def video_args(folder, output, first, last, fps):
    """ffmpeg arguments that join the frames and the sound.

    Transparent areas become black, the size is made even for H.264, and the
    colors are converted and tagged as BT.709 so that every player agrees.
    """
    count = last - first + 1
    return ["-v", "error", "-y", "-framerate", f"{fps:g}", "-start_number", str(first), "-i", f"{folder}/frame.%04d.png",
            "-ss", f"{first / fps:.6f}", "-i", f"{folder}/sound.mkv", "-map", "0:v", "-map", "1:a?",
            "-vf", "format=gbrap,premultiply=inplace=1,pad=ceil(iw/2)*2:ceil(ih/2)*2,"
                   "scale=out_color_matrix=bt709:out_range=tv,format=yuv420p",
            "-c:v", "libx264", "-crf", "16", "-colorspace", "bt709", "-color_primaries", "bt709",
            "-color_trc", "bt709", "-c:a", "aac", "-b:a", "256k", "-frames:v", str(count),
            "-t", f"{count / fps:.6f}", str(output)]


def run(*command):
    result = subprocess.run([str(part) for part in command], stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                            encoding="utf-8", errors="replace", check=False)
    if result.returncode:
        raise RuntimeError(f"Failed: {' '.join(map(str, command))}\n{result.stdout[-3000:]}")
    return result.stdout


def check_frames(folder, first, last, log=""):
    """lullaby-render can report success without writing anything, so look at the files."""
    for frame in range(first, last + 1):
        path = Path(folder) / f"frame.{frame:04d}.png"
        if not path.is_file() or not path.read_bytes().endswith(PNG_END):
            raise RuntimeError(f"Frame {frame} was not rendered\n{log[-3000:]}")


def render(args, folder):
    scene = Scene.open(args.scene)
    first, last = args.frames or scene_frames(scene)
    if first < 0:
        raise ValueError("Scenes that start before frame 0 are not supported")

    def block(limits):
        log = run(args.renderer, *chunk_args(args.scene, folder, *limits, args.width, args.height, args.threads))
        check_frames(folder, *limits, log)
        print(f"Frames {limits[0]}-{limits[1]} done", flush=True)

    with ThreadPoolExecutor(args.jobs) as pool:
        for future in [pool.submit(block, limits) for limits in chunks(first, last, args.chunk)]:
            try:
                future.result()
            except RuntimeError:
                pool.shutdown(wait=False, cancel_futures=True)
                raise
    run(args.renderer, *sound_args(args.scene, folder, last, scene.fps))
    run(args.ffmpeg, *video_args(folder, args.output, first, last, scene.fps))


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("scene", type=Path)
    parser.add_argument("-o", "--output", type=Path, required=True, help="video to write, usually .mp4")
    parser.add_argument("--frames", type=parse_frames, help="for example 0-119 (default: the whole scene)")
    parser.add_argument("--chunk", type=int, default=24, help="frames per block (default: 24)")
    parser.add_argument("--jobs", type=int, default=2, help="blocks at the same time; each one loads the scene")
    parser.add_argument("--threads", type=int, default=0, help="threads per block (default: automatic)")
    parser.add_argument("--width", type=int, default=0)
    parser.add_argument("--height", type=int, default=0)
    parser.add_argument("--keep-frames", type=Path, metavar="FOLDER", help="keep the PNG frames in this empty folder")
    parser.add_argument("--renderer", default=os.environ.get("LULLABY_RENDER", "lullaby-render"))
    parser.add_argument("--ffmpeg", default="ffmpeg")
    args = parser.parse_args(argv)
    if args.chunk < 1 or args.jobs < 1:
        parser.error("--chunk and --jobs must be at least 1")
    try:
        if args.keep_frames:
            args.keep_frames.mkdir(parents=True, exist_ok=True)
            if any(args.keep_frames.iterdir()):
                parser.error(f"{args.keep_frames} is not empty")
            render(args, args.keep_frames)
        else:
            with tempfile.TemporaryDirectory(prefix="lullaby-frames-") as folder:
                render(args, folder)
    except (OSError, RuntimeError, ValueError) as error:
        sys.exit(str(error))
    print(args.output)


if __name__ == "__main__":
    main()
