#!/usr/bin/env python3
"""Every menu hint written in the source, one a line: "file:line<TAB>text".

A hint is the line under a menu's rows that says what the selected row does
(menu_row.hint). menu_draw sizes the panel for the widest one, up to the
screen less its margins; past that a hint slides instead of being read, which
"menus never overflow" means it must not. check-menus measured what a menu
contains and nothing measured a hint's width: the Controls Layout hint
overflowed the panel in 2.8.0-test3 and was found by eye. This lists them for
the launcher's own --fit-hints, which measures each with the menu's fonts
(make check-menu-hints).

What counts as a hint:
  - every string literal in what is assigned to a `hint` (`.hint = "..."`,
    `full[X].hint = cond ? "a" : "b"`), adjacent literals joined;
  - every string literal in the body of a function named *_hint (they
    return a row's hint: look_param_hint, hb_cw_hint).
A hint built at run time (snprintf into a buffer) has no literal and isn't
listed: those that can grow are cut to fit where they are built.

    python3 tools/menu-hints.py src/*.c
"""
import re, sys

LIT = re.compile(r'"((?:[^"\\\n]|\\.)*)"')
ASSIGN = re.compile(r'\bhint\s*=(?!=)')
HINTFN = re.compile(r'^[a-z].*\b\w+_hint\s*\([^;]*\)\s*$')


def unescape(s):
    out, i = bytearray(), 0
    while i < len(s):
        c = s[i]
        if c != '\\':
            out += c.encode('utf-8')
            i += 1
            continue
        n = s[i + 1]
        if n == 'x':
            j = i + 2
            while j < len(s) and s[j] in '0123456789abcdefABCDEF':
                j += 1
            out.append(int(s[i + 2:j], 16) & 0xff)
            i = j
            continue
        out += {'n': b'\n', 't': b'\t', '"': b'"', '\\': b'\\', "'": b"'"}.get(n, n.encode())
        i += 2
    return out.decode('utf-8', errors='replace')


def strip_comments(text):
    # comments out, strings and line count kept
    out, i, n = [], 0, len(text)
    while i < n:
        if text.startswith('/*', i):
            j = text.find('*/', i + 2)
            j = n if j < 0 else j + 2
            out.append(re.sub(r'[^\n]', ' ', text[i:j]))
            i = j
        elif text.startswith('//', i):
            j = text.find('\n', i)
            j = n if j < 0 else j
            out.append(' ' * (j - i))
            i = j
        elif text[i] == '"':
            m = LIT.match(text, i)
            j = m.end() if m else i + 1
            out.append(text[i:j])
            i = j
        elif text[i] == "'":
            m = re.compile(r"'(?:[^'\\\n]|\\.)*'").match(text, i)
            j = m.end() if m else i + 1
            out.append(text[i:j])
            i = j
        else:
            out.append(text[i])
            i += 1
    return ''.join(out)


def expr_end(text, i):
    # the end of an initializer or assignment's value: ; or a , ) } outside
    # any bracket it opened
    depth = 0
    while i < len(text):
        c = text[i]
        if c == '"':
            m = LIT.match(text, i)
            i = m.end() if m else i + 1
            continue
        if c in '([{':
            depth += 1
        elif c in ')]}':
            if depth == 0:
                return i
            depth -= 1
        elif c in ',;' and depth == 0:
            return i
        i += 1
    return i


def literals(text, a, b, path, lines_before):
    # adjacent literals are one string, as C has it
    got, run, at = [], None, None
    for m in LIT.finditer(text, a, b):
        between = text[run[1]:m.start()] if run else None
        if run and between.strip() == '':
            run = (run[0] + unescape(m.group(1)), m.end())
            continue
        if run:
            got.append((at, run[0]))
        run = (unescape(m.group(1)), m.end())
        at = lines_before(m.start())
    if run:
        got.append((at, run[0]))
    return [('%s:%d' % (path, ln), s) for ln, s in got]


def scan(path):
    raw = open(path, encoding='utf-8', errors='replace').read()
    text = strip_comments(raw)
    starts = [0]
    for k, ch in enumerate(text):
        if ch == '\n':
            starts.append(k + 1)

    def line_of(pos):
        lo, hi = 0, len(starts) - 1
        while lo < hi:
            mid = (lo + hi + 1) // 2
            if starts[mid] <= pos:
                lo = mid
            else:
                hi = mid - 1
        return lo + 1

    out = []
    for m in ASSIGN.finditer(text):
        out += literals(text, m.end(), expr_end(text, m.end()), path, line_of)
    # functions named *_hint: their whole body
    lines = text.split('\n')
    for k, l in enumerate(lines):
        if HINTFN.match(l) and k + 1 < len(lines) and lines[k + 1].startswith('{'):
            a = starts[k + 1]
            depth, i = 0, a
            while i < len(text):
                if text[i] == '{':
                    depth += 1
                elif text[i] == '}':
                    depth -= 1
                    if depth == 0:
                        break
                elif text[i] == '"':
                    mm = LIT.match(text, i)
                    i = mm.end() if mm else i + 1
                    continue
                i += 1
            out += literals(text, a, i, path, line_of)
    return out


seen = set()
for p in sys.argv[1:]:
    for loc, s in scan(p):
        if not s or (loc, s) in seen:
            continue
        seen.add((loc, s))
        print('%s\t%s' % (loc, s.replace('\t', ' ').replace('\n', ' ')))
