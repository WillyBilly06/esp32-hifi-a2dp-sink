"""Generates the LX6 assembly of the LDAC inverse transform (N = 128, 256) from its list of float operations.
usage: gen_ldac_fft.py <out.S> [tries]

No operation is fused or reordered in value: the results are bit-identical to the plain C version."""
import sys
from pathlib import Path
sys.path.insert(0, str(Path(__file__).parent))
from concurrent.futures import ProcessPoolExecutor
from xgen import K, schedule, emit

def bf(k, x, y, w, turned=False):
    """x, y complex; t = y reflected by the twiddle (c, s); returns x + t, x - t. turned: twiddle (-s, c) instead."""
    (y0, y1), (c, s) = y, w
    p = k.add(k.mul(y0, c), k.mul(y1, s)); q = k.sub(k.mul(y0, s), k.mul(y1, c))
    if turned: return (k.sub(x[0], q), k.add(x[1], p)), (k.add(x[0], q), k.sub(x[1], p))
    return (k.add(x[0], p), k.add(x[1], q)), (k.sub(x[0], p), k.sub(x[1], q))
def start(k, f, C):
    p, q = k.mul(f[0], C), k.mul(f[1], C); a, b = k.add(p, q), k.sub(p, q)
    return (k.add(a, f[2]), k.add(b, f[3])), (k.sub(f[2], a), k.sub(f[3], b))
def two(k, f, tab):                       # stages 0 and 1 on 8 inputs
    C = k.ld(tab, 0, True); a0, a1 = start(k, f[:4], C); b0, b1 = start(k, f[4:], C); w = lambda: (k.ld(tab, 4, True), k.ld(tab, 8, True))
    y0, y2 = bf(k, a0, b0, w()); y1, y3 = bf(k, a1, b1, w(), True); return [y0, y1, y2, y3]

def inputs(N):
    """input lines of one group: U = rising with r, D = falling with r"""
    h, q = N // 2, N // 4; g = lambda a, first: [first(h - 1 - a), first(h + a), first(a), first(N - 1 - a)]
    L = [('D', h - 1), ('U', h), ('U', 0), ('D', N - 1), ('U', q), ('D', N - 1 - q), ('D', q - 1), ('U', N - q)]
    if N == 256: L += [('U', 96), ('D', 159), ('D', 31), ('U', 224), ('D', 95), ('U', 160), ('U', 32), ('D', 223)]
    return L

