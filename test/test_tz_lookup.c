/*
 * Regression tests for tz_lookup() with the data file in this repository.
 *
 * These pin down what the code does with data/timezone_data.h as committed
 * (rules of 2025). They do not say the world still agrees: for that, see
 * tools/check_against_zoneinfo.py (make accuracy). After regenerating the
 * data, a failure here means "look at this place", not necessarily a bug.
 *
 * License: BSD 3-Clause (see LICENSE)
 */
#include <stdio.h>

#include "tz_lookup.h"

static int checks, failed;
static volatile double zero = 0.0;      /* for NaN and infinity without compiler warnings */

static void expect(const char *what, double lat, double lon, int y, int m, int d,
                   int total, int has_dst, int dst_active)
{
    tz_result_t r = tz_lookup(lat, lon, y, m, d);
    checks++;
    if (r.total_offset_min != total || r.has_dst != (has_dst != 0) || r.dst_active != (dst_active != 0) ||
        r.total_offset_min != r.std_offset_min + r.dst_offset_min) {
        failed++;
        printf("FAIL %-34s %04d-%02d-%02d: total %d (want %d), has_dst %d (%d), dst_active %d (%d), std %d + dst %d\n",
               what, y, m, d, r.total_offset_min, total, r.has_dst, has_dst, r.dst_active, dst_active,
               r.std_offset_min, r.dst_offset_min);
    }
}

