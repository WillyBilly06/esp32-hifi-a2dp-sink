"""Generates the LX6 assembly of the LHDC V5 inverse transform (N = 480, 960, 1920) from its list of float operations.
usage: gen_lhdc_fft.py <out.S> [tries]"""
import sys
from pathlib import Path
sys.path.insert(0, str(Path(__file__).parent))
from concurrent.futures import ProcessPoolExecutor
from xgen import K, schedule, emit
rep = []

def br(i, b): return int(format(i, f'0{b}b')[::-1], 2)

# How GCC fuses the source: a*b - c*d -> msub(a*b, c, d); a*b + c*d -> madd(c*d, a, b) (the first product is fused).
def cmul(k, ar, ai, wr, wi):      # re = ar*wr - ai*wi ; im = ar*wi + ai*wr
    return k.msub(k.mul(ar, wr), ai, wi), k.madd(k.mul(ai, wr), ar, wi)
def cmul_w(k, br_, bi_, wr, wi):  # tr = wr*br - wi*bi ; ti = wr*bi + wi*br
    return k.msub(k.mul(wr, br_), wi, bi_), k.madd(k.mul(wi, br_), wr, bi_)
def bf(k, u, t): return (k.add(u[0], t[0]), k.add(u[1], t[1])), (k.sub(u[0], t[0]), k.sub(u[1], t[1]))

# constants block (pointer CP): 0.5, D3_S, D5_C1, D5_S1, -D5_C2, D5_S2, then TW35 rows 1 and 2 for n2 = 1..4 as (r, i)
def dft15_a(k, g, cp, tmp, n2s):
    c = lambda i: k.ld(cp, 4 * i, True)
    for n2 in n2s:
        G = [(k.ld(g, 8 * (5 * j + n2)), k.ld(g, 8 * (5 * j + n2) + 4)) for j in range(3)]
        sr, si = k.add(G[1][0], G[2][0]), k.add(G[1][1], G[2][1]); dr, di = k.sub(G[1][0], G[2][0]), k.sub(G[1][1], G[2][1])
        b0r, b0i = k.add(G[0][0], sr), k.add(G[0][1], si)
        ur, ui = k.msub(G[0][0], c(0), sr), k.msub(G[0][1], c(0), si); ur2, ui2 = k.copy(ur), k.copy(ui)
        a1r, a1i = k.madd(ur, c(1), di), k.msub(ui, c(1), dr); a2r, a2i = k.msub(ur2, c(1), di), k.madd(ui2, c(1), dr)
        k.st(b0r, tmp, 8 * n2); k.st(b0i, tmp, 8 * n2 + 4)
        for row, ar, ai in ((1, a1r, a1i), (2, a2r, a2i)):
            if n2:
                o = 4 * (6 + 2 * (4 * (row - 1) + n2 - 1)); ar, ai = cmul(k, ar, ai, k.ld(cp, o), k.ld(cp, o + 4))
            k.st(ar, tmp, 8 * (5 * row + n2)); k.st(ai, tmp, 8 * (5 * row + n2) + 4)

def dft15_b(k, cp, tmp, k1, x):
    c = lambda i: k.ld(cp, 4 * i, True)
    b = [(k.ld(tmp, 8 * (5 * k1 + j)), k.ld(tmp, 8 * (5 * k1 + j) + 4)) for j in range(5)]
    t1 = [k.add(b[1][i], b[4][i]) for i in (0, 1)]; t2 = [k.add(b[2][i], b[3][i]) for i in (0, 1)]
    t3 = [k.sub(b[1][i], b[4][i]) for i in (0, 1)]; t4 = [k.sub(b[2][i], b[3][i]) for i in (0, 1)]
    x0 = [k.add(k.add(b[0][i], t1[i]), t2[i]) for i in (0, 1)]
    m1 = [k.msub(k.madd(k.copy(b[0][i]), c(2), t1[i]), c(4), t2[i]) for i in (0, 1)]
    m2 = [k.madd(k.msub(b[0][i], c(4), t1[i]), c(2), t2[i]) for i in (0, 1)]
    p1 = [k.madd(k.mul(c(5), t4[i]), c(3), t3[i]) for i in (0, 1)]; p2 = [k.msub(k.mul(c(5), t3[i]), c(3), t4[i]) for i in (0, 1)]
    out = [x0, (k.add(m1[0], p1[1]), k.sub(m1[1], p1[0])), (k.add(m2[0], p2[1]), k.sub(m2[1], p2[0])),
           (k.sub(m2[0], p2[1]), k.add(m2[1], p2[0])), (k.sub(m1[0], p1[1]), k.add(m1[1], p1[0]))]
    for (re, im), (p, o) in zip(out, x): k.st(re, p, o); k.st(im, p, o + 4)

