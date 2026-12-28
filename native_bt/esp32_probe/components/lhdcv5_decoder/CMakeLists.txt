# LHDC V5 decoder: native codec-worker adapter + decoder (codecs/lhdcv5/fast). All code and tables stay in flash (no IRAM); decoder
# memory is allocated when an LHDC stream opens and freed when it closes.
if(CMAKE_BUILD_EARLY_EXPANSION)
    idf_component_register(REQUIRES native_bt codec_core PRIV_REQUIRES esp_hw_support esp_rom)
    return()
endif()
if(NOT DBT_PROBE_LHDC_BUILD)
    idf_component_register()
    return()
endif()
get_filename_component(workspace "${CMAKE_CURRENT_LIST_DIR}/../../../.." ABSOLUTE)
set(owned "${workspace}/native_bt/codecs/lhdcv5")
set(fast "${owned}/fast")
idf_component_register(SRCS "${owned}/dbt_lhdcv5_codec.c"
    "${fast}/lhdc_dec.c" "${fast}/lhdc_kernels.c" "${fast}/lhdc_tables.c" "${fast}/lhdc_loops_lx6.S" "${fast}/lhdc_fft_lx6.S"
    INCLUDE_DIRS "${owned}" PRIV_INCLUDE_DIRS "${fast}"
    REQUIRES native_bt codec_core PRIV_REQUIRES esp_hw_support esp_rom)
target_compile_options(${COMPONENT_LIB} PRIVATE $<$<COMPILE_LANGUAGE:C>:-std=gnu11 -fwrapv -O2>)
# DBT_LHDC_QUALITY: per-frame quality counters for the adapter.
target_compile_definitions(${COMPONENT_LIB} PRIVATE DBT_LHDC_QUALITY=1)
