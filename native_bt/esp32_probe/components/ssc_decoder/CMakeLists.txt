# Samsung Scalable Codec (SSC) decoder: native codec-worker adapter + portable C99 decoder library.
# All code and tables stay in flash (no IRAM); decoder state is allocated only while an SSC stream is open.
if(CMAKE_BUILD_EARLY_EXPANSION)
    idf_component_register(REQUIRES native_bt codec_core PRIV_REQUIRES heap)
    return()
endif()
if(NOT DBT_PROBE_SSC_BUILD)
    idf_component_register()
    return()
endif()
get_filename_component(workspace "${CMAKE_CURRENT_LIST_DIR}/../../../.." ABSOLUTE)
set(owned "${workspace}/native_bt/codecs/ssc")
set(decoder "${owned}/decoder")
set(ssc_units
    "${decoder}/ssc_alloc.c"
    "${decoder}/ssc_bands.c"
    "${decoder}/ssc_band_kernels.c"
    "${decoder}/ssc_cwrs.c"
    "${decoder}/ssc_decoder.c"
    "${decoder}/ssc_ec.c"
    "${decoder}/ssc_energy.c"
    "${decoder}/ssc_synth.c"
    "${decoder}/ssc_synth_kernels.c"
    "${decoder}/ssc_synth_tables.c"
    "${decoder}/ssc_tables.c"
)
idf_component_register(SRCS "${owned}/dbt_ssc_codec.c" ${ssc_units} "${decoder}/ssc_bands_lx6.S" "${decoder}/ssc_synth_lx6.S"
    INCLUDE_DIRS "${owned}" "${decoder}"
    REQUIRES native_bt codec_core PRIV_REQUIRES heap)
target_compile_options(${COMPONENT_LIB} PRIVATE $<$<COMPILE_LANGUAGE:C>:-std=gnu11 -O2 -fwrapv -fsingle-precision-constant -fno-math-errno>)
set_source_files_properties(${ssc_units} PROPERTIES COMPILE_OPTIONS "-Wno-error")
