/* LDAC inner loops for the Xtensa LX6 (ESP32): spectrum and residual. Same results as the portable versions in ldac_kernels.c.
 * Everything runs from flash through the instruction cache.
 *
 * LX6 timing used here: one instruction per cycle; a load is usable 3 cycles later, a product or a converted integer after 2, a float
 * product after 4; a taken branch costs about 4 cycles. The loops store the last result of a round in the next one, so nothing waits. */
#if defined(__XTENSA__)
    .text

/* Bits from position a4 on: \x = 32 bits, \t scratch. The two words are read three instructions before they are joined. */

/* int ldac_spec_run(ldac_spec_t *s)
 * a2 step table  a3 bits  a4 bit position  a5 unit (scale factors, word lengths 36 bytes behind them)  a6 lines per unit  a7 out - 32 bytes
 * f0 step  f2 value that still has to be stored at out - 8 bytes */
    .align  4
    .literal_position
    .global ldac_spec_run
    .type   ldac_spec_run, @function
ldac_spec_run:
    entry   a1, 48
    s32i    a2, a1, 0
    l32i    a3, a2, 0
    l32i    a4, a2, 4
    l32i    a8, a2, 8               /* limit */
    l32i    a5, a2, 12
    l32i    a9, a2, 16
    l32i    a7, a2, 20
    s32i    a8, a1, 4
    addi    a7, a7, -32
    add     a9, a9, a5              /* behind the last unit */
    s32i    a9, a1, 8
    movi    a2, ldac_step
    movi    a6, ldac_qu_lines
    lsi     f2, a7, 24
.Lqu:
    l8ui    a8, a5, 36              /* word length index */
    l8ui    a9, a5, 0
    l32i    a10, a1, 4
    addi    a5, a5, 1
    addx4   a11, a8, a2
    l32i    a11, a11, 0
    slli    a9, a9, 24
    srai    a9, a9, 1               /* scale factor into the exponent */
    bltu    a10, a4, .Lspec_bad
    add     a11, a11, a9
    l8ui    a12, a6, 0
    wfr     f0, a11
    addi    a6, a6, 1
    beqi    a8, 1, .Lthree
    addi    a8, a8, 1               /* bits per value */
    movi    a9, 1
    movi    a15, -1
    srli    a12, a12, 1
    ssl     a8
    sll     a11, a9
    ssr     a8
    srl     a10, a15
    add     a9, a8, a8
    xor     a10, a10, a15           /* the bits of one value at the top of a word */
    loop    a12, .Lpair_end
    srli    a13, a4, 5
    addx4   a13, a13, a3
    ssi     f2, a7, 24
    l32i    a14, a13, 0
    l32i    a13, a13, 4
    ssl     a4
    add     a4, a4, a9
    src     a14, a14, a13
    and     a13, a14, a10
    mull    a14, a14, a11
    float.s f1, a13, 0
    and     a14, a14, a10
    mul.s   f1, f1, f0
    float.s f2, a14, 0
    addi    a7, a7, 16
    mul.s   f2, f2, f0
    ssi     f1, a7, 16
.Lpair_end:
    l32i    a9, a1, 8
    bne     a5, a9, .Lqu
.Lspec_done:
    l32i    a8, a1, 0
    ssi     f2, a7, 24
    addi    a7, a7, 32
    s32i    a4, a8, 4
    s32i    a7, a8, 20
    movi    a2, 0
    retw

.Lthree:                            /* -1, 0, 1: codes of four values with 7 bits, or of two with 3 bits */
    movi    a15, -1
    slli    a15, a15, 24
    ssi     f2, a7, 24
    beqi    a12, 2, .Ltwo
    movi    a10, ldac_quad
    movi    a11, 80
    srli    a12, a12, 2
    loop    a12, .Lquad_end
    srli    a13, a4, 5
    addx4   a13, a13, a3
    l32i    a14, a13, 0
    l32i    a13, a13, 4
    ssl     a4
    addi    a4, a4, 7
    src     a14, a14, a13
    extui   a14, a14, 25, 7
    bltu    a11, a14, .Lspec_bad
    addx4   a14, a14, a10
    l32i    a14, a14, 0
    addi    a7, a7, 32
    slli    a13, a14, 24
    float.s f1, a13, 0
    slli    a13, a14, 16
    and     a13, a13, a15
    mul.s   f1, f1, f0
    float.s f2, a13, 0
    slli    a13, a14, 8
    and     a13, a13, a15
    mul.s   f2, f2, f0
    ssi     f1, a7, 0
    float.s f3, a13, 0
    and     a13, a14, a15
    float.s f1, a13, 0
    mul.s   f3, f3, f0
    mul.s   f1, f1, f0
    ssi     f2, a7, 8
    nop
    ssi     f3, a7, 16
    ssi     f1, a7, 24
