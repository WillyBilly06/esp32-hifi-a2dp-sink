# pure_sink — BDK SPEAKER pure playback firmware

A minimal Bluetooth Classic A2DP speaker for the original ESP32 (4 MB flash, no
PSRAM, PCM5102A DAC) built on the in-house `native_bt` host stack. It only
plays audio: there are no sound effects, diagnostics or JSON output. The branches `one-core`, `dsp` and `dsp-one-core`
hold the other three versions (see the main README).

## Architecture

In this branch everything runs on core 0; read core 1 as core 0 in the picture.

```
phone ──BR/EDR──> ESP32 controller (VHCI, core 1)
                     │ HCI
                     ▼
          host owner task (app_main, core 1, prio 20)  ── single event loop
          ├─ native_bt runtime: HCI, ACL, L2CAP, HCI flow control
          ├─ GAP: "BDK SPEAKER", CoD 0x240414, discoverable/connectable
          ├─ Classic security: SSP just works, link keys in NVS ("native_bonds")
          ├─ SDP server: A2DP Sink + AVRCP CT/TG records
          ├─ AVRCP: passthrough keys, absolute volume (target), metadata/play status
          └─ A2DP/AVDTP acceptor ── encoded media queue (codec worker)
                                          │
          decoder task (core 0, prio 19)  ▼  dbt_codec_worker_step()
          SBC (bitpool <= 250) / AAC / aptX / aptX HD / aptX LL / LDAC / LHDC V5 / Opus / Opus05 / SSC
                                          │ PCM (S16/S24/S32, mono/stereo)
                                          ▼  audio_out_pcm(): 32-bit stereo slots × volume (skipped at 100 %)
                 6 DMA buffers of 480 frames (22.5 KB, allocated once at startup)
                              audio clock (APLL) tuned to follow the phone
                                          ▼
                 I2S1 std Philips, master, APLL → PCM5102A
                 BCLK GPIO27, LRCK GPIO25, DATA GPIO26 (no MCLK)
```

* **Back-pressure**: the worker runs in deferred-PCM mode. The PCM hook writes up to 480 frames into the DMA buffers or returns
  `DBT_BUSY`; the I2S interrupt wakes the decoder when half of the buffers are empty, so it decodes several frames in a row
  instead of waking up for each one. HCI receive credits are limited to the free space of the packet queue while streaming, so a
  full queue throttles the phone instead of dropping packets.
* **Packet queue**: up to 40 KB of instruction RAM, which takes aligned 32-bit accesses only and is of no use to anything else.
  The packets lie back to back (about 300 ms of LHDC at 1000 kbps); the decoder gets each one as a copy. No code runs from there.
  If there is not enough of it, the queue goes to normal memory.
* **Host in batches**: while music plays, audio packets gather in the receive queue (8 KB, also in instruction RAM) and wake the
  host only four at a time or after 20 ms. A wakeup that brought nothing but audio takes a short path through the event loop; the
  full round over all services runs at least every 100 ms and at once for everything else.
* **Jitter buffer (180 ms)**: the DMA buffers (15 ms at 192 kHz, 60 ms at 48 kHz) plus the encoded packets still queued for the
  decoder. Encoded audio is 5-10x smaller than PCM, so nearly all of the reserve stays compressed. Playback (re)starts once
  180 ms are buffered in total. An underrun plays zeros (the driver clears every buffer after it was played), and the output
  buffers again. The 180 ms is also the AVDTP delay report, sent right after the codec is configured, so video stays in sync.
* **Clock drift**: the samples are never touched. The output keeps a slow moving
  average of the total buffered audio (~2.5 s time constant, so Bluetooth bursts
  are ignored) and tunes the APLL, the clock of the I2S output, so that the average
  returns to its set-point: 8 ppm per millisecond, at most ±300 ppm (0.5 cent), in
  steps of about 1.5 ppm. Every decoded sample reaches the DAC exactly once. Only
  chip revision 0, whose APLL has no fine divider, and a failed APLL setup fall back
  to dropping or repeating single stereo frames (`slips` in the log).
* **One I2S channel**: it is created at startup, and another sample rate only changes
  its clock. Its DMA buffers therefore never split the heap between two codecs.
* **Volume**: AVRCP absolute volume 0..127 maps to mute / −50 dB … 0 dB
  (dB-linear), applied as one integer multiply per sample.
* **Pairing**: discoverable whenever no phone holds an encrypted link; always
  connectable so bonded phones reconnect. New pairing is accepted while no
  other phone is connected. Up to 8 bonds; the 9th replaces the oldest slot.
* **Button (GPIO0/BOOT)**: short press = AVRCP play/pause; hold 3 s = pairing
  mode for 120 s (disconnects the current phone and stays discoverable).
