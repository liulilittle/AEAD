#!/usr/bin/env python3
"""
Generate tests/x86/des_sbox_variants.h, the negative-control circuit fixture.

Inputs (not vendored, fetched from the John the Ripper tree):
  - nonstd.c   https://raw.githubusercontent.com/openwall/john/bleeding-jumbo/src/nonstd.c
  - sboxes-s.c https://raw.githubusercontent.com/openwall/john/bleeding-jumbo/src/sboxes-s.c

Run from the repository root with both files in the current directory:
    python3 scripts/gen_des_sbox_variants.py

The generated header contains four independently generated circuit sets for
each FIPS 46-3 S-box (std/andn/vsel/anf); bench_des_sbox_variants.c verifies
all of them against the FIPS tables and measures them.  The chosen kernel
uses the `std` set (nonstd.c, andn=0, triop=0, regs=16, latency=2).
"""
import re

# FIPS 46-3 S-boxes, flattened row-major (8 boxes x 4 rows x 16 columns).
S = [
[14,4,13,1,2,15,11,8,3,10,6,12,5,9,0,7],
[0,15,7,4,14,2,13,1,10,6,12,11,9,5,3,8],
[4,1,14,8,13,6,2,11,15,12,9,7,3,10,5,0],
[15,12,8,2,4,9,1,7,5,11,3,14,10,0,6,13],
[15,1,8,14,6,11,3,4,9,7,2,13,12,0,5,10],
[3,13,4,7,15,2,8,14,12,0,1,10,6,9,11,5],
[0,14,7,11,10,4,13,1,5,8,12,6,9,3,2,15],
[13,8,10,1,3,15,4,2,11,6,7,12,0,5,14,9],
[10,0,9,14,6,3,15,5,1,13,12,7,11,4,2,8],
[13,7,0,9,3,4,6,10,2,8,5,14,12,11,15,1],
[13,6,4,9,8,15,3,0,11,1,2,12,5,10,14,7],
[1,10,13,0,6,9,8,7,4,15,14,3,11,5,2,12],
[7,13,14,3,0,6,9,10,1,2,8,5,11,12,4,15],
[13,8,11,5,6,15,0,3,4,7,2,12,1,10,14,9],
[10,6,9,0,12,11,7,13,15,1,3,14,5,2,8,4],
[3,15,0,6,10,1,13,8,9,4,5,11,12,7,2,14],
[2,12,4,1,7,10,11,6,8,5,3,15,13,0,14,9],
[14,11,2,12,4,7,13,1,5,0,15,10,3,9,8,6],
[4,2,1,11,10,13,7,8,15,9,12,5,6,3,0,14],
[11,8,12,7,1,14,2,13,6,15,0,9,10,4,5,3],
[12,1,10,15,9,2,6,8,0,13,3,4,14,7,5,11],
[10,15,4,2,7,12,9,5,6,1,13,14,0,11,3,8],
[9,14,15,5,2,8,12,3,7,0,4,10,1,13,11,6],
[4,3,2,12,9,5,15,10,11,14,1,7,6,0,8,13],
[4,11,2,14,15,0,8,13,3,12,9,7,5,10,6,1],
[13,0,11,7,4,9,1,10,14,3,5,12,2,15,8,6],
[1,4,11,13,12,3,7,14,10,15,6,8,0,5,9,2],
[6,11,13,8,1,4,10,7,9,5,0,15,14,2,3,12],
[13,2,8,4,6,15,11,1,10,9,3,14,5,0,12,7],
[1,15,13,8,10,3,7,4,12,5,6,11,0,14,9,2],
[7,11,4,1,9,12,14,2,0,6,10,13,15,3,5,8],
[2,1,14,7,4,10,8,13,15,12,9,0,3,5,6,11],
]


def sbox_value(s, idx):
    b = [(idx >> (5 - k)) & 1 for k in range(6)]
    row = (b[0] << 1) | b[5]
    col = (b[1] << 3) | (b[2] << 2) | (b[3] << 1) | b[4]
    return S[s * 4 + row][col]


def strip_comments(lines):
    out = []
    in_comment = False
    for line in lines:
        s = line
        if in_comment:
            if '*/' in s:
                s = s.split('*/', 1)[1]
                in_comment = False
            else:
                continue
        while '/*' in s:
            before, rest = s.split('/*', 1)
            if '*/' in rest:
                s = before + rest.split('*/', 1)[1]
            else:
                s = before
                in_comment = True
                break
        s = s.split('//', 1)[0]
        out.append(s.rstrip())
    return out


def ev(expr, env):
    e = expr.strip()
    e = re.sub(r'defined\s*\(\s*__\w+__\s*\)', '0', e)
    e = e.replace('&&', ' and ').replace('||', ' or ')
    e = re.sub(r'!(?!=)', ' not ', e)
    e = e.replace('!', ' not ')
    return bool(eval(e, {}, env))


