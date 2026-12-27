// [Doruk-Aksoy] lineportalfar's map and arena judge, without an engine.
import { test } from "node:test";
import assert from "node:assert/strict";
import { buildLinePortalFarMap, lineIndexOf, judgeArena, PORTAL_ID, DEST_ID, ARENA, START, FAR, TID } from "../scenarios/lineportalfar.mjs";

test("the portal names the arena's wall, which stands past FAR units, and the script sets each side on the other", () => {
  const { map, behavior } = buildLinePortalFarMap();
  const text = map.textmap();
  assert.match(text, new RegExp(`special = 156;[^}]*id = ${PORTAL_ID};[^}]*arg0 = ${DEST_ID};`));
  assert.ok(lineIndexOf(map, DEST_ID) > lineIndexOf(map, PORTAL_ID));
  assert.ok(Math.hypot(ARENA.x0 - START.x, ARENA.y0 - START.y) > FAR);
  assert.equal(map.things.filter((t) => t.id === TID.imps).length, 3);
  assert.equal(map.things.filter((t) => t.id === TID.zombies).length, 3);
  assert.ok(behavior.length > 0);
});

const imp = (netid, x, y, health = 60) => ({ netid, c: "DoomImp", x, y, health });

test("the arena passes once a monster moved and one was wounded or killed", () => {
  const before = [imp(1, 9300, 1500), imp(2, 9500, 1500), { netid: 3, c: "DoomPlayer", x: 512, y: 128, health: 100 }];
  assert.deepEqual(judgeArena(before, [imp(1, 9300, 1400), imp(2, 9500, 1500, 30)]).faults, []);
  assert.equal(judgeArena(before, [imp(1, 9300, 1400)]).wounded, 1);
  assert.equal(judgeArena([...before, { netid: 4, c: "Zombieman", x: 9400, y: 700, health: 20 }], before).count, 3);
  assert.deepEqual(judgeArena(before, before).faults, ["no arena monster moved", "no arena monster was wounded"]);
});

test("an empty arena fails, and a monster outside it is not counted", () => {
  const none = ["no imp or zombieman stands in the arena", "no arena monster moved", "no arena monster was wounded"];
  assert.deepEqual(judgeArena([], []).faults, none);
  assert.deepEqual(judgeArena([imp(1, 600, 300)], [imp(1, 700, 300, 1)]).faults, none);
});
