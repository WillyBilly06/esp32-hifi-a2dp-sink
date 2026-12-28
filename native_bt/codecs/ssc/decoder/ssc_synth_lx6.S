/* Part of the SSC decoder: synthesis for the Xtensa LX6 (ESP32), written by codecs/tools/gen_ssc_lx6.py. Same operations as in
 * ssc_synth.c, in an order without pipeline stalls. Everything runs from flash through the instruction cache.
 * Derived from libopus 1.1 (BSD license, see COPYING.opus). */
#if defined(__XTENSA__)
    .text

/* void ssc_fft_first(const float *up, const float *down, float *work, const float *rot, const uint8_t *order, int blocks)
 * Rotation of the input pairs up[2 k s], down[-2 k s] and the first two radix-3 stages, 9 values per block. */

    .align  4
    .literal_position
    .global ssc_fft_first
    .type   ssc_fft_first, @function
ssc_fft_first:
    entry   a1, 48
    movi    a8, 63
    slli    a8, a8, 24              /* 0.5 */
    wfr     f14, a8
    movi    a8, ssc_w3              /* -sin(2 pi / 3) */
    lsi     f15, a8, 0
    mov     a15, a7
    addmi   a3, a3, -768
    loop    a15, .Lnine_end
    l8ui    a8, a6, 0
    addi    a6, a6, 1
    movi    a14, ssc_w3
    addx8   a8, a8, a2
    sub     a11, a8, a2
    sub     a11, a3, a11
    addmi   a9, a8, 1024
    addmi   a12, a11, -1024
    addi    a9, a9, 127
    addi    a12, a12, -128
    addi    a9, a9, 1
    addmi   a10, a9, 1024
    addmi   a13, a12, -1024
    addi    a10, a10, 127
    addi    a13, a13, -128
    addi    a10, a10, 1
    lsi     f0, a8, 0
    lsi     f1, a11, 768
    lsi     f2, a9, 0
    lsi     f3, a5, 0
    mul.s   f4, f0, f3
    lsi     f5, a12, 768
    mul.s   f3, f1, f3
    lsi     f6, a5, 8
    mul.s   f7, f2, f6
    mul.s   f6, f5, f6
    lsi     f8, a10, 0
    lsi     f9, a5, 4
    msub.s  f4, f1, f9
    lsi     f1, a13, 768
    madd.s  f3, f0, f9
    lsi     f0, a5, 12
    msub.s  f7, f5, f0
    lsi     f5, a5, 16
    mul.s   f9, f8, f5
    madd.s  f6, f2, f0
    mul.s   f0, f1, f5
    lsi     f2, a5, 20
    msub.s  f9, f1, f2
    lsi     f1, a8, 384
    madd.s  f0, f8, f2
    lsi     f2, a11, 384
    add.s   f5, f7, f9
    lsi     f8, a9, 384
    add.s   f10, f6, f0
    lsi     f11, a12, 384
    sub.s   f7, f7, f9
    add.s   f9, f4, f5
    msub.s  f4, f14, f5
    add.s   f5, f3, f10
    msub.s  f3, f14, f10
    lsi     f10, a5, 24
    sub.s   f0, f6, f0
    mul.s   f6, f1, f10
    ssi     f9, a4, 0
    mul.s   f9, f2, f10
    lsi     f10, a5, 32
    ssi     f5, a4, 4
    mul.s   f5, f8, f10
    mul.s   f10, f11, f10
    lsi     f12, a10, 384
    lsi     f13, a5, 28
    msub.s  f6, f2, f13
    madd.s  f9, f1, f13
    lsi     f1, a13, 384
    lsi     f2, a5, 36
    msub.s  f5, f11, f2
    madd.s  f10, f8, f2
    lsi     f2, a5, 40
    mul.s   f8, f12, f2
    mul.s   f2, f1, f2
    mov.s   f11, f4
    msub.s  f4, f0, f15
    mov.s   f13, f3
    madd.s  f3, f7, f15
    madd.s  f11, f0, f15
    ssi     f4, a4, 8
    msub.s  f13, f7, f15
    lsi     f0, a5, 44
    msub.s  f8, f1, f0
    madd.s  f2, f12, f0
    ssi     f3, a4, 12
    ssi     f11, a4, 16
    add.s   f0, f5, f8
    add.s   f1, f10, f2
    ssi     f13, a4, 20
    lsi     f3, a8, 768
    add.s   f4, f6, f0
    add.s   f7, f9, f1
    lsi     f11, a11, 0
    msub.s  f6, f14, f0
    lsi     f0, a9, 768
    msub.s  f9, f14, f1
    lsi     f1, a12, 0
    sub.s   f5, f5, f8
    lsi     f8, a5, 48
    sub.s   f2, f10, f2
    mul.s   f10, f3, f8
    ssi     f4, a4, 24
    mul.s   f4, f11, f8
    lsi     f8, a5, 56
    ssi     f7, a4, 28
    mul.s   f7, f0, f8
    mul.s   f8, f1, f8
    lsi     f12, a10, 768
    lsi     f13, a5, 52
    msub.s  f10, f11, f13
    madd.s  f4, f3, f13
    lsi     f3, a13, 0
    lsi     f11, a5, 60
    msub.s  f7, f1, f11
    madd.s  f8, f0, f11
    lsi     f0, a5, 64
    mul.s   f1, f12, f0
    mul.s   f0, f3, f0
    mov.s   f11, f6
    msub.s  f6, f2, f15
    mov.s   f13, f9
    madd.s  f9, f5, f15
    madd.s  f11, f2, f15
    ssi     f6, a4, 32
    msub.s  f13, f5, f15
    lsi     f2, a5, 68
    msub.s  f1, f3, f2
    madd.s  f0, f12, f2
    ssi     f9, a4, 36
    ssi     f11, a4, 40
    add.s   f2, f7, f1
    add.s   f3, f8, f0
    ssi     f13, a4, 44
    sub.s   f1, f7, f1
    add.s   f5, f10, f2
    add.s   f6, f4, f3
    msub.s  f10, f14, f2
    msub.s  f4, f14, f3
    sub.s   f0, f8, f0
    ssi     f5, a4, 48
    mov.s   f2, f10
    mov.s   f3, f4
    msub.s  f10, f0, f15
    madd.s  f4, f1, f15
    madd.s  f2, f0, f15
    msub.s  f3, f1, f15
    ssi     f6, a4, 52
    ssi     f10, a4, 56
    ssi     f4, a4, 60
    ssi     f2, a4, 64
    ssi     f3, a4, 68
    lsi     f0, a4, 24
    lsi     f1, a4, 48
    lsi     f2, a4, 28
    lsi     f3, a4, 52
    lsi     f4, a4, 4
    lsi     f5, a4, 0
    add.s   f6, f0, f1
    add.s   f7, f2, f3
    lsi     f8, a4, 36
    lsi     f9, a4, 32
    lsi     f10, a4, 56
    add.s   f11, f5, f6
    lsi     f12, a4, 60
    lsi     f13, a14, 8
    msub.s  f5, f14, f6
    add.s   f6, f4, f7
    msub.s  f4, f14, f7
    mul.s   f7, f8, f13
    mul.s   f13, f9, f13
    sub.s   f0, f0, f1
    lsi     f1, a14, 16
    sub.s   f2, f2, f3
    lsi     f3, a14, 12
    msub.s  f13, f8, f3
    mul.s   f8, f10, f1
    madd.s  f7, f9, f3
    mul.s   f3, f12, f1
    lsi     f9, a14, 20
    msub.s  f8, f12, f9
    lsi     f12, a4, 8
    madd.s  f3, f10, f9
    lsi     f10, a4, 12
    ssi     f6, a4, 4
    mov.s   f6, f5
    msub.s  f5, f2, f15
    ssi     f11, a4, 0
    mov.s   f11, f4
    madd.s  f4, f0, f15
    madd.s  f6, f2, f15
    add.s   f2, f13, f8
    msub.s  f11, f0, f15
    add.s   f0, f7, f3
    ssi     f5, a4, 24
    lsi     f5, a4, 44
    ssi     f4, a4, 28
    lsi     f4, a4, 40
    ssi     f6, a4, 48
    lsi     f6, a4, 64
    ssi     f11, a4, 52
    lsi     f11, a4, 68
    sub.s   f8, f13, f8
    add.s   f13, f12, f2
    msub.s  f12, f14, f2
    add.s   f2, f10, f0
    msub.s  f10, f14, f0
    mul.s   f0, f4, f1
    mul.s   f1, f5, f1
    sub.s   f3, f7, f3
    lsi     f7, a14, 32
    msub.s  f0, f5, f9
    mul.s   f5, f6, f7
    mul.s   f7, f11, f7
    madd.s  f1, f4, f9
    lsi     f4, a14, 36
    lsi     f9, a4, 16
    msub.s  f5, f11, f4
    lsi     f11, a4, 20
    madd.s  f7, f6, f4
    mov.s   f4, f12
    mov.s   f6, f10
    msub.s  f12, f3, f15
    madd.s  f10, f8, f15
    madd.s  f4, f3, f15
    add.s   f3, f0, f5
    msub.s  f6, f8, f15
    add.s   f8, f1, f7
    ssi     f13, a4, 8
    add.s   f13, f9, f3
    ssi     f2, a4, 12
    add.s   f2, f11, f8
    ssi     f12, a4, 32
    ssi     f10, a4, 36
    ssi     f4, a4, 56
    ssi     f6, a4, 60
    msub.s  f9, f14, f3
    sub.s   f0, f0, f5
    msub.s  f11, f14, f8
    sub.s   f1, f1, f7
    mov.s   f3, f9
    ssi     f2, a4, 20
    mov.s   f2, f11
    madd.s  f11, f0, f15
    msub.s  f9, f1, f15
    madd.s  f3, f1, f15
    msub.s  f2, f0, f15
    ssi     f13, a4, 16
    ssi     f9, a4, 40
    ssi     f3, a4, 64
    ssi     f11, a4, 44
    ssi     f2, a4, 68
    addi    a5, a5, 72
    addi    a4, a4, 72
