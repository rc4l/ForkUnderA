import { test } from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { accPaths, splitTop, specialEntries, parseSpecial, parseBcsCommon, parseAccHeaders, accValue, vecDeclarations, buildAccHeader,
  currentAccHeader, compileAcs, everyCallLibrary, runAccHeader, engineLineSpecials, engineFunctions, functionNameFaults, ACC_HEADER, ENGINE_SPECIALS, ENGINE_ACS,
  VEC_MAX_ARGS } from "../src/accheader.mjs";

const BCS = `/* a header */
#library
strict namespace {
enum { OFF = 0 };
enum {
   LINE_FRONT,   // 0
   LINE_BACK
};
enum { HUDMSG_LOG = 0x8000'0000, CR_GRAY = 0x10, CR_GREY = CR_GRAY, CR_NEXT };
enum : fixed { NO_CHANGE = 32767.0 };
enum : bool { DB_ORDER_ASC = false, DB_ORDER_DESC = true };
special
   80:Acs_Execute(int,int;int,int,int):int:0,
   -91:QuakeEx(int,int,int,int,int,int,int,str;int,
      fixed,fixed):bool,
   -24020:fua_GetActorHandle(int;int):int,
   -24054:fua_TraceCallback(int,int function(int,int)?;int):bool,
   -24040:fua_QueryCreate():int;
}
`;
const ACC = [`special\n\t80:ACS_Execute(2,5),\n\t-207:Floor(1);\n`, `#define TRUE 1\n#DEFINE off 0\n#define CR_GRAY 5   // comment\n`];
const VEC = `enum {\n   FUA_VEC_FUNC = 24012,\n   FUA_VEC_ABI = 1,\n};\nenum { FUA_VEC_LENGTH2 = 1, FUA_VEC_UNIT2 };\n`;

test("ACC is FUACTL_ACC, its headers beside it unless FUACTL_ACC_INCLUDE says, and none when unset", () => {
  assert.deepEqual(accPaths({}), { exe: "", include: "" });
  assert.deepEqual(accPaths({ FUACTL_ACC: "X:/acc/acc.exe" }), { exe: "X:/acc/acc.exe", include: "X:/acc" });
  assert.equal(accPaths({ FUACTL_ACC: "X:/acc/acc.exe", FUACTL_ACC_INCLUDE: "Y:/inc" }).include, "Y:/inc");
});

test("a special list ends at the first semicolon outside parentheses, as one inside marks optional parameters", () => {
  assert.deepEqual(splitTop("a(b,c),d", ","), ["a(b,c)", "d"]);
  assert.deepEqual(specialEntries("special 1:A(int;int), 2:B(); enum {}").map((s) => s.trim()), ["1:A(int;int)", "2:B()"]);
  assert.equal(parseSpecial("not a special"), null);
  assert.deepEqual(parseSpecial(" 80:Acs_Execute(int,int;int,int,int):int:0"), { number: 80, name: "Acs_Execute", min: 2, max: 5, bccOnly: false });
  assert.deepEqual(parseSpecial("-24040:fua_QueryCreate():int"), { number: -24040, name: "fua_QueryCreate", min: 0, max: 0, bccOnly: false });
  assert.equal(parseSpecial("-24054:fua_TraceCallback(int,int function(int,int)?;int):bool").bccOnly, true);
  assert.deepEqual([parseSpecial("-24054:fua_TraceCallback(int,int function(int,int)?;int):bool").min, parseSpecial("-24054:fua_TraceCallback(int,int function(int,int)?;int):bool").max], [2, 3]);
});

