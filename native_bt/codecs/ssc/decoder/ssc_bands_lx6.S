/* Part of the SSC decoder: loops of the band decoder for the Xtensa LX6 (ESP32), written by codecs/tools/gen_ssc_lx6.py. Same operations as in
 * ssc_band_kernels.c, in an order without pipeline stalls. Everything runs from flash through the instruction cache.
 * Derived from libopus 1.1 (BSD license, see COPYING.opus). */
#if defined(__XTENSA__)
    .text

/* void ssc_rotate(float *x, int len, int stride, float c, float s) */

    .align  4
    .literal_position
    .global ssc_rotate
    .type   ssc_rotate, @function
ssc_rotate:
    entry   a1, 48
    wfr     f14, a5
    wfr     f15, a6
    sub     a7, a3, a4              /* steps upwards */
    blti    a7, 1, .Lrot_ret
    bnei    a4, 1, .Lrot_far
    lsi     f13, a2, 0              /* neighbours: every step uses the result of the one before */
    srli    a8, a7, 2
    loopnez a8, .Lrot_up4
    mul.s   f0, f15, f13
    lsi     f1, a2, 4
    lsi     f2, a2, 8
    madd.s  f0, f14, f1
    lsi     f3, a2, 12
    mul.s   f4, f14, f13
    mul.s   f5, f15, f0
    mul.s   f0, f14, f0
    msub.s  f4, f15, f1
    madd.s  f5, f14, f2
    msub.s  f0, f15, f2
    lsi     f1, a2, 16
    ssi     f4, a2, 0
    mul.s   f2, f15, f5
    mul.s   f4, f14, f5
    ssi     f0, a2, 4
    madd.s  f2, f14, f3
    msub.s  f4, f15, f3
    mul.s   f0, f15, f2
    mul.s   f2, f14, f2
    ssi     f4, a2, 8
    madd.s  f0, f14, f1
    msub.s  f2, f15, f1
    mov.s   f13, f0
    ssi     f2, a2, 12
    addi    a2, a2, 16
.Lrot_up4:
    extui   a8, a7, 0, 2
    loopnez a8, .Lrot_up1
    lsi     f1, a2, 4
    mul.s   f2, f15, f13
    mul.s   f3, f14, f13
    madd.s  f2, f14, f1
    msub.s  f3, f15, f1
    mov     a9, a2
    addi    a2, a2, 4
    mov.s   f13, f2
    ssi     f3, a9, 0
.Lrot_up1:
    ssi     f13, a2, 0
    addi    a7, a7, -1              /* one step less downwards */
    blti    a7, 1, .Lrot_ret
    addi    a2, a2, -4              /* value len - 2, just written */
    lsi     f13, a2, 0
    srli    a8, a7, 2
    addi    a2, a2, -16
    loopnez a8, .Lrot_down4
    lsi     f0, a2, 12
    mul.s   f1, f14, f0
    lsi     f2, a2, 8
    mul.s   f3, f14, f2
    lsi     f4, a2, 4
    msub.s  f1, f15, f13
    mul.s   f5, f14, f4
    mul.s   f0, f15, f0
    mul.s   f2, f15, f2
    msub.s  f3, f15, f1
    mul.s   f4, f15, f4
    lsi     f6, a2, 0
    mul.s   f7, f14, f6
    msub.s  f5, f15, f3
    madd.s  f0, f14, f13
    mul.s   f6, f15, f6
    madd.s  f2, f14, f1
    msub.s  f7, f15, f5
    madd.s  f4, f14, f3
    ssi     f0, a2, 16
    madd.s  f6, f14, f5
    ssi     f2, a2, 12
    mov.s   f13, f7
    ssi     f4, a2, 8
    ssi     f6, a2, 4
    addi    a2, a2, -16
.Lrot_down4:
    addi    a2, a2, 16
    extui   a8, a7, 0, 2
    loopnez a8, .Lrot_down1
    addi    a2, a2, -4
    lsi     f1, a2, 0
    mul.s   f2, f15, f1
    mul.s   f3, f14, f1
    madd.s  f2, f14, f13
    msub.s  f3, f15, f13
    ssi     f2, a2, 4
    mov.s   f13, f3
