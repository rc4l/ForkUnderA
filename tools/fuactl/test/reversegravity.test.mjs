import { test } from "node:test";
import assert from "node:assert/strict";
import { MAPS, SEGMENTS, SEGMENTS2, BRIDGE, ROOM, SECRETS_MARK, MIRROR, TOLERANCE, PLANE_SLACK_MAX, STEP_SOUND, mirrorSegment, segmentSector, slabControl, buildCourse, roomScripts, buildReverseGravityPk3, mirrorRow, firstMismatch, courseGaps, course2Gaps, foundSecrets } from "../scenarios/reversegravity.mjs";
import { readPk3, readWad } from "../src/udmf.mjs";
import { SPECIAL, THING } from "../src/doomnums.mjs";

// [MGOOOOOO] A row the trace reads, upright at z on a floor at floorz.
const row = (fields = {}) => ({ x: 64, y: 512, z: 0, vx: 0, vy: 0, vz: 0, hgt: 56, angle: 0, health: 100, viewz: 41, floorz: 0, ceilingz: 256, ...fields });
// [MGOOOOOO] The reversed row that mirrors an upright one, on a ceiling where the floor's mirror is.
const mirrored = (r) => ({ ...mirrorRow(r), floorz: MIRROR - r.ceilingz, ceilingz: MIRROR - r.floorz });

test("a mirrored segment swaps its planes about MIRROR, and its flats", () => {
  const ice = SEGMENTS.find((s) => s.ice);
  const m = mirrorSegment(ice);
  assert.equal(m.floor, MIRROR - ice.ceiling);
  assert.equal(m.ceiling, MIRROR - ice.floor);
  const text = buildCourse([m]).textmap();
  assert.match(text, /textureceiling = "FLAT19"/);
  assert.match(text, /texturefloor = "CEIL3_5"/);
});

test("the course joins its segments in order and tilts the slope's floor upright, its ceiling mirrored", () => {
  const up = buildCourse(SEGMENTS);
  assert.equal(up.sectors.length, SEGMENTS.length);
  assert.equal(up.lines.filter((l) => l.twosided).length, SEGMENTS.length - 1);
  const slope = (m) => m.lines.find((l) => l.special === 181);
  assert.equal(slope(up).arg0, 1);
  assert.equal(slope(buildCourse(MAPS.MAP02.segments)).arg1, 1);
  assert.equal(up.things.length, 1);
});

