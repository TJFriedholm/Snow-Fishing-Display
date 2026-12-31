import json
from datetime import UTC, datetime
from pathlib import Path

import httpx
import pytest

from conditions import sources

FIXTURES = Path(__file__).parent / "fixtures"


def load(name):
    text = (FIXTURES / name).read_text()
    return json.loads(text) if name.endswith("json") else text


def utc(*parts):
    return int(datetime(*parts, tzinfo=UTC).timestamp())


def test_nohrsc_reads_known_stations_by_id():
    result = sources.parse_nohrsc(load("nohrsc_20261231_18.txt"), {"CLN", "SBBWK_MADIS"})
    assert result == {
        "CLN": [[utc(2026, 12, 31, 13), 58.0]],
        "SBBWK_MADIS": [[utc(2026, 12, 31, 14), 27.61]],
    }


def test_nohrsc_starts_with_the_open_window_and_crosses_the_year():
    urls = sources.nohrsc_urls(utc(2026, 12, 31, 19))
    assert urls[0].endswith("/202701/snowdepth_2027010100_e.txt")
    assert urls[1].endswith("/202612/snowdepth_2026123118_e.txt")
    assert sources.nohrsc_urls(utc(2026, 12, 31, 18))[0].endswith("2026123118_e.txt")


def test_snotel_times_are_utc_minus_8():
    result = sources.parse_snotel(load("snotel.json"))
    assert result["1308:UT:SNTL"] == [utc(2026, 12, 31, 8), 31.1]


def test_nws_converts_units_and_durations():
    result = sources.parse_nws(load("nws_alta.json"))
    assert result["snow_in"][0] == [utc(2026, 12, 31, 9), utc(2026, 12, 31, 12), 0.5]
    assert result["snow_in"][1] == [utc(2026, 12, 31, 12), utc(2026, 12, 31, 18), 3.6]


def test_nws_rejects_a_changed_unit():
    data = load("nws_alta.json")
    data["properties"]["snowfallAmount"]["uom"] = "wmoUnit:cm"
    with pytest.raises(ValueError, match="cm"):
        sources.parse_nws(data)


@pytest.mark.parametrize("text,seconds", [("PT3H", 10800), ("P1D", 86400), ("P7DT16H", 662400), ("PT30M", 1800)])
def test_durations(text, seconds):
    assert sources.parse_duration(text) == seconds


def test_open_meteo_uses_our_snow_ratio():
    # Shape from the Open-Meteo docs; its quota was used up when the others were saved.
    data = {
        "hourly_units": {"precipitation": "inch", "temperature_2m": "°F"},
        "hourly": {"time": [7200, 10800, 14400], "precipitation": [0.1, 0.1, None], "temperature_2m": [20, 40, 20]},
    }
    assert sources.parse_open_meteo([data]) == [[[3600, 7200, 1.4], [7200, 10800, 0]]]


def test_usgs_values_are_text_and_unsorted():
    data = {"features": [
        {"properties": {"time": "2026-12-31T15:30:00+00:00", "value": "146"}},
        {"properties": {"time": "2026-12-31T15:15:00+00:00", "value": "145"}},
        {"properties": {"time": "2026-12-31T15:45:00+00:00", "value": None}},
    ]}
    assert sources.parse_usgs(data) == [[utc(2026, 12, 31, 15, 15), 145], [utc(2026, 12, 31, 15, 30), 146]]


@pytest.mark.parametrize("gauge,latest,cfs", [
    ("lctu1", (2026, 12, 30, 23, 59), 21),  # flow is primary; the newest rows are -9999
    ("cllu1", (2026, 12, 31, 15, 30), 30.2),  # flow is secondary
])
def test_nwps_finds_flow_and_skips_missing(gauge, latest, cfs):
    result = sources.parse_nwps(load(f"nwps_{gauge}.json"))
    assert result["observed"][-1] == [utc(*latest), cfs]
    assert len(result["forecast"]) == 48


def test_get_retries_server_errors_but_not_refusals(monkeypatch):
    calls = []

    def handler(request):
        calls.append(request.url.path)
        if request.url.path == "/refused":
            return httpx.Response(429)
        return httpx.Response(200 if len(calls) == 3 else 503)

    monkeypatch.setattr(sources, "client", httpx.Client(transport=httpx.MockTransport(handler)))
    monkeypatch.setattr(sources.time, "sleep", lambda _: None)
    assert sources.get("https://x/busy").status_code == 200
    calls.clear()
    with pytest.raises(httpx.HTTPStatusError):
        sources.get("https://x/refused")
    assert len(calls) == 1
