import { test } from "node:test";
import assert from "node:assert/strict";
import { buildMapWad, buildHubPk3, judgeLoad, judgeHubReturn, NO_MAPINFO_MAP, SAVE_SPOT, STOOD_WITHIN } from "../scenarios/savenomapinfo.mjs";

test("savenomapinfo: each wad is a UDMF map of its name with a zombieman", () => {
  const bytes = buildMapWad(NO_MAPINFO_MAP).toString("latin1");
  assert.ok(bytes.includes(NO_MAPINFO_MAP) && bytes.includes("TEXTMAP") && bytes.includes("3004"));
});

// [Doruk-Aksoy] The old build failed these loads with "Expected to extract a compressed file", leaving no level.
test("savenomapinfo: a load passes only back in the level, at the save's spot, the zombieman dead", () => {
  const at = { x: SAVE_SPOT.x + STOOD_WITHIN, y: SAVE_SPOT.y };
  assert.deepEqual(judgeLoad("x", { alive: true, at, zombieHealth: 0, text: "" }), []);
  assert.deepEqual(judgeLoad("x", { alive: true, at: null, zombieHealth: null, text: "Expected to extract a compressed file\n" }),
    ['x: the engine never came back in a level after the load (printed "Expected to extract a compressed file")']);
  assert.deepEqual(judgeLoad("x", { alive: false, at: null, zombieHealth: null, text: "" }), ["x: the engine never came back in a level after the load"]);
  assert.deepEqual(judgeLoad("x", { alive: true, at: { x: SAVE_SPOT.x + 100, y: SAVE_SPOT.y }, zombieHealth: -5, text: "" }), ["x: the player stands 100.0 units from where the save was made"]);
  assert.deepEqual(judgeLoad("x", { alive: true, at: SAVE_SPOT, zombieHealth: 20, text: "" }), ["x: the zombieman killed before the save is alive again"]);
  assert.deepEqual(judgeLoad("x", { alive: true, at: SAVE_SPOT, zombieHealth: null, text: "" }), ["x: the zombieman is gone"]);
});

test("savenomapinfo: the hub pk3 holds both maps and a hub MAPINFO", () => {
  const bytes = buildHubPk3().toString("latin1");
  assert.ok(bytes.includes("maps/MAP01.wad") && bytes.includes("maps/MAP02.wad") && bytes.includes("mapinfo.txt"));
});

test("savenomapinfo: a hub return passes only back in a level with MAP01's zombieman dead", () => {
  assert.deepEqual(judgeHubReturn("h", { alive: true, inLevel: true, zombieHealth: -20, text: "" }), []);
  assert.deepEqual(judgeHubReturn("h", { alive: true, inLevel: false, zombieHealth: null, text: "" }), ["h: the engine never came back in a level"]);
  assert.deepEqual(judgeHubReturn("h", { alive: true, inLevel: true, zombieHealth: 20, text: "" }), ["h: MAP01's zombieman, killed before leaving it, is alive again"]);
  assert.deepEqual(judgeHubReturn("h", { alive: true, inLevel: true, zombieHealth: null, text: "" }), ["h: MAP01's zombieman is gone"]);
});
