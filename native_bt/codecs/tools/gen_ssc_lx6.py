"""Writes the LX6 assembly of the SSC synthesis (codecs/ssc/decoder/ssc_synth_lx6.S) and its constant tables (ssc_synth_tables.c).
usage: gen_ssc_lx6.py <out synthesis.S> <out synthesis tables.c> <out bands.S>

Products are fused exactly where the C compiler fused them in the original decoder (first product of a complex multiplication rounded, the
second one fused), so the output is bit-identical."""
import math, struct, sys
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path
sys.path.insert(0, str(Path(__file__).parent))
from igen import Kernel, schedule

class F(Kernel):
    def __init__(s): super().__init__(); s.seen = {}
    def op(s, text, *src, bank='f', **kw): return super().op(text, *src, bank=bank if text else '', **kw)
    def ld(s, p, o, share=False, want=None):
        assert 0 <= o <= 1020, (p, o)
        if share and (p, o) in s.seen: return s.seen[p, o]
        v = s.op(f'lsi {{d}}, {p}, {o}', lat=1, mem=((p, o), 'r'), want=want); s.seen[p, o] = v; return v
    def st(s, v, p, o): assert 0 <= o <= 1020, (p, o); return s.op(f'ssi {{0}}, {p}, {o}', v, dst=False, mem=((p, o), 'w'))
    def add(s, a, b): return s.op('add.s {d}, {0}, {1}', a, b, lat=4)
    def sub(s, a, b): return s.op('sub.s {d}, {0}, {1}', a, b, lat=4)
    def mul(s, a, b): return s.op('mul.s {d}, {0}, {1}', a, b, lat=4)
    def neg(s, a): return s.op('neg.s {d}, {0}', a, lat=4)
    def cp(s, a): return s.op('mov.s {d}, {0}', a, lat=4)
    def madd(s, c, a, b): return s.op('madd.s {d}, {1}, {2}', c, a, b, lat=4, tied=0)
    def msub(s, c, a, b): return s.op('msub.s {d}, {1}, {2}', c, a, b, lat=4, tied=0)
    def cmul(s, a, w): return s.msub(s.mul(a[0], w[0]), a[1], w[1]), s.madd(s.mul(a[1], w[0]), a[0], w[1])
    def c(s, p, o, share=False): return s.ld(p, o, share), s.ld(p, o + 4, share)
    def cst(s, v, p, o): s.st(v[0], p, o); s.st(v[1], p, o + 4)

def radix3(k, f0, s1, s2, half, e):
    s3 = [k.add(s1[i], s2[i]) for i in (0, 1)]; d = [k.sub(s1[i], s2[i]) for i in (0, 1)]
    y0 = tuple(k.add(f0[i], s3[i]) for i in (0, 1)); t = [k.msub(f0[i], half, s3[i]) for i in (0, 1)]; u = [k.cp(x) for x in t]
    return y0, (k.msub(t[0], d[1], e), k.madd(t[1], d[0], e)), (k.madd(u[0], d[1], e), k.msub(u[1], d[0], e))
def radix4(k, f0, s0, s1, s2, minus=False):            # minus: s2 is given with the wrong sign
    p, m = [tuple(g(f0[i], s1[i]) for i in (0, 1)) for g in (k.add, k.sub)]; s3, s4 = [tuple(g(s0[i], s2[i]) for i in (0, 1)) for g in ((k.sub, k.add) if minus else (k.add, k.sub))]
    return (k.add(p[0], s3[0]), k.add(p[1], s3[1])), (k.add(m[0], s4[1]), k.sub(m[1], s4[0])), (k.sub(p[0], s3[0]), k.sub(p[1], s3[1])), (k.sub(m[0], s4[1]), k.add(m[1], s4[0]))

