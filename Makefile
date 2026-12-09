# geotz-embedded on a PC: the command-line program and the tests.
#
#   make            build ./geotz
#   make check      the regression tests (need only a C compiler)
#   make accuracy   compare with the IANA timezone database on this computer
#                   (needs Python 3.9+ and tzdata's zone1970.tab)
#   make accuracy-daily   the same for every day of the year
CC     ?= cc
CFLAGS ?= -std=c11 -O2 -Wall -Wextra
PYTHON ?= python3
YEAR   ?= $(shell date -u +%Y)
INC    := -Iinclude -Idata

all: geotz

geotz: examples/geotz.c src/tz_lookup.c include/tz_lookup.h data/timezone_data.h
	$(CC) $(CFLAGS) $(INC) -o $@ examples/geotz.c src/tz_lookup.c -lm

test_tz_lookup: test/test_tz_lookup.c src/tz_lookup.c include/tz_lookup.h data/timezone_data.h
	$(CC) $(CFLAGS) $(INC) -o $@ test/test_tz_lookup.c src/tz_lookup.c -lm

check: test_tz_lookup
	./test_tz_lookup

accuracy: geotz
	@command -v $(PYTHON) >/dev/null 2>&1 || { echo "accuracy needs Python 3.9 or later"; exit 1; }
	$(PYTHON) tools/check_against_zoneinfo.py ./geotz --year $(YEAR)

accuracy-daily: geotz
	@command -v $(PYTHON) >/dev/null 2>&1 || { echo "accuracy-daily needs Python 3.9 or later"; exit 1; }
	$(PYTHON) tools/check_against_zoneinfo.py ./geotz --year $(YEAR) --daily

clean:
	rm -f geotz test_tz_lookup

.PHONY: all check accuracy accuracy-daily clean
