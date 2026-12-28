/* ***** BEGIN LICENSE BLOCK *****  
 * Source last modified: $Id: imdct.c,v 1.1 2005/02/26 01:47:35 jrecker Exp $ 
 *   
 * Portions Copyright (c) 1995-2005 RealNetworks, Inc. All Rights Reserved.  
 *       
 * The contents of this file, and the files included with this file, 
 * are subject to the current version of the RealNetworks Public 
 * Source License (the "RPSL") available at 
 * http://www.helixcommunity.org/content/rpsl unless you have licensed 
 * the file under the current version of the RealNetworks Community 
 * Source License (the "RCSL") available at 
 * http://www.helixcommunity.org/content/rcsl, in which case the RCSL 
 * will apply. You may also obtain the license terms directly from 
 * RealNetworks.  You may not use this file except in compliance with 
 * the RPSL or, if you have a valid RCSL with RealNetworks applicable 
 * to this file, the RCSL.  Please see the applicable RPSL or RCSL for 
 * the rights, obligations and limitations governing use of the 
 * contents of the file. 
 *   
 * This file is part of the Helix DNA Technology. RealNetworks is the 
 * developer of the Original Code and owns the copyrights in the 
 * portions it created. 
 *   
 * This file, and the files included with this file, is distributed 
 * and made available on an 'AS IS' basis, WITHOUT WARRANTY OF ANY 
 * KIND, EITHER EXPRESS OR IMPLIED, AND REALNETWORKS HEREBY DISCLAIMS 
 * ALL SUCH WARRANTIES, INCLUDING WITHOUT LIMITATION, ANY WARRANTIES 
 * OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE, QUIET 
 * ENJOYMENT OR NON-INFRINGEMENT. 
 *  
 * Technology Compatibility Kit Test Suite(s) Location:  
 *    http://www.helixcommunity.org/content/tck  
 *  
 * Contributor(s):  
 *   
 * ***** END LICENSE BLOCK ***** */

/* AAC-LC decoder: loops for the Xtensa LX6 (ESP32), written by codecs/tools/gen_aac_lx6.py. Same results as the C versions in
 * aac_synth.c and aac_spectrum.c. Everything runs from flash through the instruction cache. */
#if defined(__XTENSA__)
    .text

/* int aac_pairs(aac_bits_t *b, const aac_code_t *code, int *to, int n, const int *value): codebooks 7 .. 10 */

    .align  4
    .literal_position
    .global aac_pairs
    .type   aac_pairs, @function
aac_pairs:
    entry   a1, 32
    s32i    a0, a1, 0
    s32i    a2, a1, 4
    movi    a11, 0
    blti    a5, 1, .Laac_pairs_none
    movi    a12, raac_huffTabSpec
    l32i    a10, a2, 0
    l32i    a7, a2, 8
    l32i    a8, a2, 12
    l32i    a9, a2, 16
.Laac_pairs:
    ssl     a9
    src     a13, a7, a8             /* next 32 bits */
    mov     a14, a3
    movi    a15, 20
    loop    a15, .Laac_pairs_never
    l32i    a15, a14, 0
    addi    a14, a14, 8
    bgeu    a15, a13, .Laac_pairs_found
.Laac_pairs_never:
    nop                             /* not reached: the last entry fits every code */
.Laac_pairs_found:
    l32i    a15, a14, 4             /* (symbol number - code) * 32 + length */
    addi    a5, a5, -2
    ssl     a15
    srl     a14, a13
    srai    a0, a15, 5
    add     a14, a14, a0
    addx2   a14, a14, a12
    l16si   a14, a14, 0
    sll     a13, a13
    extui   a15, a15, 0, 5
    add     a9, a9, a15
    extui   a15, a14, 10, 2         /* sign bits */
    extui   a0, a14, 5, 4
    add     a9, a9, a15
    extui   a14, a14, 0, 4
    addx4   a2, a0, a6
    l32i    a2, a2, 0
    addx4   a14, a14, a6
    l32i    a14, a14, 0
    srai    a15, a13, 31
    or      a11, a11, a2
    xor     a2, a2, a15
    or      a11, a11, a14
    sub     a2, a2, a15
    slli    a15, a13, 1
    s32i    a2, a4, 0
    movnez  a13, a15, a0
    srai    a13, a13, 31
    xor     a14, a14, a13
    sub     a14, a14, a13
    s32i    a14, a4, 4
    addi    a4, a4, 8
    bltui   a9, 32, .Laac_pairs_next
    l32i    a2, a1, 4
    mov     a7, a8
    l32i    a15, a2, 4              /* end of the packet: zeros */
    addi    a9, a9, -32
    minu    a15, a15, a10
    l32i    a13, a15, 0
    addi    a10, a10, 4
    ssai    8
    srli    a14, a13, 16            /* first byte of the packet is the highest one */
    src     a14, a14, a13
    src     a14, a14, a14
    src     a8, a13, a14
.Laac_pairs_next:
    bgei    a5, 1, .Laac_pairs
    l32i    a2, a1, 4
    s32i    a10, a2, 0
    s32i    a7, a2, 8
    s32i    a8, a2, 12
    s32i    a9, a2, 16
.Laac_pairs_none:
    mov     a2, a11
    l32i    a0, a1, 0
    retw
    .size   aac_pairs, .-aac_pairs

/* int aac_pairs_signed(...): codebooks 5, 6 */

    .align  4
    .literal_position
    .global aac_pairs_signed
    .type   aac_pairs_signed, @function
aac_pairs_signed:
    entry   a1, 32
    s32i    a0, a1, 0
    s32i    a2, a1, 4
    movi    a11, 0
    blti    a5, 1, .Laac_pairs_signed_none
    movi    a12, raac_huffTabSpec
    l32i    a10, a2, 0
    l32i    a7, a2, 8
    l32i    a8, a2, 12
    l32i    a9, a2, 16
.Laac_pairs_signed:
    ssl     a9
    src     a13, a7, a8             /* next 32 bits */
    mov     a14, a3
    movi    a15, 20
    loop    a15, .Laac_pairs_signed_never
    l32i    a15, a14, 0
    addi    a14, a14, 8
    bgeu    a15, a13, .Laac_pairs_signed_found
.Laac_pairs_signed_never:
    nop                             /* not reached: the last entry fits every code */
.Laac_pairs_signed_found:
    l32i    a15, a14, 4             /* (symbol number - code) * 32 + length */
    addi    a5, a5, -2
    ssl     a15
    srl     a14, a13
    srai    a0, a15, 5
    add     a14, a14, a0
    addx2   a14, a14, a12
    l16si   a14, a14, 0
    sll     a13, a13
    extui   a15, a15, 0, 5
    add     a9, a9, a15
    extui   a0, a14, 5, 5
    extui   a14, a14, 0, 5
    addx4   a0, a0, a6
    l32i    a0, a0, 0
    addx4   a14, a14, a6
    l32i    a14, a14, 0
    s32i    a0, a4, 0
    abs     a0, a0
    or      a11, a11, a0
    s32i    a14, a4, 4
    abs     a14, a14
    or      a11, a11, a14
    addi    a4, a4, 8
    bltui   a9, 32, .Laac_pairs_signed_next
    l32i    a2, a1, 4
    mov     a7, a8
    l32i    a15, a2, 4              /* end of the packet: zeros */
    addi    a9, a9, -32
    minu    a15, a15, a10
    l32i    a13, a15, 0
    addi    a10, a10, 4
    ssai    8
    srli    a14, a13, 16            /* first byte of the packet is the highest one */
    src     a14, a14, a13
    src     a14, a14, a14
    src     a8, a13, a14
