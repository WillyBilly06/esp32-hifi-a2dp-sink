# LDAC decoder: native codec-worker adapter + decoder (codecs/ldac/fast). All code and tables stay in flash (no IRAM); decoder memory is
# allocated when an LDAC stream opens and freed when it closes.
if(CMAKE_BUILD_EARLY_EXPANSION)
    idf_component_register(REQUIRES native_bt codec_core)
    return()
endif()
get_filename_component(workspace "${CMAKE_CURRENT_LIST_DIR}/../../../.." ABSOLUTE)
set(owned "${workspace}/native_bt/codecs/ldac")
set(fast "${owned}/fast")
idf_component_register(SRCS "${owned}/dbt_ldac.c" "${owned}/dbt_ldac_decoder.c"
    "${fast}/ldac_dec.c" "${fast}/ldac_kernels.c" "${fast}/ldac_tables.c" "${fast}/ldac_loops_lx6.S" "${fast}/ldac_fft_lx6.S"
    INCLUDE_DIRS "${owned}" PRIV_INCLUDE_DIRS "${fast}"
    REQUIRES native_bt codec_core)
# The float operations must not be fused (the output is bit-identical to the reference decoder).
target_compile_options(${COMPONENT_LIB} PRIVATE $<$<COMPILE_LANGUAGE:C>:-O2 -std=gnu11 -ffp-contract=off -fwrapv>)
