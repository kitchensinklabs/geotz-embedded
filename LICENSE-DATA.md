# Licence of the data (`data/timezone_data.h`)

The code in this repository is under the BSD 3-Clause licence (`LICENSE`).
**The data file is not.** `data/timezone_data.h` is generated from two
sources, and carries their terms:

## Timezone boundaries – Open Database License (ODbL) 1.0

The grid in `timezone_data.h` is made by `tools/generate_tz_data.py` from
the release files of
[timezone-boundary-builder](https://github.com/evansiroky/timezone-boundary-builder)
(Evan Siroky and contributors). Those boundaries are extracted from
OpenStreetMap, and the project publishes them under the
[Open Database License 1.0](https://opendatacommons.org/licenses/odbl/1-0/)
(its `DATA_LICENSE`; the program that builds them is MIT-licensed).

    Timezone boundaries © OpenStreetMap contributors,
    via timezone-boundary-builder. Open Database License (ODbL) 1.0.
    https://www.openstreetmap.org/copyright

`data/timezone_data.h` is offered under the same licence, ODbL 1.0. In
short, and without replacing the licence text: you may use, copy and adapt
it; you must keep the attribution above with it and with what you ship
that uses it; and if you publish an adapted version of the data, that
version has to be under the ODbL too.

Whether a firmware image that contains this grid is, in the ODbL's terms,
a "Produced Work" (attribution is then what is required) or contains a
"Derivative Database" (share-alike then applies to the data, not to your
code) is a question for whoever ships it. This file is a notice, not
legal advice.

## Offsets and daylight-time rules – public domain

The UTC offsets and the daylight-time rules in the same file come from the
[IANA Time Zone Database](https://www.iana.org/time-zones), read through
Python's `zoneinfo` at generation time. The database is in the public
domain.

## The file in this repository

Generated in March 2026 for the ADS-B Scope firmware, with 2025 as the
reference year for the daylight-time rules; the boundary release was the
one current at that time (the generator takes "latest" and did not record
which).
