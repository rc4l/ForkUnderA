#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 rc4l
#
# [rc4l] Tests for the ZScript functionality tracker (commit-tracker/zscript): reading the ported compiler's symbol
# dump, the scans of UZDoom's C++ and of FUA's tree, the hints, the binding registry, and the rows' merge, diff,
# progress, check and marking.
#
# Stdlib only, no clone, no network:  python3 tools/zscript_tracker_test.py
import os
import sys
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "commit-tracker", "zscript"))
import surface as S  # noqa: E402
import zstracker as Z  # noqa: E402

HISTORY = Z.commit_history

LIB = '''
// a comment with class Fake { }
class Base : Object native play version("4.10") replaces OldBase
{
    native int Health, Armor;
    native readonly Array<Class<Actor>> Items;
    meta int Ammo[4];
    deprecated("2.4", "use Health") native int OldHealth;
    const MAXHEALTH = 100;
    static const int Table[] = { 1, 2, 3 };
    enum EMode { MODE_A, MODE_B = 1 << 2, MODE_C = (3) };
    struct Inner { int x; }
    property prefix: none;
    property Health: Health;
    flagdef Shadow: Flags, 3;
    Default { Health 100; +SOLID }
    States(Actor) { Spawn: TNT1 A 0 { A_Foo("}"); } Loop; }
    native void A_Native(int a = 1, string s = "{");
    ui virtual int, int Pair(int x) const { if (x) { return 1, 2; } return 0, 0; }
    action(Actor) void A_Act() { }
    clearscope int Free() { return 1; }
}
struct Plain version("2.4") { native int y; }
extend class Base { int extra; void More() {} }
mixin class Mix { int mixed; }
enum EGlobal : uint8 { G_A, G_B };
const GLOBAL_C = 7;
'''


# [rc4l] What the headless test binary dumps of LIB as zscript/actors/doom/base.zs, its names as its name table spells them.
DUMP = (
    'class\t\tbase\tzscript/actors/doom/base.zs\t3\tnative\tplay\t4.10\t\tObject\tOldBase\t\ta7e8a5b49c\n'
    'field\tbase\tHealth\tzscript/actors/doom/base.zs\t5\tnative\t\t\t\t\t\t\tbed16468ee\n'
    'field\tbase\tArmor\tzscript/actors/doom/base.zs\t5\tnative\t\t\t\t\t\t\t942fee46d7\n'
    'field\tbase\tItems\tzscript/actors/doom/base.zs\t6\tnative readonly\t\t\t\t\t\t\t479359320b\n'
    'field\tbase\tAmmo\tzscript/actors/doom/base.zs\t7\tmeta\t\t\t\t\t\t\td90f4adbe0\n'
    'field\tbase\tOldHealth\tzscript/actors/doom/base.zs\t8\tnative\t\t\t2.4\t\t\t\t1fd665ec45\n'
    'const\tbase\tMAXHEALTH\tzscript/actors/doom/base.zs\t9\t\t\t\t\t\t\t\tdd8ca5e018\n'
    'const\tbase\tTable\tzscript/actors/doom/base.zs\t10\t\t\t\t\t\t\t\t02db32d5aa\n'
    'enum\tbase\tEMode\tzscript/actors/doom/base.zs\t11\t\t\t\t\t\t\tMODE_A,MODE_B,MODE_C\t13c07ca793\n'
    'struct\tbase\tInner\tzscript/actors/doom/base.zs\t12\t\t\t\t\t\t\t\tf8b785ba10\n'
    'field\tbase.Inner\tX\tzscript/actors/doom/base.zs\t12\t\t\t\t\t\t\t\t6fdfb2019a\n'
    'prop\tbase\tHealth\tzscript/actors/doom/base.zs\t14\t\t\t\t\t\t\tHealth\tae9313cc99\n'
    'flag\tbase\tShadow\tzscript/actors/doom/base.zs\t15\t\t\t\t\t\t\tFlags\t3201114ee1\n'
    'fn\tbase\tA_Native\tzscript/actors/doom/base.zs\t18\tnative\t\t\t\t\t\t\t962947110a\n'
    'fn\tbase\tPair\tzscript/actors/doom/base.zs\t19\tvirtual const\tui\t\t\t\t\t\t5f6c258db4\n'
    'fn\tbase\tA_Act\tzscript/actors/doom/base.zs\t20\taction\t\t\t\t\t\t\ta985e4b265\n'
    'fn\tbase\tFree\tzscript/actors/doom/base.zs\t21\t\tclearscope\t\t\t\t\t\taf65e34561\n'
    'struct\t\tPlain\tzscript/actors/doom/base.zs\t23\t\t\t2.4\t\t\t\t\t5765a9bce1\n'
    'field\tPlain\tY\tzscript/actors/doom/base.zs\t23\tnative\t\t\t\t\t\t\t281884971d\n'
    'field\tbase\textra\tzscript/actors/doom/base.zs\t24\t\t\t\t\t\t\t\tb7d6c8f54f\n'
    'fn\tbase\tMore\tzscript/actors/doom/base.zs\t24\t\t\t\t\t\t\t\t2241a2d72e\n'
    'mixin\t\tMix\tzscript/actors/doom/base.zs\t25\t\t\t\t\t\t\t\t95555de94b\n'
    'field\tMix\tmixed\tzscript/actors/doom/base.zs\t25\t\t\t\t\t\t\t\t309f500dc4\n'
    'enum\t\tEGlobal\tzscript/actors/doom/base.zs\t26\t\t\t\t\t\t\tG_A,G_B\t50d75d5ebd\n'
    'const\t\tGLOBAL_C\tzscript/actors/doom/base.zs\t27\t\t\t\t\t\t\t\tb60342de94\n'
)
LIB_PATH = "wadsrc/static/zscript/actors/doom/base.zs"


def dump_for(path, extra=""):
    """DUMP as if LIB were at another path, with extra dump lines after it."""
    return DUMP.replace("zscript/actors/doom/base.zs", path[len("wadsrc/static/"):]) + extra


def syms():
    return S.resolve(S.spell(S.read_dump(DUMP), {LIB_PATH: LIB}))


def by_id(ss):
    return {"%s:%s" % (s["kind"], (s["owner"] + "." if s["owner"] else "") + s["name"]): s for s in ss}


class Tokens(unittest.TestCase):
    def test_comments_go_lines_stay(self):
        toks = S.tokenize('a // x\n/* b\nc */ d "e{" \'f\'')
        self.assertEqual([(t.kind, t.text, t.line) for t in toks],
                         [("id", "a", 1), ("id", "d", 3), ("str", '"e{"', 3), ("chr", "'f'", 3)])

    def test_close(self):
        toks = S.tokenize("( a [ b ] { c } ) d")
        self.assertEqual(S.match_close(toks, 0), 8)
        self.assertEqual(S.match_close(S.tokenize("( a"), 0), 2)

    def test_hash_ignores_spacing(self):
        a = S.short_hash(S.norm(S.tokenize("int  x ; // c")))
        self.assertEqual(a, S.short_hash(S.norm(S.tokenize("int x;"))))
        self.assertEqual(len(a), 10)