.Lnine_end:
    retw
    .size   ssc_fft_first, .-ssc_fft_first

/* void ssc_fft_long(float *work, const float *tab): radix 3 and radix 4, 4 blocks of 108 values */

    .align  4
    .literal_position
    .global ssc_fft_long
    .type   ssc_fft_long, @function
ssc_fft_long:
    entry   a1, 48
    movi    a8, 63
    slli    a8, a8, 24              /* 0.5 */
    wfr     f14, a8
    movi    a8, ssc_w3              /* -sin(2 pi / 3) */
    lsi     f15, a8, 0
    movi    a7, 4
.Llong:
    mov     a4, a3
    movi    a5, 9
    loop    a5, .Llong_end
    lsi     f0, a2, 72
    lsi     f1, a2, 76
    lsi     f2, a2, 144
    lsi     f3, a2, 148
    lsi     f4, a4, 0
    mul.s   f5, f0, f4
    mul.s   f4, f1, f4
    lsi     f6, a4, 8
    mul.s   f7, f2, f6
    mul.s   f6, f3, f6
    lsi     f8, a4, 4
    msub.s  f5, f1, f8
    madd.s  f4, f0, f8
    lsi     f0, a4, 12
    msub.s  f7, f3, f0
    madd.s  f6, f2, f0
    lsi     f0, a2, 0
    lsi     f1, a2, 4
    add.s   f2, f5, f7
    add.s   f3, f4, f6
    lsi     f8, a2, 288
    lsi     f9, a2, 292
    add.s   f10, f0, f2
    add.s   f11, f1, f3
    msub.s  f0, f14, f2
    lsi     f2, a2, 360
    msub.s  f1, f14, f3
    lsi     f3, a2, 364
    sub.s   f5, f5, f7
    lsi     f7, a4, 0
    sub.s   f4, f4, f6
    mul.s   f6, f8, f7
    mul.s   f7, f9, f7
    ssi     f10, a2, 0
    lsi     f10, a4, 8
    ssi     f11, a2, 4
    mul.s   f11, f2, f10
    mul.s   f10, f3, f10
    lsi     f12, a4, 4
    msub.s  f6, f9, f12
    madd.s  f7, f8, f12
    mov.s   f8, f0
    mov.s   f9, f1
    msub.s  f0, f4, f15
    madd.s  f1, f5, f15
    madd.s  f8, f4, f15
    lsi     f4, a4, 12
    msub.s  f11, f3, f4
    madd.s  f10, f2, f4
    lsi     f2, a2, 216
    lsi     f3, a2, 220
    add.s   f4, f6, f11
    msub.s  f9, f5, f15
    add.s   f5, f7, f10
    ssi     f0, a2, 72
    add.s   f0, f2, f4
    ssi     f1, a2, 76
    add.s   f1, f3, f5
    ssi     f8, a2, 144
    ssi     f9, a2, 148
    lsi     f8, a2, 504
    lsi     f9, a2, 508
    msub.s  f2, f14, f4
    lsi     f4, a2, 576
    msub.s  f3, f14, f5
    lsi     f5, a2, 580
    sub.s   f6, f6, f11
    lsi     f11, a4, 0
    sub.s   f7, f7, f10
    mul.s   f10, f8, f11
    mul.s   f11, f9, f11
    ssi     f0, a2, 216
    lsi     f0, a4, 8
    ssi     f1, a2, 220
    mul.s   f1, f4, f0
    mul.s   f0, f5, f0
    lsi     f12, a4, 4
    msub.s  f10, f9, f12
    madd.s  f11, f8, f12
    mov.s   f8, f2
    mov.s   f9, f3
    msub.s  f2, f7, f15
    madd.s  f3, f6, f15
    madd.s  f8, f7, f15
    lsi     f7, a4, 12
    msub.s  f1, f5, f7
    madd.s  f0, f4, f7
    lsi     f4, a2, 432
    lsi     f5, a2, 436
    add.s   f7, f10, f1
    msub.s  f9, f6, f15
    add.s   f6, f11, f0
    ssi     f2, a2, 288
    add.s   f2, f4, f7
    ssi     f3, a2, 292
    add.s   f3, f5, f6
    ssi     f8, a2, 360
    ssi     f9, a2, 364
    lsi     f8, a2, 720
    lsi     f9, a2, 724
    msub.s  f4, f14, f7
    lsi     f7, a2, 792
    msub.s  f5, f14, f6
    lsi     f6, a2, 796
    sub.s   f1, f10, f1
    lsi     f10, a4, 0
    sub.s   f0, f11, f0
    mul.s   f11, f8, f10
    mul.s   f10, f9, f10
    ssi     f2, a2, 432
    lsi     f2, a4, 8
    ssi     f3, a2, 436
    mul.s   f3, f7, f2
    mul.s   f2, f6, f2
    lsi     f12, a4, 4
    msub.s  f11, f9, f12
    madd.s  f10, f8, f12
    mov.s   f8, f4
    mov.s   f9, f5
    msub.s  f4, f0, f15
    madd.s  f5, f1, f15
    madd.s  f8, f0, f15
    lsi     f0, a4, 12
    msub.s  f3, f6, f0
    madd.s  f2, f7, f0
    lsi     f0, a2, 648
    lsi     f6, a2, 652
    add.s   f7, f11, f3
    msub.s  f9, f1, f15
    add.s   f1, f10, f2
    ssi     f4, a2, 504
    add.s   f4, f0, f7
    ssi     f5, a2, 508
    add.s   f5, f6, f1
    ssi     f8, a2, 576
    ssi     f9, a2, 580
    msub.s  f0, f14, f7
    msub.s  f6, f14, f1
    sub.s   f1, f11, f3
    sub.s   f2, f10, f2
    mov.s   f3, f0
    mov.s   f7, f6
    madd.s  f6, f1, f15
    msub.s  f0, f2, f15
    madd.s  f3, f2, f15
    msub.s  f7, f1, f15
    ssi     f4, a2, 648
    ssi     f5, a2, 652
    ssi     f0, a2, 720
    ssi     f6, a2, 724
    ssi     f3, a2, 792
    ssi     f7, a2, 796
    lsi     f0, a2, 216
    lsi     f1, a2, 432
    lsi     f2, a2, 220
    lsi     f3, a2, 436
    lsi     f4, a4, 16
    lsi     f5, a2, 648
    mul.s   f6, f0, f4
    lsi     f7, a2, 652
    lsi     f8, a4, 24
    mul.s   f4, f2, f4
    lsi     f9, a4, 32
    lsi     f10, a4, 20
    lsi     f11, a4, 36
    msub.s  f6, f2, f10
    lsi     f2, a2, 0
    madd.s  f4, f0, f10
    lsi     f0, a4, 28
    mul.s   f10, f5, f9
    lsi     f12, a2, 4
    mul.s   f9, f7, f9
    mul.s   f13, f1, f8
    msub.s  f10, f7, f11
    mul.s   f7, f3, f8
    madd.s  f9, f5, f11
    msub.s  f13, f3, f0
    add.s   f3, f6, f10
    madd.s  f7, f1, f0
    add.s   f0, f4, f9
    sub.s   f1, f2, f13
    add.s   f2, f2, f13
    sub.s   f4, f4, f9
    sub.s   f5, f12, f7
    add.s   f7, f12, f7
    lsi     f8, a2, 288
    sub.s   f6, f6, f10
    lsi     f9, a2, 724
    lsi     f10, a2, 292
    add.s   f11, f7, f0
    sub.s   f0, f7, f0
    sub.s   f7, f5, f6
    add.s   f5, f5, f6
    lsi     f6, a2, 720
    lsi     f12, a2, 504
    lsi     f13, a2, 508
    ssi     f11, a2, 4
    lsi     f11, a4, 40
    ssi     f0, a2, 436
    add.s   f0, f2, f3
    sub.s   f2, f2, f3
    lsi     f3, a4, 48
    ssi     f5, a2, 652
    sub.s   f5, f1, f4
    add.s   f1, f1, f4
    ssi     f2, a2, 432
    lsi     f2, a4, 44
    lsi     f4, a4, 60
    ssi     f1, a2, 216
    ssi     f0, a2, 0
    mul.s   f0, f8, f11
    mul.s   f1, f10, f11
    lsi     f11, a4, 56
    ssi     f7, a2, 220
    msub.s  f0, f10, f2
    madd.s  f1, f8, f2
    lsi     f2, a2, 76
    lsi     f7, a2, 72
    mul.s   f8, f12, f3
    mul.s   f3, f13, f3
    ssi     f5, a2, 648
    mul.s   f5, f6, f11
    mul.s   f10, f9, f11
    lsi     f11, a4, 52
    msub.s  f8, f13, f11
    madd.s  f3, f12, f11
    msub.s  f5, f9, f4
    madd.s  f10, f6, f4
    add.s   f4, f7, f8
    sub.s   f6, f2, f3
    add.s   f2, f2, f3
    add.s   f3, f1, f10
    sub.s   f1, f1, f10
    lsi     f9, a2, 364
    sub.s   f7, f7, f8
    add.s   f8, f0, f5
    lsi     f10, a2, 792
    sub.s   f0, f0, f5
    lsi     f5, a4, 64
    sub.s   f11, f4, f8
    add.s   f4, f4, f8
    sub.s   f8, f6, f0
    sub.s   f12, f7, f1
    add.s   f1, f7, f1
    sub.s   f7, f2, f3
    add.s   f2, f2, f3
    lsi     f3, a2, 360
    lsi     f13, a2, 144
    add.s   f0, f6, f0
    mul.s   f6, f3, f5
    mul.s   f5, f9, f5
    ssi     f1, a2, 288
    lsi     f1, a2, 576
    ssi     f12, a2, 720
    lsi     f12, a2, 796
    ssi     f11, a2, 504
    lsi     f11, a2, 580
    ssi     f7, a2, 508
    ssi     f4, a2, 72
    lsi     f4, a4, 72
    lsi     f7, a2, 148
    ssi     f8, a2, 292
    lsi     f8, a4, 76
    ssi     f0, a2, 724
    mul.s   f0, f1, f4
    mul.s   f4, f11, f4
    ssi     f2, a2, 76
    lsi     f2, a4, 80
    msub.s  f0, f11, f8
    mul.s   f11, f12, f2
    madd.s  f4, f1, f8
    lsi     f1, a4, 84
    lsi     f8, a4, 68
    madd.s  f5, f3, f8
    msub.s  f6, f9, f8
    mul.s   f2, f10, f2
    madd.s  f11, f10, f1
    sub.s   f3, f13, f0
    add.s   f0, f13, f0
    msub.s  f2, f12, f1
    add.s   f1, f5, f11
    sub.s   f8, f7, f4
    sub.s   f5, f5, f11
    add.s   f9, f6, f2
    add.s   f4, f7, f4
    sub.s   f2, f6, f2
    add.s   f6, f3, f5
    add.s   f7, f0, f9
    add.s   f10, f4, f1
    sub.s   f1, f4, f1
    sub.s   f4, f8, f2
    sub.s   f3, f3, f5
    add.s   f2, f8, f2
    sub.s   f0, f0, f9
    ssi     f10, a2, 148
    ssi     f7, a2, 144
    ssi     f1, a2, 580
    ssi     f0, a2, 576
    ssi     f6, a2, 360
    ssi     f4, a2, 364
    ssi     f3, a2, 792
    ssi     f2, a2, 796
    addi    a4, a4, 88
    addi    a2, a2, 8
