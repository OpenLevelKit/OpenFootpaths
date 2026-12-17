"""Check Landscape and mesh wear, grass response and restoration from a fixed camera."""

from pathlib import Path
import re
import sys
from PIL import Image, ImageChops, ImageStat


def require(condition, message):
    if not condition:
        raise SystemExit(message)


def frame(name):
    with Image.open(root / (name + ".png")) as image:
        require(image.size == (1920, 1080), "Expected 1080p")
        return image.convert("RGB")


def change(a, b, rect):
    stat = ImageStat.Stat(ImageChops.difference(a.crop(rect), b.crop(rect)))
    return sum(stat.mean) / 3


root = Path(sys.argv[1])
trace = (root / "game.log").read_text(errors="replace")
surface = "ground mesh" if sys.argv[2:] == ["Portable"] else "Landscape"
require("TrailLab bound " + surface in trace, "No live " + surface + " binding")
require(not re.search(r"Log\w+: (Error|Fatal):|Failed to compile Material|Ensure condition failed", trace),
        "Check the private engine log")
fork, north, south, clear, restored = map(frame, ("Fork", "North", "South", "Regrown", "Restored"))
upper = (450, 240, 1470, 480)
lower = (450, 600, 1470, 870)
screen = (0, 0, 1920, 1080)
require(min(ImageStat.Stat(fork).stddev) > 9, "Missing detail or invalid exposure")
require(change(fork, clear, upper) > 4, "Missing upper trail")
require(change(north, fork, upper) > .7, "Missing route preview")
require(change(south, clear, lower) > 4, "Missing lower trail")
require(change(fork, restored, screen) < 2, "Restore did not reproduce the original fork")
require(change(fork, frame("Controls"), (0, 990, 1920, 1080)) > 10, "Missing controls")
print(f"Verified six {surface} frames with wear, route selection, regrowth and restore.")