* **BLE**: the controller runs in dual mode with room for one BLE connection, so BLE services can be added; this firmware does not
  advertise. A BLE scan remembers 20 devices (`CONFIG_BTDM_SCAN_DUPL_CACHE_SIZE`).

## Files

| File | Purpose |
| --- | --- |
| `CMakeLists.txt` | Project; pulls the shared components from `../esp32_probe/components` via `EXTRA_COMPONENT_DIRS`, sets `DBT_PROBE_SSC_BUILD=ON` |
| `sdkconfig.defaults` | Controller-only BTDM, core layout, 4 MB flash (QIO), UART0 921600, `I2S_ISR_IRAM_SAFE`, stack sizes |
| `partitions.csv` | nvs 0x9000/0x6000 (unchanged → bonds survive), phy_init 0xf000, factory app 0x10000 (3.9 MB) |
| `main/main.c` | Controller + VHCI transport, runtime/GAP setup, host owner loop, visibility policy, button, logging |
| `main/bt_security.c` | Classic SSP policy and NVS bond store (`native_bonds` namespace) |
| `main/bt_sdp.c` | SDP records (A2DP Sink, AVRCP CT/TG) |
| `main/a2dp_sink.c` | Endpoints, validators and codec ops, codec worker, decoder task, codec logging, credit policy, delay reports |
| `main/sink_avrcp.c` | AVRCP controller/target: keys, absolute volume, metadata |
| `main/audio_out.c` | Output into the I2S DMA buffers, volume, buffering, clock tuning |
| `main/sound.c`, `main/sound_lx6.S` | Deep bass and loudness, a sound stage of `audio_out` |
| `main/button.c` | GPIO0 short/long press |


## Build and flash

From the repository root (Windows PowerShell):

```powershell
esp-idf\install.ps1 esp32        # once
tools\build_pure_sink.ps1                  # builds and checks the image fits the factory partition
tools\flash_pure_sink.ps1 -Port COM7       # keeps NVS, so pairings survive
```

Linux / macOS:

```bash
./esp-idf/install.sh esp32        # once
. ./esp-idf/export.sh
idf.py -C native_bt/pure_sink build
idf.py -C native_bt/pure_sink -p /dev/ttyUSB0 flash monitor
```

The shared `native_bt` component points the SDK's size check at an `ota_1` slot this layout does not have. That
prints a harmless warning; the build script checks the image against the factory partition instead.

Do **not** use `erase_flash` if you want to keep pairings: NVS is at 0x9000–0xEFFF. There is no `otadata`
partition, so the bootloader always starts the factory app at 0x10000. Console: 921600 baud
(`idf.py monitor -b 921600`, or `python tools/serial_log.py COM7 60 log.txt`).

## Log lines

* boot / BT ready / codec open / codec close: `heap[...]: free, min, largest`
* connect, disconnect, pairing, bond stored, discoverability changes
* `configured:` / `codec changed:` / `reconfigured:` / `stream start:` with codec,
  rate, S16/S24/S32, channels, decoded fields and the raw CIE in hex
* in-band: SBC bitpool, LDAC frame size → kbps/quality, SSC bitrate index → kbps
  (logged on change, at most once per second)
* AVDTP state changes, I2S start/stop, underruns (rate limited)
* every AVDTP signal in both directions with its body in hex (`AVDTP <- SET_CONFIGURATION ...`,
  `AVDTP -> GET_ALL_CAPABILITIES accept ...`), rejects as warnings
* HCI link events: disconnect reason (`0x13` = the peer ended it, `0x16` = we did), failed connections
* AVRCP connect, absolute volume, play status, now playing
* every 10 s while streaming (60 s idle): heap (free, minimum of this stream, largest block), decoder/host stack free,
  codec working set, output level/target, volume, underruns, clock tuning (ppm) and
  slips, encoded audio queued (ms), media packets lost by the phone (gaps in the RTP
  sequence), dropped and rejected, decoder core load

Using the speaker with a Windows PC (codec switching, AAC, troubleshooting): see
[docs/windows-pc.md](../../docs/windows-pc.md).

## Intentionally left out

BLE (advertising, GATT, LE SMP, BLE control/OTA), RFCOMM/SPP, HFP/SCO,
EQ/limiter/FIR/dither/volume ramps, DSP assist, startup sounds, LEDs, SPIFFS,
OTA and rollback, signal analysis, profilers, ingress/dispatch traces, JSON
diagnostics, speaker-initiated reconnection to the last phone (the phone
reconnects to the bonded speaker; tap it in the phone's Bluetooth list or let
the phone auto-connect), multi-point, and a resampler (drift is handled by the
audio clock).

The controller still runs in dual mode (`BTDM`) because the host's controller
bring-up requires it (`DBT_FAULT_NOT_DUAL_MODE`) and the GAP setup writes LE
advertising data/parameters; advertising is never enabled.
