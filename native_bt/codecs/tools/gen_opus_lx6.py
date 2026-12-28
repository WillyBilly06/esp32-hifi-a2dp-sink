"""Writes codecs/opus/celt/celt_kernels_lx6.S: the loops of celt_kernels.c for the Xtensa LX6 (ESP32).
usage: gen_opus_lx6.py <out celt_kernels_lx6.S>

A product of a Q15 factor and a 32-bit value is floor(t x / 2^15) = src(mulsh(t, x), mull(t, x)) with SAR = 15, or for a constant t:
mulsh(t << 17 modulo 2^32, x) + k x with k = 1, 0, -1, which is the same number."""
import sys
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path
sys.path.insert(0, str(Path(__file__).parent))
from igen import Kernel, schedule

class K(Kernel):
    def __init__(s): super().__init__(); s.seen = {}
    def add(s, a, b): return s.op('add {d}, {0}, {1}', a, b)
    def sub(s, a, b): return s.op('sub {d}, {0}, {1}', a, b)
    def neg(s, a): return s.op('neg {d}, {0}', a)
    def ld16(s, p, o): return s.op(f'l16si {{d}}, {p}, {o}', lat=3, mem=((p, o), 'r'))
    def st16(s, v, p, o): return s.op(f's16i {{0}}, {p}, {o}', v, dst=False, mem=((p, o), 'w'))
    def once(s, p, o):                   # constant from memory, loaded where it is needed
        if (p, o) not in s.seen: s.seen[p, o] = s.ld(p, o)
        return s.seen[p, o]
    def mul16(s, a, b): return s.op('mul16s {d}, {0}, {1}', a, b, lat=2)
    def srai(s, a, n): return s.op(f'srai {{d}}, {{0}}, {n}', a)
    def sra(s, a, after=()): return s.op('sra {d}, {0}', a, after=after)
    def src(s, hi, lo): return s.op('src {d}, {0}, {1}', hi, lo)
    def q15(s, t, x): return s.src(s.mulsh(t, x), s.mull(t, x))
    def cq(s, w, k, x):                  # constant factor
        p = s.mulsh(w, x); return p if k == 0 else s.add(p, x) if k > 0 else s.sub(p, x)
    def cld(s, p, o): return s.ld(p, o), s.ld(p, o + 4)
    def cst(s, v, p, o): s.st(v[0], p, o); s.st(v[1], p, o + 4)
    def turn(s, x, p, o):
        r, i = s.ld16(p, o), s.ld16(p, o + 2)
        return s.sub(s.q15(r, x[0]), s.q15(i, x[1])), s.add(s.q15(i, x[0]), s.q15(r, x[1]))
    def cadd(s, a, b): return s.add(a[0], b[0]), s.add(a[1], b[1])
    def csub(s, a, b): return s.sub(a[0], b[0]), s.sub(a[1], b[1])
    def round15(s, a): return s.srai(s.op('addmi {d}, {0}, 16384', a), 15)

def wrap(t):
    v = (t << 17) & 0xffffffff; v -= (v >> 31) << 32; return v, ((t << 17) - v) >> 32
C = {'AR': 10126, 'AI': -31164, 'BR': -26510, 'BI': -19261, 'H': 23170, 'T': -28378, 'E': 27853}

def radix4(k, f0, s0, s1, s2, put):
    s5, t, s3, s4 = k.csub(f0, s1), k.cadd(f0, s1), k.cadd(s0, s2), k.csub(s0, s2)
    put(0, k.cadd(t, s3)); put(2, k.csub(t, s3)); put(1, (k.add(s5[0], s4[1]), k.sub(s5[1], s4[0]))); put(3, (k.sub(s5[0], s4[1]), k.add(s5[1], s4[0])))

