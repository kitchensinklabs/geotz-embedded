# ESP-IDF component. Put this directory under your project's components/
# (or add it with EXTRA_COMPONENT_DIRS) and #include "tz_lookup.h".
idf_component_register(SRCS "src/tz_lookup.c"
                       INCLUDE_DIRS "include"
                       PRIV_INCLUDE_DIRS "data")
