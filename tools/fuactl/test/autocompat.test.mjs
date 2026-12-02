import { test } from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { secretMap, missileMap, mikoMap, buildPk3, judgeCase, readProbe, uzdoomChain, runInUzdoom, CASES, UZDOOM_CASES, TARGETS, LINE, SECRET, MIKO_FLOOR, PROBE, PROBE_TIC } from "../scenarios/autocompat.mjs";

test("the secret hall's blocks carry the three transfer lines and feed four distinct targets", () => {
  const { map, targets } = secretMap();
  const specials = map.lines.filter((l) => l.special).map((l) => [l.special, l.tag]);
  assert.deepEqual(specials, [[LINE.raise, 1], [LINE.trigger, 2], [LINE.numeric, 3], [LINE.trigger, 4]]);
  assert.equal(new Set(Object.values(targets)).size, 4);
  assert.equal(map.sectors[targets.own].special, 9);
  assert.deepEqual(TARGETS, targets);
});

test("the missile hall puts the lamp between player 1 and the barrel, and the other starts off its line", () => {
  const things = missileMap().things;
  const at = (type) => things.find((t) => t.type === type);
  assert.ok(at(1).x < at(85).x && at(85).x < at(2035).x);
  for (const type of [2, 3, 4]) assert.notEqual(at(type).y, 128);
});

test("the mikoportal room sits on vanilla's lowest floor with the medikit near its ceiling", () => {
  const m = mikoMap();
  assert.equal(m.sectors[1].heightfloor, MIKO_FLOOR);
  assert.ok(m.things.find((t) => t.type === 2012).height < m.sectors[1].heightceiling - MIKO_FLOOR);
});

test("each case's pk3 holds its MAPINFO and COMPLVL, and the probe only for UZDoom", () => {
  const text = (c, o) => buildPk3(c, o).toString("latin1");
  const byName = Object.fromEntries(CASES.map((c) => [c.name, c]));
  assert.ok(!text(byName["miko-off"]).includes("mapinfo.txt"));
  assert.ok(text(byName["miko-mapinfo"]).includes("compat_emulatemikoportals = 1"));
  assert.ok(text(byName["miko-complvl"]).includes("complvl.txt"));
  assert.ok(text(byName["miko-off"], { probe: true }).includes("ZxAutocompatProbe"));
  assert.ok(PROBE.includes(`maptime != ${PROBE_TIC}`));
});

test("a case is judged by its kind's reading, an our-default case against our default", () => {
  const byName = Object.fromEntries(CASES.map((c) => [c.name, c]));
  const all = { raise: 1, trigger: 1, numeric: 1, own: 1 };
  assert.equal(judgeCase(byName["secrets-autocompat"], all), null);
  assert.equal(judgeCase(byName["secrets-autocompat"], { ...all, raise: 0 }), "secrets-autocompat: raise target is not a secret, UZDoom's is");
  assert.equal(judgeCase(byName["secrets-autocompat-off"], { raise: 0, trigger: 0, numeric: 1, own: 1 }), "secrets-autocompat-off: numeric target is a secret, UZDoom's is not");
  assert.equal(judgeCase(byName["secrets-our-default"], all), "secrets-our-default: raise target is a secret, our default's is not; trigger target is a secret, our default's is not; numeric target is a secret, our default's is not");
  assert.equal(judgeCase(byName["missile-autocompat"], { barrelDies: true }), null);
  assert.equal(judgeCase(byName["missile-autocompat"], { barrelDies: false }), "missile-autocompat: the barrel stood, UZDoom's dies");
  assert.equal(judgeCase(byName["missile-our-default"], { barrelDies: true }), "missile-our-default: the barrel died, our default's stands");
  assert.equal(judgeCase(byName["miko-off"], { wraps: false }), null);
  assert.equal(judgeCase(byName["miko-off"], { wraps: true }), "miko-off: the medikit kept dropping back in, UZDoom's stays");
  assert.equal(judgeCase(byName["miko-mapinfo"], { wraps: false }), "miko-mapinfo: the medikit stayed on its floor, UZDoom's keeps dropping back in");
  assert.equal(judgeCase(byName["miko-off"], null), "miko-off: never read");
});

test("the probe's lines are read back per kind, and a missing line is no reading", () => {
  const log = "zxsecret 1 0 1 1\nzxbarrel 0\nzxmiko 1\n";
  assert.deepEqual(readProbe("secrets", log), { raise: 1, trigger: 0, numeric: 1, own: 1 });
  assert.deepEqual(readProbe("missile", log), { barrelDies: true });
  assert.deepEqual(readProbe("missile", "zxbarrel 1"), { barrelDies: false });
  assert.deepEqual(readProbe("miko", log), { wraps: true });
  for (const kind of ["secrets", "missile", "miko"]) assert.equal(readProbe(kind, ""), null);
});

test("UZDoom's chain plays a kind's steps and quits after the probe reports", () => {
  assert.equal(uzdoomChain("secrets"), `wait 3;+forward;wait 140;-forward;wait 20;wait ${PROBE_TIC};quit`);
  assert.ok(uzdoomChain("missile").includes("give rocketlauncher;wait 2;use RocketLauncher"));
});

test("UZDoom runs every case with its cvars and is judged by its log", () => {
  const dir = fs.mkdtempSync(path.join(os.tmpdir(), "autocompat-test-"));
  const calls = [];
  const answers = { secrets: "zxsecret 1 1 1 1", missile: "zxbarrel 0", miko: "zxmiko 1" };
  const r = runInUzdoom({ dir, run: (o) => { calls.push(o); return answers[UZDOOM_CASES[calls.length - 1].kind]; } });
  assert.equal(calls.length, UZDOOM_CASES.length);
  assert.ok(UZDOOM_CASES.every((c) => !c.oursOnly) && UZDOOM_CASES.length < CASES.length);
  assert.deepEqual(calls[1].extra, ["+sv_autocompat", "0"]);
  assert.equal(r.failed, 1);
  assert.match(r.line, /^FAIL uzdoom: secrets-autocompat-off/);
  const all = runInUzdoom({ dir, run: (o) => {
    const c = CASES.find((x) => o.pk3.endsWith(`${x.name}.pk3`));
    if (c.kind === "secrets") return `zxsecret ${["raise", "trigger", "numeric", "own"].map((k) => c.expect[k]).join(" ")}`;
    if (c.kind === "missile") return `zxbarrel ${c.barrelDies ? 0 : 1}`;
    return `zxmiko ${c.wraps ? 1 : 0}`;
  } });
  assert.equal(all.line, `PASS uzdoom: all ${UZDOOM_CASES.length} cases as expected`);
  assert.equal(SECRET, 0x400);
});
