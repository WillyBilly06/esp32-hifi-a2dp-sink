/* LDAC inverse transform for the Xtensa LX6 (ESP32), N = 128 and 256.
 * Written by codecs/tools/gen_ldac_fft.py: the float operations of ldac_kernels.c in an order that leaves almost no pipeline stalls
 * and keeps everything in the 16 float registers. Nothing is fused, so the results are bit-identical. */
#if defined(__XTENSA__)
    .text

/* void ldac_fft_256(const float *spec, float *work, const float *tab, const uint8_t *order)  spec: every second float */
    .align  4
    .global ldac_fft_256
    .type   ldac_fft_256, @function
ldac_fft_256:
    entry   a1, 32
    movi    a7, 16
    mov     a6, a3
    loop    a7, .Lf256_end
    /* group: its lines are r above / r below fixed positions, r in bit-reversed order */
    l8ui    a8, a5, 0
    addi    a5, a5, 1
    addx8   a9, a8, a2
    slli    a8, a8, 3
    sub     a10, a2, a8
    addmi   a11, a9, 1024
    addmi   a12, a10, 1024
    lsi     f0, a4, 0
    lsi     f1, a12, 504
    mul.s   f1, f1, f0
    lsi     f2, a9, 512
    mul.s   f2, f2, f0
    lsi     f3, a11, 0
    mul.s   f3, f3, f0
    lsi     f4, a10, 504
    sub.s   f5, f2, f1
    add.s   f1, f2, f1
    lsi     f2, a10, 1016
    mul.s   f0, f2, f0
    lsi     f2, a11, 512
    sub.s   f6, f4, f1
    add.s   f4, f1, f4
    add.s   f1, f5, f2
    sub.s   f2, f2, f5
    add.s   f5, f0, f3
    sub.s   f3, f0, f3
    lsi     f0, a4, 8
    mul.s   f7, f6, f0
    mul.s   f8, f2, f0
    mul.s   f9, f4, f0
    mul.s   f0, f1, f0
    lsi     f10, a4, 4
    mul.s   f4, f4, f10
    mul.s   f6, f6, f10
    mul.s   f2, f2, f10
    mul.s   f1, f1, f10
    add.s   f0, f4, f0
    add.s   f8, f6, f8
    sub.s   f2, f7, f2
    sub.s   f1, f9, f1
    lsi     f9, a9, 0
    add.s   f7, f5, f9
    sub.s   f5, f9, f5
    lsi     f9, a12, 1016
    add.s   f6, f3, f9
    sub.s   f3, f9, f3
    add.s   f9, f5, f2
    sub.s   f5, f5, f2
    add.s   f2, f7, f0
    add.s   f4, f3, f8
    add.s   f10, f6, f1
    sub.s   f8, f3, f8
    sub.s   f6, f6, f1
    sub.s   f7, f7, f0
    ssi     f9, a3, 24
    ssi     f10, a3, 4
    ssi     f5, a3, 8
    ssi     f6, a3, 20
    ssi     f4, a3, 12
    ssi     f8, a3, 28
    ssi     f7, a3, 16
    ssi     f2, a3, 0
    lsi     f0, a11, 256
    lsi     f1, a10, 760
    lsi     f2, a4, 0
    mul.s   f0, f0, f2
    mul.s   f1, f1, f2
    lsi     f3, a9, 256
    lsi     f4, a9, 768
    lsi     f5, a12, 760
    add.s   f6, f1, f0
    sub.s   f0, f1, f0
    mul.s   f4, f4, f2
    lsi     f1, a12, 248
    mul.s   f1, f1, f2
    add.s   f2, f6, f3
    add.s   f7, f0, f5
    sub.s   f5, f5, f0
    sub.s   f3, f3, f6
    add.s   f6, f4, f1
    lsi     f0, a10, 248
    lsi     f8, a4, 8
    mul.s   f9, f3, f8
    mul.s   f10, f2, f8
    mul.s   f11, f5, f8
    sub.s   f1, f4, f1
    lsi     f4, a11, 768
    mul.s   f8, f7, f8
    add.s   f12, f6, f0
    sub.s   f6, f0, f6
    sub.s   f0, f4, f1
    add.s   f1, f1, f4
    lsi     f4, a4, 4
    mul.s   f5, f5, f4
    mul.s   f7, f7, f4
    mul.s   f3, f3, f4
    mul.s   f2, f2, f4
    sub.s   f5, f9, f5
    sub.s   f7, f10, f7
    add.s   f11, f3, f11
    add.s   f8, f2, f8
    sub.s   f2, f6, f5
    add.s   f3, f1, f7
    add.s   f10, f0, f11
    add.s   f9, f12, f8
    sub.s   f1, f1, f7
    sub.s   f11, f0, f11
    lsi     f0, a4, 20
    sub.s   f12, f12, f8
    lsi     f8, a4, 12
    mul.s   f7, f3, f8
    add.s   f6, f6, f5
    mul.s   f5, f1, f8
    mul.s   f4, f2, f0
    mul.s   f13, f11, f0
    lsi     f14, a4, 24
    mul.s   f2, f2, f14
    mul.s   f11, f11, f14
    mul.s   f15, f6, f14
    mul.s   f6, f6, f0
    mul.s   f14, f10, f14
    mul.s   f10, f10, f0
    sub.s   f13, f15, f13
    add.s   f11, f6, f11
    add.s   f14, f4, f14
    sub.s   f10, f2, f10
    mul.s   f2, f9, f8
    mul.s   f8, f12, f8
    lsi     f4, a4, 16
    mul.s   f3, f3, f4
    mul.s   f9, f9, f4
    mul.s   f1, f1, f4
    mul.s   f12, f12, f4
    add.s   f3, f2, f3
    lsi     f2, a3, 28
    sub.s   f7, f9, f7
    sub.s   f5, f12, f5
    lsi     f12, a3, 8
    lsi     f9, a3, 0
    add.s   f1, f8, f1
    lsi     f8, a3, 16
    sub.s   f4, f8, f5
    add.s   f8, f8, f5
    sub.s   f5, f2, f11
    add.s   f11, f2, f11
    ssi     f4, a3, 16
    lsi     f4, a3, 24
    ssi     f8, a3, 48
    sub.s   f8, f4, f13
    add.s   f4, f4, f13
    sub.s   f13, f12, f14
    add.s   f14, f12, f14
    sub.s   f12, f9, f3
    add.s   f9, f9, f3
    lsi     f3, a3, 20
    ssi     f13, a3, 40
    sub.s   f13, f3, f1
    add.s   f1, f3, f1
    lsi     f3, a3, 4
    ssi     f9, a3, 0
    sub.s   f9, f3, f7
    add.s   f7, f3, f7
    lsi     f3, a3, 12
    ssi     f5, a3, 60
    add.s   f5, f3, f10
    sub.s   f10, f3, f10
    ssi     f7, a3, 4
    ssi     f9, a3, 36
    ssi     f5, a3, 12
    ssi     f8, a3, 24
    ssi     f13, a3, 52
    ssi     f14, a3, 8
    ssi     f10, a3, 44
    ssi     f11, a3, 28
    ssi     f12, a3, 32
    ssi     f1, a3, 20
    ssi     f4, a3, 56
    addi    a3, a3, 64
