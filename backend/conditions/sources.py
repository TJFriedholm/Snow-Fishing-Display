"""One fetch function and one parse function per data source.

Parsers take the raw response and return plain JSON-friendly data with times as
Unix seconds and US units, so they can be tested from saved responses and their
results stored in state.json.

    series    [[time, value], ...] sorted by time
    intervals [[start, end, value], ...]
"""

import re
import time
from datetime import UTC, datetime, timedelta, timezone

import httpx

HOUR = 3600
DAY = 24 * HOUR

client = httpx.Client(
    headers={"User-Agent": "home-conditions-display/1.0"}, timeout=20, follow_redirects=True
)


def get(url: str, **params) -> httpx.Response:
    """GET with two retries for timeouts and server errors, but not for refusals."""
    for attempt in range(3):
        try:
            response = client.get(url, params=params or None)
            if response.status_code < 500 or attempt == 2:
                response.raise_for_status()
                return response
        except httpx.TransportError:
            if attempt == 2:
                raise
        time.sleep(2 * (attempt + 1))
    raise AssertionError("unreachable")


def unix(text: str) -> int:
    return int(datetime.fromisoformat(text).timestamp())


# ---- NOAA snow depth files ----

NOHRSC = "https://www.nohrsc.noaa.gov/nsa/discussions_text/Central_Rockies/snowdepth"


