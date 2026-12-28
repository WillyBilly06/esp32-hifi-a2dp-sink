/* Opus decoder, CELT layer: inner loops for the Xtensa LX6 (ESP32), written by codecs/tools/gen_opus_lx6.py. Same results as
 * celt_kernels.c, in an order without pipeline stalls. Everything runs from flash through the instruction cache.
 * Derived from libopus 1.5.2 (BSD license, see celt_dec.c). */
#if defined(__XTENSA__)
    .text

/* void celt_rotate(celt_norm *x, int len, int stride, int c, int s): pairs stride apart, upwards, then downwards */

    .align  4
    .literal_position
    .global celt_rotate
    .type   celt_rotate, @function
celt_rotate:
    entry   a1, 32
    blti    a3, 2, .Lrot_ret
    s32i    a3, a1, 0
    s32i    a4, a1, 4
    mov     a7, a4
    mov     a4, a5
    mov     a5, a6
    bgei    a7, 2, .Lapart
    addi    a3, a3, -1              /* pairs */
    l16si   a8, a2, 0
    srli    a6, a3, 1
    extui   a7, a3, 0, 1
    loopnez a6, .Lup2_end
    l16si   a6, a2, 2
    mul16s  a9, a5, a8
    mul16s  a10, a4, a8
    mul16s  a11, a4, a6
    mul16s  a6, a5, a6
    add     a9, a9, a11
    addmi   a9, a9, 16384
    srai    a9, a9, 15
    sub     a6, a10, a6
    l16si   a10, a2, 4
    mul16s  a11, a4, a9
    addmi   a6, a6, 16384
    mul16s  a12, a5, a10
    srai    a6, a6, 15
    sub     a11, a11, a12
    mul16s  a9, a5, a9
    s16i    a6, a2, 0
    mul16s  a6, a4, a10
    addmi   a10, a11, 16384
    srai    a10, a10, 15
    add     a6, a9, a6
    s16i    a10, a2, 2
    addmi   a6, a6, 16384
    srai    a8, a6, 15
    addi    a2, a2, 4
.Lup2_end:
    beqz    a7, .Lup_done
    l16si   a6, a2, 2
    mul16s  a9, a4, a8
    mul16s  a10, a5, a8
    mul16s  a11, a5, a6
    mul16s  a6, a4, a6
    sub     a9, a9, a11
    addmi   a9, a9, 16384
    srai    a9, a9, 15
    add     a6, a10, a6
    s16i    a9, a2, 0
    addmi   a6, a6, 16384
    srai    a8, a6, 15
    addi    a2, a2, 2
.Lup_done:
    s16i    a8, a2, 0               /* last value */
    addi    a2, a2, -6              /* three below */
    addi    a3, a3, -1
    l16si   a8, a2, 4
    srli    a6, a3, 1
    extui   a7, a3, 0, 1
    loopnez a6, .Ldn2_end
    l16si   a3, a2, 2
    mul16s  a6, a5, a8
    mul16s  a9, a4, a8
    mul16s  a10, a4, a3
    mul16s  a3, a5, a3
    sub     a6, a10, a6
    addmi   a6, a6, 16384
    srai    a6, a6, 15
    add     a3, a3, a9
    l16si   a9, a2, 0
    mul16s  a10, a4, a6
    addmi   a3, a3, 16384
    mul16s  a11, a5, a9
    srai    a3, a3, 15
    add     a10, a11, a10
    mul16s  a9, a4, a9
    s16i    a3, a2, 4
    mul16s  a3, a5, a6
    addmi   a6, a10, 16384
    srai    a6, a6, 15
    sub     a3, a9, a3
    s16i    a6, a2, 2
    addmi   a3, a3, 16384
    srai    a8, a3, 15
    addi    a2, a2, -4
.Ldn2_end:
    addi    a2, a2, 4
    beqz    a7, .Ldn_done
    addi    a2, a2, -2
    l16si   a3, a2, 0
    mul16s  a6, a4, a8
    mul16s  a9, a5, a8
    mul16s  a10, a5, a3
    mul16s  a3, a4, a3
    add     a6, a10, a6
    addmi   a6, a6, 16384
    srai    a6, a6, 15
    sub     a3, a3, a9
    s16i    a6, a2, 2
    addmi   a3, a3, 16384
    srai    a8, a3, 15
.Ldn_done:
    s16i    a8, a2, 0
.Lrot_ret:
    retw
.Lapart:
    sub     a6, a3, a7
    slli    a8, a7, 1
    add     a3, a2, a8
    extui   a7, a6, 0, 1
    srli    a6, a6, 1
    loop    a6, .Lap2_end
    l16si   a6, a2, 0
    l16si   a8, a3, 0
    l16si   a9, a2, 2
    mul16s  a10, a5, a6
    mul16s  a11, a4, a8
    mul16s  a6, a4, a6
    mul16s  a8, a5, a8
    add     a10, a11, a10
    l16si   a11, a3, 2
    addmi   a10, a10, 16384
    sub     a6, a6, a8
    mul16s  a8, a4, a11
    mul16s  a12, a5, a9
    srai    a10, a10, 15
    addmi   a6, a6, 16384
    mul16s  a9, a4, a9
    mul16s  a11, a5, a11
    s16i    a10, a3, 0
    add     a8, a8, a12
    srai    a6, a6, 15
    addmi   a8, a8, 16384
    s16i    a6, a2, 0
    sub     a6, a9, a11
    srai    a8, a8, 15
    addmi   a6, a6, 16384
    s16i    a8, a3, 2
    srai    a6, a6, 15
    s16i    a6, a2, 2
    addi    a2, a2, 4
    addi    a3, a3, 4
.Lap2_end:
    beqz    a7, .Lap_down
    l16si   a6, a2, 0
    l16si   a8, a3, 0
    mul16s  a9, a5, a6
    mul16s  a10, a4, a8
    mul16s  a6, a4, a6
    mul16s  a8, a5, a8
    add     a9, a10, a9
    addmi   a9, a9, 16384
    sub     a6, a6, a8
    srai    a8, a9, 15
    addmi   a6, a6, 16384
    s16i    a8, a3, 0
    srai    a6, a6, 15
    s16i    a6, a2, 0
    addi    a2, a2, 2
    addi    a3, a3, 2
.Lap_down:
    l32i    a8, a1, 4
    l32i    a6, a1, 0
    slli    a8, a8, 1
    sub     a6, a6, a8              /* len - 2 stride */
    sub     a2, a2, a8
    sub     a3, a3, a8
    addi    a2, a2, -4
    addi    a3, a3, -4
    extui   a7, a6, 0, 1
    srli    a6, a6, 1
    loopnez a6, .Lad2_end
    l16si   a6, a2, 0
    l16si   a8, a3, 0
    l16si   a9, a2, 2
    mul16s  a10, a5, a6
    mul16s  a11, a4, a8
    mul16s  a6, a4, a6
    mul16s  a8, a5, a8
    add     a10, a11, a10
    l16si   a11, a3, 2
    addmi   a10, a10, 16384
    sub     a6, a6, a8
    mul16s  a8, a4, a11
    mul16s  a12, a5, a9
    srai    a10, a10, 15
    addmi   a6, a6, 16384
    mul16s  a9, a4, a9
    mul16s  a11, a5, a11
    s16i    a10, a3, 0
    add     a8, a8, a12
    srai    a6, a6, 15
    addmi   a8, a8, 16384
    s16i    a6, a2, 0
    sub     a6, a9, a11
    srai    a8, a8, 15
    addmi   a6, a6, 16384
    s16i    a8, a3, 2
    srai    a6, a6, 15
    s16i    a6, a2, 2
    addi    a2, a2, -4
    addi    a3, a3, -4
.Lad2_end:
    beqz    a7, .Lad_done
    addi    a2, a2, 2
    addi    a3, a3, 2
    l16si   a6, a2, 0
    l16si   a8, a3, 0
    mul16s  a9, a5, a6
    mul16s  a10, a4, a8
    mul16s  a6, a4, a6
    mul16s  a8, a5, a8
    add     a9, a10, a9
    addmi   a9, a9, 16384
    sub     a6, a6, a8
    srai    a8, a9, 15
    addmi   a6, a6, 16384
    s16i    a8, a3, 0
    srai    a6, a6, 15
    s16i    a6, a2, 0
.Lad_done:
    retw
    .size   celt_rotate, .-celt_rotate

/* void celt_scale(celt_norm *x, int n, int g, int shift): x = (g x + rounding) >> shift, shift > 0 */

    .align  4
    .literal_position
    .global celt_scale
    .type   celt_scale, @function
celt_scale:
    entry   a1, 32
    movi    a6, 1
    ssl     a5
    sll     a6, a6
    srli    a6, a6, 1
    ssr     a5
    extui   a7, a3, 0, 2
    srli    a3, a3, 2
    loopnez a3, .Lscale_end
    l16si   a3, a2, 0
    l16si   a5, a2, 2
    l16si   a8, a2, 4
    mul16s  a3, a3, a4
    mul16s  a5, a5, a4
    add     a3, a3, a6
    mul16s  a8, a8, a4
    sra     a3, a3
    add     a5, a5, a6
    l16si   a9, a2, 6
    s16i    a3, a2, 0
    sra     a3, a5
    mul16s  a5, a9, a4
    add     a8, a8, a6
    s16i    a3, a2, 2
    sra     a3, a8
    add     a5, a5, a6
    s16i    a3, a2, 4
    sra     a3, a5
    s16i    a3, a2, 6
    addi    a2, a2, 8
.Lscale_end:
    loopnez a7, .Lscale_one
    l16si   a3, a2, 0
    mul16s  a3, a3, a4
    add     a3, a3, a6
    sra     a3, a3
    s16i    a3, a2, 0
    addi    a2, a2, 2
.Lscale_one:
    retw
    .size   celt_scale, .-celt_scale

/* void celt_scale_to(celt_norm *to, const celt_norm *from, int n, int g) */

    .align  4
    .literal_position
    .global celt_scale_to
    .type   celt_scale_to, @function
