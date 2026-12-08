import { test } from "node:test";
import assert from "node:assert/strict";
import { buildRoomsWad, judgeRefused, judgeLoaded, REFUSED, STOOD_WITHIN } from "../scenarios/savemapwad.mjs";

const REFUSAL = "This savegame's MAP01 is from freedoom2.wad, but over.wad holds MAP01 now\n";

test("savemapwad: each wad is a UDMF map of its name", () => {
  const bytes = buildRoomsWad("MAP07", [[0, 512], [1024, 256]]).toString("latin1");
  assert.ok(bytes.includes("MAP07") && bytes.includes("TEXTMAP"));
  assert.ok(REFUSED.test(REFUSAL));
});

// [Doruk-Aksoy] The old build crashed on these loads, so a dead engine fails, as does one that loaded without a word.
test("savemapwad: a refused load passes only from a live engine that printed the refusal", () => {
  assert.deepEqual(judgeRefused("x", { alive: true, text: REFUSAL }), []);
  assert.deepEqual(judgeRefused("x", { alive: false, text: "" }), ["x: the engine stopped answering after the load"]);
  assert.match(judgeRefused("x", { alive: true, text: "loaded" })[0], /^x: the load was not refused \(printed "loaded"\)$/);
});

test("savemapwad: a good load passes standing at the save's spot, and fails refused, levelless or elsewhere", () => {
  const saved = { x: 64, y: 64 };
  assert.deepEqual(judgeLoaded("y", { alive: true, at: { x: 64 + STOOD_WITHIN, y: 64 }, text: "" }, saved), []);
  assert.deepEqual(judgeLoaded("y", { alive: true, at: null, text: "" }, saved), ["y: the engine never came back in a level after the load"]);
  assert.deepEqual(judgeLoaded("y", { alive: false, at: null, text: "" }, saved), ["y: the engine never came back in a level after the load"]);
  assert.deepEqual(judgeLoaded("y", { alive: true, at: saved, text: REFUSAL }, saved), ["y: the load was refused"]);
  assert.deepEqual(judgeLoaded("y", { alive: true, at: { x: 164, y: 64 }, text: "" }, saved), ["y: the player stands 100.0 units from where the save was made"]);
});
