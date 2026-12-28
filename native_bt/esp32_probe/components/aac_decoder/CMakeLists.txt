# Standalone guarded AAC-LC codec only. The Bluetooth controller/host component
# is not a dependency; codec_core supplies the single owned worker framework.
if(CMAKE_BUILD_EARLY_EXPANSION)
    idf_component_register(REQUIRES native_bt codec_core)
    return()
endif()
get_filename_component(workspace "${CMAKE_CURRENT_LIST_DIR}/../../../.." ABSOLUTE)
set(owned "${workspace}/native_bt/codecs/aac")
set(helix "${workspace}/esp-idf/components/bt/host/bluedroid/external/libaac-lc/libhelix_aac")
if(NOT EXISTS "${helix}/aacdec.c")
    message(FATAL_ERROR "The existing SDK AAC decoder sources were not found")
endif()
idf_build_get_property(python PYTHON)
execute_process(COMMAND "${python}" "${owned}/prepare_port.py" --source "${helix}/aacdec.c"
    --output "${CMAKE_CURRENT_BINARY_DIR}/port" RESULT_VARIABLE port_result OUTPUT_QUIET)
if(NOT port_result EQUAL 0)
    message(FATAL_ERROR "The source-pinned guarded AAC decoder could not be generated")
endif()
set(aac_sdk_units
    "${CMAKE_CURRENT_BINARY_DIR}/port/aacdec_guarded.c"
    "${helix}/aactabs.c" "${helix}/bitstream.c" "${helix}/buffers.c"
    "${CMAKE_CURRENT_BINARY_DIR}/port/decelmnt_guarded.c" "${helix}/filefmt.c" "${helix}/hufftabs.c"
    "${CMAKE_CURRENT_BINARY_DIR}/port/noiseless_guarded.c" "${helix}/pns.c" "${helix}/tns.c" "${helix}/trigtabs.c")
# spectrum decoding, stereo, transform and output: same results, made for this processor
set(aac_fast "${owned}/fast/aac_spectrum.c" "${owned}/fast/aac_loops_lx6.S" "${owned}/fast/aac_synth.c" "${owned}/fast/aac_codes.c")
idf_component_register(SRCS ${aac_fast} "${owned}/dbt_aac_decoder.c" "${owned}/dbt_aac_transport.c" ${aac_sdk_units}
    INCLUDE_DIRS "${owned}" PRIV_INCLUDE_DIRS "${owned}/fast" "${helix}"
    REQUIRES native_bt codec_core)
target_compile_definitions(${COMPONENT_LIB} PRIVATE ESP32=1 USE_DEFAULT_STDLIB AAC_MAX_NCHANS=2)
# Match the working Bluedroid decoder optimization profile, independently of
# the compact host/platform profile. Keep the audited arithmetic guards.
target_compile_options(${COMPONENT_LIB} PRIVATE -O2 $<$<COMPILE_LANGUAGE:C>:-std=c11> -fwrapv)