.Laac_pairs_signed_next:
    bgei    a5, 1, .Laac_pairs_signed
    l32i    a2, a1, 4
    s32i    a10, a2, 0
    s32i    a7, a2, 8
    s32i    a8, a2, 12
    s32i    a9, a2, 16
.Laac_pairs_signed_none:
    mov     a2, a11
    l32i    a0, a1, 0
    retw
    .size   aac_pairs_signed, .-aac_pairs_signed

/* int aac_quads(...): codebooks 3, 4 */

    .align  4
    .literal_position
    .global aac_quads
    .type   aac_quads, @function
aac_quads:
    entry   a1, 32
    s32i    a0, a1, 0
    s32i    a2, a1, 4
    movi    a11, 0
    blti    a5, 1, .Laac_quads_none
    movi    a12, raac_huffTabSpec
    l32i    a10, a2, 0
    l32i    a7, a2, 8
    l32i    a8, a2, 12
    l32i    a9, a2, 16
.Laac_quads:
    ssl     a9
    src     a13, a7, a8             /* next 32 bits */
    mov     a14, a3
    movi    a15, 20
    loop    a15, .Laac_quads_never
    l32i    a15, a14, 0
    addi    a14, a14, 8
    bgeu    a15, a13, .Laac_quads_found
.Laac_quads_never:
    nop                             /* not reached: the last entry fits every code */
.Laac_quads_found:
    l32i    a15, a14, 4             /* (symbol number - code) * 32 + length */
    addi    a5, a5, -4
    ssl     a15
    srl     a14, a13
    srai    a0, a15, 5
    add     a14, a14, a0
    addx2   a14, a14, a12
    l16si   a14, a14, 0
    sll     a13, a13
    extui   a15, a15, 0, 5
    add     a9, a9, a15
    extui   a15, a14, 12, 3         /* sign bits */
    add     a9, a9, a15
    extui   a0, a14, 9, 3
    srai    a15, a13, 31
    addx4   a2, a0, a6
    l32i    a2, a2, 0
    s32i    a14, a1, 8
    slli    a14, a13, 1
    movnez  a13, a14, a0
    l32i    a14, a1, 8
    or      a11, a11, a2
    xor     a2, a2, a15
    sub     a2, a2, a15
    s32i    a2, a4, 0
    extui   a0, a14, 6, 3
    srai    a15, a13, 31
    addx4   a2, a0, a6
    l32i    a2, a2, 0
    s32i    a14, a1, 8
    slli    a14, a13, 1
    movnez  a13, a14, a0
    l32i    a14, a1, 8
    or      a11, a11, a2
    xor     a2, a2, a15
    sub     a2, a2, a15
    s32i    a2, a4, 4
    extui   a0, a14, 3, 3
    srai    a15, a13, 31
    addx4   a2, a0, a6
    l32i    a2, a2, 0
    s32i    a14, a1, 8
    slli    a14, a13, 1
    movnez  a13, a14, a0
    l32i    a14, a1, 8
    or      a11, a11, a2
    xor     a2, a2, a15
    sub     a2, a2, a15
    s32i    a2, a4, 8
    extui   a0, a14, 0, 3
    srai    a15, a13, 31
    addx4   a2, a0, a6
    l32i    a2, a2, 0
    or      a11, a11, a2
    xor     a2, a2, a15
    sub     a2, a2, a15
    s32i    a2, a4, 12
    addi    a4, a4, 16
    bltui   a9, 32, .Laac_quads_next
    l32i    a2, a1, 4
    mov     a7, a8
    l32i    a15, a2, 4              /* end of the packet: zeros */
    addi    a9, a9, -32
    minu    a15, a15, a10
    l32i    a13, a15, 0
    addi    a10, a10, 4
    ssai    8
    srli    a14, a13, 16            /* first byte of the packet is the highest one */
    src     a14, a14, a13
    src     a14, a14, a14
    src     a8, a13, a14
.Laac_quads_next:
    bgei    a5, 1, .Laac_quads
    l32i    a2, a1, 4
    s32i    a10, a2, 0
    s32i    a7, a2, 8
    s32i    a8, a2, 12
    s32i    a9, a2, 16
.Laac_quads_none:
    mov     a2, a11
    l32i    a0, a1, 0
    retw
    .size   aac_quads, .-aac_quads

/* int aac_quads_signed(...): codebooks 1, 2 */

    .align  4
    .literal_position
    .global aac_quads_signed
    .type   aac_quads_signed, @function
aac_quads_signed:
    entry   a1, 32
    s32i    a0, a1, 0
    s32i    a2, a1, 4
    movi    a11, 0
    blti    a5, 1, .Laac_quads_signed_none
    movi    a12, raac_huffTabSpec
    l32i    a10, a2, 0
    l32i    a7, a2, 8
    l32i    a8, a2, 12
    l32i    a9, a2, 16
.Laac_quads_signed:
    ssl     a9
    src     a13, a7, a8             /* next 32 bits */
    mov     a14, a3
    movi    a15, 20
    loop    a15, .Laac_quads_signed_never
    l32i    a15, a14, 0
    addi    a14, a14, 8
    bgeu    a15, a13, .Laac_quads_signed_found
.Laac_quads_signed_never:
    nop                             /* not reached: the last entry fits every code */
.Laac_quads_signed_found:
    l32i    a15, a14, 4             /* (symbol number - code) * 32 + length */
    addi    a5, a5, -4
    ssl     a15
    srl     a14, a13
    srai    a0, a15, 5
    add     a14, a14, a0
    addx2   a14, a14, a12
    l16si   a14, a14, 0
    sll     a13, a13
    extui   a15, a15, 0, 5
    add     a9, a9, a15
    extui   a0, a14, 9, 3
    extui   a2, a14, 6, 3
    extui   a13, a14, 3, 3
    extui   a15, a14, 0, 3
    addx4   a0, a0, a6
    addx4   a2, a2, a6
    addx4   a13, a13, a6
    addx4   a15, a15, a6
    l32i    a0, a0, 0
    l32i    a2, a2, 0
    l32i    a13, a13, 0
    l32i    a15, a15, 0
    s32i    a0, a4, 0
    s32i    a2, a4, 4
    l32i    a0, a6, 4               /* magnitude of all values but 0 */
    s32i    a13, a4, 8
    s32i    a15, a4, 12
    moveqz  a0, a14, a14
    or      a11, a11, a0
    addi    a4, a4, 16
    bltui   a9, 32, .Laac_quads_signed_next
    l32i    a2, a1, 4
    mov     a7, a8
    l32i    a15, a2, 4              /* end of the packet: zeros */
    addi    a9, a9, -32
    minu    a15, a15, a10
    l32i    a13, a15, 0
    addi    a10, a10, 4
    ssai    8
    srli    a14, a13, 16            /* first byte of the packet is the highest one */
    src     a14, a14, a13
    src     a14, a14, a14
    src     a8, a13, a14
.Laac_quads_signed_next:
    bgei    a5, 1, .Laac_quads_signed
    l32i    a2, a1, 4
    s32i    a10, a2, 0
    s32i    a7, a2, 8
    s32i    a8, a2, 12
    s32i    a9, a2, 16