def jobs():
    J = {}
    # first pass: rotation of 9 inputs, two radix-3 stages. U rising / D falling input lines, 384 bytes apart; P rotations in reading order
    k = F(); H, E = k.live('f14', True), k.live('f15', True)
    for a in range(3):
        z = []
        for b in range(3):
            j = a + 3 * b; re = k.ld(f'U{j // 3}', 384 * (j % 3)); im = k.ld(f'D{j // 3}', 768 - 384 * (j % 3)); z.append(k.cmul((re, im), k.c('P', 8 * (3 * a + b))))
        for q, y in enumerate(radix3(k, *z, H, E)): k.cst(y, 'W', 8 * (3 * a + q))
    J['nine_a'] = k
    k = F(); H, E = k.live('f14', True), k.live('f15', True)
    for a in range(3):
        f = [k.c('W', 8 * (a + 3 * q)) for q in range(3)]
        if a: f[1] = k.cmul(f[1], k.c('C', 8 * a, True)); f[2] = k.cmul(f[2], k.c('C', 16 * a, True))     # C: -, w48, w96, -, w192
        for q, y in enumerate(radix3(k, *f, H, E)): k.cst(y, 'W', 8 * (a + 3 * q))
    J['nine_b'] = k
    # second pass, long: radix 3 and radix 4 on 12 values, 72 bytes apart
    k = F(); H, E = k.live('f14', True), k.live('f15', True)
    for q in range(4):
        f = [k.c('W', 72 * (3 * q + j)) for j in range(3)]; y = radix3(k, f[0], k.cmul(f[1], k.c('P', 0)), k.cmul(f[2], k.c('P', 8)), H, E)
        for j in range(3): k.cst(y[j], 'W', 72 * (3 * q + j))
    J['twelve_a'] = k
    k = F()
    for j in range(3):
        f = [k.c('W', 72 * (3 * q + j)) for q in range(4)]; w = [k.c('P', 16 + 8 * (3 * j + i)) for i in range(3)]
        for q, y in enumerate(radix4(k, f[0], k.cmul(f[1], w[0]), k.cmul(f[2], w[1]), k.cmul(f[3], w[2]))): k.cst(y, 'W', 72 * (3 * q + j))
    J['twelve_b'] = k
    # second pass, short: radix 3 and radix 2 on 6 values, then the last rotation
    k = F(); H, E = k.live('f14', True), k.live('f15', True); g = []
    for q in range(2):
        f = [k.c('W', 72 * (3 * q + j)) for j in range(3)]; g.append(radix3(k, f[0], k.cmul(f[1], k.c('P', 0)), k.cmul(f[2], k.c('P', 8)), H, E))
        for j in range(3): k.cst(g[q][j], 'W', 72 * (3 * q + j))
    J['six_a'] = k
    k = F()
    for j in range(3):
        a, b = k.c('W', 72 * j), k.cmul(k.c('W', 72 * (3 + j)), k.c('P', 16 + 24 * j))
        for q, y in enumerate(((k.add(a[0], b[0]), k.add(a[1], b[1])), (k.sub(a[0], b[0]), k.sub(a[1], b[1])))): k.cst(k.cmul(y, k.c('P', 24 + 24 * j + 8 * q)), 'W', 72 * (3 * q + j))
    J['six_b'] = k
    # third pass, long: radix 4, last rotation, output: value K goes to PU + 8 K and, negated, to PD - 8 K. V: work + 1728 bytes.
    # P / Q: last rotation, quarters 0, 1 / 2, 3. A, B, C: rotations of the inputs from the same table, turned by qb, qc quarters
    def turned(k, a, w, q):
        c, s = w
        if q == 1: return k.madd(k.mul(a[0], s), a[1], c), k.msub(k.mul(a[1], s), a[0], c)
        return k.cmul(a, w)                                 # q == 2: the caller changes the sign
    for qb, qc in ((0, 0), (0, 1), (1, 1), (1, 2)):
        k = F(); f = [k.c('W', 0), k.c('W', 864), k.c('V', 0), k.c('V', 864)]
        s0, s1, s2 = k.cmul(f[1], k.c('A', 0)), turned(k, f[2], k.c('B', 0), qb), turned(k, f[3], k.c('C', 0), qc)
        for q, y in enumerate(radix4(k, f[0], s0, s1, s2, qc == 2)):
            r, i = k.cmul(y, k.c('PPQQ'[q], 864 * (q & 1))); up, dn = [('U0', 'D0'), ('U1', 'D1'), ('U1', 'D1'), ('U3', 'D3')][q]
            k.st(i, up, 864 if q == 2 else 0); k.st(k.neg(r), dn, 864 if q == 1 else 0)
        J[f'out{qb}{qc}'] = k
    # short block, output order: K rising from 0 (W) and 27 (V) to frame rising (U) / falling (D) and tail rising (T) / falling (S)
    k = F()
    for i in range(3):
        r, m = k.c('W', 8 * i); r2, m2 = k.c('V', 8 * i); k.st(k.neg(r), 'S', 16 - 8 * i); k.st(m, 'U', 8 * i); k.st(k.neg(r2), 'D', 16 - 8 * i); k.st(m2, 'T', 8 * i)
    J['short'] = k
    # overlap: two values of the head, two of the tail. V rising / Z falling frame, O / Q overlap, A / B window, E tail source
    k = F()
    for i in (0, 1):
        v, a, b = k.ld('Z', 4 - 4 * i), k.ld('A', 4 * i), k.ld('B', 4 - 4 * i)
        k.st(k.sub(k.ld('O', 4 * i), k.mul(v, a)), 'V', 4 * i); k.st(k.add(k.mul(v, b), k.ld('Q', 4 - 4 * i)), 'Z', 4 - 4 * i)
        e = k.ld('E', 4 * i); k.st(k.mul(e, b), 'O', 4 * i); k.st(k.mul(e, a), 'Q', 4 - 4 * i)
    J['overlap'] = k
    # comb filter, steady part, eight values; the last four past values stay in registers
    k = F(); g = [k.live(f'f{13 + i}', True) for i in range(3)]; x = [k.live(f'f{9 + i}') for i in range(4)]
    for i in range(8): x.append(k.ld('X', 4 * i, want=f'f{5 + i}' if i >= 4 else None))
    for i in range(8):
        y = k.madd(k.ld('Y', 4 * i), g[0], x[i + 2]); y = k.madd(y, g[1], k.add(x[i + 3], x[i + 1])); k.st(k.madd(y, g[2], k.add(x[i + 4], x[i])), 'Y', 4 * i)
    J['comb'] = k
    # comb filter, cross-fade; G: gains, S / X: old / new past values
    k = F(); one = k.live('f15', True)
    for i in range(2):
        w = k.ld('A', 4 * i); f = k.mul(w, w); r = k.sub(one, f); s = [k.ld('S', 4 * (i + j), True) for j in range(5)]; x = [k.ld('X', 4 * (i + j), True) for j in range(5)]
        y = k.madd(k.ld('Y', 4 * i), k.mul(k.ld('G', 0, True), r), s[2]); y = k.madd(y, k.mul(k.ld('G', 4, True), r), k.add(s[3], s[1])); y = k.madd(y, k.mul(k.ld('G', 8, True), r), k.add(s[4], s[0]))
        y = k.madd(y, k.mul(k.ld('G', 12, True), f), x[2]); y = k.madd(y, k.mul(k.ld('G', 16, True), f), k.add(x[3], x[1])); k.st(k.madd(y, k.mul(k.ld('G', 20, True), f), k.add(x[4], x[0])), 'Y', 4 * i)
    J['cross'] = k
    k = F(); g = k.live('f15', True)
    for i in range(8): k.st(k.mul(k.ld('X', 4 * i), g), 'X', 4 * i)
    J['gain'] = k
    return J

