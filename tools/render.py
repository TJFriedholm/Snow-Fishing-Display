"""Show what the display would draw, using the firmware's own layout code.

    python tools/render.py display.json out-folder
"""

import subprocess
import sys
from pathlib import Path

from PIL import Image

host = Path(__file__).parents[1] / "firmware" / "host"
report, out = Path(sys.argv[1]).resolve(), Path(sys.argv[2]).resolve()
out.mkdir(parents=True, exist_ok=True)
subprocess.run(["make", "-s", "-C", host, "build/render"], check=True)
for screen in ("snow", "fishing", "settings"):
    raw = out / f"{screen}.pbm"
    subprocess.run([host / "build" / "render", screen, report, raw], check=True)
    Image.open(raw).save(out / f"{screen}.png")
    raw.unlink()
