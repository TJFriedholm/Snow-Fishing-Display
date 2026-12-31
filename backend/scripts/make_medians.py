"""Rebuild data/medians.json from 30 years of USGS daily flow. Run about once a year:

    cd backend && python -m scripts.make_medians
"""

import json
from datetime import date
from pathlib import Path

from conditions.places import RIVERS
from conditions.report import medians_by_date
from conditions.sources import USGS, get


def main() -> None:
    today = date.today()
    result = {}
    for site in (r.usgs for r in RIVERS if r.usgs):
        data = get(
            f"{USGS}/daily/items", f="json", monitoring_location_id=f"USGS-{site}",
            parameter_code="00060", statistic_id="00003", time=f"{today.year - 30}-01-01/{today}",
            limit="20000", properties="time,value", skipGeometry="true",
        ).json()
        days = {f["properties"]["time"]: float(f["properties"]["value"])
                for f in data["features"] if f["properties"]["value"] is not None}
        result[site] = medians_by_date(days)
        print(f"{site}: {len(days)} days from {min(days)}")
    path = Path(__file__).parents[1] / "data" / "medians.json"
    path.write_text(json.dumps(result, indent=0) + "\n")


if __name__ == "__main__":
    main()