class Dump(unittest.TestCase):
    def setUp(self):
        self.s = by_id(syms())

    def test_every_declaration_and_nothing_from_bodies(self):
        self.assertEqual(sorted(self.s), sorted([
            "class:Base", "field:Base.Health", "field:Base.Armor", "field:Base.Items", "field:Base.Ammo",
            "field:Base.OldHealth", "const:Base.MAXHEALTH", "const:Base.Table", "enum:Base.EMode",
            "struct:Base.Inner", "field:Base.Inner.x", "prop:Base.Health", "flag:Base.Shadow",
            "fn:Base.A_Native", "fn:Base.Pair", "fn:Base.A_Act", "fn:Base.Free", "struct:Plain", "field:Plain.y",
            "field:Base.extra", "fn:Base.More", "mixin:Mix", "field:Mix.mixed", "enum:EGlobal", "const:GLOBAL_C"]))

    def test_class_head(self):
        c = self.s["class:Base"]
        self.assertEqual((c["parent"], c["replaces"], c["scope"], c["version"]), ("Object", "OldBase", "play", "4.10"))
        self.assertEqual(c["flags"], {"native"})
        self.assertEqual(c["line"], 3)

    def test_members_inherit_scope_and_version(self):
        self.assertEqual((self.s["field:Base.Health"]["scope"], self.s["field:Base.Health"]["version"]), ("play", "4.10"))
        self.assertEqual(self.s["fn:Base.Pair"]["scope"], "ui")
        self.assertEqual(self.s["fn:Base.Free"]["scope"], "clearscope")
        self.assertEqual(self.s["field:Base.extra"]["scope"], "play")
        self.assertEqual(self.s["field:Plain.y"]["version"], "2.4")
        self.assertEqual(self.s["const:GLOBAL_C"]["version"], "")

    def test_member_qualifiers(self):
        self.assertEqual(self.s["field:Base.OldHealth"]["deprecated"], "2.4")
        self.assertEqual(self.s["fn:Base.Pair"]["flags"], {"virtual", "const"})
        self.assertEqual(self.s["fn:Base.A_Act"]["flags"], {"action"})
        self.assertIn("readonly", self.s["field:Base.Items"]["flags"])
        self.assertEqual(self.s["fn:Base.A_Native"]["sig"],
                         'native void A_Native ( int a = 1 , string s = "{" )')
        self.assertEqual(self.s["flag:Base.Shadow"]["fields"], ["Flags"])

    def test_shared_declaration_fields_hash_apart(self):
        self.assertNotEqual(self.s["field:Base.Health"]["hash"], self.s["field:Base.Armor"]["hash"])
        self.assertEqual(self.s["field:Base.Health"]["sig"], "native int Health , Armor")

    def test_enum_values(self):
        self.assertEqual(self.s["enum:Base.EMode"]["values"], ["MODE_A", "MODE_B", "MODE_C"])
        self.assertEqual(self.s["enum:EGlobal"]["sig"], "enum EGlobal : uint8 { 2 values }")

    def test_names_and_owners_are_spelled_as_the_text_spells_them(self):
        raw = by_id(S.read_dump(DUMP))
        self.assertIn("field:base.Inner.X", raw)
        self.assertEqual(raw["class:base"]["file"], LIB_PATH)
        self.assertEqual(self.s["struct:Base.Inner"]["owner"], "")
        self.assertEqual(self.s["field:Base.Inner.x"]["sig"], "int x")
        self.assertEqual(self.s["class:Base"]["sig"], 'class Base : Object native play version ( "4.10" ) replaces OldBase')
        self.assertEqual(self.s["const:Base.Table"]["sig"], "static const int Table [ ] = { 1 , 2 , 3 }")

    def test_a_declaration_the_text_does_not_hold_keeps_the_dump_spelling(self):
        ss = S.spell(S.read_dump("fn\tthing\tgone\tzscript/a.zs\t2\t\t\t\t\t\t\t\t0123456789\n\n"),
                     {"wadsrc/static/zscript/a.zs": "class Thing\n{ void Other() {} }"})
        self.assertEqual([(x["owner"], x["name"], x["sig"]) for x in ss], [("thing", "gone", "")])
        self.assertEqual(S.read_dump(""), [])

    def test_a_head_is_found_by_where_its_kind_puts_the_name(self):
        toks = S.tokenize("native readonly name Name; native Sector sector, other[2];\nvoid Name(); const Name = 1;")
        self.assertEqual(S.norm(S.head_at(toks, 1, "field", "name")[0]), "native readonly name Name")
        self.assertEqual(S.head_at(toks, 1, "field", "name")[1].text, "Name")
        self.assertEqual(S.head_at(toks, 1, "field", "OTHER")[1].text, "other")
        self.assertEqual(S.head_at(toks, 2, "fn", "name")[1].text, "Name")
        self.assertEqual(S.norm(S.head_at(toks, 2, "const", "name")[0]), "const Name = 1")
        self.assertIsNone(S.head_at(toks, 2, "class", "name"))
        self.assertIsNone(S.head_at(toks, 9, "fn", "name"))
        toks = S.tokenize("static const int[] T = { 1 }; class C : A.B replaces D {")
        self.assertEqual(S.norm(S.head_at(toks, 1, "const", "t")[0]), "static const int [ ] T = { 1 }")
        head = S.head_at(toks, 1, "class", "c")[0]
        self.assertEqual((S.dotted_after(head, ":"), S.dotted_after(head, "replaces"), S.dotted_after(head, "x")),
                         ("A.B", "D", ""))

    def test_the_fixture_is_what_the_binary_dumps(self):
        exe = next((os.path.join(ROOT, rel) for rel in Z.SYMBOL_EXES if os.path.isfile(os.path.join(ROOT, rel))), None)
        if exe is None:
            self.skipTest("no headless test binary built")
        files = {"wadsrc/static/zscript.txt": 'version "4.15.1"\n#include "zscript/actors/doom/base.zs"\n', LIB_PATH: LIB}
        # [rc4l] Case aside, since a name keeps the case FUA's library first gave it and spell() reads the file's.
        self.assertEqual(Z.dump_symbols(files, exe).lower(), DUMP.lower())

    def test_include_list(self):
        self.assertEqual(S.include_list('version "4.15.1"\n#include "zscript/a.zs"\n // #x\n#include "zscript/b.zs"'),
                         ("4.15.1", ["zscript/a.zs", "zscript/b.zs"]))
        self.assertEqual(S.include_list(""), ("", []))


