// [Doruk-Aksoy] corpseslide's verdicts: a corpse above the floor under its centre fails, and too few enemies on the steps proves nothing.
import { test } from "node:test";
import assert from "node:assert/strict";
import { hoveringCorpses, slideVerdict, CONFIGS, MAPS } from "../scenarios/corpseslide.mjs";
import { MAPS as STAIR_MAPS } from "../scenarios/monsterstairs.mjs";

const floors = STAIR_MAPS.MAP05.floors;

test("a dead enemy above the floor under its centre hovers, one on it or alive does not", () => {
  const actors = [
    { c: "Fatso", netid: 1, health: 0, y: 520, z: -96 },
    { c: "Fatso", netid: 2, health: 0, y: 400, z: -128 },
    { c: "Arachnotron", netid: 3, health: 50, y: 520, z: -96 },
    { c: "DoomPlayer", netid: 4, health: 0, y: 520, z: -96 },
  ];
  assert.deepEqual(hoveringCorpses(actors, floors), ["Fatso 1 at y 520, z -96 over floor -112"]);
});

test("too few enemies on the steps fails, a hovering corpse fails, none passes", () => {
  assert.match(slideVerdict("x", 1, []).line, /^FAIL x: only 1 enemies stood on the steps/);
  assert.equal(slideVerdict("x", 2, ["Fatso 1"]).failed, 1);
  assert.deepEqual(slideVerdict("x", 2, [], 4200), { line: "PASS x: 2 enemies died on the steps and every corpse slid down to the floor under it within 4.2 s", failed: 0 });
  assert.match(slideVerdict("x", 2, ["Fatso 1"], 30000).line, /after 30 s 1 corpse\(s\) still rest/);
});

test("the slide and monster stairs are on from launch, on loopback and at 100 ms, on the map whose enemies walk up the flight", () => {
  assert.deepEqual(MAPS, ["MAP05"]);
  assert.deepEqual(CONFIGS.map((c) => [c.name, c.lag]), [["lan", undefined], ["ping100", "100"]]);
  for (const c of CONFIGS) assert.deepEqual(c.serverCvars, { sv_fua_monsterstairs: 1, sv_fua_corpseslide: 1 });
});
