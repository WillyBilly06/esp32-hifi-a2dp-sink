# Standalone SDK SBC backend

The owned wrapper and worker build only the existing SDK's SBC codec sources.
They do not use Bluedroid's A2DP wrapper, protocol state, scheduler or public APIs.
The codec files remain in `esp-idf/components/bt/host/bluedroid/external/sbc/decoder`;
their per-file Open Interface/AOSP copyright and Apache-2.0 notices remain intact.
BTstack is not a dependency.

`prepare_port.py` generates the frame decoder under the reusable build directory,
with the calls of the sample reader going to `fast/sbc_fast.c`, preserving the
original notices and recording original/generated hashes. The SDK is unchanged.

`fast/` holds the sample reader and the synthesis filter bank with the same
results as the SDK's: `sbc_fast.c` in C, `sbc_loops_lx6.S` for the ESP32 (written
by `../tools/gen_sbc_lx6.py`, like the constants in `sbc_window.c`).

Run the normal core tests, then `test_sbc_linux.py` for actual encoded-frame PCM,
allocation and sanitizer tests. `build_probe.ps1 -WithSbc` compiles this component;
`-WithAudioProbe -WithClassicSecurity -TestPeer <address>` enables the restricted
PCM-counter diagnostic. See `docs/SBC_PIPELINE.md` for evidence and limits.