CPP = '''
DEFINE_ACTION_FUNCTION_NATIVE(AActor, A_Chase, A_Chase)
// DEFINE_ACTION_FUNCTION(AActor, A_Commented)
DEFINE_ACTION_FUNCTION(_Screen, Clear)
#define DEF_MAP(name) \\
	DEFINE_ACTION_FUNCTION_NATIVE( name , Copy , MapCopy< name > ) \\

DEFINE_FIELD(AActor, health)
DEFINE_FIELD_X(PlayerInfo, player_t, mo)
DEFINE_FIELD_NAMED(AActor, __Pos, pos)
DEFINE_FIELD_NAMED_X(Sector, sector_t, floorplane, floorplane2)
DEFINE_FIELD_BIT(AActor, flags, bSolid, MF_SOLID)
DEFINE_GLOBAL(level)
DEFINE_GLOBAL_NAMED(PClass::AllClasses, AllClasses)
IMPLEMENT_CLASS(AActor, false, true)
static FFlagDef ActorFlagDefs[]=
{
	DEFINE_FLAG(MF, SOLID, AActor, flags),
	DEFINE_FLAG2(BOUNCE_Walls, BOUNCEONWALLS, AActor, BounceFlags),
	DEFINE_DEPRECATED_FLAG(LOWGRAVITY, 0),
};
static FFlagDef MoreFlagDefs[]=
{
	DEFINE_DUMMY_FLAG(OLDFLAG, false),
};
DEFINE_PROPERTY(health, I, Actor)
DEFINE_CLASS_PROPERTY_PREFIX(player, displayname, S, PlayerPawn)

void DThinker::CallTick()
{
	IFVIRTUAL(DThinker, Tick)
		VMCallVoid<DThinker*>(func, this);
}

static void Hooked(AActor *self)
{
	IFVIRTUALPTRNAME(self, NAME_Inventory, TryPickup) {}
	IFOVERRIDENVIRTUALPTRNAME(self, "Actor", SpecialMissileHit) {}
	IFVM(PlayerPawn, GiveDefault) {}
	PClass::FindFunction(&func, NAME_Inventory, "CallTryPickup");
}
#define IFVIRTUALPTR(self, cls, funcname) x
DEFINE_ACTION_FUNCTION(AActor, Callback)
{
	IFVIRTUALPTR(self, AActor, CanCollideWith) {}
}
'''


class CppScans(unittest.TestCase):
    def setUp(self):
        self.text = S.strip_c_comments(CPP)

    def test_comments_blank_but_lines_stay(self):
        self.assertEqual(self.text.count("\n"), CPP.count("\n"))
        self.assertNotIn("A_Commented", self.text)
        self.assertEqual(S.strip_c_comments('s = "// kept"; /* x */'), 's = "// kept";        ')

    def test_natives(self):
        n = S.scan_natives("src/a.cpp", self.text)
        self.assertEqual(n[("actor", "a_chase")], ("AActor", "src/a.cpp:2"))
        self.assertEqual(n[("screen", "clear")], ("_Screen", "src/a.cpp:4"))
        self.assertEqual(n[("*", "copy")], ("", "src/a.cpp:6"))
        self.assertNotIn(("actor", "a_commented"), n)

    def test_fields(self):
        f = S.scan_fields("src/a.cpp", self.text)
        self.assertEqual(f[("actor", "health")], ("AActor", "health", "src/a.cpp:8"))
        self.assertEqual(f[("playerinfo", "mo")][:2], ("player_t", "mo"))
        self.assertEqual(f[("actor", "pos")][:2], ("AActor", "__Pos"))
        self.assertEqual(f[("sector", "floorplane2")][:2], ("sector_t", "floorplane"))
        self.assertEqual(f[("actor", "bsolid")][:2], ("AActor", "flags"))
        self.assertEqual(f[("_", "level")][:2], ("", "level"))
        self.assertEqual(f[("_", "allclasses")][:2], ("", "PClass::AllClasses"))

    def test_classes_flags_props(self):
        self.assertEqual(S.scan_classes("src/a.cpp", self.text), {"actor": ("AActor", "src/a.cpp:15")})
        fl = S.scan_cpp_flags("src/a.cpp", self.text)
        self.assertEqual(fl[("actor", "solid")], ("Actor", "SOLID", "src/a.cpp:18", False))
        self.assertEqual(fl[("actor", "bounceonwalls")][:2], ("Actor", "BOUNCEONWALLS"))
        self.assertTrue(fl[("actor", "lowgravity")][3])
        self.assertEqual(fl[("actor", "oldflag")][:2], ("Actor", "OLDFLAG"))
        pr = S.scan_cpp_props("src/a.cpp", self.text)
        self.assertEqual(pr[("actor", "health")][:2], ("Actor", "health"))
        self.assertEqual(pr[("player", "displayname")][:2], ("player", "displayname"))
        self.assertEqual(pr[("playerpawn", "displayname")][:2], ("PlayerPawn", "displayname"))

    def test_hooks(self):
        h = S.scan_hooks("src/a.cpp", self.text)
        self.assertEqual([(c, f, form, encl) for c, f, form, _loc, encl in h], [
            ("Thinker", "Tick", "IFVIRTUAL", "DThinker::CallTick"),
            ("Inventory", "TryPickup", "IFVIRTUALPTRNAME", "Hooked"),
            ("Actor", "SpecialMissileHit", "IFOVERRIDENVIRTUALPTRNAME", "Hooked"),
            ("PlayerPawn", "GiveDefault", "IFVM", "Hooked"),
            ("Inventory", "CallTryPickup", "FindFunction", "Hooked"),
            ("Actor", "CanCollideWith", "IFVIRTUALPTR", "Actor.Callback")])
        self.assertEqual(S.enclosing_function(["  indented();"], 0), "")

    def test_keywords(self):
        re_text = "\t\t'foreach'\t{ RET(ParseVersion >= MakeVersion(4, 10, 0)? TK_ForEach : TK_Identifier); }\n" \
                  "\t\t'ui' { RET(ParseVersion >= MakeVersion(2, 4)? TK_UI : TK_Identifier); }\n\t\t'class' { RET(TK_Class); }"
        self.assertEqual(S.scan_keywords("src/s.re", re_text),
                         [("foreach", "4.10.0", "src/s.re:1"), ("ui", "2.4.0", "src/s.re:2")])


FUA_H = '''
class AActor : public DThinker
{
public:
	fixed_t x, y, z;
	int health;   // {
	int args[5];
	void Tick();
	int Inline() { return 1; }
	enum { A, B };
	DWORD bits : 3;
	TObjPtr<AActor*> target = nullptr;
};
struct player_t
{
	int health;
};
'''