.Lf256_end:
    addi    a4, a4, 32
    movi    a7, 4                   /* stages 3 and 4 */
    mov     a3, a6
    movi    a8, 8
.Lf256_mid:
    mov     a9, a4
    loop    a8, .Lm8_end
    lsi     f0, a3, 192
    lsi     f1, a3, 196
    lsi     f2, a9, 0
    mul.s   f3, f0, f2
    mul.s   f4, f1, f2
    lsi     f5, a9, 4
    mul.s   f1, f1, f5
    mul.s   f0, f0, f5
    lsi     f6, a3, 64
    mul.s   f7, f6, f2
    add.s   f1, f3, f1
    sub.s   f4, f0, f4
    mul.s   f6, f6, f5
    lsi     f0, a3, 68
    mul.s   f5, f0, f5
    mul.s   f0, f0, f2
    lsi     f2, a3, 128
    add.s   f3, f2, f1
    sub.s   f2, f2, f1
    add.s   f5, f7, f5
    sub.s   f6, f6, f0
    lsi     f0, a3, 132
    add.s   f7, f0, f4
    sub.s   f0, f0, f4
    lsi     f4, a9, 8
    mul.s   f1, f3, f4
    mul.s   f8, f7, f4
    mul.s   f9, f2, f4
    mul.s   f4, f0, f4
    lsi     f10, a9, 12
    mul.s   f7, f7, f10
    mul.s   f3, f3, f10
    mul.s   f0, f0, f10
    mul.s   f2, f2, f10
    add.s   f7, f1, f7
    sub.s   f8, f3, f8
    add.s   f0, f9, f0
    sub.s   f4, f2, f4
    lsi     f2, a3, 0
    add.s   f9, f2, f5
    sub.s   f5, f2, f5
    lsi     f2, a3, 4
    add.s   f3, f2, f6
    sub.s   f6, f2, f6
    add.s   f2, f9, f7
    sub.s   f7, f9, f7
    add.s   f9, f3, f8
    sub.s   f8, f3, f8
    sub.s   f3, f5, f4
    add.s   f1, f6, f0
    add.s   f4, f5, f4
    sub.s   f6, f6, f0
    ssi     f2, a3, 0
    ssi     f9, a3, 4
    ssi     f3, a3, 64
    ssi     f1, a3, 68
    ssi     f7, a3, 128
    ssi     f8, a3, 132
    ssi     f4, a3, 192
    ssi     f6, a3, 196
    addi    a9, a9, 16
    addi    a3, a3, 8
