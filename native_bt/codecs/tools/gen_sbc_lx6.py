"""Writes codecs/sbc/fast/sbc_window.c (constants) and sbc_loops_lx6.S (loops for the Xtensa LX6) from the SBC decoder's synthesis-8-generated.c.
usage: gen_sbc_lx6.py <synthesis-8-generated.c> <out sbc_window.c> <out sbc_loops_lx6.S>
The constants for 4 subbands are in sbc_fast.c.

The original rounds every product of the window on its own: (c x) >> k or (c x) << k. Both are one instruction here: the high word of
(x << 16) (c << (16 - k)), or x (c << k)."""
import re, sys
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path
sys.path.insert(0, str(Path(__file__).parent))
from igen import Kernel, schedule

text = open(sys.argv[1]).read(); body = text[text.index('SynthWindow80_generated('):]; stages = {}
for st, acc, c, i, op, n in re.findall(r'stage (\d) \*/ pcm_([ab]) \+= \(MUL_16S_16S\((-?\d+), buffer\[\s*(\d+)\]\)\)(?: (<<|>>) (\d+))?;', body):
    stages.setdefault(int(st), []).append((acc, int(c), int(i), -int(n) if op == '>>' else int(n or 0)))
assert [len(stages[i]) for i in range(5)] == [9, 20, 20, 20, 5]
OUT = {(0, 'b'): 0, (1, 'a'): 1, (1, 'b'): 7, (2, 'a'): 2, (2, 'b'): 6, (3, 'a'): 3, (3, 'b'): 5, (4, 'a'): 4}
words = [(c << (16 + n) if n < 0 else c << n, i, n < 0, OUT[st, acc]) for st in range(5) for acc, c, i, n in stages[st]]
assert all(-2 ** 31 <= w[0] < 2 ** 31 for w in words)
LICENSE = text[:text.index('*****/') + 6].replace('\r', '')

class K(Kernel):
    def add(s, a, b): return s.op('add {d}, {0}, {1}', a, b)
    def sub(s, a, b): return s.op('sub {d}, {0}, {1}', a, b)
    def srai(s, a, n): return s.op(f'srai {{d}}, {{0}}, {n}', a)
    def st16(s, v, p, o): return s.op(f's16i {{0}}, {p}, {o}', v, dst=False, mem=((p, o), 'w'))
    def scale(s, v, n):                  # (v + 2^(n - 1)) >> n
        return s.srai(s.add(v, s.r15) if n == 16 else s.op(f'addmi {{d}}, {{0}}, {1 << (n - 1)}', v), n)
    def times(s, c, v): return s.op('slli {d}, {0}, 2', s.mulsh(c, v))
    def halve(s, v): return s.srai(s.add(v, s.op('extui {d}, {0}, 31, 1', v)), 1)        # towards zero