.Laac_quads_signed_none:
    mov     a2, a11
    l32i    a0, a1, 0
    retw
    .size   aac_quads_signed, .-aac_quads_signed

/* void aac_mid_side(int *left, int *right, int n, int *bits): n a multiple of 4 */

    .align  4
    .literal_position
    .global aac_mid_side
    .type   aac_mid_side, @function
aac_mid_side:
    entry   a1, 32
    s32i    a0, a1, 0
    l32i    a6, a5, 0
    l32i    a7, a5, 4
    srli    a4, a4, 2
    loop    a4, .Lms_end
    l32i    a0, a2, 0
    l32i    a4, a3, 0
    l32i    a8, a2, 4
    l32i    a9, a3, 4
    add     a10, a0, a4
    sub     a0, a0, a4
    abs     a4, a10
    s32i    a10, a2, 0
    abs     a10, a0
    s32i    a0, a3, 0
    add     a0, a8, a9
    sub     a8, a8, a9
    or      a6, a6, a4
    or      a7, a7, a10
    abs     a4, a0
    l32i    a9, a2, 8
    l32i    a10, a3, 8
    s32i    a0, a2, 4
    abs     a0, a8
    s32i    a8, a3, 4
    add     a8, a9, a10
    sub     a9, a9, a10
    or      a6, a6, a4
    or      a7, a7, a0
    abs     a0, a8
    l32i    a4, a2, 12
    l32i    a10, a3, 12
    s32i    a8, a2, 8
    abs     a8, a9
    s32i    a9, a3, 8
    add     a9, a4, a10
    sub     a4, a4, a10
    or      a6, a6, a0
    or      a7, a7, a8
    abs     a0, a9
    s32i    a9, a2, 12
    abs     a8, a4
    s32i    a4, a3, 12
    or      a6, a6, a0
    or      a7, a7, a8
    addi    a2, a2, 16
    addi    a3, a3, 16
.Lms_end:
    s32i    a6, a5, 0
    s32i    a7, a5, 4
    l32i    a0, a1, 0
    retw
    .size   aac_mid_side, .-aac_mid_side

/* void aac_turn_in(int *x, int n, const int *rot, int shift) */

    .align  4
    .literal_position
    .global aac_turn_in
    .type   aac_turn_in, @function
aac_turn_in:
    entry   a1, 32
    s32i    a0, a1, 0
    ssr     a5
    addx4   a5, a3, a2
    srli    a6, a3, 2
    addi    a3, a5, -8
    loop    a6, .Lti_end
    l32i    a0, a2, 0
    l32i    a5, a2, 4
    l32i    a6, a3, 0
    sra     a0, a0
    sra     a5, a5
    sra     a6, a6
    l32i    a7, a3, 4
    l32i    a8, a4, 4
    l32i    a9, a4, 12
    sra     a7, a7
    l32i    a10, a4, 0
    l32i    a11, a4, 8
    slli    a12, a8, 1
    add     a13, a0, a7
    mulsh   a8, a8, a13
    sub     a12, a10, a12
    mulsh   a0, a12, a0
    add     a12, a6, a5
    mulsh   a7, a10, a7
    slli    a10, a9, 1
    mulsh   a9, a9, a12
    add     a0, a0, a8
    mulsh   a5, a11, a5
    sub     a10, a11, a10
    sub     a7, a7, a8
    s32i    a0, a2, 0
    mulsh   a0, a10, a6
    s32i    a7, a2, 4
    sub     a5, a5, a9
    s32i    a5, a3, 4
    add     a0, a0, a9
    s32i    a0, a3, 0
    addi    a2, a2, 8
    addi    a3, a3, -8
    addi    a4, a4, 16
.Lti_end:
    l32i    a0, a1, 0
    retw
    .size   aac_turn_in, .-aac_turn_in

/* void aac_reverse(int *x, int half, const unsigned char *order): bit-reversed order, half: words per half */

    .align  4
    .literal_position
    .global aac_reverse
    .type   aac_reverse, @function
aac_reverse:
    entry   a1, 32
    addx4   a3, a3, a2
    l8ui    a5, a4, 0
.Lrev:
    l8ui    a6, a4, 1
    slli    a5, a5, 4
    addi    a4, a4, 2
    slli    a6, a6, 4
    add     a7, a2, a5
    add     a8, a2, a6
    add     a9, a3, a5
    add     a10, a3, a6
    l32i    a11, a7, 0
    l32i    a12, a7, 4
    l32i    a13, a8, 0
    l32i    a14, a8, 4
    s32i    a11, a8, 0
    s32i    a12, a8, 4
    s32i    a13, a7, 0
    s32i    a14, a7, 4
    l32i    a11, a7, 8
    l32i    a12, a7, 12
    l32i    a13, a10, 0
    l32i    a14, a10, 4
    s32i    a11, a10, 0
    s32i    a12, a10, 4
    s32i    a13, a7, 8
    s32i    a14, a7, 12
    l32i    a11, a9, 0
    l32i    a12, a9, 4
    l32i    a13, a8, 8
    l32i    a14, a8, 12
    s32i    a11, a8, 8
    s32i    a12, a8, 12
    s32i    a13, a9, 0
    s32i    a14, a9, 4
    l32i    a11, a9, 8
    l32i    a12, a9, 12
    l32i    a13, a10, 8
    l32i    a14, a10, 12
    s32i    a11, a10, 8
    s32i    a12, a10, 12
    s32i    a13, a9, 8
    s32i    a14, a9, 12
    l8ui    a5, a4, 0
    bnez    a5, .Lrev
.Lrev_one:                          /* 0 first */
    slli    a5, a5, 4
    addi    a4, a4, 1
    add     a7, a2, a5
    add     a9, a3, a5
    l32i    a11, a7, 8
    l32i    a12, a7, 12
    l32i    a13, a9, 0
    l32i    a14, a9, 4
    s32i    a11, a9, 0
    s32i    a12, a9, 4
    s32i    a13, a7, 8
    s32i    a14, a7, 12
    l8ui    a5, a4, 0
    bnez    a5, .Lrev_one
    retw
    .size   aac_reverse, .-aac_reverse

/* void aac_first4(int *x, int count) */

    .align  4
    .literal_position
    .global aac_first4
    .type   aac_first4, @function
aac_first4:
    entry   a1, 32
    s32i    a0, a1, 0
    loop    a3, .Lf4_end
    l32i    a0, a2, 0
    l32i    a3, a2, 4
    l32i    a4, a2, 8
    l32i    a5, a2, 12
    l32i    a6, a2, 16
    l32i    a7, a2, 20
    l32i    a8, a2, 24
    l32i    a9, a2, 28
    add     a10, a0, a4
    sub     a0, a0, a4
    add     a4, a3, a5
    sub     a3, a3, a5
    add     a5, a6, a8
    sub     a6, a6, a8
    add     a8, a7, a9
    sub     a7, a7, a9
    add     a9, a10, a5
    add     a11, a4, a8
    add     a12, a0, a7
    sub     a13, a3, a6
    sub     a5, a10, a5
    sub     a4, a4, a8
    sub     a0, a0, a7
    add     a3, a3, a6
    s32i    a9, a2, 0
    s32i    a11, a2, 4
    s32i    a12, a2, 8
    s32i    a13, a2, 12
    s32i    a5, a2, 16
    s32i    a4, a2, 20
    s32i    a0, a2, 24
    s32i    a3, a2, 28
    addi    a2, a2, 32
