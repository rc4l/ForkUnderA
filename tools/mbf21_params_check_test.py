#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
#
# [Doruk-Aksoy] Tests for the MBF21 parameter-count check on made-up sources, stdlib only: python3 tools/mbf21_params_check_test.py
import io
import os
import sys
import unittest
from contextlib import redirect_stderr, redirect_stdout

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import mbf21_params_check as chk  # noqa: E402

TABLE = ('static const MBF21CodePointerInfo MBF21CodePointers[] =\n{\n'
         '\t{ "A_WeaponSound", "A_PlaySound", 2, 7,\n'
         '\t\t{ { M21ARG_SOUND, 0, 0 }, { M21ARG_ATTN, 4, 0 }, M21_NOARG },\n'
         '\t\t{ { 1, 1 /*CHAN_WEAPON*/ }, M21_NOCONST } },\n'
         '\t// a comment between rows\n'
         '\t{ "A_Scratch", "A_Scratch", 0, 0,\n'
         '\t\t{ M21_NOARG }, { M21_NOCONST, M21_NOCONST } },\n'
         '};\n')
ACTOR = ('\taction native A_PlaySound(sound whattoplay = "weapons/pistol", int slot = CHAN_BODY, float volume = 1.0, '
         'bool looping = false, float attenuation = ATTN_NORM, bool local = false, float pitch = 0.0);\n'
         '\taction native A_NoArgs();\n'
         '\t// action native A_Commented(int a);\n'
         '\taction native A_Quoted(string s = "a, b", int n = 1);\n')


class Mbf21ParamsCheck(unittest.TestCase):
    def test_rows_read_the_count_and_every_mapped_parameter(self):
        rows = chk.table_rows(TABLE)
        self.assertEqual(rows, [("A_WeaponSound", "A_PlaySound", 7, [0, 4, 1]), ("A_Scratch", "A_Scratch", 0, [])])

    def test_no_table_is_no_rows(self):
        self.assertEqual(chk.table_rows("int x;"), [])

    def test_parameters_are_counted_past_quoted_commas(self):
        decls = chk.declarations([ACTOR])
        self.assertEqual(decls["a_playsound"], {7})
        self.assertEqual(decls["a_noargs"], {0})
        self.assertEqual(decls["a_quoted"], {2})
        self.assertNotIn("a_commented", decls)
        self.assertEqual(chk.count_params("int a[2], float b = (1)"), 2)

    def test_a_matching_table_has_no_problem(self):
        self.assertEqual(chk.problems(chk.table_rows(TABLE), chk.declarations([ACTOR])), [])

    def test_a_short_count_is_named(self):
        rows = [("A_WeaponSound", "A_PlaySound", 5, [0, 4, 1])]
        self.assertEqual(chk.problems(rows, chk.declarations([ACTOR])), ["A_WeaponSound: count 5, but A_PlaySound declares 7"])

    def test_a_parameter_past_the_count_and_a_missing_function_are_named(self):
        rows = [("A_Bad", "A_Missing", 2, [3])]
        self.assertEqual(chk.problems(rows, {}), ["A_Bad: maps parameter 3 of A_Missing, past its count 2",
                                                 "A_Bad: no `action native A_Missing` declaration found"])

    def test_a_parameter_without_a_default_is_named(self):
        text = "\taction native A_RadiusDamage(int damage, int distance = 0);\n"
        required = chk.required_parameters([ACTOR, text])
        self.assertEqual(required["a_radiusdamage"], ["int damage"])
        self.assertEqual(required["a_quoted"], [])
        self.assertEqual(required["a_noargs"], [])
        rows = [("A_RadiusDamage", "A_RadiusDamage", 2, [0, 1])]
        self.assertEqual(chk.problems(rows, chk.declarations([text]), required),
                         ["A_RadiusDamage: A_RadiusDamage has no default for `int damage`, so DEHACKED refuses it; give it one"])

    def test_the_tree_passes(self):
        out = io.StringIO()
        with redirect_stdout(out), redirect_stderr(io.StringIO()):
            self.assertEqual(chk.main(["--check"]), 0)
        self.assertIn("match their functions' declarations", out.getvalue())

    def test_no_flag_is_usage(self):
        with redirect_stdout(io.StringIO()):
            self.assertEqual(chk.main([]), 2)


if __name__ == "__main__":
    unittest.main()