celt_scale_to:
    entry   a1, 32
    extui   a7, a4, 0, 2
    srli    a4, a4, 2
    loopnez a4, .Lscaleto_end
    l16si   a4, a3, 0
    l16si   a6, a3, 2
    l16si   a8, a3, 4
    mul16s  a4, a4, a5
    mul16s  a6, a6, a5
    mul16s  a8, a8, a5
    srai    a4, a4, 15
    l16si   a9, a3, 6
    srai    a6, a6, 15
    s16i    a4, a2, 0
    mul16s  a4, a9, a5
    srai    a8, a8, 15
    s16i    a6, a2, 2
    srai    a4, a4, 15
    s16i    a8, a2, 4
    s16i    a4, a2, 6
    addi    a2, a2, 8
    addi    a3, a3, 8
.Lscaleto_end:
    loopnez a7, .Lscaleto_one
    l16si   a4, a3, 0
    mul16s  a4, a4, a5
    srai    a4, a4, 15
    s16i    a4, a2, 0
    addi    a2, a2, 2
    addi    a3, a3, 2
.Lscaleto_one:
    retw
    .size   celt_scale_to, .-celt_scale_to

/* void celt_denormalise_band(celt_sig *f, const celt_norm *x, int n, int g, int shift): f may overwrite values of x that were read before */

    .align  4
    .literal_position
    .global celt_denormalise_band
    .type   celt_denormalise_band, @function
celt_denormalise_band:
    entry   a1, 32
    bgez    a6, .Lright
    neg     a6, a6
    ssl     a6
    sll     a5, a5
    movi    a6, 0
.Lright:
    ssr     a6
    extui   a7, a4, 0, 2
    srli    a4, a4, 2
    loopnez a4, .Llevel_end
    l16si   a4, a3, 0
    l16si   a6, a3, 2
    l16si   a8, a3, 4
    mull    a4, a4, a5
    mull    a6, a6, a5
    mull    a8, a8, a5
    sra     a4, a4
    l16si   a9, a3, 6
    sra     a6, a6
    s32i    a4, a2, 0
    mull    a4, a9, a5
    sra     a8, a8
    s32i    a6, a2, 4
    sra     a4, a4
    s32i    a8, a2, 8
    s32i    a4, a2, 12
    addi    a2, a2, 16
    addi    a3, a3, 8
.Llevel_end:
    loopnez a7, .Llevel_one
    l16si   a4, a3, 0
    mull    a4, a4, a5
    sra     a4, a4
    s32i    a4, a2, 0
    addi    a2, a2, 4
    addi    a3, a3, 2
.Llevel_one:
    retw
    .size   celt_denormalise_band, .-celt_denormalise_band

/* opus_val32 celt_dot(const celt_norm *x, const celt_norm *y, int n): sum of the products */

    .align  4
    .literal_position
    .global celt_dot
    .type   celt_dot, @function
celt_dot:
    entry   a1, 32
    movi    a5, 0
    wsr.acclo a5
    wsr.acchi a5
    or      a6, a2, a3
    bbsi    a6, 1, .Ldot_rest       /* not at a word */
    beq     a2, a3, .Lenergy
    srli    a5, a4, 2
    extui   a4, a4, 0, 2
    loopnez a5, .Ldot_end
    l32i    a5, a2, 0
    l32i    a6, a3, 0
    l32i    a7, a2, 4
    l32i    a8, a3, 4
    mula.aa.ll a5, a6
    mula.aa.hh a5, a6
    mula.aa.ll a7, a8
    mula.aa.hh a7, a8
    addi    a2, a2, 8
    addi    a3, a3, 8
.Ldot_end:
.Ldot_rest:
    loopnez a4, .Ldot_one
    l16si   a5, a2, 0
    l16si   a6, a3, 0
    addi    a2, a2, 2
    addi    a3, a3, 2
    mula.aa.ll a5, a6
.Ldot_one:
    rsr.acclo a2
    retw
.Lenergy:
    srli    a5, a4, 3
    extui   a4, a4, 0, 3
    loopnez a5, .Lenergy_end
    l32i    a3, a2, 0
    l32i    a5, a2, 4
    l32i    a6, a2, 8
    l32i    a7, a2, 12
    mula.aa.ll a3, a3
    mula.aa.hh a3, a3
    mula.aa.ll a5, a5
    mula.aa.hh a5, a5
    mula.aa.ll a6, a6
    mula.aa.hh a6, a6
    mula.aa.ll a7, a7
    mula.aa.hh a7, a7
    addi    a2, a2, 16
.Lenergy_end:
    loopnez a4, .Lenergy_one
    l16si   a5, a2, 0
    addi    a2, a2, 2
    mula.aa.ll a5, a5
.Lenergy_one:
    rsr.acclo a2
    retw
    .size   celt_dot, .-celt_dot

/* void celt_merge(celt_norm *x, celt_norm *y, int n, int mid, int left, int right, int shift_l, int shift_r): n even */

    .align  4
    .literal_position
    .global celt_merge
    .type   celt_merge, @function
celt_merge:
    entry   a1, 32
    s32i    a0, a1, 0
    l32i    a8, a1, 32
    l32i    a9, a1, 36
    movi    a12, 1
    ssl     a8
    sll     a10, a12
    ssl     a9
    sll     a11, a12
    srli    a10, a10, 1
    srli    a11, a11, 1
    srli    a4, a4, 1
    loop    a4, .Lmerge_end
    l16si   a0, a2, 0
    l16si   a12, a2, 2
    l16si   a13, a3, 0
    mul16s  a0, a5, a0
    mul16s  a12, a5, a12
    addmi   a0, a0, 16384
    srai    a0, a0, 15
    addmi   a12, a12, 16384
    srai    a12, a12, 15
    sub     a14, a0, a13
    add     a0, a0, a13
    mul16s  a13, a6, a14
    mul16s  a0, a7, a0
    add     a13, a13, a10
    l16si   a14, a3, 2
    add     a0, a0, a11
    ssr     a8
    sub     a15, a12, a14
    add     a12, a12, a14
    mul16s  a14, a6, a15
    mul16s  a12, a7, a12
    add     a14, a14, a10
    sra     a13, a13
    sra     a14, a14
    add     a12, a12, a11
    s16i    a13, a2, 0
    ssr     a9
    s16i    a14, a2, 2
    sra     a0, a0
    sra     a12, a12
    s16i    a0, a3, 0
    s16i    a12, a3, 2
    addi    a2, a2, 4
    addi    a3, a3, 4
.Lmerge_end:
    l32i    a0, a1, 0
    retw
    .size   celt_merge, .-celt_merge

/* void celt_haar(celt_norm *x, int n0, int stride) */

    .align  4
    .literal_position
    .global celt_haar
    .type   celt_haar, @function
celt_haar:
    entry   a1, 32
    movi    a5, 23170
    srli    a7, a3, 1
    slli    a6, a4, 2
    slli    a9, a4, 1
    mov     a8, a2
.Lhaar:
    mov     a2, a8
    add     a3, a8, a9
    loopnez a7, .Lhaar_end
    l16si   a10, a2, 0
    l16si   a11, a3, 0
    mul16s  a10, a5, a10
    mul16s  a11, a5, a11
    add     a12, a10, a11
    sub     a10, a10, a11
    addmi   a11, a12, 16384
    addmi   a10, a10, 16384
    srai    a11, a11, 15
    srai    a10, a10, 15
    s16i    a11, a2, 0
    s16i    a10, a3, 0
    add     a2, a2, a6
    add     a3, a3, a6
.Lhaar_end:
    addi    a8, a8, 2
    addi    a4, a4, -1
    bnez    a4, .Lhaar
    retw
    .size   celt_haar, .-celt_haar

/* void celt_turn_in(const celt_sig *up, const celt_sig *down, const opus_int16 *rot, const opus_int16 *rev, celt_sig *y, int step, int n4)
 * Rotation of the n4 pairs up[], down[] (step bytes apart) into digit-reversed order. */

    .align  4
    .literal_position
    .global celt_turn_in
    .type   celt_turn_in, @function
celt_turn_in:
    entry   a1, 32
    s32i    a0, a1, 0
    l32i    a8, a1, 32
    ssai    15
    srli    a8, a8, 1
    loop    a8, .Lin_end
    l32i    a0, a2, 0
    l32i    a8, a3, 0
    add     a2, a2, a7
    sub     a3, a3, a7
    l16si   a9, a4, 0
    l16si   a10, a4, 2
    l16ui   a11, a5, 0
    mulsh   a12, a9, a8
    mull    a13, a9, a8
    addx8   a11, a11, a6
    src     a12, a12, a13
    mulsh   a13, a10, a0
    mull    a14, a10, a0
    l32i    a15, a2, 0
    src     a13, a13, a14
    add     a12, a12, a13
    s32i    a12, a11, 4
    l32i    a12, a3, 0
    mulsh   a13, a9, a0
    mull    a0, a9, a0
    mulsh   a9, a10, a8
    mull    a8, a10, a8
    src     a0, a13, a0
    l16si   a10, a4, 4
    src     a8, a9, a8
    l16si   a9, a4, 6
    sub     a0, a0, a8
    l16ui   a8, a5, 2
    s32i    a0, a11, 0
    mulsh   a0, a10, a12
    mull    a11, a10, a12
    add     a2, a2, a7
    src     a0, a0, a11
    mulsh   a11, a9, a15
    sub     a3, a3, a7
    addx8   a8, a8, a6
    mull    a13, a9, a15
    mulsh   a14, a10, a15
    mull    a10, a10, a15
    src     a11, a11, a13
    add     a0, a0, a11
    mulsh   a11, a9, a12
    mull    a9, a9, a12
    src     a10, a14, a10
    src     a9, a11, a9
    s32i    a0, a8, 4
    sub     a0, a10, a9
    s32i    a0, a8, 0
    addi    a4, a4, 8
    addi    a5, a5, 4
.Lin_end:
    l32i    a0, a1, 0
    retw
    .size   celt_turn_in, .-celt_turn_in

/* void celt_fft4(celt_sig *y, int count): radix 4 without rotations */

    .align  4
    .literal_position
    .global celt_fft4
    .type   celt_fft4, @function