.Llong_end:
    addi    a7, a7, -1
    addmi   a2, a2, 768
    addi    a2, a2, 24
    bnez    a7, .Llong
    retw
    .size   ssc_fft_long, .-ssc_fft_long

/* void ssc_fft_short(float *work, const float *tab): radix 3, radix 2 and last rotation of 54 values */

    .align  4
    .literal_position
    .global ssc_fft_short
    .type   ssc_fft_short, @function
ssc_fft_short:
    entry   a1, 48
    movi    a8, 63
    slli    a8, a8, 24              /* 0.5 */
    wfr     f14, a8
    movi    a8, ssc_w3              /* -sin(2 pi / 3) */
    lsi     f15, a8, 0
    movi    a5, 9
    loop    a5, .Lshort_end
    lsi     f0, a2, 76
    lsi     f1, a2, 148
    lsi     f2, a2, 72
    lsi     f3, a3, 0
    mul.s   f4, f2, f3
    mul.s   f3, f0, f3
    lsi     f5, a2, 144
    lsi     f6, a3, 8
    mul.s   f7, f5, f6
    mul.s   f6, f1, f6
    lsi     f8, a3, 4
    madd.s  f3, f2, f8
    msub.s  f4, f0, f8
    lsi     f0, a2, 360
    lsi     f2, a2, 292
    lsi     f8, a3, 12
    madd.s  f6, f5, f8
    msub.s  f7, f1, f8
    lsi     f1, a3, 0
    mul.s   f5, f2, f1
    lsi     f8, a2, 288
    mul.s   f1, f8, f1
    lsi     f9, a2, 364
    add.s   f10, f3, f6
    lsi     f11, a3, 8
    sub.s   f3, f3, f6
    mul.s   f6, f0, f11
    mul.s   f11, f9, f11
    add.s   f12, f4, f7
    sub.s   f4, f4, f7
    lsi     f7, a3, 4
    msub.s  f1, f2, f7
    madd.s  f5, f8, f7
    lsi     f2, a3, 12
    msub.s  f6, f9, f2
    madd.s  f11, f0, f2
    lsi     f0, a2, 4
    lsi     f2, a2, 0
    add.s   f7, f2, f12
    add.s   f8, f0, f10
    msub.s  f0, f14, f10
    add.s   f9, f5, f11
    msub.s  f2, f14, f12
    add.s   f10, f1, f6
    sub.s   f5, f5, f11
    lsi     f11, a2, 216
    sub.s   f1, f1, f6
    lsi     f6, a2, 220
    ssi     f7, a2, 0
    add.s   f7, f11, f10
    msub.s  f11, f14, f10
    add.s   f10, f6, f9
    msub.s  f6, f14, f9
    mov.s   f9, f0
    ssi     f8, a2, 4
    mov.s   f8, f2
    madd.s  f0, f4, f15
    msub.s  f9, f4, f15
    msub.s  f2, f3, f15
    madd.s  f8, f3, f15
    mov.s   f3, f6
    mov.s   f4, f11
    ssi     f0, a2, 76
    ssi     f8, a2, 144
    madd.s  f6, f1, f15
    ssi     f2, a2, 72
    madd.s  f4, f5, f15
    msub.s  f3, f1, f15
    msub.s  f11, f5, f15
    ssi     f9, a2, 148
    ssi     f7, a2, 216
    ssi     f6, a2, 292
    ssi     f11, a2, 288
    ssi     f3, a2, 364
    ssi     f10, a2, 220
    ssi     f4, a2, 360
    lsi     f0, a2, 220
    lsi     f1, a2, 216
    lsi     f2, a3, 16
    mul.s   f3, f1, f2
    mul.s   f2, f0, f2
    lsi     f4, a3, 20
    lsi     f5, a2, 0
    msub.s  f3, f0, f4
    lsi     f0, a2, 4
    madd.s  f2, f1, f4
    lsi     f1, a2, 288
    add.s   f4, f5, f3
    sub.s   f3, f5, f3
    add.s   f5, f0, f2
    sub.s   f0, f0, f2
    lsi     f2, a2, 292
    lsi     f6, a3, 40
    lsi     f7, a3, 24
    mul.s   f8, f1, f6
    mul.s   f9, f4, f7
    mul.s   f6, f2, f6
    mul.s   f7, f5, f7
    lsi     f10, a3, 44
    lsi     f11, a3, 32
    msub.s  f8, f2, f10
    lsi     f2, a3, 28
    madd.s  f6, f1, f10
    lsi     f1, a2, 72
    lsi     f10, a2, 76
    msub.s  f9, f5, f2
    mul.s   f5, f3, f11
    madd.s  f7, f4, f2
    mul.s   f2, f0, f11
    lsi     f4, a3, 36
    msub.s  f5, f0, f4
    add.s   f0, f10, f6
    add.s   f11, f1, f8
    madd.s  f2, f3, f4
    ssi     f9, a2, 0
    sub.s   f1, f1, f8
    ssi     f7, a2, 4
    sub.s   f3, f10, f6
    lsi     f4, a2, 360
    lsi     f6, a2, 364
    lsi     f7, a3, 64
    ssi     f5, a2, 216
    lsi     f5, a3, 48
    ssi     f2, a2, 220
    mul.s   f2, f4, f7
    mul.s   f7, f6, f7
    mul.s   f8, f11, f5
    mul.s   f5, f0, f5
    lsi     f9, a3, 68
    lsi     f10, a3, 52
    msub.s  f2, f6, f9
    lsi     f6, a3, 56
    madd.s  f7, f4, f9
    lsi     f4, a2, 144
    lsi     f9, a2, 148
    msub.s  f8, f0, f10
    mul.s   f0, f1, f6
    madd.s  f5, f11, f10
    mul.s   f6, f3, f6
    lsi     f10, a3, 60
    msub.s  f0, f3, f10
    add.s   f3, f4, f2
    add.s   f11, f9, f7
    madd.s  f6, f1, f10
    ssi     f8, a2, 72
    ssi     f5, a2, 76
    sub.s   f1, f4, f2
    sub.s   f2, f9, f7
    lsi     f4, a3, 72
    ssi     f0, a2, 288
    ssi     f6, a2, 292
    mul.s   f0, f3, f4
    mul.s   f4, f11, f4
    lsi     f5, a3, 80
    lsi     f6, a3, 76
    mul.s   f7, f1, f5
    msub.s  f0, f11, f6
    mul.s   f5, f2, f5
    madd.s  f4, f3, f6
    lsi     f3, a3, 84
    msub.s  f7, f2, f3
    madd.s  f5, f1, f3
    ssi     f0, a2, 144
    ssi     f4, a2, 148
    ssi     f7, a2, 360
    ssi     f5, a2, 364
    addi    a3, a3, 88
    addi    a2, a2, 8
