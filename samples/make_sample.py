"""Write samples/display.json: made-up forecasts around the real readings of 2026-12-31."""

import json
from pathlib import Path

NOW = 1798730220  # 2026-12-31 08:17 in Denver


def snow(name, station, elev, depth, change, second, temp, temp_station, n24, n72, gust, days):
    return {
        "name": name, "station": station, "elevation_ft": elev,
        "depth_in": depth, "depth_at": NOW - 4000, "depth_change_24h_in": change,
        "second": second, "temp_f": temp, "temp_at": NOW - 1000, "temp_station": temp_station,
        "next24_in": n24, "next72_in": n72, "gust_mph": gust,
        "days": [{"label": d, "snow_in": r} for d, r in zip(["Thu", "Fri", "Sat", "Sun", "Mon"], days)],
    }


def river(name, place, flow, **extra):
    base = {
        "name": name, "place": place, "flow_cfs": flow, "flow_at": NOW - 2700, "flow_is_forecast": False,
        "change_24h_pct": None, "change_7d_pct": None, "median_cfs": None, "release_changed": False,
        "second": None, "water_temp_f": None, "air_hi_f": 33, "air_lo_f": 14, "past_cfs": [], "forecast_cfs": [],
    }
    return base | extra


report = {
    "version": 1,
    "generated_at": NOW,
    "snow": [
        snow("Alta", "Collins", 9629, 58, 1, {"station": "Guard House", "elevation_ft": 8714, "depth_in": 39},
             19, "Atwater", [4, 7], [11, 18], 45, [[3, 5], [5, 8], [2, 4], [0, 0.4], [6, 11]]),
        snow("Solitude", "Summit", 9659, 38.2, 0.5, None,
             21, "Brighton", [3, 6], [9, 15], 38, [[2, 4], [5, 7], [2, 3], [0, 0], [5, 9]]),
        snow("Snowbasin", "Boardwalk", 8018, 27.6, -0.4,
             {"station": "Mid Bowl", "elevation_ft": 7598, "depth_in": 25.5},
             24, "Ben Lomond Pk", [1, 3], [5, 12], 52, [[1, 2], [3, 6], [1, 3], [0, 0], [3, 8]]),
    ],
    "rivers": [
        river("Weber", "Rockport to Echo", 31, change_24h_pct=-3, change_7d_pct=-11, median_cfs=45,
              past_cfs=[35, 34, 36, 33, 32, 32, 31], forecast_cfs=[33, 47, 46, 44, 42, 41, 40]),
        river("Middle Provo", "Below Jordanelle", 151, change_24h_pct=-18, change_7d_pct=-19, median_cfs=140,
              release_changed=True, second={"place": "Charleston", "flow_cfs": 158}, water_temp_f=43.6, water_temp_place="Charleston",
              past_cfs=[186, 187, 185, 186, 185, 184, 151]),
        river("LCC", "Little Cottonwood Creek", 21, flow_is_forecast=True, change_24h_pct=0, change_7d_pct=-5,
              past_cfs=[22, 22, 23, 22, 21, 21, 21], forecast_cfs=[21, 21, 20, 20, 19, 19, 18]),
    ],
}
Path(__file__).with_name("display.json").write_text(json.dumps(report, indent=1) + "\n")