celt_fft4:
    entry   a1, 32
    s32i    a0, a1, 0
    loop    a3, .Lfour_end
    l32i    a0, a2, 0
    l32i    a3, a2, 4
    l32i    a4, a2, 8
    l32i    a5, a2, 12
    l32i    a6, a2, 16
    l32i    a7, a2, 20
    l32i    a8, a2, 24
    l32i    a9, a2, 28
    sub     a10, a0, a6
    sub     a11, a3, a7
    add     a0, a0, a6
    add     a3, a3, a7
    add     a6, a4, a8
    add     a7, a5, a9
    sub     a4, a4, a8
    sub     a5, a5, a9
    add     a8, a0, a6
    add     a9, a3, a7
    sub     a0, a0, a6
    sub     a3, a3, a7
    s32i    a8, a2, 0
    s32i    a9, a2, 4
    add     a6, a10, a5
    sub     a7, a11, a4
    s32i    a0, a2, 16
    s32i    a3, a2, 20
    sub     a0, a10, a5
    add     a3, a11, a4
    s32i    a6, a2, 8
    s32i    a7, a2, 12
    s32i    a0, a2, 24
    s32i    a3, a2, 28
    addi    a2, a2, 32
.Lfour_end:
    l32i    a0, a1, 0
    retw
    .size   celt_fft4, .-celt_fft4

/* void celt_fft2(celt_sig *y, int count): radix 2 on groups of four */

    .align  4
    .literal_position
    .global celt_fft2
    .type   celt_fft2, @function
celt_fft2:
    entry   a1, 32
    s32i    a0, a1, 0
    movi    a15, -1258029056
    loop    a3, .Ltwo_end
    l32i    a0, a2, 0
    l32i    a3, a2, 40
    l32i    a4, a2, 4
    l32i    a5, a2, 44
    l32i    a6, a2, 32
    l32i    a7, a2, 36
    add     a8, a3, a5
    add     a9, a0, a6
    add     a10, a4, a7
    sub     a3, a5, a3
    mulsh   a5, a15, a8
    sub     a0, a0, a6
    sub     a4, a4, a7
    s32i    a9, a2, 0
    mulsh   a6, a15, a3
    s32i    a10, a2, 4
    l32i    a7, a2, 8
    l32i    a9, a2, 12
    s32i    a0, a2, 32
    s32i    a4, a2, 36
    add     a0, a5, a8
    add     a3, a6, a3
    add     a4, a7, a0
    add     a5, a9, a3
    l32i    a6, a2, 56
    sub     a0, a7, a0
    l32i    a7, a2, 60
    sub     a3, a9, a3
    s32i    a4, a2, 8
    s32i    a5, a2, 12
    l32i    a4, a2, 16
    l32i    a5, a2, 20
    l32i    a8, a2, 48
    s32i    a0, a2, 40
    add     a0, a7, a6
    sub     a6, a7, a6
    s32i    a3, a2, 44
    l32i    a3, a2, 52
    sub     a7, a5, a8
    neg     a0, a0
    add     a9, a4, a3
    mulsh   a10, a15, a6
    sub     a3, a4, a3
    add     a4, a5, a8
    s32i    a9, a2, 16
    s32i    a7, a2, 20
    mulsh   a5, a15, a0
    l32i    a7, a2, 24
    l32i    a8, a2, 28
    s32i    a3, a2, 48
    s32i    a4, a2, 52
    add     a3, a10, a6
    add     a0, a5, a0
    add     a4, a7, a3
    add     a5, a8, a0
    sub     a3, a7, a3
    sub     a0, a8, a0
    s32i    a4, a2, 24
    s32i    a5, a2, 28
    s32i    a3, a2, 56
    s32i    a0, a2, 60
    addi    a2, a2, 64
.Ltwo_end:
    l32i    a0, a1, 0
    retw
    .size   celt_fft2, .-celt_fft2

/* void celt_turn4(celt_sig *y, int size, const opus_int16 *tw4): 15 groups of 8 (size 0, n4 = 480) or 4 (size 1, 240) radix-4 steps */

    .align  4
    .literal_position
    .global celt_turn4
    .type   celt_turn4, @function
celt_turn4:
    entry   a1, 32
    s32i    a0, a1, 0
    ssai    15
    s32i    a4, a1, 8
    movi    a4, 15
    s32i    a4, a1, 4
    bnez    a3, .Lt4_4
.Lgroup_8:
    l32i    a3, a1, 8
    movi    a4, 8
    loop    a4, .Lt4_end8
    l32i    a0, a2, 196
    l16si   a4, a3, 4
    l16si   a5, a3, 0
    l16si   a6, a3, 10
    l16si   a7, a3, 2
    l32i    a8, a2, 68
    mulsh   a9, a6, a0
    mull    a10, a6, a0
    mulsh   a11, a7, a8
    mull    a12, a5, a8
    src     a9, a9, a10
    mull    a10, a7, a8
    mulsh   a8, a5, a8
    l32i    a13, a2, 192
    src     a8, a8, a12
    l16si   a12, a3, 8
    src     a10, a11, a10
    mull    a11, a6, a13
    mulsh   a6, a6, a13
    mulsh   a14, a12, a13
    src     a6, a6, a11
    mull    a11, a12, a13
    mull    a13, a12, a0
    mulsh   a0, a12, a0
    src     a11, a14, a11
    src     a0, a0, a13
    add     a0, a6, a0
    l32i    a6, a2, 64
    l32i    a12, a2, 128
    l32i    a13, a2, 132
    sub     a9, a11, a9
    mull    a11, a4, a12
    mull    a14, a7, a6
    mulsh   a7, a7, a6
    mull    a15, a4, a13
    src     a7, a7, a14
    add     a7, a7, a8
    mull    a8, a5, a6
    mulsh   a5, a5, a6
    mulsh   a6, a4, a13
    src     a5, a5, a8
    src     a6, a6, a15
    mulsh   a4, a4, a12
    add     a8, a7, a0
    sub     a0, a7, a0
    src     a4, a4, a11
    l16si   a7, a3, 6
    l32i    a11, a2, 4
    sub     a5, a5, a10
    mulsh   a10, a7, a13
    mull    a13, a7, a13
    mulsh   a14, a7, a12
    mull    a7, a7, a12
    src     a10, a10, a13
    sub     a4, a4, a10
    sub     a10, a5, a9
    src     a7, a14, a7
    add     a6, a7, a6
    add     a7, a11, a6
    sub     a12, a7, a8
    add     a5, a5, a9
    sub     a6, a11, a6
    add     a9, a6, a10
    sub     a6, a6, a10
    s32i    a6, a2, 68
    s32i    a12, a2, 132
    l32i    a6, a2, 0
    add     a7, a7, a8
    s32i    a7, a2, 4
    sub     a7, a6, a4
    sub     a8, a7, a0
    s32i    a8, a2, 192
    add     a4, a6, a4
    sub     a6, a4, a5
    add     a4, a4, a5
    s32i    a6, a2, 128
    add     a0, a7, a0
    s32i    a0, a2, 64
    s32i    a4, a2, 0
    s32i    a9, a2, 196
    addi    a2, a2, 8
    addi    a3, a3, 12
.Lt4_end8:
    l32i    a4, a1, 4
    addmi   a2, a2, 256
    addi    a2, a2, -64
    addi    a4, a4, -1
    s32i    a4, a1, 4
    bnez    a4, .Lgroup_8
    l32i    a0, a1, 0
    retw
.Lt4_4:
.Lgroup_4:
    l32i    a3, a1, 8
    movi    a4, 4
    loop    a4, .Lt4_end4
    l32i    a0, a2, 100
    l16si   a4, a3, 4
    l16si   a5, a3, 0
    l16si   a6, a3, 10
    l16si   a7, a3, 2
    l32i    a8, a2, 36
    mulsh   a9, a6, a0
    mull    a10, a6, a0
    mulsh   a11, a7, a8
    mull    a12, a5, a8
    src     a9, a9, a10
    mull    a10, a7, a8
    mulsh   a8, a5, a8
    l32i    a13, a2, 96
    src     a8, a8, a12
    l16si   a12, a3, 8
    src     a10, a11, a10
    mull    a11, a6, a13
    mulsh   a6, a6, a13
    mulsh   a14, a12, a13
    src     a6, a6, a11
    mull    a11, a12, a13
    mull    a13, a12, a0
    mulsh   a0, a12, a0
    src     a11, a14, a11
    src     a0, a0, a13
    add     a0, a6, a0
    l32i    a6, a2, 32
    l32i    a12, a2, 64
    l32i    a13, a2, 68
    sub     a9, a11, a9
    mull    a11, a4, a12
    mull    a14, a7, a6
    mulsh   a7, a7, a6
    mull    a15, a4, a13
    src     a7, a7, a14
    add     a7, a7, a8
    mull    a8, a5, a6
    mulsh   a5, a5, a6
    mulsh   a6, a4, a13
    src     a5, a5, a8
    src     a6, a6, a15
    mulsh   a4, a4, a12
    add     a8, a7, a0
    sub     a0, a7, a0
    src     a4, a4, a11
    l16si   a7, a3, 6
    l32i    a11, a2, 4
    sub     a5, a5, a10
    mulsh   a10, a7, a13
    mull    a13, a7, a13
    mulsh   a14, a7, a12
    mull    a7, a7, a12
    src     a10, a10, a13
    sub     a4, a4, a10
    sub     a10, a5, a9
    src     a7, a14, a7
    add     a6, a7, a6
    add     a7, a11, a6
    sub     a12, a7, a8
    add     a5, a5, a9
    sub     a6, a11, a6
    add     a9, a6, a10
    sub     a6, a6, a10
    s32i    a6, a2, 36
    s32i    a12, a2, 68
    l32i    a6, a2, 0
    add     a7, a7, a8
    s32i    a7, a2, 4
    sub     a7, a6, a4
    sub     a8, a7, a0
    s32i    a8, a2, 96
    add     a4, a6, a4
    sub     a6, a4, a5
    add     a4, a4, a5
    s32i    a6, a2, 64
    add     a0, a7, a0
    s32i    a0, a2, 32
    s32i    a4, a2, 0
    s32i    a9, a2, 100
    addi    a2, a2, 8
    addi    a3, a3, 24
