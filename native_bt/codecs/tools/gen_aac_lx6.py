"""Writes codecs/aac/fast/aac_loops_lx6.S: the loops of aac_synth.c and aac_spectrum.c for the Xtensa LX6 (ESP32).
usage: gen_aac_lx6.py <aac_synth.c (for the license block)> <out>"""
import sys
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path
sys.path.insert(0, str(Path(__file__).parent))
from igen import Kernel, schedule

class K(Kernel):
    def add(s, a, b): return s.op('add {d}, {0}, {1}', a, b)
    def sub(s, a, b): return s.op('sub {d}, {0}, {1}', a, b)
    def srai(s, a, n): return s.op(f'srai {{d}}, {{0}}, {n}', a)
    def abs(s, a): return s.op('abs {d}, {0}', a)
    def less2(s, a, b): return s.sub(a, s.op('slli {d}, {0}, 1', b))         # a - 2 b
    def turn(s, x, p, o):                # radix-4 input rotation, table: cos - sin, sin
        ws, wi = s.ld(p, o), s.ld(p, o + 4); t = s.mulsh(wi, s.add(*x))
        return s.sub(s.mulsh(s.op('addx2 {d}, {0}, {1}', wi, ws), x[0]), t), s.add(s.mulsh(ws, x[1]), t)
    def cld(s, p, o): return s.ld(p, o), s.ld(p, o + 4)
    def cst(s, v, p, o): s.st(v[0], p, o); s.st(v[1], p, o + 4)

