#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Kaori Ishida
#
# [Kaori-Chani] Check GhostFrame's nothing-new skip against the client's calls into the module.
#
#   python3 tools/snapshot/ghostinput_check.py
#
# Run from anywhere; paths are taken from this file's place in the repo. Exits 1 on any failure.
# ghostactor.md's section on the skip keeps two lists, the writers that bump the ghost-input stamp
# and the inputs whose effect waits for the next run. This fails:
#
#   - a net-snapshot function cl_main.cpp, cl_demo.cpp or cl_pred.cpp names that is in neither,
#     so a new parse-time writer can't go unclassified;
#   - a name in both, or a writer in the first whose definition never calls BumpGhostInput.

import os
import re
import sys

ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..'))
ENGINE = 'src/zandronum/src'
MODULE = ENGINE + '/features/net-snapshot'
PAGE = 'docs/net-snapshot/ghostactor.md'
CALLERS = ('cl_main.cpp', 'cl_demo.cpp', 'cl_pred.cpp')

SECTION = '## The nothing-new skip'
BUMPED_HEAD = 'The writers that bump the stamp:'
WAITING_HEAD = 'The inputs whose effect waits'
BUMP_CALL = 'BumpGhostInput('

TOKEN_RE = re.compile(r'//[^\n]*|/\*.*?\*/|"(?:\\.|[^"\\\n])*"|\'(?:\\.|[^\'\\\n])*\'', re.S)
NAME_RE = re.compile(r'\bzx::netsnapshot::([A-Z]\w*)')


def code_only(text):
    """[Kaori-Chani] The text with comments and string literals blanked, its line count kept."""
    return TOKEN_RE.sub(lambda m: '\n' * m.group(0).count('\n'), text)


def called_names(text):
    """[Kaori-Chani] The module's functions and types a caller names, constants (all capitals, or a
    lower-case first letter) left out."""
    return set(n for n in NAME_RE.findall(code_only(text)) if not re.match(r'^[A-Z0-9_]+$', n))


def bullets(lines, head):
    """[Kaori-Chani] The bullets of the list after the line starting `head`, each joined across its
    wrapped lines, up to the first blank line; None when no line starts so."""
    at = [i for i, ln in enumerate(lines) if ln.startswith(head)]
    if len(at) != 1:
        return None
    out = []
    for ln in lines[at[0] + 1:]:
        if not ln.strip():
            break
        if ln.startswith('- '):
            out.append(ln[2:].strip())
        elif out and ln.startswith('  '):
            out[-1] += ' ' + ln.strip()
    return out


def heads(items):
    """[Kaori-Chani] The names in backticks before each bullet's first colon, the bullet's head."""
    names = []
    for item in items:
        head = re.split(r':(?:\s|$)', item, maxsplit=1)[0]
        names += re.findall(r'`([A-Za-z_]\w*)`', head)
    return names


def lists(page_text):
    """[Kaori-Chani] The bumped writers and the waiting inputs the page's skip section names, or
    an error naming what is missing."""
    lines = page_text.split('\n')
    if SECTION not in lines:
        return None, None, '%s has no "%s" section' % (PAGE, SECTION)
    start = lines.index(SECTION) + 1
    end = next((i for i in range(start, len(lines)) if lines[i].startswith('## ')), len(lines))
    body = lines[start:end]
    bumped = bullets(body, BUMPED_HEAD)
    waiting = bullets(body, WAITING_HEAD)
    if bumped is None or waiting is None:
        return None, None, 'the skip section needs one list after "%s" and one after "%s"' % (
            BUMPED_HEAD, WAITING_HEAD)
    return heads(bumped), heads(waiting), None


def body_of(text, name):
    """[Kaori-Chani] The body of zx::netsnapshot::name's definition in text, braces matched in code
    only, or None when text doesn't define it."""
    code = code_only(text)
    head = r'^[^\n;{}]*\bzx::netsnapshot::%s\s*\([^;{]*\)\s*(?:const\s*)?\{' % re.escape(name)
    m = re.search(head, code, re.M)
    if not m:
        return None
    depth, i = 1, m.end()
    while depth and i < len(code):
        depth += {'{': 1, '}': -1}.get(code[i], 0)
        i += 1
    return code[m.end():i]


def check(page_text, callers, module_files):
    """[Kaori-Chani] What is wrong, empty when every caller's name is classified and every bumped
    writer bumps: callers and module_files map a file name to its text."""
    bumped, waiting, error = lists(page_text)
    if error:
        return [error]
    problems = []
    both = sorted(set(bumped) & set(waiting))
    if both:
        problems.append('in both lists: %s' % ', '.join(both))
    known = set(bumped) | set(waiting)
    for fname in sorted(callers):
        loose = sorted(called_names(callers[fname]) - known)
        if loose:
            problems.append('%s calls %s, in neither of %s\'s lists'
                            % (fname, ', '.join(loose), PAGE))
    for name in bumped:
        bodies = [b for b in (body_of(t, name) for t in module_files.values()) if b is not None]
        if not bodies:
            problems.append('the bumped writer %s has no definition in the module' % name)
        elif not any(BUMP_CALL in b for b in bodies):
            problems.append('the bumped writer %s never calls %s)' % (name, BUMP_CALL))
    return problems


def read(path):
    with open(path, encoding='utf-8') as f:
        return f.read()


def main():
    page = read(os.path.join(ROOT, PAGE))
    callers = dict((c, read(os.path.join(ROOT, ENGINE, c))) for c in CALLERS)
    mod_dir = os.path.join(ROOT, MODULE)
    module_files = dict((f, read(os.path.join(mod_dir, f))) for f in sorted(os.listdir(mod_dir))
                        if f.endswith('.cpp') and not f.endswith('_test.cpp'))
    problems = check(page, callers, module_files)
    for p in problems:
        print('ghostinput_check: FAIL: ' + p)
    if problems:
        return 1
    bumped, waiting, _ = lists(page)
    print('ghostinput_check: PASS (%d bumped writers, %d waiting inputs, %d callers)'
          % (len(bumped), len(waiting), len(callers)))
    return 0


if __name__ == '__main__':
    sys.exit(main())
