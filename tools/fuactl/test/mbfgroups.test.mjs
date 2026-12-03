// [Doruk-Aksoy] The projectile-groups scenario: its patch, maps and checks, and its judges.
import test from "node:test";
import assert from "node:assert/strict";
import { DEHACKED, MAPS, MAPINFO, TID, buildGroupsMap, buildGroupsPk3, judgeLaunch, judgeNetplay } from "../scenarios/mbfgroups.mjs";

test("the patch gives two pairs groups 0 and 3 and fires thing 162 through SpawnObject", () => {
  for (const s of ["Projectile group = 0", "Projectile group = 3", "FRAME 1131 = SpawnObject", "Args1 = 162"]) assert.ok(DEHACKED.includes(s), s);
  assert.match(MAPINFO, /map MAP02 "MAP02"\n\{\n {2}totalinfighting\n\}/);
  assert.doesNotMatch(MAPINFO.split("map MAP02")[0], /totalinfighting/);
  const text = buildGroupsPk3().toString("latin1");
  for (const s of ["maps/MAP01.wad", "maps/MAP02.wad", "dehacked.txt", "mapinfo.txt", "cvarinfo.txt"]) assert.ok(text.includes(s), s);
});

test("each map places its shooters facing their victims", () => {
  const one = buildGroupsMap("MAP01");
  assert.equal(one.things.filter((t) => t.id === TID.zeroVictim || t.id === TID.sharedVictim).length, 2);
  const two = buildGroupsMap("MAP02");
  assert.deepEqual(two.things.filter((t) => t.id).map((t) => t.id), [TID.sharedVictim]);
  assert.ok(two.things.some((t) => t.type === 20382 && t.angle === 0));
});

// [Doruk-Aksoy] A fake engine whose counter reads `value`.
const fake = (value) => ({ waitTics: async () => {}, exec: async (c, text) => (text === "zx_mbfgroups" ? `"zx_mbfgroups" is "${value}"` : "") });

test("judgeLaunch passes the map's checks and names a failing one", async () => {
  assert.equal((await judgeLaunch("c", null, "MAP01 vk", {}, fake(1))).failed, 0);
  const bad = await judgeLaunch("c", null, "MAP01 vk", {}, fake(1 + 2));
  assert.match(bad.line, new RegExp(MAPS.MAP01.checks[0][0]));
});

test("judgeNetplay judges the server's counter for the map", async () => {
  const set = { server: { c: "s", role: "server" }, clients: [{ c: "p", role: "player", player: 0 }] };
  assert.equal((await judgeNetplay(set, "MAP02 lan", fake(1))).failed, 0);
  assert.equal((await judgeNetplay(set, "lan", { ...fake(1 + 2), map: "MAP02" })).failed, 1);
});
