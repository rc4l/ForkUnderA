// [Doruk-Aksoy] The anonymous-function blocks scenario: its actors, its pk3 and its judges' readings.
import { test } from "node:test";
import assert from "node:assert/strict";
import { CHECKS, KIDS, STEPS, GIVES, LIVE_SPOT, LOOKS, FIELDS, HELD, checkClass, checksFor, checkDecorate, buildDecorate, buildMap, buildDecorateBlocksPk3, judgeWorld,
  stepFault, judgeUzdoomLog, uzdoomChain, runInUzdoom, REFUSALS, refusalsFor, refusalDecorate, refusalPk3, refusalFault } from "../scenarios/decorateblocks.mjs";
import { readPk3 } from "../src/udmf.mjs";
import { CORPSE, CORPSE_TICS } from "../scenarios/decorateblocks.mjs";
import fs from "node:fs";
import os from "node:os";
import path from "node:path";

test("every check is a block frame of its own class, ending at Passed or Failed", () => {
  for (const c of CHECKS) {
    const text = checkDecorate(c);
    assert.match(text, new RegExp(`actor ${checkClass(c)} \\d+`), c.id);
    assert.ok(/\{/.test(c.states.join("\n")), `${c.id} has a block`);
    assert.ok(text.includes("Passed:") && text.includes("Failed:"), c.id);
  }
});

test("a block that returns a state returns one on every path, as UZDoom requires", () => {
  for (const c of checksFor(false)) {
    for (const st of c.states.filter((s) => /return state/.test(s) && /\{ if/.test(s))) assert.match(st, /(else \{ |\} )return state\("[A-Za-z]+"\); \}( \})?$/, c.id);
  }
});

test("UZDoom leaves out only the loop budget, which its VM never stops, and the MBF21 jump its DECORATE gives no label", () => {
  assert.deepEqual(CHECKS.filter((c) => c.fua).map((c) => c.id), ["mbfjump", "loopbudget"]);
  for (const id of ["mbfjump", "loopbudget"]) {
    assert.ok(!buildDecorate({ withFua: false }).includes(checkClass({ id })), id);
    assert.ok(buildDecorate().includes(checkClass({ id })), id);
  }
});

test("the map has the starts, every check and the live spot; the pk3 its lumps", () => {
  const m = buildMap();
  assert.ok(m.things.some((t) => t.type === 1));
  assert.ok(m.things.some((t) => t.id === LIVE_SPOT));
  for (const h of HELD) assert.ok(m.things.some((t) => t.type === h.num), h.cls);
  assert.equal(m.things.filter((t) => t.type >= 31500 && t.type < 31600).length, CHECKS.length);
  const text = buildDecorateBlocksPk3().toString("latin1");
  for (const name of ["maps/MAP01.wad", "decorate.txt"]) assert.ok(text.includes(name), name);
  for (const g of GIVES) assert.ok(buildDecorate().includes(`actor ${g} :`), g);
});

// [Doruk-Aksoy] The fields actor's row as world.actors lists it, members nested.
const fieldsRow = (members = {}) => ({ c: FIELDS.cls, health: 321, hgt: 40, grav: 0.5, clip: 3, thru: 5,
  members: { speed: 10, friction: 0.5, step: 30, drop: 40, bounce: 0.25, wallbounce: 0.5, special: 80, react: 3, args: [0, 8, 0, 0, 0], ...members } });
const world = (runs, extra = []) => [...CHECKS.flatMap((c) => Array(runs).fill({ c: `ZxPass_${c.id}` })),
  ...Object.entries(KIDS).flatMap(([c, n]) => Array(n * runs).fill({ c })),
  ...Array(runs).fill({ c: LOOKS.cls, ...LOOKS.want }), ...Array(runs).fill(fieldsRow()),
  ...Array(runs).fill({ c: CORPSE.cls, members: { special: 0 } }), ...extra];

test("judgeWorld wants a pass marker and each kid once a run, and no fail marker", () => {
  assert.deepEqual(judgeWorld(world(1)), []);
  assert.deepEqual(judgeWorld(world(2), { runs: 2 }), []);
  assert.deepEqual(judgeWorld(world(1), { runs: 2 }).length, CHECKS.length + Object.keys(KIDS).length + HELD.length);
  assert.deepEqual(judgeWorld(world(1, [{ c: "ZxFail_while" }])), ["while (while) failed"]);
  assert.deepEqual(judgeWorld(world(1, [{ c: "ZxBlockSpecialKid" }])), ["2 ZxBlockSpecialKid, not 1"]);
  assert.deepEqual(judgeWorld(world(1).filter((a) => a.c !== "ZxPass_for")), ["for (for) left 0 pass markers, not 1"]);
});

