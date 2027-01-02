import { test } from "node:test";
import assert from "node:assert/strict";
import { buildReachDrawsWad, judgeSent, FIELD } from "../scenarios/reachdraws.mjs";
import { readWad, parseUdmf } from "../src/udmf.mjs";
import { THING } from "../src/doomnums.mjs";

test("the player's room and its skybox stand apart from the field", () => {
  const u = parseUdmf(readWad(buildReachDrawsWad()).find((l) => l.name === "TEXTMAP").data.toString("latin1"));
  assert.equal(u.sector.length, FIELD * FIELD + 2);
  assert.equal(u.sector.filter((s) => s.textureceiling === "F_SKY1").length, 1);
  assert.equal(u.thing.filter((t) => t.type === THING.SkyViewpoint).length, 1);
});

test("few of the level's vertices sent passes", () => {
  assert.deepEqual(judgeSent(100, 5000), []);
  assert.match(judgeSent(5000, 5000)[0], /whole level/);
  assert.match(judgeSent(NaN, 5000)[0], /no counter/);
  assert.match(judgeSent(0, 5000)[0], /nothing drawn/);
});