def parse_file(path, env, prefix):
    src = open(path).read().splitlines()
    selected = {}
    i = 0
    while i < len(src):
        if src[i].startswith('#if ') and i + 1 < len(src) and re.search(r's[1-8]-', src[i + 1]):
            chain = []
            cond = src[i][4:].strip()
            j = i + 1
            body_start = j
            depth = 0
            while j < len(src):
                line = src[j]
                if line.startswith('#if'):
                    depth += 1
                elif line.startswith('#endif'):
                    if depth == 0:
                        chain.append((cond, body_start, j))
                        break
                    depth -= 1
                elif depth == 0 and line.startswith('#elif'):
                    chain.append((cond, body_start, j))
                    cond = line[6:].strip()
                    body_start = j + 1
                elif depth == 0 and line.startswith('#else'):
                    chain.append((cond, body_start, j))
                    cond = None
                    body_start = j + 1
                j += 1
            chosen = None
            for c, bs, be in chain:
                if c is None or ev(c, env):
                    chosen = (bs, be)
                    break
            assert chosen is not None
            text = '\n'.join(strip_comments(src[chosen[0]:chosen[1]]))
            m = re.search(r'static void\s*\n?\s*(s[1-8])\s*\(', text)
            assert m, text[:200]
            selected[m.group(1)] = text
            i = j + 1
        else:
            i += 1
    # s4 is unconditional in nonstd.c and in sboxes-s.c.
    if 's4' not in selected:
        start = None
        for k, line in enumerate(src):
            if re.search(r'static void\s*$', line) and k + 1 < len(src) and re.search(r'\bs4\s*\(', src[k + 1]):
                start = k
                break
        assert start is not None
        depth = 0
        end = None
        for k in range(start, len(src)):
            depth += src[k].count('{') - src[k].count('}')
            if depth == 0 and '{' in ''.join(src[start:k + 1]):
                end = k + 1
                break
        assert end is not None
        selected['s4'] = '\n'.join(strip_comments(src[start:end]))
    out = {}
    for n in range(1, 9):
        text = selected['s%d' % n]
        text = re.sub(r'\bs%d\s*\(' % n, '%s_s%d(' % (prefix, n), text, count=1)
        text = re.sub(r'vxor\(\*out([1-4]), \*out\1, (x[0-9A-Fa-f]+)\);',
                      r'*out\1 = \2;', text)
        out[n] = text
    return out


def anf(truth):
    a = list(truth)
    for i in range(6):
        for mask in range(64):
            if mask & (1 << i):
                a[mask] ^= a[mask ^ (1 << i)]
    return a


def gen_anf(s):
    # All 63 non-constant monomials are built once and shared by the four
    # output bits; this is the standard ANF construction.
    lines = []
    mono = {}
    decls = []
    for mask in range(1, 64):
        if mask & (mask - 1) == 0:
            i = mask.bit_length() - 1
            mono[mask] = 'a%d' % (i + 1)
        else:
            low = mask & -mask
            i = low.bit_length() - 1
            prev = mask ^ low
            mono[mask] = 'm%d' % mask
            decls.append('m%d' % mask)
            lines.append('    vand(m%d, %s, a%d);' %
                         (mask, mono[prev], i + 1))
    body = ['static void anf_s%d(vtype a1, vtype a2, vtype a3, vtype a4, '
            'vtype a5, vtype a6,' % s,
            '    vtype *out1, vtype *out2, vtype *out3, vtype *out4)',
            '{']
    # Split the declaration across lines to keep the line length sane.
    for k in range(0, len(decls), 12):
        body.append('    vtype ' + ', '.join(decls[k:k + 12]) + ';')
    body.extend(lines)
    for o in range(4):
        truth = []
        for mask in range(64):
            idx = 0
            for i in range(6):
                idx |= ((mask >> i) & 1) << (5 - i)
            truth.append((sbox_value(s - 1, idx) >> (3 - o)) & 1)
        coeff = anf(truth)
        terms = [mask for mask in range(1, 64) if coeff[mask]]
        expr = None
        for mask in terms:
            if expr is None:
                expr = mono[mask]
            else:
                expr = '(%s ^ %s)' % (expr, mono[mask])
        if expr is None:
            if coeff[0]:
                body.append('    vones(*out%d);' % (o + 1))
            else:
                body.append('    vxor(*out%d, a1, a1);' % (o + 1))
        elif coeff[0]:
            body.append('    vnot(*out%d, %s);' % (o + 1, expr))
        else:
            body.append('    *out%d = %s;' % (o + 1, expr))
    body.append('}')
    return '\n'.join(body)


std = parse_file('nonstd.c', {'andn': 0, 'triop': 0, 'regs': 16, 'latency': 2}, 'std')
andn = parse_file('nonstd.c', {'andn': 1, 'triop': 0, 'regs': 16, 'latency': 2}, 'andn')
vsel = parse_file('sboxes-s.c', {'regs': 15, 'latency': 2}, 'vsel')

with open('tests/x86/des_sbox_variants.h', 'w') as f:
    f.write('/* Generated S-box circuits for the negative-control benchmark.\n'
            ' * std/andn: John nonstd.c (standard gates, andn=0 / andn=1).\n'
            ' * vsel: John sboxes-s.c (vsel gates, expanded to 3 SSE2 ops).\n'
            ' * anf: algebraic normal form, shared monomials (generated here).\n'
            ' */\n\n')
    for n in range(1, 9):
        f.write(std[n] + '\n\n')
    for n in range(1, 9):
        f.write(andn[n] + '\n\n')
    for n in range(1, 9):
        f.write(vsel[n] + '\n\n')
    for n in range(1, 9):
        f.write(gen_anf(n) + '\n\n')
print('wrote tests/x86/des_sbox_variants.h')
