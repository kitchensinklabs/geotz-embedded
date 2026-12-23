/*
 * geotz - command-line front end to tz_lookup(), for a PC.
 *
 *   geotz [--table <tzdata.bin>] <lat> <lon> [YYYY-MM-DD]
 *   geotz [--table <tzdata.bin>] -         lines of "lat lon YYYY-MM-DD" on stdin,
 *                                          one line of "total std dst has_dst dst_active" each
 *   geotz [--table <tzdata.bin>] --info    print active table metadata
 *
 * License: BSD 3-Clause (see LICENSE)
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "tz_lookup.h"

static uint8_t *load_file_table(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (!f) {
        fprintf(stderr, "geotz: cannot open table: %s\n", path);
        return NULL;
    }
    if (fseek(f, 0, SEEK_END) != 0) { fclose(f); return NULL; }
    long sz = ftell(f);
    if (sz <= 0) { fclose(f); return NULL; }
    rewind(f);

    uint8_t *buf = (uint8_t *)malloc((size_t)sz);
    if (!buf) { fclose(f); return NULL; }
    if (fread(buf, 1, (size_t)sz, f) != (size_t)sz) {
        free(buf);
        fclose(f);
        return NULL;
    }
    fclose(f);

    if (!tz_load_table(buf, (size_t)sz)) {
        fprintf(stderr, "geotz: invalid GTZ1 table: %s\n", path);
        free(buf);
        return NULL;
    }
    return buf;
}

int main(int argc, char **argv)
{
    uint8_t *ext_buf = NULL;
    int argi = 1;

    if (argi + 1 < argc && !strcmp(argv[argi], "--table")) {
        ext_buf = load_file_table(argv[argi + 1]);
        if (!ext_buf) return 2;
        argi += 2;
    }

    int rem = argc - argi;
    if (rem == 1 && !strcmp(argv[argi], "--info")) {
        tz_table_info_t info;
        tz_get_table_info(&info);
        printf("source=%s format=v%u ref_year=%u grid=%ux%u regions=%u dst_rules=%u rle=%u tzdata=%s boundaries=%s crc32=0x%08X\n",
               info.is_external ? "external" : "builtin",
               info.format_version,
               info.reference_year,
               info.lat_cells,
               info.lon_cells,
               info.num_regions,
               info.num_dst_rules,
               info.rle_len,
               info.tzdata_ver,
               info.boundary_ver,
               info.payload_crc32);
        tz_reset_table();
        free(ext_buf);
        return 0;
    }

    if (rem == 1 && !strcmp(argv[argi], "-")) {
        double lat, lon;
        int y, m, d;
        while (scanf("%lf %lf %d-%d-%d", &lat, &lon, &y, &m, &d) == 5) {
            tz_result_t r = tz_lookup(lat, lon, y, m, d);
            printf("%d %d %d %d %d\n", r.total_offset_min, r.std_offset_min, r.dst_offset_min, r.has_dst, r.dst_active);
        }
        tz_reset_table();
        free(ext_buf);
        return 0;
    }

    if (rem != 2 && rem != 3) {
        fprintf(stderr, "usage: geotz [--table <tzdata.bin>] <lat> <lon> [YYYY-MM-DD] | - | --info\n");
        tz_reset_table();
        free(ext_buf);
        return 2;
    }

    double lat = atof(argv[argi]), lon = atof(argv[argi + 1]);
    int y, m, d;
    if (rem == 3) {
        if (sscanf(argv[argi + 2], "%d-%d-%d", &y, &m, &d) != 3) {
            fprintf(stderr, "date: YYYY-MM-DD\n");
            tz_reset_table();
            free(ext_buf);
            return 2;
        }
    } else {
        time_t now = time(NULL);
        struct tm *t = gmtime(&now);
        y = t->tm_year + 1900; m = t->tm_mon + 1; d = t->tm_mday;
    }
    tz_result_t r = tz_lookup(lat, lon, y, m, d);
    int a = abs(r.total_offset_min);
    printf("%.4f %.4f on %04d-%02d-%02d (UTC): UTC%c%d:%02d", lat, lon, y, m, d,
           r.total_offset_min < 0 ? '-' : '+', a / 60, a % 60);
    if (r.has_dst) printf("  (standard %+d min, daylight time %s)", r.std_offset_min, r.dst_active ? "in effect" : "not in effect");
    else printf("  (no daylight time here)");
    printf("\n");

    tz_reset_table();
    free(ext_buf);
    return 0;
}