.Lf4_end:
    l32i    a0, a1, 0
    retw
    .size   aac_first4, .-aac_first4

/* void aac_first8(int *x, int count) */

    .align  4
    .literal_position
    .global aac_first8
    .type   aac_first8, @function
aac_first8:
    entry   a1, 32
    s32i    a0, a1, 0
    movi    a15, 0x5a82799a
    loop    a3, .Lf8_end
    l32i    a0, a2, 36
    l32i    a3, a2, 32
    l32i    a4, a2, 40
    l32i    a5, a2, 56
    l32i    a6, a2, 52
    sub     a7, a3, a4
    l32i    a8, a2, 44
    l32i    a9, a2, 48
    add     a3, a3, a4
    sub     a4, a0, a8
    sub     a10, a9, a5
    l32i    a11, a2, 60
    add     a0, a0, a8
    add     a5, a9, a5
    sub     a8, a6, a11
    add     a6, a6, a11
    add     a9, a3, a5
    sub     a3, a3, a5
    srai    a5, a9, 1
    add     a9, a0, a6
    srai    a9, a9, 1
    sub     a11, a7, a8
    add     a7, a7, a8
    sub     a8, a4, a10
    sub     a0, a0, a6
    add     a4, a4, a10
    srai    a3, a3, 1
    srai    a0, a0, 1
    add     a6, a11, a4
    sub     a4, a11, a4
    sub     a10, a7, a8
    s32i    a5, a2, 32
    add     a5, a7, a8
    s32i    a9, a2, 36
    s32i    a3, a2, 40
    s32i    a0, a2, 44
    mulsh   a0, a15, a4
    mulsh   a3, a15, a6
    mulsh   a4, a15, a10
    s32i    a0, a2, 48
    mulsh   a0, a15, a5
    s32i    a3, a2, 52
    s32i    a4, a2, 56
    s32i    a0, a2, 60
    l32i    a0, a2, 0
    l32i    a3, a2, 12
    l32i    a4, a2, 4
    l32i    a5, a2, 8
    l32i    a6, a2, 16
    add     a7, a4, a3
    sub     a8, a0, a5
    add     a0, a0, a5
    sub     a3, a4, a3
    l32i    a4, a2, 20
    l32i    a5, a2, 24
    l32i    a9, a2, 28
    l32i    a10, a2, 36
    add     a11, a6, a5
    sub     a5, a6, a5
    sub     a6, a4, a9
    add     a4, a4, a9
    sub     a9, a0, a11
    add     a0, a0, a11
    sub     a11, a7, a4
    sub     a12, a8, a6
    add     a4, a7, a4
    add     a6, a8, a6
    add     a7, a3, a5
    sub     a3, a3, a5
    srai    a4, a4, 1
    srai    a5, a9, 1
    srai    a0, a0, 1
    srai    a8, a11, 1
    srai    a9, a12, 1
    srai    a7, a7, 1
    srai    a6, a6, 1
    srai    a3, a3, 1
    l32i    a11, a2, 32
    add     a12, a4, a10
    sub     a4, a4, a10
    add     a10, a0, a11
    sub     a0, a0, a11
    s32i    a10, a2, 0
    l32i    a10, a2, 44
    l32i    a11, a2, 40
    s32i    a0, a2, 32
    l32i    a0, a2, 52
    s32i    a12, a2, 4
    l32i    a12, a2, 56
    s32i    a4, a2, 36
    l32i    a4, a2, 60
    l32i    a13, a2, 48
    add     a14, a5, a10
    sub     a5, a5, a10
    s32i    a14, a2, 16
    s32i    a5, a2, 48
    sub     a5, a8, a11
    add     a8, a8, a11
    sub     a10, a9, a13
    s32i    a5, a2, 20
    s32i    a8, a2, 52
    sub     a5, a7, a0
    add     a8, a9, a13
    add     a0, a7, a0
    s32i    a10, a2, 24
    s32i    a8, a2, 56
    add     a7, a6, a4
    s32i    a0, a2, 60
    s32i    a5, a2, 28
    sub     a0, a3, a12
    s32i    a7, a2, 8
    sub     a4, a6, a4
    s32i    a4, a2, 40
    add     a3, a3, a12
    s32i    a0, a2, 12
    s32i    a3, a2, 44
    addi    a2, a2, 64
.Lf8_end:
    l32i    a0, a1, 0
    retw
    .size   aac_first8, .-aac_first8

/* void aac_core4(int *x, int groups, int size, const int *rot): size 4, 8, 16, 32, 128 (one group) */

    .align  4
    .literal_position
    .global aac_core4
    .type   aac_core4, @function
aac_core4:
    entry   a1, 32
    s32i    a0, a1, 0
    s32i    a3, a1, 4
    s32i    a5, a1, 8
    beqi    a4, 4, .Lc4_4
    beqi    a4, 8, .Lc4_8
    beqi    a4, 16, .Lc4_16
    beqi    a4, 32, .Lc4_32
.Lc4_128:
    addmi   a5, a2, 1024
    addmi   a6, a2, 2048
    addmi   a7, a2, 3072
    l32i    a3, a1, 8
    movi    a4, 128
    loop    a4, .Lc4_end128
    l32i    a0, a5, 0
    l32i    a4, a5, 4
    l32i    a8, a3, 0
    l32i    a9, a3, 4
    add     a10, a0, a4
    mulsh   a4, a8, a4
    addx2   a8, a9, a8
    mulsh   a9, a9, a10
    mulsh   a0, a8, a0
    l32i    a8, a6, 0
    l32i    a10, a6, 4
    l32i    a11, a3, 8
    l32i    a12, a3, 12
    add     a13, a8, a10
    mulsh   a10, a11, a10
    addx2   a11, a12, a11
    mulsh   a12, a12, a13
    mulsh   a8, a11, a8
    l32i    a11, a7, 0
    l32i    a13, a7, 4
    add     a4, a4, a9
    sub     a0, a0, a9
    add     a9, a11, a13
    add     a10, a10, a12
    sub     a8, a8, a12
    l32i    a12, a3, 16
    l32i    a14, a3, 20
    l32i    a15, a2, 0
    mulsh   a13, a12, a13
    addx2   a12, a14, a12
    mulsh   a9, a14, a9
    mulsh   a11, a12, a11
    srai    a12, a15, 2
    add     a13, a13, a9
    sub     a9, a11, a9
    sub     a11, a12, a0
    add     a0, a12, a0
    sub     a12, a13, a10
    add     a10, a13, a10
    add     a13, a8, a9
    sub     a8, a8, a9
    add     a9, a11, a12
    sub     a11, a11, a12
    sub     a12, a0, a13
    add     a0, a0, a13
    l32i    a13, a2, 4
    s32i    a9, a7, 0
    s32i    a11, a5, 0
    srai    a9, a13, 2
    sub     a11, a9, a4
    add     a4, a9, a4
    add     a9, a11, a8
    sub     a8, a11, a8
    sub     a11, a4, a10
    add     a4, a4, a10
    s32i    a12, a6, 0
    s32i    a0, a2, 0
    s32i    a9, a7, 4
    s32i    a8, a5, 4
    s32i    a11, a6, 4
    s32i    a4, a2, 4
    addi    a2, a2, 8
    addi    a5, a5, 8
    addi    a6, a6, 8
    addi    a7, a7, 8
    addi    a3, a3, 24
