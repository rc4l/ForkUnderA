#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Kaori Ishida
#
# [Kaori-Chani] Tests for ghostinput_check on made-up pages and files, stdlib only:
# python3 tools/snapshot/ghostinput_check_test.py

import os
import sys
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ghostinput_check import bullets, called_names, check, code_only, heads, lists  # noqa: E402

PAGE = '''# ghostactor

## The nothing-new skip

The writers that bump the stamp:
- `OnSnapshot`: the payload.
- `ResetMapStamp`, `AnchorMapStamp`: the local resets, read by
  `GhostFrame`: not a head.

The inputs whose effect waits at most for the next run:
- `OnSnapSound`: a sound, kept for `ghost_AttachPointSounds`.
- `MoverInReset`, `MoverResetEnd`,
  `TracePlaneWrite`: planes.
- Settings: take effect at the next run.

## Data structures
'''

SNAPSHOT = 'void zx::netsnapshot::OnSnapshot( BYTESTREAM_s * p )\n{\n'
MODULE = {
    'apply.cpp': SNAPSHOT + '\tBumpGhostInput( );\n}\n',
    'entities.cpp': ('void zx::netsnapshot::ResetMapStamp()\n{\n\tBumpGhostInput();\n\tg = 0;\n}\n'
                     'void zx::netsnapshot::AnchorMapStamp(BYTE stamp,\n\tint more)\n{\n'
                     '\tif (stamp) { BumpGhostInput(); }\n}\n'),
}
NEITHER = "cl_pred.cpp calls LocalPredSample, in neither of docs/net-snapshot/ghostactor.md's lists"


def without(name, writer):
    """[Kaori-Chani] MODULE with one file's text replaced, or dropped when writer is None."""
    module = dict(MODULE)
    if writer is None:
        del module[name]
    else:
        module[name] = writer
    return module


def never_calls(name):
    return ['the bumped writer %s never calls BumpGhostInput()' % name]


class GhostInputCheck(unittest.TestCase):
    def test_the_two_lists_are_read_by_their_heads_across_wrapped_lines(self):
        bumped, waiting, error = lists(PAGE)
        self.assertIsNone(error)
        self.assertEqual(bumped, ['OnSnapshot', 'ResetMapStamp', 'AnchorMapStamp'])
        self.assertEqual(waiting,
                         ['OnSnapSound', 'MoverInReset', 'MoverResetEnd', 'TracePlaneWrite'])

    def test_a_bullet_head_ends_at_its_first_colon_and_a_list_at_a_blank_line(self):
        lines = ['Head:', '- `A`, `B`: then `C`', '  and `D`.', '- none here: `E`', '',
                 '- `F`: after']
        items = bullets(lines, 'Head:')
        self.assertEqual(len(items), 2)
        self.assertEqual(heads(items), ['A', 'B'])
        self.assertIsNone(bullets(lines, 'Missing:'))

    def test_a_page_without_the_section_or_a_list_fails_with_what_is_missing(self):
        self.assertIn('no "## The nothing-new skip" section', check('# page\n', {}, MODULE)[0])
        cut = PAGE.replace('The inputs whose effect waits', 'Other inputs')
        self.assertIn('needs one list after', check(cut, {}, MODULE)[0])

    def test_constants_comments_and_strings_name_nothing(self):
        text = ('zx::netsnapshot::OnSnapshot( s );\n// zx::netsnapshot::Hidden( )\n'
                'f( zx::netsnapshot::SNAPCENSUS_PREDMOVE, zx::netsnapshot::kSnapEarlyKeyCamera );\n'
                's = "zx::netsnapshot::Quoted";\nzx::netsnapshot::CensusScope scope( x );\n')
        self.assertEqual(called_names(text), {'OnSnapshot', 'CensusScope'})
        self.assertEqual(code_only('a /* x\ny */ b').count('\n'), 1)

    def test_every_caller_name_classified_and_every_writer_bumping_passes(self):
        callers = {'cl_main.cpp': 'zx::netsnapshot::OnSnapshot( s );\n'
                                  'zx::netsnapshot::MoverInReset( );',
                   'cl_demo.cpp': 'zx::netsnapshot::ResetMapStamp( );'}
        self.assertEqual(check(PAGE, callers, MODULE), [])

    def test_a_call_in_neither_list_fails_naming_its_file(self):
        callers = {'cl_pred.cpp': 'zx::netsnapshot::LocalPredSample( 1 );\n'
                                  'zx::netsnapshot::OnSnapshot( s );'}
        self.assertEqual(check(PAGE, callers, MODULE), [NEITHER])

    def test_a_bumped_writer_that_never_bumps_or_is_never_defined_fails(self):
        text = MODULE['entities.cpp'].replace('\tBumpGhostInput();\n\tg = 0;', '\tg = 0;')
        self.assertEqual(check(PAGE, {}, without('entities.cpp', text)),
                         never_calls('ResetMapStamp'))
        self.assertEqual(check(PAGE, {}, without('apply.cpp', None)),
                         ['the bumped writer OnSnapshot has no definition in the module'])

    def test_a_bump_in_a_comment_or_another_function_does_not_count(self):
        text = SNAPSHOT + '\t// BumpGhostInput( );\n}\nvoid Other()\n{\n\tBumpGhostInput( );\n}\n'
        self.assertEqual(check(PAGE, {}, without('apply.cpp', text)), never_calls('OnSnapshot'))

    def test_a_name_in_both_lists_fails(self):
        page = PAGE.replace('- `OnSnapSound`:', '- `OnSnapshot`, `OnSnapSound`:')
        self.assertEqual(check(page, {}, MODULE), ['in both lists: OnSnapshot'])


if __name__ == '__main__':
    unittest.main()