test("zcommon.bcs's constants come in order with ACC's values, counting on from literals and from names", () => {
  const { constants, specials } = parseBcsCommon(BCS);
  assert.deepEqual(constants.map((c) => `${c.name}=${c.value}`), ["OFF=0", "LINE_FRONT=0", "LINE_BACK=1", "HUDMSG_LOG=0x80000000", "CR_GRAY=0x10",
    "CR_GREY=CR_GRAY", "CR_NEXT=CR_GREY + 1", "NO_CHANGE=32767.0", "DB_ORDER_ASC=0", "DB_ORDER_DESC=1"]);
  assert.deepEqual(specials.map((s) => [s.name, s.min, s.max]), [["Acs_Execute", 2, 5], ["QuakeEx", 8, 11], ["fua_GetActorHandle", 1, 2],
    ["fua_TraceCallback", 2, 3], ["fua_QueryCreate", 0, 0]]);
  assert.equal(parseBcsCommon("enum { A = -0x10, B };").constants[1].value, "-15");
  assert.equal(accValue(" 0x1'0000 | true "), "0x10000 | 1");
});

test("ACC's own headers give their specials' arguments as written and their defines in any case", () => {
  const { specials, defines } = parseAccHeaders(ACC);
  assert.deepEqual(specials, [{ number: 80, name: "ACS_Execute", args: "2,5" }, { number: -207, name: "Floor", args: "1" }]);
  assert.deepEqual(defines, [{ name: "TRUE", value: "1" }, { name: "off", value: "0" }, { name: "CR_GRAY", value: "5" }]);
});

test("fua_Vec comes from fua_vec.h's function number, with its operations, and from nothing without it", () => {
  const vec = vecDeclarations(VEC);
  assert.deepEqual(vec.specials, [{ number: -24012, name: "fua_Vec", min: 1, max: VEC_MAX_ARGS }]);
  assert.deepEqual(vec.constants.map((c) => `${c.name}=${c.value}`), ["FUA_VEC_FUNC=24012", "FUA_VEC_ABI=1", "FUA_VEC_LENGTH2=1", "FUA_VEC_UNIT2=2"]);
  assert.deepEqual(vecDeclarations("").specials, []);
});

test("the header holds zcommon.bcs's names, fua_Vec, and only the ACC names zcommon.bcs lacks, leaving out what needs zt-bcc", () => {
  const text = buildAccHeader(BCS, ACC, VEC);
  const lines = text.split("\n");
  assert.ok(lines.every((l) => !l.startsWith("//") || l.startsWith("// [Doruk-Aksoy] ")));
  assert.ok(text.includes("// [Doruk-Aksoy] Left out, as they need zt-bcc: fua_TraceCallback."));
  const specials = lines.filter((l) => l.startsWith("\t"));
  assert.deepEqual(specials, ["\t80:Acs_Execute(2,5),", "\t-91:QuakeEx(8,11),", "\t-24020:fua_GetActorHandle(1,2),", "\t-24040:fua_QueryCreate(0),",
    "\t-24012:fua_Vec(1,8),", "\t-207:Floor(1);"]);
  const defines = lines.filter((l) => l.startsWith("#define"));
  assert.ok(defines.includes("#define CR_GRAY 0x10") && defines.includes("#define TRUE 1") && defines.includes("#define FUA_VEC_UNIT2 2"));
  assert.ok(!defines.includes("#define off 0") && !defines.includes("#define CR_GRAY 5"));
  assert.ok(!buildAccHeader(BCS.replace(/.*fua_TraceCallback.*\n/, ""), []).includes("Left out"));
});

test("an ACC line special the engine never defined is left out and named, while ACC's functions and zcommon.bcs's specials stay", () => {
  assert.deepEqual([...engineLineSpecials("DEFINE_SPECIAL(Door_Close, 10, 2, 3, 3)\n  DEFINE_SPECIAL( Plat_Stop ,61,1,1,1)\n// DEFINE_SPECIAL(X, 9)\n")], [10, 61]);
  const acc = [`special\n\t80:ACS_Execute(2,5),\n\t143:Player_RemoveItem(2),\n\t144:Player_GiveItem(2),\n\t-207:Floor(1);\n`];
  const text = buildAccHeader(BCS, acc, "", new Set([10]));
  assert.ok(text.includes("// [Doruk-Aksoy] Left out, as no engine ever gave these ACC line specials an action: Player_RemoveItem (143), Player_GiveItem (144)."));
  assert.deepEqual(text.split("\n").filter((l) => l.startsWith("\t")).slice(-2), ["\t-24040:fua_QueryCreate(0),", "\t-207:Floor(1);"]);
  assert.ok(text.includes("\t80:Acs_Execute(2,5),"));
  assert.ok(buildAccHeader(BCS, acc).includes("\t143:Player_RemoveItem(2),"));
});