def jobs():
    J = {}; ALL = [f'a{i}' for i in range(2, 16)] + ['a0']
    def job(name, k, used): J[name] = (k, [r for r in ALL if r not in used])
    # transform: a2 samples, a3 filter memory, a6 constants
    k = K(); k.r15 = k.ld('a6', 4 * len(words)); C4, C6, Q0, Q1 = [k.ld('a6', 4 * (len(words) + 1 + i)) for i in range(4)]
    x = [k.ld('a2', 4 * i) for i in range(8)]; l = [k.add(x[i], x[7 - i]) for i in range(4)]; m = [k.sub(x[i], x[7 - i]) for i in range(4)]
    s0, s3 = k.add(l[0], l[3]), k.sub(l[0], l[3]); s1, s2 = k.add(l[1], l[2]), k.sub(l[1], l[2]); s2 = k.times(C4, k.add(s2, s3))
    def out(i, v, n): k.st16(k.scale(v, n), 'a3', 2 * i)
    out(0, k.add(s0, s1), 16); out(4, k.sub(s0, s1), 16); out(6, k.sub(s3, s2), 15); out(2, k.add(s3, s2), 16)
    l4, l5, l6, l7 = k.halve(k.add(m[3], m[2])), k.halve(k.add(m[2], m[1])), k.halve(k.add(m[1], m[0])), k.halve(m[0])
    l5 = k.times(C4, l5); t = k.times(C6, k.sub(l6, l4)); l4 = k.sub(k.times(Q0, l4), t); l6 = k.sub(k.times(Q1, l6), t)
    a, b = k.add(l7, l5), k.sub(l7, l5); out(3, k.sub(b, l4), 15); out(5, k.add(b, l4), 15); out(7, k.sub(a, l6), 13); out(1, k.add(a, l6), 15)
    job('dct', k, ('a2', 'a3', 'a4', 'a5', 'a6'))
    for ch in (1, 2):                    # window: a3 filter memory, a4 output, a6 constants
        at = 0
        for st in range(5):
            k = K(); acc = {}; x = {}; high = {}
            for acc_, c, i, n in stages[st]:
                if i not in x: x[i] = k.op(f'l16si {{d}}, a3, {2 * i}', lat=3)
                w = k.ld('a6', 4 * at); at += 1
                if n < 0:
                    if i not in high: high[i] = k.op('slli {d}, {0}, 16', x[i])
                    p = k.mulsh(high[i], w)
                else: p = k.mull(x[i], w)
                acc[acc_] = k.add(acc[acc_], p) if acc_ in acc else p
            for name, v in acc.items():  # / 32768 towards zero, 16-bit limits
                v = k.add(v, k.op('extui {d}, {0}, 17, 15', k.srai(v, 31))); k.op(f's16i {{0}}, a4, {2 * ch * OUT[st, name]}', k.op('clamps {d}, {0}, 15', k.srai(v, 15)), dst=False)
            job(f'win{ch}{st}', k, ('a2', 'a3', 'a4', 'a5', 'a6'))
    # four subbands: a2 samples, a3 filter memory, a6 constants: four of the transform (upper halves), then the window
    k = K(); x = [k.ld('a2', 4 * i) for i in range(4)]; c = [k.ld('a6', 4 * i) for i in range(4)]
    f0, f1, f2, f3 = k.sub(x[0], x[3]), k.add(x[0], x[3]), k.sub(x[1], x[2]), k.add(x[1], x[2]); f9 = k.times(c[2], k.add(f0, f2)); neg = lambda v: k.op('neg {d}, {0}', v)
    p0, p2, p3, p1 = k.scale(k.add(f1, f3), 15), k.scale(k.times(c[0], k.sub(f1, f3)), 15), k.scale(k.add(k.times(c[1], f0), f9), 15), k.scale(k.sub(k.times(c[3], f2), f9), 15)
    y0, y1, y2, y3 = neg(p0), neg(p1), neg(p2), neg(p3)          # the original negates the rounded values
    for i, v in enumerate((p2, p3, None, y3, y2, y1, y0, y1)): k.st16(v if v is not None else k.op('movi {d}, 0'), 'a3', 2 * i)
    job('dct4', k, ('a2', 'a3', 'a4', 'a5', 'a6'))
    P = {0: [(4, 12, 76), (8, 16, -64), (12, 28, 60), (16, 32, -48), (20, 44)], 2: [(2, 78), (6, 14), (10, 62), (14, 30), (18, 46)],
         1: [(1, 1), (3, 77), (5, 13), (7, 65), (9, 17), (11, 61), (13, 29), (15, 49), (17, 33), (19, 45)], 3: [(1, 79), (3, 3), (5, 67), (7, 15), (9, 63), (11, 19), (13, 51), (15, 31), (17, 47), (19, 35)]}
    for ch in (1, 2):
        for part, outs in (('a', (0, 2)), ('b', (1, 3))):
            k = K(); const = {}
            for o in outs:
                total = None
                for c, i, *j in P[o]:
                    if c not in const: const[c] = k.ld('a6', 16 + 4 * c)
                    v = k.op(f'l16si {{d}}, a3, {2 * i}', lat=3)
                    if j: v = (k.add if j[0] > 0 else k.sub)(v, k.op(f'l16si {{d}}, a3, {2 * abs(j[0])}', lat=3))
                    p = k.mull(const[c], v); total = p if total is None else k.add(total, p)
                k.op(f's16i {{0}}, a4, {2 * ch * o}', k.op('clamps {d}, {0}, 15', k.scale(k.op('neg {d}, {0}', total), 15)), dst=False)
            job(f'four{ch}{part}', k, ('a2', 'a3', 'a4', 'a5', 'a6'))
    return J

def work(a):
    name, (k, regs) = a; n = len([o for o in k.ops if o[0]])
    try: c, out = schedule(k, regs, 3000, seed=3)
    except RuntimeError: return name, n, 0, []
    return name, n, c, out