SIZES = (4, 8, 16, 32, 128)
def jobs():
    J = {}; ALL = [f'a{i}' for i in range(2, 16)] + ['a0']
    def job(name, k, used, extra=()): J[name] = (k, [r for r in ALL if r not in used])
    k = K()                              # a2 rising, a3 falling values, a4 rotations, SAR: scaling
    a, d, c, b = [k.op('sra {d}, {0}', k.ld(p, o)) for p, o in (('a2', 0), ('a2', 4), ('a3', 0), ('a3', 4))]; r = [k.ld('a4', 4 * i) for i in range(4)]
    t = k.mulsh(r[1], k.add(a, b)); k.st(k.add(k.mulsh(k.less2(r[0], r[1]), a), t), 'a2', 0); k.st(k.sub(k.mulsh(r[0], b), t), 'a2', 4)
    t = k.mulsh(r[3], k.add(c, d)); k.st(k.sub(k.mulsh(r[2], d), t), 'a3', 4); k.st(k.add(k.mulsh(k.less2(r[2], r[3]), c), t), 'a3', 0)
    job('turn_in', k, ('a2', 'a3', 'a4'))
    def four(k, o):
        x = [k.ld('a2', o + 4 * i) for i in range(8)]; f = lambda i, j: (k.add(x[i], x[j]), k.sub(x[i], x[j])); return *f(0, 2), *f(1, 3), *f(4, 6), *f(5, 7)
    k = K(); ar, br, ai, bi, cr, dr, ci, di = four(k, 0)
    for i, v in enumerate((k.add(ar, cr), k.add(ai, ci), k.add(br, di), k.sub(bi, dr), k.sub(ar, cr), k.sub(ai, ci), k.sub(br, di), k.add(bi, dr))): k.st(v, 'a2', 4 * i)
    job('first4', k, ('a2',))
    k = K(); half = k.live('a15', True); ar, br, ai, bi, cr, dr, ci, di = four(k, 32); h = lambda v: k.srai(v, 1)      # second half first, kept in its place
    for i, v in enumerate((h(k.add(ar, cr)), h(k.add(ai, ci)), h(k.sub(ar, cr)), h(k.sub(ai, ci)))): k.st(v, 'a2', 32 + 4 * i)
    a, c, b, d = k.sub(br, di), k.add(br, di), k.add(bi, dr), k.sub(bi, dr)
    for i, v in enumerate((k.sub(a, b), k.add(a, b), k.sub(c, d), k.add(c, d))): k.st(k.mulsh(half, v), 'a2', 48 + 4 * i)
    ar, br, ai, bi, cr, dr, ci, di = four(k, 0); sr, si, ur, ui, tr, ti, vr, vi = [h(v) for v in (k.add(ar, cr), k.add(ai, ci), k.sub(ar, cr), k.sub(ai, ci), k.sub(br, di), k.add(bi, dr), k.add(br, di), k.sub(bi, dr))]
    w = [k.ld('a2', 32 + 4 * i) for i in range(8)]       # wr wi yr yi xr xi zr zi
    for p, q, i, s in ((sr, 0, 0, 1), (si, 1, 1, 1), (ur, 3, 4, 1), (ui, 2, 5, -1), (tr, 4, 6, -1), (ti, 5, 7, -1), (vr, 7, 2, 1), (vi, 6, 3, -1)):
        k.st((k.add if s > 0 else k.sub)(p, w[q]), 'a2', 4 * i); k.st((k.sub if s > 0 else k.add)(p, w[q]), 'a2', 32 + 4 * i)
    job('first8', k, ('a2', 'a15'))
    for n in SIZES:                      # a2 values, a3 rotations; a5 .. a7: rows 1 .. 3 if they are out of reach
        k = K(); row = [('a2', 8 * n * i) for i in range(4)] if n < 128 else [('a2', 0), ('a5', 0), ('a6', 0), ('a7', 0)]
        a = [k.srai(v, 2) for v in k.cld(*row[0])]; b, c, d = [k.turn(k.cld(*row[i]), 'a3', 8 * i - 8) for i in (1, 2, 3)]
        e, f = [(g(a[0], b[0]), g(a[1], b[1])) for g in (k.sub, k.add)]; gr, gi, hr, hi = k.add(c[0], d[0]), k.sub(d[1], c[1]), k.sub(c[0], d[0]), k.add(d[1], c[1])
        k.cst((k.add(e[0], gi), k.add(e[1], hr)), *row[3]); k.cst((k.sub(f[0], gr), k.sub(f[1], hi)), *row[2]); k.cst((k.sub(e[0], gi), k.sub(e[1], hr)), *row[1]); k.cst((k.add(f[0], gr), k.add(f[1], hi)), *row[0])
        job(f'core{n}', k, ('a2', 'a3') + (('a5', 'a6', 'a7') if n == 128 else ()))
    for clip in (0, 1):                  # a2 rising, a3 falling values, a4 next rotation, a8 .. a10: cos + sin, sin, cos - sin of the last one
        k = K(); r0, r1, r2 = k.live('a8'), k.live('a9'), k.live('a10'); a, b, c, d = k.ld('a2', 0), k.ld('a2', 4), k.ld('a3', 0), k.neg(k.ld('a3', 4)) if hasattr(k, 'neg') else None
        n0, n1 = k.op('l32i {d}, a4, 0', lat=3, want='a8'), k.op('l32i {d}, a4, 4', lat=3, want='a9'); n2 = k.op('sub {d}, {0}, {1}', n0, k.op('slli {d}, {0}, 1', n1), want='a10')
        if clip: top, power = k.live('a11', True), k.live('a12', True)
        def out(v, p, o):
            if clip: s = k.srai(v, 31); v = k.op('movnez {d}, {1}, {2}', k.mull(v, power), k.op('xor {d}, {0}, {1}', s, top), k.op('xor {d}, {0}, {1}', s, k.op('sra {d}, {0}', v)), tied=0)
            k.st(v, p, o)
        t = k.mulsh(r1, k.add(a, b)); out(k.sub(t, k.mulsh(r0, b)), 'a3', 4); out(k.add(t, k.mulsh(r2, a)), 'a2', 0)
        t = k.mulsh(n1, k.add(c, d)); out(k.sub(t, k.mulsh(n0, d)), 'a3', 0); out(k.add(t, k.mulsh(n2, c)), 'a2', 4)
        job(f'turn_out{clip}', k, ('a2', 'a3', 'a4', 'a5', 'a8', 'a9', 'a10') + (('a11', 'a12') if clip else ()))
    for ch in (1, 2):                    # a2 rising, a3 falling input; a4, a5 overlap; a6, a7 output; a8, a9 windows (one: the same for both)
        for one in (0, 1):
            k = K(); N = 4
            for i in range(N):
                f = N - 1 - i; a, b = k.ld('a2', 4 * i), k.ld('a3', 4 * f); w = [k.ld('a8', 8 * i), k.ld('a8', 8 * i + 4)]; v = w if one else [k.ld('a9', 8 * i), k.ld('a9', 8 * i + 4)]
                for g, w_, p, o, q, m in ((k.sub, w[0], 'a4', 4 * i, 'a6', i), (k.add, w[1], 'a5', 4 * f, 'a7', f)):
                    y = k.srai(k.op('addi {d}, {0}, 4', g(k.ld(p, o), k.mulsh(w_, a))), 3); k.op(f's16i {{0}}, {q}, {2 * ch * m}', k.op('clamps {d}, {0}, 15', y), dst=False)
                k.st(k.mulsh(v[0], b), 'a5', 4 * f); k.st(k.mulsh(v[1], b), 'a4', 4 * i)
            job(f'window{ch}{one}', k, tuple(f'a{i}' for i in range(2, 9 + (not one))))
    k = K()                              # a2 left, a3 right, a6, a7 masks
    for i in range(4):
        m, s = k.ld('a2', 4 * i), k.ld('a3', 4 * i); a, d = k.add(m, s), k.sub(m, s); k.st(a, 'a2', 4 * i); k.st(d, 'a3', 4 * i); k.acc('a6', k.abs(a), 'or'); k.acc('a7', k.abs(d), 'or')
    job('mid_side', k, ('a2', 'a3', 'a5', 'a6', 'a7'))
    return J
