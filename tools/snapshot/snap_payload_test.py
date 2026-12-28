#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Kaori Ishida
#
# [Kaori-Chani] Tests for snap_payload's header check: what header_sum reads as a sum and what it
# refuses, and the check over the repository's own format.h, whole and with a width changed.

import contextlib
import io
import os
import shutil
import sys
import tempfile

import snap_payload

MODULE = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..',
                      'src', 'zandronum', 'src', 'features', 'net-snapshot')

PASSED = []
FAILED = []


def check(name, got, want):
    if got == want:
        PASSED.append(name)
    else:
        FAILED.append("%s\n  got:  %r\n  want: %r" % (name, got, want))


def refused(text):
    try:
        snap_payload.header_sum(text)
    except ValueError:
        return True
    return False


def verdict(change=None):
    """[Kaori-Chani] The check's exit code and all it said, over a copy of the two headers."""
    with tempfile.TemporaryDirectory() as folder:
        for name in ('format.h', 'record.h'):
            shutil.copy(os.path.join(MODULE, name), folder)
        path = os.path.join(folder, 'format.h')
        if change is not None:
            with open(path, encoding='utf-8') as f:
                text = f.read()
            check("the header has %r to change" % change[0], change[0] in text, True)
            with open(path, 'w', encoding='utf-8') as f:
                f.write(text.replace(change[0], change[1], 1))
        out = io.StringIO()
        code = 0
        with contextlib.redirect_stdout(out), contextlib.redirect_stderr(out):
            try:
                snap_payload.verify_header(path)
            except SystemExit as e:
                code = e.code or 0
        return code, "%s%s" % (out.getvalue(), code)


# ---- the sums format.h writes ----
for text, want in (('7', 7), ('(1 + 2)', 3), ('(4 + 1 + 4)', 9), ('0', 0), ('0 + 1', 1),
                   ('((1 + 2) + 3)', 6), ('(1) + (2 + (3))', 6), (' ( 12+30 ) ', 42)):
    check("%r is a sum" % text, snap_payload.header_sum(text), want)

# ---- everything else ----
for text in ('', ' ', '()', '(1', '1)', ')1(', '1 +', '+ 1', '1 2', '1(2)', '(1)2', '(1)(2)',
             '1(+)2', '2 * 3', '2 - 1', '0x10', '1.5', '1e3', 'SNAPMV_X', '__import__("os")', '1\n', '1,2'):
    check("%r is refused" % text, refused(text), True)

# ---- the check itself ----
CODE, OUT = verdict()
check("the module's own header passes", CODE, 0)
SPLIT = '#define SNAPMV_PLAT_BYTES'
with open(os.path.join(MODULE, 'format.h'), encoding='utf-8') as header:
    LINE = next(l for l in header if l.startswith(SPLIT))
SUM = LINE[LINE.index('('):LINE.index(')') + 1]
CODE, OUT = verdict((LINE, LINE.replace(SUM, SUM[:-1] + ' + 1)')))
check("a width one byte more fails", (CODE != 0, 'SNAPMV_PLAT_BYTES: header' in OUT), (True, True))
CODE, OUT = verdict((LINE, LINE.replace(SUM, '(print(1))')))
check("a width that is no sum is named, not run", (CODE != 0, 'not evaluable' in OUT), (True, True))

print("snap_payload_test: %d passed, %d failed" % (len(PASSED), len(FAILED)))
for f in FAILED:
    print("FAIL " + f)
sys.exit(1 if FAILED else 0)
