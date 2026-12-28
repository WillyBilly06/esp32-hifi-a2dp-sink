"""Writes the LX6 assembly of the aptX inner loops (codecs/aptx/fast/aptx_loops_lx6.S).
usage: gen_aptx_lx6.py <aptx_kernels.c, for the license text> <out.S>"""
import random, sys
from pathlib import Path
sys.path.insert(0, str(Path(__file__).parent))
from igen import Kernel, schedule

def text(lines): return ''.join('    ' + (l.split(' ', 1)[0].ljust(7) + ' ' + l.split(' ', 1)[1] if ' ' in l else l) + '\n' for l in lines)

# ---------------------------------------------------------------- subband: everything up to the adaptive predictor
F = dict(factor=0, select=4, sign0=8, sign1=12, s0=16, s1=20, last=24, difference=28, predicted=32, pos=36)
def band():
    k = Kernel(); b = 'a2'; get = lambda n: k.ld(b, F[n]); put = lambda v, n: k.st(v, b, F[n]); o = k.op
    q, dith, t = k.live('a3'), k.live('a4'), k.live('a5'); hi24 = k.live('a14'); lo24 = k.live('a15')
    clip24 = lambda v: o('max {d}, {0}, {1}', o('min {d}, {0}, {1}', v, hi24), lo24)
    def rnd(v, n, extra=None):      # v / 2^n rounded to even
        w = o('add {d}, {0}, {1}', v, o(f'extui {{d}}, {{0}}, {n}, 1', v)); c = (1 << (n - 1)) - 1
        if c: w = o(f'addi {{d}}, {{0}}, {c}', w) if c < 128 else o('add {d}, {0}, {1}', w, o('addmi {d}, {0}, 0x4000', o('movi {d}, -1')))
        return o(f'srai {{d}}, {{0}}, {n}', w)
    def sign(v): return o('or {d}, {0}, {1}', o('srai {d}, {0}, 31', v), o('extui {d}, {0}, 31, 1', o('neg {d}, {0}', v)))
    # inverse quantizer
    m = o('srai {d}, {0}, 31', q); level = o('l32i {d}, {0}, 0', t, lat=3); maxsel = o('l32i {d}, {0}, 4', t, lat=3)
    i = o('xor {d}, {0}, {1}', q, m); l = o('addx4 {d}, {0}, {1}', o('addx2 {d}, {0}, {0}', i), level)
    val, fac, off = (o(f'l32i {{d}}, {{0}}, {x}', l, lat=3) for x in (0, 4, 8))
    ph, pl = k.mulsh(dith, fac), k.mull(dith, fac); v = o('sub {d}, {0}, {1}', o('xor {d}, {0}, {1}', val, m), m); v = o('add {d}, {0}, {1}', v, ph)
    up = o('movnez {d}, {1}, {2}', o('extui {d}, {0}, 0, 1', v), o('movi {d}, 1'), o('slli {d}, {0}, 1', pl), tied=0)
    v = clip24(o('add {d}, {0}, {1}', v, o('and {d}, {0}, {1}', up, o('extui {d}, {0}, 31, 1', pl))))
    f = get('factor'); d = o('ssai 19\\n    src {d}, {0}, {1}', k.mulsh(f, v), k.mull(f, v), lat=1)
    c = o('movi {d}, 32620', lat=3); s = o('add {d}, {0}, {1}', k.mull(get('select'), c), off); s = rnd(s, 15)
    s = o('max {d}, {0}, {1}', o('min {d}, {0}, {1}', s, maxsel), o('movi {d}, 0')); put(s, 'select')
    e = o('l32i {d}, {0}, 0', o('addx4 {d}, {0}, {1}', o('extui {d}, {0}, 3, 5', s), o('movi {d}, aptx_factors', lat=3)), lat=3)
    put(o('ssr {1}\\n    srl {d}, {0}', e, o('srai {d}, {0}, 8', o('sub {d}, {0}, {1}', maxsel, s))), 'factor')
    # two-pole predictor
    sg = sign(o('add {d}, {0}, {1}', d, get('difference'))); s0, s1 = get('sign0'), get('sign1'); same0, same1 = k.mull(sg, s0), k.mull(sg, s1)
    put(s1, 'sign0'); put(o('or {d}, {0}, {1}', sg, o('movi {d}, 1')), 'sign1')
    w0, w1 = get('s0'), get('s1')
    a = rnd(o('neg {d}, {0}', k.mull(same1, w1)), 1); r = o('slli {d}, {0}, 20', o('movi {d}, 1'))
    a = o('max {d}, {0}, {1}', o('min {d}, {0}, {1}', a, r), o('neg {d}, {0}', r)); a = o('slli {d}, {0}, 8', o('srai {d}, {0}, 4', a))
    n0 = o('sub {d}, {0}, {1}', o('slli {d}, {0}, 8', w0), o('slli {d}, {0}, 1', w0)); n0 = o('add {d}, {0}, {1}', n0, o('slli {d}, {0}, 23', same0)); n0 = rnd(o('add {d}, {0}, {1}', n0, a), 8)
    r3 = o('slli {d}, {0}, 20', o('movi {d}, 3')); n0 = o('max {d}, {0}, {1}', o('min {d}, {0}, {1}', n0, r3), o('neg {d}, {0}', r3)); put(n0, 's0')
    n1 = o('sub {d}, {0}, {1}', o('slli {d}, {0}, 8', w1), w1); n1 = rnd(o('add {d}, {0}, {1}', n1, o('slli {d}, {0}, 22', o('addx2 {d}, {0}, {0}', same1))), 8)
    rr = o('sub {d}, {0}, {1}', o('slli {d}, {0}, 18', o('movi {d}, 15')), n0); n1 = o('max {d}, {0}, {1}', o('min {d}, {0}, {1}', n1, rr), o('neg {d}, {0}', rr)); put(n1, 's1')
    # last is stored << 8: the low halves of the two products have a free bit for the sum
    x = o('slli {d}, {0}, 8', clip24(o('add {d}, {0}, {1}', d, get('predicted')))); y = get('last'); put(x, 'last')
    ph = o('add {d}, {0}, {1}', k.mulsh(n0, y), k.mulsh(n1, x)); pl = o('add {d}, {0}, {1}', o('srli {d}, {0}, 1', k.mull(n0, y)), o('srli {d}, {0}, 1', k.mull(n1, x)))
    k.st(clip24(o('add {d}, {0}, {1}', o('slli {d}, {0}, 2', ph), o('srli {d}, {0}, 29', pl))), 'a1', 4)
    # history and weights of the adaptive predictor; the order is in the table
    n = o('l32i {d}, {0}, 8', t, lat=3); p = o('addi {d}, {0}, -1', get('pos')); p = o('movltz {d}, {1}, {2}', p, n, p, tied=0) if False else o('mov {d}, {0}\\n    movltz {d}, {1}, {0}', p, n)
    put(p, 'pos'); h = o('addx4 {d}, {0}, a7', p, want='a3'); d4 = o('slli {d}, {0}, 4', d, want='a8'); x1 = o('s32i {0}, {1}, 0', d4, h, dst=False); g = o('addx4 {d}, {0}, {1}', n, h)
    x2 = o('s32i {0}, {1}, 4', d4, g, dst=False); st = o('slli {d}, {0}, 23', sign(d)); c = o('movi {d}, 127')
    o('sub {d}, {0}, {1}', c, st, want='a4'); o('add {d}, {0}, {1}', c, st, want='a5'); o('mov {d}, {0}', n, want='a9')
    return k