.Lt4_end4:
    l32i    a4, a1, 4
    addi    a2, a2, 96
    addi    a4, a4, -1
    s32i    a4, a1, 4
    bnez    a4, .Lgroup_4
    l32i    a0, a1, 0
    retw
    .size   celt_turn4, .-celt_turn4

/* void celt_turn3(celt_sig *y, int size, const opus_int16 *tw3): 5 groups of radix-3 steps */

    .align  4
    .literal_position
    .global celt_turn3
    .type   celt_turn3, @function
celt_turn3:
    entry   a1, 32
    s32i    a0, a1, 0
    ssai    15
    s32i    a4, a1, 8
    movi    a4, 5
    s32i    a4, a1, 4
    movi    a15, 575406080
    beqi    a3, 1, .Lg3_16
    beqi    a3, 2, .Lg3_8
    beqi    a3, 3, .Lg3_4
.Lg3_32:
    l32i    a3, a1, 8
    movi    a4, 32
    loop    a4, .Lt3_end32
    l32i    a0, a2, 256
    l32i    a4, a2, 260
    l16si   a5, a3, 0
    l16si   a6, a3, 2
    l32i    a7, a2, 512
    mulsh   a8, a5, a0
    mull    a9, a5, a0
    mulsh   a10, a6, a4
    mull    a11, a6, a4
    mulsh   a12, a6, a0
    mull    a0, a6, a0
    src     a6, a8, a9
    mulsh   a8, a5, a4
    mull    a4, a5, a4
    src     a5, a10, a11
    l32i    a9, a2, 516
    l16si   a10, a3, 4
    src     a0, a12, a0
    sub     a5, a6, a5
    l16si   a6, a3, 6
    mulsh   a11, a10, a7
    l32i    a12, a2, 0
    src     a4, a8, a4
    mull    a8, a10, a7
    add     a0, a0, a4
    l32i    a4, a2, 4
    src     a8, a11, a8
    mulsh   a11, a6, a9
    mull    a13, a6, a9
    mulsh   a14, a6, a7
    mull    a6, a6, a7
    src     a7, a11, a13
    src     a6, a14, a6
    mulsh   a11, a10, a9
    mull    a9, a10, a9
    sub     a7, a8, a7
    src     a8, a11, a9
    add     a6, a6, a8
    sub     a8, a5, a7
    sub     a9, a0, a6
    add     a5, a5, a7
    add     a0, a0, a6
    srai    a6, a5, 1
    mulsh   a7, a15, a8
    srai    a10, a0, 1
    mulsh   a11, a15, a9
    sub     a7, a7, a8
    sub     a6, a12, a6
    sub     a8, a4, a10
    sub     a9, a11, a9
    add     a5, a12, a5
    add     a0, a4, a0
    add     a4, a6, a9
    sub     a10, a8, a7
    s32i    a5, a2, 0
    s32i    a0, a2, 4
    sub     a0, a6, a9
    add     a5, a8, a7
    s32i    a4, a2, 512
    s32i    a10, a2, 516
    s32i    a0, a2, 256
    s32i    a5, a2, 260
    addi    a2, a2, 8
    addi    a3, a3, 8
.Lt3_end32:
    l32i    a4, a1, 4
    addmi   a2, a2, 512
    addi    a4, a4, -1
    s32i    a4, a1, 4
    bnez    a4, .Lg3_32
    l32i    a0, a1, 0
    retw
.Lg3_16:
    l32i    a3, a1, 8
    movi    a4, 16
    loop    a4, .Lt3_end16
    l32i    a0, a2, 128
    l32i    a4, a2, 132
    l16si   a5, a3, 0
    l16si   a6, a3, 2
    l32i    a7, a2, 256
    mulsh   a8, a5, a0
    mull    a9, a5, a0
    mulsh   a10, a6, a4
    mull    a11, a6, a4
    mulsh   a12, a6, a0
    mull    a0, a6, a0
    src     a6, a8, a9
    mulsh   a8, a5, a4
    mull    a4, a5, a4
    src     a5, a10, a11
    l32i    a9, a2, 260
    l16si   a10, a3, 4
    src     a0, a12, a0
    sub     a5, a6, a5
    l16si   a6, a3, 6
    mulsh   a11, a10, a7
    l32i    a12, a2, 0
    src     a4, a8, a4
    mull    a8, a10, a7
    add     a0, a0, a4
    l32i    a4, a2, 4
    src     a8, a11, a8
    mulsh   a11, a6, a9
    mull    a13, a6, a9
    mulsh   a14, a6, a7
    mull    a6, a6, a7
    src     a7, a11, a13
    src     a6, a14, a6
    mulsh   a11, a10, a9
    mull    a9, a10, a9
    sub     a7, a8, a7
    src     a8, a11, a9
    add     a6, a6, a8
    sub     a8, a5, a7
    sub     a9, a0, a6
    add     a5, a5, a7
    add     a0, a0, a6
    srai    a6, a5, 1
    mulsh   a7, a15, a8
    srai    a10, a0, 1
    mulsh   a11, a15, a9
    sub     a7, a7, a8
    sub     a6, a12, a6
    sub     a8, a4, a10
    sub     a9, a11, a9
    add     a5, a12, a5
    add     a0, a4, a0
    add     a4, a6, a9
    sub     a10, a8, a7
    s32i    a5, a2, 0
    s32i    a0, a2, 4
    sub     a0, a6, a9
    add     a5, a8, a7
    s32i    a4, a2, 256
    s32i    a10, a2, 260
    s32i    a0, a2, 128
    s32i    a5, a2, 132
    addi    a2, a2, 8
    addi    a3, a3, 16
.Lt3_end16:
    l32i    a4, a1, 4
    addmi   a2, a2, 256
    addi    a4, a4, -1
    s32i    a4, a1, 4
    bnez    a4, .Lg3_16
    l32i    a0, a1, 0
    retw
.Lg3_8:
    l32i    a3, a1, 8
    movi    a4, 8
    loop    a4, .Lt3_end8
    l32i    a0, a2, 64
    l32i    a4, a2, 68
    l16si   a5, a3, 0
    l16si   a6, a3, 2
    l32i    a7, a2, 128
    mulsh   a8, a5, a0
    mull    a9, a5, a0
    mulsh   a10, a6, a4
    mull    a11, a6, a4
    mulsh   a12, a6, a0
    mull    a0, a6, a0
    src     a6, a8, a9
    mulsh   a8, a5, a4
    mull    a4, a5, a4
    src     a5, a10, a11
    l32i    a9, a2, 132
    l16si   a10, a3, 4
    src     a0, a12, a0
    sub     a5, a6, a5
    l16si   a6, a3, 6
    mulsh   a11, a10, a7
    l32i    a12, a2, 0
    src     a4, a8, a4
    mull    a8, a10, a7
    add     a0, a0, a4
    l32i    a4, a2, 4
    src     a8, a11, a8
    mulsh   a11, a6, a9
    mull    a13, a6, a9
    mulsh   a14, a6, a7
    mull    a6, a6, a7
    src     a7, a11, a13
    src     a6, a14, a6
    mulsh   a11, a10, a9
    mull    a9, a10, a9
    sub     a7, a8, a7
    src     a8, a11, a9
    add     a6, a6, a8
    sub     a8, a5, a7
    sub     a9, a0, a6
    add     a5, a5, a7
    add     a0, a0, a6
    srai    a6, a5, 1
    mulsh   a7, a15, a8
    srai    a10, a0, 1
    mulsh   a11, a15, a9
    sub     a7, a7, a8
    sub     a6, a12, a6
    sub     a8, a4, a10
    sub     a9, a11, a9
    add     a5, a12, a5
    add     a0, a4, a0
    add     a4, a6, a9
    sub     a10, a8, a7
    s32i    a5, a2, 0
    s32i    a0, a2, 4
    sub     a0, a6, a9
    add     a5, a8, a7
    s32i    a4, a2, 128
    s32i    a10, a2, 132
    s32i    a0, a2, 64
    s32i    a5, a2, 68
    addi    a2, a2, 8
    addi    a3, a3, 32
.Lt3_end8:
    l32i    a4, a1, 4
    addmi   a2, a2, 256
    addi    a2, a2, -128
    addi    a4, a4, -1
    s32i    a4, a1, 4
    bnez    a4, .Lg3_8
    l32i    a0, a1, 0
    retw
.Lg3_4:
    l32i    a3, a1, 8
    movi    a4, 4
    loop    a4, .Lt3_end4
    l32i    a0, a2, 32
    l32i    a4, a2, 36
    l16si   a5, a3, 0
    l16si   a6, a3, 2
    l32i    a7, a2, 64
    mulsh   a8, a5, a0
    mull    a9, a5, a0
    mulsh   a10, a6, a4
    mull    a11, a6, a4
    mulsh   a12, a6, a0
    mull    a0, a6, a0
    src     a6, a8, a9
    mulsh   a8, a5, a4
    mull    a4, a5, a4
    src     a5, a10, a11
    l32i    a9, a2, 68
    l16si   a10, a3, 4
    src     a0, a12, a0
    sub     a5, a6, a5
    l16si   a6, a3, 6
    mulsh   a11, a10, a7
    l32i    a12, a2, 0
    src     a4, a8, a4
    mull    a8, a10, a7
    add     a0, a0, a4
    l32i    a4, a2, 4
    src     a8, a11, a8
    mulsh   a11, a6, a9
    mull    a13, a6, a9
    mulsh   a14, a6, a7
    mull    a6, a6, a7
    src     a7, a11, a13
    src     a6, a14, a6
    mulsh   a11, a10, a9
    mull    a9, a10, a9
    sub     a7, a8, a7
    src     a8, a11, a9
    add     a6, a6, a8
    sub     a8, a5, a7
    sub     a9, a0, a6
    add     a5, a5, a7
    add     a0, a0, a6
    srai    a6, a5, 1
    mulsh   a7, a15, a8
    srai    a10, a0, 1
    mulsh   a11, a15, a9
    sub     a7, a7, a8
    sub     a6, a12, a6
    sub     a8, a4, a10
    sub     a9, a11, a9
    add     a5, a12, a5
    add     a0, a4, a0
    add     a4, a6, a9
    sub     a10, a8, a7
    s32i    a5, a2, 0
    s32i    a0, a2, 4
    sub     a0, a6, a9
    add     a5, a8, a7
    s32i    a4, a2, 64
    s32i    a10, a2, 68
    s32i    a0, a2, 32
    s32i    a5, a2, 36
    addi    a2, a2, 8
    addi    a3, a3, 64