.Lshort_end:
    retw
    .size   ssc_fft_short, .-ssc_fft_short

/* void ssc_fft_out_<b><c>(const ssc_out_t *p): radix 4, last rotation and output of p->count steps; b, c: quarter turns of the second and
 * third input rotation */

    .align  4
    .literal_position
    .global ssc_fft_out_00
    .type   ssc_fft_out_00, @function
ssc_fft_out_00:
    entry   a1, 32
    l32i    a3, a2, 0
    l32i    a4, a2, 4
    l32i    a5, a2, 8
    l32i    a6, a2, 12
    l32i    a7, a2, 16
    l32i    a8, a2, 20
    l32i    a9, a2, 24
    l32i    a10, a2, 28
    l32i    a11, a2, 32
    l32i    a12, a2, 36
    l32i    a13, a2, 40
    l32i    a14, a2, 44
    l32i    a15, a2, 48
    l32i    a2, a2, 52
    loop    a2, .Lout_end00
    lsi     f0, a3, 864
    lsi     f1, a3, 868
    lsi     f2, a4, 0
    lsi     f3, a4, 864
    lsi     f4, a4, 868
    lsi     f5, a13, 0
    mul.s   f6, f0, f5
    mul.s   f5, f1, f5
    lsi     f7, a14, 0
    mul.s   f8, f2, f7
    lsi     f9, a4, 4
    lsi     f10, a15, 0
    mul.s   f11, f3, f10
    mul.s   f10, f4, f10
    lsi     f12, a13, 4
    msub.s  f6, f1, f12
    madd.s  f5, f0, f12
    mul.s   f0, f9, f7
    lsi     f1, a3, 0
    lsi     f7, a14, 4
    msub.s  f8, f9, f7
    lsi     f9, a15, 4
    msub.s  f11, f4, f9
    madd.s  f10, f3, f9
    madd.s  f0, f2, f7
    lsi     f2, a3, 4
    add.s   f3, f1, f8
    sub.s   f1, f1, f8
    add.s   f4, f6, f11
    sub.s   f7, f5, f10
    add.s   f8, f2, f0
    sub.s   f0, f2, f0
    add.s   f2, f5, f10
    sub.s   f5, f6, f11
    add.s   f6, f3, f4
    add.s   f9, f1, f7
    sub.s   f3, f3, f4
    sub.s   f1, f1, f7
    add.s   f4, f8, f2
    sub.s   f7, f0, f5
    sub.s   f2, f8, f2
    add.s   f0, f0, f5
    lsi     f5, a11, 0
    mul.s   f8, f6, f5
    lsi     f10, a11, 864
    mul.s   f11, f9, f10
    mul.s   f5, f4, f5
    lsi     f12, a11, 4
    msub.s  f8, f4, f12
    lsi     f4, a12, 0
    mul.s   f13, f3, f4
    madd.s  f5, f6, f12
    mul.s   f6, f7, f10
    lsi     f10, a11, 868
    msub.s  f11, f7, f10
    lsi     f7, a12, 864
    mul.s   f12, f1, f7
    madd.s  f6, f9, f10
    neg.s   f8, f8
    mul.s   f4, f2, f4
    lsi     f9, a12, 4
    msub.s  f13, f2, f9
    neg.s   f2, f11
    mul.s   f7, f0, f7
    ssi     f5, a5, 0
    lsi     f5, a12, 868
    msub.s  f12, f0, f5
    ssi     f8, a8, 0
    madd.s  f4, f3, f9
    neg.s   f0, f13
    ssi     f6, a6, 0
    ssi     f2, a9, 864
    madd.s  f7, f1, f5
    neg.s   f1, f12
    ssi     f4, a6, 864
    ssi     f0, a9, 0
    ssi     f7, a7, 0
    ssi     f1, a10, 0
    addi    a3, a3, 8
    addi    a4, a4, 8
    addi    a5, a5, 8
    addi    a6, a6, 8
    addi    a7, a7, 8
    addi    a8, a8, -8
    addi    a9, a9, -8
    addi    a10, a10, -8
    addi    a11, a11, 8
    addi    a12, a12, 8
    addi    a13, a13, 32
    addi    a14, a14, 64
    addi    a15, a15, 96
