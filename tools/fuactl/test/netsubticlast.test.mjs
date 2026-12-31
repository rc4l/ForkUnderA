// [Doruk-Aksoy] Last frames that fit in one tic by speed or fraction: their times, and that whole tics put the Stop further off than a leave may come early.
import test from "node:test";
import assert from "node:assert/strict";
import { STAY, decorateOf } from "../scenarios/netlastframes.mjs";
import { CASES, CONFIGS, FRACTION, SPED, SPEED, buildSubTicLastPk3, framesText }
  from "../scenarios/netsubticlast.mjs";

const named = (name) => CASES.find((c) => c.name === name);

test("both timings run the four frames in a tic, and whole tics after the first take over 12", () => {
  const total = ({ first, stay }) => first + (3 * stay);
  assert.ok(total(FRACTION) < 1);
  assert.equal(total(SPED) / SPEED, total(FRACTION));
  assert.ok(3 * SPED.stay > 12);
});

test("each kind ends plainly, by a jump and removed, at each timing", () => {
  assert.equal(new Set(CASES.map((c) => c.name)).size, CASES.length);
  assert.equal(CASES.filter((c) => c.ways.length === 2).length, CASES.length / 3);
  assert.equal(CASES.filter((c) => c.removed && (c.ways[0] === "")).length, CASES.length / 3);
});

test("a case's frames carry their times, and only a sped class its speed", () => {
  const sped = framesText(named("barrel sped jump"));
  assert.ok(sped.includes(`BAL1 D ${STAY} fua_NoScale\n`));
  assert.ok(sped.includes("TNT1 A 5 A_Jump(128, \"Go\")\n") && sped.includes("  Go:\n"));
  assert.ok(sped.includes("TNT1 A 5\n    Stop\n"));
  assert.match(sped, /TNT1 A 1 A_SpawnItemEx\("ZxLastMarkA"/);
  const removed = framesText(named("trail fraction removed"));
  assert.ok(removed.includes("fua_NoScale ACS_ExecuteAlways(2, 0)\n"));
  assert.ok(removed.includes("TNT1 A 0.25 A_SpawnItemEx"));
  const speeds = decorateOf(CASES, framesText).match(/fua_AnimSpeed "(Death|Spawn)", 20/g);
  assert.equal(speeds.length, CASES.length / 2);
  assert.equal(speeds.filter((s) => s.includes("Spawn")).length, speeds.length / 4);
  assert.ok(buildSubTicLastPk3().toString("latin1").includes("decorate.txt"));
  assert.deepEqual(CONFIGS.map((c) => c.name), ["snap3", "snap3ping100", "snap3ping100loss"]);
});