class Fua(unittest.TestCase):
    def setUp(self):
        self.fua = S.scan_fua({
            "src/zandronum/src/actor.h": FUA_H,
            "src/zandronum/src/p_enemy.cpp": "DEFINE_ACTION_FUNCTION_PARAMS(AActor, A_Chase)\n"
                                             "IMPLEMENT_POINTY_CLASS (AActor)\n",
            "src/zandronum/src/thingdef/thingdef_expression.cpp": "DEFINE_MEMBER_VARIABLE(health, AActor)\n"
                                                                   "DEFINE_EXT_MEMBER_VARIABLE(Gravity)\n",
            "src/zandronum/src/thingdef/thingdef_data.cpp": "static FFlagDef ActorFlagDefs[]=\n{\n"
                                                             "\tDEFINE_FLAG(MF, SOLID, AActor, flags),\n};\n",
            "src/zandronum/src/thingdef/thingdef_properties.cpp": "DEFINE_PROPERTY(health, I, Actor)\n",
            "src/zandronum/wadsrc/static/actors/doom/doomimp.txt": "ACTOR DoomImp 3001\n{\n}\n",
            "src/zandronum/wadsrc/static/actors/constants.txt": "const int MODE_A = 1;\nconst int GLOBAL_C = 7;\n",
            "src/zandronum/wadsrc/static/mapinfo.txt": "actor NotAnActor\n",
        })
        self.uz = dict(actors={"actor", "doomimp"}, cpp_names={"actor": "AActor", "playerinfo": "player_t"},
                       fields={("playerinfo", "health"): ("player_t", "health", "src/p_user.cpp:1"),
                               ("actor", "target"): ("AActor", "target", "src/x.cpp:1"),
                               ("actor", "pos"): ("AActor", "__Pos", "src/x.cpp:2")})

    def hint(self, kind, owner, name, **extra):
        return S.fua_hint(dict(kind=kind, owner=owner, name=name, **extra), self.uz, self.fua)

    def test_cpp_members(self):
        members = self.fua["aggregates"]["AActor"][1]
        self.assertEqual(sorted(members), ["args", "bits", "health", "target", "x", "y", "z"])
        self.assertEqual(self.fua["aggregates"]["AActor"][0], "src/zandronum/src/actor.h:2")
        self.assertEqual(members["health"], 6)
        self.assertEqual(S.cpp_members("struct X;", 0), {})

    def test_hints(self):
        self.assertEqual(self.hint("fn", "DoomImp", "A_Chase"), "action src/zandronum/src/p_enemy.cpp:1")
        self.assertEqual(self.hint("fn", "Menu", "A_Chase"), "")
        self.assertEqual(self.hint("field", "Actor", "Health"), "var src/zandronum/src/thingdef/thingdef_expression.cpp:1")
        self.assertEqual(self.hint("field", "Actor", "Gravity"), "var src/zandronum/src/thingdef/thingdef_expression.cpp:2")
        self.assertEqual(self.hint("field", "Actor", "target"), "member src/zandronum/src/actor.h:12")
        self.assertEqual(self.hint("field", "PlayerInfo", "health"), "member src/zandronum/src/actor.h:16")
        self.assertEqual(self.hint("field", "Actor", "pos"), "")
        self.assertEqual(self.hint("class", "", "Actor"), "class src/zandronum/src/p_enemy.cpp:2")
        self.assertEqual(self.hint("struct", "", "PlayerInfo"), "struct src/zandronum/src/actor.h:14")
        self.assertEqual(self.hint("class", "", "DoomImp"), "decorate src/zandronum/wadsrc/static/actors/doom/doomimp.txt:1")
        self.assertEqual(self.hint("class", "", "NotAnActor"), "")
        self.assertEqual(self.hint("flag", "Actor", "SOLID"), "flag src/zandronum/src/thingdef/thingdef_data.cpp:3")
        self.assertEqual(self.hint("prop", "Actor", "Health"), "prop src/zandronum/src/thingdef/thingdef_properties.cpp:1")
        self.assertEqual(self.hint("const", "", "GLOBAL_C"), "const src/zandronum/wadsrc/static/actors/constants.txt:2")
        self.assertEqual(self.hint("enum", "", "EMode", values=["MODE_A", "MODE_B"]), "consts 1/2")
        self.assertEqual(self.hint("enum", "", "EOther", values=["X"]), "")
        self.assertEqual(self.hint("hook", "Actor", "Tick"), "")

    def test_actor_classes(self):
        ss = [dict(kind="class", name="Actor", parent="Thinker"), dict(kind="class", name="Imp", parent="Actor"),
              dict(kind="class", name="Fast", parent="Imp"), dict(kind="class", name="Menu", parent="Object"),
              dict(kind="class", name="Loop", parent="Loop"), dict(kind="struct", name="S")]
        self.assertEqual(S.actor_classes(ss), {"actor", "imp", "fast"})


def row(i, status="pending", h="aaaaaaaaaa", seen="/", area="base", note=""):
    r = {c: "" for c in Z.COLUMNS}
    r.update(id=i, status=status, hash=h, seen=seen, area=area, note=note, _nf=len(Z.COLUMNS))
    return r