int main(void)
{
    /* whole hours, daylight time in the northern summer */
    expect("Oakland, California",          37.80, -122.27, 2026,  1, 15, -480, 1, 0);
    expect("Oakland, California",          37.80, -122.27, 2026,  7, 15, -420, 1, 1);
    expect("London",                       51.51,   -0.13, 2026,  1, 15,    0, 1, 0);
    expect("London",                       51.51,   -0.13, 2026,  7, 15,   60, 1, 1);
    expect("Berlin",                       52.52,   13.40, 2026,  7, 15,  120, 1, 1);
    /* the changes themselves, at day granularity on the UTC date:
       United States: second Sunday of March, first Sunday of November */
    expect("Oakland, day before the change", 37.80, -122.27, 2026,  3,  7, -480, 1, 0);
    expect("Oakland, day of the change",     37.80, -122.27, 2026,  3,  8, -420, 1, 1);
    expect("Oakland, last day of summer",    37.80, -122.27, 2026, 10, 31, -420, 1, 1);
    expect("Oakland, day of the change",     37.80, -122.27, 2026, 11,  1, -480, 1, 0);
    /* European Union: last Sundays of March and October */
    expect("Berlin, day before the change",  52.52,   13.40, 2026,  3, 28,   60, 1, 0);
    expect("Berlin, day of the change",      52.52,   13.40, 2026,  3, 29,  120, 1, 1);
    expect("Berlin, day of the change",      52.52,   13.40, 2026, 10, 25,   60, 1, 0);
    /* the southern hemisphere: daylight time across the new year */
    expect("Queenstown, New Zealand",     -45.03,  168.66, 2026,  1, 15,  780, 1, 1);
    expect("Queenstown, New Zealand",     -45.03,  168.66, 2026,  7, 15,  720, 1, 0);
    expect("Queenstown, last Sunday of September", -45.03, 168.66, 2026, 9, 27, 780, 1, 1);
    expect("Queenstown, first Sunday of April",    -45.03, 168.66, 2026, 4,  5, 720, 1, 0);
    expect("Sydney",                      -33.87,  151.21, 2026,  1, 15,  660, 1, 1);
    expect("Sydney",                      -33.87,  151.21, 2026,  7, 15,  600, 1, 0);
    /* no daylight time */
    expect("Phoenix, Arizona",             33.45, -112.07, 2026,  7, 15, -420, 0, 0);
    expect("Honolulu",                     21.31, -157.86, 2026,  7, 15, -600, 0, 0);
    expect("Tokyo",                        35.68,  139.69, 2026,  7, 15,  540, 0, 0);
    expect("Brisbane",                    -27.47,  153.03, 2026,  1, 15,  600, 0, 0);
    /* offsets that are not whole hours */
    expect("Kolkata (+5:30)",              22.57,   88.36, 2026,  1, 15,  330, 0, 0);
    expect("Kathmandu (+5:45)",            27.72,   85.32, 2026,  1, 15,  345, 0, 0);
    expect("St. John's (-3:30)",           47.56,  -52.71, 2026,  1, 15, -210, 1, 0);
    expect("St. John's (-2:30)",           47.56,  -52.71, 2026,  7, 15, -150, 1, 1);
    expect("Adelaide (+10:30)",           -34.93,  138.60, 2026,  1, 15,  630, 1, 1);
    expect("Adelaide (+9:30)",            -34.93,  138.60, 2026,  7, 15,  570, 1, 0);
    expect("Chatham Islands (+13:45)",    -43.95, -176.55, 2026,  1, 15,  825, 1, 1);
    expect("Chatham Islands (+12:45)",    -43.95, -176.55, 2026,  7, 15,  765, 1, 0);
    /* a half-hour of daylight time */
    expect("Lord Howe Island (+11:00)",   -31.55,  159.08, 2026,  1, 15,  660, 1, 1);
    expect("Lord Howe Island (+10:30)",   -31.55,  159.08, 2026,  7, 15,  630, 1, 0);
    /* open sea: the nautical zones, 15 degrees wide */
    expect("mid-Atlantic, 30 W",            0.00,  -30.00, 2026,  7, 15, -120, 0, 0);
    expect("mid-Pacific, 140 W",            0.00, -140.00, 2026,  7, 15, -540, 0, 0);
    /* the edges of the grid must not read outside it */
    expect("South Pole",                  -90.00,    0.00, 2026,  1, 15, tz_lookup(-89.95, 0.05, 2026, 1, 15).total_offset_min,
           tz_lookup(-89.95, 0.05, 2026, 1, 15).has_dst, tz_lookup(-89.95, 0.05, 2026, 1, 15).dst_active);
    expect("North Pole",                   90.00,    0.00, 2026,  7, 15, tz_lookup(89.95, 0.05, 2026, 7, 15).total_offset_min, 0, 0);
    expect("beyond the north edge",        95.00,  200.00, 2026,  7, 15, tz_lookup(89.95, 179.95, 2026, 7, 15).total_offset_min, 0, 0);
    expect("beyond the south-west edge",  -95.00, -200.00, 2026,  7, 15, tz_lookup(-89.95, -179.95, 2026, 7, 15).total_offset_min,
           tz_lookup(-89.95, -179.95, 2026, 7, 15).has_dst, tz_lookup(-89.95, -179.95, 2026, 7, 15).dst_active);
    /* a position that is not a number: UTC, and no read outside the table */
    expect("NaN latitude",             0.0 / zero,   10.00, 2026,  7, 15,    0, 0, 0);
    expect("NaN longitude",                 10.00, 0.0 / zero, 2026,  7, 15,    0, 0, 0);
    expect("infinite latitude",        1.0 / zero,    0.00, 2026,  7, 15, tz_lookup(89.95, 0.05, 2026, 7, 15).total_offset_min, 0, 0);
    /* leap day */
    expect("Oakland on a leap day",        37.80, -122.27, 2028,  2, 29, -480, 1, 0);

    /* the manual override wins everywhere, and can be taken back */
    tz_set_manual_offset(345);
    checks++;
    if (!tz_is_manual()) { failed++; printf("FAIL tz_is_manual after tz_set_manual_offset\n"); }
    expect("manual +5:45, asked in Oakland", 37.80, -122.27, 2026, 7, 15, 345, 0, 0);
    checks++;
    if (tz_get_offset_minutes(-45.03, 168.66, 2026, 1, 15) != 345) { failed++; printf("FAIL tz_get_offset_minutes under manual\n"); }
    tz_set_auto();
    checks++;
    if (tz_is_manual()) { failed++; printf("FAIL tz_is_manual after tz_set_auto\n"); }
    expect("back to automatic",            37.80, -122.27, 2026,  7, 15, -420, 1, 1);
    checks++;
    if (tz_get_offset_minutes(-45.03, 168.66, 2026, 1, 15) != 780) { failed++; printf("FAIL tz_get_offset_minutes\n"); }

    printf("test_tz_lookup: %d checks, %d failed\n", checks, failed);
    return failed ? 1 : 0;
}