def predict():                      # three taps
    k = Kernel(); r = [k.live('a8')]
    for i in range(3): r.append(k.ld('a3', 4 * (i + 1), 'a8' if i == 2 else None))
    for i in range(3):
        w = k.ld('a2', 4 * i); t = k.op('add {d}, {0}, {1}', w, k.op('extui {d}, {0}, 8, 1', w))
        u = k.op('movltz {d}, {1}, {2}', k.op('add {d}, {0}, a4', t), k.op('add {d}, {0}, a5', t), r[i + 1], tied=0)
        v = k.op('sub {d}, {0}, {1}', w, k.op('srai {d}, {0}, 8', u)); k.st(v, 'a2', 4 * i)
        k.acc('a6', k.mulsh(v, r[i])); k.acc('a7', k.op('srli {d}, {0}, 4', k.mull(v, r[i])))
    return k

# ---------------------------------------------------------------- filter: multiply-accumulate schedule
# Two samples per word. A loaded word can be used 3 cycles later. m0/m1 may load another register while they are used, m2/m3 may not:
# words go to m0, m2, m1, m3 in turn.
def macs(odd, rnd):
    lo = lambda k: (f'a{4 + k // 2}', 'lh'[k & 1]); hi = lambda k: (f'a{12 + (k - 3) // 2}', 'lh'[(k - 3) & 1])
    where = lambda k: ((k + odd) >> 1, (k + odd) & 1)
    def words(taps, coef, down):
        W = {}
        for k in taps: w, h = where(k); W.setdefault(w, []).append(('lh'[h],) + coef(k))
        return [(w, W[w]) for w in sorted(W, reverse=down)]
    P = [[('a2', *x) for x in words(range(16), lo, False)], [('a2', *x) for x in words(range(3, 11), hi, True)] + [('a3', *x) for x in words(range(16), lo, False)], [('a3', *x) for x in words(range(3, 11), hi, True)]]
    items = [(p, ptr, w, m) for p, L in enumerate(P) for ptr, w, m in L]; ptr = {'a2': -1, 'a3': -1}; loads = []; dirs = []
    for n, (p, r, w, m) in enumerate(items):      # pointer moves
        up = p == 0 or (p == 1 and r == 'a3'); need = w - 1 if up else w + 1; loads.append((r, 'inc' if up else 'dec', (need - ptr[r]) * 4)); ptr[r] = w
    MR = ['m0', 'm2', 'm1', 'm3']; todo = [list(x[3]) for x in items]; ready = [None] * len(items); hold = {}; nl = 0; out = []; cyc = 0; pas = 0; started = False; moved = False
    left = [sum(len(x[3]) for x in items if x[0] == p) for p in range(3)]
    def target(): return MR[nl % 4]
    while pas < 3:
        cyc += 1; assert cyc < 200
        if left[pas] == 0: out.append(('rsr.acclo', ['a0', 'a2', 'a3'][pas])); pas += 1; started = False; continue
        can = nl < len(items) and (loads[nl][2] == 0 or moved); free = lambda last=None: target() not in hold or not todo[hold[target()]] or (last is not None and hold[target()] == last and len(todo[last]) == 1)
        c = [n for n in range(nl) if items[n][0] == pas and todo[n] and ready[n] <= cyc]; best = None
        if c:
            da = [n for n in c if MR.index(MR[n % 4]) % 2 == 0]; good = [n for n in da if can and started and free(n)]
            n = rnd.choice(good) if good and rnd.random() < .95 else rnd.choice(c); h, r, s = todo[n].pop(rnd.randrange(len(todo[n]))); mr = MR[n % 4]; ad = mr in ('m2', 'm3'); left[pas] -= 1
            ins = ('mula' if started else 'mul') + (f'.ad.{s}{h}' if ad else f'.da.{h}{s}'); args = f'{r}, {mr}' if ad else f'{mr}, {r}'
            if not ad and started and can and (target() not in hold or not todo[hold[target()]]):
                a, dr, _ = loads[nl]; out.append((f'{ins}.ld{dr}', f'{target()}, {a}, {args}')); hold[target()] = nl; ready[nl] = cyc + 3; nl += 1; moved = False
            else: out.append((ins, args))
            started = True
        elif can and free(): a, dr, _ = loads[nl]; out.append((f'ld{dr}', f'{target()}, {a}')); hold[target()] = nl; ready[nl] = cyc + 3; nl += 1; moved = False
        elif nl < len(items) and not can: out.append(('addi', f'{loads[nl][0]}, {loads[nl][0]}, {loads[nl][2]}')); moved = True
        else: out.append(('nop', ''))
    return cyc, out
