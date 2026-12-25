// [Doruk-Aksoy] The teleport exits scenario: its map and scripts, and its judge against a player that lands right and one that keeps to the first exit.
import test from "node:test";
import assert from "node:assert/strict";
import { SPECIAL, THING } from "../src/doomnums.mjs";
import { TAG, SPOTS, STEPS, SCRIPTS, buildExitsMap, buildExitsPk3, spotAt, judgeLaunch } from "../scenarios/teleportexits.mjs";

test("two tagged pads, the lower-numbered one empty and the other holding both exits", () => {
  const m = buildExitsMap();
  assert.equal(m.sectors.filter((s) => s.id === TAG).length, 2);
  assert.deepEqual(m.things.filter((t) => t.type === THING.TeleportDest).map((t) => [t.x, t.y]), [SPOTS.first, SPOTS.second]);
  assert.ok(buildExitsPk3().length > 0);
});

test("script 1 teleports by tag alone, and every step's script exists", () => {
  assert.deepEqual(SCRIPTS[0].code.slice(-3, -1).at(-1), SPECIAL.Teleport_NoFog);
  for (const s of STEPS) for (const what of s.does) assert.ok(typeof what === "string" || SCRIPTS.some((x) => x.number === what), s.name);
  for (const s of STEPS) assert.ok(SPOTS[s.lands], s.name);
});

test("a spot is named within a unit, anywhere else by its position", () => {
  assert.equal(spotAt({ x: 192.5, y: 320 }), "low");
  assert.equal(spotAt({ x: 64, y: 64 }), "(64, 64)");
});

const player = (lands) => {
  let n = 0;
  const did = [];
  const c = { rpc: async () => { const [x, y] = SPOTS[lands(n++)]; return { x, y }; } };
  return { c, did, deps: { waitTics: async () => {}, sleep: async () => {}, waitInLevel: async () => {}, exists: () => true, exec: async (_, text) => { did.push(text); }, savePath: "s.zds" } };
};

test("the judge passes each step's own exit and names each step that keeps to a stale one", async () => {
  const good = player((n) => STEPS[n].lands);
  assert.equal((await judgeLaunch(good.c, null, "MAP01 vk", {}, good.deps)).failed, 0);
  assert.deepEqual(good.did.filter((t) => !t.startsWith("puke")), ['save "s.zds"', 'load "s.zds"', "map MAP01"]);
  const stale = player(() => "first");
  const r = await judgeLaunch(stale.c, null, "MAP01 vk", {}, { ...stale.deps, exists: () => false });
  assert.equal(r.failed, 1);
  assert.match(r.line, /no save was written; .*lower sector the player landed on first, not low/);
});