def nohrsc_urls(now: int) -> list[str]:
    """Newest first. A file is named for the END of its 6-hour window and fills
    in as reports arrive, so start with the window that is still open."""
    window = 6 * HOUR
    newest = -(-now // window) * window
    times = [datetime.fromtimestamp(newest - i * window, UTC) for i in range(6)]
    return [f"{NOHRSC}/{t:%Y%m}/snowdepth_{t:%Y%m%d%H}_e.txt" for t in times]


def parse_nohrsc(text: str, stations: set[str]) -> dict[str, list]:
    readings: dict[str, list] = {}
    for line in text.splitlines():
        cells = line.split("|")
        # Match on id only: names repeat ("ALTA" is also in Colorado).
        if len(cells) < 9 or cells[0] not in stations or cells[8] != "in":
            continue
        when = datetime.strptime(cells[6], "%Y-%m-%d %H").replace(tzinfo=UTC)
        depth = float(cells[7])
        if 0 <= depth < 400:
            readings.setdefault(cells[0], []).append([int(when.timestamp()), depth])
    return readings


def fetch_nohrsc(now: int, stations: set[str]) -> dict[str, list]:
    merged: dict[str, dict] = {}
    for url in nohrsc_urls(now):
        try:
            text = get(url).text
        except httpx.HTTPStatusError as error:
            if error.response.status_code == 404:  # window not started, or a gap
                continue
            raise
        for station, readings in parse_nohrsc(text, stations).items():
            merged.setdefault(station, {}).update(dict(map(tuple, readings)))
    if not merged:
        raise ValueError("no known station in any snow depth file")
    return {station: sorted(map(list, r.items())) for station, r in merged.items()}


# ---- SNOTEL ----


def parse_snotel(data: list) -> dict[str, list]:
    """{station: [time, temperature F]} for the newest reading."""
    # The API reports dataTimeZone -8 for these stations: Pacific Standard Time
    # all year, not Denver time.
    zone = timezone(timedelta(hours=-8))
    latest = {}
    for station in data:
        for element in station["data"]:
            values = [v for v in element["values"] if v.get("value") is not None]
            if element["stationElement"]["elementCode"] == "TOBS" and values:
                when = datetime.strptime(values[-1]["date"], "%Y-%m-%d %H:%M").replace(tzinfo=zone)
                latest[station["stationTriplet"]] = [int(when.timestamp()), values[-1]["value"]]
    if not latest:
        raise ValueError("no temperatures")
    return latest


def fetch_snotel(now: int, triplets: list[str]) -> dict[str, list]:
    today = datetime.fromtimestamp(now, UTC)
    return parse_snotel(get(
        "https://wcc.sc.egov.usda.gov/awdbRestApi/services/v1/data",
        stationTriplets=",".join(triplets), elements="TOBS", duration="HOURLY",
        beginDate=f"{today - timedelta(days=1):%Y-%m-%d}",
        # A bare end date means its midnight, so ask for tomorrow.
        endDate=f"{today + timedelta(days=1):%Y-%m-%d}",
    ).json())


# ---- National Weather Service ----


def parse_duration(text: str) -> int:
    match = re.fullmatch(r"P(?:(\d+)D)?(?:T(?:(\d+)H)?(?:(\d+)M)?)?", text)
    if not match:
        raise ValueError(f"bad duration {text!r}")
    days, hours, minutes = (int(part or 0) for part in match.groups())
    return days * DAY + hours * HOUR + minutes * 60


def parse_nws(data: dict) -> dict[str, list]:
    def intervals(name: str, unit: str, convert) -> list:
        layer = data["properties"][name]
        if layer.get("uom") != f"wmoUnit:{unit}":
            raise ValueError(f"{name} is in {layer.get('uom')}, expected {unit}")
        result = []
        for item in layer["values"]:
            if item["value"] is not None:
                start, duration = item["validTime"].split("/")
                begin = unix(start)
                result.append([begin, begin + parse_duration(duration), round(convert(item["value"]), 2)])
        return result

    return {
        "snow_in": intervals("snowfallAmount", "mm", lambda mm: mm / 25.4),
        "gust_mph": intervals("windGust", "km_h-1", lambda kmh: kmh / 1.609344),
        "temp_f": intervals("temperature", "degC", lambda c: c * 9 / 5 + 32),
    }


def fetch_nws(lat: float, lon: float) -> dict[str, list]:
    # NWS sometimes moves its grid, so look the cell up every time.
    point = get(f"https://api.weather.gov/points/{lat},{lon}").json()
    return parse_nws(get(point["properties"]["forecastGridData"]).json())


# ---- Open-Meteo ----


def snow_ratio(temp_f: float) -> float:
    """Inches of snow per inch of water. A simple Utah-leaning guess; Open-Meteo's
    own snowfall assumes 7:1, which is far too dense for the Wasatch."""
    for limit, ratio in ((15, 16), (22, 14), (27, 12), (31, 9), (34, 5)):
        if temp_f <= limit:
            return ratio
    return 0


def parse_open_meteo(data: list | dict) -> list[list]:
    """Per location: intervals of snowfall in inches."""
    locations = data if isinstance(data, list) else [data]
    result = []
    for location in locations:
        if location["hourly_units"]["precipitation"] != "inch":
            raise ValueError("unexpected precipitation unit")
        hourly = location["hourly"]
        result.append([
            # Each value is the total for the hour BEFORE its timestamp.
            [t - HOUR, t, round(water * snow_ratio(temp), 3)]
            for t, water, temp in zip(hourly["time"], hourly["precipitation"], hourly["temperature_2m"])
            if water is not None and temp is not None
        ])
    return result


def fetch_open_meteo(points: list[tuple[float, float, int]]) -> list[list]:
    return parse_open_meteo(get(
        "https://api.open-meteo.com/v1/forecast",
        latitude=",".join(str(p[0]) for p in points),
        longitude=",".join(str(p[1]) for p in points),
        elevation=",".join(str(round(p[2] / 3.281)) for p in points),
        hourly="precipitation,temperature_2m", precipitation_unit="inch",
        temperature_unit="fahrenheit", timeformat="unixtime", forecast_days=7,
    ).json())


# ---- USGS ----

USGS = "https://api.waterdata.usgs.gov/ogcapi/v1/collections"


def parse_usgs(data: dict) -> list:
    series = {}
    for feature in data["features"]:
        p = feature["properties"]
        if p["value"] is not None:
            series[unix(p["time"])] = float(p["value"])  # values arrive as text, unsorted
    if not series:
        raise ValueError("no values")
    return sorted(map(list, series.items()))


def fetch_usgs_flow(now: int, site: str) -> list:
    start = datetime.fromtimestamp(now - 8 * DAY, UTC)
    return parse_usgs(get(
        f"{USGS}/continuous/items", f="json", monitoring_location_id=f"USGS-{site}",
        parameter_code="00060", time=f"{start:%Y-%m-%dT%H:%M:%SZ}/..", limit="5000",
        properties="time,value", skipGeometry="true",
    ).json())


def fetch_usgs_temp(site: str) -> list:
    """[time, water temperature F]"""
    when, celsius = parse_usgs(get(
        f"{USGS}/latest-continuous/items", f="json", monitoring_location_id=f"USGS-{site}",
        parameter_code="00010",
    ).json())[-1]
    return [when, round(celsius * 9 / 5 + 32, 1)]


# ---- NOAA river gauges ----


def parse_nwps(data: dict) -> dict[str, list]:
    """Observed and forecast flow in cfs."""

    def flow(block: dict) -> list:
        # Which slot holds flow differs by gauge, so go by the unit.
        for slot in ("primary", "secondary"):
            if block.get(f"{slot}Units") == "kcfs":
                return sorted(
                    [unix(p["validTime"]), round(p[slot] * 1000, 1)]
                    for p in block["data"] if p[slot] > -900  # -999 and -9999 mean missing
                )
        return []

    result = {"observed": flow(data["observed"]), "forecast": flow(data["forecast"])}
    if not any(result.values()):
        raise ValueError("no flow values")
    return result


def fetch_nwps(now: int, gauge: str) -> dict[str, list]:
    flows = parse_nwps(get(f"https://api.water.noaa.gov/nwps/v1/gauges/{gauge}/stageflow").json())
    flows["observed"] = [p for p in flows["observed"] if p[0] > now - 8 * DAY]
    return flows