def pre4(k, idx, dst, off):
    """pre-twiddle of 4 inputs (bit-reversed order) and the first two radix-2 stages"""
    z = []
    for (pa, oa), (pd, od), (pr, orr) in idx:
        r0, i0, rr, ri = k.ld(pa, oa), k.ld(pd, od), k.ld(pr, orr), k.ld(pr, orr + 4); z.append(cmul(k, r0, i0, rr, ri))
    a0, a1 = bf(k, z[0], z[1]); a2, a3 = bf(k, z[2], z[3]); x0, x2 = bf(k, a0, a2)
    x1 = (k.add(a1[0], a3[1]), k.sub(a1[1], a3[0])); x3 = (k.sub(a1[0], a3[1]), k.add(a1[1], a3[0]))
    for j, (r, i) in enumerate((x0, x1, x2, x3)): k.st(r, dst, off + 8 * j); k.st(i, dst, off + 8 * j + 4)

def stage34(k, j, src, wp, wstep, sink):
    """radix-2 stages with m = 8 and m = 16 on one 16-point block, elements j, j+4, j+8, j+12; wstep = table step of W16"""
    x = [(k.ld(src, 8 * (j + 4 * q)), k.ld(src, 8 * (j + 4 * q) + 4)) for q in range(4)]
    w = lambda t: (k.ld(wp, 8 * t * wstep), k.ld(wp, 8 * t * wstep + 4))
    if j: tw = w(2 * j); t1, t3 = cmul_w(k, *x[1], *tw), cmul_w(k, *x[3], *tw)
    else: t1, t3 = x[1], x[3]
    a0, a1 = bf(k, x[0], t1); a2, a3 = bf(k, x[2], t3)
    y0, y2 = bf(k, a0, cmul_w(k, *a2, *w(j)) if j else a2); y1, y3 = bf(k, a1, cmul_w(k, *a3, *w(j + 4)))
    for q, y in ((0, y0), (1, y1), (2, y2), (3, y3)): sink(k, j + 4 * q, y)