.Lt3_end4:
    l32i    a4, a1, 4
    addi    a2, a2, 64
    addi    a4, a4, -1
    s32i    a4, a1, 4
    bnez    a4, .Lg3_4
    l32i    a0, a1, 0
    retw
    .size   celt_turn3, .-celt_turn3

/* void celt_turn5(celt_sig *y, int size, const opus_int16 *tw5): one group of radix-5 steps */

    .align  4
    .literal_position
    .global celt_turn5
    .type   celt_turn5, @function
celt_turn5:
    entry   a1, 48
    s32i    a0, a1, 0
    ssai    15
    mov     a6, a4
    movi    a4, 1327235072
    s32i    a4, a1, 16
    movi    a4, 210239488
    s32i    a4, a1, 20
    movi    a4, 820248576
    s32i    a4, a1, 24
    movi    a4, 1770389504
    s32i    a4, a1, 28
    beqi    a3, 1, .Lg5_48
    beqi    a3, 2, .Lg5_24
    beqi    a3, 3, .Lg5_12
.Lg5_96:
    mov     a3, a6
    addmi   a4, a2, 1536
    addmi   a5, a2, 3072
    movi    a6, 96
    loop    a6, .Lt5_end96
    l32i    a0, a2, 772
    l16si   a6, a3, 2
    l32i    a7, a2, 768
    l16si   a8, a3, 0
    mulsh   a9, a6, a0
    mull    a10, a6, a7
    mulsh   a11, a8, a7
    mull    a12, a6, a0
    mulsh   a6, a6, a7
    mull    a13, a8, a0
    src     a6, a6, a10
    mull    a7, a8, a7
    mulsh   a0, a8, a0
    src     a7, a11, a7
    l16si   a8, a3, 4
    l32i    a10, a4, 0
    src     a9, a9, a12
    l32i    a11, a4, 4
    mull    a12, a8, a10
    src     a0, a0, a13
    add     a0, a6, a0
    mull    a6, a8, a11
    mulsh   a13, a8, a11
    sub     a7, a7, a9
    mulsh   a8, a8, a10
    l16si   a9, a3, 6
    src     a6, a13, a6
    l16si   a13, a3, 8
    mulsh   a14, a9, a10
    mull    a15, a9, a11
    mulsh   a11, a9, a11
    mull    a9, a9, a10
    src     a8, a8, a12
    src     a9, a14, a9
    add     a6, a9, a6
    l32i    a9, a4, 772
    src     a10, a11, a15
    sub     a8, a8, a10
    mull    a10, a13, a9
    l16si   a11, a3, 10
    l32i    a12, a4, 768
    mulsh   a14, a13, a9
    mulsh   a15, a11, a9
    src     a10, a14, a10
    mulsh   a14, a13, a12
    mull    a13, a13, a12
    mull    a9, a11, a9
    src     a13, a14, a13
    mull    a14, a11, a12
    mulsh   a11, a11, a12
    src     a9, a15, a9
    src     a11, a11, a14
    add     a10, a11, a10
    l32i    a11, a5, 0
    sub     a9, a13, a9
    l32i    a12, a5, 4
    l16si   a13, a3, 14
    l16si   a14, a3, 12
    add     a15, a8, a9
    sub     a8, a8, a9
    mulsh   a9, a13, a11
    s32i    a8, a4, 772
    mull    a8, a13, a11
    src     a8, a9, a8
    mulsh   a9, a13, a12
    mull    a13, a13, a12
    src     a9, a9, a13
    mulsh   a13, a14, a11
    mull    a11, a14, a11
    src     a11, a13, a11
    sub     a9, a11, a9
    mull    a11, a14, a12
    mulsh   a12, a14, a12
    sub     a13, a7, a9
    add     a7, a7, a9
    src     a9, a12, a11
    add     a8, a8, a9
    add     a9, a0, a8
    s32i    a13, a5, 4
    s32i    a9, a2, 772
    l32i    a9, a1, 16
    add     a11, a6, a10
    sub     a0, a0, a8
    l32i    a8, a1, 28
    l32i    a12, a1, 20
    s32i    a11, a4, 4
    sub     a6, a6, a10
    l32i    a10, a1, 24
    mulsh   a11, a9, a7
    mulsh   a9, a9, a15
    mulsh   a13, a10, a15
    mulsh   a10, a10, a7
    sub     a13, a13, a15
    sub     a10, a10, a7
    add     a9, a10, a9
    add     a10, a11, a13
    mulsh   a11, a12, a6
    add     a7, a7, a15
    mulsh   a13, a8, a6
    mulsh   a12, a12, a0
    l32i    a14, a2, 0
    sub     a12, a12, a0
    l32i    a15, a1, 16
    add     a10, a14, a10
    add     a9, a14, a9
    add     a7, a14, a7
    s32i    a7, a2, 0
    mulsh   a7, a8, a0
    l32i    a8, a1, 28
    sub     a0, a7, a0
    l32i    a7, a4, 4
    sub     a13, a13, a6
    add     a12, a12, a13
    sub     a6, a11, a6
    add     a11, a10, a12
    sub     a0, a6, a0
    add     a6, a9, a0
    sub     a0, a9, a0
    l32i    a9, a5, 4
    sub     a10, a10, a12
    l32i    a12, a1, 20
    s32i    a11, a5, 0
    l32i    a11, a1, 24
    s32i    a10, a2, 768
    l32i    a10, a2, 772
    mulsh   a13, a11, a7
    s32i    a0, a4, 768
    sub     a0, a13, a7
    mulsh   a13, a15, a10
    mulsh   a14, a15, a7
    add     a0, a13, a0
    mulsh   a11, a11, a10
    s32i    a6, a4, 0
    l32i    a6, a2, 4
    add     a7, a10, a7
    sub     a10, a11, a10
    l32i    a11, a4, 772
    add     a10, a10, a14
    add     a10, a6, a10
    mulsh   a13, a12, a11
    mulsh   a12, a12, a9
    add     a7, a6, a7
    s32i    a7, a2, 4
    sub     a7, a12, a9
    sub     a12, a13, a11
    mulsh   a13, a8, a9
    add     a0, a6, a0
    mulsh   a6, a8, a11
    sub     a8, a13, a9
    sub     a8, a12, a8
    add     a9, a10, a8
    sub     a6, a6, a11
    add     a6, a7, a6
    sub     a7, a0, a6
    add     a0, a0, a6
    s32i    a0, a2, 772
    sub     a0, a10, a8
    s32i    a9, a4, 772
    s32i    a7, a5, 4
    s32i    a0, a4, 4
    addi    a2, a2, 8
    addi    a4, a4, 8
    addi    a5, a5, 8
    addi    a3, a3, 16
.Lt5_end96:
    l32i    a0, a1, 0
    retw