.Lout_end00:
    retw
    .size   ssc_fft_out_00, .-ssc_fft_out_00

    .align  4
    .literal_position
    .global ssc_fft_out_01
    .type   ssc_fft_out_01, @function
ssc_fft_out_01:
    entry   a1, 32
    l32i    a3, a2, 0
    l32i    a4, a2, 4
    l32i    a5, a2, 8
    l32i    a6, a2, 12
    l32i    a7, a2, 16
    l32i    a8, a2, 20
    l32i    a9, a2, 24
    l32i    a10, a2, 28
    l32i    a11, a2, 32
    l32i    a12, a2, 36
    l32i    a13, a2, 40
    l32i    a14, a2, 44
    l32i    a15, a2, 48
    l32i    a2, a2, 52
    loop    a2, .Lout_end01
    lsi     f0, a3, 864
    lsi     f1, a3, 868
    lsi     f2, a4, 0
    lsi     f3, a4, 864
    lsi     f4, a4, 868
    lsi     f5, a13, 0
    mul.s   f6, f0, f5
    mul.s   f5, f1, f5
    lsi     f7, a14, 0
    mul.s   f8, f2, f7
    lsi     f9, a4, 4
    lsi     f10, a15, 4
    mul.s   f11, f3, f10
    mul.s   f10, f4, f10
    lsi     f12, a13, 4
    msub.s  f6, f1, f12
    madd.s  f5, f0, f12
    mul.s   f0, f9, f7
    lsi     f1, a3, 0
    lsi     f7, a14, 4
    msub.s  f8, f9, f7
    lsi     f9, a15, 0
    madd.s  f11, f4, f9
    msub.s  f10, f3, f9
    madd.s  f0, f2, f7
    lsi     f2, a3, 4
    add.s   f3, f1, f8
    sub.s   f1, f1, f8
    add.s   f4, f6, f11
    sub.s   f7, f5, f10
    add.s   f8, f2, f0
    sub.s   f0, f2, f0
    add.s   f2, f5, f10
    sub.s   f5, f6, f11
    add.s   f6, f3, f4
    add.s   f9, f1, f7
    sub.s   f3, f3, f4
    sub.s   f1, f1, f7
    add.s   f4, f8, f2
    sub.s   f7, f0, f5
    sub.s   f2, f8, f2
    add.s   f0, f0, f5
    lsi     f5, a11, 0
    mul.s   f8, f6, f5
    lsi     f10, a11, 864
    mul.s   f11, f9, f10
    mul.s   f5, f4, f5
    lsi     f12, a11, 4
    msub.s  f8, f4, f12
    lsi     f4, a12, 0
    mul.s   f13, f3, f4
    madd.s  f5, f6, f12
    mul.s   f6, f7, f10
    lsi     f10, a11, 868
    msub.s  f11, f7, f10
    lsi     f7, a12, 864
    mul.s   f12, f1, f7
    madd.s  f6, f9, f10
    neg.s   f8, f8
    mul.s   f4, f2, f4
    lsi     f9, a12, 4
    msub.s  f13, f2, f9
    neg.s   f2, f11
    mul.s   f7, f0, f7
    ssi     f5, a5, 0
    lsi     f5, a12, 868
    msub.s  f12, f0, f5
    ssi     f8, a8, 0
    madd.s  f4, f3, f9
    neg.s   f0, f13
    ssi     f6, a6, 0
    ssi     f2, a9, 864
    madd.s  f7, f1, f5
    neg.s   f1, f12
    ssi     f4, a6, 864
    ssi     f0, a9, 0
    ssi     f7, a7, 0
    ssi     f1, a10, 0
    addi    a3, a3, 8
    addi    a4, a4, 8
    addi    a5, a5, 8
    addi    a6, a6, 8
    addi    a7, a7, 8
    addi    a8, a8, -8
    addi    a9, a9, -8
    addi    a10, a10, -8
    addi    a11, a11, 8
    addi    a12, a12, 8
    addi    a13, a13, 32
    addi    a14, a14, 64
    addi    a15, a15, 96
.Lout_end01:
    retw
    .size   ssc_fft_out_01, .-ssc_fft_out_01

    .align  4
    .literal_position
    .global ssc_fft_out_11
    .type   ssc_fft_out_11, @function