test("judgeWorld wants the looks actor's written fields on every one it holds", () => {
  assert.deepEqual(judgeWorld(world(1).filter((a) => a.c !== LOOKS.cls)), [`0 ${LOOKS.cls}, not 1`]);
  const unscaled = world(1).map((a) => (a.c === LOOKS.cls ? { ...a, sx: 1, alpha: 1 } : a));
  assert.deepEqual(judgeWorld(unscaled), [`${LOOKS.cls} holds alpha 1, not 0.5, sx 1, not 2`]);
  assert.ok(buildDecorate({ withFua: false }).includes(`actor ${LOOKS.cls} ${LOOKS.num}`));
});

// [Kaori-Chani] The corpse's block sets a special a death clears, judged under the snapshot.
test("judgeWorld wants the corpse's special cleared, unjudged on a legacy client", () => {
  const kept = world(1).map((a) => (a.c === CORPSE.cls
    ? { c: CORPSE.cls, members: { special: 130 } } : a));
  assert.deepEqual(judgeWorld(kept), [`${CORPSE.cls} holds members.special 130, not 0`]);
  assert.deepEqual(judgeWorld(kept, { snap: false }), []);
  assert.deepEqual(judgeWorld(world(1).filter((a) => a.c !== CORPSE.cls), { snap: false }),
    [`0 ${CORPSE.cls}, not 1`]);
  const def = buildDecorate();
  assert.ok(def.includes(`actor ${CORPSE.cls} ${CORPSE.num}`));
  assert.ok(def.includes(`TNT1 A ${CORPSE_TICS} { special = 130; }\n\t\tTNT1 A 0 A_Die`));
  assert.ok(def.includes("TNT1 A 0 A_Die\n\t\tTNT1 A -1\n"),
    "held after A_Die, which a legacy client skips, not stopped");
  assert.ok(/actor ZxBlockCorpse[^]*\+SHOOTABLE[^]*Death:\n\t\tTNT1 A -1/.test(def));
});

test("judgeWorld wants every member the fields actor writes, a nested one and an args element among them", () => {
  const unsent = world(1).map((a) => (a.c === FIELDS.cls ? { ...fieldsRow({ speed: 0, args: [0, 0, 0, 0, 0] }), grav: undefined } : a));
  assert.deepEqual(judgeWorld(unsent), [`${FIELDS.cls} holds grav undefined, not 0.5, members.speed 0, not 10, members.args.1 0, not 8`]);
  assert.deepEqual(judgeWorld(world(1).map((a) => (a.c === FIELDS.cls ? { c: FIELDS.cls } : a))).length, 1, "a row with no members is a fault, not a crash");
  assert.match(buildDecorate({ withFua: false }), /actor ZxBlockFields \d+[^]*args\[1\]\+\+;/);
});

test("stepFault names each count that is off", () => {
  const keep = STEPS.find((s) => s.id === "usekeep");
  assert.equal(stepFault(keep, "ZxBlockKeep #12 (1/25)\nZxKeepMark #13 (1/10)\n"), null);
  assert.equal(stepFault(keep, "ZxKeepMark #13 (1/10)\n"), "usekeep (a Use block returning false keeps its item; ZxBlockKeep 0, not 1)");
});