def jobs():
    J = {}
    ALL = [f'a{i}' for i in range(2, 16)]
    def job(name, k, used, extra=()): J[name] = (k, [r for r in ALL + list(extra) if r not in used])
    # rotation of the input: a2 rising line, a3 falling line, a4 rotations, a5 order, a6 output, a7 line distance
    k = K()
    for i in range(2):
        up, dn = k.op('l32i {d}, a2, 0', lat=3, after=(u1,) if i else ()), k.op('l32i {d}, a3, 0', lat=3, after=(d1,) if i else ())
        u1, d1 = k.op('add a2, a2, a7', dst=False, after=(up,)), k.op('sub a3, a3, a7', dst=False, after=(dn,))
        c, s = k.ld16('a4', 4 * i), k.ld16('a4', 4 * i + 2); at = k.op('addx8 {d}, {0}, a6', k.op(f'l16ui {{d}}, a5, {2 * i}', lat=3))
        k.op('s32i {0}, {1}, 4', k.add(k.q15(c, dn), k.q15(s, up)), at, dst=False); k.op('s32i {0}, {1}, 0', k.sub(k.q15(c, up), k.q15(s, dn)), at, dst=False)
    job('pre', k, ('a2', 'a3', 'a4', 'a5', 'a6', 'a7'), ('a0',))
    # four values without rotation
    k = K(); f = [k.cld('a2', 8 * i) for i in range(4)]; radix4(k, f[0], f[1], f[2], f[3], lambda q, v: k.cst(v, 'a2', 8 * q)); job('four', k, ('a2',), ('a0',))
    # radix 2 on two groups of four
    k = K(); h = k.live('a15', True)
    for i in range(4):
        a, b = k.cld('a2', 8 * i), k.cld('a2', 8 * i + 32)
        if i == 0: t = b
        if i == 1: t = k.cq(h, 1, k.add(b[0], b[1])), k.cq(h, 1, k.sub(b[1], b[0]))
        if i == 3: t = k.cq(h, 1, k.sub(b[1], b[0])), k.cq(h, 1, k.neg(k.add(b[1], b[0])))
        if i == 2: k.cst((k.add(a[0], b[1]), k.sub(a[1], b[0])), 'a2', 16); k.cst((k.sub(a[0], b[1]), k.add(a[1], b[0])), 'a2', 48); continue
        k.cst(k.cadd(a, t), 'a2', 8 * i); k.cst(k.csub(a, t), 'a2', 8 * i + 32)
    job('two', k, ('a2', 'a15'), ('a0',))
    for m in (8, 4):         # a2 values, a3 rotations
        k = K(); f = [k.cld('a2', 8 * m * i) for i in range(4)]; s = [k.turn(f[i + 1], 'a3', 4 * i) for i in range(3)]
        radix4(k, f[0], *s, lambda q, v: k.cst(v, 'a2', 8 * m * q)); job(f'turn4_{m}', k, ('a2', 'a3'), ('a0',))
    for m in (32, 16, 8, 4):
        k = K(); w = k.live('a15', True); f0 = k.cld('a2', 0); s1, s2 = k.turn(k.cld('a2', 8 * m), 'a3', 0), k.turn(k.cld('a2', 16 * m), 'a3', 4)
        s3, s0 = k.cadd(s1, s2), k.csub(s1, s2); u = [k.sub(f0[i], k.srai(s3[i], 1)) for i in (0, 1)]; v = [k.cq(w, -1, s0[i]) for i in (0, 1)]
        k.cst(k.cadd(f0, s3), 'a2', 0); k.cst((k.add(u[0], v[1]), k.sub(u[1], v[0])), 'a2', 16 * m); k.cst((k.sub(u[0], v[1]), k.add(u[1], v[0])), 'a2', 8 * m)
        job(f'turn3_{m}', k, ('a2', 'a3', 'a15'), ('a0',))
    for m in (96, 48, 24, 12):   # a2 values (a4, a5: + 2, 4 rows), a3 rotations; the second half of the sums waits in the places of the results
        k = K(); row = {96: [('a2', 0), ('a2', 768), ('a4', 0), ('a4', 768), ('a5', 0)], 48: [('a2', 0), ('a2', 384), ('a2', 768), ('a4', 0), ('a4', 384)]}.get(m) or [('a2', 8 * m * i) for i in range(5)]
        s = [None] + [k.turn(k.cld(*row[i]), 'a3', 4 * i - 4) for i in range(1, 5)]
        s7, s10, s8, s9 = k.cadd(s[1], s[4]), k.csub(s[1], s[4]), k.cadd(s[2], s[3]), k.csub(s[2], s[3])
        slot = lambda i: (row[i][0], row[i][1] + 4)
        wait = [k.st(v, *slot(i + 1)) for i, v in enumerate((s7[1], s8[1], s9[0], s10[0]))]
        for c in (0, 1):
            if c == 0: a7, a8, b9, b10 = s7[0], s8[0], s9[1], s10[1]
            else: a7, a8, b9, b10 = [k.ld(*slot(i + 1)) for i in range(4)]
            f0 = k.ld(row[0][0], row[0][1] + 4 * c); ar, ai, br, bi = [k.op(f'l32i {{d}}, a1, {16 + 4 * i}', lat=3) for i in range(4)]
            k.st(k.add(f0, k.add(a7, a8)), row[0][0], row[0][1] + 4 * c)
            s5 = k.add(f0, k.add(k.cq(ar, 0, a7), k.cq(br, -1, a8))); s11 = k.add(f0, k.add(k.cq(br, -1, a7), k.cq(ar, 0, a8)))
            s6 = k.add(k.cq(ai, -1, b10), k.cq(bi, -1, b9)); s12 = k.sub(k.cq(ai, -1, b9), k.cq(bi, -1, b10))      # second half: both with the opposite sign
            g, h = (k.add, k.sub) if c == 0 else (k.sub, k.add)
            for i, v in ((1, h(s5, s6)), (4, g(s5, s6)), (2, g(s11, s12)), (3, h(s11, s12))): k.st(v, row[i][0], row[i][1] + 4 * c)
        job(f'turn5_{m}', k, ('a2', 'a3') + (('a4', 'a5') if m == 96 else ('a4',) if m == 48 else ()), ('a0',))
    # rotation of the output from both ends: a2 rising, a3 falling values, a4 rising, a5 falling rotations
    k = K(); im, re = k.cld('a2', 0); im2, re2 = k.cld('a3', 0); c, s, c2, s2 = k.ld16('a4', 0), k.ld16('a4', 2), k.ld16('a5', 0), k.ld16('a5', 2)
    k.st(k.add(k.q15(c, re), k.q15(s, im)), 'a2', 0); k.st(k.sub(k.q15(s, re), k.q15(c, im)), 'a3', 4)
    k.st(k.add(k.q15(c2, re2), k.q15(s2, im2)), 'a3', 0); k.st(k.sub(k.q15(s2, re2), k.q15(c2, im2)), 'a2', 4); job('post', k, ('a2', 'a3', 'a4', 'a5'), ('a0',))
    # overlap: a2 rising, a3 falling, a4 / a5 rising / falling window
    k = K()
    for i in range(2):
        x2, x1, w, v = k.ld('a2', 4 * i), k.ld('a3', 4 - 4 * i), k.ld16('a4', 2 * i), k.ld16('a5', 2 - 2 * i)
        k.st(k.sub(k.q15(v, x2), k.q15(w, x1)), 'a2', 4 * i); k.st(k.add(k.q15(w, x2), k.q15(v, x1)), 'a3', 4 - 4 * i)
    job('overlap', k, ('a2', 'a3', 'a4', 'a5'), ('a0',))
    k = K(); v = [k.ld('a3', 4 * i) for i in range(8)]; [k.st(x, 'a2', 4 * i) for i, x in enumerate(v)]; job('move', k, ('a2', 'a3'))
    k = K(); top, low = k.live('a14', True), k.live('a15', True)
    clip = lambda v: k.op('max {d}, {0}, {1}', k.op('min {d}, {0}, {1}', v, top), low)
    for i in range(4): k.st(clip(k.ld('a2', 4 * i)), 'a2', 4 * i)
    job('saturate', k, ('a2', 'a14', 'a15'))
    for taps in (5, 3):      # postfilter, as many values as taps: a2 values, a3 next past value, a4 .. a6 gains; a8 ..: the last past values
        k = K(); half = taps // 2; top, low = k.live('a14', True), k.live('a15', True); g = [k.live(f'a{4 + i}', True) for i in range(half + 1)]; x = [k.live(f'a{8 + i}') for i in range(taps - 1)]
        clip = lambda v: k.op('max {d}, {0}, {1}', k.op('min {d}, {0}, {1}', v, top), low)
        for i in range(taps): x.append(k.op(f'l32i {{d}}, a3, {4 * i}', lat=3, want=f'a{7 + i}' if i else None))
        for i in range(taps):
            y = k.ld('a2', 4 * i)
            for j in range(half, 0, -1): y = k.add(y, k.q15(g[j], k.add(x[i + half + j], x[i + half - j])))
            k.st(clip(k.add(y, k.q15(g[0], x[i + half]))), 'a2', 4 * i)
        job(f'comb{taps}', k, ('a2', 'a3', 'a4', 'a5', 'a6', 'a14', 'a15') if taps == 5 else ('a2', 'a3', 'a4', 'a5', 'a14', 'a15'), ('a0',))
    # output: a2, a3 channels, a4 samples; a14 factor, a12, a13 filter memories
    for ch in (2, 1):
        k = K(); w = k.live('a14', True); m = [k.live('a12'), k.live('a13')][:ch]; N = 4 if ch == 1 else 2
        for i in range(N):
            for c in range(ch):
                v = k.add(k.ld(('a2', 'a3')[c], 4 * i), m[c]); p = k.mulsh(w, v)
                m[c] = k.op('add {d}, {0}, {1}', p, v, want=f'a{12 + c}' if i == N - 1 else None)
                o = k.op('clamps {d}, {0}, 15', k.srai(k.op('addmi {d}, {0}, 2048', v), 12))
                if ch == 2: k.st16(o, 'a4', 4 * i + 2 * c)
                else: q = k.op('s16i {0}, a4, 0', o, dst=False, after=(q,) if i else ()); q = k.op('add a4, a4, a7', dst=False, after=(q,))
        job(f'out{ch}', k, ('a2', 'a3', 'a4', 'a12', 'a13', 'a14') if ch == 2 else ('a2', 'a4', 'a7', 'a12', 'a14'), ('a0',))
    # 16-bit values. rotation of neighbours: a4 c, a5 s, a8: value from the last step
    for n in (2, 1):
        k = K(); c, s, x = k.live('a4', True), k.live('a5', True), k.live('a8')
        for i in range(n):
            y = k.ld16('a2', 2 * i + 2); k.st16(k.round15(k.sub(k.mul16(c, x), k.mul16(s, y))), 'a2', 2 * i)
            v = k.op('addmi {d}, {0}, 16384', k.add(k.mul16(s, x), k.mul16(c, y))); x = k.op('srai {d}, {0}, 15', v, want='a8' if i == n - 1 else None)
        job(f'up{n}', k, ('a2', 'a3', 'a4', 'a5', 'a7', 'a8'))
        k = K(); c, s, y = k.live('a4', True), k.live('a5', True), k.live('a8')
        for i in range(n):       # a2: lowest of the n + 1 values
            x = k.ld16('a2', 2 * (n - 1 - i)); k.st16(k.round15(k.add(k.mul16(s, x), k.mul16(c, y))), 'a2', 2 * (n - i))
            v = k.op('addmi {d}, {0}, 16384', k.sub(k.mul16(c, x), k.mul16(s, y))); y = k.op('srai {d}, {0}, 15', v, want='a8' if i == n - 1 else None)
        job(f'down{n}', k, ('a2', 'a4', 'a5', 'a7', 'a8'))
        k = K(); c, s = k.live('a4', True), k.live('a5', True)
        for i in range(n):       # a2, a3 = a2 + distance >= 2
            x, y = k.ld16('a2', 2 * i), k.ld16('a3', 2 * i); k.st16(k.round15(k.add(k.mul16(c, y), k.mul16(s, x))), 'a3', 2 * i); k.st16(k.round15(k.sub(k.mul16(c, x), k.mul16(s, y))), 'a2', 2 * i)
        job(f'apart{n}', k, ('a2', 'a3', 'a4', 'a5', 'a7'))
    for n in (4, 1):
        k = K(); g, r = k.live('a4', True), k.live('a6', True)
        for i in range(n): k.st16(k.sra(k.add(k.mul16(k.ld16('a2', 2 * i), g), r)), 'a2', 2 * i)
        job(f'scale{n}', k, ('a2', 'a4', 'a6', 'a7'))
        k = K(); g = k.live('a5', True)
        for i in range(n): k.st16(k.srai(k.mul16(k.ld16('a3', 2 * i), g), 15), 'a2', 2 * i)
        job(f'scaleto{n}', k, ('a2', 'a3', 'a5', 'a7'))
        k = K(); g = k.live('a5', True)
        for i in range(n): k.st(k.sra(k.mull(k.ld16('a3', 2 * i), g)), 'a2', 4 * i)
        job(f'level{n}', k, ('a2', 'a3', 'a5', 'a7'))
    # sums of products: two words each
    k = K(); [k.op(f'mula.aa.{h} {{0}}, {{1}}', a, b, dst=False) for a, b in [(k.ld('a2', 4 * i), k.ld('a3', 4 * i)) for i in (0, 1)] for h in ('ll', 'hh')]; job('dot', k, ('a2', 'a3', 'a4'))
    k = K(); [k.op(f'mula.aa.{h} {{0}}, {{0}}', a, dst=False) for a in [k.ld('a2', 4 * i) for i in (0, 1, 2, 3)] for h in ('ll', 'hh')]; job('energy', k, ('a2', 'a4'))
    # mid / side to left / right: a2 X, a3 Y, a5 mid, a6, a7 gains, a8, a9 shifts, a10, a11 rounding
    k = K(); mid, l, r, rl, rr = [k.live(x, True) for x in ('a5', 'a6', 'a7', 'a10', 'a11')]; p = []; q = []
    for i in range(2): x, y = k.round15(k.mul16(mid, k.ld16('a2', 2 * i))), k.ld16('a3', 2 * i); p.append(k.add(k.mul16(l, k.sub(x, y)), rl)); q.append(k.add(k.mul16(r, k.add(x, y)), rr))
    a = k.op('ssr a8', dst=False); u = [k.sra(v, (a,)) for v in p]; b = k.op('ssr a9', dst=False, after=u); v = [k.sra(x, (b,)) for x in q]
    for i in range(2): k.st16(u[i], 'a2', 2 * i); k.st16(v[i], 'a3', 2 * i)
    job('merge', k, ('a2', 'a3', 'a4', 'a5', 'a6', 'a7', 'a8', 'a9', 'a10', 'a11'), ('a0',))
    # Haar step: a2, a3 = a2 + distance, a5 factor, a6 step
    k = K(); h = k.live('a5', True); x, y = k.mul16(h, k.op('l16si {d}, a2, 0', lat=3)), k.mul16(h, k.op('l16si {d}, a3, 0', lat=3))
    p = k.op('s16i {0}, a2, 0', k.round15(k.add(x, y)), dst=False); q = k.op('s16i {0}, a3, 0', k.round15(k.sub(x, y)), dst=False); k.op('add a2, a2, a6', dst=False, after=(p, 1)); k.op('add a3, a3, a6', dst=False, after=(q, 3)); job('haar', k, ('a2', 'a3', 'a4', 'a5', 'a6', 'a7', 'a8', 'a9'))
    return J