.Lc4_end128:
    l32i    a0, a1, 0
    retw
.Lc4_32:
    l32i    a3, a1, 8
    movi    a4, 32
    loop    a4, .Lc4_end32
    l32i    a0, a2, 256
    l32i    a4, a2, 260
    l32i    a5, a3, 0
    l32i    a6, a3, 4
    add     a7, a0, a4
    l32i    a8, a2, 0
    addx2   a9, a6, a5
    l32i    a10, a2, 4
    srai    a8, a8, 2
    mulsh   a6, a6, a7
    srai    a7, a10, 2
    l32i    a10, a2, 512
    mulsh   a0, a9, a0
    l32i    a9, a2, 516
    l32i    a11, a3, 8
    mulsh   a4, a5, a4
    l32i    a5, a3, 12
    add     a12, a10, a9
    sub     a0, a0, a6
    addx2   a13, a5, a11
    mulsh   a5, a5, a12
    add     a4, a4, a6
    l32i    a6, a2, 768
    mulsh   a10, a13, a10
    l32i    a12, a2, 772
    l32i    a13, a3, 16
    mulsh   a9, a11, a9
    l32i    a11, a3, 20
    sub     a10, a10, a5
    add     a5, a9, a5
    add     a9, a6, a12
    mulsh   a9, a11, a9
    addx2   a11, a11, a13
    mulsh   a6, a11, a6
    mulsh   a11, a13, a12
    sub     a6, a6, a9
    add     a9, a11, a9
    sub     a11, a8, a0
    sub     a12, a7, a4
    add     a0, a8, a0
    add     a4, a7, a4
    add     a7, a10, a6
    sub     a8, a9, a5
    sub     a6, a10, a6
    add     a5, a9, a5
    add     a9, a11, a8
    add     a10, a12, a6
    sub     a13, a0, a7
    s32i    a9, a2, 768
    sub     a9, a4, a5
    s32i    a10, a2, 772
    sub     a8, a11, a8
    sub     a6, a12, a6
    s32i    a13, a2, 512
    s32i    a9, a2, 516
    add     a0, a0, a7
    add     a4, a4, a5
    s32i    a8, a2, 256
    s32i    a6, a2, 260
    s32i    a0, a2, 0
    s32i    a4, a2, 4
    addi    a2, a2, 8
    addi    a3, a3, 24
.Lc4_end32:
    l32i    a4, a1, 4
    addmi   a2, a2, 768
    addi    a4, a4, -1
    s32i    a4, a1, 4
    bnez    a4, .Lc4_32
    l32i    a0, a1, 0
    retw
.Lc4_16:
    l32i    a3, a1, 8
    movi    a4, 16
    loop    a4, .Lc4_end16
    l32i    a0, a2, 128
    l32i    a4, a2, 132
    l32i    a5, a3, 0
    l32i    a6, a3, 4
    add     a7, a0, a4
    l32i    a8, a2, 0
    addx2   a9, a6, a5
    l32i    a10, a2, 4
    srai    a8, a8, 2
    mulsh   a6, a6, a7
    srai    a7, a10, 2
    l32i    a10, a2, 256
    mulsh   a0, a9, a0
    l32i    a9, a2, 260
    l32i    a11, a3, 8
    mulsh   a4, a5, a4
    l32i    a5, a3, 12
    add     a12, a10, a9
    sub     a0, a0, a6
    addx2   a13, a5, a11
    mulsh   a5, a5, a12
    add     a4, a4, a6
    l32i    a6, a2, 384
    mulsh   a10, a13, a10
    l32i    a12, a2, 388
    l32i    a13, a3, 16
    mulsh   a9, a11, a9
    l32i    a11, a3, 20
    sub     a10, a10, a5
    add     a5, a9, a5
    add     a9, a6, a12
    mulsh   a9, a11, a9
    addx2   a11, a11, a13
    mulsh   a6, a11, a6
    mulsh   a11, a13, a12
    sub     a6, a6, a9
    add     a9, a11, a9
    sub     a11, a8, a0
    sub     a12, a7, a4
    add     a0, a8, a0
    add     a4, a7, a4
    add     a7, a10, a6
    sub     a8, a9, a5
    sub     a6, a10, a6
    add     a5, a9, a5
    add     a9, a11, a8
    add     a10, a12, a6
    sub     a13, a0, a7
    s32i    a9, a2, 384
    sub     a9, a4, a5
    s32i    a10, a2, 388
    sub     a8, a11, a8
    sub     a6, a12, a6
    s32i    a13, a2, 256
    s32i    a9, a2, 260
    add     a0, a0, a7
    add     a4, a4, a5
    s32i    a8, a2, 128
    s32i    a6, a2, 132
    s32i    a0, a2, 0
    s32i    a4, a2, 4
    addi    a2, a2, 8
    addi    a3, a3, 24
.Lc4_end16:
    l32i    a4, a1, 4
    addmi   a2, a2, 512
    addi    a2, a2, -128
    addi    a4, a4, -1
    s32i    a4, a1, 4
    bnez    a4, .Lc4_16
    l32i    a0, a1, 0
    retw
.Lc4_8:
    l32i    a3, a1, 8
    movi    a4, 8
    loop    a4, .Lc4_end8
    l32i    a0, a2, 64
    l32i    a4, a2, 68
    l32i    a5, a3, 0
    l32i    a6, a3, 4
    add     a7, a0, a4
    l32i    a8, a2, 0
    addx2   a9, a6, a5
    l32i    a10, a2, 4
    srai    a8, a8, 2
    mulsh   a6, a6, a7
    srai    a7, a10, 2
    l32i    a10, a2, 128
    mulsh   a0, a9, a0
    l32i    a9, a2, 132
    l32i    a11, a3, 8
    mulsh   a4, a5, a4
    l32i    a5, a3, 12
    add     a12, a10, a9
    sub     a0, a0, a6
    addx2   a13, a5, a11
    mulsh   a5, a5, a12
    add     a4, a4, a6
    l32i    a6, a2, 192
    mulsh   a10, a13, a10
    l32i    a12, a2, 196
    l32i    a13, a3, 16
    mulsh   a9, a11, a9
    l32i    a11, a3, 20
    sub     a10, a10, a5
    add     a5, a9, a5
    add     a9, a6, a12
    mulsh   a9, a11, a9
    addx2   a11, a11, a13
    mulsh   a6, a11, a6
    mulsh   a11, a13, a12
    sub     a6, a6, a9
    add     a9, a11, a9
    sub     a11, a8, a0
    sub     a12, a7, a4
    add     a0, a8, a0
    add     a4, a7, a4
    add     a7, a10, a6
    sub     a8, a9, a5
    sub     a6, a10, a6
    add     a5, a9, a5
    add     a9, a11, a8
    add     a10, a12, a6
    sub     a13, a0, a7
    s32i    a9, a2, 192
    sub     a9, a4, a5
    s32i    a10, a2, 196
    sub     a8, a11, a8
    sub     a6, a12, a6
    s32i    a13, a2, 128
    s32i    a9, a2, 132
    add     a0, a0, a7
    add     a4, a4, a5
    s32i    a8, a2, 64
    s32i    a6, a2, 68
    s32i    a0, a2, 0
    s32i    a4, a2, 4
    addi    a2, a2, 8
    addi    a3, a3, 24