const ENGINE_ENUM = `enum EACSFunctions
{
\tACSF_GetLineUDMFInt=1,
\tACSF_Two, // a comment, with a comma
\tASCF_Typo = 64,
\tACSF_QuakeEx = 91,
\tACSF_ForceToSpectate = 106,
\tACSF_Floor = 207,
\tACSF_fua_QueryCreate = 24040,
};
`;

test("the engine's functions read by number, ASCF_ spellings and comments too", () => {
  assert.deepEqual([...engineFunctions(ENGINE_ENUM)],
    [[1, "GetLineUDMFInt"], [2, "Two"], [64, "Typo"], [91, "QuakeEx"], [106, "ForceToSpectate"], [207, "Floor"], [24040, "fua_QueryCreate"]]);
  assert.equal(engineFunctions("no enum here").size, 0);
});

test("a zcommon.bcs function whose number the engine gives another fails, unless it is an alias or one the engine lacks", () => {
  const engine = engineFunctions(ENGINE_ENUM);
  const bcs = (entries) => `special\n${entries.join(",\n")};\n`;
  assert.deepEqual(functionNameFaults(bcs(["-91:QuakeEx(int)", "-106:KickFromGame(int,str)", "-207:ZDoom_Floor(fixed)", "-24040:fua_querycreate()", "80:Acs_Execute(int)",
    "-210:ScriptCall(str)", "-805:Polyobj_SetFlagsEx(int)", "-100000:__EndOfList__(10)"]), engine), []);
  assert.deepEqual(functionNameFaults(bcs(["-64:Strcasecmp(str,str)", "-2:CheckSolidFooting(int)", "-149:GetNetworkState()"]), engine),
    ["Strcasecmp (-64): the engine's 64 is Typo", "CheckSolidFooting (-2): the engine's 2 is Two", "GetNetworkState (-149): the engine has no function 149"]);
});

test("the current header needs a zt-bcc checkout and ACC's headers, and says which is missing", () => {
  const bcc = { lib: "B:/zt/lib" }, acc = { include: "A:/acc" };
  const files = { [path.join("B:/zt/lib", "zcommon.bcs")]: BCS, [path.resolve("B:/zt/src/fua_vec.h")]: VEC,
    [path.join("A:/acc", "zspecial.acs")]: ACC[0], [path.join("A:/acc", "zdefs.acs")]: ACC[1], [path.join("A:/acc", "zwvars.acs")]: "",
    [ENGINE_SPECIALS]: "DEFINE_SPECIAL(ACS_Execute, 80, 1, 5, 5)\n", [ENGINE_ACS]: ENGINE_ENUM };
  const exists = (f) => f in files, read = (f) => files[f];
  assert.equal(currentAccHeader({ bcc, acc, exists, read }).text, buildAccHeader(BCS, [ACC[0], ACC[1], ""], VEC, new Set([80])));
  assert.deepEqual(currentAccHeader({ bcc, acc, exists, read }).nameFaults,
    ["fua_GetActorHandle (-24020): the engine has no function 24020", "fua_TraceCallback (-24054): the engine has no function 24054"]);
  assert.match(currentAccHeader({ bcc: { lib: "N:/lib" }, acc, exists, read }).why, /no zt-bcc checkout/);
  assert.match(currentAccHeader({ bcc, acc: { include: "" }, exists, read }).why, /no ACC headers at \(unset\)/);
  assert.match(currentAccHeader({ bcc, acc: { include: "N:/acc" }, exists, read }).why, /no ACC headers at N:\/acc/);
});