test("the pk3 holds both maps, the flip items and the ice terrain", () => {
  const files = readPk3(buildReverseGravityPk3());
  const names = files.map((f) => f.name);
  for (const want of ["maps/MAP01.wad", "maps/MAP02.wad", "decorate.txt", "terrain.txt", "mapinfo.txt", "sndinfo.txt", "sounds/dszxrg.lmp"]) assert.ok(names.includes(want), want);
  const text = (n) => Buffer.from(files.find((f) => f.name === n).data).toString();
  assert.match(text("decorate.txt"), /A_ChangeFlag\("REVERSEGRAVITY", true\)/);
  assert.match(text("decorate.txt"), /A_ChangeFlag\("REVERSEGRAVITY", false\)/);
  assert.match(text("terrain.txt"), /floor FLAT19 ZXIce/);
  assert.match(text("terrain.txt"), new RegExp(`stepsounds ${STEP_SOUND}[\\s\\S]*floor FLOOR4_8 ZXSteps`));
  assert.match(text("decorate.txt"), /ZXGravityStepper : DoomPlayer\s*\{\s*\+PLAYERPAWN\.MAKEFOOTSTEPS/);
  assert.match(text("mapinfo.txt"), /playerclasses = "ZXGravityStepper"/);
  assert.match(text("sndinfo.txt"), new RegExp(`^${STEP_SOUND} DSZXRG$`, "m"));
  assert.equal(readWad(files.find((f) => f.name === "maps/MAP02.wad").data)[0].name, "MAP02");
});

test("a reversed row mirrors z, its vertical speed and its eye about MIRROR", () => {
  const m = mirrorRow(row({ z: 24, vz: 3, viewz: 70 }));
  assert.equal(m.z, MIRROR - 24 - 56);
  assert.equal(m.vz, -3);
  assert.equal(m.viewz, MIRROR - 70);
});

test("firstMismatch passes a mirrored trace and names the first tic and fields that part", () => {
  const up = [row(), row({ x: 70, vx: 6 }), row({ x: 80, vx: 9, z: 8, vz: 7, viewz: 49 })];
  const rev = up.map(mirrored);
  assert.equal(firstMismatch(up, rev), null);
  assert.equal(firstMismatch(up, rev.map((r) => ({ ...r, x: r.x + TOLERANCE / 2 }))), null);
  const bad = rev.map((r, i) => (i === 2 ? { ...r, vx: r.vx + 1, vz: -r.vz } : r));
  const miss = firstMismatch(up, bad);
  assert.equal(miss.tic, 2);
  assert.deepEqual(miss.fields, ["vx", "vz"]);
  assert.deepEqual(firstMismatch(up, rev.slice(1)).fields, ["length"]);
});

test("heights are allowed the gap between the floor's mirror and the ceiling under the player, and nothing else is", () => {
  const up = [row({ z: -60, floorz: -60, viewz: -19 })];
  const rev = [{ ...mirrored(up[0]), ceilingz: 59.997, z: 3.997, viewz: 18.997 }];
  assert.equal(firstMismatch(up, rev), null);
  assert.deepEqual(firstMismatch(up, [{ ...rev[0], x: rev[0].x + 0.003 }]).fields, ["x"]);
  assert.deepEqual(firstMismatch(up, [{ ...rev[0], z: rev[0].z - 0.01 }]).fields, ["z"]);
});

test("a ceiling a step away from the floor's mirror forgives no more than PLANE_SLACK_MAX", () => {
  const up = [row({ z: 24, floorz: 0, viewz: 65 })];
  const rev = [{ ...mirrored(up[0]), ceilingz: MIRROR - 24, z: MIRROR - 24 - 56 + PLANE_SLACK_MAX * 2 }];
  assert.deepEqual(firstMismatch(up, rev).fields, ["z"]);
  assert.deepEqual(firstMismatch(up, [{ ...mirrored(up[0]), health: 90 }]).fields, ["health"]);
});

test("courseGaps names what an upright run never met, and nothing once it met it all", () => {
  const all = [
    ...SEGMENTS.map((s) => row({ x: s.x1 - 1 })),
    row({ z: 24, floorz: 24 }), row({ z: -72, floorz: -72 }), row({ vz: 7 }), row({ hgt: 28 }),
    row({ z: -24, hgt: 56 }), row({ x: 2300, z: -80, floorz: -80 }),
  ];
  assert.deepEqual(courseGaps(all), []);
  const gaps = courseGaps([row()]);
  assert.ok(gaps.includes("never entered G"));
  for (const want of ["never stood on the step", "never landed in the drop", "never jumped", "never crouched", "never bumped the low ceiling", "never walked down the slope"]) assert.ok(gaps.includes(want), want);
});

test("the second course places its bridge, teleports, spring pad, soft sector and room upright", () => {
  const m = buildCourse(SEGMENTS2, { room: true });
  const types = m.things.map((t) => t.type);
  assert.ok(types.includes(BRIDGE.ednum) && !types.includes(BRIDGE.hungEdnum));
  assert.ok(types.includes(THING.SpringPadZone));
  assert.deepEqual(m.things.filter((t) => t.type === 14).map((t) => t.id).sort(), [1, 2, ROOM.tid]);
  const teleports = m.lines.filter((l) => l.special === SPECIAL.Teleport_NoFog);
  assert.deepEqual(teleports.map((l) => [l.arg0, l.arg3, l.playercross, l.repeatspecial]), [[1, 0, true, true], [2, 1, true, true]]);
  assert.equal(m.sectors.filter((s) => s.nofallingdamage).length, 1);
  const room = m.sectors.find((s) => s.special === 1024);
  assert.deepEqual([room.heightfloor, room.heightceiling, room.damageamount], [0, ROOM.height, ROOM.damage]);
  const slab = m.lines.find((l) => l.special === SPECIAL.Sector_Set3DFloor);
  const icy = SEGMENTS2.find((s) => s.slab3d);
  assert.deepEqual([slab.arg0, slab.arg1, slab.arg3], [icy.slab3d.tag, 1, 255]);
  assert.deepEqual(slabControl(icy), { heightfloor: icy.floor, heightceiling: icy.floor + icy.slab3d.height, texturefloor: "FLAT19", textureceiling: "FLOOR4_8", lightlevel: 192 });
  assert.equal(segmentSector(icy).id, icy.slab3d.tag);
  assert.equal(buildCourse(SEGMENTS2).sectors.some((s) => s.special === 1024), false);
});

test("mirrored, the bridge hangs, the icy 3D floor hangs from the ceiling and the room turns over", () => {
  const segs = SEGMENTS2.map(mirrorSegment);
  const m = buildCourse(segs, { room: true });
  const types = m.things.map((t) => t.type);
  assert.ok(types.includes(BRIDGE.hungEdnum) && !types.includes(BRIDGE.ednum));
  const icy = segs.find((s) => s.slab3d);
  const control = slabControl(icy);
  assert.deepEqual([control.heightfloor, control.heightceiling, control.texturefloor], [MIRROR - icy.slab3d.height, MIRROR, "FLAT19"]);
  assert.ok(m.sectors.some((s) => s.heightfloor === control.heightfloor && s.heightceiling === control.heightceiling));
  const room = m.sectors.find((s) => s.special === 1024);
  assert.deepEqual([room.heightfloor, room.heightceiling], [MIRROR - ROOM.height, MIRROR]);
  assert.equal(segmentSector(mirrorSegment(SEGMENTS2[0])).id, undefined);
});

test("the room's scripts are closed 2 and 3, logging after SECRETS_MARK", () => {
  const b = roomScripts();
  assert.equal(b.toString("latin1", 0, 4), "ACS\0");
  const dir = b.readInt32LE(4);
  assert.equal(b.readInt32LE(dir), 2);
  assert.deepEqual([b.readInt32LE(dir + 4), b.readInt32LE(dir + 16)], [2, 3]);
  assert.ok(b.includes(Buffer.from(SECRETS_MARK, "latin1")));
  assert.equal(foundSecrets(`> puke 2\n${SECRETS_MARK}1\n`), 1);
  assert.equal(foundSecrets("nothing logged"), null);
});

test("the pk3 holds the second course's maps, MAP04 with its scripts, and the bridge actors", () => {
  const files = readPk3(buildReverseGravityPk3());
  const lumps = (n) => readWad(files.find((f) => f.name === n).data).map((l) => l.name);
  assert.ok(lumps("maps/MAP04.wad").includes("BEHAVIOR"));
  assert.ok(!lumps("maps/MAP02.wad").includes("BEHAVIOR"));
  const decorate = Buffer.from(files.find((f) => f.name === "decorate.txt").data).toString();
  assert.match(decorate, new RegExp(`ZXBridge ${BRIDGE.ednum}[\\s\\S]*Height ${BRIDGE.height}[\\s\\S]*\\+SOLID`));
  assert.match(decorate, new RegExp(`ZXBridgeHung : ZXBridge ${BRIDGE.hungEdnum}\\s*\\{\\s*\\+SPAWNCEILING`));
});

// [MGOOOOOO] An upright run of the second course that met everything: walked in steps of 100, teleported twice, the second time off the ground.
function secondRun() {
  const walk = (a, b) => Array.from({ length: Math.floor((b - a) / 100) + 1 }, (_, i) => row({ x: a + 100 * i }));
  const rows = [...walk(50, 1350), ...walk(1664, 2464), ...walk(2816, 5016)];
  const at = (x, fields) => Object.assign(rows.find((r) => r.x === x), fields);
  at(650, { z: 24 });
  at(1050, { z: 24 });
  at(2164, { z: -90, vz: -5 });
  at(2264, { z: -104, vz: 5 });
  at(2816, { z: -60, floorz: -88 });
  rows.filter((r) => r.x > 3072).forEach((r) => { r.health = 61; });
  at(4516, { z: -1384 });
  return rows;
}

test("course2Gaps passes a run that met everything and names each thing a run missed", () => {
  assert.deepEqual(course2Gaps(secondRun()), []);
  const gaps = course2Gaps([row()]);
  for (const want of ["never entered H soft fall", "never stood on the bridge", "never stood on the icy 3D floor", "teleported 0 times, not 2", "never bounced on the spring pad", "the fall into G did no damage", "never landed in H"]) assert.ok(gaps.includes(want), want);
  const grounded = secondRun().map((r) => (r.x === 2816 ? { ...r, z: r.floorz } : r));
  assert.deepEqual(course2Gaps(grounded), ["the second teleport kept no height"]);
  const hurt = secondRun().map((r) => (r.x > 4096 ? { ...r, health: 40 } : r));
  assert.deepEqual(course2Gaps(hurt), ["the fall into H hurt"]);
});
