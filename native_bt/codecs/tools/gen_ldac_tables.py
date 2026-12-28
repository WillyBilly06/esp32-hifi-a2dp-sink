"""Writes the constant tables of the LDAC decoder in the order the decoder reads them.
usage: gen_ldac_tables.py <folder of the original LDAC sources> <out.c>"""
import re, struct, sys
def f32(x): return struct.unpack('<f', struct.pack('<f', x))[0]
def bits(x): return struct.unpack('<I', struct.pack('<f', x))[0]
def read(path):
    s = open(path).read(); T = {}
    for m in re.finditer(r'(\w+)\s*((?:\[[^\]]*\])+)\s*=\s*\{(.*?)\};', s, re.S):
        body = re.sub(r'/\*.*?\*/|//[^\n]*', '', m[3], flags=re.S); body = re.sub(r'_scalar\(|\)', '', body)
        v = re.findall(r'(?<![\w.])-?(?:0x[0-9a-fA-F]+|\d+\.?\d*(?:e[-+]?\d+)?)', body)
        if v: T[m[1]] = [f32(float(x)) if '.' in x or ('e' in x and 'x' not in x) else int(x, 0) for x in v]
    return T
src, out = sys.argv[1], sys.argv[2]; S = read(src + '/tables_sigproc_ldac.o.c'); T = read(src + '/tables_ldac.o.c')
def ffmt(v, per=8): return ''.join('    ' + ', '.join(x.hex() + 'f' for x in v[i:i + per]) + ',\n' for i in range(0, len(v), per))
def ifmt(v, per=24, f=str): return ''.join('    ' + ', '.join(f(x) for x in v[i:i + per]) + ',\n' for i in range(0, len(v), per))
o = '''/* Constant tables of the LDAC decoder (written by gen_ldac_tables.py from the tables of the original decoder). */
#include "ldac_tables.h"

/* Transform constants in reading order: first stages, pairs of radix-2 stages (one twiddle each; the second one of a pair of partners is
 * the same turned by 90 degrees), then for every synthesis step two rotations and two window pairs. */
'''
orders = []
for fs, N in (('1fs', 128), ('2fs', 256)):
    c, s, w, rp = (S[f'sa_{n}_{fs}_ldac'] for n in ('wcos', 'wsin', 'bwin', 'rev_perm'))
    tw = lambda i, k: [c[(1 << i) - 1 + k], s[(1 << i) - 1 + k]]
    L = {128: 7, 256: 8}[N]
    for i in range(1, L - 1):
        for k in range(1 << (i - 1)): a, b = tw(i, k), tw(i, k + (1 << (i - 1))); assert b == [-a[1], a[0]]
    assert c[0] == s[0]
    if N == 256: v = [c[0]] + tw(1, 0) + tw(2, 0) + tw(2, 1) + [0.0]; pairs = (3, 5)
    else: v = [c[0]] + tw(1, 0) + [0.0]; pairs = (2, 4)
    for i in pairs:
        for k in range(1 << i): v += tw(i, k) + tw(i + 1, k)
    p = N // 2 - 1; h = N // 2
    for i in range(N // 4):
        j = h - 1 - i; t = h - 2 - 2 * i; v += [c[p + i], s[p + i], c[p + j], s[p + j], w[t], w[N - 1 - t], w[t + 1], w[N - 2 - t]]
    o += f'const float ldac_tab_{N}[{len(v)}] = {{\n{ffmt(v)}}};\n'; print(N, len(v), 'floats')
    B = N // 16; orders.append([rp[B * g + 2] for g in range(16)])
    # check the input permutation against the pattern the kernels use
    for g in range(16):
        r = orders[-1][g]; q = N // 4; e = [h - 1 - r, h + r, r, N - 1 - r, q + r, N - 1 - q - r, q - 1 - r, N - q + r]
        if N == 256: e += [96 + r, 159 - r, 31 - r, 224 + r, 95 - r, 160 + r, 32 + r, 223 - r]
        assert rp[B * g:B * g + B] == e, (N, g)
assert orders[0] == orders[1]
o += f'const uint8_t ldac_order[16] = {{\n{ifmt(orders[0])}}};\n\n'
iqf, sf, rsf, wl = S['ga_iqf_ldac'], S['ga_sf_ldac'], S['ga_rsf_ldac'], T['ga_wl_ldac']
assert all(sf[i] == 2.0 ** (i - 15) for i in range(32)) and wl == [0] + list(range(2, 17))
# value = top-aligned integer * step; step = iqf * 2^(scale factor - 15) * 2^16 (PCM scale) * 2^(bits - 32)
q = [0] + [bits(f32(iqf[i] * 2.0 ** (1 + (8 if i == 1 else wl[i]) - 32))) for i in range(1, 16)]
r = [bits(f32(f32(rsf[15] * iqf[i]) * 2.0 ** (1 - 32))) for i in range(16)]
o += '/* Quantizer steps as float bits, for scale factor 0 and values aligned to the top of a word (1: three-level values in the top byte);\n * the scale factor is added to the exponent. ldac_rstep: the same for the residual, without the word length. */\n'
o += f'const uint32_t ldac_step[16] = {{\n{ifmt(q, 8, lambda x: f"0x{x:08x}")}}};\nconst uint32_t ldac_rstep[16] = {{\n{ifmt(r, 8, lambda x: f"0x{x:08x}")}}};\n'
d4 = T['gaa_4dimdec_spec_ldac']; d2 = T['gaa_2dimdec_spec_ldac']; pk = lambda v: sum((x & 255) << (8 * i) for i, x in enumerate(v))
assert len(d4) == 324 and len(d2) == 16
o += '/* Three-level values: four (or two) signed bytes per code, first one lowest. */\n'
o += f'const uint32_t ldac_quad[81] = {{\n{ifmt([pk(d4[i:i + 4]) for i in range(0, 324, 4)], 8, lambda x: f"0x{x:08x}")}}};\nconst uint32_t ldac_duo[8] = {{\n{ifmt([pk(d2[i:i + 2]) for i in range(0, 16, 2)], 8, lambda x: f"0x{x:04x}")}}};\n\n'
o += f'const uint8_t ldac_qu_lines[34] = {{\n{ifmt(T["ga_nsps_ldac"])}}};\nconst uint8_t ldac_band_qus[17] = {{\n{ifmt(T["ga_nqus_ldac"])}}};\n'
W = T['gaa_sfcwgt_ldac']; n = len(W) // 8; o += f'const uint8_t ldac_sf_weight[8][{n}] = {{\n' + ''.join('    {' + ', '.join(map(str, W[i * n:i * n + n])) + '},\n' for i in range(8)) + '};\n'
G = T['gaa_resamp_grad_ldac']; print('weights', n, 'grad', len(G)); g = 50; assert len(G) == 2500
# triangular: row r uses r + 1 values
o += '/* Gradient shapes: row n - 1 has n values and starts at n (n - 1) / 2. */\n' + f'const uint8_t ldac_grad_shape[{g * (g - 1) // 2 + g}] = {{\n{ifmt([G[(k - 1) * g + i] for k in range(1, g + 1) for i in range(k)])}}};\n'
o += '\n/* Scale factor codes: symbol by the next maxlen bits, code length by symbol. */\n'
raw = open(src + '/tables_ldac.o.c').read()
for kind, lens in (('sf0', (3, 4, 5, 6)), ('sf1', (2, 3, 4, 5))):
    for b in lens:
        hc = T[f'sa_hc_{kind}_blen{b}_ldac']; dec = T[f'sa_hc_{kind}_blen{b}_dec_ldac']; ln = hc[1::2]
        o += f'static const uint8_t {kind}_{b}_sym[{len(dec)}] = {{\n{ifmt(dec)}}};\nstatic const uint8_t {kind}_{b}_len[{len(ln)}] = {{\n{ifmt(ln)}}};\n'; assert len(hc) == 2 << b
        assert all(ln[dec[i]] <= {4: 2, 64: 6, 256: 8}[len(dec)] for i in range(len(dec)))
    o += f'const ldac_code_t ldac_{kind}[4] = {{' + ', '.join(f'{{{kind}_{b}_sym, {kind}_{b}_len, {[2, 6, 8][[4, 64, 256].index(len(T[f"sa_hc_{kind}_blen{b}_dec_ldac"]))]}}}' for b in lens) + '};\n'
    m = re.search(r'ga_hcdec_' + kind + r'_ldac\[.*?=\s*\{(.*?)\};', raw, re.S)[1]; print(kind, re.sub(r'\s+', ' ', m))
open(out, 'w', newline='\n').write(o)