.Lg5_48:
    mov     a3, a6
    addmi   a4, a2, 1024
    addi    a4, a4, 127
    addi    a4, a4, 1
    movi    a6, 48
    loop    a6, .Lt5_end48
    l32i    a0, a2, 388
    l16si   a5, a3, 0
    l16si   a6, a3, 2
    l32i    a7, a2, 384
    mulsh   a8, a5, a0
    mulsh   a9, a6, a0
    mulsh   a10, a5, a7
    mulsh   a11, a6, a7
    mull    a12, a6, a7
    mull    a6, a6, a0
    mull    a7, a5, a7
    mull    a0, a5, a0
    src     a5, a10, a7
    src     a6, a9, a6
    sub     a5, a5, a6
    src     a0, a8, a0
    src     a6, a11, a12
    l32i    a7, a2, 768
    add     a0, a6, a0
    l16si   a6, a3, 6
    l16si   a8, a3, 4
    l32i    a9, a2, 772
    mulsh   a10, a6, a7
    mulsh   a11, a8, a7
    mull    a12, a6, a9
    mulsh   a13, a6, a9
    mull    a6, a6, a7
    src     a12, a13, a12
    mull    a13, a8, a9
    src     a6, a10, a6
    mulsh   a9, a8, a9
    mull    a7, a8, a7
    src     a8, a9, a13
    src     a7, a11, a7
    add     a6, a6, a8
    sub     a7, a7, a12
    l32i    a8, a4, 0
    l16si   a9, a3, 10
    l16si   a10, a3, 8
    l32i    a11, a4, 4
    mulsh   a12, a9, a8
    mull    a13, a10, a8
    mulsh   a14, a9, a11
    mull    a15, a9, a11
    mull    a9, a9, a8
    src     a14, a14, a15
    src     a9, a12, a9
    mulsh   a8, a10, a8
    mulsh   a12, a10, a11
    mull    a10, a10, a11
    src     a8, a8, a13
    sub     a8, a8, a14
    src     a10, a12, a10
    add     a9, a9, a10
    l16si   a10, a3, 12
    l32i    a11, a4, 384
    l32i    a12, a4, 388
    sub     a13, a7, a8
    mulsh   a14, a10, a11
    mulsh   a15, a10, a12
    s32i    a13, a4, 4
    mull    a13, a10, a11
    mull    a10, a10, a12
    src     a13, a14, a13
    src     a10, a15, a10
    add     a7, a7, a8
    l16si   a8, a3, 14
    add     a14, a6, a9
    s32i    a14, a2, 772
    mulsh   a14, a8, a12
    mull    a12, a8, a12
    mull    a15, a8, a11
    mulsh   a8, a8, a11
    src     a11, a14, a12
    src     a8, a8, a15
    sub     a11, a13, a11
    add     a12, a5, a11
    add     a8, a8, a10
    sub     a10, a0, a8
    sub     a5, a5, a11
    add     a0, a0, a8
    s32i    a0, a2, 388
    s32i    a5, a4, 388
    l32i    a0, a1, 20
    l32i    a5, a1, 16
    sub     a6, a6, a9
    l32i    a8, a1, 24
    mulsh   a9, a5, a12
    add     a11, a12, a7
    l32i    a13, a1, 28
    mulsh   a5, a5, a7
    mulsh   a14, a8, a7
    mulsh   a8, a8, a12
    sub     a7, a14, a7
    add     a7, a9, a7
    mulsh   a9, a0, a10
    sub     a8, a8, a12
    sub     a9, a9, a10
    add     a5, a8, a5
    mulsh   a0, a0, a6
    l32i    a8, a2, 0
    sub     a0, a0, a6
    l32i    a12, a1, 20
    add     a5, a8, a5
    add     a11, a8, a11
    s32i    a11, a2, 0
    add     a7, a8, a7
    mulsh   a8, a13, a6
    mulsh   a11, a13, a10
    sub     a6, a8, a6
    add     a6, a9, a6
    sub     a8, a11, a10
    sub     a0, a0, a8
    add     a8, a5, a0
    sub     a9, a7, a6
    l32i    a10, a1, 24
    l32i    a11, a1, 28
    l32i    a13, a2, 772
    s32i    a9, a2, 384
    l32i    a9, a2, 388
    s32i    a8, a2, 768
    l32i    a8, a1, 16
    add     a6, a7, a6
    s32i    a6, a4, 384
    mulsh   a6, a10, a13
    sub     a0, a5, a0
    s32i    a0, a4, 0
    l32i    a0, a4, 4
    mulsh   a5, a8, a13
    mulsh   a7, a8, a9
    sub     a6, a6, a13
    add     a8, a9, a13
    l32i    a13, a4, 388
    add     a6, a7, a6
    mulsh   a7, a12, a0
    mulsh   a12, a12, a13
    mulsh   a10, a10, a9
    sub     a12, a12, a13
    sub     a9, a10, a9
    add     a5, a9, a5
    mulsh   a9, a11, a0
    sub     a7, a7, a0
    sub     a0, a9, a0
    mulsh   a9, a11, a13
    l32i    a10, a2, 4
    sub     a9, a9, a13
    add     a0, a12, a0
    add     a8, a10, a8
    s32i    a8, a2, 4
    add     a5, a10, a5
    add     a6, a10, a6
    sub     a7, a7, a9
    sub     a8, a5, a7
    s32i    a8, a2, 772
    sub     a8, a6, a0
    s32i    a8, a4, 388
    add     a5, a5, a7
    add     a0, a6, a0
    s32i    a0, a2, 388
    s32i    a5, a4, 4
    addi    a2, a2, 8
    addi    a4, a4, 8
    addi    a3, a3, 32
.Lt5_end48:
    l32i    a0, a1, 0
    retw
.Lg5_24:
    mov     a3, a6
    movi    a6, 24
    loop    a6, .Lt5_end24
    l32i    a0, a2, 192
    l32i    a4, a2, 196
    l16si   a5, a3, 0
    l16si   a6, a3, 2
    l32i    a7, a2, 384
    mulsh   a8, a5, a0
    mull    a9, a5, a0
    mulsh   a10, a6, a4
    mulsh   a11, a6, a0
    mull    a12, a6, a4
    mull    a0, a6, a0
    mulsh   a6, a5, a4
    mull    a4, a5, a4
    src     a5, a8, a9
    l32i    a8, a2, 388
    src     a9, a10, a12
    l16si   a10, a3, 4
    src     a0, a11, a0
    l16si   a11, a3, 6
    src     a4, a6, a4
    sub     a5, a5, a9
    mulsh   a6, a10, a7
    mull    a9, a10, a7
    add     a0, a0, a4
    mulsh   a4, a11, a8
    mulsh   a12, a11, a7
    mull    a13, a11, a8
    mull    a7, a11, a7
    mulsh   a11, a10, a8
    mull    a8, a10, a8
    src     a6, a6, a9
    l32i    a9, a2, 576
    l32i    a10, a2, 580
    src     a4, a4, a13
    l16si   a13, a3, 8
    src     a7, a12, a7
    l16si   a12, a3, 10
    src     a8, a11, a8
    sub     a4, a6, a4
    mulsh   a6, a13, a9
    mull    a11, a13, a9
    add     a7, a7, a8
    mulsh   a8, a12, a10
    src     a6, a6, a11
    mulsh   a11, a12, a9
    mull    a9, a12, a9
    mull    a12, a12, a10
    src     a9, a11, a9
    mulsh   a11, a13, a10
    mull    a10, a13, a10
    l32i    a13, a2, 768
    src     a8, a8, a12
    l32i    a12, a2, 772
    src     a10, a11, a10
    l16si   a11, a3, 12
    sub     a6, a6, a8
    l16si   a8, a3, 14
    add     a9, a9, a10
    mulsh   a10, a11, a13
    mull    a14, a11, a13
    mulsh   a15, a8, a12
    src     a10, a10, a14
    mulsh   a14, a8, a13
    mull    a13, a8, a13
    mull    a8, a8, a12
    src     a13, a14, a13
    src     a8, a15, a8
    sub     a8, a10, a8
    mulsh   a10, a11, a12
    mull    a11, a11, a12
    add     a12, a7, a9
    src     a10, a10, a11
    add     a10, a13, a10
    add     a11, a0, a10
    sub     a13, a5, a8
    s32i    a11, a2, 196
    sub     a11, a4, a6
    s32i    a12, a2, 388
    add     a5, a5, a8
    s32i    a11, a2, 580
    add     a4, a4, a6
    s32i    a13, a2, 772
    sub     a0, a0, a10
    l32i    a6, a1, 24
    l32i    a8, a1, 16
    l32i    a10, a1, 20
    sub     a7, a7, a9
    l32i    a9, a1, 28
    mulsh   a11, a6, a4
    mulsh   a12, a8, a5
    mulsh   a6, a6, a5
    l32i    a13, a2, 0
    sub     a11, a11, a4
    add     a11, a12, a11
    mulsh   a8, a8, a4
    add     a4, a5, a4
    sub     a5, a6, a5
    mulsh   a6, a10, a0
    mulsh   a12, a9, a7
    add     a5, a5, a8
    add     a4, a13, a4
    add     a8, a13, a11
    mulsh   a10, a10, a7
    s32i    a4, a2, 0
    mulsh   a4, a9, a0
    sub     a6, a6, a0
    add     a5, a13, a5
    sub     a9, a12, a7
    l32i    a11, a1, 24
    l32i    a12, a1, 16
    sub     a7, a10, a7
    l32i    a10, a1, 20
    l32i    a13, a2, 196
    add     a6, a6, a9
    sub     a0, a4, a0
    l32i    a4, a2, 388
    l32i    a9, a1, 28
    sub     a0, a7, a0
    l32i    a7, a2, 580
    l32i    a14, a2, 772
    sub     a15, a8, a6
    add     a6, a8, a6
    s32i    a15, a2, 192
    s32i    a6, a2, 768
    add     a6, a5, a0
    sub     a0, a5, a0
    mulsh   a5, a11, a4
    s32i    a6, a2, 384
    mulsh   a6, a12, a13
    s32i    a0, a2, 576
    mulsh   a0, a11, a13
    l32i    a8, a2, 4
    sub     a5, a5, a4
    add     a5, a6, a5
    mulsh   a6, a12, a4
    add     a4, a13, a4
    sub     a0, a0, a13
    mulsh   a11, a10, a14
    mulsh   a12, a9, a7
    add     a0, a0, a6
    add     a4, a8, a4
    add     a5, a8, a5
    mulsh   a6, a10, a7
    s32i    a4, a2, 4
    mulsh   a4, a9, a14
    sub     a9, a11, a14
    add     a0, a8, a0
    sub     a8, a12, a7
    sub     a6, a6, a7
    add     a7, a9, a8
    sub     a4, a4, a14
    sub     a4, a6, a4
    add     a6, a5, a7
    sub     a5, a5, a7
    sub     a7, a0, a4
    add     a0, a0, a4
    s32i    a6, a2, 196
    s32i    a5, a2, 772
    s32i    a7, a2, 388
    s32i    a0, a2, 580
    addi    a2, a2, 8
    addi    a3, a3, 64
.Lt5_end24:
    l32i    a0, a1, 0
    retw