class Rows(unittest.TestCase):
    PIN = "da81b347eaa009b5a88a1aaf1d4b9406ffacc05f"

    def test_tsv_round_trip(self):
        rows = [row("fn:A.B"), row("kw:foreach", status="bound", seen="aaaaaaaaaa")]
        pin, back = Z.parse_tsv(Z.format_tsv(self.PIN, rows))
        self.assertEqual(pin, self.PIN)
        self.assertEqual([(r["id"], r["status"], r["_nf"]) for r in back], [("fn:A.B", "pending", 14), ("kw:foreach", "bound", 14)])

    def test_merge_keeps_verdicts(self):
        old = [row("fn:A.B", "lacking", seen="aaaaaaaaaa", note="no such engine feature")]
        new = Z.merge([dict(id="fn:A.B", hash="bbbbbbbbbb"), dict(id="fn:A.C", hash="cccccccccc")], old)
        self.assertEqual((new[0]["status"], new[0]["seen"], new[0]["note"]), ("lacking", "aaaaaaaaaa", "no such engine feature"))
        self.assertEqual((new[1]["status"], new[1]["seen"]), ("pending", "/"))
        self.assertTrue(Z.is_stale(dict(new[0])))

    def test_diff(self):
        old = [row("a:x"), row("a:y"), row("a:z")]
        new = [row("a:x"), row("a:y", h="bbbbbbbbbb"), row("a:w")]
        added, removed, changed = Z.diff_rows(old, new)
        self.assertEqual(([r["id"] for r in added], [r["id"] for r in removed], [r["id"] for r in changed]),
                         (["a:w"], ["a:z"], ["a:y"]))

    def test_report_change_lists_stale_and_removed(self):
        import io
        import contextlib
        old = [row("fn:A.x", "bound", seen="aaaaaaaaaa"), row("fn:A.gone", "lacking", seen="aaaaaaaaaa")]
        new = [row("fn:A.x", "bound", h="bbbbbbbbbb", seen="aaaaaaaaaa")]
        out = io.StringIO()
        with contextlib.redirect_stdout(out):
            Z.report_change(old, new, log=lambda path: ["abc1234 Change it"])
            Z.report_change(new, new)
        text = out.getvalue()
        self.assertIn("0 added, 1 removed, 1 changed", text)
        self.assertIn("fn:A.gone", text)
        self.assertIn("now stale", text)
        self.assertIn("abc1234 Change it", text)

    def test_progress(self):
        rows = [row("fn:A.x", area="actors/doom"), row("fn:A.y", "bound", seen="bbbbbbbbbb", area="actors/heretic"),
                row("kw:ui", "bound", seen="aaaaaaaaaa", area="c++")]
        p = Z.progress(self.PIN, rows)
        self.assertEqual(p["status"], {"pending": 1, "bound": 2})
        self.assertEqual(p["stale"], 1)
        self.assertEqual(p["kinds"]["fn"], {"rows": 2, "status": {"pending": 1, "bound": 1}})
        self.assertEqual(p["areas"]["actors"]["rows"], 2)

    def test_check(self):
        good = [row("fn:A.x"), row("fn:A.y", "refused", seen="aaaaaaaaaa")]
        self.assertEqual(Z.check_rows(self.PIN, good, self.PIN, Z.progress(self.PIN, good)), [])
        bad = [row("fn:A.x", seen="aaaaaaaaaa"), row("fn:a.X"), row("zz:Q"), row("fn:B", "done"),
               row("fn:C", "bound"), row("fn:D", h="nothex")]
        bad[0]["_nf"] = 3
        errs = Z.check_rows("0" * 40, bad, "short", {})
        for want in ("pin is not a 40-hex", "header pin", "3 fields", "duplicate id", "unknown kind", "status 'done'",
                     "seen must be", "a verdict needs", "not 10 hex", "progress.json is stale"):
            self.assertTrue(any(want in e for e in errs), want)

    def test_mark(self):
        rows = [row("fn:VisualThinker.A"), row("fn:VisualThinker.B", note="old"), row("fn:Actor.A")]
        hit = Z.mark_rows(rows, "fn:VisualThinker.*", "lacking", "no VisualThinker in FUA")
        self.assertEqual([r["id"] for r in hit], ["fn:VisualThinker.A", "fn:VisualThinker.B"])
        self.assertEqual((rows[0]["status"], rows[0]["seen"], rows[0]["note"]), ("lacking", "aaaaaaaaaa", "no VisualThinker in FUA"))
        Z.mark_rows(rows, "fn:VisualThinker.B", "pending", "again", append=True)
        self.assertEqual((rows[1]["seen"], rows[1]["note"]), ("/", "no VisualThinker in FUA again"))
        self.assertEqual(Z.mark_rows(rows, "fn:visualthinker.A", "bound"), [])
        self.assertEqual(rows[2]["status"], "pending")

    def test_left(self):
        rows = [row("fn:Actor.A"), row("fn:Actor.B", "stub-gameplay"), row("field:Actor.C", "bound"), row("class:Weapon", "stub-cosmetic", area=""),
                row("fn:Sector.D", "refused")]
        self.assertEqual(Z.left_counts(rows, "class"), [("Actor", 2), ("Weapon", 1)])
        self.assertEqual(Z.left_counts(rows, "kind"), [("fn", 2), ("class", 1)])
        self.assertEqual(Z.left_counts(rows, "area"), [("base", 2), ("-", 1)])

    def test_areas(self):
        self.assertEqual(Z.area_of("wadsrc/static/zscript/actors/doom/imp.zs"), "actors/doom")
        self.assertEqual(Z.area_of("wadsrc/static/zscript/actors/actor.zs"), "actors")
        self.assertEqual(Z.area_of("wadsrc/static/zscript/doombase.zs"), "base")
        self.assertEqual(Z.area_of("src/playsim/p_mobj.cpp"), "c++")

    def test_rows_from_symbols_and_cpp(self):
        files = {"wadsrc/static/zscript.txt": 'version "4.15.1"\n#include "zscript/actors/base.zs"\n',
                 "wadsrc/static/zscript/actors/base.zs": LIB + "class Map_I32 native { native void Copy(); }",
                 "src/a.cpp": CPP, "src/s.re": "'ui' { RET(ParseVersion >= MakeVersion(2, 4)? TK_UI : TK_Identifier); }"}
        dump = lambda f: dump_for("wadsrc/static/zscript/actors/base.zs", MAP_I32)  # noqa: E731
        version, rows, uz = Z.extract(files, dump)
        ids = {r["id"]: r for r in rows}
        self.assertEqual(version, "4.15.1")
        self.assertEqual(ids["fn:Map_I32.Copy"]["native"], "src/a.cpp:6")
        self.assertEqual(ids["field:Base.Health"]["flags"], "native")
        self.assertEqual(ids["class:Base"]["flags"], "native : Object replaces OldBase")
        self.assertEqual(ids["flag:Actor.SOLID"]["area"], "c++")
        self.assertEqual(ids["hook:Thinker.Tick"]["sig"], "IFVIRTUAL DThinker::CallTick")
        self.assertEqual(ids["kw:ui"]["version"], "2.4.0")
        self.assertEqual(uz["cpp_names"]["actor"], "AActor")
        moved = dict(files, **{"src/a.cpp": "\n\n" + CPP})
        hook = {r["id"]: r for r in Z.extract(moved, dump)[1]}["hook:Thinker.Tick"]
        self.assertEqual(hook["hash"], ids["hook:Thinker.Tick"]["hash"])
        self.assertNotEqual(hook["file"], ids["hook:Thinker.Tick"]["file"])


MAP_I32 = ("class\t\tmap_i32\tzscript/actors/base.zs\t28\tnative\t\t\t\t\t\t\t1111111111\n"
           "fn\tmap_i32\tcopy\tzscript/actors/base.zs\t28\tnative\t\t\t\t\t\t\t2222222222\n")


class SymbolDump(unittest.TestCase):
    """Running the headless test binary: where it is, what it is given, and what a failed run does."""

    def test_the_binary_is_named_or_found(self):
        import tempfile
        self.assertEqual(Z.symbol_exe("nowhere", {"ZS_SYMBOLS_EXE": "x.exe"}), "x.exe")
        with tempfile.TemporaryDirectory() as root:
            write(root, Z.SYMBOL_EXES[1], "")
            self.assertEqual(Z.symbol_exe(root, {}), os.path.join(root, Z.SYMBOL_EXES[1]))
        with self.assertRaises(SystemExit):
            Z.symbol_exe("nowhere", {})

    def test_the_binary_gets_the_script_files_and_its_dump_is_read(self):
        seen = {}

        def run(argv, env=None, **_kw):
            tree = env["ZS_SYMBOLS_ROOT"]
            seen.update(argv=argv, files=sorted(os.path.relpath(os.path.join(d, n), tree).replace(os.sep, "/")
                                               for d, _s, ns in os.walk(tree) for n in ns))
            with open(env["ZS_SYMBOLS_OUT"], "w", encoding="utf-8") as fh:
                fh.write("dump")
            return mock_proc(0)

        files = {"wadsrc/static/zscript.txt": "x", "wadsrc/static/zscript/a/b.zs": "y", "wadsrc/static/x.txt": "z",
                 "src/a.cpp": "w", "wadsrc/static/zscript/c.txt": "v"}
        self.assertEqual(Z.dump_symbols(files, "t.exe", run), "dump")
        self.assertEqual(seen, {"argv": ["t.exe", "--gtest_filter=" + Z.SYMBOL_TEST], "files": ["zscript.txt", "zscript/a/b.zs"]})

    def test_a_failed_dump_exits(self):
        with self.assertRaises(SystemExit):
            Z.dump_symbols({}, "t.exe", lambda argv, **kw: mock_proc(1, "error: no"))
        with self.assertRaises(SystemExit):
            Z.dump_symbols({}, "t.exe", lambda argv, **kw: mock_proc(0))
        with self.assertRaises(SystemExit) as failed:
            Z.dump_symbols({}, "t.exe", lambda argv, **kw: mock_proc(23, "[  PASSED  ] 1 test.", "runtime error: noise\n" * 5000 + "==1==ERROR: LeakSanitizer: detected memory leaks\nDirect leak of 64 byte(s)"))
        self.assertIn("exit 23", str(failed.exception.code))
        self.assertIn("ERROR: LeakSanitizer", str(failed.exception.code))
        self.assertIn("Direct leak of 64", str(failed.exception.code))
        self.assertNotIn("runtime error: noise", str(failed.exception.code))


