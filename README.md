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

> **Branch `dsp-one-core`:** with deep bass and loudness (`native_bt/pure_sink/main/sound.c`), everything on core 0. The [other versions](#four-versions) are in their own branches.

## Highlights

| | |
|---|---|
| **Every popular hi-res codec** | LDAC, LHDC V5, aptX, aptX HD, AAC, SBC, Opus and Samsung SSC on one ESP32 |
| **192 kHz / 24-bit** | LHDC V5 at 1000 kbps takes 28 % of one core, and 140 KB of heap stay free while it streams |
| **Fast decoders** | Own decoder kernels for every codec, scheduled for the ESP32's pipeline, bit-identical to the original libraries |
| **Original ESP32, no PSRAM** | 4 MB flash, 520 KB SRAM; a codec's memory is allocated only while it plays |
| **Pure playback** | A2DP sink + AVRCP: at full volume every bit of the decoder reaches the DAC, no DSP and no effects ([versions with bass and loudness](#four-versions) exist) |
| **One core is enough** | Bluetooth, decoder and output also fit on a single core, and half of it stays free at 192 kHz / 1000 kbps |
| **Own Bluetooth host stack** | Talks to Espressif's controller over HCI; no Bluedroid or NimBLE |
| **Glitch-free buffering** | 180 ms jitter buffer kept compressed; the audio clock follows the phone, so no sample is ever dropped or repeated |
| **Builds from this repo** | ESP-IDF 6.1 and all decoder libraries are bundled |

## Four versions

The same firmware in four branches. All of them play every codec.

| Branch | Cores | Sound | CPU left at LHDC V5 192 kHz / 1000 kbps | Free heap |
|---|---|---|---|---|
| [`main`](https://github.com/WillyBilly06/esp32-hifi-a2dp-sink) | 2 | bit-exact | 74 % of core 0, 86 % of core 1 | 140 KB |
| [`one-core`](https://github.com/WillyBilly06/esp32-hifi-a2dp-sink/tree/one-core) | 1 | bit-exact | 53 % of the only core | 156 KB |
| [`dsp`](https://github.com/WillyBilly06/esp32-hifi-a2dp-sink/tree/dsp) | 2 | deep bass + loudness | 68 % of core 0, 86 % of core 1 | 139 KB |
| [`dsp-one-core`](https://github.com/WillyBilly06/esp32-hifi-a2dp-sink/tree/dsp-one-core) | 1 | deep bass + loudness | 46 % of the only core | 155 KB |

Measured over Bluetooth with a phone that streams noise, which is as much work for the codec as music.

* **Bit-exact:** at full volume the DAC gets exactly the samples of the decoder; below that, one multiply sets the volume.
* **Deep bass + loudness:** +6 dB below about 100 Hz and up to +6 dB of volume, as far as the loudest peak of the song leaves
  room. Nothing clips, and the level does not pump. Set the values in `native_bt/pure_sink/main/sound.h` of these branches.
* **One core:** the second core is off (`CONFIG_FREERTOS_UNICORE`), and the 32 KB of its flash cache join the packet queue.
  To keep the second core for your own code instead, use `main`: core 1 only runs Bluetooth there.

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
| LHDC V5 192 kHz / 24-bit / 1000 kbps | 69 % | **28 %** | 39 → 148 KB |
| LHDC V5 192 kHz / 24-bit / 500 kbps | 52 % | **22 %** | 39 → 148 KB |
| LHDC V5 96 kHz / 24-bit / 1000 kbps | 38 % | **17 %** | 57 → 160 KB |
| LHDC V5 48 kHz / 24-bit / 1000 kbps | 22 % | **11 %** | 63 → 167 KB |
| LDAC 96 kHz / 990 kbps | 26 % | **10 %** | 70 → 167 KB |
| LDAC 96 kHz / 330 kbps | 22 % | **8 %** | 70 → 167 KB |
| SSC UHQ 96 kHz / 24-bit / 584 kbps | 40 % | **25 %** | 61 → 142 KB |
| SSC 48 kHz / 24-bit / 192 kbps | 19 % | **12 %** | 61 → 142 KB |
| aptX HD 48 kHz | 60 % | **32 %** | 92 → 170 KB |
| aptX 48 kHz | 59 % | **32 %** | 92 → 170 KB |
| AAC 48 kHz / 320 kbps | 19 % | **11 %** | 57 → 148 KB |
| AAC 44.1 kHz / 256 kbps | 17 % | **9 %** | 57 → 148 KB |
| SBC 48 kHz / 328 kbps | 11 % | **7 %** | 94 → 172 KB |
| Opus 256 kbps, 10 ms frames | 43 % | **17 %** | 47 → 141 KB |
| Opus 128 kbps, 20 ms frames | 25 % | **10 %** | 46 → 138 KB |

Measured with recorded streams that a test build of this firmware plays from flash in real time, with the Bluetooth
stack, packet queue and I2S output running, but without a phone; a connected phone takes about 7 KB more heap. All streams ran
without underruns, on two cores and on one. The load moves by about 1 - 3 points with the place the linker gives code and
tables, because everything runs from flash. 1 KB is 1024 bytes.

**Same sound:** the PCM of every decoder is bit-identical to the first version, which used the bundled libraries, with
one deliberate exception: LHDC V5 now uses the exact window of the encoder, which removes 16 - 38 dB of distortion
([details](docs/lhdc-v5.md#the-synthesis-window)). This
was compared on the ESP32 with all sample rates, bit depths and bitrates, music, sweeps, tones and noise, and on a PC
with damaged packets. No codec code is in IRAM, and a codec's memory is returned when its stream closes.

**Memory:** the packet queue and the receive queue lie in instruction RAM that nothing else can use (it takes whole 32-bit
words only), the decoder writes straight into the DMA buffers of the I2S, and there is no PCM ring and no output task.

**Flash:** the firmware reads the flash with four data lines (QIO). Everything runs from there, so every cache miss gets
shorter. The boot loader stays with two lines if a chip refuses; for a module that has not all four lines wired set
`CONFIG_ESPTOOLPY_FLASHMODE_DIO=y`.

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
        host -- "encoded packets<br/>(jitter queue)" --> dec["Codec worker<br/>LDAC · LHDC · SSC · aptX · AAC · SBC · Opus<br/>volume (core 0)"]
        dec -- "32-bit PCM" --> i2s["I2S DMA buffers<br/>clock follows the phone"]
    end
    i2s --> dac["PCM5102A"] --> spk(("Speaker"))
```

* **Jitter buffer:** about 180 ms in total, most of it still compressed in the packet queue (encoded audio is 5–10×
  smaller than PCM). Playback starts once the buffer is full and restarts the same way after an underrun.
* **Clock drift:** the output averages the buffered audio over ~2.5 s and tunes the audio clock (APLL) by a few
  millionths to keep it constant. Every decoded sample reaches the DAC exactly once, without a resampler.
* **Volume:** AVRCP absolute volume, one multiply per sample.
* **Logs:** codec configuration and memory on every stream start, every AVDTP signal in hex, link events with their
  HCI reason, and a status line every 10 s (heap, buffer level, underruns, clock tuning, lost packets, decoder load).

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

They do not need to: with every codec one core does all the decoding and has more than 60 % left. Even Bluetooth, decoder and
output together fit on one core, see [Four versions](#four-versions).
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
