import { test } from "node:test";
import assert from "node:assert/strict";
import { judgeRefs, buildActorRefsPk3, SCRIPTS, WARNING, DECORATE, REFUSED, TID } from "../scenarios/actorrefs.mjs";
import { refOf, REF_MAX } from "../scenarios/acshandles.mjs";
import { PCD } from "../src/acs.mjs";

const warn = (kind) => `${kind}: a TID at or below -1073741824 is an actor reference in FUA, so it was not given.\n`;
const R = refOf(1), A = refOf(2), T = refOf(9);
const good = {
  load: `${warn("map thing")}${warn("ChangeTid")}`,
  r1: `r1 ${R} 1 20 1 ${A} ${A} ${A} 1 1 20 1`,
  r2: `${warn("Thing_ChangeTID")}${warn("Spawn")}r2 0 1 1 1 1 1 1 1 6`,
  r3: "r3 0 0 0 1",
  r4: `r4 ${T} ${T}`,
};

test("the run passes with every step's answer and names each wrong one", () => {
  assert.deepEqual(judgeRefs(good), []);
  assert.match(judgeRefs({ ...good, r1: `r1 -1 1 20 1 ${A} ${A} ${A} 1 1 20 1` }).join(), /gave -1, not a reference/);
  assert.match(judgeRefs({ ...good, r1: `r1 ${R} 1 20 1 0 ${A} ${A} 1 1 20 1` }).join(), /p-code gave 0/);
  assert.match(judgeRefs({ ...good, r1: `r1 ${R} 1 20 1 ${A} ${A} ${A} 1 0 0 1` }).join(), /TID -4 counted 0 with health 0/);
  assert.match(judgeRefs({ ...good, r2: `${warn("Spawn")}r2 0 1 1 1 1 1 1 1 6` }).join(), /Thing_ChangeTID warned 0 times/);
  assert.match(judgeRefs({ ...good, r2: `${warn("Thing_ChangeTID")}${warn("Spawn")}r2 0 1 1 1 1 1 1 0 6` }).join(), /with TID -3 1 counting 0/);
  assert.match(judgeRefs({ ...good, r2: `${warn("Thing_ChangeTID")}${warn("Thing_ChangeTID")}${warn("Spawn")}r2 0 1 1 1 1 1 1 1 6` }).join(), /warned 2 times/);
  assert.match(judgeRefs({ ...good, r3: "r3 1 20 1 1" }).join(), /after Thing_Remove the reference read 1 20 1/);
  assert.match(judgeRefs({ ...good, r4: `r4 0 ${T}` }).join(), new RegExp(`target was 0, not the hatee ${T}`));
  assert.match(judgeRefs({ ...good, load: "" }).join(), /map thing warned 0 times/);
  assert.match(judgeRefs({ ...good, load: warn("map thing") }).join(), /ChangeTid warned 0 times/);
});

test("script 1 reads the activator by the new p-code and the pk3 holds its map", () => {
  assert.ok(SCRIPTS[1].includes(PCD.FUA_ACTIVATORREF) && PCD.FUA_ACTIVATORREF === 386);
  const pk3 = buildActorRefsPk3().toString("latin1");
  assert.ok(pk3.includes("maps/MAP01.wad") && pk3.includes("DECORATE.txt"));
  assert.equal(`x ${warn("Spawn")} y`.match(WARNING("Spawn")).length, 1);
  assert.ok(DECORATE.includes(`ChangeTid(${REFUSED.method[0]}); ChangeTid(${REFUSED.method[1]}); ChangeTid(${TID.changed});`) && REFUSED.method.every((t) => t <= REF_MAX) && TID.changed > REF_MAX);
});