.Lm8_end:
    addi    a7, a7, -1
    addi    a3, a3, 96
    addi    a3, a3, 96
    bnez    a7, .Lf256_mid
    movi    a8, 32                  /* stages 5 and 6 */
    loop    a8, .Lm32_end
    lsi     f0, a6, 768
    lsi     f1, a6, 772
    lsi     f2, a9, 0
    mul.s   f3, f0, f2
    mul.s   f4, f1, f2
    lsi     f5, a9, 4
    mul.s   f1, f1, f5
    mul.s   f0, f0, f5
    lsi     f6, a6, 256
    mul.s   f7, f6, f2
    add.s   f1, f3, f1
    sub.s   f4, f0, f4
    mul.s   f6, f6, f5
    lsi     f0, a6, 260
    mul.s   f5, f0, f5
    mul.s   f0, f0, f2
    lsi     f2, a6, 512
    add.s   f3, f2, f1
    sub.s   f2, f2, f1
    add.s   f5, f7, f5
    sub.s   f6, f6, f0
    lsi     f0, a6, 516
    add.s   f7, f0, f4
    sub.s   f0, f0, f4
    lsi     f4, a9, 8
    mul.s   f1, f3, f4
    mul.s   f8, f7, f4
    mul.s   f9, f2, f4
    mul.s   f4, f0, f4
    lsi     f10, a9, 12
    mul.s   f7, f7, f10
    mul.s   f3, f3, f10
    mul.s   f0, f0, f10
    mul.s   f2, f2, f10
    add.s   f7, f1, f7
    sub.s   f8, f3, f8
    add.s   f0, f9, f0
    sub.s   f4, f2, f4
    lsi     f2, a6, 0
    add.s   f9, f2, f5
    sub.s   f5, f2, f5
    lsi     f2, a6, 4
    add.s   f3, f2, f6
    sub.s   f6, f2, f6
    add.s   f2, f9, f7
    sub.s   f7, f9, f7
    add.s   f9, f3, f8
    sub.s   f8, f3, f8
    sub.s   f3, f5, f4
    add.s   f1, f6, f0
    add.s   f4, f5, f4
    sub.s   f6, f6, f0
    ssi     f2, a6, 0
    ssi     f9, a6, 4
    ssi     f3, a6, 256
    ssi     f1, a6, 260
    ssi     f7, a6, 512
    ssi     f8, a6, 516
    ssi     f4, a6, 768
    ssi     f6, a6, 772
    addi    a9, a9, 16
    addi    a6, a6, 8
.Lm32_end:
    retw
    .size   ldac_fft_256, .-ldac_fft_256

/* void ldac_fft_128(const float *spec, float *work, const float *tab, const uint8_t *order) */
    .align  4
    .global ldac_fft_128
    .type   ldac_fft_128, @function
