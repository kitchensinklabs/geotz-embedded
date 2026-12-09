# geotz-embedded

Latitude and longitude in, local UTC offset out – on a microcontroller, with
no network, no file system and no heap.

```c
#include "tz_lookup.h"

tz_result_t tz = tz_lookup(37.80, -122.27, 2026, 7, 15);   // position, UTC date
// tz.total_offset_min == -420   (UTC-7: Pacific time, daylight time in effect)
// tz.std_offset_min   == -480,  tz.dst_offset_min == 60
// tz.has_dst == true,           tz.dst_active == true
```

The world is stored as a 0.1° grid (1800 × 3600 cells, about 11 km at the
equator), run-length encoded row by row. Each cell names one of 61
"regions" – a standard offset plus a daylight-time rule – so the answer
includes daylight time for the date you ask about.

| | |
| --- | --- |
| Flash | about 178 kB, nearly all of it the table (`.rodata`; measured: 177,672 bytes for RV32 at `-Os`) |
| RAM | 3 bytes (the manual override) |
| Heap | none |
| Time per lookup | one walk along a row's runs, typically a few dozen steps |
| Dependencies | C99, `<stdint.h>`, `<stdbool.h>`; no platform code |
| Offsets | any multiple of 15 minutes (Nepal's +5:45 and the Chatham Islands' +12:45 are in there) |

It was written for [ADS-B Scope](https://github.com/jstockdale/adsb-scope)
(an ESP32-P4 receiver that sets its clock from GPS) and is the same code
and data that firmware carries.

## Using it

**ESP-IDF:** put this directory under your project's `components/` (or
name it in `EXTRA_COMPONENT_DIRS`). `CMakeLists.txt` registers
`src/tz_lookup.c`; include `tz_lookup.h`.

**Anything else:** compile `src/tz_lookup.c` with `include/` and `data/`
on the include path. `data/timezone_data.h` defines the tables as
`static const`, so it must be included by `tz_lookup.c` only.

**On a PC:**

```sh
make            # builds ./geotz
./geotz -45.03 168.66 2026-01-15
# -45.0300 168.6600 on 2026-01-15 (UTC): UTC+13:00  (standard +720 min, daylight time in effect)
make check      # regression tests
make accuracy   # compare with the timezone database on this computer
```

## API

```c
tz_result_t tz_lookup(double lat, double lon, int utc_year, int utc_month, int utc_day);
int16_t     tz_get_offset_minutes(double lat, double lon, int utc_year, int utc_month, int utc_day);

void tz_set_manual_offset(int16_t offset_min);   // from now on, always answer this
void tz_set_auto(void);                          // back to the table
bool tz_is_manual(void);
```

`tz_result_t` holds `total_offset_min`, `std_offset_min`, `dst_offset_min`,
`has_dst` and `dst_active`. Positions outside ±90° / ±180° are clamped to
the edge of the grid; a position that is not a number gives UTC.

`docs/INTEGRATION-adsb-scope.md` is the note written when this first went
into the ADS-B Scope firmware (GPS task, display, console command); it is
kept as it was and its paths are that project's.

## How good the answers are

`make accuracy` asks this library and the IANA timezone database for the
offset at the representative position of every zone in `zone1970.tab`, at
12:00 UTC on the 15th of every month. With the data file in this
repository (rules of 2025) against tzdata **2026e**, for 2026:

| | |
| --- | --- |
| Zones that agree on all twelve dates | 305 of 312 |
| Zones that agree on every day of the year (`make accuracy-daily`) | 303 of 312 |

The ones that differ, and why:

| Zone | What differs | Cause |
| --- | --- | --- |
| America/Vancouver, America/Edmonton, America/Winnipeg, America/Inuvik | one hour off from 1 November 2026 | British Columbia, Alberta, Manitoba and the Northwest Territories stopped changing their clocks in 2026; the data still has the old rule. **The table needs regenerating.** |
| Africa/Casablanca, Africa/El_Aaiun | one hour off on 138 days of 2026 | Morocco's clock changes follow Ramadan and cannot be written as "Nth weekday of a month" |
| Africa/Ceuta | one hour off in summer | the enclave is smaller than a grid cell; its cell reads as Morocco |
| Asia/Gaza, Asia/Hebron | one hour off on 21 days | the change dates do not fit the rule form |

What the method cannot do, by design:

- **Daylight time changes on the UTC date, at midnight UTC.** The real
  change is at a local hour (02:00 in most places), so for up to about a
  day around each change the answer can be an hour off – longest in
  places far from Greenwich. The table above samples at noon UTC and
  does not show this.
- **Rules are frozen at generation time.** A country that changes its
  law is wrong until the data is regenerated (see Canada above). There
  is no history either: a date in 1995 gets today's rules.
- **0.1° cells.** Within about 11 km of a boundary the neighbouring zone
  may be returned. The manual override is there for that.
- **Offsets, not names.** You get minutes from UTC, not `America/Los_Angeles`.
- **One global override.** `tz_set_manual_offset()` is plain static
  state, not guarded for use from several threads.

## Regenerating the data

```sh
python3 -m pip install geopandas shapely requests numpy
python3 tools/generate_tz_data.py        # 5 to 15 minutes; writes timezone_data.h
mv timezone_data.h data/
make check accuracy
```

The script downloads the latest `timezones-with-oceans` release of
timezone-boundary-builder, rasterises it, and takes offsets and
daylight-time rules from Python's `zoneinfo` for `REFERENCE_YEAR` (set at
the top of the script; 2025 in the committed data). After regenerating,
`make check` may fail for places whose rules really changed – those
expectations then need updating – and `make accuracy` shows what is left.

## Licences

- **Code** (`src/`, `include/`, `tools/`, `test/`, `examples/`):
  BSD 3-Clause, see `LICENSE`.
- **Data** (`data/timezone_data.h`): derived from OpenStreetMap through
  timezone-boundary-builder and offered under the Open Database License
  1.0; the offsets and rules come from the public-domain IANA Time Zone
  Database. See `LICENSE-DATA.md`. If you ship a product with this
  table in it, carry the attribution:

  > Timezone boundaries © OpenStreetMap contributors, via
  > timezone-boundary-builder (ODbL 1.0).

## Status

0.1.0 – the library as it runs in ADS-B Scope since March 2026, plus a
build for PCs, tests and the accuracy check, and one fix: a position that
is not a number used to read far outside the table (the first commit is
the unchanged code, the second the fix). Known and not yet done: the
Canadian change of 2026 (regenerate), and recording which boundary
release a data file was made from.
# geotz-embedded
