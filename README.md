<div align="center">

# ESP32 Hi-Res Bluetooth Speaker

**LDAC, LHDC V5, aptX HD, AAC, Samsung SSC and Opus on a plain ESP32 with a small I2S DAC. Up to 192 kHz / 24-bit / 1000 kbps, with
74 % of the decoder core and 145 KB of RAM still free.**

[![License: BSD-3-Clause](https://img.shields.io/badge/license-BSD--3--Clause-blue.svg)](LICENSE)
![Platform: ESP32](https://img.shields.io/badge/platform-ESP32-red.svg)
![ESP-IDF 6.1](https://img.shields.io/badge/ESP--IDF-6.1-orange.svg)
![Bluetooth A2DP](https://img.shields.io/badge/Bluetooth-A2DP%20%2B%20AVRCP-0082FC.svg)
![Hi-Res](https://img.shields.io/badge/audio-up%20to%20192%20kHz%20%2F%2024--bit-8A2BE2.svg)

[Four versions](#four-versions) · [Build it](#build-it) · [Codecs](#codecs) · [Performance](#performance) ·
[How it works](#how-it-works) · [FAQ](#faq)

</div>

---

> **You are on `dsp`:** with deep bass and loudness, in `native_bt/pure_sink/main/sound.c`. The other versions are [here](#four-versions).

## What it does

Flash it to an ESP32, connect a PCM5102A, and it shows up on your phone as **BDK SPEAKER**. It does one thing: play what the phone sends,
as well as the codec allows.

* **Every popular codec**, each with a decoder of its own that is written for the pipeline of the ESP32.
* **Nothing lost.** Deep bass and loudness are the only things added to the samples of the decoder. The audio clock follows the phone, so no
  sample is ever dropped, repeated or resampled.
* **No PSRAM, no Bluedroid.** The Bluetooth host is part of this repository and talks directly to Espressif's radio controller.
* **Small enough to share the chip.** Everything fits on a single core, too.
* **Self-contained.** ESP-IDF 6.1 and all libraries are in the repository.

## Four versions

The same firmware in four branches. Take the one that fits:

| Branch | Cores | Sound | CPU left | Free heap |
|---|---|---|---|---|
| [**`main`**](https://github.com/WillyBilly06/esp32-hifi-a2dp-sink) | 2 | bit-exact | 74 % of core 0 and 86 % of core 1 | 145 KB |
| [**`one-core`**](https://github.com/WillyBilly06/esp32-hifi-a2dp-sink/tree/one-core) | 1 | bit-exact | 54 % of the only core | 161 KB |
| [**`dsp`**](https://github.com/WillyBilly06/esp32-hifi-a2dp-sink/tree/dsp) | 2 | deep bass and loudness | 69 % of core 0 and 86 % of core 1 | 144 KB |
| [**`dsp-one-core`**](https://github.com/WillyBilly06/esp32-hifi-a2dp-sink/tree/dsp-one-core) | 1 | deep bass and loudness | 50 % of the only core | 160 KB |

Measured over Bluetooth with the heaviest stream there is, LHDC V5 at 192 kHz / 24-bit / 1000 kbps. Free heap is the lowest value while
it plays. 1 KB is 1024 bytes.

* **Deep bass and loudness:** +6 dB below about 100 Hz, and up to +6 dB of volume as far as the loudest peak of the song leaves room. It
  never clips and does not pump. The values are in `native_bt/pure_sink/main/sound.h`.
* **One core:** the second core is off. Want it for your own code? Take `main`: there, core 1 only runs Bluetooth.

## Build it

**You need** an ESP32 module with 4 MB of flash (original ESP32, not S3 or C3) and a PCM5102A board:

| ESP32 | PCM5102A |
|---|---|
| GPIO27 | BCK |
| GPIO25 | LCK (WS) |
| GPIO26 | DIN |
| 3V3, GND | VIN, GND; also SCK to GND |

**Windows** (PowerShell, in the folder of the repository):

```powershell
esp-idf\install.ps1 esp32                  # once
tools\build_pure_sink.ps1
tools\flash_pure_sink.ps1 -Port COM7
```

**Linux, macOS:**

```bash
./esp-idf/install.sh esp32                 # once
. ./esp-idf/export.sh
idf.py -C native_bt/pure_sink build
idf.py -C native_bt/pure_sink -p /dev/ttyUSB0 flash monitor
```

For another version switch the branch first, for example `git checkout one-core`, and delete `native_bt/pure_sink/build` and
`native_bt/pure_sink/sdkconfig`. Paired phones survive an update. The console runs at 921600 baud.

**The BOOT button** plays and pauses. Hold it for 3 seconds to pair another phone. The speaker remembers 8 devices.

## Codecs

| Codec | Sample rates | Bits | Bitrate | Who sends it |
|---|---|---|---|---|
| **LHDC V5** | 44.1 / 48 / 96 / **192 kHz** | 16, 24 | up to 1000 kbps | Xiaomi, nubia / RedMagic, OnePlus, OPPO |
| **LDAC** | 44.1 / 48 / 88.2 / 96 kHz | 16, 24, 32 | 330 / 660 / 990 kbps | Android phones |
| **Samsung SSC** | 44.1 / 48 / 96 kHz | 16, 24 | 88 to 886 kbps | Galaxy phones (Scalable, Seamless HiFi, UHQ) |
| **aptX HD** | 44.1 / 48 kHz | 24 | 576 kbps | Android phones |
| **aptX** | 44.1 / 48 kHz | 16 | 352 / 384 kbps | Android phones |
| **AAC** | 44.1 / 48 kHz | 16 | up to 320 kbps | iPhone, iPad, Mac, Android |
| **SBC** | 16 to 48 kHz | 16 | bitpool 2 to 250 | everything |
| **Opus** | 48 kHz | 16 | variable | some Android versions |

The phone chooses. On Android you can pick codec, sample rate and bitrate in the developer options.
**Windows PCs** need a third-party driver for anything beyond SBC and AAC: [docs/windows-pc.md](docs/windows-pc.md).

## Performance

Load of one 240 MHz core for decoding, volume and output, and free heap, compared with the first version of this firmware:

| Stream | First version | Now | Free heap |
|---|---|---|---|
| LHDC V5 192 kHz / 24-bit / 1000 kbps | 69 % | **28 %** | 39 → **153 KB** |
| LHDC V5 192 kHz / 24-bit / 500 kbps | 52 % | **22 %** | 39 → **153 KB** |
| LHDC V5 96 kHz / 24-bit / 1000 kbps | 38 % | **17 %** | 57 → **166 KB** |
| LHDC V5 48 kHz / 24-bit / 1000 kbps | 22 % | **11 %** | 63 → **172 KB** |
| LDAC 96 kHz / 990 kbps | 26 % | **10 %** | 70 → **172 KB** |
| LDAC 96 kHz / 330 kbps | 22 % | **8 %** | 70 → **172 KB** |
| SSC UHQ 96 kHz / 24-bit / 584 kbps | 40 % | **25 %** | 61 → **147 KB** |
| SSC 48 kHz / 24-bit / 192 kbps | 19 % | **12 %** | 61 → **147 KB** |
| aptX HD 48 kHz | 60 % | **32 %** | 92 → **175 KB** |
| aptX 48 kHz | 59 % | **32 %** | 92 → **175 KB** |
| AAC 48 kHz / 320 kbps | 19 % | **11 %** | 57 → **153 KB** |
| AAC 44.1 kHz / 256 kbps | 17 % | **10 %** | 57 → **153 KB** |
| SBC 48 kHz / 328 kbps | 11 % | **7 %** | 94 → **177 KB** |
| Opus 256 kbps, 10 ms frames | 43 % | **17 %** | 47 → **146 KB** |
| Opus 128 kbps, 20 ms frames | 25 % | **11 %** | 46 → **143 KB** |

Recorded streams, played in real time by the complete firmware, all without an underrun, on two cores and on one. They come from flash
instead of a phone; a connected phone takes about 7 KB more heap. The load moves by 1 to 3 points with the place that the linker gives
code and tables.

**Same sound.** The PCM of every decoder is identical, bit for bit, to the first version, which used the original libraries. The one exception is on purpose:
LHDC V5 now uses the exact window of the encoder, which removes 16 to 38 dB of distortion ([details](docs/lhdc-v5.md#the-synthesis-window)).
It was compared on the ESP32 with every sample rate, bit depth and bitrate, and on a PC with damaged packets. What the I2S
output really played was compared with what the decoder delivered, buffer by buffer.

## How it works

```mermaid
flowchart LR
    phone["Phone"] -- "A2DP, AVRCP" --> ctrl
    subgraph esp["ESP32"]
        ctrl["Radio controller<br/>(core 1)"] -- HCI --> host["Bluetooth host<br/>L2CAP · AVDTP · AVRCP<br/>(core 1)"]
        host -- "compressed packets,<br/>180 ms" --> dec["Decoder and volume<br/>(core 0)"]
        dec -- "32-bit PCM" --> i2s["I2S buffers<br/>clock follows the phone"]
    end
    i2s --> dac["PCM5102A"] --> spk(("Speaker"))
```

* **The reserve stays compressed.** 180 ms of audio wait as packets, 5 to 10 times smaller than PCM, and only 15 to 60 ms are decoded.
* **The packets live in RAM that nobody else can use:** instruction RAM that takes whole 32-bit words only.
* **The decoder writes straight into the I2S buffers.** No ring buffer, no output task, no copy.
* **The radio wakes the host only now and then.** Audio packets gather and are handled together; everything else is handled at once.
* **The audio clock is tuned** by a few millionths until the buffer level stays constant.
* **Everything runs from flash** in QIO mode. No codec code is in IRAM.

More: [the firmware in detail](native_bt/pure_sink/README.md), [the LHDC V5 decoder](docs/lhdc-v5.md).

## Repository layout

```
native_bt/pure_sink/      the speaker firmware
native_bt/src, include/   Bluetooth host: HCI, L2CAP, GAP, SDP, AVDTP, AVRCP, security
native_bt/codecs/         decoders and the worker they share
native_bt/esp32_probe/components/   the ESP-IDF components that build both
esp-idf/                  ESP-IDF 6.1 with the original codec libraries
docs/                     LHDC V5, Windows PCs
tools/                    build, flash and log scripts
```

## FAQ

<details>
<summary><b>How do I get 192 kHz?</b></summary>

With a phone that has LHDC V5. Connect, open the developer options and choose LHDC V5, 192 kHz, 24-bit and the highest bitrate.
</details>

<details>
<summary><b>Why does my iPhone only use AAC?</b></summary>

iPhones send nothing better. AAC sounds good, and the ESP32 needs about a tenth of a core for it.
</details>

<details>
<summary><b>It stutters. What can I do?</b></summary>

Look at the console. `media lost` that counts up means a weak radio link: get closer, or choose a lower bitrate. `underruns` with a
strong link would be a bug; please open an issue with the log.
</details>

<details>
<summary><b>The board restarts or does not boot after flashing.</b></summary>

A few modules do not have all four data lines of the flash wired. Set `CONFIG_ESPTOOLPY_FLASHMODE_DIO=y` in
`native_bt/pure_sink/sdkconfig.defaults` instead of `QIO`.
</details>

<details>
<summary><b>Can I add BLE or my own code?</b></summary>

Yes. The radio controller runs in dual mode with room for one BLE connection, and the host contains an attribute server (ATT) and
LE pairing. The firmware itself does not advertise.
</details>

<details>
<summary><b>Does it run on an ESP32-S3 or C3?</b></summary>

No. Only the original ESP32 has the classic Bluetooth that music needs.
</details>

## Related projects

[LHDC-V5-Decoder](https://github.com/WillyBilly06/LHDC-V5-Decoder) ·
[LHDC-V5-Encoder](https://github.com/WillyBilly06/LHDC-V5-Encoder) ·
[samsung-ssc-decoder](https://github.com/WillyBilly06/samsung-ssc-decoder) ·
[samsung-ssc-encoder](https://github.com/WillyBilly06/samsung-ssc-encoder)

## License

BSD 3-Clause for the code of this project ([LICENSE](LICENSE)). ESP-IDF is Apache-2.0, and the libraries keep their own licenses:
[THIRD_PARTY.md](THIRD_PARTY.md). LDAC, LHDC, aptX, AAC and Samsung Scalable Codec are trademarks of their owners; check the licensing
requirements before you ship a product with them.
