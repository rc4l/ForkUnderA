// [Doruk-Aksoy] lineportalfar's map and arena judge, without an engine.
import { test } from "node:test";
import assert from "node:assert/strict";
import { buildLinePortalFarMap, lineIndexOf, judgeArena, placedFighters, PORTAL_ID, DEST_ID, ARENA, START, FAR, TID } from "../scenarios/lineportalfar.mjs";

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

const imp = (x, y, health = 60) => ({ c: "DoomImp", x, y, health });
const placed = placedFighters(buildLinePortalFarMap().map);
// [Doruk-Aksoy] The arena as world.actors lists it before anyone moves, beside the player outside it.
const still = [...placed.map((p) => ({ ...p })), { c: "DoomPlayer", x: START.x, y: START.y, health: 100 }];

test("the map places three unhurt imps and three unhurt zombiemen in the arena", () => {
  assert.deepEqual(placed.map((p) => `${p.c} ${p.health}`).sort(), [...Array(3).fill("doomimp 60"), ...Array(3).fill("zombieman 20")]);
});

test("the arena passes once a monster has left every start of its kind and one is hurt", () => {
  assert.deepEqual(judgeArena(placed, [imp(9300, 1400), imp(9512, 1536, 30)]), { faults: [], moved: 1, wounded: 1, count: 2 });
  assert.deepEqual(judgeArena(placed, still).faults, ["no arena monster moved", "no arena monster was wounded"]);
  assert.equal(judgeArena(placed, still).count, 6);
});

test("a fight already over when first looked at still passes", () => {
  const over = [imp(9300, 900, 12), { c: "Zombieman", x: 9400, y: 700, health: -8 }];
  assert.deepEqual(judgeArena(placed, over).faults, []);
});

test("an empty arena fails, and a monster outside it is not counted", () => {
  const none = ["no imp or zombieman stands in the arena", "no arena monster moved", "no arena monster was wounded"];
  assert.deepEqual(judgeArena(placed, []).faults, none);
  assert.deepEqual(judgeArena(placed, [imp(700, 300, 1)]).faults, none);
});
