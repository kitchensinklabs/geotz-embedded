/*
 * Regression tests for tz_lookup() and GTZ1 runtime table loading.
 *
 * These pin down what the code does with data/timezone_data.h as committed
 * (rules of 2027, tzdata 2026f). They do not say the world still agrees: for
 * that, see tools/check_against_zoneinfo.py (make accuracy). After regenerating
 * the data, a failure here means "look at this place", not necessarily a bug.
 *
 * License: BSD 3-Clause (see LICENSE)
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "tz_lookup.h"

static int checks, failed;
static volatile double zero = 0.0;      /* for NaN and infinity without compiler warnings */

static void check_cond(const char *what, int cond)
{
    checks++;
    if (!cond) {
        failed++;
        printf("FAIL %s\n", what);
    }
}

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

static void put_le16(uint8_t *p, uint16_t v)
{
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)((v >> 8) & 0xFFu);
}

static void put_le32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)((v >> 8) & 0xFFu);
    p[2] = (uint8_t)((v >> 16) & 0xFFu);
    p[3] = (uint8_t)((v >> 24) & 0xFFu);
}

static uint32_t test_crc32(const uint8_t *data, size_t len)
{
    uint32_t crc = 0xFFFFFFFFu;
    for (size_t i = 0; i < len; i++) {
        crc ^= data[i];
        for (int b = 0; b < 8; b++) {
            crc = (crc >> 1) ^ (0xEDB88320u & (uint32_t)-(int32_t)(crc & 1u));
        }
    }
    return ~crc;
}

static void test_gtz1_runtime_loader(void)
{
    /* 1. Built-in metadata sanity */
    tz_table_info_t info;
    tz_get_table_info(&info);
    check_cond("builtin info is_external==false", !info.is_external);
    check_cond("builtin info ref_year==2027", info.reference_year == 2027);
    check_cond("builtin info lat_cells==1800", info.lat_cells == 1800);
    check_cond("builtin info lon_cells==3600", info.lon_cells == 3600);
    check_cond("builtin info tzdata_ver non-empty", info.tzdata_ver[0] != '\0');

    /* 2. Build a tiny valid 2x2 synthetic GTZ1 table:
          - 2 DST rules: 0=none, 1=northern Mar 2nd Sun .. Nov 1st Sun (+60m)
          - 2 regions:   0=UTC+0 no DST, 1=UTC+5:30 + DST rule 1
          - Row 0 (south): all region 0 (count 2)
          - Row 1 (north): col 0 = region 0 (count 1), col 1 = region 1 (count 1) */
    uint8_t syn[64 + 16 + 4 + 0 + 8 + 9];
    memset(syn, 0, sizeof(syn));
    memcpy(syn, "GTZ1", 4);
    put_le16(syn + 4, 1);        /* format_ver */
    put_le16(syn + 6, 2030);     /* ref_year */
    put_le16(syn + 8, 2);        /* lat_cells */
    put_le16(syn + 10, 2);       /* lon_cells */
    put_le16(syn + 12, 2);       /* num_regions */
    put_le16(syn + 14, 2);       /* num_dst_rules */
    put_le32(syn + 16, 9);       /* rle_len */
    memcpy(syn + 24, "2030a", 5);
    memcpy(syn + 40, "test-synth", 10);

    uint8_t *p = syn + 64;
    /* dst_rules[0]: zeros (8 bytes) */
    p += 8;
    /* dst_rules[1]: Mar 2nd Sun -> Nov 1st Sun, +4 qh, northern */
    p[0] = 3; p[1] = 2; p[2] = 0; p[3] = 11; p[4] = 1; p[5] = 0; p[6] = 4; p[7] = 0;
    p += 8;
    /* regions[0]: 0 qh, rule 0; regions[1]: +22 qh (+330 min), rule 1 */
    p[0] = 0; p[1] = 0;
    p[2] = 22; p[3] = 1;
    p += 4;
    /* row_offsets[0] = 0, row_offsets[1] = 3 */
    put_le32(p, 0);
    put_le32(p + 4, 3);
    p += 8;
    /* rle_data: row0=(0,2), row1=(0,1),(1,1) */
    p[0] = 0; put_le16(p + 1, 2);
    p[3] = 0; put_le16(p + 4, 1);
    p[6] = 1; put_le16(p + 7, 1);

    uint32_t crc = test_crc32(syn + 64, sizeof(syn) - 64);
    put_le32(syn + 20, crc);

    check_cond("tz_load_table(NULL, 0) fails", !tz_load_table(NULL, 0));
    check_cond("tz_load_table truncated fails", !tz_load_table(syn, sizeof(syn) - 1));

    /* Corrupt a payload byte -> CRC failure */
    syn[sizeof(syn) - 1] ^= 0xFF;
    check_cond("tz_load_table bad CRC fails", !tz_load_table(syn, sizeof(syn)));
    syn[sizeof(syn) - 1] ^= 0xFF;

    /* Bad magic -> failure */
    syn[0] = 'X';
    check_cond("tz_load_table bad magic fails", !tz_load_table(syn, sizeof(syn)));
    syn[0] = 'G';

    /* Bad RLE row sum (count=3 > lon_cells=2) with valid CRC -> failure */
    uint8_t bad_rle[sizeof(syn)];
    memcpy(bad_rle, syn, sizeof(syn));
    put_le16(bad_rle + 64 + 16 + 4 + 8 + 1, 3);
    put_le32(bad_rle + 20, test_crc32(bad_rle + 64, sizeof(bad_rle) - 64));
    check_cond("tz_load_table bad RLE row sum fails", !tz_load_table(bad_rle, sizeof(bad_rle)));

    /* Valid synthetic table loads cleanly */
    check_cond("tz_load_table valid synthetic succeeds", tz_load_table(syn, sizeof(syn)));
    tz_get_table_info(&info);
    check_cond("ext info is_external==true", info.is_external);
    check_cond("ext info ref_year==2030", info.reference_year == 2030);
    check_cond("ext info tzdata_ver==2030a", strcmp(info.tzdata_ver, "2030a") == 0);
    check_cond("ext info boundary_ver==test-synth", strcmp(info.boundary_ver, "test-synth") == 0);
    check_cond("ext info crc32 matches", info.payload_crc32 == crc);

    /* Query synthetic cells: north-east (+45, +90) is region 1 (+330 winter, +390 summer) */
    expect("synthetic NE winter", 45.0, 90.0, 2030, 1, 15, 330, 1, 0);
    expect("synthetic NE summer", 45.0, 90.0, 2030, 7, 15, 390, 1, 1);
    expect("synthetic SW",       -45.0, -90.0, 2030, 7, 15,   0, 0, 0);

    /* Failed reload must leave previously active external table intact */
    check_cond("failed reload leaves external active", !tz_load_table(bad_rle, sizeof(bad_rle)));
    expect("synthetic still active after bad reload", 45.0, 90.0, 2030, 7, 15, 390, 1, 1);

    /* Reset restores built-in */
    tz_reset_table();
    tz_get_table_info(&info);
    check_cond("reset info is_external==false", !info.is_external);
    expect("builtin restored (Oakland)", 37.80, -122.27, 2027, 7, 15, -420, 1, 1);

    /* 3. If data/tzdata.bin is present, verify it loads and matches built-in */
    FILE *f = fopen("data/tzdata.bin", "rb");
    if (f) {
        fseek(f, 0, SEEK_END);
        long sz = ftell(f);
        rewind(f);
        uint8_t *buf = (uint8_t *)malloc((size_t)sz);
        check_cond("read data/tzdata.bin", buf != NULL && fread(buf, 1, (size_t)sz, f) == (size_t)sz);
        fclose(f);
        if (buf) {
            check_cond("tz_load_table(data/tzdata.bin) succeeds", tz_load_table(buf, (size_t)sz));
            tz_get_table_info(&info);
            check_cond("tzdata.bin ref_year==2027", info.reference_year == 2027);
            expect("tzdata.bin Oakland summer",    37.80, -122.27, 2027, 7, 15, -420, 1, 1);
            expect("tzdata.bin Vancouver winter",  49.28, -123.12, 2027, 1, 15, -420, 0, 0);
            expect("tzdata.bin Casablanca summer", 33.57,   -7.59, 2027, 7, 15,    0, 0, 0);
            tz_reset_table();
            free(buf);
        }
    }
}