K.neg = lambda s, a: s.op('neg {d}, {0}', a)

def work(a):
    name, (k, regs) = a; n = len([o for o in k.ops if o[0]])
    try: c, out = schedule(k, regs + [o[6] for o in k.ops if o[6]], 1500 if n > 90 else 5000, seed=3)
    except RuntimeError: return name, n, 0, []
    return name, n, c, out

def add(r, n): return f'    addi    {r}, {r}, {n}\n' if -128 <= n < 128 else f'    addmi   {r}, {r}, {(n + 128) >> 8 << 8}\n' + (f'    addi    {r}, {r}, {n - ((n + 128) >> 8 << 8)}\n' if n - ((n + 128) >> 8 << 8) else '')
def func(name, body, frame=32): return f'''
    .align  4
    .literal_position
    .global {name}
    .type   {name}, @function
{name}:
    entry   a1, {frame}
{body}    .size   {name}, .-{name}
'''
KEEP, BACK = '    s32i    a0, a1, 0\n', '    l32i    a0, a1, 0\n    retw\n'

def reader(name, comment, values, body):
    """Codeword loop. a3 search table, a4 output, a5 values left, a6 band table, a7 / a8 current and next word, a9 position, a10 next address,
    a11 mask, a12 symbols; body: from the symbol in a14 (code bits left-justified without the codeword: a13) to the stores"""
    return f'\n{comment}\n' + func(name, f'''    s32i    a0, a1, 0
    s32i    a2, a1, 4
    movi    a11, 0
    blti    a5, 1, .L{name}_none
    movi    a12, raac_huffTabSpec
    l32i    a10, a2, 0
    l32i    a7, a2, 8
    l32i    a8, a2, 12
    l32i    a9, a2, 16
.L{name}:
    ssl     a9
    src     a13, a7, a8             /* next 32 bits */
    mov     a14, a3
    movi    a15, 20
    loop    a15, .L{name}_never
    l32i    a15, a14, 0
    addi    a14, a14, 8
    bgeu    a15, a13, .L{name}_found
.L{name}_never:
    nop                             /* not reached: the last entry fits every code */
.L{name}_found:
    l32i    a15, a14, 4             /* (symbol number - code) * 32 + length */
    addi    a5, a5, -{values}
    ssl     a15
    srl     a14, a13
    srai    a0, a15, 5
    add     a14, a14, a0
    addx2   a14, a14, a12
    l16si   a14, a14, 0
    sll     a13, a13
    extui   a15, a15, 0, 5
    add     a9, a9, a15
{body}    addi    a4, a4, {4 * values}
    bltui   a9, 32, .L{name}_next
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
.L{name}_next:
    bgei    a5, 1, .L{name}
    l32i    a2, a1, 4
    s32i    a10, a2, 0
    s32i    a7, a2, 8
    s32i    a8, a2, 12
    s32i    a9, a2, 16
.L{name}_none:
    mov     a2, a11
    l32i    a0, a1, 0
    retw
''')

