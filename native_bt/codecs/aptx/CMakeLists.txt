# Codec-only component; its consumer must separately provide dbt_codec.c and
# the independently authored native AVDTP types. No protocol wrapper is linked.
if(CMAKE_BUILD_EARLY_EXPANSION)
    idf_component_register()
    return()
endif()
idf_component_register(SRCS "dbt_aptx.c" "fast/aptx_dec.c" "fast/aptx_kernels.c" "fast/aptx_tables.c" "fast/aptx_loops_lx6.S"
    INCLUDE_DIRS "." "../common" "../../include"
    PRIV_INCLUDE_DIRS "fast")
