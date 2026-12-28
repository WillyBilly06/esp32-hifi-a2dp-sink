"""Scheduler and register allocator for straight-line float kernels on the Xtensa LX6 (ESP32).

A kernel is written as a list of float operations (load, add, sub, mul, madd, msub, neg, store). The generator never changes the
operations or what is fused, only their order: it searches for an order with the fewest stalls that fits in 16 float registers.
Measured on the ESP32 at 240 MHz: one instruction per cycle; a float result can be used (or stored) 4 cycles later; lsi: next cycle."""
import random

LAT = {'ld': 1, 'add': 4, 'sub': 4, 'mul': 4, 'madd': 4, 'msub': 4, 'neg': 4, 'mov': 4, 'st': 0, 'reg': 0, 'tr': 4, 'si': 0}

class K:
    def __init__(s): s.ops = []; s.cache = {}
    def _n(s, kind, src, info=None): s.ops.append((kind, tuple(src), info)); return len(s.ops) - 1
    def ld(s, ptr, off, share=False):
        assert 0 <= off <= 1020 and off % 4 == 0, (ptr, off)
        if share and (ptr, off) in s.cache: return s.cache[ptr, off]
        v = s._n('ld', (), (ptr, off))
        if share: s.cache[ptr, off] = v
        return v
    def st(s, v, ptr, off): assert 0 <= off <= 1020 and off % 4 == 0, (ptr, off); return s._n('st', (v,), (ptr, off))
    def add(s, a, b): return s._n('add', (a, b))
    def sub(s, a, b): return s._n('sub', (a, b))
    def mul(s, a, b): return s._n('mul', (a, b))
    def neg(s, a): return s._n('neg', (a,))
    def madd(s, acc, a, b): return s._n('madd', (acc, a, b))  # acc + a*b, one rounding
    def msub(s, acc, a, b): return s._n('msub', (acc, a, b))  # acc - a*b, one rounding
    def trunc(s, a, sc=0): return s._n('tr', (a,), sc)        # float -> integer register
    def sti(s, v, ptr, off): assert 0 <= off <= 1020 and off % 4 == 0, (ptr, off); return s._n('si', (v,), (ptr, off))
    def copy(s, a): return s._n('mov', (a,))
    def reg(s, name): return s._n('reg', (), name)  # value that lives in a fixed register outside the allocator's set
    # complex multiply (ar + i ai)(wr + i wi) exactly as GCC compiles re = ar*wr - ai*wi, im = ar*wi + ai*wr
    def cmul(s, ar, ai, wr, wi):
        re = s.msub(s.mul(ar, wr), ai, wi); im = s.madd(s.mul(ai, wr), ar, wi); return re, im

