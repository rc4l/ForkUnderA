import { test } from "node:test";
import assert from "node:assert/strict";
import { CASES, iniText, readIni, judgeSettings, judgeSaved, judgeKeys } from "../scenarios/configimport.mjs";

test("an old ini is written as sections and read back, names in lower case", () => {
  const text = iniText({ GlobalSettings: { A: 1, b: "x=y" }, "Doom.Bindings": { J: "+jump" } });
  assert.equal(text, "[GlobalSettings]\nA=1\nb=x=y\n\n[Doom.Bindings]\nJ=+jump\n");
  assert.deepEqual(readIni(`loose=1\n# note=1\r\n${text}`), { globalsettings: { a: "1", b: "x=y" }, "doom.bindings": { j: "+jump" } });
});

test("settings are judged by value, numbers however they are written", () => {
  assert.deepEqual(judgeSettings("x", { a: "2.5", b: "true" }, { a: "2.50", b: "true" }), []);
  assert.deepEqual(judgeSettings("x", { a: "2.5", b: "true" }, { a: null, b: "false" }), ["x: a is null, want 2.5", "x: b is false, want true"]);
});

test("the saved ini needs the keys, the unloaded mod's keys and no server setting", () => {
  const good = { "doom.bindings": { j: "+jump" }, "doom.dndkeys.bindings": { f: "+dnd_cast" }, "doom.localserverinfo": { sv_cheats: "false" } };
  assert.deepEqual(judgeSaved("x", good), []);
  assert.equal(judgeSaved("x", { "doom.localserverinfo": { sv_cheats: "true" } }).length, 3);
});

test("a start's keys are the old ones, with ours only for our own commands", () => {
  const good = { j: '"j" = "+jump"', comma: '"," = "fua_clip"', t: '"t" = ""' };
  assert.deepEqual(judgeKeys("x", good), []);
  assert.equal(judgeKeys("x", { j: "", comma: "", t: '"t" = "messagemode2"' }).length, 3);
});

test("no old ini names a volume, which would unmute the test engine", () => {
  for (const c of CASES) assert.doesNotMatch(iniText(c.ini), /volume/);
});
