"""Turns the fetched pieces into display.json. No network access in here."""

import json
from datetime import datetime, timedelta
from pathlib import Path
from statistics import fmean, median
from zoneinfo import ZoneInfo

from .places import RESORTS, RIVERS, Resort, River
from .sources import DAY, HOUR

VERSION = 1  # must match kSchemaVersion in firmware/lib/core/src/model.h
DENVER = ZoneInfo("America/Denver")
MEDIANS = json.loads((Path(__file__).parents[1] / "data" / "medians.json").read_text())

FLOW_TOO_OLD = 6 * HOUR
RELEASE_CHANGE_PCT = 15  # a guess; tune once we have watched it for a season


def total(intervals: list, start: float, end: float) -> float | None:
    """Sum over a time window, splitting intervals that straddle its edges.
    None unless the data covers nearly all of the window."""
    amount = covered = 0.0
    for begin, finish, value in intervals:
        overlap = min(end, finish) - max(start, begin)
        if overlap > 0:
            amount += value * overlap / (finish - begin)
            covered += overlap
    return amount if covered >= 0.9 * (end - start) else None


def values_during(intervals: list, start: float, end: float) -> list[float]:
    return [v for begin, finish, v in intervals if begin < end and finish > start]


def near(series: list, when: float, tolerance: float) -> float | None:
    """The reading closest to a time, if one is close enough."""
    if not series:
        return None
    point = min(series, key=lambda p: abs(p[0] - when))
    return point[1] if abs(point[0] - when) <= tolerance else None


def mean_during(series: list, start: float, end: float) -> float | None:
    values = [v for t, v in series if start < t <= end]
    return fmean(values) if values else None


def tidy(value: float | None, digits: int = 0) -> float | None:
    if value is None:
        return None
    return round(value, digits) if digits else round(value)


def flow_digits(value: float | None) -> float | None:
    return tidy(value, 1 if value is not None and value < 10 else 0)


def snow_range(forecasts: list[list], start: float, end: float) -> list | None:
    """Lowest and highest forecast total. With one source, both are the same."""
    totals = [t for f in forecasts if (t := total(f, start, end)) is not None]
    return [round(min(totals), 1), round(max(totals), 1)] if totals else None


def resort_report(resort: Resort, index: int, pieces: dict, now: int) -> dict:
    depths = pieces.get("nohrsc") or {}
    main = depths.get(resort.main.id) or []
    at, depth = main[-1] if main else (None, None)
    day_ago = near(main, at - DAY, 3 * HOUR) if main else None
    temp_at, temp = (pieces.get("snotel") or {}).get(resort.snotel, (None, None))

    nws = pieces.get(f"nws:{resort.name}") or {}
    open_meteo = pieces.get("open-meteo")
    forecasts = [nws.get("snow_in", []), open_meteo[index] if open_meteo else []]

    midnight = datetime.fromtimestamp(now, DENVER).replace(hour=0, minute=0, second=0, microsecond=0)
    days = []
    for i in range(5):
        # Adding days to a zoned datetime keeps local midnight across clock changes.
        begin, end = midnight + timedelta(days=i), midnight + timedelta(days=i + 1)
        days.append({
            "label": f"{begin:%a}",
            "snow_in": snow_range(forecasts, max(now, begin.timestamp()), end.timestamp()),  # today = what is left
        })

    second = None
    if resort.second:
        readings = depths.get(resort.second.id) or []
        second = {
            "station": resort.second.name, "elevation_ft": resort.second.elevation_ft,
            "depth_in": tidy(readings[-1][1], 1) if readings and readings[-1][0] > now - DAY else None,
        }
    return {
        "name": resort.name, "station": resort.main.name, "elevation_ft": resort.main.elevation_ft,
        "depth_in": tidy(depth, 1), "depth_at": at,
        "depth_change_24h_in": tidy(depth - day_ago, 1) if day_ago is not None else None,
        "second": second,
        "temp_f": tidy(temp, 1), "temp_at": temp_at, "temp_station": resort.snotel_name,
        "next24_in": snow_range(forecasts, now, now + DAY),
        "next72_in": snow_range(forecasts, now, now + 3 * DAY),
        "gust_mph": tidy(max(values_during(nws.get("gust_mph", []), now, now + DAY), default=None)),
        "days": days,
    }