ldac_fft_128:
    entry   a1, 32
    movi    a7, 16
    mov     a6, a3
    loop    a7, .Lf128_end
    /* group: its lines are r above / r below fixed positions, r in bit-reversed order */
    l8ui    a8, a5, 0
    addi    a5, a5, 1
    addx8   a9, a8, a2
    slli    a8, a8, 3
    sub     a10, a2, a8
    lsi     f0, a4, 0
    lsi     f1, a10, 760
    mul.s   f1, f1, f0
    lsi     f2, a9, 256
    mul.s   f2, f2, f0
    lsi     f3, a9, 512
    mul.s   f3, f3, f0
    lsi     f4, a10, 248
    sub.s   f5, f2, f1
    add.s   f1, f2, f1
    lsi     f2, a10, 504
    mul.s   f0, f2, f0
    lsi     f2, a9, 768
    sub.s   f6, f4, f1
    add.s   f4, f1, f4
    add.s   f1, f5, f2
    sub.s   f2, f2, f5
    add.s   f5, f0, f3
    sub.s   f3, f0, f3
    lsi     f0, a4, 8
    mul.s   f7, f6, f0
    mul.s   f8, f2, f0
    mul.s   f9, f4, f0
    mul.s   f0, f1, f0
    lsi     f10, a4, 4
    mul.s   f4, f4, f10
    mul.s   f6, f6, f10
    mul.s   f2, f2, f10
    mul.s   f1, f1, f10
    add.s   f0, f4, f0
    add.s   f8, f6, f8
    sub.s   f2, f7, f2
    sub.s   f1, f9, f1
    lsi     f9, a9, 0
    add.s   f7, f5, f9
    sub.s   f5, f9, f5
    lsi     f9, a10, 1016
    add.s   f6, f3, f9
    sub.s   f3, f9, f3
    add.s   f9, f5, f2
    sub.s   f5, f5, f2
    add.s   f2, f7, f0
    add.s   f4, f3, f8
    add.s   f10, f6, f1
    sub.s   f8, f3, f8
    sub.s   f6, f6, f1
    sub.s   f7, f7, f0
    ssi     f9, a3, 24
    ssi     f10, a3, 4
    ssi     f5, a3, 8
    ssi     f6, a3, 20
    ssi     f4, a3, 12
    ssi     f8, a3, 28
    ssi     f7, a3, 16
    ssi     f2, a3, 0
    addi    a3, a3, 32
.Lf128_end:
    addi    a4, a4, 16
    movi    a7, 4                   /* stages 2 and 3 */
    mov     a3, a6
    movi    a8, 4
.Lf128_mid:
    mov     a9, a4
    loop    a8, .Lm4_end
    lsi     f0, a3, 96
    lsi     f1, a3, 100
    lsi     f2, a9, 0
    mul.s   f3, f0, f2
    mul.s   f4, f1, f2
    lsi     f5, a9, 4
    mul.s   f1, f1, f5
    mul.s   f0, f0, f5
    lsi     f6, a3, 32
    mul.s   f7, f6, f2
    add.s   f1, f3, f1
    sub.s   f4, f0, f4
    mul.s   f6, f6, f5
    lsi     f0, a3, 36
    mul.s   f5, f0, f5
    mul.s   f0, f0, f2
    lsi     f2, a3, 64
    add.s   f3, f2, f1
    sub.s   f2, f2, f1
    add.s   f5, f7, f5
    sub.s   f6, f6, f0
    lsi     f0, a3, 68
    add.s   f7, f0, f4
    sub.s   f0, f0, f4
    lsi     f4, a9, 8
    mul.s   f1, f3, f4
    mul.s   f8, f7, f4
    mul.s   f9, f2, f4
    mul.s   f4, f0, f4
    lsi     f10, a9, 12
    mul.s   f7, f7, f10
    mul.s   f3, f3, f10
    mul.s   f0, f0, f10
    mul.s   f2, f2, f10
    add.s   f7, f1, f7
    sub.s   f8, f3, f8
    add.s   f0, f9, f0
    sub.s   f4, f2, f4
    lsi     f2, a3, 0
    add.s   f9, f2, f5
    sub.s   f5, f2, f5
    lsi     f2, a3, 4
    add.s   f3, f2, f6
    sub.s   f6, f2, f6
    add.s   f2, f9, f7
    sub.s   f7, f9, f7
    add.s   f9, f3, f8
    sub.s   f8, f3, f8
    sub.s   f3, f5, f4
    add.s   f1, f6, f0
    add.s   f4, f5, f4
    sub.s   f6, f6, f0
    ssi     f2, a3, 0
    ssi     f9, a3, 4
    ssi     f3, a3, 32
    ssi     f1, a3, 36
    ssi     f7, a3, 64
    ssi     f8, a3, 68
    ssi     f4, a3, 96
    ssi     f6, a3, 100
    addi    a9, a9, 16
    addi    a3, a3, 8
