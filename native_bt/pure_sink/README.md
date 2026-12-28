# The speaker firmware

A Bluetooth Classic speaker for the original ESP32: controller, the host stack of this repository, eight codecs, I2S. No PSRAM, no
Bluedroid. This page explains how it is built. For wiring, building and performance see the [main README](../../README.md).

## The way of a packet

```
phone
  │ radio
Espressif's controller            core 1, priority 23
  │ HCI (VHCI callback)
receive queue                     8 KB of instruction RAM (16 KB on one core)
  │ four packets at a time (eight on one core)
host: L2CAP, AVDTP, AVRCP         core 1, priority 20: app_main, one event loop
  │
packet queue                      up to 46 KB of instruction RAM
  │
decoder and volume                core 0, priority 19
  │ 32-bit stereo
6 I2S DMA buffers of 480 frames   22.5 KB, allocated once at startup
  │ audio PLL, tuned to follow the phone
PCM5102A                          BCLK GPIO27, LRCK GPIO25, DATA GPIO26, no MCLK
```

With `CONFIG_FREERTOS_UNICORE` (branches `one-core` and `dsp-one-core`) all tasks share core 0.

## Design

**Instruction RAM as a queue.** The ESP32 has instruction RAM left over that takes aligned 32-bit accesses only. Both queues live there, as
data; the only code of this project in it is the short I2S interrupt. The packets lie back to back, and the decoder gets each one as a copy in normal memory. If there is not
enough of it, the queue goes to normal memory.

**Audio in batches.** Handling a packet is cheap; getting the code for it from flash is not. While music plays, audio packets only gather in
the receive queue. They wake the host together, or after 20 ms (40 ms on one core), and take a short path: bring in packets, return
receive credits, sleep. The complete round over all services runs at least every 100 ms and at once for anything that is not audio.

**Back-pressure.** The host returns receive credits only for packets that fit in the packet queue. If the queue is full, the phone waits,
so nothing has to be thrown away.

**No ring, no output task.** The decoder writes into the DMA buffers, with the volume (AVRCP 0 to 127 = mute, -50 to 0 dB; at 127 the
samples pass untouched). When all six buffers are full it sleeps, and the I2S interrupt wakes it once half of them have been played.

**Sound stage.** `sound.c` works on the samples right in the DMA buffers, in the decoder task: one low shelf per channel, then the
level. The level follows the loudest peak of the song, not single beats. It takes about 5 % of a core at 192 kHz. Another stage can take
its place with `audio_out_set_stage()`.

**Jitter buffer.** 180 ms: the DMA buffers (15 ms at 192 kHz, 60 ms at 48 kHz) plus the packets that wait. Playback starts when they are
there, and starts again the same way after an underrun, which plays silence. The phone is told about the 180 ms, so videos stay in sync.

**Clock.** A moving average of the buffered audio (about 2.5 s) tunes the audio PLL: 8 ppm per millisecond away from the set-point, at most
300 ppm, in steps of about 1.5 ppm. Every decoded sample is played exactly once. Only chip revision 0, whose PLL has no fine divider,
falls back to dropping or repeating single frames (`slips` in the log).

**Memory.** A codec's memory is allocated when it is configured and freed when it is closed. The I2S channel exists from startup on, and
another sample rate only changes its clock, so the heap does not fragment when codecs change.

**Pairing.** Discoverable while no phone is connected, always connectable for paired phones. Eight phones are remembered; a ninth replaces
the oldest. The BOOT button plays and pauses, and opens pairing for 120 s when held for 3 s.

**BLE.** The controller runs in dual mode with room for one BLE connection. The firmware does not advertise.

## Files

| File | What is in it |
|---|---|
| `main/main.c` | startup, transport to the controller, event loop, button, log |
| `main/a2dp_sink.c` | codecs offered to the phone, decoder task, receive credits |
| `main/audio_out.c` | output into the DMA buffers, volume, jitter buffer, clock |
| `main/sound.c`, `main/sound_lx6.S` | deep bass and loudness |
| `main/sink_avrcp.c` | play and pause, volume, title and artist |
| `main/bt_security.c` | pairing, keys in flash |
| `main/bt_sdp.c` | service records |
| `main/button.c` | BOOT button |
| `sdkconfig.defaults` | all settings of ESP-IDF, with reasons |
| `partitions.csv` | 24 KB for settings and pairings at 0x9000, 3.9 MB for the firmware at 0x10000 |

The Bluetooth host and the codecs come from [`../src`](../src) and [`../codecs`](../codecs) through the components in
`../esp32_probe/components`.

## The log

921600 baud. Every stream start prints codec, format and memory, and every AVDTP signal is shown in hex. While music plays, a status line
follows every 10 s:

```
heap free 144512 min 143860 largest 112960, most used 110524 of 254384 | stack free: decoder 4992, host 2344 |
codec LHDC V5 29404 B | output 15/15 ms (target 180) playing | vol 127 | underruns 0, clock +11 ppm, slips -0/+0 |
encoded 145 ms | media lost 0, skipped 0 ms, dropped 0, rejected 0 | decoder busy 25%
```

| Value | Meaning |
|---|---|
| `heap free`, `min` | all free memory now, and the lowest value since this stream started |
| `largest` | the biggest single free piece; the RAM of the ESP32 consists of several pieces, so this is always less than `free` |
| `output`, `encoded` | audio in the DMA buffers and in the packet queue |
| `underruns` | how often the output ran dry; should stay 0 |
| `clock` | how far the audio clock is tuned to follow the phone |
| `media lost`, `skipped` | packets and audio that the phone never sent, a sign of a weak radio link |
| `dropped`, `rejected` | packets that did not fit, or that the decoder could not read; should stay 0 |

## Good to know

* Do not use `erase_flash` if you want to keep your pairings.
* The build prints a warning about an `ota_1` partition. It is harmless: this firmware has a single app partition, and
  `tools/build_pure_sink.ps1` checks the size against that one.
* Not included on purpose: BLE services, calls, updates over the air, sound effects, a resampler, two phones at once.