.Lc4_end8:
    l32i    a4, a1, 4
    addmi   a2, a2, 256
    addi    a2, a2, -64
    addi    a4, a4, -1
    s32i    a4, a1, 4
    bnez    a4, .Lc4_8
    l32i    a0, a1, 0
    retw
.Lc4_4:
    l32i    a3, a1, 8
    movi    a4, 4
    loop    a4, .Lc4_end4
    l32i    a0, a2, 32
    l32i    a4, a2, 36
    l32i    a5, a3, 0
    l32i    a6, a3, 4
    add     a7, a0, a4
    l32i    a8, a2, 0
    addx2   a9, a6, a5
    l32i    a10, a2, 4
    srai    a8, a8, 2
    mulsh   a6, a6, a7
    srai    a7, a10, 2
    l32i    a10, a2, 64
    mulsh   a0, a9, a0
    l32i    a9, a2, 68
    l32i    a11, a3, 8
    mulsh   a4, a5, a4
    l32i    a5, a3, 12
    add     a12, a10, a9
    sub     a0, a0, a6
    addx2   a13, a5, a11
    mulsh   a5, a5, a12
    add     a4, a4, a6
    l32i    a6, a2, 96
    mulsh   a10, a13, a10
    l32i    a12, a2, 100
    l32i    a13, a3, 16
    mulsh   a9, a11, a9
    l32i    a11, a3, 20
    sub     a10, a10, a5
    add     a5, a9, a5
    add     a9, a6, a12
    mulsh   a9, a11, a9
    addx2   a11, a11, a13
    mulsh   a6, a11, a6
    mulsh   a11, a13, a12
    sub     a6, a6, a9
    add     a9, a11, a9
    sub     a11, a8, a0
    sub     a12, a7, a4
    add     a0, a8, a0
    add     a4, a7, a4
    add     a7, a10, a6
    sub     a8, a9, a5
    sub     a6, a10, a6
    add     a5, a9, a5
    add     a9, a11, a8
    add     a10, a12, a6
    sub     a13, a0, a7
    s32i    a9, a2, 96
    sub     a9, a4, a5
    s32i    a10, a2, 100
    sub     a8, a11, a8
    sub     a6, a12, a6
    s32i    a13, a2, 64
    s32i    a9, a2, 68
    add     a0, a0, a7
    add     a4, a4, a5
    s32i    a8, a2, 32
    s32i    a6, a2, 36
    s32i    a0, a2, 0
    s32i    a4, a2, 4
    addi    a2, a2, 8
    addi    a3, a3, 24
.Lc4_end4:
    l32i    a4, a1, 4
    addi    a2, a2, 96
    addi    a4, a4, -1
    s32i    a4, a1, 4
    bnez    a4, .Lc4_4
    l32i    a0, a1, 0
    retw
    .size   aac_core4, .-aac_core4

/* void aac_turn_out(int *x, int n, const int *rot, int skip) */

    .align  4
    .literal_position
    .global aac_turn_out
    .type   aac_turn_out, @function
aac_turn_out:
    entry   a1, 32
    s32i    a0, a1, 0
    addx4   a7, a3, a2
    srli    a6, a3, 2
    addi    a3, a7, -8
    slli    a5, a5, 2
    l32i    a8, a4, 0
    l32i    a9, a4, 4
    add     a4, a4, a5
    slli    a10, a9, 1
    sub     a10, a8, a10
    loop    a6, .Lto_end
    l32i    a0, a3, 4
    l32i    a6, a2, 0
    l32i    a7, a2, 4
    neg     a0, a0
    l32i    a11, a3, 0
    add     a12, a6, a7
    mulsh   a12, a9, a12
    l32i    a9, a4, 4
    mulsh   a7, a8, a7
    l32i    a8, a4, 0
    slli    a13, a9, 1
    mulsh   a6, a10, a6
    sub     a10, a8, a13
    add     a13, a11, a0
    mulsh   a13, a9, a13
    sub     a7, a12, a7
    add     a6, a12, a6
    mulsh   a0, a8, a0
    mulsh   a11, a10, a11
    s32i    a7, a3, 4
    s32i    a6, a2, 0
    sub     a0, a13, a0
    add     a6, a13, a11
    s32i    a0, a3, 0
    s32i    a6, a2, 4
    addi    a2, a2, 8
    addi    a3, a3, -8
    add     a4, a4, a5
.Lto_end:
    l32i    a0, a1, 0
    retw
    .size   aac_turn_out, .-aac_turn_out

/* void aac_turn_out_shift(int *x, int n, const int *rot, int skip, int shift): with scaling, limited to 30 bits */

    .align  4
    .literal_position
    .global aac_turn_out_shift
    .type   aac_turn_out_shift, @function
aac_turn_out_shift:
    entry   a1, 32
    s32i    a0, a1, 0
    movi    a12, 1
    ssl     a6
    sll     a12, a12
    movi    a11, 30
    sub     a11, a11, a6
    ssr     a11
    movi    a11, 0x3fffffff
    addx4   a7, a3, a2
    srli    a6, a3, 2
    addi    a3, a7, -8
    slli    a5, a5, 2
    l32i    a8, a4, 0
    l32i    a9, a4, 4
    add     a4, a4, a5
    slli    a10, a9, 1
    sub     a10, a8, a10
    loop    a6, .Lts_end
    l32i    a0, a3, 4
    l32i    a6, a2, 0
    l32i    a7, a2, 4
    neg     a0, a0
    l32i    a13, a3, 0
    mulsh   a14, a8, a7
    l32i    a8, a4, 0
    add     a7, a6, a7
    mulsh   a7, a9, a7
    l32i    a9, a4, 4
    mulsh   a6, a10, a6
    sub     a14, a7, a14
    slli    a15, a9, 1
    sub     a10, a8, a15
    add     a6, a7, a6
    srai    a7, a14, 31
    mull    a15, a14, a12
    sra     a14, a14
    xor     a14, a7, a14
    xor     a7, a7, a11
    movnez  a15, a7, a14
    s32i    a15, a3, 4
    add     a7, a13, a0
    mulsh   a7, a9, a7
    mulsh   a0, a8, a0
    mulsh   a13, a10, a13
    sub     a0, a7, a0
    add     a7, a7, a13
    srai    a13, a6, 31
    mull    a14, a6, a12
    sra     a6, a6
    xor     a6, a13, a6
    xor     a13, a13, a11
    movnez  a14, a13, a6
    srai    a6, a0, 31
    s32i    a14, a2, 0
    mull    a13, a0, a12
    sra     a0, a0
    xor     a0, a6, a0
    xor     a6, a6, a11
    movnez  a13, a6, a0
    srai    a0, a7, 31
    mull    a6, a7, a12
    s32i    a13, a3, 0
    sra     a7, a7
    xor     a13, a0, a11
    xor     a0, a0, a7
    movnez  a6, a13, a0
    s32i    a6, a2, 4
    addi    a2, a2, 8
    addi    a3, a3, -8
    add     a4, a4, a5
.Lts_end:
    l32i    a0, a1, 0
    retw
    .size   aac_turn_out_shift, .-aac_turn_out_shift

/* void aac_window(const aac_window_t *w): count a multiple of 4 */

    .align  4
    .literal_position
    .global aac_window
    .type   aac_window, @function
