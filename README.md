# geotz-embedded

Latitude and longitude in, local UTC offset out – on a microcontroller, with
no network, no file system and no heap.

```c
#include "tz_lookup.h"

tz_result_t tz = tz_lookup(37.80, -122.27, 2027, 7, 15);   // position, UTC date
// tz.total_offset_min == -420   (UTC-7: Pacific time, daylight time in effect)
// tz.std_offset_min   == -480,  tz.dst_offset_min == 60
// tz.has_dst == true,           tz.dst_active == true
```

The world is stored as a 0.1° grid (1800 × 3600 cells, about 11 km at the
equator), run-length encoded row by row. Each cell names one of 61
"regions" – a standard offset plus a daylight-time rule – so the answer
includes daylight time for the date you ask about.

When governments change their rules, you can either regenerate
`data/timezone_data.h` or load a validated **`GTZ1` binary table**
(`data/tzdata.bin`, ~173 kB) at runtime from SD card / flash / OTA without
reflashing firmware.

| | |
| --- | --- |
| Flash | about 178 kB, nearly all of it the table (`.rodata`) |
| RAM | static state only (manual override + two small external-table descriptors) |
| Heap | none (`tz_load_table()` is zero-copy; caller owns the buffer) |
| Time per lookup | one walk along a row's runs, typically a few dozen steps |
| Dependencies | C99, `<stdint.h>`, `<stdbool.h>`, `<stddef.h>`; no platform code |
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
./geotz -45.03 168.66 2027-01-15
# -45.0300 168.6600 on 2027-01-15 (UTC): UTC+13:00  (standard +720 min, daylight time in effect)
./geotz --info
./geotz --table data/tzdata.bin --info
make check      # regression tests (built-in + GTZ1 runtime loader)
make accuracy   # compare with the timezone database on this computer
```

## API

```c
tz_result_t tz_lookup(double lat, double lon, int utc_year, int utc_month, int utc_day);
int16_t     tz_get_offset_minutes(double lat, double lon, int utc_year, int utc_month, int utc_day);

void tz_set_manual_offset(int16_t offset_min);   // from now on, always answer this
void tz_set_auto(void);                          // back to the table
bool tz_is_manual(void);

bool tz_load_table(const uint8_t *buf, size_t len); // validate & switch to a GTZ1 binary table
void tz_reset_table(void);                          // revert to compiled-in timezone_data.h
void tz_get_table_info(tz_table_info_t *info);      // inspect active table metadata
```

`tz_result_t` holds `total_offset_min`, `std_offset_min`, `dst_offset_min`,
`has_dst` and `dst_active`. Positions outside ±90° / ±180° are clamped to
the edge of the grid; a position that is not a number gives UTC.

`tz_load_table()` validates the 64-byte `GTZ1` header, exact payload size,
IEEE CRC-32, DST rule ranges, region indices, and every row's RLE run sum
before atomically switching the active table pointer. If validation fails,
the previously active table remains untouched and `false` is returned.

`docs/INTEGRATION-adsb-scope.md` is the note written when this first went
into the ADS-B Scope firmware (GPS task, display, console command); it is
kept as it was and its paths are that project's.

## How good the answers are

`make accuracy` asks this library and the IANA timezone database for the
offset at the representative position of every zone in `zone1970.tab`, at
12:00 UTC on the 15th of every month. With the committed data (reference year
**2027**, IANA **tzdata 2026f**, boundaries **2026-10-31**):

| | 2027 | 2028 |
| --- | --- | --- |
| Zones that agree on all twelve dates (`make accuracy`) | 309 of 312 | 310 of 312 |

The ones that differ, and why:

| Zone | What differs | Cause |
| --- | --- | --- |
| Africa/Ceuta | one hour off | the enclave (~18 km²) is smaller than a 0.1° grid cell; its cell reads as Morocco |
| Asia/Gaza | one hour off in summer | the 0.1° cell center for Gaza's coordinate falls offshore in the Mediterranean (`Etc/GMT-2`) |
| America/Havana | one hour off Jan–Feb 2027 only | Cuba suspended standard time across winter 2026–2027 before returning to regular DST in 2028 (agrees 12/12 in 2028) |

What the method cannot do, by design:

- **Daylight time changes on the UTC date, at midnight UTC.** The real
  change is at a local hour (02:00 in most places), so for up to about a
  day around each change the answer can be an hour off – longest in
  places far from Greenwich. The table above samples at noon UTC and
  does not show this.
- **Rules are frozen per table snapshot.** When a country changes its law,
  regenerate `timezone_data.h` and/or deploy a fresh `tzdata.bin` via
  `tz_load_table()`. There is no historical timeline: a date in 1995 gets
  the table's steady-state rules.
- **0.1° cells.** Within about 11 km of a boundary the neighbouring zone
  may be returned. The manual override is there for that.
- **Offsets, not names.** You get minutes from UTC, not `America/Los_Angeles`.
- **One global override.** `tz_set_manual_offset()` is plain static
  state, not guarded for use from several threads.

## Regenerating the data

```sh
python3 -m pip install shapely numpy requests
python3 tools/generate_tz_data.py --year 2027 \
    --out data/timezone_data.h --bin-out data/tzdata.bin
make check accuracy YEAR=2027
```

The script downloads the latest `timezones-with-oceans` release of
timezone-boundary-builder, rasterises all 6.48M cells in a few seconds using
vectorized Shapely containment checks, extracts offsets and steady-state DST
rules from Python's `zoneinfo`, embeds the detected `tzdata` and boundary
release tags, and writes both `data/timezone_data.h` and `data/tzdata.bin`.

## Licences

- **Code** (`src/`, `include/`, `tools/`, `test/`, `examples/`):
  BSD 3-Clause, see `LICENSE`.
- **Data** (`data/timezone_data.h`, `data/tzdata.bin`): derived from
  OpenStreetMap through timezone-boundary-builder and offered under the Open
  Database License 1.0; the offsets and rules come from the public-domain
  IANA Time Zone Database. See `LICENSE-DATA.md`. If you ship a product with
  this table in it, carry the attribution:

  > Timezone boundaries © OpenStreetMap contributors, via
  > timezone-boundary-builder (ODbL 1.0).

## Status

0.2.0 – regenerated with IANA `tzdata 2026f` (steady-state 2027 rules,
picking up Canada's BC/AB/MB/NT permanent time and Morocco's permanent UTC+0)
and `2026-10-31` timezone-boundary-builder polygons; vectorized generator
(~4s runtime, no `geopandas`); embedded `tzdata`/boundary metadata; and
zero-heap validated `GTZ1` runtime binary table loading (`tz_load_table()`).
