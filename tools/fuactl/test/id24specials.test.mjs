import { test } from "node:test";
import assert from "node:assert/strict";
import { FLATS, WALLS, buildMap, buildWad, judgeFlats, judgeWalls, judgeNetplay } from "../scenarios/id24specials.mjs";
import { readWad, doomMapLumps } from "../src/udmf.mjs";

const LINEDEF = 14;

// [Doruk-Aksoy] Each Doom line's special and tag, read back from the LINEDEFS lump.
function lineSpecials() {
  const lines = doomMapLumps("MAP01", buildMap()).find((l) => l.name === "LINEDEFS").data;
  const out = [];
  for (let o = 0; o < lines.length; o += LINEDEF) out.push({ special: lines.readUInt16LE(o + 6), tag: lines.readUInt16LE(o + 8) });
  return out;
}

test("the id24specials map carries each flat special tagged to its block and each wall special", () => {
  assert.ok(readWad(buildWad()).some((l) => l.name === "LINEDEFS"));
  const specials = lineSpecials();
  FLATS.forEach((c, i) => assert.ok(specials.some((l) => l.special === c.special && l.tag === 1 + i), c.name));
  for (const c of WALLS) assert.ok(specials.some((l) => l.special === c.special), c.name);
  // [Doruk-Aksoy] 2084's target line carries the control line's tag and no special.
  const control = WALLS.find((c) => c.control);
  const tag = specials.find((l) => l.special === control.special).tag;
  assert.ok(specials.some((l) => l.special === 0 && l.tag === tag));
});

// [Doruk-Aksoy] Rows as a machine holding the map as Woof sets it, or as the old build left it.
function sectorRows(good) {
  buildMap();
  return [{ i: 0, offsets: [0, 0, 0, 0], rotation: [0, 0] }, ...FLATS.map((c) => ({ i: c.sector,
    offsets: good ? [...c.floor, ...c.ceiling] : [0, 0, 0, 0], rotation: good ? c.rotation.map((d) => (d === 0 ? 360 : d)) : [0, 0] }))];
}

function sideRows(tics, good) {
  buildMap();
  return WALLS.flatMap((c) => c.sides.map((side, k) => {
    const v = good ? (k ? c.back : c.front) : (k ? [0, 0] : c.front);
    return { i: side, offsets: [0, 0, v[0] * tics, v[1] * tics, 0, 0] };
  }));
}

test("judgeFlats passes Woof's planes, a full turn being none, and names a plane left alone", () => {
  assert.deepEqual(judgeFlats(sectorRows(true)), []);
  const bad = judgeFlats(sectorRows(false));
  assert.ok(bad.some((f) => /2054 offset and turn the floor: offsets \[0,0,0,0\], not \[-64,64,0,0\]/.test(f)), bad.join("; "));
  assert.ok(bad.some((f) => /2053 turn both: rotation \[0,0\], not \[180,180\]/.test(f)), bad.join("; "));
  assert.match(judgeFlats([{ i: 0 }]).join("; "), /no sector read/);
  assert.match(judgeFlats(sectorRows(true).map((r) => ({ ...r, offsets: undefined }))).join("; "), /2054 offset and turn the floor: no offsets read/);
});

test("judgeWalls passes both sides moving and names a back side standing still", () => {
  assert.deepEqual(judgeWalls(sideRows(0, true), sideRows(35, true), 35), []);
  const bad = judgeWalls(sideRows(0, false), sideRows(35, false), 35);
  assert.equal(bad.length, WALLS.length, bad.join("; "));
  assert.match(bad.join("; "), /2082 left's back side moves 0\.000, 0\.000 a tic, not -1, 0/);
  assert.deepEqual(judgeWalls([], [], 0), ["no tics passed between the readings"]);
  assert.match(judgeWalls([], [], 35).join("; "), /front side: no offsets read/);
});

test("judgeNetplay reads every machine, the late joiner included", async () => {
  const member = (role, good) => {
    let tic = 100;
    return { role, c: { rpc: async (cmd) => (cmd === "world.sectorstate" ? { sectors: sectorRows(true) }
      : { tic: (tic += 35) - 35, sides: sideRows(tic - 135, good) }) } };
  };
  const deps = (good) => ({ waitTics: async () => {}, join: async () => member("latejoin", good) });
  const ok = await judgeNetplay({ server: member("server", true), clients: [member("player", true)] }, "MAP01 lan", {}, deps(true));
  assert.equal(ok.failed, 0, ok.line);
  const bad = await judgeNetplay({ server: member("server", true), clients: [member("player", true)] }, "MAP01 lan", {}, deps(false));
  assert.match(bad.line, /the late joiner: 2083 right's back side moves 0\.000, 0\.000 a tic, not 1, 0/);
});