def band_jobs():
    J = {}
    # rotation, neighbours, upwards: x1 is the value from the last step
    k = F(); c, t, x = k.live('f14', True), k.live('f15', True), k.live('f13')
    for i in range(4):
        y = k.ld('X', 4 * i + 4); k.st(k.msub(k.mul(c, x), t, y), 'X', 4 * i); x = k.op('madd.s {d}, {1}, {2}', k.mul(t, x), c, y, lat=4, tied=0) if i < 3 else k.op('mov.s {d}, {0}', k.madd(k.mul(t, x), c, y), lat=4, want='f13')
    J['up'] = k
    k = F(); c, t, y = k.live('f14', True), k.live('f15', True), k.live('f13')
    for i in range(4):        # downwards: x2 is the value from the last step; X points at the lowest of the four
        x = k.ld('X', 12 - 4 * i); k.st(k.madd(k.mul(t, x), c, y), 'X', 16 - 4 * i); y = k.msub(k.mul(c, x), t, y)
        if i == 3: y = k.op('mov.s {d}, {0}', y, lat=4, want='f13')
    J['down'] = k
    k = F(); c, t = k.live('f14', True), k.live('f15', True)
    for i in range(2):        # any distance >= 2
        x, y = k.ld('X', 4 * i), k.ld('Y', 4 * i); k.st(k.madd(k.mul(t, x), c, y), 'Y', 4 * i); k.st(k.msub(k.mul(c, x), t, y), 'X', 4 * i)
    J['apart'] = k
    k = F(); g = k.live('f15', True)
    for i in range(4):
        v = k.op(f'l32i {{d}}, X, {4 * i}', lat=3, mem=(('X', 4 * i), 'r'), bank='a'); k.st(k.mul(k.op('float.s {d}, {0}, 0', v, lat=2, bank='f'), g), 'X', 4 * i)
    J['pulses'] = k
    k = F(); a, b = k.live('f14'), k.live('f15')
    for i in range(4): x, y = k.ld('X', 4 * i), k.ld('Y', 4 * i); a = k.madd(a, y, x); b = k.madd(b, y, y)
    J['products'] = k
    k = F(); m, l, r = k.live('f13', True), k.live('f14', True), k.live('f15', True)
    for i in range(4):
        x, y = k.ld('X', 4 * i), k.ld('Y', 4 * i); n = k.neg(y); k.st(k.mul(k.madd(n, m, x), l), 'X', 4 * i); k.st(k.mul(k.madd(y, m, x), r), 'Y', 4 * i)
    J['merge'] = k
    k = F(); g = k.live('f15', True)
    for i in range(4): k.st(k.mul(k.ld('X', 4 * i), g), 'Y', 4 * i)
    J['scale_to'] = k
    return J

