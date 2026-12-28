"""Scheduler and register allocator for straight-line integer kernels on the Xtensa LX6 (ESP32), the counterpart of xgen.py.

An operation is a text with {d} for its result and {0}, {1} .. for its operands. Fixed registers are written into the text. The generator
only changes the order: it searches for the fewest stalls within the given registers.
Timing: one instruction per cycle; a load is usable 3 cycles later, a product 2, everything else in the next cycle."""
import random

class Kernel:
    def __init__(s): s.ops = []          # text, operands, latency, result?, tied operand, memory (address, 'r' / 'w'), wanted register, order group, register bank (first letter)
    def op(s, text, *src, lat=1, dst=True, tied=None, mem=None, want=None, after=(), bank=''):
        s.ops.append((text, src, lat, dst, tied, mem, want, tuple(after), bank)); return len(s.ops) - 1
    def live(s, reg, keep=False):        # value that is in a register at the start; keep: and stays there
        i = s.op('', want=reg, lat=0); s.kept = getattr(s, 'kept', set()) | ({i} if keep else set()); return i
    def ld(s, ptr, off, want=None): return s.op(f'l32i {{d}}, {ptr}, {off}', lat=3, mem=((ptr, off), 'r'), want=want)
    def st(s, v, ptr, off): return s.op(f's32i {{0}}, {ptr}, {off}', v, dst=False, mem=((ptr, off), 'w'))
    def mull(s, a, b): return s.op('mull {d}, {0}, {1}', a, b, lat=2)
    def mulsh(s, a, b): return s.op('mulsh {d}, {0}, {1}', a, b, lat=2)
    def acc(s, reg, v, ins='add'): return s.op(f'{ins} {reg}, {reg}, {{0}}', v, dst=False)    # order of accumulations is free

def schedule(k, regs, tries=2000, seed=1):
    ops = k.ops; n = len(ops); deps = [set(o[7]) for o in ops]; users = [[] for _ in range(n)]
    for i, o in enumerate(ops):
        for a in o[1]: deps[i].add(a); users[a].append(i)
    for i, o in enumerate(ops):
        if o[4] is not None:             # the tied operand is overwritten: all its other users come first
            for u in users[o[1][o[4]]]:
                if u != i: deps[i].add(u)
        if o[5]:
            for j in range(i):
                if ops[j][5] and ops[j][5][0] == o[5][0] and 'w' in (o[5][1], ops[j][5][1]): deps[i].add(j)
    succ = [[] for _ in range(n)]
    for i in range(n):
        for d in deps[i]: succ[d].append(i)
    cp = [0] * n
    for i in reversed(range(n)): cp[i] = max(1, ops[i][2]) + max([cp[j] for j in succ[i]], default=0)
    best = None; rnd = random.Random(seed); kept = getattr(k, 'kept', set()) | {i for i, o in enumerate(ops) if o[0] and o[6]}    # constants and results stay
    for t in range(tries):
        noise = [0, 1, 2, 4, 8, 12][t % 6]; lazy = rnd.choice([0, 1, 2, 4]); wreg = rnd.choice([0, 1, 3, 6]); near = rnd.choice([0, .05, .1, .2, .4, .8, 1.5])
        nd = [len(d) for d in deps]; left = [len(set(u)) for u in users]; avail = [0] * n; free = set(regs); reg = {}; cyc = 0; out = []; pr = [cp[i] + rnd.random() * noise for i in range(n)]
        ready = [i for i in range(n) if nd[i] == 0]; ok = True; count = 0
        for i in list(ready):            # live-in values
            if ops[i][0] == '':
                reg[i] = ops[i][6]; free.discard(reg[i]); ready.remove(i)
                for j in succ[i]:
                    nd[j] -= 1
                    if nd[j] == 0: ready.append(j)
        while ready:
            cand = None
            for i in ready:
                text, src, lat, dst, tied, mem, want, _, bank = ops[i]; start = max([cyc] + [avail[a] for a in src]); ends = {reg[a] for a in set(src) if left[a] == 1 and a not in kept}
                r = None
                if dst:
                    if tied is not None: r = reg[src[tied]]
                    else:
                        pool = {x for x in free | ends if x.startswith(bank)}
                        if want: r = want if want in pool else None
                        else: r = min(pool - {o[6] for o in ops if o[6]}, default=None, key=lambda x: (len(x), x)) or min(pool, default=None, key=lambda x: (len(x), x))
                    if r is None: continue
                key = (start - cyc) * 6 + (lazy if mem and mem[1] == 'r' else 0) + (wreg * (int(dst) - len(ends)) if len(free) < 3 else 0) - .35 * pr[i] + near * i
                if cand is None or key < cand[0]: cand = (key, i, start, r)
            if cand is None: ok = False; break
            _, i, start, r = cand; ready.remove(i); text, src, lat, dst, tied, mem, want, _, bank = ops[i]
            names = [reg[a] for a in src]
            for a in set(src):
                left[a] -= 1
                if left[a] == 0 and a not in kept: free.add(reg[a])
            if dst: reg[i] = r; free.discard(r)
            if dst and not users[i] and not want: free.add(r)
            out.append(text.format(*names, d=r)); count += 1; cyc = start + 1; avail[i] = start + lat
            for j in succ[i]:
                nd[j] -= 1
                if nd[j] == 0: ready.append(j)
        if ok and (best is None or cyc < best[0]): best = (cyc, out)
        if best and best[0] == len(best[1]): break
    if best is None: raise RuntimeError('does not fit')
    return best
