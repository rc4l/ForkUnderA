import test from "node:test";
import assert from "node:assert/strict";
import { SPRAYERS, SPRAYER_Y, WALL_Y, MIN_MARK, HEIGHT_SLACK, sprayerDecorate, buildSprayMap, buildSprayPk3, marksOf, sprayFaults } from "../uzdoom/spraydecalparity.mjs";
import { SPAWN_SCRIPT, MARKS, buildMap, sprayReportFaults, buildSprayScenarioPk3, CONFIGS } from "../scenarios/decoratespray.mjs";

test("each sprayer turns north, pitches and sprays a tic in, the short one with its reach", () => {
  const [level, down, short] = SPRAYERS.map(sprayerDecorate);
  assert.match(level, /\t\tTNT1 A 1\n\t\tTNT1 A 0 A_SetAngle\(90\)\n\t\tTNT1 A 0 A_SetPitch\(0\)\n\t\tTNT1 A -1 A_SprayDecal\("Scorch"\)\n/);
  assert.match(down, /A_SetPitch\(10\)/);
  assert.match(short, /A_SprayDecal\("Scorch", 50\)/);
  assert.equal(WALL_Y - SPRAYER_Y, 100);
});

test("the parity map stands the sprayers before the wall and the player behind them, and the pk3 packs the grey texture", () => {
  const things = buildSprayMap().things;
  assert.deepEqual(things.map((t) => t.type), [...SPRAYERS.map((s) => s.num), 1]);
  const text = buildSprayPk3().toString("latin1");
  for (const name of ["maps/MAP01.wad", "decorate.txt", "textures/ZXGRAY.png"]) assert.ok(text.includes(name), name);
});

test("a picture's marks are its dark pixels per third, with their mean row", () => {
  const D = [10, 10, 10], G = [128, 128, 128];
  const img = { w: 3, h: 2, channels: 3, colorType: 2, data: Buffer.from([D, G, G, D, G, D].flat()) };
  assert.deepEqual(marksOf(img), [{ count: 2, y: 0.5 }, { count: 0, y: null }, { count: 1, y: 1 }]);
});

test("UZDoom must mark where the sprayers reach, the pitched one lower, and ours where UZDoom does at its height", () => {
  const mark = (y) => ({ count: MIN_MARK, y }), none = { count: 0, y: null };
  const uz = [mark(330), mark(346), none];
  assert.deepEqual(sprayFaults(uz), []);
  assert.match(sprayFaults([mark(346), mark(330), none]).join(), /pitched mark is not below/);
  assert.match(sprayFaults([mark(330), mark(346), mark(300)]).join(), /ZxSprayShort: UZDoom marks/);
  assert.deepEqual(sprayFaults(uz, [mark(330 + HEIGHT_SLACK), mark(346), none]), []);
  assert.match(sprayFaults(uz, [mark(330 + HEIGHT_SLACK + 1), mark(346), none]).join(), /ZxSprayLevel: mark at row/);
  assert.match(sprayFaults(uz, [none, mark(346), none]).join(), /ZxSprayLevel: no mark where UZDoom has one/);
});

test("the scenario's script spawns every sprayer at its spot, judged on the legacy and the snapshot netcode", () => {
  const spots = buildMap().things.filter((t) => t.type === 9001);
  assert.deepEqual(spots.map((t) => t.id), [1, 2, 3]);
  assert.equal(MARKS, 2);
  assert.equal(SPAWN_SCRIPT, 1);
  assert.ok(buildSprayScenarioPk3().toString("latin1").includes("decorate.txt"));
  assert.deepEqual(CONFIGS.map((c) => [c.name, c.serverCvars.fua_snap]), [["legacy", 0], ["snap", 1]]);
});

test("a game or client must hold every mark made, a server none", () => {
  const report = (made, walls) => ({ walls, counts: made === null ? {} : { "wall made": made } });
  assert.deepEqual(sprayReportFaults("c", report(2, 2)), []);
  assert.match(sprayReportFaults("c", report(0, 0)).join(), /c made 0 wall marks and holds 0, not 2/);
  assert.match(sprayReportFaults("c", { walls: null, counts: {} }).join(), /gave no fua_decal_report/);
  assert.deepEqual(sprayReportFaults("s", report(null, 0), true), []);
  assert.match(sprayReportFaults("s", report(2, 2), true).join(), /s made 2 wall marks and holds 2/);
});
