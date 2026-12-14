import { test } from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { KINDS, CASES, DOORS, LINE, ON_LINE, PASSUSE, BOOM_PUSH, SCROLL_SPEED, PROBE_TIC, DECORATE, probeScript, buildPk3, judgeCase, readProbe, uzdoomChain, runInUzdoom } from "../scenarios/compatrules.mjs";

const byName = Object.fromEntries(CASES.map((c) => [c.name, c]));

test("every kind has an on and an off case on a map of its own, PassUse's only on", () => {
  assert.equal(new Set(Object.values(KINDS).map((k) => k.map)).size, Object.keys(KINDS).length);
  for (const kind of Object.keys(KINDS)) assert.ok(byName[`${kind}-on`]);
  assert.equal(byName["usepass-off"], undefined);
  assert.equal(CASES.length, 2 * Object.keys(KINDS).length - 1);
});

test("the door maps read the closed door block their line opens", () => {
  for (const [kind, i] of Object.entries(DOORS)) {
    const { map } = KINDS[kind].build();
    assert.equal(map.sectors[i].heightceiling, 0);
    const tag = map.sectors[i].id;
    assert.ok(map.lines.some((l) => l.special && l.tag === tag), `${kind}'s door has a line`);
  }
});

test("the use maps differ only in the walk line's PassUse bit", () => {
  const walk = (m) => m.lines.find((l) => l.special === LINE.walkOpen);
  assert.equal(walk(KINDS.use.build().map).doomflags, 0);
  assert.equal(walk(KINDS.usepass.build().map).doomflags, PASSUSE);
});

test("the player starts exactly on the walk line, which runs north so vanilla's test puts the start behind it", () => {
  const { map } = KINDS.pointonline.build();
  const walk = map.lines.find((l) => l.special === LINE.walkOpen);
  const [a, b] = [map.vertices[walk.v1], map.vertices[walk.v2]];
  assert.ok(a.x === ON_LINE.x && b.x === ON_LINE.x && b.y > a.y);
  assert.ok(a.y < ON_LINE.y && ON_LINE.y < b.y);
  assert.deepEqual([map.things[0].x, map.things[0].y, map.things[0].angle], [ON_LINE.x, ON_LINE.y, 0]);
});

test("the windy room carries Boom's push bit, without which no pusher acts on it", () => {
  const { map } = KINDS.wind.build();
  assert.ok(map.sectors.some((s) => s.id === 7 && (s.special & BOOM_PUSH)));
});

test("the demon stands in a pit deeper than it is tall, facing the player on its edge", () => {
  const { map } = KINDS.melee.build();
  const pit = map.sectors.find((s) => s.heightfloor < 0);
  assert.ok(-pit.heightfloor > 56);
  const [player, demon] = map.things;
  assert.ok(player.x < 256 && demon.x > 256 && demon.angle === 180);
});

test("a case's pk3 sets its kind's flag only when on, and carries the probe only for UZDoom", () => {
  const text = (c, o) => buildPk3(c, o).toString("latin1");
  assert.ok(text(byName["skull-on"]).includes(`map ${KINDS.skull.map} "Compat" { compat_nosoulceilbounce = 1 }`));
  assert.ok(!text(byName["skull-off"]).includes("mapinfo.txt"));
  assert.ok(text(byName["skull-off"], { probe: true }).includes("ZxCompatRulesProbe"));
  assert.ok(!text(byName["skull-on"]).includes("zscript.txt"));
  assert.ok(text(byName["count-on"]).includes("ZxBiter : Demon") && DECORATE.includes("A_FireCustomMissile(\"FatShot\")"));
});

test("UZDoom's probe reports each door's highest ceiling and every other kind at its tic", () => {
  const z = probeScript();
  for (const [kind, i] of Object.entries(DOORS)) assert.ok(z.includes(`level.sectors[${i}].CenterCeiling()`) && z.includes(`zx${kind} %f`));
  for (const kind of ["scroll", "skull", "count", "wind", "melee"]) assert.ok(z.includes(`"zx${kind} `), kind);
  assert.ok(z.includes(`maptime != ${PROBE_TIC}`));
});

