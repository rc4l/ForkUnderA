// [Kaori-Chani] The spectator-teleport scenario: its corridor, line and tagged room, its configs,
// and the judge of where the flight ended.
import test from "node:test";
import assert from "node:assert/strict";
import { TELEPORT, TELEPORT_DEST, DEST_TAG, WEST, EAST, DEST, LINE_X, CONFIGS,
  buildSpecTeleportMap, buildSpecTeleportPk3, teleportFaults }
  from "../scenarios/netspecteleport.mjs";

test("a corridor split by a west-facing teleport line, and a tagged room for the dest", () => {
  const m = buildSpecTeleportMap();
  assert.equal(m.sectors.length, 3);
  assert.equal(m.sectors[DEST].id, DEST_TAG);
  assert.equal(m.sectors[WEST].id, undefined);
  const line = m.lines.find((l) => l.special === TELEPORT);
  assert.deepEqual([line.arg0, line.arg1, line.playercross, line.repeatspecial],
    [0, DEST_TAG, true, true]);
  // [Kaori-Chani] Drawn south at the split, so its front, on its right, is the west half.
  const [v1, v2] = [m.vertices[line.v1], m.vertices[line.v2]];
  assert.deepEqual([v1.x, v1.y, v2.x, v2.y], [LINE_X, 256, LINE_X, 0]);
  assert.equal(m.sides[line.sidefront].sector, WEST);
  assert.equal(m.sides[line.sideback].sector, EAST);
  const dest = m.things.find((t) => t.type === TELEPORT_DEST);
  assert.ok(dest.y > 1024 && dest.y < 1536 && dest.x > 0 && dest.x < 512);
  // [Kaori-Chani] Every start west of the line, facing east toward it.
  const starts = m.things.filter((t) => t.type >= 1 && t.type <= 4);
  assert.equal(starts.length, 4);
  for (const s of starts) assert.ok(s.x < LINE_X && s.angle === 0);
  assert.ok(buildSpecTeleportPk3().toString("latin1").includes("maps/MAP01.wad"));
});

test("the configs are legacy, level 2 and level 3, each with an observer to turn spectator", () => {
  assert.deepEqual(CONFIGS.map((c) => c.name), ["legacy", "snap", "snap3"]);
  assert.deepEqual(CONFIGS.map((c) => c.serverCvars.fua_snap_nolegacy), [0, 2, 3]);
  for (const c of CONFIGS) assert.equal(c.observers, 1);
});

test("teleportFaults wants the flight to end in the tagged room", () => {
  assert.deepEqual(teleportFaults({ sector: DEST, x: 300, y: 1280 }), []);
  assert.deepEqual(teleportFaults({ sector: EAST, x: 900, y: 128 }),
    ["the spectator flew across the teleport line to 900,128 in the corridor, "
      + "not into the tagged room"]);
  assert.deepEqual(teleportFaults({ sector: WEST, x: 200, y: 128 }),
    ["the spectator ended in sector 0 at 200,128, short of the teleport line"]);
  assert.deepEqual(teleportFaults(null), ["the spectating client reports no camera"]);
});