.Lm4_end:
    addi    a7, a7, -1
    addi    a3, a3, 96
    bnez    a7, .Lf128_mid
    movi    a8, 16                  /* stages 4 and 5 */
    loop    a8, .Lm16_end
    lsi     f0, a6, 384
    lsi     f1, a6, 388
    lsi     f2, a9, 0
    mul.s   f3, f0, f2
    mul.s   f4, f1, f2
    lsi     f5, a9, 4
    mul.s   f1, f1, f5
    mul.s   f0, f0, f5
    lsi     f6, a6, 128
    mul.s   f7, f6, f2
    add.s   f1, f3, f1
    sub.s   f4, f0, f4
    mul.s   f6, f6, f5
    lsi     f0, a6, 132
    mul.s   f5, f0, f5
    mul.s   f0, f0, f2
    lsi     f2, a6, 256
    add.s   f3, f2, f1
    sub.s   f2, f2, f1
    add.s   f5, f7, f5
    sub.s   f6, f6, f0
    lsi     f0, a6, 260
    add.s   f7, f0, f4
    sub.s   f0, f0, f4
    lsi     f4, a9, 8
    mul.s   f1, f3, f4
    mul.s   f8, f7, f4
    mul.s   f9, f2, f4
    mul.s   f4, f0, f4
    lsi     f10, a9, 12
    mul.s   f7, f7, f10
    mul.s   f3, f3, f10
    mul.s   f0, f0, f10
    mul.s   f2, f2, f10
    add.s   f7, f1, f7
    sub.s   f8, f3, f8
    add.s   f0, f9, f0
    sub.s   f4, f2, f4
    lsi     f2, a6, 0
    add.s   f9, f2, f5
    sub.s   f5, f2, f5
    lsi     f2, a6, 4
    add.s   f3, f2, f6
    sub.s   f6, f2, f6
    add.s   f2, f9, f7
    sub.s   f7, f9, f7
    add.s   f9, f3, f8
    sub.s   f8, f3, f8
    sub.s   f3, f5, f4
    add.s   f1, f6, f0
    add.s   f4, f5, f4
    sub.s   f6, f6, f0
    ssi     f2, a6, 0
    ssi     f9, a6, 4
    ssi     f3, a6, 128
    ssi     f1, a6, 132
    ssi     f7, a6, 256
    ssi     f8, a6, 260
    ssi     f4, a6, 384
    ssi     f6, a6, 388
    addi    a9, a9, 16
    addi    a6, a6, 8
.Lm16_end:
    retw
    .size   ldac_fft_128, .-ldac_fft_128

/* void ldac_synth(const float *work, const float *tab, float *overlap, int32_t *pcm, int n)
 * Last rotation, window, overlap-add and conversion of n = 128 or 256 samples; pcm: every second word. */
    .align  4
    .global ldac_synth
    .type   ldac_synth, @function
ldac_synth:
    entry   a1, 32
    addx4   a7, a6, a2
    addi    a7, a7, -8              /* work, last pair */
    addx4   a11, a6, a5             /* pcm + n/2 samples: rising */
    addi    a12, a11, -16           /* falling */
    movi    a8, 63
    slli    a8, a8, 24              /* 0.5 */
    wfr     f15, a8
    srli    a6, a6, 2
    loop    a6, .Lsyn_end
    lsi     f0, a3, 4
    lsi     f1, a7, 4
    lsi     f2, a3, 8
    lsi     f3, a3, 0
    lsi     f4, a2, 0
    mul.s   f5, f0, f4
    lsi     f6, a3, 12
    mul.s   f7, f6, f1
    lsi     f8, a7, 0
    mul.s   f9, f2, f8
    lsi     f10, a2, 4
    mul.s   f2, f1, f2
    mul.s   f1, f10, f3
    add.s   f7, f7, f9
    lsi     f9, a4, 0
    mul.s   f0, f0, f10
    sub.s   f1, f5, f1
    lsi     f5, a3, 16
    mul.s   f10, f7, f5
    mul.s   f3, f3, f4
    lsi     f4, a3, 20
    mul.s   f6, f6, f8
    mul.s   f7, f7, f4
    lsi     f8, a4, 4
    add.s   f3, f0, f3
    mul.s   f5, f5, f8
    mul.s   f8, f4, f8
    lsi     f4, a3, 28
    mul.s   f0, f1, f4
    add.s   f7, f5, f7
    mul.s   f4, f4, f9
    sub.s   f8, f10, f8
    lsi     f10, a3, 24
    mul.s   f1, f1, f10
    mul.s   f9, f10, f9
    add.s   f8, f8, f15
    sub.s   f7, f15, f7
    sub.s   f1, f1, f4
    add.s   f0, f9, f0
    trunc.s a8, f8, 0
    trunc.s a9, f7, 0
    add.s   f1, f1, f15
    sub.s   f0, f15, f0
    sub.s   f2, f6, f2
    ssi     f3, a4, 0
    trunc.s a10, f1, 0
    s32i    a9, a11, 8
    trunc.s a9, f0, 0
    s32i    a8, a12, 0
    s32i    a10, a12, 8
    ssi     f2, a4, 4
    s32i    a9, a11, 0
    addi    a2, a2, 8
    addi    a7, a7, -8
    addi    a3, a3, 32
    addi    a4, a4, 8
    addi    a11, a11, 16
    addi    a12, a12, -16
.Lsyn_end:
    retw
    .size   ldac_synth, .-ldac_synth
#endif