def mock_proc(code, out="", err=""):
    class Proc:
        returncode, stdout, stderr = code, out, err
    return Proc()


def git(path, *args):
    import subprocess
    out = subprocess.run(["git", "-C", path, "-c", "user.name=t", "-c", "user.email=t@t", "-c", "commit.gpgsign=false"]
                         + list(args), capture_output=True, check=True)
    return out.stdout.decode().strip()


def write(base, rel, text):
    full = os.path.join(base, rel)
    os.makedirs(os.path.dirname(full), exist_ok=True)
    with open(full, "w", encoding="utf-8", newline="\n") as fh:
        fh.write(text)


class Commands(unittest.TestCase):
    """regen, pull, mark, check, next, show and list, against a throwaway git repo standing in for UZDoom."""

    V1 = "class Thing native {\n  native void Keep();\n  void Change() { a = 1; }\n  void Gone() { }\n}\n"
    V2 = "class Thing native {\n  native void Keep();\n  void Change() { a = 2; }\n  void Added() { }\n}\n"

    DUMPS = {
        V1: ("class\t\tthing\tzscript/thing.zs\t1\tnative\t\t\t\t\t\t\t1000000000\n"
             "fn\tthing\tkeep\tzscript/thing.zs\t2\tnative\t\t\t\t\t\t\t2000000000\n"
             "fn\tthing\tchange\tzscript/thing.zs\t3\t\t\t\t\t\t\t\t3000000000\n"
             "fn\tthing\tgone\tzscript/thing.zs\t4\t\t\t\t\t\t\t\t4000000000\n"),
        V2: ("class\t\tthing\tzscript/thing.zs\t1\tnative\t\t\t\t\t\t\t1000000000\n"
             "fn\tthing\tkeep\tzscript/thing.zs\t2\tnative\t\t\t\t\t\t\t2000000000\n"
             "fn\tthing\tchange\tzscript/thing.zs\t3\t\t\t\t\t\t\t\t3000000001\n"
             "fn\tthing\tadded\tzscript/thing.zs\t4\t\t\t\t\t\t\t\t5000000000\n"),
    }

    def setUp(self):
        import tempfile
        from unittest import mock
        self.tmp = tempfile.TemporaryDirectory()
        up = self.up = os.path.join(self.tmp.name, "uz")
        os.makedirs(up)
        git(up, "init", "-q")
        write(up, "wadsrc/static/zscript.txt", 'version "4.15.1"\n#include "zscript/thing.zs"\n')
        write(up, "wadsrc/static/zscript/thing.zs", self.V1)
        write(up, "src/thing.cpp", "DEFINE_ACTION_FUNCTION(DThing, Keep)\n")
        git(up, "add", "-A")
        git(up, "commit", "-qm", "First")
        self.pin1 = git(up, "rev-parse", "HEAD")
        write(up, "wadsrc/static/zscript/thing.zs", self.V2)
        git(up, "commit", "-qam", "Change the thing")
        self.pin2 = git(up, "rev-parse", "HEAD")
        here = os.path.join(self.tmp.name, "zscript")
        os.makedirs(here)
        write(here, "config.json", '{"pin": "%s"}\n' % self.pin1)
        write(here, "index.tsv", "# header\nwadsrc/static/zscript/thing.zs\t%s\n" % self.pin2)
        write(here, "coverage.tsv", "# header\nsha\tdate\ttitle\tstatus\tnote\tours\n%s\td\tChange the thing\tpending\t\t/\n"
              % self.pin2)
        repo = Z.vcs.GitRepo(up)
        repo.fetch = lambda: ""
        self.patches = [mock.patch.object(Z, "CONFIG", os.path.join(here, "config.json")),
                        mock.patch.object(Z, "TSV", os.path.join(here, "zscript.tsv")),
                        mock.patch.object(Z, "PROGRESS", os.path.join(here, "progress.json")),
                        mock.patch.object(Z, "uzdoom_repo", lambda: repo),
                        mock.patch.object(Z, "fua_files", lambda root=None: {}),
                        mock.patch.object(Z, "commit_history",
                                          lambda path, folder=None, limit=6: HISTORY(path, here, limit)),
                        mock.patch.object(Z, "NETFIELDS", os.path.join(here, "netfields.tsv")),
                        mock.patch.object(Z, "dump_symbols",
                                          lambda files: self.DUMPS[files["wadsrc/static/zscript/thing.zs"]])]
        for p in self.patches:
            p.start()

    def tearDown(self):
        for p in self.patches:
            p.stop()
        self.tmp.cleanup()

    def run_main(self, *argv):
        import io
        import contextlib
        out = io.StringIO()
        with contextlib.redirect_stdout(out):
            code = Z.main(list(argv))
        return code, out.getvalue()

    def test_regen_mark_pull_and_the_stale_verdict(self):
        code, out = self.run_main("regen")
        self.assertEqual(code, 0)
        self.assertIn("4 added", out)
        self.assertEqual(self.run_main("list", "fn:*")[1].split("\n")[:3],
                         ["fn:Thing.Keep\tpending", "fn:Thing.Change\tpending", "fn:Thing.Gone\tpending"])
        self.assertIn("1 row marked bound", self.run_main("mark", "fn:Thing.Change", "bound", "--note", "typed")[1])
        self.run_main("mark", "fn:Thing.Gone", "lacking")
        self.assertEqual(self.run_main("check"), (0, "zscript tracker: 4 rows, ok\n"))
        code, out = self.run_main("pull", "--to", "HEAD")
        self.assertEqual(code, 0)
        self.assertIn("1 added, 1 removed, 1 changed", out)
        self.assertIn("fn:Thing.Gone", out)
        self.assertIn("Change the thing", out)
        self.assertEqual(Z.load_config()["pin"], self.pin2)
        code, out = self.run_main("check")
        self.assertEqual((code, out), (0, "zscript tracker: 4 rows, ok, 1 verdicts stale (next --stale)\n"))
        out = self.run_main("next", "--stale")[1]
        self.assertIn("fn:Thing.Change", out)
        self.assertIn("UZDoom changed this since the verdict", out)
        self.assertIn("Change the thing", out)
        self.assertEqual(self.run_main("list", "--stale")[1], "fn:Thing.Change\tbound\n")
        self.assertEqual(self.run_main("list", "*", "--status", "bound")[1], "fn:Thing.Change\tbound\n")
        self.assertIn("native     src/thing.cpp:1", self.run_main("show", "fn:thing.keep")[1])
        self.assertIn("class:Thing", self.run_main("next")[1])
        self.run_main("mark", "*", "refused")
        self.assertEqual(self.run_main("next")[1], "zscript tracker: nothing pending\n")
        self.assertEqual(self.run_main("next", "--stale")[1], "zscript tracker: nothing stale\n")
        self.assertIn("refused 4", self.run_main("progress")[1])

    def test_failures_and_exits(self):
        self.run_main("regen")
        write(os.path.dirname(Z.TSV), "progress.json", "{}\n")
        code, out = self.run_main("check")
        self.assertEqual(code, 1)
        self.assertIn("progress.json is stale", out)
        with self.assertRaises(SystemExit):
            self.run_main("show", "fn:Nope.Nope")
        with self.assertRaises(SystemExit):
            self.run_main("mark", "fn:Nope.*", "bound")
        with self.assertRaises(SystemExit):
            Z.remote_head(Z.uzdoom_repo(), None)
        self.assertEqual(Z.remote_head(Z.uzdoom_repo(), "HEAD"), self.pin2)
        self.assertEqual(Z.read_tsv(os.path.join(self.tmp.name, "missing.tsv")), ("", []))
        self.assertEqual(Z.commit_history("no/such/file.zs", os.path.dirname(Z.TSV)), [])

    def test_missing_clone_exits(self):
        from unittest import mock
        self.patches[3].stop()
        try:
            with mock.patch.dict(os.environ, {"UZDOOM": os.path.join(self.tmp.name, "none")}):
                with self.assertRaises(SystemExit):
                    Z.uzdoom_repo()
        finally:
            self.patches[3].start()

    def test_registry_checks_and_applies_what_the_code_decides(self):
        from unittest import mock
        self.run_main("regen")
        with mock.patch.object(Z, "code_statuses", lambda rows: {"fn:thing.keep": "bound"}):
            self.assertEqual(self.run_main("registry"), (1, "zscript tracker: fn:Thing.Keep is pending, but FUA's code "
                                                            "makes it bound\nzscript tracker: 1 statuses come from "
                                                            "FUA's code, FAIL (registry --apply)\n"))
            self.assertEqual(self.run_main("registry", "--apply"), (0, "zscript tracker: 1 row took the status FUA's code gives\n"))
            self.assertEqual(self.run_main("registry"), (0, "zscript tracker: 1 statuses come from FUA's code, ok\n"))
            self.assertEqual(self.run_main("list", "fn:Thing.Keep")[1], "fn:Thing.Keep\tbound\n")
            self.assertEqual(self.run_main("check")[0], 0)

    def test_code_statuses_read_the_binary_the_cpp_and_the_library(self):
        from unittest import mock
        with mock.patch.object(Z, "registry_dump", lambda: {"fn:a.x": ("bound", "stub-gameplay", False)}), \
                mock.patch.object(Z, "fua_files", lambda: {"src/features/zscript/a.cpp": "DEFINE_ACTION_FUNCTION(DA, x)"}), \
                mock.patch.object(Z, "fua_library", lambda: {}), mock.patch.object(Z, "dump_symbols", lambda files: ""):
            self.assertEqual(Z.code_statuses([]), {"fn:a.x": "bound"})

    def test_fua_library_is_its_script_files_named_as_uzdooms(self):
        base = os.path.join(self.tmp.name, "fua")
        for rel in ("zscript.txt", "zscript/a/b.zs", "zscript/c.txt", "actors/d.txt"):
            write(base, "src/zandronum/wadsrc/static/" + rel, "x")
        self.assertEqual(sorted(Z.fua_library(base)), ["wadsrc/static/zscript.txt", "wadsrc/static/zscript/a/b.zs"])

    def test_fua_files_reads_only_sources_and_actors(self):
        base = os.path.join(self.tmp.name, "fua")
        write(base, "src/zandronum/src/a.cpp", "x")
        write(base, "src/zandronum/src/b.md", "x")
        write(base, "src/zandronum/wadsrc/static/actors/c.txt", "x")
        self.patches[4].stop()
        try:
            self.assertEqual(sorted(Z.fua_files(base)), ["src/zandronum/src/a.cpp", "src/zandronum/wadsrc/static/actors/c.txt"])
        finally:
            self.patches[4].start()


