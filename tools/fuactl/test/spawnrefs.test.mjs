import { test } from "node:test";
import assert from "node:assert/strict";
import { judgeSpawnRefs, buildSpawnRefsPk3, SCRIPTS, FORM_NAMES, NEWREF, FN, SPOT } from "../scenarios/spawnrefs.mjs";
import { refOf, isRef } from "../scenarios/acshandles.mjs";
import { PCD } from "../src/acs.mjs";

const form = (i) => refOf(10 + i);
const M = [refOf(30), refOf(31), refOf(32)], K = refOf(40);
const good = {
  s1: `s1 ${FORM_NAMES.map((_, i) => `${form(i)} 1 ${form(i)} 1`).join(" ")}`,
  s2: `s2 ${FORM_NAMES.map(() => 0).join(" ")}`,
  s3: `s3 ${refOf(20)} 1 1 ${refOf(21)} 1 1 ${refOf(22)} 1 1`,
  s4: `s4 ${M[2]} 3 ${M[0]} ${M[1]} ${M[2]} 0 ${M[2]}`,
  s5: `s5 1 ${K} 1 1 0 0 0`,
  s6: `s6 ${refOf(50)} 1 0 1 0 0`,
};
const s1With = (i, values) => ({ ...good, s1: `s1 ${FORM_NAMES.map((_, k) => (k === i ? values : `${form(k)} 1 ${form(k)} 1`)).join(" ")}` });

test("the run passes with every step's answer and names each wrong one", () => {
  assert.deepEqual(judgeSpawnRefs(good), []);
  assert.match(judgeSpawnRefs(s1With(6, `1 1 ${form(6)} 1`)).join(), /Thing_Spawn with FUA_NEWREF gave 1/);
  assert.match(judgeSpawnRefs(s1With(2, `${form(2)} 1 0 0`)).join(), /after SpawnSpot fua_LastSpawned gave 0 and its count 0/);
  assert.match(judgeSpawnRefs({ ...good, s2: "s2 0 0 0 0 0 0 0 0 -2147483648" }).join(), /Thing_SpawnFacing with FUA_NEWREF gave its actor TID -2147483648/);
  assert.match(judgeSpawnRefs({ ...good, s3: `s3 0 0 0 ${refOf(21)} 1 1 ${refOf(22)} 1 1` }).join(), /after SpawnProjectile/);
  assert.match(judgeSpawnRefs({ ...good, s3: `s3 ${refOf(20)} 1 1 0 0 0 ${refOf(22)} 1 1` }).join(), /after LineAttack/);
  assert.match(judgeSpawnRefs({ ...good, s3: `s3 ${refOf(20)} 1 1 ${refOf(21)} 1 1 ${refOf(22)} 0 2` }).join(), /after fua_SpawnIntercept/);
  assert.match(judgeSpawnRefs({ ...good, s4: `s4 1 1 ${M[2]} 0 0 0 ${M[2]}` }).join(), /three spots gave 1 and a count of 1/);
  assert.match(judgeSpawnRefs({ ...good, s4: `s4 ${M[2]} 3 ${M[0]} ${M[0]} ${M[2]} 0 ${M[2]}` }).join(), /its spawns read/);
  assert.match(judgeSpawnRefs({ ...good, s4: `s4 ${M[2]} 3 ${M[0]} ${M[1]} ${M[2]} 0 0` }).join(), /after a Delay fua_LastSpawned gave 0/);
  assert.match(judgeSpawnRefs({ ...good, s5: `s5 1 ${M[2]} 3 1 0 0 0` }).join(), /a spawn with TID 50 gave 1/);
  assert.match(judgeSpawnRefs({ ...good, s5: `s5 1 ${K} 1 1 0 1 ${K}` }).join(), /at no spot gave 0 and left a count of 1/);
  assert.match(judgeSpawnRefs({ ...good, s1: `Spawn: a TID at or below -1073741824 is an actor reference in FUA, so it was not given.\n${good.s1}` }).join(), /step s1 printed a refusal/);
  assert.match(judgeSpawnRefs({ ...good, s5: "" }).join(), /script s5 logged nothing/);
  assert.match(judgeSpawnRefs({ ...good, s6: "s6 0 0 0 0 0 0" }).join(), /burst in a wall fua_LastSpawned gave 0/);
  assert.match(judgeSpawnRefs({ ...good, s6: `s6 ${refOf(50)} 1 655360 1 0 0` }).join(), /speed 655360/);
  assert.match(judgeSpawnRefs({ ...good, s6: `s6 ${refOf(50)} 1 0 1 0 1` }).join(), /a horizon line removed fua_LastSpawned gave 0 and a count of 1/);
});

test("the scripts call the new functions with FUA_NEWREF and the pk3 holds its map", () => {
  assert.equal(NEWREF, -2147483648);
  assert.ok(isRef(NEWREF));
  const words = Object.values(SCRIPTS).flat();
  for (const fn of [FN.LastSpawned, FN.LastSpawnedCount]) assert.ok(words.includes(fn), `calls ${fn}`);
  assert.ok(words.includes(PCD.SPAWNPROJECTILE) && words.includes(NEWREF));
  assert.equal(new Set(SPOT.forms).size, FORM_NAMES.length);
  assert.ok(buildSpawnRefsPk3().toString("latin1").includes("maps/MAP01.wad"));
});