.Lg5_12:
    mov     a3, a6
    movi    a6, 12
    loop    a6, .Lt5_end12
    l32i    a0, a2, 96
    l32i    a4, a2, 100
    l16si   a5, a3, 0
    l16si   a6, a3, 2
    l32i    a7, a2, 192
    mulsh   a8, a5, a0
    mull    a9, a5, a0
    mulsh   a10, a6, a4
    mulsh   a11, a6, a0
    mull    a12, a6, a4
    mull    a0, a6, a0
    mulsh   a6, a5, a4
    mull    a4, a5, a4
    src     a5, a8, a9
    l32i    a8, a2, 196
    src     a9, a10, a12
    l16si   a10, a3, 4
    src     a0, a11, a0
    l16si   a11, a3, 6
    src     a4, a6, a4
    sub     a5, a5, a9
    mulsh   a6, a10, a7
    mull    a9, a10, a7
    add     a0, a0, a4
    mulsh   a4, a11, a8
    mulsh   a12, a11, a7
    mull    a13, a11, a8
    mull    a7, a11, a7
    mulsh   a11, a10, a8
    mull    a8, a10, a8
    src     a6, a6, a9
    l32i    a9, a2, 288
    l32i    a10, a2, 292
    src     a4, a4, a13
    l16si   a13, a3, 8
    src     a7, a12, a7
    l16si   a12, a3, 10
    src     a8, a11, a8
    sub     a4, a6, a4
    mulsh   a6, a13, a9
    mull    a11, a13, a9
    add     a7, a7, a8
    mulsh   a8, a12, a10
    src     a6, a6, a11
    mulsh   a11, a12, a9
    mull    a9, a12, a9
    mull    a12, a12, a10
    src     a9, a11, a9
    mulsh   a11, a13, a10
    mull    a10, a13, a10
    l32i    a13, a2, 384
    src     a8, a8, a12
    l32i    a12, a2, 388
    src     a10, a11, a10
    l16si   a11, a3, 12
    sub     a6, a6, a8
    l16si   a8, a3, 14
    add     a9, a9, a10
    mulsh   a10, a11, a13
    mull    a14, a11, a13
    mulsh   a15, a8, a12
    src     a10, a10, a14
    mulsh   a14, a8, a13
    mull    a13, a8, a13
    mull    a8, a8, a12
    src     a13, a14, a13
    src     a8, a15, a8
    sub     a8, a10, a8
    mulsh   a10, a11, a12
    mull    a11, a11, a12
    add     a12, a7, a9
    src     a10, a10, a11
    add     a10, a13, a10
    add     a11, a0, a10
    sub     a13, a5, a8
    s32i    a11, a2, 100
    sub     a11, a4, a6
    s32i    a12, a2, 196
    add     a5, a5, a8
    s32i    a11, a2, 292
    add     a4, a4, a6
    s32i    a13, a2, 388
    sub     a0, a0, a10
    l32i    a6, a1, 24
    l32i    a8, a1, 16
    l32i    a10, a1, 20
    sub     a7, a7, a9
    l32i    a9, a1, 28
    mulsh   a11, a6, a4
    mulsh   a12, a8, a5
    mulsh   a6, a6, a5
    l32i    a13, a2, 0
    sub     a11, a11, a4
    add     a11, a12, a11
    mulsh   a8, a8, a4
    add     a4, a5, a4
    sub     a5, a6, a5
    mulsh   a6, a10, a0
    mulsh   a12, a9, a7
    add     a5, a5, a8
    add     a4, a13, a4
    add     a8, a13, a11
    mulsh   a10, a10, a7
    s32i    a4, a2, 0
    mulsh   a4, a9, a0
    sub     a6, a6, a0
    add     a5, a13, a5
    sub     a9, a12, a7
    l32i    a11, a1, 24
    l32i    a12, a1, 16
    sub     a7, a10, a7
    l32i    a10, a1, 20
    l32i    a13, a2, 100
    add     a6, a6, a9
    sub     a0, a4, a0
    l32i    a4, a2, 196
    l32i    a9, a1, 28
    sub     a0, a7, a0
    l32i    a7, a2, 292
    l32i    a14, a2, 388
    sub     a15, a8, a6
    add     a6, a8, a6
    s32i    a15, a2, 96
    s32i    a6, a2, 384
    add     a6, a5, a0
    sub     a0, a5, a0
    mulsh   a5, a11, a4
    s32i    a6, a2, 192
    mulsh   a6, a12, a13
    s32i    a0, a2, 288
    mulsh   a0, a11, a13
    l32i    a8, a2, 4
    sub     a5, a5, a4
    add     a5, a6, a5
    mulsh   a6, a12, a4
    add     a4, a13, a4
    sub     a0, a0, a13
    mulsh   a11, a10, a14
    mulsh   a12, a9, a7
    add     a0, a0, a6
    add     a4, a8, a4
    add     a5, a8, a5
    mulsh   a6, a10, a7
    s32i    a4, a2, 4
    mulsh   a4, a9, a14
    sub     a9, a11, a14
    add     a0, a8, a0
    sub     a8, a12, a7
    sub     a6, a6, a7
    add     a7, a9, a8
    sub     a4, a4, a14
    sub     a4, a6, a4
    add     a6, a5, a7
    sub     a5, a5, a7
    sub     a7, a0, a4
    add     a0, a0, a4
    s32i    a6, a2, 100
    s32i    a5, a2, 388
    s32i    a7, a2, 196
    s32i    a0, a2, 292
    addi    a2, a2, 8
    addmi   a3, a3, 256
    addi    a3, a3, -128
.Lt5_end12:
    l32i    a0, a1, 0
    retw
    .size   celt_turn5, .-celt_turn5

/* void celt_turn_out(celt_sig *y, int n4, const opus_int16 *rot): rotation of the output from both ends */

    .align  4
    .literal_position
    .global celt_turn_out
    .type   celt_turn_out, @function
celt_turn_out:
    entry   a1, 32
    s32i    a0, a1, 0
    ssai    15
    srli    a6, a3, 1
    addx8   a7, a3, a2
    addx4   a5, a3, a4
    addi    a3, a7, -8
    addi    a5, a5, -4
    loop    a6, .Lout_end
    l32i    a0, a2, 0
    l32i    a6, a2, 4
    l32i    a7, a3, 0
    l32i    a8, a3, 4
    l16si   a9, a4, 0
    l16si   a10, a4, 2
    l16si   a11, a5, 0
    l16si   a12, a5, 2
    mulsh   a13, a9, a6
    mull    a14, a9, a6
    mulsh   a15, a9, a0
    src     a13, a13, a14
    mull    a9, a9, a0
    mulsh   a14, a10, a0
    src     a9, a15, a9
    mull    a0, a10, a0
    mulsh   a15, a10, a6
    mull    a6, a10, a6
    src     a0, a14, a0
    src     a6, a15, a6
    mulsh   a10, a11, a8
    add     a0, a13, a0
    mull    a13, a11, a8
    sub     a6, a6, a9
    mulsh   a9, a11, a7
    src     a10, a10, a13
    mull    a11, a11, a7
    mulsh   a13, a12, a7
    src     a9, a9, a11
    mull    a7, a12, a7
    mulsh   a11, a12, a8
    mull    a8, a12, a8
    src     a7, a13, a7
    src     a8, a11, a8
    add     a7, a10, a7
    sub     a8, a8, a9
    s32i    a0, a2, 0
    s32i    a6, a3, 4
    s32i    a7, a3, 0
    s32i    a8, a2, 4
    addi    a2, a2, 8
    addi    a3, a3, -8
    addi    a4, a4, 4
    addi    a5, a5, -4
.Lout_end:
    l32i    a0, a1, 0
    retw
    .size   celt_turn_out, .-celt_turn_out

/* void celt_overlap(celt_sig *x): 120 values with the window */

    .align  4
    .literal_position
    .global celt_overlap
    .type   celt_overlap, @function
celt_overlap:
    entry   a1, 32
    s32i    a0, a1, 0
    ssai    15
    movi    a4, celt_window
    addmi   a3, a2, 512
    addmi   a5, a4, 256
    addi    a3, a3, -40             /* x + 118 */
    addi    a5, a5, -20             /* window + 118 */
    movi    a6, 30
    loop    a6, .Lover_end
    l32i    a0, a2, 0
    l32i    a6, a3, 4
    l16si   a7, a4, 0
    l16si   a8, a5, 2
    l32i    a9, a2, 4
    mulsh   a10, a7, a6
    mulsh   a11, a8, a0
    mull    a12, a8, a0
    mull    a13, a7, a6
    src     a11, a11, a12
    mulsh   a12, a7, a0
    mull    a0, a7, a0
    mulsh   a7, a8, a6
    mull    a6, a8, a6
    src     a8, a10, a13
    sub     a8, a11, a8
    l32i    a10, a3, 0
    src     a0, a12, a0
    l16si   a11, a4, 2
    l16si   a12, a5, 0
    src     a6, a7, a6
    s32i    a8, a2, 0
    mulsh   a7, a12, a9
    mull    a8, a12, a9
    mulsh   a13, a11, a10
    add     a0, a0, a6
    mull    a6, a11, a10
    s32i    a0, a3, 4
    mulsh   a0, a11, a9
    mull    a9, a11, a9
    src     a7, a7, a8
    mulsh   a8, a12, a10
    mull    a10, a12, a10
    src     a6, a13, a6
    sub     a6, a7, a6
    src     a0, a0, a9
    src     a7, a8, a10
    s32i    a6, a2, 4
    add     a0, a0, a7
    s32i    a0, a3, 0
    addi    a2, a2, 8
    addi    a3, a3, -8
    addi    a4, a4, 4
    addi    a5, a5, -4
.Lover_end:
    l32i    a0, a1, 0
    retw
    .size   celt_overlap, .-celt_overlap

/* void celt_move(celt_sig *to, const celt_sig *from, int n): n a multiple of 8, to < from */

    .align  4
    .literal_position
    .global celt_move
    .type   celt_move, @function
celt_move:
    entry   a1, 32
    srli    a4, a4, 3
    loop    a4, .Lmove_end
    l32i    a4, a3, 0
    l32i    a5, a3, 4
    l32i    a6, a3, 8
    l32i    a7, a3, 12
    l32i    a8, a3, 16
    l32i    a9, a3, 20
    l32i    a10, a3, 24
    l32i    a11, a3, 28
    s32i    a4, a2, 0
    s32i    a5, a2, 4
    s32i    a6, a2, 8
    s32i    a7, a2, 12
    s32i    a8, a2, 16
    s32i    a9, a2, 20
    s32i    a10, a2, 24
    s32i    a11, a2, 28
    addi    a2, a2, 32
    addi    a3, a3, 32
.Lmove_end:
    retw
    .size   celt_move, .-celt_move

/* void celt_saturate(celt_sig *x, int n): n a multiple of 4 */

    .align  4
    .literal_position
    .global celt_saturate
    .type   celt_saturate, @function
celt_saturate:
    entry   a1, 32
    movi    a14, 300000000
    neg     a15, a14
    srli    a3, a3, 2
    loop    a3, .Lsat_end
    l32i    a3, a2, 0
    l32i    a4, a2, 4
    l32i    a5, a2, 8
    min     a3, a3, a14
    min     a4, a4, a14
    max     a3, a3, a15
    min     a5, a5, a14
    max     a4, a4, a15
    s32i    a3, a2, 0
    l32i    a3, a2, 12
    max     a5, a5, a15
    s32i    a4, a2, 4
    min     a3, a3, a14
    max     a3, a3, a15
    s32i    a5, a2, 8
    s32i    a3, a2, 12
    addi    a2, a2, 16
