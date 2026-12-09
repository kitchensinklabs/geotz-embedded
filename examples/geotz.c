/*
 * geotz - command-line front end to tz_lookup(), for a PC.
 *
 *   geotz <lat> <lon> [YYYY-MM-DD]     one position (date in UTC, default today)
 *   geotz -                            lines of "lat lon YYYY-MM-DD" on stdin,
 *                                      one line of "total std dst has_dst dst_active" each
 *
 * License: BSD 3-Clause (see LICENSE)
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "tz_lookup.h"

int main(int argc, char **argv)
{
    if (argc == 2 && !strcmp(argv[1], "-")) {
        double lat, lon;
        int y, m, d;
        while (scanf("%lf %lf %d-%d-%d", &lat, &lon, &y, &m, &d) == 5) {
            tz_result_t r = tz_lookup(lat, lon, y, m, d);
            printf("%d %d %d %d %d\n", r.total_offset_min, r.std_offset_min, r.dst_offset_min, r.has_dst, r.dst_active);
        }
        return 0;
    }
    if (argc != 3 && argc != 4) {
        fprintf(stderr, "usage: geotz <lat> <lon> [YYYY-MM-DD]   |   geotz -   (lines of \"lat lon YYYY-MM-DD\" on stdin)\n");
        return 2;
    }
    double lat = atof(argv[1]), lon = atof(argv[2]);
    int y, m, d;
    if (argc == 4) {
        if (sscanf(argv[3], "%d-%d-%d", &y, &m, &d) != 3) { fprintf(stderr, "date: YYYY-MM-DD\n"); return 2; }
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
    return 0;
}