def work(a):
    name, k = a; res = {'nine_a': 14, 'nine_b': 14, 'twelve_a': 14, 'twelve_b': 14, 'six_a': 14, 'six_b': 14, 'comb': 9, 'cross': 15, 'gain': 15,
                       'up': 13, 'down': 13, 'apart': 14, 'pulses': 15, 'products': 14, 'merge': 13, 'scale_to': 15}.get(name, 16)
    regs = [f'f{i}' for i in range(res)] + ([f'f{i}' for i in range(9, 13)] if name == 'comb' else []) + ([f'a{i}' for i in range(8, 13)] if name == 'pulses' else []) + (['f13'] if name in ('up', 'down') else []) + (['f14', 'f15'] if name == 'products' else []); n = len([o for o in k.ops if o[0]])
    try: c, out = schedule(k, regs, 600 if n > 90 else 4000, seed=3)
    except RuntimeError: raise RuntimeError(name + ' does not fit')
    return name, n, c, out

HEAD = '''/* Part of the SSC decoder: synthesis for the Xtensa LX6 (ESP32), written by codecs/tools/gen_ssc_lx6.py. Same operations as in
 * ssc_synth.c, in an order without pipeline stalls. Everything runs from flash through the instruction cache.
 * Derived from libopus 1.1 (BSD license, see COPYING.opus). */
#if defined(__XTENSA__)
    .text
'''
ONE = '''    lsi     f0, a2, 0
    lsi     f1, a3, 0
    mul.s   f2, f15, f0
    mul.s   f3, f14, f0
    madd.s  f2, f14, f1
    msub.s  f3, f15, f1
    ssi     f2, a3, 0
    ssi     f3, a2, 0
'''
def func(name, body, frame=48): return f'''
    .align  4
    .literal_position
    .global {name}
    .type   {name}, @function
{name}:
    entry   a1, {frame}
{body}    .size   {name}, .-{name}
'''
def main():
    R = {}
    with ProcessPoolExecutor(12) as ex:
        for name, n, c, out in ex.map(work, {**jobs(), **band_jobs()}.items()): R[name] = out; print(f'{name:9s} {n:4d} instructions {c:4d} cycles')
    def b(name, **m):
        o = []
        for l in R[name]:
            i, r = l.split(' ', 1); o.append(f'    {i:7s} ' + ', '.join(m.get(x.strip(), x.strip()) for x in r.split(',')) + '\n')
        return ''.join(o)
    const = '''    movi    a8, 63
    slli    a8, a8, 24              /* 0.5 */
    wfr     f14, a8
    movi    a8, ssc_w3              /* -sin(2 pi / 3) */
    lsi     f15, a8, 0
'''
    s = HEAD + '''
/* void ssc_fft_first(const float *up, const float *down, float *work, const float *rot, const uint8_t *order, int blocks)
 * Rotation of the input pairs up[2 k s], down[-2 k s] and the first two radix-3 stages, 9 values per block. */
''' + func('ssc_fft_first', const + '''    mov     a15, a7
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
''' + b('nine_a', U0='a8', U1='a9', U2='a10', D0='a11', D1='a12', D2='a13', P='a5', W='a4') + b('nine_b', W='a4', C='a14') + '''    addi    a5, a5, 72
    addi    a4, a4, 72
.Lnine_end:
    retw
''')
    s += '''
/* void ssc_fft_long(float *work, const float *tab): radix 3 and radix 4, 4 blocks of 108 values */
''' + func('ssc_fft_long', const + '''    movi    a7, 4
.Llong:
    mov     a4, a3
    movi    a5, 9
    loop    a5, .Llong_end
''' + b('twelve_a', W='a2', P='a4') + b('twelve_b', W='a2', P='a4') + '''    addi    a4, a4, 88
    addi    a2, a2, 8
.Llong_end:
    addi    a7, a7, -1
    addmi   a2, a2, 768
    addi    a2, a2, 24
    bnez    a7, .Llong
    retw
''')
    s += '''
/* void ssc_fft_short(float *work, const float *tab): radix 3, radix 2 and last rotation of 54 values */
''' + func('ssc_fft_short', const + '''    movi    a5, 9
    loop    a5, .Lshort_end
''' + b('six_a', W='a2', P='a3') + b('six_b', W='a2', P='a3') + '''    addi    a3, a3, 88
    addi    a2, a2, 8
.Lshort_end:
    retw
''')
    s += '''
/* void ssc_fft_out_<b><c>(const ssc_out_t *p): radix 4, last rotation and output of p->count steps; b, c: quarter turns of the second and
 * third input rotation */
'''
    for v in ('00', '01', '11', '12'):
        s += func(f'ssc_fft_out_{v}', ''.join(f'    l32i    a{3 + i}, a2, {4 * i}\n' for i in range(13)) + f'''    l32i    a2, a2, 52
    loop    a2, .Lout_end{v}
''' + b('out' + v, W='a3', V='a4', U0='a5', U1='a6', U3='a7', D0='a8', D1='a9', D3='a10', P='a11', Q='a12', A='a13', B='a14', C='a15')
        + ''.join(f'    addi    a{r}, a{r}, {n}\n' for r, n in ((3, 8), (4, 8), (5, 8), (6, 8), (7, 8), (8, -8), (9, -8), (10, -8), (11, 8), (12, 8), (13, 32), (14, 64), (15, 96))) + f'''.Lout_end{v}:
    retw
''', 32)
    s += '''
/* void ssc_short_out(const float *work, float *frame, float *tail): the 54 rotated values of a short block to their places */
''' + func('ssc_short_out', '''    addi    a5, a2, 108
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
''' + b('short', W='a2', V='a5', U='a6', D='a7', T='a4', S='a8') + '''    addi    a2, a2, 24
    addi    a5, a5, 24
    addi    a6, a6, 24
    addi    a4, a4, 24
    addi    a7, a7, -24
    addi    a8, a8, -24
.Lsho_end:
    retw
''')
    s += '''
/* void ssc_overlap(float *frame, const float *tail, float *overlap)
 * First 108 values of a block: the inner half of the window part lies mirrored in frame[54..107]. tail: 54 values for the next overlap. */
''' + func('ssc_overlap', '''    addmi   a5, a2, 512
    addmi   a6, a4, 512
    movi    a7, ssc_window
    addi    a5, a5, -88             /* frame + 106 */
    addi    a6, a6, -88
    addmi   a8, a7, 512
    addi    a8, a8, -88
    movi    a9, 27
    loop    a9, .Lover_end
''' + b('overlap', V='a2', Z='a5', O='a4', Q='a6', A='a7', B='a8', E='a3') + '''    addi    a2, a2, 8
    addi    a3, a3, 8
    addi    a4, a4, 8
    addi    a7, a7, 8
    addi    a5, a5, -8
    addi    a6, a6, -8
    addi    a8, a8, -8
.Lover_end:
    retw
''')
    s += '''
/* void ssc_comb(float *y, int period, int n, const float *gain): n = multiple of 8, period >= 15 */
''' + func('ssc_comb', '''    lsi     f13, a5, 0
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
''' + b('comb', X='a3', Y='a2') + '''    addi    a2, a2, 32
    addi    a3, a3, 32
.Lcomb_end:
    retw
''')
    s += '''
/* void ssc_comb_fade(float *y, int old_period, int new_period, const float *gain): 108 values; gain: three old, three new ones */
''' + func('ssc_comb_fade', '''    slli    a3, a3, 2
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
''' + b('cross', Y='a2', S='a3', X='a4', G='a5', A='a6') + '''    addi    a2, a2, 8
    addi    a3, a3, 8
    addi    a4, a4, 8
    addi    a6, a6, 8
.Lfade_end:
    retw
''')
    s += '''
/* void ssc_scale(float *x, int n, float gain): n = multiple of 8 */
''' + func('ssc_scale', '''    wfr     f15, a4
    srli    a3, a3, 3
    loop    a3, .Lscale_end
''' + b('gain', X='a2') + '''    addi    a2, a2, 32
.Lscale_end:
    retw
''', 32)
    s += '''
/* void ssc_copy(float *to, const float *from, int n): forward, n = multiple of 6; the areas may overlap if to < from */
''' + func('ssc_copy', '''    movi    a5, 6
    quou    a4, a4, a5
    loop    a4, .Lcopy_end
''' + ''.join(f'    l32i    a{8 + i}, a3, {4 * i}\n' for i in range(6)) + ''.join(f'    s32i    a{8 + i}, a2, {4 * i}\n' for i in range(6)) + '''    addi    a3, a3, 24
    addi    a2, a2, 24
.Lcopy_end:
    retw
''', 32)
    s += '''
/* void ssc_out_s32(const float *l, const float *r, int32_t *pcm, int n) / ssc_out_s16(.., int16_t *pcm, ..): n even
 * round.s rounds to nearest, ties to even, and saturates. */
''' + func('ssc_out_s32', '''    movi    a14, 0x7fffff80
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
    sub     a12, a8, a14            /* the last step below 2^31 counts as full scale */
    movgez  a12, a15, a8
    max     a13, a8, a9
    max     a12, a10, a11
    max     a13, a13, a12
    addi    a2, a2, 8
    addi    a3, a3, 8
    bge     a13, a14, .Ls32_top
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
'''.replace('''    sub     a12, a8, a14            /* the last step below 2^31 counts as full scale */
    movgez  a12, a15, a8
''', '').replace('    bge     a13, a14, .Ls32_top\n', '    bge     a13, a14, .Ls32_top     /* the last step below 2^31 counts as full scale */\n'), 32) + func('ssc_out_s16', '''    srli    a5, a5, 1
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
''', 32) + '#endif\n'
    open(sys.argv[1], 'w', newline='\n').write(s)

    # ---------------------------------------------------------------- band decoder
    s = HEAD.replace('synthesis for', 'loops of the band decoder for').replace('ssc_synth.c', 'ssc_band_kernels.c')
    s += '''
/* void ssc_rotate(float *x, int len, int stride, float c, float s) */
''' + func('ssc_rotate', '''    wfr     f14, a5
    wfr     f15, a6
    sub     a7, a3, a4              /* steps upwards */
    blti    a7, 1, .Lrot_ret
    bnei    a4, 1, .Lrot_far
    lsi     f13, a2, 0              /* neighbours: every step uses the result of the one before */
    srli    a8, a7, 2
    loopnez a8, .Lrot_up4
''' + b('up', X='a2') + '''    addi    a2, a2, 16
.Lrot_up4:
    extui   a8, a7, 0, 2
    loopnez a8, .Lrot_up1
    lsi     f1, a2, 4
    mul.s   f2, f15, f13
    mul.s   f3, f14, f13
    madd.s  f2, f14, f1
    msub.s  f3, f15, f1
    addi    a2, a2, 4
    mov.s   f13, f2
    ssi     f3, a2, 0 - 0
.Lrot_up1:
    ssi     f13, a2, 0
    addi    a7, a7, -1              /* one step less downwards */
    blti    a7, 1, .Lrot_ret
    addi    a2, a2, -4              /* value len - 2, just written */
    lsi     f13, a2, 0
    srli    a8, a7, 2
    addi    a2, a2, -16
    loopnez a8, .Lrot_down4
''' + b('down', X='a2') + '''    addi    a2, a2, -16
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
''' + b('apart', X='a2', Y='a3') + '''    addi    a2, a2, 8
    addi    a3, a3, 8
.Lrot_far2:
    bbci    a7, 0, .Lrot_even
''' + ONE + '''    addi    a2, a2, 4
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
''' + ONE + '''.Lrot_even2:
    srli    a8, a7, 1
    loopnez a8, .Lrot_far3
    addi    a2, a2, -8
    addi    a3, a3, -8
''' + b('apart', X='a2', Y='a3') + '''.Lrot_far3:
    retw
''').replace("ssi     f3, a2, 0 - 0", "ssi     f3, a9, 0").replace("    addi    a2, a2, 4\n    mov.s   f13, f2\n", "    mov     a9, a2\n    addi    a2, a2, 4\n    mov.s   f13, f2\n", 1)
    s += '''
/* void ssc_pulses(float *x, int n, float g) */
''' + func('ssc_pulses', '''    wfr     f15, a4
    srli    a5, a3, 2
    loopnez a5, .Lpul_4
''' + b('pulses', X='a2').replace('l32i    ', 'l32i    ') + '''    addi    a2, a2, 16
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
''', 32)
    s += '''
/* void ssc_products(const float *x, const float *y, int n, float *sum) */
''' + func('ssc_products', '''    movi    a6, 0
    wfr     f14, a6
    wfr     f15, a6
    srli    a4, a4, 2
    loop    a4, .Lpro_end
''' + b('products', X='a2', Y='a3') + '''    addi    a2, a2, 16
    addi    a3, a3, 16
.Lpro_end:
    ssi     f14, a5, 0
    ssi     f15, a5, 4
    retw
''', 32)
    s += '''
/* void ssc_merge(float *x, float *y, int n, float mid, float left, float right) */
''' + func('ssc_merge', '''    wfr     f13, a5
    wfr     f14, a6
    wfr     f15, a7
    srli    a4, a4, 2
    loop    a4, .Lmer_end
''' + b('merge', X='a2', Y='a3') + '''    addi    a2, a2, 16
    addi    a3, a3, 16
.Lmer_end:
    retw
''', 32)
    s += '''
/* void ssc_scale_to(float *to, const float *from, int n, float g) */
''' + func('ssc_scale_to', '''    wfr     f15, a5
    srli    a4, a4, 2
    loop    a4, .Lsca_end
''' + b('scale_to', X='a3', Y='a2') + '''    addi    a2, a2, 16
    addi    a3, a3, 16
.Lsca_end:
    retw
''', 32) + '#endif\n'
    open(sys.argv[3], 'w', newline='\n').write(s)

    # ---------------------------------------------------------------- tables
    f32 = lambda x: struct.unpack('<f', struct.pack('<f', x))[0]; root = lambda num, den: [f32(math.cos(2 * math.pi * num / den)), f32(-math.sin(2 * math.pi * num / den))]
    tw = lambda k: root(k, 432); pre = lambda k, n: root(4 * k + 1, 16 * n) if (k, n) != (132, 432) else [root(529, 6912)[0], -0.46255472302436829]; post = lambda k, n: root(k, 4 * n)          # n: complex values of the block
    def arr(name, v): return f'const float {name}[{len(v)}] = {{\n' + ''.join('    ' + ', '.join(x.hex() + 'f' for x in v[i:i + 8]) + ',\n' for i in range(0, len(v), 8)) + '};\n'
    # (one entry of the original table is a rounding step off the formula; it is part of the output)
    LO = [q1 + 4 * q2 + 16 * q3 for q1 in range(4) for q2 in range(4) for q3 in range(3)]; SO = [q1 + 2 * q2 for q1 in range(2) for q2 in range(3)]
    o = '''/* Part of the SSC decoder: constants of the synthesis in the order in which it reads them (written by codecs/tools/gen_ssc_lx6.py). */
#include "ssc_synth_kernels.h"

'''
    o += arr('ssc_w3', [tw(144)[1], 0.0] + tw(48) + tw(96) + [0.0, 0.0] + tw(192))
    p = lambda k: post(k, 432); turn = lambda w, q: w if q == 0 else turn([w[1], -w[0]], q - 1)
    # equal but for cos and sin of 90 and 180 degrees, which are 1e-16 instead of 0: far below the precision of the sums they go into
    off = [(k, j) for k in range(108) for j in (1, 2, 3) if tw(k * j) != turn(p(4 * k * j % 432), 4 * k * j // 432)]
    assert off == [(36, 3), (54, 2), (72, 3)] and all(abs(a - b) < 2e-16 for k, j in off for a, b in zip(tw(k * j), turn(p(0), 4 * k * j // 432)))
    long = [x for n in LO for a in range(3) for c in range(3) for x in pre(n + 48 * a + 144 * c, 432)]
    long += [x for k in range(9) for x in tw(16 * k) + tw(32 * k) + sum((tw(4 * (k + 9 * j)) + tw(8 * (k + 9 * j)) + tw(12 * (k + 9 * j)) for j in range(3)), [])]
    long += [x for k in range(432) for x in p(k)]
    o += '/* long block: first rotation (864), second pass (198), last rotation (864) */\n' + arr('ssc_long_tables', long)
    short = [x for n in SO for a in range(3) for c in range(3) for x in pre(n + 6 * a + 18 * c, 54)]
    short += [x for k in range(9) for x in tw(16 * k) + tw(32 * k) + sum((tw(8 * (k + 9 * j)) + post(k + 9 * j, 54) + post(k + 9 * j + 27, 54) for j in range(3)), [])]
    o += '/* short block: first rotation (108), second pass (198) */\n' + arr('ssc_short_tables', short)
    u8 = lambda name, v: f'const uint8_t {name}[{len(v)}] = {{{", ".join(map(str, v))}}};\n'
    o += '/* first input pair of every block of 9, in steps of 8 bytes */\n' + u8('ssc_order_long', LO) + u8('ssc_order_short', [8 * x for x in SO])
    open(sys.argv[2], 'w', newline='\n').write(o)
if __name__ == '__main__': main()