def jobs():
    J = {}
    # 32-point first stage: pointers A0..A3 (rising input), D0..D3 (falling input), R0..R3 (rotation)
    for g in range(8):
        k = K(); o = 120 * br(g, 3); od = 840 - o
        pre4(k, [((f'A{h}', o), (f'D{h}', od), (f'R{h}', o)) for h in (0, 2, 1, 3)], 'a1', 32 + 32 * g); J[f'p32_{g}'] = k
    for j in range(4):
        k = K(); stage34(k, j, 'P', 'W', 2, lambda k, i, y: (k.st(y[0], 'P', 8 * i), k.st(y[1], 'P', 8 * i + 4))); J[f's34_{j}'] = k
    for q in range(8):
        k = K()
        for j in (2 * q, 2 * q + 1):
            u = (k.ld('a1', 32 + 8 * j), k.ld('a1', 36 + 8 * j)); b = (k.ld('a1', 160 + 8 * j), k.ld('a1', 164 + 8 * j))
            y = bf(k, u, cmul_w(k, *b, k.ld('W', 8 * j), k.ld('W', 8 * j + 4)) if j else b)
            for k1, v in ((j, y[0]), (j + 16, y[1])):
                r, i = cmul(k, *v, k.ld('T', 8 * k1), k.ld('T', 8 * k1 + 4)); p, o = f'G{k1 >> 3}', 120 * (k1 & 7); k.st(r, p, o); k.st(i, p, o + 4)
        J[f's5_{q}'] = k
    # 16-point: pointers A0/A1 (+0, +960 bytes) hold h = 0,1 / 2,3
    for g in range(4):
        k = K(); f = lambda h: 120 * br(g, 2) + 480 * (h & 1); fd = lambda h: (360 - 120 * br(g, 2)) + 480 * (1 - (h & 1))
        pre4(k, [((f'A{h >> 1}', f(h)), (f'D{h >> 1}', fd(h)), (f'R{h >> 1}', f(h))) for h in (0, 2, 1, 3)], 'a1', 32 + 32 * g); J[f'p16_{g}'] = k
    def sink16(k, i, y): r, im = cmul(k, *y, k.ld('T', 8 * i), k.ld('T', 8 * i + 4)); p, o = f'G{i >> 3}', 120 * (i & 7); k.st(r, p, o); k.st(im, p, o + 4)
    for j in range(4): k = K(); stage34(k, j, 'a1x', 'W', 1, sink16); J[f's34g_{j}'] = k
    # 8-point: one pointer each
    for g in range(2):
        k = K(); f = lambda i: 120 * i
        pre4(k, [(('A0', f(i)), ('D0', 840 - f(i)), ('R0', f(i))) for i in (g, g + 4, g + 2, g + 6)], 'a1', 32 + 32 * g); J[f'p8_{g}'] = k
    for j in range(4):
        k = K(); u = (k.ld('a1', 32 + 8 * j), k.ld('a1', 36 + 8 * j)); b = (k.ld('a1', 64 + 8 * j), k.ld('a1', 68 + 8 * j))
        if j == 0: y0, y1 = bf(k, u, b)
        elif j == 2: y0, y1 = (k.add(u[0], b[1]), k.sub(u[1], b[0])), (k.sub(u[0], b[1]), k.add(u[1], b[0]))
        else:
            c = k.ld('W', 0); s, d = k.add(b[0], b[1]), k.sub(b[1], b[0]); r2, i2 = k.copy(u[0]), k.copy(u[1])
            if j == 1: y0, y1 = (k.madd(u[0], c, s), k.madd(u[1], c, d)), (k.msub(r2, c, s), k.msub(i2, c, d))
            else: y0, y1 = (k.madd(u[0], c, d), k.msub(u[1], c, s)), (k.msub(r2, c, d), k.madd(i2, c, s))
        for k1, v in ((j, y0), (j + 4, y1)):
            r, i = cmul(k, *v, k.ld('T', 8 * k1), k.ld('T', 8 * k1 + 4)); k.st(r, 'G0', 120 * k1); k.st(i, 'G0', 120 * k1 + 4)
        J[f's8_{j}'] = k
    # 15-point DFTs: X stride = 8*N1 bytes; X pointers X0..X3 cover k2 in steps that keep offsets below 1024
    for tag, n2s in (('a', (0, 1)), ('b', (2, 3)), ('c', (4,))): k = K(); dft15_a(k, 'G', 'C', 'a1t', n2s); J[f'd15_{tag}'] = k
    for n1, per in ((32, 4), (16, 8), (8, 16)):
        for k1 in range(3):
            k = K(); dft15_b(k, 'C', 'a1t', k1, [(f'X{(k1 + 3 * q) // per}', 8 * n1 * ((k1 + 3 * q) % per)) for q in range(5)]); J[f'd5_{n1}_{k1}'] = k
    # rotation + window + overlap-add, two sample pairs per block. XU/XL: spectrum rising/falling, RU/RL: rotation, PL/PH: output
    # rising/falling, OL/OH: overlap rising/falling, WA/WB: window ramp rising/falling. f15 = 1/M.
    for zone in (1, 2):
        k = K(); inv = k.reg('f15')
        for q in (0, 1):
            xu, xl, ru, rl = [(k.ld(p, o), k.ld(p, o + 4)) for p, o in (('XU', 8 * q), ('XL', 8 - 8 * q), ('RU', 8 * q), ('RL', 8 - 8 * q))]
            u, l = cmul(k, *xu, *ru), cmul(k, *xl, *rl); reu, imu, rel, iml = [k.mul(v, inv) for v in (*u, *l)]
            n0, n1, m0, m1 = 8 * q, 8 * q + 4, 12 - 8 * q, 8 - 8 * q   # n, n+1 rising ; m = mirror of n, mirror of n+1
            if zone == 1:
                k.st(k.ld('OL', n0), 'PL', n0); k.st(k.ld('OL', n1), 'PL', n1); k.st(k.neg(reu), 'PH', m0); k.st(iml, 'PH', m1)
                k.st(imu, 'OL', n0); k.st(k.neg(rel), 'OL', n1)
            else:
                a, a1, b, b1 = k.ld('WA', n0), k.ld('WA', n1), k.ld('WB', m0), k.ld('WB', m1)
                k.st(k.madd(k.ld('OL', n0), reu, a), 'PL', n0); k.st(k.msub(k.ld('OL', n1), iml, a1), 'PL', n1)
                k.st(k.msub(k.ld('OH', m0), reu, b), 'PH', m0); k.st(k.madd(k.ld('OH', m1), iml, b1), 'PH', m1)
                k.st(k.mul(imu, b), 'OL', n0); k.st(k.neg(k.mul(rel, b1)), 'OL', n1); k.st(k.mul(imu, a), 'OH', m0); k.st(k.neg(k.mul(rel, a1)), 'OH', m1)
        J[f'ola{zone}'] = k
    return J

