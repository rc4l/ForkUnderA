import { test } from "node:test";
import assert from "node:assert/strict";
import { MAPS, CONFIGS, flight, fastStep, wantOf, judgeRests, judgeCopies, decorate, behavior, buildMap, buildPlaneImpactPk3, REST_UNITS, COPY_UNITS } from "../scenarios/planeimpact.mjs";
import { snapLevel } from "../scenarios/netburrow.mjs";

const laneOf = (map, name) => MAPS[map].lanes.find((l) => l.name === name);
const flightOf = (map, name) => flight(laneOf(map, name), MAPS[map].floorAt, MAPS[map].ceiling);
const near = (a, b) => assert.ok(Math.hypot(a.x - b.x, a.y - b.y, a.z - b.z) < 1e-9, `${JSON.stringify(a)} is not ${JSON.stringify(b)}`);

// [MGOOOOOO] Worked by hand: half a tic past a tic, a full step past one whose top touched on a tic (netburrow MAP09's drill), a FastProjectile's sub-step, a lob's last tic, a ramp, and the block's step.
test("each lane's flight ends where the movers leave it and first touched the plane where its line meets it", () => {
  near(flightOf("MAP01", "Rocket").left, { x: 220, y: 32, z: 0 });
  near(flightOf("MAP01", "Rocket").contact, { x: 214, y: 32, z: 0 });
  near(flightOf("MAP02", "UpTouch").left, { x: 200, y: 96, z: 120 });
  near(flightOf("MAP02", "UpTouch").contact, { x: 192, y: 96, z: 120 });
  near(flightOf("MAP01", "Fast").contact, { x: 64 + 500 / 3, y: 288, z: 0 });
  near(flightOf("MAP01", "Grenade").contact, { x: 244 - 50 / 11, y: 480, z: 0 });
  near(flightOf("MAP02", "UpLob").contact, { x: 144 - 40 / 7, y: 480, z: 120 });
  near(flightOf("MAP01", "Diagonal").contact, { x: 158.5, y: 418, z: 0 });
  near(flightOf("MAP03", "RampRocket").left, { x: 672, y: 128, z: 40 });
  near(flightOf("MAP03", "RampRocket").contact, { x: 666, y: 128, z: 38.5 });
  near(flightOf("MAP03", "RampFast").contact, { x: 652.5, y: 64, z: 35.125 });
  near(wantOf("MAP01", laneOf("MAP01", "Block")), { x: 502, y: 608, z: 32 });
});

// [MGOOOOOO] So each lane tests something, its step leaves it past the contact by more than the rest tolerance, but OnTic's, whose step ends on the plane.
test("every lane but the one ending on a tic lands its step past the contact", () => {
  for (const [map, m] of Object.entries(MAPS)) for (const l of m.lanes) {
    const f = flight(l, m.floorAt, m.ceiling);
    const off = Math.hypot(f.left.x - f.contact.x, f.left.y - f.contact.y, f.left.z - f.contact.z);
    if (l.onTic) assert.ok(off < 1e-9, `${map} ${l.name} lands ${off} past`);
    else assert.ok(off > 2, `${map} ${l.name} lands only ${off} past`);
  }
});

test("a FastProjectile's sub-step halves its velocity until neither axis passes its radius", () => {
  assert.deepEqual(fastStep([40, 0, -24]), [5, 0, -3]);
  assert.deepEqual(fastStep([100, 0, 10]), [100 / 32, 0, 10 / 32]);
  assert.deepEqual(fastStep([0, 0, -9]), [0, 0, -9 / 8]);
  assert.throws(() => flight({ name: "Never", x: 0, y: 0, z: 64, vel: [8, 0, 0] }), /Never never meets its plane/);
});

const restingRows = (map) => MAPS[map].lanes.flatMap((l) => {
  const w = wantOf(map, l);
  const row = (c) => ({ c, ...w, vx: 0, vy: 0, vz: 0 });
  return [row(`ZXPlane${l.name}`), ...(l.mark ? [row(`ZXPlane${l.name}Mark`)] : [])];
});

test("a map's missiles and marks pass where they must rest and are named when missing, moving or elsewhere", () => {
  for (const map of Object.keys(MAPS)) assert.deepEqual(judgeRests(map, restingRows(map)), []);
  const rows = restingRows("MAP01").filter((r) => r.c !== "ZXPlaneSteep").map((r) =>
    r.c === "ZXPlaneRocketMark" ? { ...r, x: 220 } : r.c === "ZXPlaneShallow" ? { ...r, vx: 20 } : r.c === "ZXPlaneBlock" ? { ...r, x: r.x + REST_UNITS / 2 } : r);
  assert.deepEqual(judgeRests("MAP01", rows), [
    "ZXPlaneRocketMark rests at (220.00, 32.00, 0.00), 6.00 from (214.00, 32.00, 0.00) where its flight line first touched the plane",
    "no ZXPlaneSteep",
    "ZXPlaneShallow still moving at (374.00, 224.00, 0.00)",
  ]);
  assert.match(judgeRests("MAP01", restingRows("MAP01").map((r) => (r.c === "ZXPlaneBlock" ? { ...r, x: 492.4 } : r)))[0], /where its step left it on the block/);
});

test("a client's copy is judged against the server's by place", () => {
  const server = restingRows("MAP02");
  assert.deepEqual(judgeCopies("MAP02", server, server), []);
  const client = server.filter((r) => r.c !== "ZXPlaneUpLob").map((r) => (r.c === "ZXPlaneUpRocketMark" ? { ...r, x: r.x + COPY_UNITS + 1 } : r));
  assert.deepEqual(judgeCopies("MAP02", server, client), ["its ZXPlaneUpRocketMark rests at (217.00, 32.00, 120.00), 3.00 from the server's at (214.00, 32.00, 120.00)", "holds no ZXPlaneUpLob"]);
  assert.deepEqual(judgeCopies("MAP02", [], client), []);
});

test("the wad holds each map, its spots at the lanes' heights over the floor, and a class per lane", () => {
  const m = buildMap("MAP03");
  assert.deepEqual(m.things.filter((t) => t.type === 9001).map((t) => t.height), [34.125, 38.5]);
  const text = decorate();
  for (const l of Object.values(MAPS).flatMap((mm) => mm.lanes)) assert.match(text, new RegExp(`Actor ZXPlane${l.name} : (ZXPlaneShot|FastProjectile)\\b`));
  assert.match(text, /A_SpawnItemEx\("ZXPlaneRocketMark"/);
  assert.match(text, /Actor ZXPlaneUpLob : ZXPlaneShot\s*\{\s*-NOGRAVITY\s*Gravity 1/);
  assert.ok(behavior("MAP01").length > 0);
  assert.ok(buildPlaneImpactPk3().length > 0);
});

test("the hosted configs are legacy and the snapshot", () => {
  assert.deepEqual(CONFIGS.map((c) => [c.name, snapLevel(c), c.players]), [["legacy", 0, 1], ["snap", 2, 1]]);
});
