"""Times as text ("2s 12f") and as seconds."""
import re

# Synfig treats times closer than this as equal.
EPSILON = 0.0005
# What Synfig uses for "start of time" and "end of time".
BEGIN, END = -32767.0 * 512.0, 32767.0 * 512.0


def parse_time(text, fps):
    """Seconds for a time written by Synfig: "1.5s", "2s 12f", "1m 3s", "SOT"."""
    text = text.strip().lower()
    if text in ("sot", "bot"):
        return BEGIN
    if text == "eot":
        return END
    clock = re.fullmatch(r"(\d+):(\d+):(\d+)(?:\.([\d.]+))?", text)
    if clock:
        hours, minutes, seconds, frames = clock.groups()
        return int(hours) * 3600 + int(minutes) * 60 + int(seconds) + float(frames or 0) / fps
    if not re.fullmatch(r"(\s*[-+]?[\d.]+(e[-+]?\d+)?\s*[hmsf]?)+", text):
        raise ValueError(f"Not a time: {text!r}")
    # A number without a unit counts frames.
    units = {"h": 3600, "m": 60, "s": 1, "f": 1 / fps, "": 1 / fps}
    parts = re.findall(r"([-+]?[\d.]+(?:e[-+]?\d+)?)\s*([hmsf]?)", text)
    return sum(float(amount) * units[unit] for amount, unit in parts)


def format_time(seconds):
    """Text for a time in seconds, with Synfig's eight decimals."""
    if seconds <= BEGIN:
        return "SOT"
    if seconds >= END:
        return "EOT"
    text = f"{seconds:.8f}".rstrip("0").rstrip(".")
    return ("0" if text == "-0" else text) + "s"