def main():
    R = {}; bad = []
    with ProcessPoolExecutor(12) as ex:
        for name, n, c, out in ex.map(work, jobs().items()): R[name] = ''.join('    %-7s %s\n' % tuple(l.split(' ', 1)) for l in out); print(f'{name:10s} {n:4d} instructions {c:4d} cycles' + ('' if out else '   DOES NOT FIT')); bad += [name] * (not out)
    if bad: sys.exit(1)
    lic = open(sys.argv[1], encoding='latin-1').read(); lic = lic[:lic.index('END LICENSE BLOCK ***** */') + 26].replace('\r', '')
    s = lic + '''

/* AAC-LC decoder: loops for the Xtensa LX6 (ESP32), written by codecs/tools/gen_aac_lx6.py. Same results as the C versions in
 * aac_synth.c and aac_spectrum.c. Everything runs from flash through the instruction cache. */
#if defined(__XTENSA__)
    .text
'''
    s += reader('aac_pairs', '/* int aac_pairs(aac_bits_t *b, const aac_code_t *code, int *to, int n, const int *value): codebooks 7 .. 10 */', 2, '''    extui   a15, a14, 10, 2         /* sign bits */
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
''')
    s += reader('aac_pairs_signed', '/* int aac_pairs_signed(...): codebooks 5, 6 */', 2, '''    extui   a0, a14, 5, 5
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
''')
    sign = lambda f, o, last: f'''    extui   a0, a14, {f}, 3
    srai    a15, a13, 31
    addx4   a2, a0, a6
    l32i    a2, a2, 0
''' + ('' if last else '''    slli    a14, a13, 1
''' if 0 else '') + ('' if last else '''    s32i    a14, a1, 8
    slli    a14, a13, 1
    movnez  a13, a14, a0
    l32i    a14, a1, 8
''') + f'''    or      a11, a11, a2
    xor     a2, a2, a15
    sub     a2, a2, a15
    s32i    a2, a4, {o}
'''
    s += reader('aac_quads', '/* int aac_quads(...): codebooks 3, 4 */', 4, '    extui   a15, a14, 12, 3         /* sign bits */\n    add     a9, a9, a15\n' + sign(9, 0, 0) + sign(6, 4, 0) + sign(3, 8, 0) + sign(0, 12, 1))
    s += reader('aac_quads_signed', '/* int aac_quads_signed(...): codebooks 1, 2 */', 4, '''    extui   a0, a14, 9, 3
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
''')
    s += '\n/* void aac_mid_side(int *left, int *right, int n, int *bits): n a multiple of 4 */\n' + func('aac_mid_side', KEEP + '    l32i    a6, a5, 0\n    l32i    a7, a5, 4\n    srli    a4, a4, 2\n    loop    a4, .Lms_end\n' + R['mid_side'] + add('a2', 16) + add('a3', 16) + '.Lms_end:\n    s32i    a6, a5, 0\n    s32i    a7, a5, 4\n' + BACK)
    s += '\n/* void aac_turn_in(int *x, int n, const int *rot, int shift) */\n' + func('aac_turn_in', KEEP + '    ssr     a5\n    addx4   a5, a3, a2\n    srli    a6, a3, 2\n    addi    a3, a5, -8\n    loop    a6, .Lti_end\n' + R['turn_in'] + add('a2', 8) + add('a3', -8) + add('a4', 16) + '.Lti_end:\n' + BACK)
    swap = lambda p, i, q, j: f'''    l32i    a11, {p}, {i}
    l32i    a12, {p}, {i + 4}
    l32i    a13, {q}, {j}
    l32i    a14, {q}, {j + 4}
    s32i    a11, {q}, {j}
    s32i    a12, {q}, {j + 4}
    s32i    a13, {p}, {i}
    s32i    a14, {p}, {i + 4}
'''
    s += '\n/* void aac_reverse(int *x, int half, const unsigned char *order): bit-reversed order, half: words per half */\n' + func('aac_reverse', '''    addx4   a3, a3, a2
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
''' + swap('a7', 0, 'a8', 0) + swap('a7', 8, 'a10', 0) + swap('a9', 0, 'a8', 8) + swap('a9', 8, 'a10', 8) + '''    l8ui    a5, a4, 0
    bnez    a5, .Lrev
.Lrev_one:                          /* 0 first */
    slli    a5, a5, 4
    addi    a4, a4, 1
    add     a7, a2, a5
    add     a9, a3, a5
''' + swap('a7', 8, 'a9', 0) + '''    l8ui    a5, a4, 0
    bnez    a5, .Lrev_one
    retw
''')
    s += '\n/* void aac_first4(int *x, int count) */\n' + func('aac_first4', KEEP + '    loop    a3, .Lf4_end\n' + R['first4'] + add('a2', 32) + '.Lf4_end:\n' + BACK)
    s += '\n/* void aac_first8(int *x, int count) */\n' + func('aac_first8', KEEP + '    movi    a15, 0x5a82799a\n    loop    a3, .Lf8_end\n' + R['first8'] + add('a2', 64) + '.Lf8_end:\n' + BACK)
    body = KEEP + '    s32i    a3, a1, 4\n    s32i    a5, a1, 8\n' + ''.join(f'    beqi    a4, {n}, .Lc4_{n}\n' for n in SIZES[:-1])
    for n in SIZES[::-1]:
        body += f'.Lc4_{n}:\n' + ('    addmi   a5, a2, 1024\n    addmi   a6, a2, 2048\n    addmi   a7, a2, 3072\n' if n == 128 else '') + f'    l32i    a3, a1, 8\n    movi    a4, {n}\n    loop    a4, .Lc4_end{n}\n' + R[f'core{n}'] + add('a2', 8) + (add('a5', 8) + add('a6', 8) + add('a7', 8) if n == 128 else '') + add('a3', 24) + f'.Lc4_end{n}:\n'
        if n < 128: body += f'    l32i    a4, a1, 4\n{add("a2", 24 * n)}    addi    a4, a4, -1\n    s32i    a4, a1, 4\n    bnez    a4, .Lc4_{n}\n'      # 128: one group only
        body += BACK
    s += '\n/* void aac_core4(int *x, int groups, int size, const int *rot): size 4, 8, 16, 32, 128 (one group) */\n' + func('aac_core4', body)
    start = '''    addx4   a7, a3, a2
    srli    a6, a3, 2
    addi    a3, a7, -8
    slli    a5, a5, 2
    l32i    a8, a4, 0
    l32i    a9, a4, 4
    add     a4, a4, a5
    slli    a10, a9, 1
    sub     a10, a8, a10
'''
    step = add('a2', 8) + add('a3', -8) + '    add     a4, a4, a5\n'
    s += '\n/* void aac_turn_out(int *x, int n, const int *rot, int skip) */\n' + func('aac_turn_out', KEEP + start + '    loop    a6, .Lto_end\n' + R['turn_out0'] + step + '.Lto_end:\n' + BACK)
    s += '\n/* void aac_turn_out_shift(int *x, int n, const int *rot, int skip, int shift): with scaling, limited to 30 bits */\n' + func('aac_turn_out_shift', KEEP + '    movi    a12, 1\n    ssl     a6\n    sll     a12, a12\n    movi    a11, 30\n    sub     a11, a11, a6\n    ssr     a11\n    movi    a11, 0x3fffffff\n' + start + '    loop    a6, .Lts_end\n' + R['turn_out1'] + step + '.Lts_end:\n' + BACK)
    body = KEEP + '''    l32i    a10, a2, 32             /* channels */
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
'''
    for ch, one in ((2, 0), (2, 1), (1, 0), (1, 1)):
        body += ('.Lw1:\n    beq     a8, a9, .Lw11\n' if (ch, one) == (1, 0) else f'.Lw{ch}1:\n' if one else '') + f'    loop    a11, .Lw_end{ch}{one}\n' + R[f'window{ch}{one}'] + add('a2', 16) + add('a3', -16) + add('a4', 16) + add('a5', -16) + add('a6', 8 * ch) + add('a7', -8 * ch) + add('a8', 32) + ('' if one else add('a9', 32)) + f'.Lw_end{ch}{one}:\n' + BACK
    s += '\n/* void aac_window(const aac_window_t *w): count a multiple of 4 */\n' + func('aac_window', body)
    open(sys.argv[2], 'w', newline='\n').write(s + '#endif\n')
if __name__ == '__main__': main()
