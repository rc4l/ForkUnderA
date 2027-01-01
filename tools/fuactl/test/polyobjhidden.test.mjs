import { test } from "node:test";
import assert from "node:assert/strict";
import { buildPolyobjHiddenWad, judgeBuilt, SPAWNS } from "../scenarios/polyobjhidden.mjs";
import { readWad, parseUdmf } from "../src/udmf.mjs";
import { SPECIAL, ENGINE_THING } from "../src/doomnums.mjs";

test("each polyobject has its start line, its anchor and its spawn, and the script to turn it", () => {
  const lumps = readWad(buildPolyobjHiddenWad());
  const u = parseUdmf(lumps.find((l) => l.name === "TEXTMAP").data.toString("latin1"));
  assert.deepEqual(u.linedef.filter((l) => l.special === SPECIAL.Polyobj_StartLine).map((l) => l.arg0), [1, 2]);
  for (const type of [ENGINE_THING.PolyAnchor, ENGINE_THING.PolySpawn]) assert.equal(u.thing.filter((t) => t.type === type).length, SPAWNS.length);
  assert.ok(lumps.some((l) => l.name === "BEHAVIOR"));
});

test("only none hidden and some beside them passes", () => {
  assert.deepEqual(judgeBuilt([0, 0], [0, 4]), []);
  assert.match(judgeBuilt([0, 3], [4, 4])[0], /could be seen/);
  assert.match(judgeBuilt([0, 0], [0, 0])[0], /built none/);
  assert.match(judgeBuilt([NaN], [NaN])[0], /no counter/);
});
