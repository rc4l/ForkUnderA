// [Doruk-Aksoy] The anonymous-function blocks scenario: its actors, its pk3 and its judges' readings.
import { test } from "node:test";
import assert from "node:assert/strict";
import { CHECKS, KIDS, STEPS, GIVES, LIVE_SPOT, LOOKS, checkClass, checksFor, checkDecorate, buildDecorate, buildMap, buildDecorateBlocksPk3, judgeWorld,
  stepFault, judgeUzdoomLog, uzdoomChain, runInUzdoom, fieldWriteFault, FIELD_WRITE_DECORATE, FIELD_WRITE_ERROR } from "../scenarios/decorateblocks.mjs";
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
  assert.ok(m.things.some((t) => t.type === LOOKS.num));
  assert.equal(m.things.filter((t) => t.type >= 31500 && t.type < 31600).length, CHECKS.length);
  const text = buildDecorateBlocksPk3().toString("latin1");
  for (const name of ["maps/MAP01.wad", "decorate.txt"]) assert.ok(text.includes(name), name);
  for (const g of GIVES) assert.ok(buildDecorate().includes(`actor ${g} :`), g);
});

const world = (runs, extra = []) => [...CHECKS.flatMap((c) => Array(runs).fill({ c: `ZxPass_${c.id}` })),
  ...Object.entries(KIDS).flatMap(([c, n]) => Array(n * runs).fill({ c })), ...Array(runs).fill({ c: LOOKS.cls, ...LOOKS.want }), ...extra];

test("judgeWorld wants a pass marker and each kid once a run, and no fail marker", () => {
  assert.deepEqual(judgeWorld(world(1)), []);
  assert.deepEqual(judgeWorld(world(2), { runs: 2 }), []);
  assert.deepEqual(judgeWorld(world(1), { runs: 2 }).length, CHECKS.length + Object.keys(KIDS).length + 1);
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

test("fieldWriteFault wants the load stopped with the action named", () => {
  assert.match(FIELD_WRITE_DECORATE, /\{ speed = 5; \}/);
  assert.equal(fieldWriteFault(`Script error, "decorate.txt" line 7:
${FIELD_WRITE_ERROR}
`, "1 errors during actor postprocessing"), null);
  assert.equal(fieldWriteFault("", null), "a native field's write did not stop the load");
  assert.match(fieldWriteFault("other text", "1 errors during actor postprocessing"), /without "'speed' cannot be assigned/);
});

test("runInUzdoom runs UZDoom on OpenGL unless asked for another backend", () => {
  const dir = fs.mkdtempSync(path.join(os.tmpdir(), "decorateblocks-uz-test-"));
  const seen = [];
  const run = (o) => { seen.push(o.backend); return ""; };
  assert.equal(runInUzdoom({ dir, run }).failed, 1);
  runInUzdoom({ dir, run, backend: "vulkan" });
  assert.deepEqual(seen, ["gl", "vulkan"]);
  fs.rmSync(dir, { recursive: true, force: true });
});

test("fieldWriteFault finds the message whatever case the field prints in", () => {
  assert.equal(fieldWriteFault(FIELD_WRITE_ERROR.replace("'speed'", "'Speed'"), "1 errors during actor postprocessing"), null);
});
