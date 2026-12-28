<div align="center">

# ESP32 Hi-Res Bluetooth Speaker: A2DP Sink with LDAC, LHDC V5, aptX HD, AAC and Samsung SSC

**Pure-playback Bluetooth audio receiver firmware for the original ESP32: A2DP sink + AVRCP + I2S DAC, with its own
Bluetooth host stack and decoders for LDAC, LHDC V5 (up to 192 kHz / 24-bit / 1000 kbps), aptX, aptX HD, AAC, SBC
(bitpool up to 250), Opus and Samsung Scalable/Seamless Codec.**

[![License: BSD-3-Clause](https://img.shields.io/badge/license-BSD--3--Clause-blue.svg)](LICENSE)
![Platform: ESP32](https://img.shields.io/badge/platform-ESP32-red.svg)
![ESP-IDF 6.1](https://img.shields.io/badge/ESP--IDF-6.1-orange.svg)
![Bluetooth A2DP](https://img.shields.io/badge/Bluetooth-A2DP%20%2B%20AVRCP-0082FC.svg)
![Hi-Res](https://img.shields.io/badge/audio-up%20to%20192%20kHz%20%2F%2024--bit-8A2BE2.svg)

[Highlights](#highlights) · [Codecs](#codecs) · [Hardware](#hardware) · [Build and flash](#build-and-flash) ·
[Performance](#performance) · [Windows PCs](#using-it-with-a-windows-pc) · [Design](#how-it-works) · [FAQ](#faq)

</div>

---

## Highlights

| | |
|---|---|
| **Every popular hi-res codec** | LDAC, LHDC V5, aptX, aptX HD, AAC, SBC, Opus and Samsung SSC on one ESP32 |
| **192 kHz / 24-bit** | LHDC V5 at 1000 kbps takes 27 % of one core, and 58 KB of heap stay free |
| **Fast decoders** | Own decoder kernels for every codec, scheduled for the ESP32's pipeline, bit-identical to the original libraries |
| **Original ESP32, no PSRAM** | 4 MB flash, 520 KB SRAM; a codec's memory is allocated only while it plays |
| **Pure playback** | A2DP sink + AVRCP only: no BLE, no DSP, no sound effects; the decoder owns a whole core |
| **Own Bluetooth host stack** | Talks to Espressif's controller over HCI; no Bluedroid or NimBLE |
| **Glitch-free buffering** | 150 ms jitter buffer kept mostly compressed, clock-drift correction without a resampler |
| **Builds from this repo** | ESP-IDF 6.1 and all decoder libraries are bundled |

## Codecs

| Codec | Sample rates | Bit depth | Bitrate | Typical sources |
|---|---|---|---|---|
| **LHDC V5** | 44.1 / 48 / 96 / **192 kHz** | 16 / 24-bit | up to 1000 kbps | Xiaomi, nubia/RedMagic, OnePlus, OPPO |
| **LDAC** | 44.1 / 48 / 88.2 / 96 kHz | 16 / 24 / 32-bit | 330 / 660 / 990 kbps | Android phones, Windows with a third-party driver |
| **Samsung SSC** | 44.1 / 48 / 96 kHz | 16 / 24-bit | 88 – 886 kbps | Galaxy phones (Scalable, Seamless HiFi, UHQ) |
| **aptX HD** | 44.1 / 48 kHz | 24-bit | 576 kbps | Android phones, Windows |
| **aptX** | 44.1 / 48 kHz | 16-bit | 352 / 384 kbps | Android phones, Windows |
| **AAC** | 44.1 / 48 kHz | 16-bit | up to 320 kbps VBR | iPhone, iPad, Mac, Android |
| **SBC** | 16 – 48 kHz | 16-bit | bitpool 2 – **250** (SBC XQ-style, up to ~1.4 Mbps) | Everything |
| **Opus** | 48 kHz | 16-bit | variable | Android (Opus and Opus 05 vendor codecs) |

The phone chooses the codec. Pick one in Android's Developer options, or let it use the best one it supports.

## Hardware

| ESP32 | PCM5102A DAC |
|---|---|
| GPIO27 | BCK |
| GPIO25 | LRCK (WS) |
| GPIO26 | DIN |
| 3V3 / GND | VIN / GND, SCK → GND |

* Any original ESP32 module with 4 MB flash (no PSRAM needed).
* BOOT button (GPIO0): short press = play/pause, hold 3 s = pairing mode for 120 s.
* The speaker shows up as **BDK SPEAKER**. Up to 8 devices are remembered; bonded devices reconnect on their own.

## Build and flash

Windows (PowerShell), from the repository root:

```powershell
esp-idf\install.ps1 esp32
tools\build_pure_sink.ps1
tools\flash_pure_sink.ps1 -Port COM7
```

Linux / macOS:

```bash
./esp-idf/install.sh esp32
. ./esp-idf/export.sh
idf.py -C native_bt/pure_sink build
idf.py -C native_bt/pure_sink -p /dev/ttyUSB0 flash monitor
```

The console runs at 921600 baud. Flashing keeps the NVS partition, so paired devices survive updates.

## Performance

Load of the decoder core (core 0, one of the two 240 MHz cores) in the complete firmware, and free heap while playing:

| Stream | First version | Now | Free heap |
|---|---|---|---|
| LHDC V5 192 kHz / 24-bit / 1000 kbps | 69 % | **27 %** | 40 → 58 KB |
| LHDC V5 192 kHz / 24-bit / 500 kbps | 52 % | **21 %** | 40 → 58 KB |
| LHDC V5 96 kHz / 24-bit / 1000 kbps | 38 % | **16 %** | 58 → 71 KB |
| LHDC V5 48 kHz / 24-bit / 1000 kbps | 22 % | **11 %** | 65 → 78 KB |
| LDAC 96 kHz / 990 kbps | 26 % | **8 %** | 71 → 78 KB |
| LDAC 96 kHz / 330 kbps | 22 % | **6 %** | 71 → 78 KB |
| SSC UHQ 96 kHz / 24-bit / 584 kbps | 40 % | **27 %** | 62 → 52 KB |
| SSC 48 kHz / 24-bit / 192 kbps | 19 % | **14 %** | 62 → 52 KB |
| aptX HD 48 kHz | 60 % | **32 %** | 94 → 96 KB |
| aptX 48 kHz | 59 % | **32 %** | 94 → 96 KB |
| AAC 48 kHz / 320 kbps | 19 % | **14 %** | 58 → 58 KB |
| AAC 44.1 kHz / 256 kbps | 17 % | **12 %** | 58 → 58 KB |
| SBC 48 kHz / 328 kbps | 11 % | **6 %** | 97 → 97 KB |
| Opus 256 kbps, 10 ms frames | 43 % | **21 %** | 49 → 65 KB |
| Opus 128 kbps, 20 ms frames | 25 % | **12 %** | 47 → 62 KB |

Measured with recorded streams that a test build of this firmware plays from flash in real time, with the Bluetooth
stack, packet queue, PCM ring and I2S output running, but without radio traffic. All streams ran without underruns. The
load moves by about 1 - 3 points with the place the linker gives code and tables, because everything runs from flash.

**Same sound:** the PCM of every decoder is bit-identical to the first version, which used the bundled libraries. This
was compared on the ESP32 with all sample rates, bit depths and bitrates, music, sweeps, tones and noise, and on a PC
with damaged packets. No codec code is in IRAM, and a codec's memory is returned when its stream closes.

**Memory:** SSC is the only codec that needs more RAM than before (11 KB). Two tables that it reads all the time are
copied to RAM while it plays; with one of them in flash, the 96 kHz load reached 47 %.

How the LHDC V5 decoder works: [docs/lhdc-v5.md](docs/lhdc-v5.md).

## Using it with a Windows PC

Windows' own Bluetooth driver offers SBC (and AAC on recent builds). For LDAC, aptX, aptX HD and AAC with control over
the codec settings, use the [Alternative A2DP Driver](https://www.bluetoothgoodies.com/a2dp/). Codec changes take
effect when you press **(Re)connect device**: the PC drops the link and connects again with the new codec. AAC needs
that driver's "with AAC support" license edition. Troubleshooting: [docs/windows-pc.md](docs/windows-pc.md).

## How it works

```mermaid
flowchart LR
    phone["Phone / PC"] -- "Bluetooth A2DP + AVRCP" --> ctrl
    subgraph esp["ESP32"]
        ctrl["BT controller<br/>(core 1)"] -- HCI --> host["native_bt host stack<br/>L2CAP · AVDTP · AVRCP<br/>(core 1)"]
        host -- "encoded packets<br/>(jitter queue)" --> dec["Codec worker<br/>LDAC · LHDC · SSC · aptX · AAC · SBC · Opus<br/>(core 0)"]
        dec -- PCM --> ring["PCM ring 64 KB"] --> i2s["I2S writer<br/>volume · drift<br/>(core 1)"]
    end
    i2s --> dac["PCM5102A"] --> spk(("Speaker"))
```

* **Jitter buffer:** about 150 ms in total, most of it still compressed in the packet queue (encoded audio is 5–10×
  smaller than PCM). Playback starts once the buffer is full and restarts the same way after an underrun.
* **Clock drift:** no resampler. The writer averages the buffered audio over ~2.5 s and drops or repeats a single
  sample when it drifts more than 20 ms from its set-point, which is capped at what the buffer can hold (at
  192 kHz the PCM ring holds 56 ms).
* **Volume:** AVRCP absolute volume, one multiply per sample.
* **Logs:** codec configuration and memory on every stream start, every AVDTP signal in hex, link events with their
  HCI reason, and a status line every 10 s (heap, buffer level, underruns, drift slips, decoder load).

The firmware design is described in [native_bt/pure_sink/README.md](native_bt/pure_sink/README.md).

## Repository layout

```
native_bt/pure_sink/          the speaker firmware (A2DP sink + AVRCP + I2S)
native_bt/src, include/       Bluetooth host stack: HCI, L2CAP, GAP, SDP, AVDTP/A2DP, AVCTP/AVRCP, security
native_bt/codecs/             codec adapters and the shared codec worker
  lhdcv5/fast/, ldac/fast/    LHDC V5 and LDAC decoders
  aptx/fast/, aac/fast/, sbc/fast/   fast versions of libfreeaptx, Helix AAC and the SBC decoder
  opus/celt/, opus/opus_dec.c        Opus CELT decoder and frame layer (SILK comes from the Opus library)
  ssc/decoder/                Samsung SSC decoder
  tools/                      generators of the tables and assembly loops
native_bt/esp32_probe/components/   ESP-IDF components that build the stack and codecs
esp-idf/                      Espressif ESP-IDF v6.1, with the original decoder libraries under
                              components/bt/host/bluedroid/external (Helix AAC, LDAC, libfreeaptx, Opus)
bt_audio_sink/main/dsp/       fixed-point helpers the stack's audio module compiles
docs/                         LHDC V5 notes, Windows PC guide
tools/                        build, flash and serial-log scripts
```

## FAQ

<details>
<summary><b>Which phones send LHDC V5 at 192 kHz?</b></summary>

Phones with LHDC V5 in their Bluetooth stack (for example recent Xiaomi, nubia/RedMagic, OnePlus and OPPO models).
Enable it in Developer options and pick 192 kHz / 24-bit and the highest bitrate there.
</details>

<details>
<summary><b>Why does my iPhone only use AAC?</b></summary>

iPhones send SBC or AAC only. AAC at 44.1 kHz is the best an iPhone can do over Bluetooth.
</details>

<details>
<summary><b>Can the decoders run on both cores?</b></summary>

They do not need to. One core does all the decoding and stays more than 60 % free with every codec; the other one
runs Bluetooth and I2S.
</details>

<details>
<summary><b>Does it work with an ESP32-S3 or C3?</b></summary>

No. Classic Bluetooth (A2DP) exists only on the original ESP32.
</details>

## Related projects

* [samsung-ssc-decoder](https://github.com/WillyBilly06/samsung-ssc-decoder): the Samsung SSC decoder on its own,
  with its bitstream documentation.
* [samsung-ssc-encoder](https://github.com/WillyBilly06/samsung-ssc-encoder): an SSC encoder.
* [LHDC-V5-Decoder](https://github.com/WillyBilly06/LHDC-V5-Decoder) and
  [LHDC-V5-Encoder](https://github.com/WillyBilly06/LHDC-V5-Encoder).

## License

BSD 3-Clause for the code written for this project (see [LICENSE](LICENSE)). ESP-IDF is Apache-2.0, and the bundled
decoder libraries keep their own licenses; see [THIRD_PARTY.md](THIRD_PARTY.md).

LDAC, LHDC, aptX, AAC and Samsung Scalable Codec are trademarks of their owners. This project is for interoperability
and personal use; check the licensing requirements before shipping a product that advertises these codecs.