def work(a):
    name, k, tries = a; ola = name.startswith('ola'); c, o = schedule(k, 15 if ola else 16, tries * (40 if ola else 1), seed=7); return name, len(k.ops) - ola, c, emit(k, o, 14 if ola else 15)

def main():
    tries = int(sys.argv[2]) if len(sys.argv) > 2 else 200; J = jobs(); R = {}
    with ProcessPoolExecutor(12) as ex:
        for name, n, c, lines in ex.map(work, [(n, k, tries) for n, k in J.items()]): R[name] = (n, c, lines)
    for p in ('p32', 's34_', 's5', 'p16', 's34g', 'p8', 's8', 'd15', 'd5_32', 'd5_16', 'd5_8', 'ola1', 'ola2'):
        s = [R[n] for n in R if n.startswith(p)]; print(f'{p:6s} {len(s)} blocks {sum(x[0] for x in s):4d} instructions {sum(x[1] for x in s):4d} cycles')
    c = {n: v[1] for n, v in R.items()}; S = lambda p: sum(v for n, v in c.items() if n.startswith(p))
    print('N=1920 transform about', 15 * (S('p32') + 2 * S('s34_') + S('s5') + 30) + 32 * (S('d15') + S('d5_32') + 12), 'cycles')
    print('N= 960 transform about', 15 * (S('p16') + S('s34g') + 25) + 16 * (S('d15') + S('d5_16') + 12), 'cycles')
    print('N= 480 transform about', 15 * (S('p8') + S('s8') + 15) + 8 * (S('d15') + S('d5_8') + 12), 'cycles')
    if len(sys.argv) > 1: open(sys.argv[1], 'w', newline='\n').write(asm({n: v[2] for n, v in R.items()}))
    return R