test("ACC compiles against fua.acs's folder, and an error, a warning or a failed run throws with what it said", () => {
  const dir = fs.mkdtempSync(path.join(os.tmpdir(), "acc-test-"));
  let args;
  const ok = (exe, a) => { args = a; fs.writeFileSync(a[3], "OBJ"); return { status: 0, stdout: "Error reporting improvements by Ty Halderman\n" }; };
  assert.equal(compileAcs("code", "accone", dir, { exe: "acc", header: "H:/docs/fua.acs" }, ok).toString(), "OBJ");
  assert.deepEqual(args.slice(0, 2), ["-i", "H:/docs"]);
  assert.equal(fs.readFileSync(path.join(dir, "accone.acs"), "utf8"), "code");
  assert.throws(() => compileAcs("code", "acctwo", dir, { exe: "acc" }, () => ({ status: 0, stdout: "banner\n**** ERROR ****\nx.acs:1: bad" })), /acctwo doesn't compile with ACC:\n\*{4} ERROR[\s\S]*bad/);
  assert.throws(() => compileAcs("code", "acctwo", dir, { exe: "acc" }, () => ({ status: 0, stdout: "**** WARNING ****" })), /WARNING/);
  assert.throws(() => compileAcs("code", "acctwo", dir, { exe: "acc" }, () => ({ status: 1, stderr: "boom" })), /doesn't compile with ACC/);
});

test("the every-call library calls each function with its least arguments, one at least, and with its most", () => {
  const lib = everyCallLibrary("special\n\t1:A(0),\n\t2:B(0,2),\n\t-3:C(2,3);\n");
  assert.ok(lib.startsWith('#library "fuaacc"\n#include "fua.acs"\n'));
  assert.deepEqual(lib.split("\n").filter((l) => l.startsWith("\t")), ["\tA();", "\tA();", "\tB(0);", "\tB(0, 0);", "\tC(0, 0);", "\tC(0, 0, 0);"]);
});

test("acc-header skips without its sources, fails on a stale header or a failed compile, and writes and checks otherwise", () => {
  const text = buildAccHeader(BCS, ACC, VEC);
  let written = null;
  const deps = (over) => ({ current: () => ({ text, why: "" }), acc: { exe: "acc" }, header: "H:/fua.acs", compile: () => Buffer.from(""), exists: () => true,
    read: () => text.replace(/\n/g, "\r\n"), writeFile: (f, t) => { written = [f, t]; }, tmp: () => "T:/", ...over });
  assert.deepEqual(runAccHeader({}, deps({ current: () => ({ text: null, why: "no ACC" }) })), { lines: ["SKIP acc-header: no ACC"], code: 0 });
  assert.deepEqual(runAccHeader({}, deps({ current: () => ({ text, why: "", nameFaults: ["X (-2): the engine's 2 is Y"] }) })),
    { lines: ["FAIL acc-header: zcommon.bcs's X (-2): the engine's 2 is Y"], code: 1 });
  assert.match(runAccHeader({}, deps({ read: () => "old" })).lines[0], /^FAIL acc-header: H:\/fua\.acs is not what zcommon\.bcs makes/);
  assert.equal(runAccHeader({}, deps({ exists: () => false })).code, 1);
  assert.deepEqual(runAccHeader({}, deps({})), { lines: ["PASS acc-header: checked 6 functions and 15 constants, each function called with its least and most arguments under ACC"], code: 0 });
  assert.equal(written, null);
  assert.equal(runAccHeader({ write: true }, deps({ read: () => "old" })).code, 0);
  assert.deepEqual(written, ["H:/fua.acs", text]);
  const failed = runAccHeader({}, deps({ compile: () => { throw new Error("fuaacc doesn't compile with ACC:\nbad"); } }));
  assert.deepEqual([failed.code, failed.lines[0]], [1, "FAIL acc-header: fuaacc doesn't compile with ACC:\nbad"]);
});

// [Doruk-Aksoy] Runs where the zt-bcc checkout and an ACC are found (FUACTL_ACC), as no CI machine has ACC.
test("the checked-in fua.acs is what zcommon.bcs makes now", (t) => {
  const { text, why } = currentAccHeader();
  if (!text) return t.skip(why);
  assert.equal(fs.readFileSync(ACC_HEADER, "latin1").replace(/\r\n/g, "\n"), text);
});
