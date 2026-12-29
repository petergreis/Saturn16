# Saturn 16 - Copyright (C) 2026 freethinker AG
# SPDX-License-Identifier: AGPL-3.0-or-later
"""Minimal KiCad .kicad_sym reader: extracts symbol s-expressions and their pins."""
import os, re
# KiCad's symbol library folder: KICAD7_SYMBOL_DIR / KICAD_SYMBOL_DIR, else the usual places
LIB = next((p for p in [os.environ.get("KICAD7_SYMBOL_DIR"), os.environ.get("KICAD8_SYMBOL_DIR"),
                        os.environ.get("KICAD_SYMBOL_DIR"), "/usr/share/kicad/symbols",
                        "/Applications/KiCad/KiCad.app/Contents/SharedSupport/symbols",
                        r"C:\Program Files\KiCad\7.0\share\kicad\symbols"] if p and os.path.isdir(p)),
           "/usr/share/kicad/symbols")

def tokenize(s):
    i, n = 0, len(s)
    while i < n:
        c = s[i]
        if c in ' \t\r\n': i += 1
        elif c in '()': yield c; i += 1
        elif c == '"':
            j = i + 1; buf = []
            while s[j] != '"':
                if s[j] == '\\': buf.append(s[j+1]); j += 2
                else: buf.append(s[j]); j += 1
            yield ('str', ''.join(buf)); i = j + 1
        else:
            j = i
            while j < n and s[j] not in ' \t\r\n()': j += 1
            yield s[i:j]; i = j

def parse(s):
    stack = [[]]
    for t in tokenize(s):
        if t == '(': stack.append([])
        elif t == ')': x = stack.pop(); stack[-1].append(x)
        else: stack[-1].append(t)
    return stack[0]

def val(t): return t[1] if isinstance(t, tuple) else t

_cache = {}
def load_lib(name):
    if name not in _cache:
        tree = parse(open(os.path.join(LIB, name + ".kicad_sym")).read())[0]
        syms = {}
        for e in tree[1:]:
            if isinstance(e, list) and e and e[0] == 'symbol':
                syms[val(e[1])] = e
        _cache[name] = syms
    return _cache[name]

def find(e, key): return [x for x in e if isinstance(x, list) and x and x[0] == key]

def pins(sym_tree, lib=None):
    """[(number, name, type, x, y, angle, length, unit)]"""
    out = []
    ext = find(sym_tree, 'extends')
    if ext and lib:
        return pins(load_lib(lib)[val(ext[0][1])], lib)
    for sub in find(sym_tree, 'symbol'):
        m = re.match(r'.*_(\d+)_(\d+)$', val(sub[1]))
        unit = int(m.group(1)) if m else 0
        for p in find(sub, 'pin'):
            at = find(p, 'at')[0]
            out.append((val(find(p, 'number')[0][1]), val(find(p, 'name')[0][1]), p[1],
                        float(at[1]), float(at[2]), float(at[3]) if len(at) > 3 else 0.0,
                        float(find(p, 'length')[0][1]), unit))
    return out

def dump(e):
    if isinstance(e, list): return '(' + ' '.join(dump(x) for x in e) + ')'
    if isinstance(e, tuple): return '"' + e[1].replace('\\', '\\\\').replace('"', '\\"') + '"'
    return e