def work(a):
    name, (k, regs) = a; n = len([o for o in k.ops if o[0]])
    try: c, out = schedule(k, regs + [o[6] for o in k.ops if o[6]], 12000 if name == 'comb5' else 1500 if n > 90 else 4000, seed=3)
    except RuntimeError: return name, n, 0, []
    return name, n, c, out

HEAD = """/* Opus decoder, CELT layer: inner loops for the Xtensa LX6 (ESP32), written by codecs/tools/gen_opus_lx6.py. Same results as
 * celt_kernels.c, in an order without pipeline stalls. Everything runs from flash through the instruction cache.
 * Derived from libopus 1.5.2 (BSD license, see celt_dec.c). */
#if defined(__XTENSA__)
    .text
"""
def func(name, body, frame=32): return f"""
    .align  4
    .literal_position
    .global {name}
    .type   {name}, @function
{name}:
    entry   a1, {frame}
{body}    .size   {name}, .-{name}
"""
def main():
    R = {}; bad = []
    with ProcessPoolExecutor(12) as ex:
        for name, n, c, out in ex.map(work, jobs().items()): R[name] = ''.join('    %-7s %s\n' % tuple(l.split(' ', 1)) for l in out); print(f'{name:10s} {n:4d} instructions {c:4d} cycles' + ('' if out else '   DOES NOT FIT')); bad += [name] * (not out)
    if bad: sys.exit(1)
    cst = lambda r, t: f'    movi    {r}, {wrap(C[t])[0]}\n'
    add = lambda r, n: f'    addi    {r}, {r}, {n}\n' if -128 <= n < 128 else f'    addmi   {r}, {r}, {(n + 128) >> 8 << 8}\n' + (f'    addi    {r}, {r}, {n - ((n + 128) >> 8 << 8)}\n' if n - ((n + 128) >> 8 << 8) else '')
    KEEP, BACK = '    s32i    a0, a1, 0\n', '    l32i    a0, a1, 0\n    retw\n'
    s = HEAD         # first the loops of the band decoder, next to celt_bands_dec.c in the program: they must not share cache sets with it
    def rest(n, c, r, u=4):              # c = n / u, r = n % u
        a, b = f'    srli    {c}, {n}, {u.bit_length() - 1}\n', f'    extui   {r}, {n}, 0, {u.bit_length() - 1}\n'; return b + a if c == n else a + b
    s += """
/* void celt_rotate(celt_norm *x, int len, int stride, int c, int s): pairs stride apart, upwards, then downwards */
""" + func('celt_rotate', """    blti    a3, 2, .Lrot_ret
    s32i    a3, a1, 0
    s32i    a4, a1, 4
    mov     a7, a4
    mov     a4, a5
    mov     a5, a6
    bgei    a7, 2, .Lapart
    addi    a3, a3, -1              /* pairs */
    l16si   a8, a2, 0
""" + rest('a3', 'a6', 'a7', 2) + '    loopnez a6, .Lup2_end\n' + R['up2'] + add('a2', 4) + '.Lup2_end:\n    beqz    a7, .Lup_done\n' + R['up1'] + add('a2', 2) + """.Lup_done:
    s16i    a8, a2, 0               /* last value */
    addi    a2, a2, -6              /* three below */
    addi    a3, a3, -1
    l16si   a8, a2, 4
""" + rest('a3', 'a6', 'a7', 2) + '    loopnez a6, .Ldn2_end\n' + R['down2'] + add('a2', -4) + '.Ldn2_end:\n    addi    a2, a2, 4\n    beqz    a7, .Ldn_done\n    addi    a2, a2, -2\n' + R['down1'] + """.Ldn_done:
    s16i    a8, a2, 0
.Lrot_ret:
    retw
.Lapart:
    sub     a6, a3, a7
    slli    a8, a7, 1
    add     a3, a2, a8
""" + rest('a6', 'a6', 'a7', 2) + '    loop    a6, .Lap2_end\n' + R['apart2'] + add('a2', 4) + add('a3', 4) + '.Lap2_end:\n    beqz    a7, .Lap_down\n' + R['apart1'] + add('a2', 2) + add('a3', 2) + """.Lap_down:
    l32i    a8, a1, 4
    l32i    a6, a1, 0
    slli    a8, a8, 1
    sub     a6, a6, a8              /* len - 2 stride */
    sub     a2, a2, a8
    sub     a3, a3, a8
    addi    a2, a2, -4
    addi    a3, a3, -4
""" + rest('a6', 'a6', 'a7', 2) + '    loopnez a6, .Lad2_end\n' + R['apart2'] + add('a2', -4) + add('a3', -4) + '.Lad2_end:\n    beqz    a7, .Lad_done\n    addi    a2, a2, 2\n    addi    a3, a3, 2\n' + R['apart1'] + '.Lad_done:\n    retw\n')
    def loops(name, u, ptrs, n, c, r):    # u values per pass, then the rest one by one; ptrs: register, bytes per value
        return rest(n, c, r, u) + f'    loopnez {c}, .L{name}_end\n' + R[f'{name}{u}'] + ''.join(add(p, u * b) for p, b in ptrs) + f'.L{name}_end:\n    loopnez {r}, .L{name}_one\n' + R[f'{name}1'] + ''.join(add(p, b) for p, b in ptrs) + f'.L{name}_one:\n    retw\n'
    s += '\n/* void celt_scale(celt_norm *x, int n, int g, int shift): x = (g x + rounding) >> shift, shift > 0 */\n' + func('celt_scale', '    movi    a6, 1\n    ssl     a5\n    sll     a6, a6\n    srli    a6, a6, 1\n    ssr     a5\n' + loops('scale', 4, [('a2', 2)], 'a3', 'a3', 'a7'))
    s += '\n/* void celt_scale_to(celt_norm *to, const celt_norm *from, int n, int g) */\n' + func('celt_scale_to', loops('scaleto', 4, [('a2', 2), ('a3', 2)], 'a4', 'a4', 'a7'))
    s += """
/* void celt_denormalise_band(celt_sig *f, const celt_norm *x, int n, int g, int shift): f may overwrite values of x that were read before */
""" + func('celt_denormalise_band', """    bgez    a6, .Lright
    neg     a6, a6
    ssl     a6
    sll     a5, a5
    movi    a6, 0
.Lright:
    ssr     a6
""" + loops('level', 4, [('a2', 4), ('a3', 2)], 'a4', 'a4', 'a7'))
    s += """
/* opus_val32 celt_dot(const celt_norm *x, const celt_norm *y, int n): sum of the products */
""" + func('celt_dot', """    movi    a5, 0
    wsr.acclo a5
    wsr.acchi a5
    or      a6, a2, a3
    bbsi    a6, 1, .Ldot_rest       /* not at a word */
    beq     a2, a3, .Lenergy
""" + rest('a4', 'a5', 'a4') + '    loopnez a5, .Ldot_end\n' + R['dot'] + add('a2', 8) + add('a3', 8) + """.Ldot_end:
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
""" + rest('a4', 'a5', 'a4', 8) + '    loopnez a5, .Lenergy_end\n' + R['energy'] + add('a2', 16) + """.Lenergy_end:
    loopnez a4, .Lenergy_one
    l16si   a5, a2, 0
    addi    a2, a2, 2
    mula.aa.ll a5, a5
.Lenergy_one:
    rsr.acclo a2
    retw
""")
    s += """
/* void celt_merge(celt_norm *x, celt_norm *y, int n, int mid, int left, int right, int shift_l, int shift_r): n even */
""" + func('celt_merge', KEEP + """    l32i    a8, a1, 32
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
""" + R['merge'] + add('a2', 4) + add('a3', 4) + '.Lmerge_end:\n' + BACK)
    s += """
/* void celt_haar(celt_norm *x, int n0, int stride) */
""" + func('celt_haar', """    movi    a5, 23170
    srli    a7, a3, 1
    slli    a6, a4, 2
    slli    a9, a4, 1
    mov     a8, a2
.Lhaar:
    mov     a2, a8
    add     a3, a8, a9
    loopnez a7, .Lhaar_end
""" + R['haar'] + """.Lhaar_end:
    addi    a8, a8, 2
    addi    a4, a4, -1
    bnez    a4, .Lhaar
    retw
""")
    s += """
/* void celt_turn_in(const celt_sig *up, const celt_sig *down, const opus_int16 *rot, const opus_int16 *rev, celt_sig *y, int step, int n4)
 * Rotation of the n4 pairs up[], down[] (step bytes apart) into digit-reversed order. */
""" + func('celt_turn_in', KEEP + """    l32i    a8, a1, 32
    ssai    15
    srli    a8, a8, 1
    loop    a8, .Lin_end
""" + R['pre'] + add('a4', 8) + add('a5', 4) + '.Lin_end:\n' + BACK)
    s += '\n/* void celt_fft4(celt_sig *y, int count): radix 4 without rotations */\n' + func('celt_fft4', KEEP + '    loop    a3, .Lfour_end\n' + R['four'] + add('a2', 32) + '.Lfour_end:\n' + BACK)
    s += '\n/* void celt_fft2(celt_sig *y, int count): radix 2 on groups of four */\n' + func('celt_fft2', KEEP + cst('a15', 'H') + '    loop    a3, .Ltwo_end\n' + R['two'] + add('a2', 64) + '.Ltwo_end:\n' + BACK)
    s += '\n/* void celt_turn4(celt_sig *y, int size, const opus_int16 *tw4): 15 groups of 8 (size 0, n4 = 480) or 4 (size 1, 240) radix-4 steps */\n'
    body = KEEP + '    ssai    15\n    s32i    a4, a1, 8\n    movi    a4, 15\n    s32i    a4, a1, 4\n    bnez    a3, .Lt4_4\n'
    for m, step in ((8, 1), (4, 2)):
        body += ('.Lt4_4:\n' if m == 4 else '') + f""".Lgroup_{m}:
    l32i    a3, a1, 8
    movi    a4, {m}
    loop    a4, .Lt4_end{m}
""" + R[f'turn4_{m}'] + add('a2', 8) + add('a3', 12 * step) + f""".Lt4_end{m}:
    l32i    a4, a1, 4
""" + add('a2', 24 * m) + f"""    addi    a4, a4, -1
    s32i    a4, a1, 4
    bnez    a4, .Lgroup_{m}
""" + BACK
    s += func('celt_turn4', body)
    s += '\n/* void celt_turn3(celt_sig *y, int size, const opus_int16 *tw3): 5 groups of radix-3 steps */\n'
    body = KEEP + '    ssai    15\n    s32i    a4, a1, 8\n    movi    a4, 5\n    s32i    a4, a1, 4\n' + cst('a15', 'T') + '    beqi    a3, 1, .Lg3_16\n    beqi    a3, 2, .Lg3_8\n    beqi    a3, 3, .Lg3_4\n'
    for m, step in ((32, 1), (16, 2), (8, 4), (4, 8)):
        body += f""".Lg3_{m}:
    l32i    a3, a1, 8
    movi    a4, {m}
    loop    a4, .Lt3_end{m}
""" + R[f'turn3_{m}'] + add('a2', 8) + add('a3', 8 * step) + f""".Lt3_end{m}:
    l32i    a4, a1, 4
""" + add('a2', 16 * m) + f"""    addi    a4, a4, -1
    s32i    a4, a1, 4
    bnez    a4, .Lg3_{m}
""" + BACK
    s += func('celt_turn3', body)
    s += '\n/* void celt_turn5(celt_sig *y, int size, const opus_int16 *tw5): one group of radix-5 steps */\n'
    body = KEEP + '    ssai    15\n    mov     a6, a4\n' + ''.join(cst('a4', t) + f'    s32i    a4, a1, {16 + 4 * i}\n' for i, t in enumerate(('AR', 'AI', 'BR', 'BI'))) + '    beqi    a3, 1, .Lg5_48\n    beqi    a3, 2, .Lg5_24\n    beqi    a3, 3, .Lg5_12\n'
    for m, step in ((96, 1), (48, 2), (24, 4), (12, 8)):
        body += f'.Lg5_{m}:\n    mov     a3, a6\n' + {96: add('a4', 0).replace('addi    a4, a4, 0', 'addmi   a4, a2, 1536') + '    addmi   a5, a2, 3072\n', 48: '    addmi   a4, a2, 1024\n    addi    a4, a4, 127\n    addi    a4, a4, 1\n'}.get(m, '') \
            + f'    movi    a6, {m}\n    loop    a6, .Lt5_end{m}\n' + R[f'turn5_{m}'] + add('a2', 8) + (add('a4', 8) if m >= 48 else '') + (add('a5', 8) if m == 96 else '') + add('a3', 16 * step) + f'.Lt5_end{m}:\n' + BACK
    s += func('celt_turn5', body, 48)
    s += """
/* void celt_turn_out(celt_sig *y, int n4, const opus_int16 *rot): rotation of the output from both ends */
""" + func('celt_turn_out', KEEP + """    ssai    15
    srli    a6, a3, 1
    addx8   a7, a3, a2
    addx4   a5, a3, a4
    addi    a3, a7, -8
    addi    a5, a5, -4
    loop    a6, .Lout_end
""" + R['post'] + add('a2', 8) + add('a3', -8) + add('a4', 4) + add('a5', -4) + '.Lout_end:\n' + BACK)
    s += """
/* void celt_overlap(celt_sig *x): 120 values with the window */
""" + func('celt_overlap', KEEP + """    ssai    15
    movi    a4, celt_window
    addmi   a3, a2, 512
    addmi   a5, a4, 256
    addi    a3, a3, -40             /* x + 118 */
    addi    a5, a5, -20             /* window + 118 */
    movi    a6, 30
    loop    a6, .Lover_end
""" + R['overlap'] + add('a2', 8) + add('a3', -8) + add('a4', 4) + add('a5', -4) + '.Lover_end:\n' + BACK)
    s += '\n/* void celt_move(celt_sig *to, const celt_sig *from, int n): n a multiple of 8, to < from */\n' + func('celt_move', '    srli    a4, a4, 3\n    loop    a4, .Lmove_end\n' + R['move'] + add('a2', 32) + add('a3', 32) + '.Lmove_end:\n    retw\n')
    SAT = '    movi    a14, 300000000\n    neg     a15, a14\n'
    s += '\n/* void celt_saturate(celt_sig *x, int n): n a multiple of 4 */\n' + func('celt_saturate', SAT + '    srli    a3, a3, 2\n    loop    a3, .Lsat_end\n' + R['saturate'] + add('a2', 16) + '.Lsat_end:\n    retw\n')
    s += """
/* void celt_comb(celt_sig *x, int T, int n, int g0, int g1, int g2): n a multiple of 15, T >= 15 */
""" + func('celt_comb', KEEP + SAT + """    ssai    15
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
""" + R['comb5'] + add('a2', 20) + add('a3', 20) + '.Lcomb5_end:\n' + BACK + """.Lcomb3:
    addi    a3, a3, -4
    movi    a12, 3
    quou    a13, a13, a12
    l32i    a8, a3, 0
    l32i    a9, a3, 4
    addi    a3, a3, 8
    loopnez a13, .Lcomb3_end
""" + R['comb3'] + add('a2', 12) + add('a3', 12) + '.Lcomb3_end:\n' + BACK)
    s += """
/* void celt_deemphasis_stereo(const celt_sig *x0, const celt_sig *x1, opus_int16 *pcm, int n, celt_sig *mem): n even */
""" + func('celt_deemphasis_stereo', KEEP + '    s32i    a6, a1, 4\n    l32i    a12, a6, 0\n    l32i    a13, a6, 4\n' + cst('a14', 'E') + '    srli    a5, a5, 1\n    loop    a5, .Lde2_end\n' + R['out2'] + add('a2', 8) + add('a3', 8) + add('a4', 8) + """.Lde2_end:
    l32i    a6, a1, 4
    s32i    a12, a6, 0
    s32i    a13, a6, 4
""" + BACK)
    s += """
/* void celt_deemphasis(const celt_sig *x, opus_int16 *pcm, int step, int n, celt_sig *mem): n a multiple of 4 */
""" + func('celt_deemphasis', KEEP + '    s32i    a6, a1, 4\n    slli    a7, a4, 1\n    mov     a4, a3\n    l32i    a12, a6, 0\n' + cst('a14', 'E') + '    srli    a5, a5, 2\n    loop    a5, .Lde1_end\n' + R['out1'] + add('a2', 16) + """.Lde1_end:
    l32i    a6, a1, 4
    s32i    a12, a6, 0
""" + BACK)
    open(sys.argv[1], 'w', newline='\n').write(s + '#endif\n')
if __name__ == '__main__': main()