.Lrot_down1:
    ssi     f13, a2, 0
.Lrot_ret:
    retw
.Lrot_far:
    slli    a4, a4, 2
    add     a3, a2, a4
    srli    a8, a7, 1
    loopnez a8, .Lrot_far2
    lsi     f0, a2, 0
    mul.s   f1, f15, f0
    mul.s   f0, f14, f0
    lsi     f2, a2, 4
    mul.s   f3, f15, f2
    mul.s   f2, f14, f2
    lsi     f4, a3, 0
    madd.s  f1, f14, f4
    msub.s  f0, f15, f4
    lsi     f4, a3, 4
    madd.s  f3, f14, f4
    msub.s  f2, f15, f4
    ssi     f1, a3, 0
    ssi     f0, a2, 0
    ssi     f3, a3, 4
    ssi     f2, a2, 4
    addi    a2, a2, 8
    addi    a3, a3, 8
.Lrot_far2:
    bbci    a7, 0, .Lrot_even
    lsi     f0, a2, 0
    lsi     f1, a3, 0
    mul.s   f2, f15, f0
    mul.s   f3, f14, f0
    madd.s  f2, f14, f1
    msub.s  f3, f15, f1
    ssi     f2, a3, 0
    ssi     f3, a2, 0
    addi    a2, a2, 4
    addi    a3, a3, 4
.Lrot_even:
    srli    a8, a4, 2               /* downwards from x[len - 2 stride - 1] */
    sub     a7, a7, a8
    blti    a7, 1, .Lrot_ret
    sub     a2, a2, a4
    sub     a3, a3, a4
    bbci    a7, 0, .Lrot_even2
    addi    a2, a2, -4
    addi    a3, a3, -4
    lsi     f0, a2, 0
    lsi     f1, a3, 0
    mul.s   f2, f15, f0
    mul.s   f3, f14, f0
    madd.s  f2, f14, f1
    msub.s  f3, f15, f1
    ssi     f2, a3, 0
    ssi     f3, a2, 0
.Lrot_even2:
    srli    a8, a7, 1
    loopnez a8, .Lrot_far3
    addi    a2, a2, -8
    addi    a3, a3, -8
    lsi     f0, a2, 0
    mul.s   f1, f15, f0
    mul.s   f0, f14, f0
    lsi     f2, a2, 4
    mul.s   f3, f15, f2
    mul.s   f2, f14, f2
    lsi     f4, a3, 0
    madd.s  f1, f14, f4
    msub.s  f0, f15, f4
    lsi     f4, a3, 4
    madd.s  f3, f14, f4
    msub.s  f2, f15, f4
    ssi     f1, a3, 0
    ssi     f0, a2, 0
    ssi     f3, a3, 4
    ssi     f2, a2, 4
.Lrot_far3:
    retw
    .size   ssc_rotate, .-ssc_rotate

/* void ssc_pulses(float *x, int n, float g) */

    .align  4
    .literal_position
    .global ssc_pulses
    .type   ssc_pulses, @function
ssc_pulses:
    entry   a1, 32
    wfr     f15, a4
    srli    a5, a3, 2
    loopnez a5, .Lpul_4
    l32i    a8, a2, 0
    l32i    a9, a2, 4
    l32i    a10, a2, 8
    l32i    a11, a2, 12
    float.s f0, a8, 0
    float.s f1, a9, 0
    float.s f2, a10, 0
    float.s f3, a11, 0
    mul.s   f1, f1, f15
    mul.s   f0, f0, f15
    mul.s   f2, f2, f15
    mul.s   f3, f3, f15
    ssi     f1, a2, 4
    ssi     f0, a2, 0
    ssi     f2, a2, 8
    ssi     f3, a2, 12
    addi    a2, a2, 16
.Lpul_4:
    extui   a5, a3, 0, 2
    loopnez a5, .Lpul_1
    l32i    a8, a2, 0
    addi    a2, a2, 4
    nop
    float.s f0, a8, 0
    nop
    mul.s   f0, f0, f15
    mov     a9, a2
    addi    a9, a9, -4
    ssi     f0, a9, 0
