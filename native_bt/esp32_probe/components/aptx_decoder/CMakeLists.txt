# aptX / aptX HD decoder: native codec-worker adapter + decoder (codecs/aptx/fast, derived from freeaptx, LGPL). All code and tables stay
# in flash (no IRAM); decoder memory is allocated when an aptX stream opens and freed when it closes.
if(CMAKE_BUILD_EARLY_EXPANSION)
    idf_component_register(REQUIRES native_bt codec_core)
    return()
endif()
get_filename_component(workspace "${CMAKE_CURRENT_LIST_DIR}/../../../.." ABSOLUTE)
set(owned "${workspace}/native_bt/codecs/aptx")
set(fast "${owned}/fast")
idf_component_register(SRCS "${owned}/dbt_aptx.c" "${fast}/aptx_dec.c" "${fast}/aptx_kernels.c" "${fast}/aptx_tables.c" "${fast}/aptx_loops_lx6.S"
    INCLUDE_DIRS "${owned}" PRIV_INCLUDE_DIRS "${fast}" REQUIRES native_bt codec_core)
target_compile_options(${COMPONENT_LIB} PRIVATE $<$<COMPILE_LANGUAGE:C>:-O2 -std=gnu11 -fwrapv>)
# The existing compact adapter has two GCC indentation warnings; their control
# flow is explicit and host-tested.
set_source_files_properties("${owned}/dbt_aptx.c" PROPERTIES COMPILE_OPTIONS "-Wno-error=misleading-indentation")

if(DBT_PROBE_APTX_SNAPSHOT)
    target_compile_definitions(${COMPONENT_LIB} PRIVATE DBT_APTX_SNAPSHOT=1)
endif()