def field(i, flags="native"):
    r = row(i)
    r["flags"] = flags
    return r


def net(i, carrier="send", audience="all", note="n"):
    return {"id": i, "carrier": carrier, "audience": audience, "note": note, "_nf": len(Z.NET_COLUMNS)}


class NetFields(unittest.TestCase):
    def test_engine_fields_are_native_writable_world_fields(self):
        self.assertTrue(Z.is_engine_field(field("field:Actor.Health")))
        self.assertTrue(Z.is_engine_field(field("field:_.menuactive")))
        self.assertFalse(Z.is_engine_field(field("field:Actor.Gravity", "native readonly")))
        self.assertFalse(Z.is_engine_field(field("field:Actor.MyField", "")))
        self.assertFalse(Z.is_engine_field(field("field:PSprite.x")))
        self.assertFalse(Z.is_engine_field(field("fn:Actor.A_Chase")))

    def test_parse(self):
        got = Z.parse_netfields("id\tcarrier\taudience\tnote\nfield:Actor.Health\tsnapshot\tall\thealth\n\n")
        self.assertEqual(got, [dict(id="field:Actor.Health", carrier="snapshot", audience="all", note="health", _nf=4)])

    def test_a_complete_schema_passes(self):
        rows = [field("field:Actor.Health"), field("field:Line.special"), field("fn:Actor.A_Chase")]
        self.assertEqual(Z.check_netfields(rows, [net("field:Actor.Health"), net("field:Line.special", "none", "server")]), [])

    def test_each_fault_is_named(self):
        rows = [field("field:Actor.Health"), field("field:Actor.Speed"), field("field:Sector.Flags")]
        errs = Z.check_netfields(rows, [net("field:Actor.Health", "radio"), net("field:Actor.Health", "send", "friends"),
                                        net("field:Sector.Flags", "none", "all"), net("field:Actor.Gone")])
        self.assertEqual(errs, [
            "netfields.tsv: engine field field:Actor.Speed has no carrier and audience",
            "netfields.tsv (field:Actor.Health): listed 2 times",
            "netfields.tsv (field:Actor.Health): carrier 'radio' is not one of snapshot, changeset, send, none",
            "netfields.tsv (field:Actor.Health): audience 'friends' is not one of server, owner, team, all",
            "netfields.tsv (field:Sector.Flags): a field nothing carries goes to the server alone, and only such a field does",
            "netfields.tsv (field:Actor.Gone): not a writable engine field"])

    def test_show_names_the_carrier(self):
        import io
        import contextlib
        from unittest import mock
        out = io.StringIO()
        with mock.patch.object(Z, "commit_history", return_value=[]), contextlib.redirect_stdout(out):
            Z.show(field("field:Actor.Health"), [net("field:Actor.Health", "snapshot", "all", "health")])
        self.assertIn("network    snapshot to all (health)", out.getvalue())