.Lquad_end:
    lsi     f2, a7, 24
    l32i    a9, a1, 8
    bne     a5, a9, .Lqu
    j       .Lspec_done
.Ltwo:
    srli    a13, a4, 5
    addx4   a13, a13, a3
    movi    a10, ldac_duo
    l32i    a14, a13, 0
    l32i    a13, a13, 4
    ssl     a4
    addi    a4, a4, 3
    src     a14, a14, a13
    extui   a14, a14, 29, 3
    addx4   a14, a14, a10
    l32i    a14, a14, 0
    addi    a7, a7, 16
    l32i    a9, a1, 8
    slli    a13, a14, 24
    slli    a14, a14, 16
    float.s f1, a13, 0
    and     a14, a14, a15
    float.s f2, a14, 0
    mul.s   f1, f1, f0
    mul.s   f2, f2, f0
    ssi     f1, a7, 16
    bne     a5, a9, .Lqu
    j       .Lspec_done
.Lspec_bad:
    movi    a2, 1
    retw
    .size   ldac_spec_run, .-ldac_spec_run

/* int ldac_residual_run(ldac_spec_t *s, uint32_t step)
 * a2 s  a3 bits  a4 bit position  a5 unit  a6 lines per unit  a7 out - 32 bytes  f0 step */
    .align  4
    .global ldac_residual_run
    .type   ldac_residual_run, @function
ldac_residual_run:
    entry   a1, 48
    s32i    a3, a1, 0
    l32i    a3, a2, 0
    l32i    a4, a2, 4
    l32i    a5, a2, 12
    l32i    a9, a2, 16
    l32i    a7, a2, 20
    addi    a7, a7, -32
    addi    a5, a5, 72              /* residual word lengths */
    add     a9, a9, a5
    s32i    a9, a1, 4
    movi    a6, ldac_qu_lines
.Lrqu:
    l8ui    a8, a5, 0
    l8ui    a12, a6, 0
    addi    a5, a5, 1
    addi    a6, a6, 1
    beqz    a8, .Lrskip
    l32i    a10, a2, 8
    l32i    a11, a1, 0
    addi    a8, a8, 1
    movi    a15, -1
    bltu    a10, a4, .Lspec_bad
    slli    a9, a8, 23
    add     a11, a11, a9
    wfr     f0, a11
    movi    a9, 1
    srli    a12, a12, 1
    ssl     a8
    sll     a11, a9
    ssr     a8
    srl     a10, a15
    add     a9, a8, a8
    xor     a10, a10, a15
    loop    a12, .Lrpair_end
    srli    a13, a4, 5
    addx4   a13, a13, a3
    l32i    a14, a13, 0
    l32i    a13, a13, 4
    ssl     a4
    add     a4, a4, a9
    src     a14, a14, a13
    and     a13, a14, a10
    mull    a14, a14, a11
    float.s f1, a13, 0
    and     a14, a14, a10
    mul.s   f1, f1, f0
    float.s f2, a14, 0
    lsi     f3, a7, 32
    mul.s   f2, f2, f0
    add.s   f1, f3, f1
    lsi     f4, a7, 40
    addi    a7, a7, 16
    add.s   f2, f4, f2
    ssi     f1, a7, 16
    nop
    nop
    ssi     f2, a7, 24
.Lrpair_end:
.Lrnext:
    l32i    a9, a1, 4
    bne     a5, a9, .Lrqu
    addi    a7, a7, 32
    s32i    a4, a2, 4
    s32i    a7, a2, 20
    movi    a2, 0
    retw
.Lrskip:
    addx8   a7, a12, a7
    j       .Lrnext
    .size   ldac_residual_run, .-ldac_residual_run
#endif
