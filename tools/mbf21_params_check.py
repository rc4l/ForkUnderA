#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
#
# [Doruk-Aksoy] mbf21_params_check.py -- hold each MBF21 codepointer's parameter count to its DECORATE function's.
#
# d_dehacked.cpp's MBF21CodePointers clones a native's default parameters by the row's count, so a parameter added to that native in
# actor.txt (A_PlaySound's local and pitch, which A_WeaponSound aliases) leaves the clone short and the function reads past it.
#
#   tools/mbf21_params_check.py --check   # CI: fail when a row's count or a mapped parameter disagrees with the declaration
#
# WHICH rows and declarations is DERIVED: every row of the MBF21CodePointers table, and every `action native` in wadsrc's actors.

import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DEHACKED = os.path.join(ROOT, "src/zandronum/src/d_dehacked.cpp")
ACTORS = os.path.join(ROOT, "src/zandronum/wadsrc/static/actors")


def table_rows(text):
    """(name, function, numparams, mapped parameter indices) for each row of MBF21CodePointers."""
    m = re.search(r"MBF21CodePointers\[\]\s*=\s*\{(.*?)\n\};", text, re.S)
    if not m:
        return []
    body = re.sub(r"//[^\n]*", "", re.sub(r"/\*.*?\*/", "", m.group(1), flags=re.S))
    rows = []
    for chunk in re.split(r"\n\s*(?=\{\s*\")", body):
        head = re.match(r'\s*\{\s*"(\w+)"\s*,\s*"(\w+)"\s*,\s*(\d+)\s*,\s*(\d+)\s*,', chunk)
        if not head:
            continue
        rest = chunk[head.end():]
        params = [int(p) for p in re.findall(r"\{\s*M21ARG_\w+\s*,\s*(\d+)\s*,", rest)]
        params += [int(p) for p in re.findall(r"\{\s*(\d+)\s*,\s*-?\d+\s*\}", rest)]
        rows.append((head.group(1), head.group(2), int(head.group(4)), params))
    return rows


def split_params(arglist):
    """The parameters of a declaration's argument list, split at commas outside quotes and brackets."""
    depth, quoted, parts, cur = 0, False, [], ""
    for ch in arglist:
        if ch == '"':
            quoted = not quoted
        elif not quoted and ch in "([":
            depth += 1
        elif not quoted and ch in ")]":
            depth -= 1
        elif not quoted and depth == 0 and ch == ",":
            parts.append(cur)
            cur = ""
            continue
        cur += ch
    if cur.strip() or parts:
        parts.append(cur)
    return parts


def count_params(arglist):
    """How many parameters a declaration's argument list names, a comma inside quotes or brackets not counting."""
    return len(split_params(arglist))


def _native_declarations(texts):
    """(lowercased name, argument list) of every `action native` declaration in texts."""
    for text in texts:
        text = re.sub(r"//[^\n]*", "", text)
        for name, args in re.findall(r"\baction\s+native\s+(\w+)\s*\(([^;]*)\)\s*;", text):
            yield name.lower(), args


def declarations(texts):
    """function name -> set of parameter counts over every `action native` declaration in texts."""
    out = {}
    for name, args in _native_declarations(texts):
        out.setdefault(name, set()).add(count_params(args))
    return out


def required_parameters(texts):
    """function name -> the parameters without a default, over every `action native` declaration in texts."""
    out = {}
    for name, args in _native_declarations(texts):
        out.setdefault(name, [])
        out[name] += [p.strip() for p in split_params(args) if "=" not in p]
    return out


def problems(rows, decls, required=None):
    """One line per row whose count or mapped parameter disagrees with its function's declaration, or whose function DEHACKED refuses."""
    out = []
    for name, function, numparams, params in rows:
        for p in params:
            if numparams and p >= numparams:
                out.append("%s: maps parameter %d of %s, past its count %d" % (name, p, function, numparams))
        if numparams == 0:
            continue
        counts = decls.get(function.lower())
        if not counts:
            out.append("%s: no `action native %s` declaration found" % (name, function))
        elif numparams not in counts:
            out.append("%s: count %d, but %s declares %s" % (name, numparams, function, " or ".join(str(c) for c in sorted(counts))))
        # [Doruk-Aksoy] DEHACKED refuses a function with a required parameter ("Incompatible code pointer") and clones every default.
        for p in (required or {}).get(function.lower(), []):
            out.append("%s: %s has no default for `%s`, so DEHACKED refuses it; give it one" % (name, function, p))
    return out


def read_actors(root):
    texts = []
    for base, _, files in os.walk(root):
        for f in sorted(files):
            if f.endswith(".txt"):
                with open(os.path.join(base, f), encoding="latin-1") as fh:
                    texts.append(fh.read())
    return texts


def main(argv):
    if "--check" not in argv:
        print("usage: mbf21_params_check.py --check")
        return 2
    with open(DEHACKED, encoding="latin-1") as fh:
        rows = table_rows(fh.read())
    if not rows:
        print("mbf21-params: no MBF21CodePointers rows found in d_dehacked.cpp", file=sys.stderr)
        return 1
    texts = read_actors(ACTORS)
    bad = problems(rows, declarations(texts), required_parameters(texts))
    if bad:
        print("mbf21-params: these MBF21 codepointers disagree with their DECORATE functions; set the row's count (the 4th number) to the declaration's, and give every parameter a default:", file=sys.stderr)
        for line in bad:
            print("  " + line, file=sys.stderr)
        return 1
    print("mbf21-params: %d MBF21 codepointers match their functions' declarations." % len(rows))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