def asm(R):
    out = []; w = out.append
    def body(names, m):
        for n in names:
            for l in R[n]:
                op, args = l.split(' ', 1); a = [x.strip() for x in args.split(',')]
                if op in ('lsi', 'ssi'):
                    p = m[a[1]]; off = int(a[2])
                    if isinstance(p, tuple): off += p[1]; p = p[0]
                    a[1] = p; a[2] = str(off); assert 0 <= off <= 1020
                w(f'    {op:8s}{", ".join(a)}')
    def func(name, args, frame): w(f'\n    .align  4\n    .global {name}\n    .type   {name}, @function\n{name}:  /* {args} */\n    entry   a1, {frame}')
    def end(name): w(f'    retw\n    .size   {name}, .-{name}')
    w('/* LHDC V5 inverse transform for the Xtensa LX6 (ESP32): N/4-point complex FFT (N1 x 15) with the pre-rotation folded into its first')
    w(' * stage, and the post-rotation folded into window + overlap-add. Same float operations, in the same fused form, as the C version in')
    w(' * lhdc_kernels.c; only their order is scheduled for the pipeline. Generated: do not edit by hand.')
    w(' * Table layout (float pairs): rotation, four-step twiddles [15][N1], small twiddles; constants: see lhdc_fft_consts. */')
    w('#if defined(__XTENSA__)\n    .text\n    .literal_position')
    for n1 in (32, 16, 8):
        M = 30 * n1; name = f'lhdc_fft_first_{n1}'; fr = 32 + 8 * n1 + 16
        func(name, 'const float *in, float *G, const float *rot, const float *tw, const float *w', fr)
        w(f'    movi    a8, {4 * (M - 1) - (840 if n1 != 16 else 840)}\n    add     a8, a2, a8            /* falling input, lowest address of the first pointer */')
        w('    s32i    a4, a1, 0\n    s32i    a5, a1, 4\n    s32i    a6, a1, 8\n    s32i    a3, a1, 12\n    movi    a15, 15'); w('1:')
        w('    s32i    a2, a1, 16\n    s32i    a8, a1, 20')
        if n1 == 32:
            w('    movi    a14, 960\n    mov     a6, a8\n    l32i    a10, a1, 0\n    add     a3, a2, a14\n    add     a4, a3, a14\n    add     a5, a4, a14')
            w('    sub     a7, a6, a14\n    sub     a8, a7, a14\n    sub     a9, a8, a14\n    add     a11, a10, a14\n    add     a12, a11, a14\n    add     a13, a12, a14')
            m = {'a1': 'a1', **{f'A{h}': f'a{2 + h}' for h in range(4)}, **{f'D{h}': f'a{6 + h}' for h in range(4)}, **{f'R{h}': f'a{10 + h}' for h in range(4)}}
            body([f'p32_{g}' for g in range(8)], m)
            w('    l32i    a6, a1, 8\n    addi    a8, a1, 32\n    movi    a9, 2'); w('2:'); body([f's34_{j}' for j in range(4)], {'P': 'a8', 'W': 'a6'})
            w('    addi    a9, a9, -1\n    addmi   a8, a8, 256\n    addi    a8, a8, -128\n    bnez    a9, 2b')
            w('    l32i    a2, a1, 12\n    l32i    a7, a1, 4\n    movi    a14, 960\n    add     a3, a2, a14\n    add     a4, a3, a14\n    add     a5, a4, a14')
            body([f's5_{q}' for q in range(8)], {'a1': 'a1', 'W': 'a6', 'T': 'a7', **{f'G{h}': f'a{2 + h}' for h in range(4)}})
        elif n1 == 16:
            # A/R pointers: +0 and +960 bytes; falling pointers: lowest address of h = 1 and h = 3
            w('    movi    a14, 960\n    mov     a6, a8\n    l32i    a10, a1, 0\n    add     a3, a2, a14\n    sub     a7, a6, a14\n    add     a11, a10, a14')
            body([f'p16_{g}' for g in range(4)], {'a1': 'a1', 'A0': 'a2', 'A1': 'a3', 'D0': 'a6', 'D1': 'a7', 'R0': 'a10', 'R1': 'a11'})
            w('    l32i    a6, a1, 8\n    l32i    a2, a1, 12\n    l32i    a7, a1, 4\n    movi    a14, 960\n    add     a3, a2, a14')
            body([f's34g_{j}' for j in range(4)], {'a1x': ('a1', 32), 'W': 'a6', 'T': 'a7', 'G0': 'a2', 'G1': 'a3'})
        else:
            w('    mov     a6, a8\n    l32i    a10, a1, 0'); body(['p8_0', 'p8_1'], {'a1': 'a1', 'A0': 'a2', 'D0': 'a6', 'R0': 'a10'})
            w('    l32i    a6, a1, 8\n    l32i    a2, a1, 12\n    l32i    a7, a1, 4'); body([f's8_{j}' for j in range(4)], {'a1': 'a1', 'W': 'a6', 'T': 'a7', 'G0': 'a2'})
        w(f'    addi    a2, a2, 8\n    s32i    a2, a1, 12\n    addmi   a7, a7, {256 if n1 == 32 else 0}' if n1 == 32 else f'    addi    a2, a2, 8\n    s32i    a2, a1, 12\n    ' + (f'addi    a7, a7, {8 * n1 // 2}\n    addi    a7, a7, {8 * n1 // 2}'))
        w('    s32i    a7, a1, 4\n    l32i    a10, a1, 0\n    l32i    a2, a1, 16\n    l32i    a8, a1, 20\n    addi    a15, a15, -1\n    addi    a10, a10, 8\n    s32i    a10, a1, 0\n    addi    a2, a2, 8\n    addi    a8, a8, -8\n    beqz    a15, 3f\n    j       1b\n3:')
        end(name)
        name = f'lhdc_fft_second_{n1}'; func(name, 'const float *G, float *X, const float *consts', 128 + 16); np_ = {32: 4, 16: 2, 8: 1}[n1]
        for i in range(1, np_): w(f'    addmi   a{4 + i}, a{4 + i - 1 if i > 1 else 3}, 1024')
        w(f'    movi    a15, {n1}'); w('1:'); xm = {'X0': 'a3', **{f'X{i}': f'a{4 + i}' for i in range(1, np_)}}
        body(['d15_a', 'd15_b', 'd15_c'], {'G': 'a2', 'C': 'a4', 'a1t': 'a1'}); body([f'd5_{n1}_{r}' for r in range(3)], {'C': 'a4', 'a1t': 'a1', **xm})
        w('    addi    a2, a2, 120\n    addi    a15, a15, -1'); [w(f'    addi    {r}, {r}, 8') for r in xm.values()]; w('    beqz    a15, 3f\n    j       1b\n3:'); end(name)
    name = 'lhdc_ola'; func(name, 'const float *X, const float *rot, const float *ramp, float *overlap, float *pcm, const lhdc_ola_dim_t *d', 32)
    w('    /* d: {8*(P/2), 1/M, blocks of zone 1, blocks of zone 2, 4*(2P)-16, 4*(z+t)-16, 4*t-16} */')
    w('    l32i    a8, a7, 0\n    lsi     f15, a7, 4\n    l32i    a14, a7, 8\n    l32i    a10, a7, 16\n    l32i    a13, a7, 20\n    l32i    a15, a7, 24')
    w('    add     a9, a2, a8            /* X rising from P/2 */\n    addi    a2, a9, -16           /* X falling from P/2 - 1 */\n    add     a11, a3, a8\n    addi    a3, a11, -16')
    w('    add     a10, a6, a10          /* pcm falling */\n    add     a13, a5, a13          /* overlap falling */\n    add     a15, a4, a15          /* ramp falling */\n    l32i    a12, a7, 12')
    mp = {'XU': 'a9', 'XL': 'a2', 'RU': 'a11', 'RL': 'a3', 'PL': 'a6', 'PH': 'a10', 'OL': 'a5', 'OH': 'a13', 'WA': 'a4', 'WB': 'a15'}
    step = {'XU': 16, 'XL': -16, 'RU': 16, 'RL': -16, 'PL': 16, 'PH': -16, 'OL': 16, 'OH': -16, 'WA': 16, 'WB': -16}
    for z, cnt in ((1, 'a14'), (2, 'a12')):
        w(f'    loopnez {cnt}, 9f' if z == 1 else f'{z}:'); body([f'ola{z}'], mp); w(f'    addi    {cnt}, {cnt}, -1') if z == 2 else None
        for p in ('XU', 'XL', 'RU', 'RL', 'PL', 'PH', 'OL') + (('OH', 'WA', 'WB') if z == 2 else ()): w(f'    addi    {mp[p]}, {mp[p]}, {step[p]}')
        w(f'    bnez    {cnt}, {z}b' if z == 2 else '9:')
    end(name)
    w('#endif'); return '\n'.join(out) + '\n'
if __name__ == '__main__': main()