.Lsat_end:
    retw
    .size   celt_saturate, .-celt_saturate

/* void celt_comb(celt_sig *x, int T, int n, int g0, int g1, int g2): n a multiple of 15, T >= 15 */

    .align  4
    .literal_position
    .global celt_comb
    .type   celt_comb, @function
celt_comb:
    entry   a1, 32
    s32i    a0, a1, 0
    movi    a14, 300000000
    neg     a15, a14
    ssai    15
    slli    a8, a3, 2
    sub     a3, a2, a8
    mov     a13, a4
    mov     a4, a5
    mov     a5, a6
    mov     a6, a7
    beqz    a7, .Lcomb3
    addi    a3, a3, -8
    movi    a12, 5
    quou    a13, a13, a12
    l32i    a8, a3, 0
    l32i    a9, a3, 4
    l32i    a10, a3, 8
    l32i    a11, a3, 12
    addi    a3, a3, 16
    loopnez a13, .Lcomb5_end
    l32i    a0, a3, 0
    l32i    a7, a2, 0
    add     a12, a0, a8
    l32i    a8, a3, 4
    mull    a13, a6, a12
    mulsh   a12, a6, a12
    src     a12, a12, a13
    add     a7, a7, a12
    add     a12, a11, a9
    mulsh   a13, a5, a12
    mull    a12, a5, a12
    src     a12, a13, a12
    add     a7, a7, a12
    mulsh   a12, a4, a10
    mull    a13, a4, a10
    add     a9, a8, a9
    src     a12, a12, a13
    add     a7, a7, a12
    l32i    a12, a2, 4
    min     a7, a7, a14
    mulsh   a13, a6, a9
    max     a7, a7, a15
    s32i    a7, a2, 0
    mull    a7, a6, a9
    l32i    a9, a3, 8
    src     a7, a13, a7
    add     a7, a12, a7
    add     a12, a0, a10
    mulsh   a13, a5, a12
    mull    a12, a5, a12
    add     a10, a9, a10
    src     a12, a13, a12
    mulsh   a13, a4, a11
    add     a7, a7, a12
    mull    a12, a4, a11
    src     a12, a13, a12
    add     a7, a7, a12
    min     a7, a7, a14
    l32i    a12, a2, 8
    max     a7, a7, a15
    mulsh   a13, a6, a10
    mull    a10, a6, a10
    s32i    a7, a2, 4
    src     a7, a13, a10
    l32i    a10, a3, 12
    add     a7, a12, a7
    add     a12, a8, a11
    mulsh   a13, a5, a12
    mull    a12, a5, a12
    src     a12, a13, a12
    add     a7, a7, a12
    mulsh   a12, a4, a0
    mull    a13, a4, a0
    add     a11, a10, a11
    src     a12, a12, a13
    add     a7, a7, a12
    min     a7, a7, a14
    max     a7, a7, a15
    s32i    a7, a2, 8
    l32i    a7, a2, 12
    mull    a12, a6, a11
    mulsh   a13, a6, a11
    l32i    a11, a3, 16
    src     a12, a13, a12
    add     a13, a9, a0
    add     a7, a7, a12
    mull    a12, a5, a13
    mulsh   a13, a5, a13
    src     a12, a13, a12
    add     a7, a7, a12
    mulsh   a12, a4, a8
    mull    a13, a4, a8
    add     a0, a11, a0
    src     a12, a12, a13
    add     a7, a7, a12
    min     a7, a7, a14
    max     a7, a7, a15
    l32i    a12, a2, 16
    s32i    a7, a2, 12
    mulsh   a7, a6, a0
    mull    a0, a6, a0
    add     a13, a10, a8
    src     a0, a7, a0
    add     a0, a12, a0
    mull    a7, a5, a13
    mulsh   a12, a5, a13
    mull    a13, a4, a9
    src     a7, a12, a7
    mulsh   a12, a4, a9
    add     a0, a0, a7
    src     a7, a12, a13
    add     a0, a0, a7
    min     a0, a0, a14
    max     a0, a0, a15
    s32i    a0, a2, 16
    addi    a2, a2, 20
    addi    a3, a3, 20
.Lcomb5_end:
    l32i    a0, a1, 0
    retw
.Lcomb3:
    addi    a3, a3, -4
    movi    a12, 3
    quou    a13, a13, a12
    l32i    a8, a3, 0
    l32i    a9, a3, 4
    addi    a3, a3, 8
    loopnez a13, .Lcomb3_end
    l32i    a0, a3, 0
    mulsh   a6, a4, a9
    l32i    a7, a2, 0
    add     a10, a0, a8
    l32i    a8, a3, 4
    mulsh   a11, a5, a10
    mull    a10, a5, a10
    mull    a12, a4, a9
    src     a10, a11, a10
    add     a7, a7, a10
    add     a10, a8, a9
    l32i    a9, a3, 8
    src     a6, a6, a12
    mulsh   a11, a5, a10
    add     a6, a7, a6
    mull    a7, a5, a10
    mulsh   a10, a4, a0
    src     a7, a11, a7
    l32i    a11, a2, 4
    min     a6, a6, a14
    max     a6, a6, a15
    add     a7, a11, a7
    add     a11, a9, a0
    mull    a0, a4, a0
    s32i    a6, a2, 0
    mulsh   a6, a5, a11
    src     a0, a10, a0
    mull    a10, a5, a11
    mulsh   a11, a4, a8
    add     a0, a7, a0
    l32i    a7, a2, 8
    src     a6, a6, a10
    mull    a10, a4, a8
    add     a6, a7, a6
    min     a0, a0, a14
    src     a7, a11, a10
    max     a0, a0, a15
    add     a6, a6, a7
    s32i    a0, a2, 4
    min     a0, a6, a14
    max     a0, a0, a15
    s32i    a0, a2, 8
    addi    a2, a2, 12
    addi    a3, a3, 12
.Lcomb3_end:
    l32i    a0, a1, 0
    retw
    .size   celt_comb, .-celt_comb

/* void celt_deemphasis_stereo(const celt_sig *x0, const celt_sig *x1, opus_int16 *pcm, int n, celt_sig *mem): n even */

    .align  4
    .literal_position
    .global celt_deemphasis_stereo
    .type   celt_deemphasis_stereo, @function
celt_deemphasis_stereo:
    entry   a1, 32
    s32i    a0, a1, 0
    s32i    a6, a1, 4
    l32i    a12, a6, 0
    l32i    a13, a6, 4
    movi    a14, -644218880
    srli    a5, a5, 1
    loop    a5, .Lde2_end
    l32i    a0, a2, 0
    l32i    a5, a3, 0
    l32i    a6, a2, 4
    add     a0, a0, a12
    mulsh   a7, a14, a0
    add     a5, a5, a13
    mulsh   a8, a14, a5
    add     a7, a7, a0
    addmi   a0, a0, 2048
    add     a8, a8, a5
    srai    a0, a0, 12
    addmi   a5, a5, 2048
    clamps  a0, a0, 15
    add     a6, a6, a7
    srai    a5, a5, 12
    s16i    a0, a4, 0
    l32i    a0, a3, 4
    addmi   a7, a6, 2048
    clamps  a5, a5, 15
    mulsh   a9, a14, a6
    add     a0, a0, a8
    srai    a7, a7, 12
    s16i    a5, a4, 2
    addmi   a5, a0, 2048
    clamps  a7, a7, 15
    add     a12, a9, a6
    mulsh   a6, a14, a0
    srai    a5, a5, 12
    s16i    a7, a4, 4
    clamps  a5, a5, 15
    add     a13, a6, a0
    s16i    a5, a4, 6
    addi    a2, a2, 8
    addi    a3, a3, 8
    addi    a4, a4, 8
.Lde2_end:
    l32i    a6, a1, 4
    s32i    a12, a6, 0
    s32i    a13, a6, 4
    l32i    a0, a1, 0
    retw
    .size   celt_deemphasis_stereo, .-celt_deemphasis_stereo

/* void celt_deemphasis(const celt_sig *x, opus_int16 *pcm, int step, int n, celt_sig *mem): n a multiple of 4 */

    .align  4
    .literal_position
    .global celt_deemphasis
    .type   celt_deemphasis, @function
celt_deemphasis:
    entry   a1, 32
    s32i    a0, a1, 0
    s32i    a6, a1, 4
    slli    a7, a4, 1
    mov     a4, a3
    l32i    a12, a6, 0
    movi    a14, -644218880
    srli    a5, a5, 2
    loop    a5, .Lde1_end
    l32i    a0, a2, 0
    l32i    a3, a2, 4
    l32i    a5, a2, 8
    add     a0, a0, a12
    mulsh   a6, a14, a0
    addmi   a8, a0, 2048
    add     a0, a6, a0
    add     a0, a3, a0
    mulsh   a3, a14, a0
    srai    a6, a8, 12
    add     a3, a3, a0
    clamps  a6, a6, 15
    s16i    a6, a4, 0
    addmi   a0, a0, 2048
    add     a4, a4, a7
    add     a3, a5, a3
    srai    a0, a0, 12
    mulsh   a5, a14, a3
    clamps  a0, a0, 15
    s16i    a0, a4, 0
    add     a0, a5, a3
    addmi   a3, a3, 2048
    add     a4, a4, a7
    srai    a3, a3, 12
    l32i    a5, a2, 12
    clamps  a3, a3, 15
    s16i    a3, a4, 0
    add     a0, a5, a0
    addmi   a3, a0, 2048
    add     a4, a4, a7
    srai    a3, a3, 12
    mulsh   a5, a14, a0
    clamps  a3, a3, 15
    add     a12, a5, a0
    s16i    a3, a4, 0
    add     a4, a4, a7
    addi    a2, a2, 16
.Lde1_end:
    l32i    a6, a1, 4
    s32i    a12, a6, 0
    l32i    a0, a1, 0
    retw
    .size   celt_deemphasis, .-celt_deemphasis
#endif