ssc_fft_out_11:
    entry   a1, 32
    l32i    a3, a2, 0
    l32i    a4, a2, 4
    l32i    a5, a2, 8
    l32i    a6, a2, 12
    l32i    a7, a2, 16
    l32i    a8, a2, 20
    l32i    a9, a2, 24
    l32i    a10, a2, 28
    l32i    a11, a2, 32
    l32i    a12, a2, 36
    l32i    a13, a2, 40
    l32i    a14, a2, 44
    l32i    a15, a2, 48
    l32i    a2, a2, 52
    loop    a2, .Lout_end11
    lsi     f0, a3, 864
    lsi     f1, a3, 868
    lsi     f2, a4, 0
    lsi     f3, a4, 864
    lsi     f4, a4, 868
    lsi     f5, a13, 0
    mul.s   f6, f0, f5
    mul.s   f5, f1, f5
    lsi     f7, a14, 4
    mul.s   f8, f2, f7
    lsi     f9, a4, 4
    lsi     f10, a15, 4
    mul.s   f11, f3, f10
    mul.s   f10, f4, f10
    lsi     f12, a13, 4
    msub.s  f6, f1, f12
    madd.s  f5, f0, f12
    mul.s   f0, f9, f7
    lsi     f1, a3, 0
    lsi     f7, a14, 0
    madd.s  f8, f9, f7
    lsi     f9, a15, 0
    madd.s  f11, f4, f9
    msub.s  f10, f3, f9
    msub.s  f0, f2, f7
    lsi     f2, a3, 4
    add.s   f3, f1, f8
    sub.s   f1, f1, f8
    add.s   f4, f6, f11
    sub.s   f7, f5, f10
    add.s   f8, f2, f0
    sub.s   f0, f2, f0
    add.s   f2, f5, f10
    sub.s   f5, f6, f11
    add.s   f6, f3, f4
    add.s   f9, f1, f7
    sub.s   f3, f3, f4
    sub.s   f1, f1, f7
    add.s   f4, f8, f2
    sub.s   f7, f0, f5
    sub.s   f2, f8, f2
    add.s   f0, f0, f5
    lsi     f5, a11, 0
    mul.s   f8, f6, f5
    lsi     f10, a11, 864
    mul.s   f11, f9, f10
    mul.s   f5, f4, f5
    lsi     f12, a11, 4
    msub.s  f8, f4, f12
    lsi     f4, a12, 0
    mul.s   f13, f3, f4
    madd.s  f5, f6, f12
    mul.s   f6, f7, f10
    lsi     f10, a11, 868
    msub.s  f11, f7, f10
    lsi     f7, a12, 864
    mul.s   f12, f1, f7
    madd.s  f6, f9, f10
    neg.s   f8, f8
    mul.s   f4, f2, f4
    lsi     f9, a12, 4
    msub.s  f13, f2, f9
    neg.s   f2, f11
    mul.s   f7, f0, f7
    ssi     f5, a5, 0
    lsi     f5, a12, 868
    msub.s  f12, f0, f5
    ssi     f8, a8, 0
    madd.s  f4, f3, f9
    neg.s   f0, f13
    ssi     f6, a6, 0
    ssi     f2, a9, 864
    madd.s  f7, f1, f5
    neg.s   f1, f12
    ssi     f4, a6, 864
    ssi     f0, a9, 0
    ssi     f7, a7, 0
    ssi     f1, a10, 0
    addi    a3, a3, 8
    addi    a4, a4, 8
    addi    a5, a5, 8
    addi    a6, a6, 8
    addi    a7, a7, 8
    addi    a8, a8, -8
    addi    a9, a9, -8
    addi    a10, a10, -8
    addi    a11, a11, 8
    addi    a12, a12, 8
    addi    a13, a13, 32
    addi    a14, a14, 64
    addi    a15, a15, 96
.Lout_end11:
    retw
    .size   ssc_fft_out_11, .-ssc_fft_out_11

    .align  4
    .literal_position
    .global ssc_fft_out_12
    .type   ssc_fft_out_12, @function
ssc_fft_out_12:
    entry   a1, 32
    l32i    a3, a2, 0
    l32i    a4, a2, 4
    l32i    a5, a2, 8
    l32i    a6, a2, 12
    l32i    a7, a2, 16
    l32i    a8, a2, 20
    l32i    a9, a2, 24
    l32i    a10, a2, 28
    l32i    a11, a2, 32
    l32i    a12, a2, 36
    l32i    a13, a2, 40
    l32i    a14, a2, 44
    l32i    a15, a2, 48
    l32i    a2, a2, 52
    loop    a2, .Lout_end12
    lsi     f0, a3, 864
    lsi     f1, a3, 868
    lsi     f2, a4, 0
    lsi     f3, a4, 864
    lsi     f4, a4, 868
    lsi     f5, a13, 0
    mul.s   f6, f0, f5
    mul.s   f5, f1, f5
    lsi     f7, a14, 4
    mul.s   f8, f2, f7
    lsi     f9, a4, 4
    lsi     f10, a15, 0
    mul.s   f11, f3, f10
    mul.s   f10, f4, f10
    lsi     f12, a13, 4
    msub.s  f6, f1, f12
    madd.s  f5, f0, f12
    mul.s   f0, f9, f7
    lsi     f1, a3, 0
    lsi     f7, a14, 0
    madd.s  f8, f9, f7
    lsi     f9, a15, 4
    msub.s  f11, f4, f9
    madd.s  f10, f3, f9
    msub.s  f0, f2, f7
    lsi     f2, a3, 4
    add.s   f3, f1, f8
    sub.s   f1, f1, f8
    sub.s   f4, f6, f11
    add.s   f7, f5, f10
    add.s   f8, f2, f0
    sub.s   f0, f2, f0
    sub.s   f2, f5, f10
    add.s   f5, f6, f11
    add.s   f6, f3, f4
    add.s   f9, f1, f7
    sub.s   f3, f3, f4
    sub.s   f1, f1, f7
    add.s   f4, f8, f2
    sub.s   f7, f0, f5
    sub.s   f2, f8, f2
    add.s   f0, f0, f5
    lsi     f5, a11, 0
    mul.s   f8, f6, f5
    lsi     f10, a11, 864
    mul.s   f11, f9, f10
    mul.s   f5, f4, f5
    lsi     f12, a11, 4
    msub.s  f8, f4, f12
    lsi     f4, a12, 0
    mul.s   f13, f3, f4
    madd.s  f5, f6, f12
    mul.s   f6, f7, f10
    lsi     f10, a11, 868
    msub.s  f11, f7, f10
    lsi     f7, a12, 864
    mul.s   f12, f1, f7
    madd.s  f6, f9, f10
    neg.s   f8, f8
    mul.s   f4, f2, f4
    lsi     f9, a12, 4
    msub.s  f13, f2, f9
    neg.s   f2, f11
    mul.s   f7, f0, f7
    ssi     f5, a5, 0
    lsi     f5, a12, 868
    msub.s  f12, f0, f5
    ssi     f8, a8, 0
    madd.s  f4, f3, f9
    neg.s   f0, f13
    ssi     f6, a6, 0
    ssi     f2, a9, 864
    madd.s  f7, f1, f5
    neg.s   f1, f12
    ssi     f4, a6, 864
    ssi     f0, a9, 0
    ssi     f7, a7, 0
    ssi     f1, a10, 0
    addi    a3, a3, 8
    addi    a4, a4, 8
    addi    a5, a5, 8
    addi    a6, a6, 8
    addi    a7, a7, 8
    addi    a8, a8, -8
    addi    a9, a9, -8
    addi    a10, a10, -8
    addi    a11, a11, 8
    addi    a12, a12, 8
    addi    a13, a13, 32
    addi    a14, a14, 64
    addi    a15, a15, 96
.Lout_end12:
    retw
    .size   ssc_fft_out_12, .-ssc_fft_out_12

/* void ssc_short_out(const float *work, float *frame, float *tail): the 54 rotated values of a short block to their places */

    .align  4
    .literal_position
    .global ssc_short_out
    .type   ssc_short_out, @function