def jobs():
    J = {}
    def load(k, N, lines): return [k.ld(f'{p}{o >> 7}', 8 * (o & 127)) for p, o in lines]      # two bytes of pointer range: 128 lines of 8 bytes
    L = inputs(256)              # the first half of a group goes through memory, the second one stays in registers
    a = K(); r = two(a, load(a, 256, L[:8]), 'T')
    for j in range(4): a.st(r[j][0], 'W', 8 * j); a.st(r[j][1], 'W', 8 * j + 4)
    J['p8a'] = a
    b = K(); r = two(b, load(b, 256, L[8:]), 'T')
    for j in range(4):
        x = (b.ld('W', 8 * j), b.ld('W', 8 * j + 4)); w = (b.ld('T', 12 + 8 * (j & 1), True), b.ld('T', 16 + 8 * (j & 1), True))
        y0, y1 = bf(b, x, r[j], w, j >= 2)
        b.st(y0[0], 'W', 8 * j); b.st(y0[1], 'W', 8 * j + 4); b.st(y1[0], 'W', 32 + 8 * j); b.st(y1[1], 'W', 36 + 8 * j)
    J['p8b'] = b
    k = K(); r = two(k, load(k, 128, inputs(128)), 'T')
    for j in range(4): k.st(r[j][0], 'W', 8 * j); k.st(r[j][1], 'W', 8 * j + 4)
    J['p4'] = k
    for m in (4, 8, 16, 32):              # two radix-2 stages with m and 2m points between the partners
        k = K(); x = [(k.ld('W', 8 * m * q), k.ld('W', 8 * m * q + 4)) for q in range(4)]; w1 = (k.ld('T', 0), k.ld('T', 4)); w2 = (k.ld('T', 8), k.ld('T', 12))
        a0, a1 = bf(k, x[0], x[1], w1); b0, b1 = bf(k, x[2], x[3], w1); y0, y2 = bf(k, a0, b0, w2); y1, y3 = bf(k, a1, b1, w2, True)
        for q, y in enumerate((y0, y1, y2, y3)): k.st(y[0], 'W', 8 * m * q); k.st(y[1], 'W', 8 * m * q + 4)
        J[f'mid{m}'] = k
    # last rotation, window, overlap, PCM: WU/WD work rising/falling, T constants, L overlap, PU/PD output rising/falling; f15 = 0.5
    k = K(); half = k.reg('f15'); y = {}
    for wp, o, sg in (('WU', 0, 0), ('WD', 0, 1)):
        r, i, c, s = k.ld(wp, o), k.ld(wp, o + 4), k.ld('T', 8 * sg), k.ld('T', 8 * sg + 4)
        y['even', sg] = k.add(k.mul(s, i), k.mul(c, r)); y['odd', sg] = k.sub(k.mul(s, r), k.mul(i, c))
    U = [y['even', 1], y['odd', 0]]; new = [y['even', 0], y['odd', 1]]; old = [k.ld('L', 4), k.ld('L', 0)]
    for t in (0, 1):
        wa, wb = k.ld('T', 16 + 8 * t), k.ld('T', 20 + 8 * t)
        lo = k.sub(k.mul(U[t], wa), k.mul(wb, old[t])); hi = k.add(k.mul(wa, old[t]), k.mul(U[t], wb))
        k.sti(k.trunc(k.add(lo, half)), 'PD', 8 * t); k.sti(k.trunc(k.sub(half, hi)), 'PU', 8 * (1 - t))
    k.st(new[0], 'L', 0); k.st(new[1], 'L', 4); J['synth'] = k
    return J

def work(a):
    name, k, tries = a; syn = name == 'synth'; c, o = schedule(k, 15 if syn else 16, tries * (10 if len(k.ops) < 80 else 3), seed=11, aregs=3)
    return name, len(k.ops) - syn, c, emit(k, o, 14 if syn else 15, ('a8', 'a9', 'a10'))