.Lpul_1:
    retw
    .size   ssc_pulses, .-ssc_pulses

/* void ssc_products(const float *x, const float *y, int n, float *sum) */

    .align  4
    .literal_position
    .global ssc_products
    .type   ssc_products, @function
ssc_products:
    entry   a1, 32
    movi    a6, 0
    wfr     f14, a6
    wfr     f15, a6
    srli    a4, a4, 2
    loop    a4, .Lpro_end
    lsi     f0, a2, 0
    lsi     f1, a3, 0
    madd.s  f14, f1, f0
    madd.s  f15, f1, f1
    lsi     f0, a2, 4
    lsi     f1, a3, 4
    madd.s  f14, f1, f0
    madd.s  f15, f1, f1
    lsi     f0, a2, 8
    lsi     f1, a3, 8
    madd.s  f14, f1, f0
    madd.s  f15, f1, f1
    lsi     f0, a2, 12
    lsi     f1, a3, 12
    madd.s  f14, f1, f0
    madd.s  f15, f1, f1
    addi    a2, a2, 16
    addi    a3, a3, 16
.Lpro_end:
    ssi     f14, a5, 0
    ssi     f15, a5, 4
    retw
    .size   ssc_products, .-ssc_products

/* void ssc_merge(float *x, float *y, int n, float mid, float left, float right) */

    .align  4
    .literal_position
    .global ssc_merge
    .type   ssc_merge, @function
ssc_merge:
    entry   a1, 32
    wfr     f13, a5
    wfr     f14, a6
    wfr     f15, a7
    srli    a4, a4, 2
    loop    a4, .Lmer_end
    lsi     f0, a3, 0
    neg.s   f1, f0
    lsi     f2, a3, 4
    neg.s   f3, f2
    lsi     f4, a2, 0
    madd.s  f1, f13, f4
    madd.s  f0, f13, f4
    lsi     f4, a3, 8
    neg.s   f5, f4
    lsi     f6, a2, 4
    madd.s  f3, f13, f6
    madd.s  f2, f13, f6
    mul.s   f1, f1, f14
    lsi     f6, a3, 12
    neg.s   f7, f6
    mul.s   f0, f0, f15
    lsi     f8, a2, 8
    madd.s  f5, f13, f8
    madd.s  f4, f13, f8
    mul.s   f3, f3, f14
    mul.s   f2, f2, f15
    ssi     f1, a2, 0
    lsi     f1, a2, 12
    madd.s  f7, f13, f1
    madd.s  f6, f13, f1
    mul.s   f1, f5, f14
    ssi     f0, a3, 0
    mul.s   f0, f4, f15
    ssi     f3, a2, 4
    ssi     f2, a3, 4
    mul.s   f2, f7, f14
    mul.s   f3, f6, f15
    ssi     f1, a2, 8
    ssi     f0, a3, 8
    ssi     f2, a2, 12
    ssi     f3, a3, 12
    addi    a2, a2, 16
    addi    a3, a3, 16
.Lmer_end:
    retw
    .size   ssc_merge, .-ssc_merge

/* void ssc_scale_to(float *to, const float *from, int n, float g) */

    .align  4
    .literal_position
    .global ssc_scale_to
    .type   ssc_scale_to, @function
ssc_scale_to:
    entry   a1, 32
    wfr     f15, a5
    srli    a4, a4, 2
    loop    a4, .Lsca_end
    lsi     f0, a3, 0
    mul.s   f0, f0, f15
    lsi     f1, a3, 4
    mul.s   f1, f1, f15
    lsi     f2, a3, 8
    mul.s   f2, f2, f15
    lsi     f3, a3, 12
    mul.s   f3, f3, f15
    ssi     f0, a2, 0
    ssi     f1, a2, 4
    ssi     f2, a2, 8
    ssi     f3, a2, 12
    addi    a2, a2, 16
    addi    a3, a3, 16
.Lsca_end:
    retw
    .size   ssc_scale_to, .-ssc_scale_to
#endif