int main(void)
{
    /* whole hours, daylight time in the northern summer */
    expect("Oakland, California",          37.80, -122.27, 2027,  1, 15, -480, 1, 0);
    expect("Oakland, California",          37.80, -122.27, 2027,  7, 15, -420, 1, 1);
    expect("London",                       51.51,   -0.13, 2027,  1, 15,    0, 1, 0);
    expect("London",                       51.51,   -0.13, 2027,  7, 15,   60, 1, 1);
    expect("Berlin",                       52.52,   13.40, 2027,  7, 15,  120, 1, 1);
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
    /* 2026f tzdata updates: permanent standard/DST abolition effective late 2026 */
    expect("Vancouver (permanent UTC-7)",    49.28, -123.12, 2027,  1, 15, -420, 0, 0);
    expect("Vancouver (permanent UTC-7)",    49.28, -123.12, 2027,  7, 15, -420, 0, 0);
    expect("Edmonton (permanent UTC-6)",     53.54, -113.49, 2027,  1, 15, -360, 0, 0);
    expect("Winnipeg (permanent UTC-5)",     49.90,  -97.14, 2027,  1, 15, -300, 0, 0);
    expect("Casablanca (permanent UTC+0)",   33.57,   -7.59, 2027,  7, 15,    0, 0, 0);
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
    check_cond("tz_is_manual after tz_set_manual_offset", tz_is_manual());
    expect("manual +5:45, asked in Oakland", 37.80, -122.27, 2026, 7, 15, 345, 0, 0);
    check_cond("tz_get_offset_minutes under manual", tz_get_offset_minutes(-45.03, 168.66, 2026, 1, 15) == 345);
    tz_set_auto();
    check_cond("tz_is_manual after tz_set_auto", !tz_is_manual());
    expect("back to automatic",            37.80, -122.27, 2026,  7, 15, -420, 1, 1);
    check_cond("tz_get_offset_minutes after auto", tz_get_offset_minutes(-45.03, 168.66, 2026, 1, 15) == 780);

    /* GTZ1 runtime table loading & validation */
    test_gtz1_runtime_loader();

    printf("test_tz_lookup: %d checks, %d failed\n", checks, failed);
    return failed ? 1 : 0;
}
