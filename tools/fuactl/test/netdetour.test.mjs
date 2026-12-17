import { test } from "node:test";
import assert from "node:assert/strict";
import { DETOURS, MARK, PROOF, SWITCH_TID, FLASH_TID, ACTIVATE_SCRIPT, DEACTIVATE_SCRIPT, MARK_TICS, CHECK_AFTER, SETTLE_TICS, CONFIGS, decorate, buildMap, buildDetourPk3, classCounts, marksOf, markFaults } from "../scenarios/netdetour.mjs";

test("the configs are snapshot level 3, plain and at 100 ms", () => {
  assert.deepEqual(CONFIGS.map((c) => [c.name, c.players, c.observers, c.lag || ""]), [["snap3", 1, 1, ""], ["snap3ping100", 1, 1, "100,100"]]);
  for (const c of CONFIGS) {
    assert.equal(c.serverCvars.fua_snap, 1);
    assert.equal(c.serverCvars.fua_snap_nolegacy, 3);
  }
});

// [Doruk-Aksoy] Each detour is zero tics back into the loop's lit frame, or a record would show it and the scenario would test a branch.
test("each detour spawns its marker and proof at zero tics and returns to the loop", () => {
  const text = decorate();
  for (const d of DETOURS) {
    assert.match(text, new RegExp(`${d.name}:\\s+SMRT A 0 A_SpawnItemEx\\("${MARK}${d.name}"[^\\n]*\\n\\s+SMRT A 0 A_SpawnItemEx\\("${PROOF}"[^\\n]*\\n\\s+Goto Spawn\\+1`));
    assert.ok(text.includes(`actor ${MARK}${d.name} : ${MARK} {}`));
  }
  assert.match(text, new RegExp(`actor ${MARK}\\s*\\{[^}]*\\+CLIENTSIDEONLY`));
  assert.ok(!new RegExp(`actor ${PROOF}\\s*\\{[^}]*CLIENTSIDEONLY`).test(text), "the proof is networked");
  assert.match(text, /Spawn:\s+SMRT A 1\s+SMRT A 2 bright\s+Goto Spawn\+1/);
});

test("a marker outlives its check and is gone before the next detour", () => {
  assert.ok(MARK_TICS > CHECK_AFTER);
  assert.ok(CHECK_AFTER + SETTLE_TICS > MARK_TICS);
});

test("the scripts send the switch through Active or Inactive and the flash through Flash", () => {
  assert.deepEqual(DETOURS.map((d) => [d.name, d.script]), [["Active", ACTIVATE_SCRIPT], ["Inactive", DEACTIVATE_SCRIPT], ["Flash", ACTIVATE_SCRIPT]]);
  const textmap = buildMap().textmap();
  assert.match(textmap, new RegExp(`id = ${SWITCH_TID};`));
  assert.match(textmap, new RegExp(`id = ${FLASH_TID};`));
  assert.ok(buildDetourPk3().length > 0);
});

test("markers are read by detour name, other classes left out", () => {
  const reply = { thinkers: [{ class: `${MARK}Active`, count: 1 }, { class: PROOF, count: 2 }] };
  assert.deepEqual(marksOf(reply), { Active: 1, Inactive: 0, Flash: 0 });
  assert.equal(classCounts(reply)[PROOF], 2);
  assert.deepEqual(classCounts(null), {});
});

test("each detour sent wants exactly one marker, every other none", () => {
  assert.deepEqual(markFaults({ Active: 1, Inactive: 0, Flash: 1 }, ["Active", "Flash"]), []);
  assert.deepEqual(markFaults({ Active: 0, Inactive: 0, Flash: 2 }, ["Active", "Flash"]),
    [`0 ${MARK}Active, want 1`, `2 ${MARK}Flash, want 1`]);
  assert.deepEqual(markFaults({ Active: 1, Inactive: 1, Flash: 0 }, ["Inactive"]), [`1 ${MARK}Active, want 0`]);
});