def best_macs(odd): rnd = random.Random(5); return min((macs(odd, rnd) for _ in range(20000)), key=lambda x: x[0])

def main():
    lic = open(sys.argv[1]).read().split('*/')[0] + '*/\n'
    cb, b = schedule(band(), ['a3', 'a4', 'a5', 'a6', 'a8', 'a9', 'a10', 'a11', 'a12', 'a13', 'a14', 'a15'], 6000); print('band', len(b), cb)
    cp, p = schedule(predict(), [f'a{i}' for i in range(8, 16)], 20000); print('predict', len(p), cp)
    b = [x for l in b for x in l.replace('\\n', '\n').split('\n')]; b = [x.strip() for x in b]
    body = text(p) + '    addi    a2, a2, 12\n    addi    a3, a3, 12\n'
    s = lic + '''/* aptX inner loops for the Xtensa LX6 (ESP32), written by codecs/tools/gen_aptx_lx6.py. Same results as aptx_kernels.c.
 * Everything runs from flash through the instruction cache. */
#if defined(__XTENSA__)
    .text

/* void aptx_band(aptx_band_t *b, int32_t q, int32_t dither, const aptx_band_table_t *t, int32_t *weight, int32_t *history)
 * Inverse quantizer and two-pole predictor, then the adaptive predictor: a2 weights, a3 history, sum = a6 * 2^28 + a7 (the low part takes
 * 12 products before its carries must move up), a4 / a5 = 127 -+ step. Stack: 0 b, 4 slow part of the prediction, 8 weights. */
    .align  4
    .literal_position
    .global aptx_band
    .type   aptx_band, @function
aptx_band:
    entry   a1, 48
    movi    a14, 0x7fffff
    s32i    a2, a1, 0
    s32i    a6, a1, 8
    movi    a15, -1
    xor     a15, a14, a15
''' + text(b) + '''    l32i    a2, a1, 8
    movi    a6, 0
    movi    a7, 0
    movi    a11, 4
    blti    a9, 16, .Lband_last
    loop    a11, .Lband_a
''' + body + '''.Lband_a:
    srli    a9, a7, 28
    slli    a7, a7, 4
    add     a6, a6, a9
    srli    a7, a7, 4
    movi    a9, 12
    movi    a11, 4
.Lband_last:                        /* 6 or 12 taps */
    movi    a10, 2
    addi    a9, a9, -12
    movnez  a11, a10, a9
    loop    a11, .Lband_b
''' + body + '''.Lband_b:
    slli    a6, a6, 6
    srli    a7, a7, 22
    movi    a14, 0x7fffff
    add     a6, a6, a7
    l32i    a8, a1, 4
    min     a6, a6, a14
    movi    a15, -1
    xor     a15, a14, a15
    max     a6, a6, a15
    l32i    a2, a1, 0
    add     a8, a8, a6
    min     a8, a8, a14
    max     a8, a8, a15
    s32i    a6, a2, 28
    s32i    a8, a2, 32
    retw
    .size   aptx_band, .-aptx_band

/* void aptx_filter(const uint32_t *coeff, const int16_t *const *signal, int32_t *out, int count, int shift)
 * Signal and coefficients are split at bit 9, so a tap needs up to four 16 x 16 bit products of three different weights. The multiplier
 * has one sum register:
 *   1. low  * low part of all 16                               weight 1
 *   2. low * high part of 3..10, high * low part of all 16     weight 2^9
 *   3. high * high part of 3..10                               weight 2^18
 * Two samples per word; all signals of a call start at an even or all at an odd sample. a4..a11 low parts, a12..a15 high parts, a2 / a3
 * low / high samples, SAR = shift - 18. Stack: 0 signal list, 4 out, 8 rounding constant, 12 / 16 limits, 20 return address, 24 a4 */
    .align  4
    .literal_position
    .global aptx_filter
    .type   aptx_filter, @function
aptx_filter:
    entry   a1, 64
    addi    a6, a6, -18
    ssr     a6
    movi    a8, 3                   /* half - 1 = 3 (shift 21) or 7 (shift 22) */
    movi    a9, 7
    addi    a6, a6, -3
    movnez  a8, a9, a6
    s32i    a0, a1, 20
    s32i    a3, a1, 0
    s32i    a4, a1, 4
    s32i    a8, a1, 8
    movi    a8, 0x7fffff
    movi    a9, -1
    s32i    a8, a1, 12
    xor     a8, a8, a9
    s32i    a8, a1, 16
    l32i    a3, a3, 0
    extui   a3, a3, 1, 1
    s32i    a3, a1, 28
    mov     a3, a5
''' + text([f'l32i a{4 + i}, a2, {4 * i}' for i in range(12)]) + '''    s32i    a4, a1, 24
    l32i    a2, a1, 28
    bnez    a2, .Lodd
'''
    for odd in (0, 1):
        c, m = best_macs(odd); print('filter', 'odd' if odd else 'even', c, 'cycles', sum(x[0].startswith('mul') for x in m), 'products')
        s += f'''{".Lodd:" + chr(10) if odd else ""}    loop    a3, .Lfilter_end{odd}
    l32i    a3, a1, 0
    l32i    a2, a3, 0
    addi    a3, a3, 4
    s32i    a3, a1, 0
    addi    a2, a2, {-6 if odd else -4}
    addi    a3, a2, 64
''' + ''.join(f'    {a:22s} {b}'.rstrip() + '\n' for a, b in m) + f'''    extui   a4, a0, 0, 9
    srai    a0, a0, 9
    add     a2, a2, a0              /* bits 9 and up */
    movi    a0, 1
    or      a4, a4, a2
    extui   a4, a4, 0, 9            /* bits below 18: only zero or not matters */
    srai    a2, a2, 9
    add     a2, a2, a3              /* bits 18 and up */
    sra     a3, a2
    extui   a3, a3, 0, 1
    movnez  a3, a0, a4              /* exactly one half: to even */
    l32i    a0, a1, 8
    add     a2, a2, a3
    l32i    a4, a1, 12
    l32i    a3, a1, 16
    add     a2, a2, a0
    sra     a2, a2
    l32i    a0, a1, 4
    min     a2, a2, a4
    max     a2, a2, a3
    l32i    a4, a1, 24
    s32i    a2, a0, 0
    addi    a0, a0, 4
    s32i    a0, a1, 4
.Lfilter_end{odd}:
    l32i    a0, a1, 20
    retw
'''
    s += '    .size   aptx_filter, .-aptx_filter\n#endif\n'; open(sys.argv[2], 'w', newline='\n').write(s)
if __name__ == '__main__': main()