def func(name, body, frame=32): return f'''
    .align  4
    .literal_position
    .global {name}
    .type   {name}, @function
{name}:
    entry   a1, {frame}
{body}    .size   {name}, .-{name}
'''
def main():
    c = LICENSE + '\n/* Generated by codecs/tools/gen_sbc_lx6.py from synthesis-8-generated.c. Do not edit. */\n#include "sbc_fast.h"\n\n/* window, then the constants of the transform: 2^15, cos(pi/4), cos(3 pi/8) .. in Q30 */\n'
    allw = [w[0] for w in words] + [32768, 759250125, 410903207, 581104888, 1402911301]
    c += f'const int32_t sbc_window[{len(allw)}] = {{\n' + ',\n'.join('    ' + ', '.join(map(str, allw[i:i + 10])) for i in range(0, len(allw), 10)) + '\n};\n'
    c += f'#if !defined(__XTENSA__)\n/* position in the filter memory, product rounded down to its high word, output */\nconst signed char sbc_window_use[{len(words)}][3] = {{\n' + ',\n'.join('    ' + ', '.join(f'{{{i}, {int(h)}, {o}}}' for _, i, h, o in words[j:j + 9]) for j in range(0, len(words), 9)) + '\n};\n#endif\n'
    open(sys.argv[2], 'w', newline='\n').write(c)
    R = {}; bad = []
    with ProcessPoolExecutor(12) as ex:
        for name, n, cy, out in ex.map(work, jobs().items()): R[name] = ''.join('    %-7s %s\n' % tuple(l.split(' ', 1)) for l in out); print(f'{name:10s} {n:4d} instructions {cy:4d} cycles' + ('' if out else '   DOES NOT FIT')); bad += [name] * (not out)
    if bad: sys.exit(1)
    KEEP, BACK = '    s32i    a0, a1, 0\n', '    l32i    a0, a1, 0\n    retw\n'
    s = LICENSE + '''
/* SBC decoder: loops for the Xtensa LX6 (ESP32), written by codecs/tools/gen_sbc_lx6.py. Same results as the C versions in sbc_fast.c.
 * Everything runs from flash through the instruction cache. */
#if defined(__XTENSA__)
    .text

/* void sbc_block8(const int32_t *samples, int16_t *memory, int16_t *pcm, int step, const int32_t *window)
 * Eight subband samples to eight output samples, step (1, 2) apart; memory: newest of the ten groups of eight. */
''' + func('sbc_block8', KEEP + R['dct'] + '    beqi    a5, 1, .Lmono\n' + ''.join(R[f'win2{i}'] for i in range(5)) + BACK + '.Lmono:\n' + ''.join(R[f'win1{i}'] for i in range(5)) + BACK)
    s += '''
/* void sbc_block4(const int32_t *samples, int16_t *memory, int16_t *pcm, int step, const int32_t *constants): four subbands */
''' + func('sbc_block4', KEEP + R['dct4'] + '    beqi    a5, 1, .Lmono4\n' + R['four2a'] + R['four2b'] + BACK + '.Lmono4:\n' + R['four1a'] + R['four1b'] + BACK)
    s += '''
/* void sbc_samples(sbc_bits_t *b, const sbc_band_t *band, int bands, int32_t *to, int blocks)
 * band: bits, factor, offset, shift of each subband sample of a block. a7 / a8 current and next word, a9 position, a10 next address */
''' + func('sbc_samples', '''    s32i    a0, a1, 0
    l32i    a10, a2, 0
    l32i    a7, a2, 4
    l32i    a8, a2, 8
    l32i    a9, a2, 12
.Lblock:
    mov     a11, a3
    mov     a12, a4
.Lsample:
    l32i    a13, a11, 0             /* bits */
    ssl     a9
    src     a14, a7, a8
    l32i    a15, a11, 4
    ssl     a13                     /* 0 bits: 0 */
    srl     a14, a14
    l32i    a0, a11, 12
    mull    a14, a14, a15
    l32i    a15, a11, 8
    add     a9, a9, a13
    ssr     a0
    addi    a11, a11, 16
    add     a14, a14, a15
    sra     a14, a14
    addi    a12, a12, -1
    s32i    a14, a5, 0
    addi    a5, a5, 4
    bltui   a9, 32, .Lsame
    l32i    a13, a10, 0
    addi    a9, a9, -32
    mov     a7, a8
    ssai    8
    addi    a10, a10, 4
    srli    a14, a13, 16            /* first byte of the frame is the highest one */
    src     a14, a14, a13
    src     a14, a14, a14
    src     a8, a13, a14
.Lsame:
    bnez    a12, .Lsample
    addi    a6, a6, -1
    bnez    a6, .Lblock
    l32i    a0, a1, 0
    retw
''') + '#endif\n'
    open(sys.argv[3], 'w', newline='\n').write(s)
if __name__ == '__main__': main()
