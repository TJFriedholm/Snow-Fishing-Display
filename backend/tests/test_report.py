import json
from datetime import UTC, datetime

import pytest

from conditions import __main__ as cli
from conditions import report
from conditions.places import RESORTS, RIVERS
from conditions.report import build, medians_by_date, near, total
from conditions.sources import DAY, HOUR

NOW = int(datetime(2026, 12, 31, 15, tzinfo=UTC).timestamp())  # 8 AM in Denver
WEBER, PROVO, LCC = RIVERS


def river(place, pieces):
    return build(pieces, NOW)["rivers"][RIVERS.index(place)]


def test_total_splits_intervals_and_needs_coverage():
    intervals = [[0, 10, 10], [10, 20, 2]]
    assert total(intervals, 5, 15) == 6
    assert total(intervals, 5, 100) is None
    assert total([], 0, 10) is None


def test_near_respects_tolerance():
    assert near([[100, 1], [200, 2]], 190, 20) == 2
    assert near([[100, 1]], 190, 20) is None


def test_no_data_at_all_still_builds():
    result = json.loads(json.dumps(build({}, NOW)))
    assert result["snow"][0]["depth_in"] is None
    assert result["rivers"][2]["flow_cfs"] is None


def test_depth_change_uses_same_station_a_day_earlier():
    pieces = {"nohrsc": {"CLN": [[NOW - DAY - 2 * HOUR, 57], [NOW - HOUR, 58]]}}
    alta = build(pieces, NOW)["snow"][0]
    assert (alta["depth_in"], alta["depth_change_24h_in"]) == (58, 1)
    pieces = {"nohrsc": {"CLN": [[NOW - 12 * HOUR, 57], [NOW - HOUR, 58]]}}
    assert build(pieces, NOW)["snow"][0]["depth_change_24h_in"] is None


def test_snow_range_spans_both_forecasts_and_survives_losing_one():
    nws = {"snow_in": [[NOW, NOW + 7 * DAY, 70]], "gust_mph": [[NOW, NOW + HOUR, 40]], "temp_f": []}
    pieces = {"nws:Alta": nws, "open-meteo": [[[NOW, NOW + 7 * DAY, 35]], [], []]}
    alta = build(pieces, NOW)["snow"][0]
    assert alta["next24_in"] == [5, 10]
    assert alta["gust_mph"] == 40
    assert [d["label"] for d in alta["days"]] == ["Thu", "Fri", "Sat", "Sun", "Mon"]
    assert alta["days"][0]["snow_in"] == [3.3, 6.7]  # only the 16 hours left today
    del pieces["open-meteo"]
    assert build(pieces, NOW)["snow"][0]["next24_in"] == [10, 10]


def test_weber_history_is_filled_in_from_noaa():
    pieces = {
        "usgs:10130500": [[NOW - HOUR, 30]],
        "nwps:cllu1": {"observed": [[NOW - HOUR - DAY, 40], [NOW - HOUR, 99]], "forecast": []},
    }
    weber = river(WEBER, pieces)
    assert weber["flow_cfs"] == 30  # USGS wins where both have a value
    assert weber["change_24h_pct"] == -25


def test_old_gauge_falls_back_to_forecast():
    gauge = {"observed": [[NOW - 15 * HOUR, 21]], "forecast": [[NOW + i * HOUR, 20] for i in range(48)]}
    lcc = river(LCC, {"nwps:lctu1": gauge})
    assert (lcc["flow_cfs"], lcc["flow_is_forecast"]) == (20, True)
    gauge["observed"][0][0] = NOW - 2 * HOUR
    lcc = river(LCC, {"nwps:lctu1": gauge})
    assert (lcc["flow_cfs"], lcc["flow_is_forecast"]) == (21, False)


def test_near_zero_flow_is_a_real_reading():
    weber = river(WEBER, {"usgs:10130500": [[NOW - DAY, 0], [NOW, 0.1]]})
    assert weber["flow_cfs"] == 0.1
    assert weber["change_24h_pct"] is None  # no percent change from zero


@pytest.mark.parametrize("before,flagged", [(150, False), (190, True)])
def test_dam_release_flag(before, flagged):
    assert river(PROVO, {"usgs:10155200": [[NOW - DAY, before], [NOW, 151]]})["release_changed"] is flagged


def test_every_usgs_river_has_a_median_for_every_date():
    for place in RIVERS:
        if place.usgs:
            assert len(report.MEDIANS[place.usgs]) == 366


def test_medians_use_a_week_around_the_date():
    result = medians_by_date({"2020-01-01": 10, "2021-01-01": 20, "2022-01-02": 60})
    assert result["01-01"] == 20
    assert result["12-29"] == 15


def fail():
    raise RuntimeError("down")


def test_failed_source_uses_recent_state_only():
    old = {"a": {"at": NOW - HOUR, "data": 1}, "b": {"at": NOW - DAY, "data": 2}}
    jobs = {"a": (2 * HOUR, fail), "b": (2 * HOUR, fail), "c": (0, lambda: 3)}
    state, succeeded = cli.collect(jobs, old, NOW)
    assert state == {"a": old["a"], "c": {"at": NOW, "data": 3}}
    assert succeeded == 1


def test_nothing_is_published_when_everything_fails(monkeypatch, tmp_path):
    monkeypatch.setattr(cli, "tasks", lambda now: {"a": (0, fail)})
    monkeypatch.setattr("sys.argv", ["conditions", "--out", str(tmp_path / "out")])
    assert cli.main() == 1
    assert not (tmp_path / "out").exists()


def test_names_fit_the_firmware_buffers():
    # Sizes from firmware/lib/core/src/model.h, less one for the end marker.
    for r in RESORTS:
        assert len(r.name) <= 15 and len(r.snotel_name) <= 19
    for r in RIVERS:
        assert len(r.name) <= 19 and len(r.place) <= 27