test("judgeUzdoomLog wants each shared check passed twice and each step's listing right", () => {
  const passes = checksFor(false).flatMap((c) => [`zxcheck ${c.id} pass`, `zxcheck ${c.id} pass`]).join("\n");
  const listings = STEPS.map((s) => `zxstep ${s.id}\n${Object.entries(s.marks).filter(([, n]) => n).map(([c, n]) => `${c} #1 (${n}/10)`).join("\n")}`).join("\n");
  assert.deepEqual(judgeUzdoomLog(`${passes}\n${listings}`), []);
  assert.deepEqual(judgeUzdoomLog(`${passes}\nzxcheck while fail\n${listings}`), ["while (while) failed"]);
  const once = passes.replace("zxcheck for pass\n", "");
  assert.deepEqual(judgeUzdoomLog(`${once}\n${listings}`), ["for (for) passed 1 times, not 2"]);
  assert.ok(judgeUzdoomLog(passes).includes("weaponstate printed nothing"));
});

test("the UZDoom chain runs the checks again before the steps, then quits", () => {
  const chain = uzdoomChain();
  assert.ok(chain.indexOf("puke 40") < chain.indexOf("zxstep weaponstate"));
  assert.ok(chain.endsWith("quit"));
});

test("refusalFault wants the load stopped with the refusal's message", () => {
  const field = REFUSALS.find((r) => r.id === "readonly");
  assert.match(refusalDecorate(field), /\{ x = 5; \}/);
  assert.equal(refusalFault(field, `Script error, "decorate.txt" line 7:\n${field.error}\n`, true), null);
  assert.equal(refusalFault(field, "", false), "readonly (a read-only native member) did not stop the load");
  assert.match(refusalFault(field, "other text", true), /without "'x' is read-only; use A_Warp"/);
  assert.equal(refusalFault(field, field.error.replace("'x'", "'X'"), true), null, "a field prints in whatever case the name table first saw");
});

test("every refusal is one actor of its own in a pk3, and UZDoom shares them all", () => {
  assert.deepEqual(REFUSALS.filter((r) => !refusalsFor(false).includes(r)).map((r) => r.id), []);
  for (const r of REFUSALS) {
    assert.match(refusalDecorate(r), new RegExp(`actor ZxRefusal_${r.id}\\b`), r.id);
    assert.deepEqual(readPk3(refusalPk3(r)).map((f) => f.name), ["decorate.txt"], r.id);
  }
  assert.match(refusalDecorate(REFUSALS.find((r) => r.id === "somepaths")), /\{ if \(health > 0\) \{ return state\("Spawn"\); \} \}/);
  // [Doruk-Aksoy] A refusal's own properties, such as the array it indexes past, go in its actor.
  assert.match(refusalDecorate(REFUSALS.find((r) => r.id === "constindexwrite")), /\tvar int user_a\[3\];\n[^]*\{ user_a\[3\] = 1; \}/);
});

test("runInUzdoom runs UZDoom on OpenGL unless asked for another backend, the checks and then each shared refusal", () => {
  const dir = fs.mkdtempSync(path.join(os.tmpdir(), "decorateblocks-uz-test-"));
  const seen = [];
  const run = (o) => { seen.push([o.backend, path.basename(o.pk3)]); return ""; };
  assert.equal(runInUzdoom({ dir, run }).failed, 1);
  runInUzdoom({ dir, run, backend: "vulkan" });
  const per = 1 + refusalsFor(false).length;
  assert.deepEqual(seen.map(([b]) => b), [...Array(per).fill("gl"), ...Array(per).fill("vulkan")]);
  assert.deepEqual(seen.slice(0, per).map(([, f]) => f), ["decorateblocks-uz.pk3", ...refusalsFor(false).map((r) => `refusal-${r.id}.pk3`)]);
  fs.rmSync(dir, { recursive: true, force: true });
});

test("runInUzdoom passes a refusal UZDoom stops on with its message, and names one it loads", () => {
  const dir = fs.mkdtempSync(path.join(os.tmpdir(), "decorateblocks-uz-test-"));
  const refusal = (o) => refusalsFor(false).find((r) => o.pk3.endsWith(`refusal-${r.id}.pk3`));
  const stops = (o) => { const r = refusal(o); return r ? `Script error, "decorate.txt" line 7:\n${r.uzdoomError || r.error}\n` : ""; };
  assert.ok(!runInUzdoom({ dir, run: stops }).line.includes("UZDoom:"));
  // [Doruk-Aksoy] UZDoom words a read-only member its own way, so our message in its log is no pass.
  const ours = (o) => { const r = refusal(o); return r ? `Script error, "decorate.txt" line 7:\n${r.error}\n` : ""; };
  assert.ok(runInUzdoom({ dir, run: ours }).line.includes('UZDoom: readonly (a read-only native member) stopped the load without "Expression must be a modifiable value"'));
  const loads = (o) => (refusal(o) ? "MAP01 - Entryway\n" : "");
  assert.ok(runInUzdoom({ dir, run: loads }).line.includes("UZDoom: breakoutside (a break outside a loop) did not stop the load"));
  fs.rmSync(dir, { recursive: true, force: true });
});
