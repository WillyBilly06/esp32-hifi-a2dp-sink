if(CMAKE_BUILD_EARLY_EXPANSION)
    idf_component_register(REQUIRES native_bt codec_core)
    return()
endif()
get_filename_component(workspace "${CMAKE_CURRENT_LIST_DIR}/../../../.." ABSOLUTE)
set(codec "${workspace}/esp-idf/components/bt/host/bluedroid/external/sbc/decoder")
set(owned "${workspace}/native_bt/codecs/sbc")
idf_build_get_property(python PYTHON)
execute_process(COMMAND "${python}" "${owned}/prepare_port.py" --source "${codec}/srce"
                --output "${CMAKE_CURRENT_BINARY_DIR}/port" RESULT_VARIABLE port_result OUTPUT_QUIET)
if(NOT port_result EQUAL 0)
    message(FATAL_ERROR "Standalone SBC arithmetic port requires source review")
endif()
idf_component_register(
    SRCS "${owned}/dbt_sbc_decoder.c" "${owned}/dbt_sbc_codec.c"
         "${codec}/srce/alloc.c" "${codec}/srce/bitalloc-sbc.c" "${codec}/srce/bitalloc.c"
         "${codec}/srce/bitstream-decode.c" "${codec}/srce/decoder-oina.c" "${codec}/srce/decoder-private.c"
         "${CMAKE_CURRENT_BINARY_DIR}/port/decoder-sbc.c" "${codec}/srce/dequant.c" "${codec}/srce/framing-sbc.c"
         "${codec}/srce/framing.c" "${codec}/srce/oi_codec_version.c"
         "${owned}/fast/sbc_fast.c" "${owned}/fast/sbc_loops_lx6.S" "${owned}/fast/sbc_window.c"
    INCLUDE_DIRS "${owned}"
    PRIV_INCLUDE_DIRS "${owned}/fast" "${owned}/port" "${codec}/include" "${codec}/srce"
    REQUIRES native_bt codec_core
)
# Match the working Bluedroid decoder optimization profile, independently of
# the compact host/platform profile. Keep the audited arithmetic guards.
target_compile_options(${COMPONENT_LIB} PRIVATE -O2 $<$<COMPILE_LANGUAGE:C>:-std=c11> -fwrapv)
