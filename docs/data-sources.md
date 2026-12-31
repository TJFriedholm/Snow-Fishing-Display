# Data source notes

Checked against live responses on 2026-12-31 unless noted.

| Source | Used for | Watch out for |
|---|---|---|
| NOAA snow depth files (NOHRSC) | Depth at all three resorts | File name is the END of a 6-hour window. Match station ID, never name |
| SNOTEL (AWDB) | Temperature | Times are UTC-8 all year. A bare `endDate` means its midnight |
| NWS grid | Snowfall, gusts, air temperature | Values cover intervals of varying length. `snowfallAmount` reached 7 days out. Grid cells were at 9,436 ft (Alta), 10,108 (Solitude), 7,598 (Snowbasin) |
| Open-Meteo | Second snow forecast | See below |
| USGS Water Data API | Weber and Provo flow, Provo water temperature | Values are text and unsorted. Served only 22 hours of history for the Weber, so NOAA's copy fills the gap |
| NOAA river gauges (NWPS) | Weber and Little Cottonwood forecast, Little Cottonwood flow | Flow may be primary or secondary; go by the `kcfs` unit. `-9999` and `-999` mean missing |

**Open-Meteo's free quota is per IP address**, and cloud machines share addresses. It worked from
GitHub's runners on the first live run, but refused every request from the development machine with
`429 Daily API request limit exceeded`, so expect occasional refusals. The last good result is
reused for up to 12 hours; after that the screen shows the NWS forecast alone.

**Water temperature** is only measured at Charleston, the lower end of the middle Provo.

**Do not use:** `waterservices.usgs.gov` (shuts down 2027-02-22), Salt Lake County's rain and
flow site (disallows automated fetching), OpenSnow (partners only).

**Yearly:** `cd backend && python -m scripts.make_medians` refreshes the usual flow for each date.