class Registry(unittest.TestCase):
    """The binding registry: what FUA's C++ binds, the headless binary's registry, and the statuses they give the rows."""

    def test_only_zscripts_code_binds(self):
        self.assertTrue(S.binds_zscript("src/zandronum/src/features/zscript/core/maps.cpp", ""))
        self.assertTrue(S.binds_zscript("src/zandronum/src/g_game.cpp", '#include "features/zscript/vm/vm.h"\n'))
        self.assertFalse(S.binds_zscript("src/zandronum/src/p_enemy.cpp", "DEFINE_ACTION_FUNCTION(AActor, A_Chase)"))
        self.assertFalse(S.binds_zscript("src/zandronum/src/features/zscript/headless/x_zstest.cpp", ""))
        self.assertFalse(S.binds_zscript("src/zandronum/src/features/zscript/a_test.cpp", ""))
        self.assertFalse(S.binds_zscript("src/zandronum/src/features/zscript/a.h", ""))

    def test_exports_are_what_zscripts_macros_bind(self):
        files = {
            "src/features/zscript/a.cpp": "DEFINE_ACTION_FUNCTION_NATIVE(FStringStruct, Mid, StringMid)\n"
                                          "// DEFINE_ACTION_FUNCTION(DObject, Gone)\n"
                                          "#define M(name) DEFINE_ACTION_FUNCTION_NATIVE(name, Copy, C) \\\n\n"
                                          "DEFINE_FIELD_BAM(FProbe, ang, Angle)\nDEFINE_FIELD_FIXED(FProbe, x, X)\n"
                                          "DEFINE_GLOBAL_NAMED(gameact, gameaction)\n",
            "src/p_enemy.cpp": "DEFINE_ACTION_FUNCTION(AActor, A_Chase)\n",
        }
        self.assertEqual(Z.fua_exports(files), {"fn:stringstruct.mid", "field:probe.angle", "field:probe.x", "field:_.gameaction"})

    def test_the_binary_writes_the_registry(self):
        def run(argv, env=None, **_kw):
            self.assertEqual(argv, ["t.exe", "--gtest_filter=" + Z.REGISTRY_TEST])
            with open(env["ZS_REGISTRY_OUT"], "w", encoding="utf-8") as fh:
                fh.write("fn:cvar.saveconfig\trefused\trefused\t0\nfield:_.gameaction\tbound\tstub-gameplay\t1\nnot a row\n")
            return mock_proc(0)

        self.assertEqual(Z.registry_dump("t.exe", run), {"fn:cvar.saveconfig": ("refused", "refused", False),
                                                         "field:_.gameaction": ("bound", "stub-gameplay", True)})
        with self.assertRaises(SystemExit):
            Z.registry_dump("t.exe", lambda argv, **kw: mock_proc(1, "error: no"))

    def test_the_code_decides_natives_by_the_rules_and_script_bodies_by_their_hash(self):
        registry = {"fn:a.bound": ("bound", "stub-gameplay", True), "fn:a.glue": ("bound", "stub-gameplay", False),
                    "fn:a.stub": ("bound", "stub-cosmetic", False), "fn:a.no": ("refused", "refused", True)}
        library = [dict(kind="fn", owner="A", name="Same", flags=set(), hash="1"),
                   dict(kind="fn", owner="A", name="Changed", flags=set(), hash="2"),
                   dict(kind="fn", owner="A", name="Bound", flags={"native"}, hash="3"),
                   dict(kind="class", owner="", name="A", flags=set(), hash="4"),
                   dict(kind="field", owner="A", name="Exported", flags={"native"}, hash="5"),
                   dict(kind="field", owner="A", name="Unexported", flags={"native"}, hash="6"),
                   dict(kind="field", owner="A", name="Script", flags=set(), hash="7")]
        rows = [row("fn:A.Same", h="1"), row("fn:A.Changed", h="9"), row("class:A", h="4"),
                dict(row("flag:A.HAS"), fua="flag thingdef_data.cpp:1"), row("flag:A.LACKS"),
                dict(row("prop:A.Has"), fua="prop thingdef_properties.cpp:1"), dict(row("prop:A.Named"), fua="var thingdef.cpp:1")]
        self.assertEqual(Z.derive(registry, {"fn:a.glue", "field:a.exported", "field:a.script"}, library, rows),
                         {"fn:a.bound": "bound", "fn:a.glue": "bound", "fn:a.stub": "stub-cosmetic", "fn:a.no": "refused",
                          "fn:a.same": "script", "field:a.exported": "bound", "flag:a.has": "bound", "prop:a.has": "bound"})

    def test_a_row_of_a_class_fua_declares_on_another_takes_its_homes_status(self):
        registry = {"fn:inventory.a_fire": ("bound", "stub-gameplay", False)}
        rows = [row("fn:StateProvider.A_Fire"), row("fn:StateProvider.A_Other"), row("fn:Weapon.A_Fire")]
        self.assertEqual(Z.home_id("fn:StateProvider.A_Fire"), "fn:inventory.a_fire")
        self.assertEqual(Z.home_id("class:StateProvider"), "class:stateprovider")
        self.assertEqual(Z.derive(registry, set(), [], rows),
                         {"fn:inventory.a_fire": "stub-gameplay", "fn:stateprovider.a_fire": "stub-gameplay"})

    def test_a_row_must_agree_with_the_code_and_apply_makes_it(self):
        h = "aaaaaaaaaa"
        rows = [row("fn:A.Bound"), row("fn:A.Stale", "stub-gameplay", seen="bbbbbbbbbb"), row("fn:A.Right", "bound", seen=h),
                row("fn:A.Gone", "bound", seen=h), row("field:A.Gone", "stub-cosmetic", seen=h),
                row("fn:A.Refused", "refused", seen=h), row("class:A", "bound", seen=h), row("fn:A.Lacking", "lacking", seen=h)]
        derived = {"fn:a.bound": "bound", "fn:a.stale": "stub-gameplay", "fn:a.right": "bound"}
        self.assertEqual(Z.check_registry(rows, derived), ["fn:A.Bound is pending, but FUA's code makes it bound",
                                                           "fn:A.Gone is bound, but FUA's library does not declare it so",
                                                           "field:A.Gone is stub-cosmetic, but FUA's library does not declare it so"])
        self.assertEqual([r["id"] for r in Z.apply_registry(rows, derived)], ["fn:A.Bound", "fn:A.Stale"])
        self.assertEqual([(r["status"], r["seen"]) for r in rows[:2]], [("bound", h), ("stub-gameplay", h)])
        self.assertEqual(len(Z.check_registry(rows, derived)), 2)


class Repo(unittest.TestCase):
    def test_committed_tracker_passes_its_check(self):
        cfg = Z.load_config()
        pin, rows = Z.read_tsv()
        import json
        with open(Z.PROGRESS, encoding="utf-8") as fh:
            prog = json.load(fh)
        self.assertEqual(Z.check_rows(pin, rows, cfg["pin"], prog), [])
        self.assertEqual(Z.check_netfields(rows, Z.read_netfields()), [])


if __name__ == "__main__":
    unittest.main()