ssc_short_out:
    entry   a1, 48
    addi    a5, a2, 108
    addi    a5, a5, 108             /* value 27 */
    addi    a6, a3, 108
    addi    a6, a6, 108             /* frame + 54, rising */
    addmi   a7, a3, 256
    addi    a7, a7, 116
    addi    a7, a7, 40              /* frame + 103, falling */
    addi    a8, a4, 100
    addi    a8, a8, 96              /* tail + 49, falling */
    movi    a9, 9
    loop    a9, .Lsho_end
    lsi     f0, a2, 0
    neg.s   f0, f0
    lsi     f1, a5, 0
    neg.s   f1, f1
    lsi     f2, a2, 8
    neg.s   f2, f2
    lsi     f3, a5, 8
    neg.s   f3, f3
    ssi     f0, a8, 16
    lsi     f0, a2, 4
    ssi     f0, a6, 0
    ssi     f1, a7, 16
    lsi     f0, a5, 4
    ssi     f0, a4, 0
    lsi     f0, a2, 16
    neg.s   f0, f0
    lsi     f1, a5, 16
    neg.s   f1, f1
    ssi     f2, a8, 8
    lsi     f2, a2, 12
    ssi     f2, a6, 8
    ssi     f3, a7, 8
    lsi     f2, a5, 12
    ssi     f2, a4, 8
    ssi     f0, a8, 0
    lsi     f0, a2, 20
    ssi     f0, a6, 16
    ssi     f1, a7, 0
    lsi     f0, a5, 20
    ssi     f0, a4, 16
    addi    a2, a2, 24
    addi    a5, a5, 24
    addi    a6, a6, 24
    addi    a4, a4, 24
    addi    a7, a7, -24
    addi    a8, a8, -24
.Lsho_end:
    retw
    .size   ssc_short_out, .-ssc_short_out

/* void ssc_overlap(float *frame, const float *tail, float *overlap)
 * First 108 values of a block: the inner half of the window part lies mirrored in frame[54..107]. tail: 54 values for the next overlap. */

    .align  4
    .literal_position
    .global ssc_overlap
    .type   ssc_overlap, @function
ssc_overlap:
    entry   a1, 48
    addmi   a5, a2, 512
    addmi   a6, a4, 512
    movi    a7, ssc_window
    addi    a5, a5, -88             /* frame + 106 */
    addi    a6, a6, -88
    addmi   a8, a7, 512
    addi    a8, a8, -88
    movi    a9, 27
    loop    a9, .Lover_end
    lsi     f0, a5, 4
    lsi     f1, a7, 0
    mul.s   f2, f0, f1
    lsi     f3, a8, 4
    mul.s   f0, f0, f3
    lsi     f4, a5, 0
    lsi     f5, a7, 4
    mul.s   f6, f4, f5
    lsi     f7, a4, 0
    sub.s   f2, f7, f2
    lsi     f7, a8, 0
    mul.s   f4, f4, f7
    lsi     f8, a6, 4
    add.s   f0, f0, f8
    lsi     f8, a3, 0
    mul.s   f3, f8, f3
    mul.s   f1, f8, f1
    ssi     f2, a2, 0
    ssi     f0, a5, 4
    lsi     f0, a4, 4
    sub.s   f0, f0, f6
    ssi     f3, a4, 0
    ssi     f1, a6, 4
    lsi     f1, a6, 0
    add.s   f1, f4, f1
    lsi     f2, a3, 4
    mul.s   f3, f2, f7
    mul.s   f2, f2, f5
    ssi     f0, a2, 4
    ssi     f1, a5, 0
    ssi     f3, a4, 4
    ssi     f2, a6, 0
    addi    a2, a2, 8
    addi    a3, a3, 8
    addi    a4, a4, 8
    addi    a7, a7, 8
    addi    a5, a5, -8
    addi    a6, a6, -8
    addi    a8, a8, -8
.Lover_end:
    retw
    .size   ssc_overlap, .-ssc_overlap

/* void ssc_comb(float *y, int period, int n, const float *gain): n = multiple of 8, period >= 15 */

    .align  4
    .literal_position
    .global ssc_comb
    .type   ssc_comb, @function
ssc_comb:
    entry   a1, 48
    lsi     f13, a5, 0
    lsi     f14, a5, 4
    lsi     f15, a5, 8
    slli    a3, a3, 2
    sub     a3, a2, a3
    addi    a3, a3, -8
    lsi     f9, a3, 0
    lsi     f10, a3, 4
    lsi     f11, a3, 8
    lsi     f12, a3, 12
    addi    a3, a3, 16
    srli    a4, a4, 3
    loop    a4, .Lcomb_end
    add.s   f0, f12, f10
    lsi     f1, a3, 4
    lsi     f2, a3, 8
    lsi     f3, a3, 0
    add.s   f4, f3, f11
    lsi     f5, a3, 12
    lsi     f6, a2, 0
    madd.s  f6, f13, f11
    add.s   f7, f1, f12
    lsi     f8, a2, 4
    madd.s  f8, f13, f12
    madd.s  f6, f14, f0
    add.s   f0, f2, f3
    add.s   f9, f3, f9
    madd.s  f8, f14, f4
    lsi     f4, a2, 8
    madd.s  f4, f13, f3
    add.s   f10, f1, f10
    add.s   f11, f2, f11
    add.s   f12, f5, f12
    madd.s  f4, f14, f7
    add.s   f7, f5, f1
    madd.s  f6, f15, f9
    lsi     f9, a3, 16
    add.s   f3, f9, f3
    madd.s  f8, f15, f10
    lsi     f10, a3, 20
    madd.s  f4, f15, f11
    lsi     f11, a3, 24
    ssi     f6, a2, 0
    lsi     f6, a2, 12
    madd.s  f6, f13, f1
    add.s   f1, f10, f1
    ssi     f8, a2, 4
    add.s   f8, f9, f2
    madd.s  f6, f14, f0
    lsi     f0, a2, 16
    madd.s  f0, f13, f2
    add.s   f2, f11, f2
    madd.s  f6, f15, f12
    add.s   f12, f10, f5
    madd.s  f0, f14, f7
    add.s   f7, f11, f9
    ssi     f4, a2, 8
    lsi     f4, a2, 20
    madd.s  f4, f13, f5
    madd.s  f0, f15, f3
    lsi     f3, a2, 24
    madd.s  f3, f13, f9
    madd.s  f4, f14, f8
    lsi     f8, a2, 28
    madd.s  f8, f13, f10
    madd.s  f3, f14, f12
    lsi     f12, a3, 28
    add.s   f5, f12, f5
    madd.s  f8, f14, f7
    madd.s  f4, f15, f1
    madd.s  f3, f15, f2
    ssi     f6, a2, 12
    madd.s  f8, f15, f5
    ssi     f0, a2, 16
    ssi     f4, a2, 20
    ssi     f3, a2, 24
    ssi     f8, a2, 28
    addi    a2, a2, 32
    addi    a3, a3, 32
.Lcomb_end:
    retw
    .size   ssc_comb, .-ssc_comb

/* void ssc_comb_fade(float *y, int old_period, int new_period, const float *gain): 108 values; gain: three old, three new ones */

    .align  4
    .literal_position
    .global ssc_comb_fade
    .type   ssc_comb_fade, @function
