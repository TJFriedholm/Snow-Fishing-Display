"""python -m conditions --out public [--state old-state.json]

Writes display.json (for the device) and state.json (each source's last good
result, read back on the next run so one failing source never blanks the screen).
"""

import argparse
import json
import sys
import time
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

from . import sources
from .places import RESORTS, RIVERS
from .report import build
from .sources import DAY, HOUR


def tasks(now: int) -> dict:
    """{key: (how long an old result stays usable, fetch function)}"""
    # Old measurements stay useful because the screen shows their age; old
    # forecasts are dropped instead.
    stations = {s.id for r in RESORTS for s in (r.main, r.second) if s}
    points = [(r.lat, r.lon, r.main.elevation_ft) for r in RESORTS]
    jobs = {
        "nohrsc": (7 * DAY, lambda: sources.fetch_nohrsc(now, stations)),
        "snotel": (DAY, lambda: sources.fetch_snotel(now, [r.snotel for r in RESORTS])),
        "open-meteo": (12 * HOUR, lambda: sources.fetch_open_meteo(points)),
    }
    for place in [*RESORTS, *RIVERS]:
        jobs[f"nws:{place.name}"] = (DAY, lambda p=place: sources.fetch_nws(p.lat, p.lon))
    for river in RIVERS:
        for site in filter(None, (river.usgs, river.second_usgs)):
            jobs[f"usgs:{site}"] = (7 * DAY, lambda s=site: sources.fetch_usgs_flow(now, s))
        if river.temp_usgs:
            jobs[f"usgs-temp:{river.temp_usgs}"] = (DAY, lambda s=river.temp_usgs: sources.fetch_usgs_temp(s))
        if river.nwps:
            jobs[f"nwps:{river.nwps}"] = (DAY, lambda g=river.nwps: sources.fetch_nwps(now, g))
    return jobs


def collect(jobs: dict, old_state: dict, now: int) -> tuple[dict, int]:
    """Run every job. Returns the new state and how many jobs succeeded."""
    state, succeeded = {}, 0
    with ThreadPoolExecutor(6) as pool:
        futures = {key: pool.submit(fetch) for key, (_, fetch) in jobs.items()}
    for key, future in futures.items():
        old = old_state.get(key)
        # Any failure in one source, including a changed format, must not stop the rest.
        if error := future.exception():
            usable = old is not None and now - old["at"] <= jobs[key][0]
            if usable:
                state[key] = old
            note = f"using result from {(now - old['at']) // 60} min ago" if usable else "no usable older result"
            print(f"::warning::{key} failed ({type(error).__name__}: {str(error).splitlines()[0]}); {note}")
        else:
            state[key] = {"at": now, "data": future.result()}
            succeeded += 1
            print(f"{key}: ok")
    return state, succeeded


def load_state(path: Path | None) -> dict:
    try:
        return json.loads(path.read_text()) if path else {}
    except (OSError, ValueError):
        print("no earlier state; starting fresh")
        return {}


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--out", type=Path, required=True)
    parser.add_argument("--state", type=Path)
    args = parser.parse_args()

    now = int(time.time())
    state, succeeded = collect(tasks(now), load_state(args.state), now)
    if not succeeded:
        print("::error::every source failed; not publishing")  # the display will show its data as old
        return 1
    report = build({key: entry["data"] for key, entry in state.items()}, now)
    args.out.mkdir(parents=True, exist_ok=True)
    (args.out / "display.json").write_text(json.dumps(report, separators=(",", ":")))
    (args.out / "state.json").write_text(json.dumps(state, separators=(",", ":")))
    return 0


if __name__ == "__main__":
    sys.exit(main())