aac_window:
    entry   a1, 32
    s32i    a0, a1, 0
    l32i    a10, a2, 32             /* channels */
    l32i    a11, a2, 36
    l32i    a3, a2, 4
    l32i    a4, a2, 8
    l32i    a5, a2, 12
    l32i    a6, a2, 16
    l32i    a7, a2, 20
    l32i    a8, a2, 24
    l32i    a9, a2, 28
    l32i    a2, a2, 0
    addi    a3, a3, -12
    addi    a5, a5, -12
    addi    a7, a7, -6
    srli    a11, a11, 2
    beqi    a10, 1, .Lw1
    addi    a7, a7, -6
    beq     a8, a9, .Lw21
    loop    a11, .Lw_end20
    l32i    a0, a2, 0
    l32i    a10, a8, 0
    l32i    a11, a8, 4
    l32i    a12, a4, 0
    mulsh   a10, a10, a0
    mulsh   a0, a11, a0
    l32i    a11, a3, 12
    sub     a10, a12, a10
    l32i    a12, a9, 0
    l32i    a13, a9, 4
    addi    a10, a10, 4
    srai    a10, a10, 3
    clamps  a10, a10, 15
    s16i    a10, a6, 0
    l32i    a10, a5, 12
    l32i    a14, a2, 4
    mulsh   a12, a12, a11
    add     a0, a10, a0
    mulsh   a10, a13, a11
    l32i    a11, a8, 8
    addi    a0, a0, 4
    srai    a0, a0, 3
    mulsh   a11, a11, a14
    s32i    a12, a5, 12
    l32i    a12, a8, 12
    s32i    a10, a4, 0
    clamps  a0, a0, 15
    l32i    a10, a4, 4
    mulsh   a12, a12, a14
    l32i    a13, a3, 8
    sub     a10, a10, a11
    s16i    a0, a7, 12
    l32i    a0, a9, 8
    l32i    a11, a9, 12
    addi    a10, a10, 4
    srai    a10, a10, 3
    clamps  a10, a10, 15
    s16i    a10, a6, 4
    l32i    a10, a5, 8
    l32i    a14, a2, 8
    mulsh   a0, a0, a13
    add     a10, a10, a12
    mulsh   a11, a11, a13
    l32i    a12, a8, 16
    addi    a10, a10, 4
    srai    a10, a10, 3
    mulsh   a12, a12, a14
    s32i    a0, a5, 8
    l32i    a0, a8, 20
    s32i    a11, a4, 4
    clamps  a10, a10, 15
    l32i    a11, a4, 8
    mulsh   a0, a0, a14
    l32i    a13, a3, 4
    sub     a11, a11, a12
    s16i    a10, a7, 8
    l32i    a10, a9, 16
    l32i    a12, a9, 20
    addi    a11, a11, 4
    srai    a11, a11, 3
    clamps  a11, a11, 15
    s16i    a11, a6, 8
    l32i    a11, a5, 4
    l32i    a14, a2, 12
    mulsh   a10, a10, a13
    add     a0, a11, a0
    mulsh   a11, a12, a13
    l32i    a12, a8, 24
    addi    a0, a0, 4
    srai    a0, a0, 3
    mulsh   a12, a12, a14
    s32i    a10, a5, 4
    l32i    a10, a8, 28
    s32i    a11, a4, 8
    clamps  a0, a0, 15
    l32i    a11, a4, 12
    mulsh   a10, a10, a14
    l32i    a13, a3, 0
    sub     a11, a11, a12
    s16i    a0, a7, 4
    l32i    a0, a9, 24
    l32i    a12, a9, 28
    addi    a11, a11, 4
    srai    a11, a11, 3
    clamps  a11, a11, 15
    s16i    a11, a6, 12
    l32i    a11, a5, 0
    mulsh   a0, a0, a13
    mulsh   a12, a12, a13
    add     a10, a11, a10
    addi    a10, a10, 4
    srai    a10, a10, 3
    clamps  a10, a10, 15
    s16i    a10, a7, 0
    s32i    a0, a5, 0
    s32i    a12, a4, 12
    addi    a2, a2, 16
    addi    a3, a3, -16
    addi    a4, a4, 16
    addi    a5, a5, -16
    addi    a6, a6, 16
    addi    a7, a7, -16
    addi    a8, a8, 32
    addi    a9, a9, 32
.Lw_end20:
    l32i    a0, a1, 0
    retw
.Lw21:
    loop    a11, .Lw_end21
    l32i    a0, a2, 0
    l32i    a9, a8, 0
    l32i    a10, a8, 4
    l32i    a11, a4, 0
    mulsh   a12, a9, a0
    mulsh   a0, a10, a0
    sub     a11, a11, a12
    l32i    a12, a3, 12
    addi    a11, a11, 4
    l32i    a13, a5, 12
    srai    a11, a11, 3
    clamps  a11, a11, 15
    add     a0, a13, a0
    l32i    a13, a2, 4
    s16i    a11, a6, 0
    l32i    a11, a8, 8
    addi    a0, a0, 4
    srai    a0, a0, 3
    mulsh   a9, a9, a12
    mulsh   a10, a10, a12
    l32i    a12, a8, 12
    s32i    a9, a5, 12
    mulsh   a9, a11, a13
    s32i    a10, a4, 0
    l32i    a10, a4, 4
    clamps  a0, a0, 15
    s16i    a0, a7, 12
    mulsh   a0, a12, a13
    sub     a9, a10, a9
    l32i    a10, a3, 8
    l32i    a13, a5, 8
    addi    a9, a9, 4
    srai    a9, a9, 3
    add     a0, a13, a0
    l32i    a13, a2, 8
    addi    a0, a0, 4
    clamps  a9, a9, 15
    s16i    a9, a6, 4
    l32i    a9, a8, 16
    srai    a0, a0, 3
    mulsh   a11, a11, a10
    mulsh   a10, a12, a10
    l32i    a12, a8, 20
    s32i    a11, a5, 8
    mulsh   a11, a9, a13
    s32i    a10, a4, 4
    l32i    a10, a4, 8
    clamps  a0, a0, 15
    s16i    a0, a7, 8
    mulsh   a0, a12, a13
    sub     a10, a10, a11
    l32i    a11, a3, 4
    l32i    a13, a5, 4
    addi    a10, a10, 4
    srai    a10, a10, 3
    add     a0, a13, a0
    l32i    a13, a2, 12
    addi    a0, a0, 4
    clamps  a10, a10, 15
    s16i    a10, a6, 8
    l32i    a10, a8, 24
    srai    a0, a0, 3
    mulsh   a9, a9, a11
    mulsh   a11, a12, a11
    l32i    a12, a8, 28
    s32i    a9, a5, 4
    mulsh   a9, a10, a13
    s32i    a11, a4, 8
    l32i    a11, a4, 12
    clamps  a0, a0, 15
    s16i    a0, a7, 4
    mulsh   a0, a12, a13
    sub     a9, a11, a9
    l32i    a11, a3, 0
    l32i    a13, a5, 0
    addi    a9, a9, 4
    srai    a9, a9, 3
    add     a0, a13, a0
    addi    a0, a0, 4
    clamps  a9, a9, 15
    srai    a0, a0, 3
    s16i    a9, a6, 12
    mulsh   a9, a10, a11
    clamps  a0, a0, 15
    mulsh   a10, a12, a11
    s16i    a0, a7, 0
    s32i    a9, a5, 0
    s32i    a10, a4, 12
    addi    a2, a2, 16
    addi    a3, a3, -16
    addi    a4, a4, 16
    addi    a5, a5, -16
    addi    a6, a6, 16
    addi    a7, a7, -16
    addi    a8, a8, 32
