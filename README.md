# Snow and fishing display

An always-on e-paper display. Winter shows snow at Alta, Solitude and Snowbasin;
the rest of the year shows flows on the Weber, middle Provo and Little Cottonwood.

| Snow | Fishing |
|---|---|
| ![Snow screen](docs/snow.png) | ![Fishing screen](docs/fishing.png) |

(Real data from 2026-12-31, drawn by the firmware's own layout code.)

```
NOAA, NWS, SNOTEL, USGS, Open-Meteo
   -> hourly GitHub Action (backend/)  -> display.json on GitHub Pages
   -> reTerminal E1001 (firmware/) checks every 15 min, redraws when something changed
```

## Setup

1. Make the repo public, and merge to `main` (schedules only run on the default branch).
2. **Settings > Pages > Source: GitHub Actions**.
3. **Actions > Update conditions > Run workflow**, then check
   <https://tjfriedholm.github.io/Snow-Fishing-Display/display.json>.
4. Flash the device over USB-C:

   ```sh
   pip install platformio
   cd firmware
   cp src/secrets.example.h src/secrets.h   # add your 2.4 GHz Wi-Fi details
   pio run -t upload && pio device monitor
   ```

## Buttons

| Button | Action |
|---|---|
| Left | Show snow until 3 AM |
| Right | Show fishing until 3 AM |
| Refresh, tap | Fetch now |
| Refresh, hold 1 s | Change the dates each season starts (kept through power loss) |

In the date editor, Left/Right change a value and Refresh moves on; the fourth press saves.
Defaults: snow from November 1, fishing from May 1.

## Reading the screen

- **Snow ranges** run from the lower to the higher of the NWS and Open-Meteo forecasts.
  A single number means they agree, or only one was available. The first day's bar covers what is left of today.
- **24 h** on the snow screen is the change in depth, not new snowfall: snow settles.
- **Temperatures** come from the named SNOTEL station near the resort, not the resort itself.
- **Black tags** need attention: `OLD` (reading is stale), `FORECAST` (the gauge is over
  6 hours behind, so the predicted flow is shown), `SHIFT` (Provo release moved over 15% in 24 h).
- A break in a flow line means the gauge reported nothing then.

## Development

```sh
pip install -r backend/requirements-dev.txt pillow
(cd backend && python -m pytest)
(cd backend && python -m conditions --out ../out)     # live data
python tools/render.py out/display.json out/img       # what the screen would show
make -C firmware/host test                            # firmware logic, on a PC
pio run -d firmware                                   # compile for the device
```

`firmware/lib/core` holds everything that does not touch hardware (parsing, seasons, layout),
which is why it can be tested and drawn on a PC. `firmware/src` is the device-only part.
Notes on each data source are in [docs/data-sources.md](docs/data-sources.md).
