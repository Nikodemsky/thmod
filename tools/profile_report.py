#!/usr/bin/env python3
"""Turns profiler.log (src/DevProfiler.h) into a readable report.

usage: python tools/profile_report.py profiler.log Sanctuary.map [--level N] [--top 40] [--callers NAME] [--each]
The map must come from the same build as the exe that wrote the log.
  self  = time in the function itself, total = with everything it calls (percent of the main thread's time)
"""
import argparse, bisect, collections, re

def short(name):
    m = re.match(r'\?\?R(<lambda_\w{6})\w*>', name)
    if m: return m.group(1) + '>'
    m = re.match(r'\?+(\$?[^@]+)@([^@]*)@?', name)
    if not m: return name.lstrip('_@') if not name.startswith('__') else name
    a, b = m.group(1), m.group(2)
    return (b + '::' if b and not b.startswith('?') else '') + a

def load_map(path):
    syms = {}
    for line in open(path, encoding='latin1'):
        p = line.split()
        if len(p) >= 4 and re.match(r'^0001:[0-9a-f]{8}$', p[0]) and re.match(r'^[0-9a-f]{8}$', p[2]):
            obj = p[-1]
            syms.setdefault(int(p[2], 16), (short(p[1]), obj))
    keys = sorted(syms)
    return keys, [syms[k] for k in keys]

def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('log'); ap.add_argument('map')
    ap.add_argument('--level', type=int); ap.add_argument('--top', type=int, default=40)
    ap.add_argument('--callers'); ap.add_argument('--each', action='store_true', help='a report per segment, not per level')
    a = ap.parse_args()
    keys, names = load_map(a.map)
    PREF = 0x01400000
    base = PREF
    def look(addr, ret):
        i = bisect.bisect_right(keys, addr - base + PREF - (1 if ret else 0)) - 1
        return names[i] if i >= 0 else ('?', '')
    def nofr(n):    # functions without a frame of their own: C runtime
        return n[1].startswith(('LIBC', 'libc', 'MSVC', 'libvcr', 'LIBV')) or ':' in n[1]
    groups = collections.OrderedDict(); cur = None; info = {}
    for line in open(a.log, encoding='latin1'):
        p = line.split()
        if not p: continue
        if p[0] == 'PROFILER':
            base = int(p[2].split('=')[1], 16); continue
        if p[0] == 'SEG':
            kv = dict(x.split('=') for x in p[1:] if '=' in x)
            lvl = int(kv['level'])
            if a.level is not None and lvl != a.level: cur = None; continue
            key = (lvl, len(info)) if a.each else lvl
            cur = groups.setdefault(key, []); info.setdefault(key, []).append((line.strip(), int(kv['fps']), int(kv['samples'])))
            continue
        if cur is None: continue
        hits, scanned = int(p[0]), int(p[1])
        if p[2][0] == '@': leaf = (p[2][1:].split('+')[0], 'dll')
        else: leaf = look(int(p[2], 16), False)
        direct = int(p[3], 16) if len(p) > 3 else 0
        chain = [look(int(x, 16), True) for x in p[4:]]
        if direct and (leaf[1] == 'dll' or nofr(leaf)):
            d = look(direct, True)
            if not chain or chain[0] != d: chain.insert(0, d)
        cur.append((hits, leaf, chain))
    for key, stacks in groups.items():
        tot = sum(h for h, _, _ in stacks) or 1
        selfc = collections.Counter(); totc = collections.Counter(); via = collections.Counter()
        for h, leaf, chain in stacks:
            selfc[leaf[0]] += h
            for n in {leaf[0]} | {c[0] for c in chain}: totc[n] += h
            if a.callers:
                seq = [leaf[0]] + [c[0] for c in chain]
                if a.callers in seq:
                    i = len(seq) - 1 - seq[::-1].index(a.callers); via[' <- '.join(seq[max(0, i - 1):i + 3])] += h
            if leaf[1] == 'dll' or nofr(leaf): via_name = chain[0][0] if chain else '?'; selfc[leaf[0]] -= h; selfc['%s  (from %s)' % (leaf[0], via_name)] += h
        fps = info[key]; n = sum(x[2] for x in fps) or 1
        avg = sum(x[1] * x[2] for x in fps) / n
        print('=== level %s: %d samples, average %.0f FPS (%.1f ms a frame), segments %d' % (key, tot, avg, 1000 / avg if avg else 0, len(fps)))
        print('   ', fps[0][0][4:])
        msf = 1000 / avg if avg else 0
        for title, c in (('self', selfc), ('total', totc)):
            print('  --', title)
            for name, h in c.most_common(a.top):
                if h: print('   %5.1f%%  %6.2f ms  %s' % (100 * h / tot, msf * h / tot, name))
        for k, h in via.most_common(12): print('   %5.1f%%  %s' % (100 * h / tot, k))
        print()

main()
