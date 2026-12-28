/* The two loops of sound.c for the Xtensa LX6. The order of the instructions leaves no result waited for: a float result is ready after
 * 4 cycles, a load after 1 or 2. */
    .text

/* float sound_low(const int32_t *in, float *out, int frames, const float k[5], float s[4]): low shelf, returns the peak */

    .align  4
    .global sound_low
    .type   sound_low, @function
sound_low:
    entry   a1, 32
    lsi f11, a5, 0
    lsi f12, a5, 4
    lsi f13, a5, 8
    lsi f14, a5, 12
    lsi f10, a5, 16
    mov a7, a6
    lsi f0, a7, 0
    lsi f1, a7, 4
    lsi f2, a7, 8
    lsi f3, a7, 12
    movi a6, 0
    loopnez a4, .Lsound_low
    l32i a8, a2, 0
    l32i a9, a2, 4
    float.s f6, a8, 0
    float.s f7, a9, 0
    mul.s f4, f11, f0
    mul.s f5, f11, f2
    sub.s f8, f6, f1
    sub.s f9, f7, f3
    madd.s f6, f10, f1
    madd.s f7, f10, f3
    madd.s f4, f12, f8
    madd.s f5, f12, f9
    add.s f8, f4, f0
    add.s f9, f5, f2
    mov.s f2, f5
    mov.s f0, f4
    madd.s f6, f14, f8
    madd.s f7, f14, f9
    madd.s f1, f13, f8
    madd.s f3, f13, f9
    ssi f6, a3, 0
    abs.s f6, f6
    ssi f7, a3, 4
    abs.s f7, f7
    rfr a8, f6
    rfr a9, f7
    maxu a6, a6, a8
    maxu a6, a6, a9
    addi a2, a2, 8
    addi a3, a3, 8
.Lsound_low:
    ssi f0, a7, 0
    ssi f1, a7, 4
    ssi f2, a7, 8
    ssi f3, a7, 12
    mov a2, a6
    retw
    .size   sound_low, .-sound_low

/* void sound_gain(const float *in, int32_t *out, int pairs, const float g[2]): g = gain and step per two frames, times 2^-15; too loud
 * samples stay at full scale */

    .align  4
    .global sound_gain
    .type   sound_gain, @function
sound_gain:
    entry   a1, 32
    lsi f12, a5, 0
    lsi f13, a5, 4
    loopnez a4, .Lsound_gain
    lsi f3, a2, 12
    lsi f1, a2, 4
    lsi f0, a2, 0
    lsi f2, a2, 8
    mul.s f2, f2, f12
    mul.s f0, f0, f12
    mul.s f3, f3, f12
    mul.s f1, f1, f12
    add.s f12, f12, f13
    trunc.s a10, f2, 15
    trunc.s a11, f3, 15
    trunc.s a9, f1, 15
    trunc.s a8, f0, 15
    s32i a10, a3, 8
    s32i a11, a3, 12
    s32i a9, a3, 4
    s32i a8, a3, 0
    addi a2, a2, 16
    addi a3, a3, 16
.Lsound_gain:
    retw
    .size   sound_gain, .-sound_gain
