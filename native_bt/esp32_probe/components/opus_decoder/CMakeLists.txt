if(CMAKE_BUILD_EARLY_EXPANSION)
    idf_component_register(REQUIRES native_bt codec_core)
    return()
endif()
get_filename_component(native_root "${CMAKE_CURRENT_LIST_DIR}/../../.." ABSOLUTE)
get_filename_component(workspace_root "${native_root}/.." ABSOLUTE)
set(opus_root "${workspace_root}/esp-idf/components/bt/host/bluedroid/external/opus")
# The probe's exact PCM oracle mirrors this SDK arithmetic-profile selection.
# Refuse a stale oracle if an SDK update changes the selection rule.
file(READ "${opus_root}/celt/arch.h" opus_arch_profile)
string(REPLACE "\r\n" "\n" opus_arch_profile "${opus_arch_profile}")
set(expected_opus_profile "#if defined(__x86_64__) || defined(__LP64__) || defined(_WIN64)\n#define OPUS_FAST_INT64 1\n#else\n#define OPUS_FAST_INT64 0\n#endif")
string(FIND "${opus_arch_profile}" "${expected_opus_profile}" opus_profile_index)
if(opus_profile_index LESS 0)
    message(FATAL_ERROR "Opus arithmetic selection changed; regenerate and verify the probe PCM oracles")
endif()
# Decoder only. The CELT layer is in codecs/opus/celt (same output, made for this processor).
set(opus_units
    "${opus_root}/src/opus.c"
    "${opus_root}/celt/celt.c"
    "${opus_root}/celt/entcode.c"
    "${opus_root}/celt/entdec.c"
    "${opus_root}/celt/entenc.c"
    "${opus_root}/celt/mathops.c"
    "${opus_root}/celt/modes.c"
    "${opus_root}/celt/pitch.c"
    "${opus_root}/celt/celt_lpc.c"
    "${opus_root}/silk/CNG.c"
    "${opus_root}/silk/code_signs.c"
    "${opus_root}/silk/init_decoder.c"
    "${opus_root}/silk/decode_core.c"
    "${opus_root}/silk/decode_frame.c"
    "${opus_root}/silk/decode_parameters.c"
    "${opus_root}/silk/decode_indices.c"
    "${opus_root}/silk/decode_pulses.c"
    "${opus_root}/silk/decoder_set_fs.c"
    "${opus_root}/silk/dec_API.c"
    "${opus_root}/silk/gain_quant.c"
    "${opus_root}/silk/NLSF_decode.c"
    "${opus_root}/silk/PLC.c"
    "${opus_root}/silk/shell_coder.c"
    "${opus_root}/silk/tables_gain.c"
    "${opus_root}/silk/tables_LTP.c"
    "${opus_root}/silk/tables_NLSF_CB_NB_MB.c"
    "${opus_root}/silk/tables_NLSF_CB_WB.c"
    "${opus_root}/silk/tables_other.c"
    "${opus_root}/silk/tables_pitch_lag.c"
    "${opus_root}/silk/tables_pulses_per_block.c"
    "${opus_root}/silk/NLSF_unpack.c"
    "${opus_root}/silk/stereo_MS_to_LR.c"
    "${opus_root}/silk/bwexpander_32.c"
    "${opus_root}/silk/bwexpander.c"
    "${opus_root}/silk/decode_pitch.c"
    "${opus_root}/silk/lin2log.c"
    "${opus_root}/silk/log2lin.c"
    "${opus_root}/silk/LPC_analysis_filter.c"
    "${opus_root}/silk/LPC_inv_pred_gain.c"
    "${opus_root}/silk/table_LSF_cos.c"
    "${opus_root}/silk/NLSF2A.c"
    "${opus_root}/silk/NLSF_stabilize.c"
    "${opus_root}/silk/pitch_est_tables.c"
    "${opus_root}/silk/resampler.c"
    "${opus_root}/silk/resampler_down2_3.c"
    "${opus_root}/silk/resampler_down2.c"
    "${opus_root}/silk/resampler_private_AR2.c"
    "${opus_root}/silk/resampler_private_down_FIR.c"
    "${opus_root}/silk/resampler_private_IIR_FIR.c"
    "${opus_root}/silk/resampler_private_up2_HQ.c"
    "${opus_root}/silk/resampler_rom.c"
    "${opus_root}/silk/sort.c"
    "${opus_root}/silk/sum_sqr_shift.c"
    "${opus_root}/silk/stereo_decode_pred.c"
    "${opus_root}/silk/LPC_fit.c"
)
set(celt "${native_root}/codecs/opus/celt")
set(celt_units "${celt}/celt_kernels.c" "${celt}/celt_dec.c" "${native_root}/codecs/opus/opus_dec.c" "${celt}/celt_tables.c")
idf_component_register(SRCS "${celt}/celt_bands_dec.c" "${celt}/celt_kernels_lx6.S" ${celt_units} ${opus_units}
    "${native_root}/codecs/opus/scratch/dbt_opus_scratch.c"
    "${native_root}/codecs/opus/dbt_opus.c"
    REQUIRES native_bt codec_core
    INCLUDE_DIRS "${native_root}/codecs/opus" "${native_root}/codecs/common"
    PRIV_INCLUDE_DIRS "config" "${native_root}/include" "${opus_root}/include" "${opus_root}" "${opus_root}/silk" "${opus_root}/silk/fixed" "${opus_root}/celt" "${opus_root}/dnn")
set_source_files_properties(${opus_units} ${celt_units} "${celt}/celt_bands_dec.c" PROPERTIES COMPILE_OPTIONS "-include;${native_root}/codecs/opus/scratch/dbt_opus_scratch_override.h;-Wno-error")
target_compile_definitions(${COMPONENT_LIB} PRIVATE HAVE_CONFIG_H)
# Match the working Bluedroid decoder optimization profile, independently of
# the compact host/platform profile. Keep the audited arithmetic guards.
target_compile_options(${COMPONENT_LIB} PRIVATE -O2 -fwrapv)