test("a reading is judged by its kind's outcome against the case's, and a missing one fails", () => {
  assert.equal(judgeCase(byName["count-on"], 1), null);
  assert.equal(judgeCase(byName["count-on"], 2), "count-on: the lost soul is counted (2), in UZDoom the lost soul is not counted");
  assert.equal(judgeCase(byName["count-off"], 2), null);
  assert.equal(judgeCase(byName["hitscan-on"], 0), null);
  assert.equal(judgeCase(byName["hitscan-off"], 124), null);
  assert.equal(judgeCase(byName["hitscan-on"], 124), "hitscan-on: the door opened (124), in UZDoom the door stayed shut");
  assert.equal(judgeCase(byName["usepass-on"], 124), null);
  assert.equal(judgeCase(byName["scroll-off"], SCROLL_SPEED), null);
  assert.equal(judgeCase(byName["scroll-on"], SCROLL_SPEED * 1.1), "scroll-on: the floor carried the player by its scroll (0.275), in UZDoom the floor carried the player by Boom's strict rule");
  assert.equal(judgeCase(byName["scroll-on"], SCROLL_SPEED * 0.2), null);
  assert.equal(judgeCase(byName["skull-off"], 1), null);
  assert.equal(judgeCase(byName["skull-on"], 0), null);
  assert.equal(judgeCase(byName["wind-on"], 40), null);
  assert.equal(judgeCase(byName["wind-off"], 0), null);
  assert.equal(judgeCase(byName["melee-on"], 3), null);
  assert.equal(judgeCase(byName["melee-off"], 0), null);
  assert.equal(judgeCase(byName["melee-on"], undefined), "melee-on: never read");
  assert.equal(judgeCase(byName["melee-on"], NaN), "melee-on: never read");
});

test("the probe's lines are read per kind, a kind's name never matching a longer one", () => {
  const log = "zxuse 124.000000\nzxusepass 0.000000\nzxscroll 0.250000\nzxwind -3.5";
  assert.equal(readProbe("use", log), 124);
  assert.equal(readProbe("usepass", log), 0);
  assert.equal(readProbe("scroll", log), 0.25);
  assert.equal(readProbe("wind", log), -3.5);
  assert.equal(readProbe("melee", log), null);
});

test("UZDoom's chain plays the kind's steps, never ours-only toggles, and quits after the probe", () => {
  assert.equal(uzdoomChain("use"), `wait 3;+use;wait 4;-use;wait 100;wait ${PROBE_TIC};quit`);
  assert.ok(!uzdoomChain("melee").includes("notarget"));
  assert.ok(uzdoomChain("projlines").includes("give ZxFatGun;wait 2;use ZxFatGun"));
});

test("UZDoom runs every case on its own map and is judged by its log", () => {
  const dir = fs.mkdtempSync(path.join(os.tmpdir(), "compatrules-test-"));
  const calls = [];
  const bad = runInUzdoom({ dir, run: (o) => { calls.push(o); return ""; } });
  const uz = CASES.filter((c) => !KINDS[c.kind].oursOnly);
  assert.equal(calls.length, uz.length);
  assert.ok(!calls.some((o) => /voodoo/.test(o.pk3)), "an ours-only case went to UZDoom");
  assert.equal(calls[0].map, KINDS[CASES[0].kind].map);
  assert.equal(bad.failed, 1);
  assert.match(bad.line, /^FAIL uzdoom: count-on: never read/);
  const value = (c) => {
    const want = c.on ? KINDS[c.kind].on : KINDS[c.kind].off;
    return { count: want ? 1 : 2, scroll: want ? 0 : SCROLL_SPEED, skull: want ? 1 : 0, wind: want ? 9 : 0, melee: want ? 2 : 0 }[c.kind] ?? (want ? 124 : 0);
  };
  const good = runInUzdoom({ dir, run: (o) => { const c = CASES.find((x) => o.pk3.endsWith(`${x.name}.pk3`)); return `zx${c.kind} ${value(c)}`; } });
  assert.equal(good.line, `PASS uzdoom: all ${uz.length} cases as expected`);
});

test("the voodoo doll case is ours alone, strict scrolling under both, and judged against MBF21's rule", () => {
  const on = CASES.find((c) => c.name === "voodoo-on"), off = CASES.find((c) => c.name === "voodoo-off");
  const text = (c) => buildPk3(c).toString("latin1");
  assert.match(text(on), /compat_boomscrollstrict = 1 compat_fua_voodoocarry = 1/);
  assert.match(text(off), /compat_boomscrollstrict = 1 \}/);
  assert.equal(judgeCase(on, 0.25), null);
  assert.equal(judgeCase(off, 0.02), null);
  assert.equal(judgeCase(on, 0.02), "voodoo-on: the voodoo doll crept at the floor's carry (0.02), where MBF21 has it that the floor brought the voodoo doll up to its speed");
});