.Lw_end21:
    l32i    a0, a1, 0
    retw
.Lw1:
    beq     a8, a9, .Lw11
    loop    a11, .Lw_end10
    l32i    a0, a2, 0
    l32i    a10, a8, 0
    l32i    a11, a8, 4
    l32i    a12, a4, 0
    mulsh   a10, a10, a0
    mulsh   a0, a11, a0
    l32i    a11, a3, 12
    sub     a10, a12, a10
    l32i    a12, a9, 0
    l32i    a13, a9, 4
    addi    a10, a10, 4
    srai    a10, a10, 3
    clamps  a10, a10, 15
    s16i    a10, a6, 0
    l32i    a10, a5, 12
    l32i    a14, a2, 4
    mulsh   a12, a12, a11
    add     a0, a10, a0
    mulsh   a10, a13, a11
    l32i    a11, a8, 8
    addi    a0, a0, 4
    srai    a0, a0, 3
    mulsh   a11, a11, a14
    s32i    a12, a5, 12
    l32i    a12, a8, 12
    s32i    a10, a4, 0
    clamps  a0, a0, 15
    l32i    a10, a4, 4
    mulsh   a12, a12, a14
    l32i    a13, a3, 8
    sub     a10, a10, a11
    s16i    a0, a7, 6
    l32i    a0, a9, 8
    l32i    a11, a9, 12
    addi    a10, a10, 4
    srai    a10, a10, 3
    clamps  a10, a10, 15
    s16i    a10, a6, 2
    l32i    a10, a5, 8
    l32i    a14, a2, 8
    mulsh   a0, a0, a13
    add     a10, a10, a12
    mulsh   a11, a11, a13
    l32i    a12, a8, 16
    addi    a10, a10, 4
    srai    a10, a10, 3
    mulsh   a12, a12, a14
    s32i    a0, a5, 8
    l32i    a0, a8, 20
    s32i    a11, a4, 4
    clamps  a10, a10, 15
    l32i    a11, a4, 8
    mulsh   a0, a0, a14
    l32i    a13, a3, 4
    sub     a11, a11, a12
    s16i    a10, a7, 4
    l32i    a10, a9, 16
    l32i    a12, a9, 20
    addi    a11, a11, 4
    srai    a11, a11, 3
    clamps  a11, a11, 15
    s16i    a11, a6, 4
    l32i    a11, a5, 4
    l32i    a14, a2, 12
    mulsh   a10, a10, a13
    add     a0, a11, a0
    mulsh   a11, a12, a13
    l32i    a12, a8, 24
    addi    a0, a0, 4
    srai    a0, a0, 3
    mulsh   a12, a12, a14
    s32i    a10, a5, 4
    l32i    a10, a8, 28
    s32i    a11, a4, 8
    clamps  a0, a0, 15
    l32i    a11, a4, 12
    mulsh   a10, a10, a14
    l32i    a13, a3, 0
    sub     a11, a11, a12
    s16i    a0, a7, 2
    l32i    a0, a9, 24
    l32i    a12, a9, 28
    addi    a11, a11, 4
    srai    a11, a11, 3
    clamps  a11, a11, 15
    s16i    a11, a6, 6
    l32i    a11, a5, 0
    mulsh   a0, a0, a13
    mulsh   a12, a12, a13
    add     a10, a11, a10
    addi    a10, a10, 4
    srai    a10, a10, 3
    clamps  a10, a10, 15
    s16i    a10, a7, 0
    s32i    a0, a5, 0
    s32i    a12, a4, 12
    addi    a2, a2, 16
    addi    a3, a3, -16
    addi    a4, a4, 16
    addi    a5, a5, -16
    addi    a6, a6, 8
    addi    a7, a7, -8
    addi    a8, a8, 32
    addi    a9, a9, 32
.Lw_end10:
    l32i    a0, a1, 0
    retw
.Lw11:
    loop    a11, .Lw_end11
    l32i    a0, a2, 0
    l32i    a9, a8, 0
    l32i    a10, a8, 4
    l32i    a11, a4, 0
    mulsh   a12, a9, a0
    mulsh   a0, a10, a0
    sub     a11, a11, a12
    l32i    a12, a3, 12
    addi    a11, a11, 4
    l32i    a13, a5, 12
    srai    a11, a11, 3
    clamps  a11, a11, 15
    add     a0, a13, a0
    l32i    a13, a2, 4
    s16i    a11, a6, 0
    l32i    a11, a8, 8
    addi    a0, a0, 4
    srai    a0, a0, 3
    mulsh   a9, a9, a12
    mulsh   a10, a10, a12
    l32i    a12, a8, 12
    s32i    a9, a5, 12
    mulsh   a9, a11, a13
    s32i    a10, a4, 0
    l32i    a10, a4, 4
    clamps  a0, a0, 15
    s16i    a0, a7, 6
    mulsh   a0, a12, a13
    sub     a9, a10, a9
    l32i    a10, a3, 8
    l32i    a13, a5, 8
    addi    a9, a9, 4
    srai    a9, a9, 3
    add     a0, a13, a0
    l32i    a13, a2, 8
    addi    a0, a0, 4
    clamps  a9, a9, 15
    s16i    a9, a6, 2
    l32i    a9, a8, 16
    srai    a0, a0, 3
    mulsh   a11, a11, a10
    mulsh   a10, a12, a10
    l32i    a12, a8, 20
    s32i    a11, a5, 8
    mulsh   a11, a9, a13
    s32i    a10, a4, 4
    l32i    a10, a4, 8
    clamps  a0, a0, 15
    s16i    a0, a7, 4
    mulsh   a0, a12, a13
    sub     a10, a10, a11
    l32i    a11, a3, 4
    l32i    a13, a5, 4
    addi    a10, a10, 4
    srai    a10, a10, 3
    add     a0, a13, a0
    l32i    a13, a2, 12
    addi    a0, a0, 4
    clamps  a10, a10, 15
    s16i    a10, a6, 4
    l32i    a10, a8, 24
    srai    a0, a0, 3
    mulsh   a9, a9, a11
    mulsh   a11, a12, a11
    l32i    a12, a8, 28
    s32i    a9, a5, 4
    mulsh   a9, a10, a13
    s32i    a11, a4, 8
    l32i    a11, a4, 12
    clamps  a0, a0, 15
    s16i    a0, a7, 2
    mulsh   a0, a12, a13
    sub     a9, a11, a9
    l32i    a11, a3, 0
    l32i    a13, a5, 0
    addi    a9, a9, 4
    srai    a9, a9, 3
    add     a0, a13, a0
    addi    a0, a0, 4
    clamps  a9, a9, 15
    srai    a0, a0, 3
    s16i    a9, a6, 6
    mulsh   a9, a10, a11
    clamps  a0, a0, 15
    mulsh   a10, a12, a11
    s16i    a0, a7, 0
    s32i    a9, a5, 0
    s32i    a10, a4, 12
    addi    a2, a2, 16
    addi    a3, a3, -16
    addi    a4, a4, 16
    addi    a5, a5, -16
    addi    a6, a6, 8
    addi    a7, a7, -8
    addi    a8, a8, 32
.Lw_end11:
    l32i    a0, a1, 0
    retw
    .size   aac_window, .-aac_window
#endif