ssc_comb_fade:
    entry   a1, 48
    slli    a3, a3, 2
    slli    a4, a4, 2
    sub     a3, a2, a3
    sub     a4, a2, a4
    addi    a3, a3, -8
    addi    a4, a4, -8
    movi    a6, ssc_window
    movi    a7, 127
    slli    a7, a7, 23              /* 1.0 */
    wfr     f15, a7
    movi    a7, 54
    loop    a7, .Lfade_end
    lsi     f0, a6, 0
    mul.s   f0, f0, f0
    lsi     f1, a6, 4
    mul.s   f1, f1, f1
    lsi     f2, a5, 0
    sub.s   f3, f15, f0
    lsi     f4, a5, 4
    sub.s   f5, f15, f1
    lsi     f6, a3, 16
    mul.s   f7, f2, f3
    mul.s   f8, f4, f3
    mul.s   f2, f2, f5
    mul.s   f4, f4, f5
    lsi     f9, a3, 4
    lsi     f10, a2, 0
    lsi     f11, a3, 12
    add.s   f12, f11, f9
    lsi     f13, a2, 4
    madd.s  f13, f2, f11
    lsi     f2, a3, 8
    madd.s  f10, f7, f2
    add.s   f2, f6, f2
    lsi     f7, a3, 0
    add.s   f6, f6, f7
    madd.s  f10, f8, f12
    madd.s  f13, f4, f2
    lsi     f2, a3, 20
    add.s   f2, f2, f9
    lsi     f4, a5, 8
    mul.s   f5, f4, f5
    mul.s   f3, f4, f3
    lsi     f4, a5, 12
    mul.s   f7, f4, f1
    mul.s   f4, f4, f0
    madd.s  f10, f3, f6
    madd.s  f13, f5, f2
    lsi     f2, a4, 16
    lsi     f3, a4, 8
    madd.s  f10, f4, f3
    add.s   f3, f2, f3
    lsi     f4, a5, 16
    mul.s   f5, f4, f0
    mul.s   f4, f4, f1
    lsi     f6, a4, 12
    madd.s  f13, f7, f6
    lsi     f7, a4, 4
    add.s   f6, f6, f7
    lsi     f8, a4, 0
    add.s   f2, f2, f8
    madd.s  f13, f4, f3
    madd.s  f10, f5, f6
    lsi     f3, a4, 20
    add.s   f3, f3, f7
    lsi     f4, a5, 20
    mul.s   f1, f4, f1
    mul.s   f0, f4, f0
    madd.s  f13, f1, f3
    madd.s  f10, f0, f2
    ssi     f13, a2, 4
    ssi     f10, a2, 0
    addi    a2, a2, 8
    addi    a3, a3, 8
    addi    a4, a4, 8
    addi    a6, a6, 8
.Lfade_end:
    retw
    .size   ssc_comb_fade, .-ssc_comb_fade

/* void ssc_scale(float *x, int n, float gain): n = multiple of 8 */

    .align  4
    .literal_position
    .global ssc_scale
    .type   ssc_scale, @function
ssc_scale:
    entry   a1, 32
    wfr     f15, a4
    srli    a3, a3, 3
    loop    a3, .Lscale_end
    lsi     f0, a2, 0
    mul.s   f0, f0, f15
    lsi     f1, a2, 4
    mul.s   f1, f1, f15
    lsi     f2, a2, 8
    mul.s   f2, f2, f15
    lsi     f3, a2, 12
    mul.s   f3, f3, f15
    ssi     f0, a2, 0
    lsi     f0, a2, 16
    mul.s   f0, f0, f15
    ssi     f1, a2, 4
    lsi     f1, a2, 20
    mul.s   f1, f1, f15
    ssi     f2, a2, 8
    lsi     f2, a2, 24
    mul.s   f2, f2, f15
    ssi     f3, a2, 12
    lsi     f3, a2, 28
    mul.s   f3, f3, f15
    ssi     f0, a2, 16
    ssi     f1, a2, 20
    ssi     f2, a2, 24
    ssi     f3, a2, 28
    addi    a2, a2, 32
.Lscale_end:
    retw
    .size   ssc_scale, .-ssc_scale

/* void ssc_copy(float *to, const float *from, int n): forward, n = multiple of 6; the areas may overlap if to < from */

    .align  4
    .literal_position
    .global ssc_copy
    .type   ssc_copy, @function
ssc_copy:
    entry   a1, 32
    movi    a5, 6
    quou    a4, a4, a5
    loop    a4, .Lcopy_end
    l32i    a8, a3, 0
    l32i    a9, a3, 4
    l32i    a10, a3, 8
    l32i    a11, a3, 12
    l32i    a12, a3, 16
    l32i    a13, a3, 20
    s32i    a8, a2, 0
    s32i    a9, a2, 4
    s32i    a10, a2, 8
    s32i    a11, a2, 12
    s32i    a12, a2, 16
    s32i    a13, a2, 20
    addi    a3, a3, 24
    addi    a2, a2, 24
.Lcopy_end:
    retw
    .size   ssc_copy, .-ssc_copy

/* void ssc_out_s32(const float *l, const float *r, int32_t *pcm, int n) / ssc_out_s16(.., int16_t *pcm, ..): n even
 * round.s rounds to nearest, ties to even, and saturates. */

    .align  4
    .literal_position
    .global ssc_out_s32
    .type   ssc_out_s32, @function
ssc_out_s32:
    entry   a1, 32
    movi    a14, 0x7fffff80
    movi    a15, -1
    srli    a15, a15, 1
    srli    a5, a5, 1
    loop    a5, .Ls32_end
    lsi     f0, a2, 0
    lsi     f1, a3, 0
    lsi     f2, a2, 4
    lsi     f3, a3, 4
    add.s   f0, f0, f0
    add.s   f1, f1, f1
    add.s   f2, f2, f2
    add.s   f3, f3, f3
    round.s a8, f0, 15              /* * 65536 */
    round.s a9, f1, 15
    round.s a10, f2, 15
    round.s a11, f3, 15
    max     a13, a8, a9
    max     a12, a10, a11
    max     a13, a13, a12
    addi    a2, a2, 8
    addi    a3, a3, 8
    bge     a13, a14, .Ls32_top     /* the last step below 2^31 counts as full scale */
.Ls32_store:
    s32i    a8, a4, 0
    s32i    a9, a4, 4
    s32i    a10, a4, 8
    s32i    a11, a4, 12
    addi    a4, a4, 16
.Ls32_end:
    retw
.Ls32_top:
    blt     a8, a14, .Ls32_a
    mov     a8, a15
.Ls32_a:
    blt     a9, a14, .Ls32_b
    mov     a9, a15
.Ls32_b:
    blt     a10, a14, .Ls32_c
    mov     a10, a15
.Ls32_c:
    blt     a11, a14, .Ls32_store
    mov     a11, a15
    j       .Ls32_store
    .size   ssc_out_s32, .-ssc_out_s32

    .align  4
    .literal_position
    .global ssc_out_s16
    .type   ssc_out_s16, @function
ssc_out_s16:
    entry   a1, 32
    srli    a5, a5, 1
    loop    a5, .Ls16_end
    lsi     f0, a2, 0
    lsi     f1, a3, 0
    lsi     f2, a2, 4
    lsi     f3, a3, 4
    round.s a8, f0, 0
    round.s a9, f1, 0
    round.s a10, f2, 0
    round.s a11, f3, 0
    clamps  a8, a8, 15
    clamps  a9, a9, 15
    clamps  a10, a10, 15
    clamps  a11, a11, 15
    s16i    a8, a4, 0
    s16i    a9, a4, 2
    s16i    a10, a4, 4
    s16i    a11, a4, 6
    addi    a2, a2, 8
    addi    a3, a3, 8
    addi    a4, a4, 8
.Ls16_end:
    retw
    .size   ssc_out_s16, .-ssc_out_s16
#endif