def river_report(river: River, pieces: dict, now: int) -> dict:
    gauge = pieces.get(f"nwps:{river.nwps}") or {}
    forecast = gauge.get("forecast", [])
    # NOAA republishes the USGS gauges. USGS is the original, but its history has
    # gaps (on 2026-12-31 it served only 22 hours for the Weber), so use both.
    usgs = pieces.get(f"usgs:{river.usgs}") or []
    observed = sorted({t: v for t, v in [*gauge.get("observed", []), *usgs]}.items())

    at, flow = observed[-1] if observed else (None, None)
    is_forecast = False
    if at is None or now - at > FLOW_TOO_OLD:
        predicted = near(forecast, now, HOUR)
        if predicted is not None:
            at, flow, is_forecast = now, predicted, True

    def change(seconds: int) -> int | None:
        before = near(observed, at - seconds, 2 * HOUR) if at else None
        return round((flow - before) / before * 100) if before else None

    change_24h = change(DAY)
    temp_at, water = pieces.get(f"usgs-temp:{river.temp_usgs}") or (None, None)
    if temp_at is None or now - temp_at > FLOW_TOO_OLD:
        water = None
    air = values_during((pieces.get(f"nws:{river.name}") or {}).get("temp_f", []), now, now + DAY)
    second = None
    if river.second_usgs:
        series = pieces.get(f"usgs:{river.second_usgs}") or []
        fresh = series and now - series[-1][0] <= FLOW_TOO_OLD
        second = {"place": river.second_place, "flow_cfs": flow_digits(series[-1][1]) if fresh else None}

    return {
        "name": river.name, "place": river.place,
        "flow_cfs": flow_digits(flow), "flow_at": at, "flow_is_forecast": is_forecast,
        "change_24h_pct": change_24h, "change_7d_pct": change(7 * DAY),
        "median_cfs": MEDIANS.get(river.usgs, {}).get(f"{datetime.fromtimestamp(now, DENVER):%m-%d}"),
        "release_changed": river.dam_release and abs(change_24h or 0) > RELEASE_CHANGE_PCT,
        "second": second,
        "water_temp_f": water, "water_temp_place": river.temp_place if water is not None else None,
        "air_hi_f": tidy(max(air, default=None)), "air_lo_f": tidy(min(air, default=None)),
        # 24-hour means counted back from, and forward from, now.
        "past_cfs": [flow_digits(mean_during(observed, now - (7 - i) * DAY, now - (6 - i) * DAY)) for i in range(7)],
        "forecast_cfs": [
            flow_digits(mean_during(forecast, now + i * DAY, now + (i + 1) * DAY)) for i in range(7)
        ] if forecast else [],
    }


def build(pieces: dict, now: int) -> dict:
    return {
        "version": VERSION,
        "generated_at": now,
        "snow": [resort_report(r, i, pieces, now) for i, r in enumerate(RESORTS)],
        "rivers": [river_report(r, pieces, now) for r in RIVERS],
    }


def medians_by_date(series: dict[str, float]) -> dict[str, float]:
    """{"MM-DD": usual flow} from {"YYYY-MM-DD": daily mean}, using a 7-day
    window around each date over all years."""
    by_date: dict[str, list] = {}
    for day, value in series.items():
        date = datetime.fromisoformat(day)
        for offset in range(-3, 4):
            by_date.setdefault(f"{date + timedelta(days=offset):%m-%d}", []).append(value)
    return {date: flow_digits(median(values)) for date, values in sorted(by_date.items())}
