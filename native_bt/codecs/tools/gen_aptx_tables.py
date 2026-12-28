"""Writes the constant tables of the aptX decoder in the form the decoder reads them.
usage: gen_aptx_tables.py <freeaptx.c> <out.c>"""
import re, sys
s = open(sys.argv[1], encoding='utf-8').read(); T = {}
for m in re.finditer(r'(\w+)\[(?:\d+|\w+)\]\s*=\s*\{([^{}]*)\};', s): T[m[1]] = [int(x) for x in re.findall(r'-?\d+', m[2])]
Q = {}
for m in re.finditer(r'aptx_qmf_(\w+)_coeffs\[NB_FILTERS\]\[FILTER_TAPS\]\s*=\s*\{(.*?)\n\};', s, re.S):
    v = [int(x) for x in re.findall(r'-?\d+', m[2])]; assert len(v) == 32 and v[16:] == v[15::-1]; Q[m[1]] = v[:16]
o = '''/* Constant tables of the aptX decoder (written by gen_aptx_tables.py from freeaptx.c).
 * freeaptx: Copyright (C) 2017 Aurelien Jacobs, (C) 2018-2020 Pali Rohar, (C) 2021 Hunter Wardlaw; LGPL 2.1 or later. */
#include "aptx_tables.h"

'''
FM = {'LF': 0x11FF, 'MLF': 0x14FF, 'MHF': 0x16FF, 'HF': 0x15FF}; OR = {'LF': 24, 'MLF': 12, 'MHF': 6, 'HF': 12}; rows = []
for hd in ('', 'hd_'):
    r = []
    for b in FM:
        i, d, f = (T[f'{hd}{n}_{b}'] for n in ('quantize_intervals', 'invert_quantize_dither_factors', 'quantize_factor_select_offset')); n = len(i); assert len(d) == len(f) == n and min(i[1:]) > 0
        # the reader uses entry |q| + 1; entry 0 is never read
        o += f'static const aptx_level_t {hd}{b.lower()}[{n - 1}] = {{\n' + ''.join('    ' + ', '.join(f'{{{i[k] // 2}, {d[k]}, {f[k] * 32768}}}' for k in range(a, min(a + 4, n))) + ',\n' for a in range(1, n, 4)) + '};\n'
        r.append(f'{{{hd}{b.lower()}, 0x{FM[b]:X}, {OR[b]}}}')
    rows.append('{' + ', '.join(r) + '}')
o += 'const aptx_band_table_t aptx_bands[2][4] = {\n    ' + ',\n    '.join(rows) + ',\n};\n\n'
o += 'const int32_t aptx_factors[32] = {\n' + ''.join('    ' + ', '.join(str(x << 11) for x in T['quantization_factors'][a:a + 8]) + ',\n' for a in range(0, 32, 8)) + '};\n\n'
# filters: low parts of all 16 coefficients (9 bits for number 3..10, everything for the others), then the high parts of 3..10
o += '/* Synthesis filters: 16 low parts (coefficients 3..10: 9 bits, the others whole), then the high parts of 3..10; two per word. */\n'
pk = lambda a: ', '.join(f'0x{(a[k] & 65535) | (a[k + 1] & 65535) << 16:08x}' for k in range(0, len(a), 2))
for n in ('inner', 'outer'):
    c = Q[n]; lo = [x if not 3 <= k <= 10 else x & 511 for k, x in enumerate(c)]; hi = [x >> 9 for x in c[3:11]]
    assert all(-32768 <= x <= 32767 for x in lo + hi) and all(lo[k] + (hi[k - 3] << 9 if 3 <= k <= 10 else 0) == c[k] for k in range(16))
    big = 32768 * sum(map(abs, lo)) + 511 * sum(map(abs, hi)); assert big + 2 ** 22 < 2 ** 31 and 32768 * sum(map(abs, hi)) < 2 ** 30
    o += f'const uint32_t aptx_{n}[12] = {{{pk(lo)},\n    {pk(hi)}}};\n'
open(sys.argv[2], 'w', newline='\n').write(o)
