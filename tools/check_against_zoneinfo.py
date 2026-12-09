#!/usr/bin/env python3
"""Compare tz_lookup() with the IANA timezone database on this computer.

For every zone in zone1970.tab (which gives one representative position per
zone) and a set of UTC dates, ask the library (through the `geotz` program)
and Python's zoneinfo for the UTC offset, and report where they differ.

    python3 tools/check_against_zoneinfo.py ./geotz [--year 2026] [--daily] [--tab FILE]

Default dates: the 15th of every month at 12:00 UTC (well away from clock
changes). --daily: every day of the year at 12:00 UTC, which also shows how
far the library's day-granular, fixed-rule daylight time is from the real
transitions.

Exit status 0 when it ran; the numbers are the result. With --max-wrong N it
exits 1 when more than N zones differ on the monthly dates (used by the test).
"""
import argparse
import datetime as dt
import re
import subprocess
import sys

try:
    from zoneinfo import ZoneInfo
except ImportError:
    sys.exit("needs Python 3.9 or later (zoneinfo)")


def parse_iso6709(s):
    m = re.fullmatch(r"([+-])(\d{2})(\d{2})(\d{2})?([+-])(\d{3})(\d{2})(\d{2})?", s)
    if not m:
        raise ValueError(s)
    lat = int(m[2]) + int(m[3]) / 60 + (int(m[4]) / 3600 if m[4] else 0)
    lon = int(m[6]) + int(m[7]) / 60 + (int(m[8]) / 3600 if m[8] else 0)
    return (-lat if m[1] == "-" else lat), (-lon if m[5] == "-" else lon)


ap = argparse.ArgumentParser()
ap.add_argument("geotz")
ap.add_argument("--year", type=int, default=dt.datetime.now(dt.timezone.utc).year)
ap.add_argument("--daily", action="store_true")
ap.add_argument("--tab", default="/usr/share/zoneinfo/zone1970.tab")
ap.add_argument("--max-wrong", type=int, default=None)
args = ap.parse_args()

try:
    lines = open(args.tab, encoding="utf-8").read().splitlines()
except OSError as e:
    sys.exit(f"cannot read {args.tab}: {e}\n(Debian/Ubuntu: sudo apt install tzdata; "
             "or pass --tab with a zone1970.tab from https://www.iana.org/time-zones)")
zones = []
for line in lines:
    if not line or line.startswith("#"):
        continue
    f = line.split("\t")
    lat, lon = parse_iso6709(f[1])
    zones.append((f[2], lat, lon))

if args.daily:
    d0 = dt.date(args.year, 1, 1)
    days = [d0 + dt.timedelta(n) for n in range((dt.date(args.year + 1, 1, 1) - d0).days)]
else:
    days = [dt.date(args.year, m, 15) for m in range(1, 13)]

queries, expect = [], []
for name, lat, lon in zones:
    try:
        tz = ZoneInfo(name)
    except Exception:
        continue
    for d in days:
        t = dt.datetime(d.year, d.month, d.day, 12, 0, tzinfo=dt.timezone.utc)
        queries.append(f"{lat:.5f} {lon:.5f} {d.isoformat()}")
        expect.append((name, d, int(t.astimezone(tz).utcoffset().total_seconds() // 60)))

out = subprocess.run([args.geotz, "-"], input="\n".join(queries) + "\n", text=True,
                     capture_output=True, check=True).stdout.split("\n")
wrong = {}
for (name, d, want), line in zip(expect, out):
    got = int(line.split()[0])
    if got != want:
        wrong.setdefault(name, []).append((d, got, want))

nz = len({e[0] for e in expect})
print(f"{nz} zones x {len(days)} dates in {args.year}: {len(expect)} lookups, "
      f"{sum(len(v) for v in wrong.values())} differ, in {len(wrong)} zones")
for name in sorted(wrong):
    v = wrong[name]
    d, got, want = v[0]
    print(f"  {name:32s} {len(v):3d} of {len(days)} dates; first {d}: library {got:+d} min, tz database {want:+d} min")
if args.max_wrong is not None and not args.daily and len(wrong) > args.max_wrong:
    sys.exit(1)
