# LHDC V5 on the ESP32

The decoder in [`native_bt/codecs/lhdcv5/fast`](../native_bt/codecs/lhdcv5/fast) is the one of
[LHDC-V5-Decoder](https://github.com/WillyBilly06/LHDC-V5-Decoder), with this firmware's output level. Its PCM is
**bit-identical** to the first version of this firmware: compared on the ESP32 with 144 streams of all sample rates,
bit depths and bitrates, plus sweeps, tones and noise, and on a PC with damaged packets.

## Measured on the ESP32

Original ESP32 at 240 MHz, one core, music-like signal, 5 ms frames, decoder alone:

| Stream | First version | Now | Decoder RAM |
|---|---|---|---|
| 192 kHz / 24-bit / 1000 kbps | 64 % of a core | **24.5 %** | 50.6 → 27.3 KB |
| 192 kHz / 24-bit / 500 kbps | 47 % | 18 % | 50.6 → 27.3 KB |
| 96 kHz / 24-bit / 1000 kbps | 35 % | 14 % | 27.1 → 14.3 KB |
| 48 kHz / 24-bit / 1000 kbps | 21 % | 9.5 % | 20.2 → 7.8 KB |

In the complete firmware, with the packet queue, the copy to the PCM ring and the I2S output, 192 kHz / 1000 kbps
takes 27 % of the decoder core.

## How it works

* **Range decoder:** the adaptive model lives in registers. The three frequencies share one word and their distances to
  the rescale limits another one, so one test finds out when the model has to be scaled again. The symbol that leaves
  the model's window is read back from the output; there is no history buffer.
* **Mantissa plane, dequantization and band gain** are one pass over the coefficients.
* **Transform:** an N/4-point complex FFT (radix 2 and 3 x 5) between two rotations, in place. The synthesis window is
  mostly 0 or 1, so only its slopes are multiplied, and only the part of the last frame that is not zero is kept.
* **Loops for the LX6:** the inner loops exist in C (`lhdc_kernels.c`) and in assembly scheduled for the pipeline of the
  original ESP32 (`lhdc_loops_lx6.S`, `lhdc_fft_lx6.S`), with the same output.
* **Everything runs from flash.** Nothing is in IRAM. A cache miss costs about 490 cycles, so the loops are small, lie
  next to each other, and the tables of the transform are copied to RAM while a stream is open.

## Memory

Nothing is allocated until an LHDC stream opens, and everything is freed when it closes; the heap is the same after any
number of open/close cycles. Each stage reads one work area and writes another one, so symbols, spectrum, FFT, time
signals and PCM share three areas. The largest block has 7.7 KB, so it fits a fragmented heap.

One core is enough: the option to decode the two channels on both cores is gone.
