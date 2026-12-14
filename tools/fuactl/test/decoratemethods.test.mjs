// [Doruk-Aksoy] The Actor-method scenario and the marker-check harness it shares with decorateuzdoom.
import { test } from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { CHECKS, buildDecorate, buildMap, checkSpot, runInUzdoom, ROOM_SIZE, FIRST_NUM } from "../scenarios/decoratemethods.mjs";
import { actorDef, checkActor, checksDecorate, judgeMarkers, judgeLogVerdicts, verdictLine, endsSequence } from "../src/decoratechecks.mjs";

test("every method check has its actor, both markers, something spawning each, and a doomednum the map places", () => {
  const decorate = buildDecorate();
  const map = buildMap();
  CHECKS.forEach((c, i) => {
    assert.match(decorate, new RegExp(`actor ZxChk_${c.id} ${FIRST_NUM + i}\\n`), c.id);
    assert.match(decorate, new RegExp(`A_SpawnItemEx\\("ZxPass_${c.id}"`), c.id);
    assert.match(decorate, new RegExp(`A_SpawnItemEx\\("ZxFail_${c.id}"`), c.id);
    assert.ok(map.things.some((t) => t.type === FIRST_NUM + i), `${c.id} is placed`);
    const { x, y } = checkSpot(i);
    assert.ok(x > 0 && x < ROOM_SIZE && y > 0 && y < ROOM_SIZE - 64, `${x},${y}`);
  });
  assert.equal(new Set(CHECKS.map((c) => c.id)).size, CHECKS.length);
  const names = [...decorate.matchAll(/^actor (\S+)/gm)].map((m) => m[1]);
  assert.deepEqual(names.filter((n, i) => names.indexOf(n) !== i), [], "no class twice");
});

test("a check actor settles, runs its states, and falls into Failed unless its last line ends the sequence", () => {
  const c = { id: "x", what: "x", states: ["TNT1 A 0"], props: ["Health 5"], vars: ["var int user_n;"] };
  const text = checkActor(c, 7);
  assert.match(text, /^actor ZxChk_x 7\n/);
  assert.match(text, /\tvar int user_n;\n\t\+NOGRAVITY\n\tHealth 5\n/);
  assert.match(text, /\t\tTNT1 A 2\n\t\tTNT1 A 0\n\t\tGoto Failed\n\tPassed:\n/);
  const ended = checkActor({ ...c, states: ["Stop"] }, null, { className: "Other", verdictBy: true });
  assert.match(ended, /^actor Other\n/);
  assert.doesNotMatch(ended, /Goto Failed|Passed:/);
  assert.match(ended, /\tFailed:\n/);
  assert.ok(endsSequence("Goto Passed") && endsSequence("Loop") && !endsSequence("TNT1 A 0"));
  assert.equal(checksDecorate([c], () => 1), actorDef("ZxPass_x", ["+NOGRAVITY", "+NOINTERACTION"]) + actorDef("ZxFail_x", ["+NOGRAVITY", "+NOINTERACTION"]) + checkActor(c, 1));
});

test("the judges read markers and logged verdicts, a missing one being a fault", () => {
  const checks = [{ id: "a", what: "A" }, { id: "b", what: "B" }, { id: "c", what: "C" }];
  assert.deepEqual(judgeMarkers([{ c: "ZxPass_a" }, { c: "ZxFail_b" }, { c: "ZxPass_b" }], checks), ["b (B) failed", "c (C) left no marker"]);
  assert.deepEqual(judgeLogVerdicts("zxcheck a pass\nzxcheck b fail\n", checks), ["b (B) failed", "c (C) logged nothing"]);
  assert.equal(verdictLine("L", [], "fine"), "PASS L: fine");
  assert.equal(verdictLine("L", ["x", "y"], "fine"), "FAIL L: x; y");
});

test("UZDoom's side runs the pk3 on MAP01 and passes only when every check logs a pass", () => {
  const dir = fs.mkdtempSync(path.join(os.tmpdir(), "decoratemethods-test-"));
  let asked = null;
  const pass = runInUzdoom({ dir, run: (o) => { asked = o; return CHECKS.map((c) => `zxcheck ${c.id} pass`).join("\n"); } });
  assert.equal(pass.failed, 0);
  assert.equal(pass.line, `PASS uzdoom: ${CHECKS.length} method checks pass in UZDoom`);
  assert.equal(asked.map, "MAP01");
  assert.ok(fs.existsSync(asked.pk3));
  assert.match(asked.chain, /quit$/);
  const fail = runInUzdoom({ dir, run: () => `zxcheck ${CHECKS[0].id} fail` });
  assert.equal(fail.failed, 1);
  assert.match(fail.line, new RegExp(`^FAIL uzdoom: ${CHECKS[0].id} \\(`));
  fs.rmSync(dir, { recursive: true, force: true });
});
