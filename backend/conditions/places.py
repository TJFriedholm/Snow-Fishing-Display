"""The locations on the screen. Coordinates are the stations' own."""

from dataclasses import dataclass


@dataclass(frozen=True)
class Station:
    id: str  # NOHRSC Station_Id
    name: str
    elevation_ft: int


@dataclass(frozen=True)
class Resort:
    name: str
    lat: float
    lon: float
    main: Station
    second: Station | None
    snotel: str  # nearby, not at the resort; used for temperature
    snotel_name: str


@dataclass(frozen=True)
class River:
    name: str
    place: str
    lat: float
    lon: float
    usgs: str | None = None  # observed flow
    nwps: str | None = None  # flow forecast, and observed flow when there is no usgs
    second_usgs: str | None = None
    second_place: str | None = None
    temp_usgs: str | None = None
    temp_place: str | None = None
    dam_release: bool = False  # flag sudden changes in flow


RESORTS = [
    Resort("Alta", 40.5763, -111.6383, Station("CLN", "Collins", 9629),
           Station("AGD", "Guard House", 8714), "1308:UT:SNTL", "Atwater"),
    Resort("Solitude", 40.6008, -111.6036, Station("SOLSM_MADIS", "Summit", 9659),
           None, "366:UT:SNTL", "Brighton"),
    Resort("Snowbasin", 41.1981, -111.8670, Station("SBBWK_MADIS", "Boardwalk", 8018),
           Station("SNI", "Mid Bowl", 7598), "332:UT:SNTL", "Ben Lomond Pk"),
]

RIVERS = [
    River("Weber", "Rockport to Echo", 40.8952, -111.4019, usgs="10130500", nwps="cllu1"),
    River("Middle Provo", "Below Jordanelle", 40.55, -111.43, usgs="10155200",
          second_usgs="10155500", second_place="Charleston",
          temp_usgs="10155500", temp_place="Charleston", dam_release=True),
    River("LCC", "Little Cottonwood Creek", 40.5778, -111.7972, nwps="lctu1"),
]
