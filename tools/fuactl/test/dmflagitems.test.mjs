// [Doruk-Aksoy] The dmflag items scenario: its items and map, each setting's checks, its judges and its UZDoom run.
import test from "node:test";
import assert from "node:assert/strict";
import { DECORATE, ITEMS, SETTINGS, SIDES, CONFIGS, checksFor, buildMap, buildItemsPk3, judgeLaunch, judgeNetplay, runInUzdoom } from "../scenarios/dmflagitems.mjs";

test("each own item is defined at its editor number, and every item stands in the room with its own tid", () => {
  for (const [name, num] of ITEMS.filter(([n]) => n.startsWith("Zx"))) assert.match(DECORATE, new RegExp(`actor ${name} : \\w+ ${num}\\b`), name);
  const things = buildMap().things.filter((t) => t.id);
  assert.deepEqual(things.map((t) => t.id), ITEMS.map(([, , tid]) => tid));
  assert.equal(new Set(things.map((t) => `${t.x},${t.y}`)).size, ITEMS.length, "no two items share a spot");
  assert.ok(things.every((t) => t.x > 0 && t.x < 1024));
  const text = buildItemsPk3().toString("latin1");
  for (const s of ["maps/MAP01.wad", "decorate.txt", "cvarinfo.txt"]) assert.ok(text.includes(s), s);
});

test("each setting removes its own kind and the megasphere, and keeps the rest", () => {
  const want = (setting) => Object.fromEntries(checksFor(setting).map(([what, , tid, n]) => [tid, n]));
  const health = want("nohealth"), armor = want("noarmor");
  assert.equal(health[31], 0); assert.equal(health[37], 1); assert.equal(health[36], 0); assert.equal(health[41], 0, "a HealthPickup is health, as UZDoom flags it");
  assert.equal(armor[31], 1); assert.equal(armor[37], 0); assert.equal(armor[36], 0); assert.equal(armor[40], 0);
  for (const tid of [42, 43, 44]) assert.ok(health[tid] === 1 && armor[tid] === 1, `control ${tid} stays`);
  assert.match(checksFor("noarmor")[6][0], /^GreenArmor removed under sv_noarmor$/);
});

test("the sides and configs each turn one setting on with alwaysapplydmflags", () => {
  assert.deepEqual(SIDES.map((s) => s.name), Object.keys(SETTINGS));
  assert.equal(SIDES[0].launchCvars.sv_nohealth, 1);
  assert.equal(SIDES[1].launchCvars.sv_noarmor, 1);
  assert.ok(SIDES.every((s) => s.launchCvars.alwaysapplydmflags === 1));
  assert.equal(CONFIGS[0].serverCvars.sv_nohealth, 1);
  assert.equal(CONFIGS[1].serverCvars.sv_noarmor, 1);
  assert.equal(CONFIGS[1].serverCvars.fua_snap, 1);
});

// [Doruk-Aksoy] A fake engine whose counter reads `value`, recording what it was asked.
const fake = (value, asked = []) => ({ waitTics: async () => {}, exec: async (c, text) => { asked.push(text); return text === "zx_dmflagitems" ? `"zx_dmflagitems" is "${value}"` : ""; } });

test("judgeLaunch pukes its side's script and names a failed item", async () => {
  const asked = [];
  assert.equal((await judgeLaunch("c", null, "MAP01 noarmor", { side: SIDES[1] }, fake(1, asked))).failed, 0);
  assert.ok(asked.includes("puke 2"));
  const bad = await judgeLaunch("c", null, "MAP01 nohealth", { side: SIDES[0] }, fake(1 + 2));
  assert.equal(bad.failed, 1);
  assert.match(bad.line, /Stimpack removed under sv_nohealth/);
  assert.match((await judgeLaunch("c", null, "x", { side: SIDES[0] }, fake(0))).line, /the checks never ran/);
});

test("an API pass's renamed side keeps the setting of the side it came from", async () => {
  const asked = [];
  assert.deepEqual(SIDES.map((s) => s.setting), Object.keys(SETTINGS));
  const ogl = { ...SIDES[1], name: "ogl" };
  assert.equal((await judgeLaunch("c", null, "MAP01 ogl", { side: ogl }, fake(1, asked))).failed, 0);
  assert.ok(asked.includes("puke 2"));
});

test("judgeNetplay judges the server under its config's setting", async () => {
  const set = { server: { c: "s" }, clients: [] };
  const asked = [];
  assert.equal((await judgeNetplay(set, "lan-nohealth MAP01", { ...fake(1, asked), config: CONFIGS[0] })).failed, 0);
  assert.ok(asked.includes("puke 1"));
  assert.equal((await judgeNetplay(set, "snap-noarmor MAP01", { ...fake(1 + 4), config: CONFIGS[1] })).failed, 1);
});

test("runInUzdoom runs each setting with its dmflags and judges each counter", () => {
  const runs = [];
  const r = runInUzdoom({ run: (o) => { runs.push(o); return runs.length === 1 ? '"zx_dmflagitems" is "1"' : ""; } });
  assert.deepEqual(runs.map((o) => o.extra), [["+alwaysapplydmflags", "1", "+sv_nohealth", "1"], ["+alwaysapplydmflags", "1", "+sv_noarmor", "1"]]);
  assert.match(runs[1].chain, /puke 2;wait 3;zx_dmflagitems;quit$/);
  assert.equal(r.failed, 1);
  assert.equal(r.line, "FAIL uzdoom: noarmor: the checks never ran");
});