HEAD = '''/* LDAC inverse transform for the Xtensa LX6 (ESP32), N = 128 and 256.
 * Written by codecs/tools/gen_ldac_fft.py: the float operations of ldac_kernels.c in an order that leaves almost no pipeline stalls
 * and keeps everything in the 16 float registers. Nothing is fused, so the results are bit-identical. */
#if defined(__XTENSA__)
    .text
'''
def func(name, body, frame=32): return f'''    .align  4
    .global {name}
    .type   {name}, @function
{name}:
    entry   a1, {frame}
{body}    retw
    .size   {name}, .-{name}
'''
def main():
    tries = int(sys.argv[2]) if len(sys.argv) > 2 else 200; J = jobs(); R = {}
    with ProcessPoolExecutor(12) as ex:
        for name, n, c, lines in ex.map(work, [(n, k, tries) for n, k in J.items()]): R[name] = (n, c, lines); print(f'{name:6s} {n:4d} instructions {c:4d} cycles')
    c = {n: v[1] for n, v in R.items()}
    print('N=256 about', 16 * (c['p8a'] + c['p8b'] + 9) + 4 * (8 * (c['mid8'] + 2) + 6) + 32 * (c['mid32'] + 2) + 64 * (c['synth'] + 6), 'N=128 about', 16 * (c['p4'] + 8) + 4 * (4 * (c['mid4'] + 2) + 6) + 16 * (c['mid16'] + 2) + 32 * (c['synth'] + 6))
    def b(name, **m):
        out = []
        for l in R[name][2]:
            op, rest = l.split(' ', 1); a = [m.get(x.strip(), x.strip()) for x in rest.split(',')]; out.append(f'    {op:7s} {", ".join(a)}\n')
        return ''.join(out)
    s = HEAD
    grp = lambda N: f'''    /* group: its lines are r above / r below fixed positions, r in bit-reversed order */
    l8ui    a8, a5, 0
    addi    a5, a5, 1
    addx8   a9, a8, a2
    slli    a8, a8, 3
    sub     a10, a2, a8
'''
    s += '''
/* void ldac_fft_256(const float *spec, float *work, const float *tab, const uint8_t *order)  spec: every second float */
''' + func('ldac_fft_256', '    movi    a7, 16\n    mov     a6, a3\n    loop    a7, .Lf256_end\n' + grp(256) + '    addmi   a11, a9, 1024\n    addmi   a12, a10, 1024\n'
        + b('p8a', U0='a9', D0='a10', U1='a11', D1='a12', T='a4', W='a3') + b('p8b', U0='a9', D0='a10', U1='a11', D1='a12', T='a4', W='a3') + '''    addi    a3, a3, 64
.Lf256_end:
    addi    a4, a4, 32
    movi    a7, 4                   /* stages 3 and 4 */
    mov     a3, a6
    movi    a8, 8
.Lf256_mid:
    mov     a9, a4
    loop    a8, .Lm8_end
''' + b('mid8', W='a3', T='a9') + '''    addi    a9, a9, 16
    addi    a3, a3, 8
.Lm8_end:
    addi    a7, a7, -1
    addi    a3, a3, 96
    addi    a3, a3, 96
    bnez    a7, .Lf256_mid
    movi    a8, 32                  /* stages 5 and 6 */
    loop    a8, .Lm32_end
''' + b('mid32', W='a6', T='a9') + '''    addi    a9, a9, 16
    addi    a6, a6, 8
.Lm32_end:
''')
    s += '''
/* void ldac_fft_128(const float *spec, float *work, const float *tab, const uint8_t *order) */
''' + func('ldac_fft_128', '    movi    a7, 16\n    mov     a6, a3\n    loop    a7, .Lf128_end\n' + grp(128)
        + b('p4', U0='a9', D0='a10', T='a4', W='a3') + '''    addi    a3, a3, 32
.Lf128_end:
    addi    a4, a4, 16
    movi    a7, 4                   /* stages 2 and 3 */
    mov     a3, a6
    movi    a8, 4
.Lf128_mid:
    mov     a9, a4
    loop    a8, .Lm4_end
''' + b('mid4', W='a3', T='a9') + '''    addi    a9, a9, 16
    addi    a3, a3, 8
.Lm4_end:
    addi    a7, a7, -1
    addi    a3, a3, 96
    bnez    a7, .Lf128_mid
    movi    a8, 16                  /* stages 4 and 5 */
    loop    a8, .Lm16_end
''' + b('mid16', W='a6', T='a9') + '''    addi    a9, a9, 16
    addi    a6, a6, 8
.Lm16_end:
''')
    s += '''
/* void ldac_synth(const float *work, const float *tab, float *overlap, int32_t *pcm, int n)
 * Last rotation, window, overlap-add and conversion of n = 128 or 256 samples; pcm: every second word. */
''' + func('ldac_synth', '''    addx4   a7, a6, a2
    addi    a7, a7, -8              /* work, last pair */
    addx4   a11, a6, a5             /* pcm + n/2 samples: rising */
    addi    a12, a11, -16           /* falling */
    movi    a8, 63
    slli    a8, a8, 24              /* 0.5 */
    wfr     f15, a8
    srli    a6, a6, 2
    loop    a6, .Lsyn_end
''' + b('synth', WU='a2', WD='a7', T='a3', L='a4', PU='a11', PD='a12') + '''    addi    a2, a2, 8
    addi    a7, a7, -8
    addi    a3, a3, 32
    addi    a4, a4, 8
    addi    a11, a11, 16
    addi    a12, a12, -16
.Lsyn_end:
''')
    s += '#endif\n'
    if len(sys.argv) > 1: open(sys.argv[1], 'w', newline='\n').write(s)
if __name__ == '__main__': main()
