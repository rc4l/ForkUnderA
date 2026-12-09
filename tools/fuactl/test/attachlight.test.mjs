// [Doruk-Aksoy] The attached-lights scenario: its stations, their DECORATE and script, and the judge's reading of light rows.
import test from "node:test";
import assert from "node:assert/strict";
import { STATIONS, DECORATE, GLDEFS, RED_DEF, FIRST_NUM, FIRST_TID, ROW_Y, LIGHT_NEAR, CHANGE_SCRIPT, CONFIGS, stationX, stationClass,
  buildAttachLightMap, buildAttachLightPk3, describe, lightsAt, judgeStations } from "../scenarios/attachlight.mjs";

const lightRow = (s, light, extra = {}) => ({ c: "DynamicLight", x: stationX(s), y: ROW_Y, light, ...extra });
// [Doruk-Aksoy] Rows that hold each station's lights for a phase, as world.actors lists them.
const rowsFor = (phase, skipLocal = false) => STATIONS.flatMap((st, s) => (st.local && skipLocal ? [] : st[phase].map((l) => lightRow(s,
  { r: l.r, g: l.g, b: l.b, size1: l.size1, size2: l.spot ? l.spot.size2 : 0, type: 0, spot: l.spot ? 1 : 0, ...(l.spot ? { spitch: l.spot.pitch.toFixed(3) } : {}) }))));

test("each station has its actor, its Spawn and Change lines, a thing with its tid and a spot of its own", () => {
  const things = buildAttachLightMap().things;
  STATIONS.forEach((st, s) => {
    assert.ok(DECORATE.includes(`actor ${stationClass(st)} ${FIRST_NUM + s}\n`), st.name);
    for (const line of [...st.spawn, ...st.change]) assert.ok(DECORATE.includes(`BAL1 A 0 ${line}`), line);
    assert.ok(things.some((t) => t.type === FIRST_NUM + s && t.id === FIRST_TID + s && t.x === stationX(s) && t.y === ROW_Y), st.name);
  });
  assert.equal(stationX(1) - stationX(0) > 2 * LIGHT_NEAR, true);
  assert.match(DECORATE, /actor ZxAttach_local \d+\n\{\n(\t.*\n)*\t\+CLIENTSIDEONLY/);
  assert.match(GLDEFS, new RegExp(`pointlight ${RED_DEF}`));
  const text = buildAttachLightPk3().toString("latin1");
  assert.ok(text.includes("decorate.txt") && text.includes("gldefs.txt"));
});

test("the script sends every station to Change, and the configs are legacy then the snapshot", () => {
  assert.equal(CHANGE_SCRIPT.filter((op) => op === 334).length, STATIONS.length);
  for (const s of STATIONS.keys()) assert.ok(CHANGE_SCRIPT.includes(FIRST_TID + s));
  assert.deepEqual(CONFIGS.map((c) => c.name), ["legacy", "snap"]);
  assert.equal(CONFIGS[1].serverCvars.fua_snap_nolegacy, 2);
});

test("a station keeps its lights unless its change says otherwise", () => {
  const byName = Object.fromEntries(STATIONS.map((st) => [st.name, st]));
  assert.deepEqual(byName.spot.after, byName.spot.before);
  assert.deepEqual(byName.local.after, byName.local.before);
  assert.deepEqual(byName.def.after, []);
  assert.equal(byName.added.before.length, 0);
});

test("describe names a light's colour and size, and a spot's outer size and pitch", () => {
  assert.equal(describe({ r: 1, g: 2, b: 3, size1: 4 }), "1,2,3 size 4");
  assert.equal(describe({ r: 1, g: 2, b: 3, size1: 4, spot: { size2: 5, pitch: 0 } }), "1,2,3 size 4 spot 5 pitch 0");
});

test("lightsAt reads the drawn lights on one station only, sorted", () => {
  const rows = [lightRow(1, { r: 0, g: 255, b: 0, size1: 16 }), lightRow(1, { r: 255, g: 0, b: 0, size1: 40 }),
    lightRow(1, { r: 9, g: 9, b: 9, size1: 9 }, { dormant: 1 }), lightRow(2, { r: 1, g: 1, b: 1, size1: 1 }),
    { c: "DynamicLight", x: stationX(1) + LIGHT_NEAR + 1, y: ROW_Y, light: { r: 2, g: 2, b: 2, size1: 2 } },
    { c: "DynamicLight", x: stationX(1), y: ROW_Y }, { c: stationClass(STATIONS[1]), x: stationX(1), y: ROW_Y }];
  assert.deepEqual(lightsAt(rows, 1), ["0,255,0 size 16", "255,0,0 size 40"]);
  assert.deepEqual(lightsAt(undefined, 1), []);
});

test("judgeStations passes each phase's own rows and names a station whose lights differ", () => {
  assert.deepEqual(judgeStations(rowsFor("before"), "before"), []);
  assert.deepEqual(judgeStations(rowsFor("after"), "after"), []);
  assert.deepEqual(judgeStations(rowsFor("after", true), "after", { withLocal: false }), []);
  const faults = judgeStations(rowsFor("before"), "after");
  assert.ok(faults.some((f) => f.startsWith("def held [255,0,0 size 40] after the change, not []")), faults.join("\n"));
  assert.ok(faults.some((f) => f.startsWith("direct held")));
  assert.ok(!faults.some((f) => f.startsWith("spot ")));
  assert.ok(judgeStations(rowsFor("after", true), "after").some((f) => f.startsWith("local held []")));
});