def schedule(k, regs=16, tries=400, seed=1, live_in=(), memdeps=True, verbose='', aregs=4):
    ops = k.ops; n = len(ops); fixed = {i for i in range(n) if ops[i][0] == 'reg'}; users = [[] for _ in range(n)]; deps = [set() for _ in range(n)]
    for i, (kd, src, info) in enumerate(ops):
        for a in src: users[a].append(i); deps[i].add(a)
    # madd/msub overwrite their accumulator: every other use of that value must come first
    for i, (kd, src, info) in enumerate(ops):
        if kd in ('madd', 'msub'):
            for u in users[src[0]]:
                if u != i:
                    assert not (ops[u][0] in ('madd', 'msub') and ops[u][1][0] == src[0]), f'accumulator {src[0]} used twice; copy it'
                    deps[i].add(u)
    if memdeps:  # a store must follow every load of the same address that comes earlier in program order (and vice versa)
        seen = {}
        for i, (kd, src, info) in enumerate(ops):
            if kd in ('ld', 'st', 'si'):
                for j, kj in seen.get(info, []):
                    if 'ld' not in (kd, kj) or kd != kj: deps[i].add(j)
                seen.setdefault(info, []).append((i, kd))
    succ = [[] for _ in range(n)]
    for i in range(n):
        for d in deps[i]: succ[d].append(i)
    cp = [0] * n
    for i in reversed(range(n)): cp[i] = LAT[ops[i][0]] + max([cp[j] for j in succ[i]], default=0)
    best = None; rnd = random.Random(seed)
    for t in range(tries):
        noise = [0, 1, 2, 4, 8][t % 5]; wreg = rnd.choice([0, 2, 4, 8, 16]); lazy = rnd.choice([0, 1, 2, 3])
        nd = [len(d) for d in deps]; left = [len(set(u)) for u in users]; ready = {i for i in range(n) if nd[i] == 0 and i not in fixed}
        for f in fixed:
            for j in succ[f]:
                nd[j] -= 1
                if nd[j] == 0: ready.add(j)
        avail = [0] * n; cyc = 0; live = 0; alive = 0; order = list(fixed); ok = True; pr = [cp[i] + rnd.random() * noise for i in range(n)]
        while ready:
            cand = None
            for i in ready:
                kd, src, info = ops[i]
                start = max([cyc] + [avail[a] for a in src])
                freed = sum(1 for a in set(src) if left[a] == 1 and a not in fixed and ops[a][0] != 'tr'); need = (kd not in ('st', 'si', 'tr')) - freed
                if live + need > regs or (kd == 'tr' and alive >= aregs): continue
                pen = (start - cyc) * 6 + (wreg * need if live > regs - 5 else 0) + (lazy * 2 if kd == 'ld' else 0)
                # loading a value only helps when a user can run soon
                key = pen - 0.35 * pr[i]
                if cand is None or key < cand[0]: cand = (key, i, start, need)
            if cand is None: ok = False; break
            _, i, start, need = cand; ready.discard(i); order.append(i); live += need; alive += (ops[i][0] == 'tr') - (ops[i][0] == 'si'); cyc = start + 1; avail[i] = start + LAT[ops[i][0]]
            for a in set(ops[i][1]): left[a] -= 1
            for j in succ[i]:
                nd[j] -= 1
                if nd[j] == 0: ready.add(j)
        if ok and (best is None or cyc < best[0]): best = (cyc, order)
        if best and best[0] == n - len(fixed): break
    if best is None: raise RuntimeError(f'{verbose}: no schedule fits in {regs} registers')
    if verbose: print(f'{verbose}: {n - len(fixed)} instructions, {best[0]} cycles')
    return best

def emit(k, order, top=None, anames=()):
    """order -> assembly lines with registers f0..f15"""
    ops = k.ops; last = {}; out = []; free = list(range(15, -1, -1)) if top is None else list(range(top, -1, -1)); reg = {}; afree = list(anames)[::-1]
    for p, i in enumerate(order):
        for a in ops[i][1]: last[a] = p
    for p, i in enumerate(order):
        kd, src, info = ops[i]
        if kd == 'reg': reg[i] = info; continue
        s = [reg[a] if isinstance(reg[a], str) else f'f{reg[a]}' for a in src]
        if kd == 'st': out.append(f'ssi {s[0]}, {info[0]}, {info[1]}')
        elif kd == 'si': out.append(f's32i {s[0]}, {info[0]}, {info[1]}'); afree.append(s[0]); continue
        elif kd in ('madd', 'msub'):
            assert last[src[0]] == p; r = reg[src[0]]; reg[i] = r; out.append(f'{kd}.s f{r}, {s[1]}, {s[2]}')
        for a in set(src):
            if last[a] == p and not isinstance(reg[a], str) and not (kd in ('madd', 'msub') and a == src[0]): free.append(reg[a])
        if kd in ('st', 'madd', 'msub'): continue
        if kd == 'tr': reg[i] = afree.pop(); out.append(f'trunc.s {reg[i]}, {s[0]}, {info}'); continue
        r = free.pop(); reg[i] = r
        if kd == 'ld': out.append(f'lsi f{r}, {info[0]}, {info[1]}')
        else: out.append(f'{kd}.s f{r}, ' + ', '.join(s))
        if i not in last: free.append(r)
    return out
