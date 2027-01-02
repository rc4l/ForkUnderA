import { test } from "node:test";
import assert from "node:assert/strict";
import { PORTS, PORTSF_SKYFLATONLY, PORTF_TELEPORT, PORTF_INTERACTIVE, PLANEF, STACK_DX, LINE_STACK_DX, TAG, LINE_ID, PICKED_TID, EE_TID, SWAP_SCRIPT, BEHAVIOR, LAYOUT,
  buildPortalMap, buildPortalWad, readTables, judgeTables, judgeSwap, tableChanges } from "../scenarios/portaltable.mjs";
import { SPECIAL, THING } from "../src/doomnums.mjs";

const S = LAYOUT.sectors, L = LAYOUT.lines;

test("the map makes each portal form once, on the sectors and lines the judge names", () => {
  const { map } = buildPortalMap();
  const specials = (n) => map.lines.filter((l) => l.special === n);
  assert.equal(specials(SPECIAL.Line_SetPortal).length, 3);
  assert.equal(specials(SPECIAL.Line_QuickPortal).length, 2);
  assert.deepEqual(specials(SPECIAL.Sector_SetPortal).map((l) => l.arg1).sort(), [0, 0, 1, 1, 2, 2, 3, 4, 5, 5]);
  assert.equal(map.sectors[S.anchor].id, TAG.STACK);
  assert.equal(map.sectors[S.eeSky].id, TAG.EE_SKY);
  assert.equal(map.lines[L.a].id, LINE_ID.A);
  assert.equal(map.lines[L.b].arg0, LINE_ID.A);
  assert.equal(map.lines[L.wallCopy].arg3, TAG.PLANE);
  assert.ok(map.lines[L.q1].twosided && map.lines[L.q2].id === LINE_ID.QUICK);
  assert.equal(map.sectors[S.keys].portal_ceil_overlaytype, "additive");
  assert.ok(map.things.some((t) => t.type === THING.SkyCamCompat && t.id === EE_TID));
  assert.equal(map.lines[L.eeWallCopy].arg3, TAG.EE_SKY);
  assert.equal(map.sectors[S.eeSky2].id, TAG.EE_SKY2);
  const dir = BEHAVIOR.readInt32LE(4);
  assert.deepEqual([BEHAVIOR.readInt32LE(dir), BEHAVIOR.readInt32LE(dir + 4)], [1, SWAP_SCRIPT]);
  assert.ok(map.things.some((t) => t.type === THING.SkyViewpoint && t.id === PICKED_TID));
  assert.equal(map.things.filter((t) => t.type === THING.SkyPicker).length, 3);
  assert.ok(buildPortalWad().length > 0);
});

test("every vertex sits inside the +-32767 a map coordinate holds, which the engine otherwise refuses", () => {
  const { map } = buildPortalMap();
  const out = map.vertices.filter((v) => Math.abs(v.x) > 32767 || Math.abs(v.y) > 32767);
  assert.deepEqual(out, []);
});

// [Doruk-Aksoy] The tables as the engine should read them for this map.
function goodTables() {
  const sky = (cls, tid) => ({ class: cls, tid });
  const sector = [
    { index: 0, type: 0, flags: PORTSF_SKYFLATONLY, skybox: sky("SkyViewpoint", 0) },
    { index: 1, type: 0, flags: PORTSF_SKYFLATONLY, skybox: null },
    { index: 2, type: PORTS.STACKEDSECTORTHING, dx: STACK_DX, dy: 0, origin: S.lower, destination: S.upper, skybox: null },
    { index: 3, type: PORTS.STACKEDSECTORTHING, dx: -STACK_DX, dy: 0, origin: S.upper, destination: S.lower, skybox: null },
    { index: 4, type: PORTS.PORTAL, plane: 1, dx: LINE_STACK_DX, dy: 0, origin: S.anchor, destination: S.reference, skybox: null },
    { index: 5, type: PORTS.PLANE, origin: S.plane, destination: -1, skybox: null },
    { index: 6, type: PORTS.HORIZON, origin: S.horizon, destination: -1, skybox: null },
    { index: 7, type: 0, flags: PORTSF_SKYFLATONLY, skybox: sky("SkyViewpoint", PICKED_TID) },
    { index: 8, type: 0, flags: 0, skybox: sky("SkyCamCompat", 0) },
  ];
  const line = [
    { index: 0, origin: L.a, destination: L.b, type: 1, flags: PORTF_TELEPORT, defflags: PORTF_TELEPORT, angle: 180 },
    { index: 1, origin: L.b, destination: L.a, type: 1, flags: PORTF_TELEPORT, angle: 180 },
    { index: 2, origin: L.lone, destination: -1, flags: 0 },
    { index: 3, origin: L.q1, destination: L.q2, type: 2, flags: PORTF_INTERACTIVE },
    { index: 4, origin: L.q2, destination: L.q1, type: 2, flags: PORTF_INTERACTIVE },
  ];
  const p = (floor, ceiling, floorflags = 0, ceilingflags = 0) => ({ floor, ceiling, floorflags, ceilingflags });
  const planes = { lower: p(0, 2), upper: p(3, 0), anchor: p(0, 4), reference: p(0, 0), copyFront: p(0, 4), copyTagged: p(0, 4),
    plane: p(5, 0), horizon: p(0, 6), picked: p(7, 7), plain: p(1, 1), eeSky: p(0, 8), eeSky2: p(0, 0), keys: p(0, 0, PLANEF.NOPASS, PLANEF.NORENDER | PLANEF.ADDITIVE) };
  const skybox = { picked: { ceiling: sky("SkyViewpoint", PICKED_TID), noceiling: 0 }, plain: { ceiling: null, noceiling: 1, nofloor: 1 },
    anchor: { ceiling: null, noceiling: 0 } };
  const lineports = { wallCopy: { transferred: 5 }, eeWallCopy: { transferred: 8 }, a: { portal: 0 }, b: { portal: 1 }, lone: { portal: 2 }, q1: { portal: 3 }, q2: { portal: 4 } };
  return { sector, line, planes, skybox, lineports };
}

test("the judge passes the right tables and names each wrong one", () => {
  assert.deepEqual(judgeTables(goodTables()), []);
  const wrong = (edit) => { const t = goodTables(); edit(t); return judgeTables(t).join("; "); };
  assert.match(wrong((t) => { t.sector[0].skybox = null; }), /slot 0 holds null/);
  assert.match(wrong((t) => { t.sector[1].skybox = { class: "SkyViewpoint", tid: 0 }; }), /slot 1, the plain sky/);
  assert.match(wrong((t) => { t.sector[2].dx = 0; }), /lower stack thing's ceiling: dx 0, not 4096/);
  assert.match(wrong((t) => { t.planes.upper.floor = 99; }), /upper's floor names slot 99, not a row/);
  assert.match(wrong((t) => { t.planes.copyTagged.ceiling = 0; }), /copyTagged's ceiling names slot 0/);
  assert.match(wrong((t) => { t.planes.anchor.floor = 7; }), /anchor's floor names slot 7/);
  assert.match(wrong((t) => { t.sector[5].type = PORTS.HORIZON; }), /EE plane: type 5, not 4/);
  assert.match(wrong((t) => { t.lineports.wallCopy.transferred = -1; }), /wall copy holds slot -1/);
  assert.match(wrong((t) => { t.line[0].type = 0; }), /line a's portal: type 0, not 1/);
  assert.match(wrong((t) => { t.lineports.lone.portal = -1; }), /line lone has no portal/);
  assert.match(wrong((t) => { t.sector[7].skybox.tid = 1; }), /picked ceiling shows/);
  assert.match(wrong((t) => { t.planes.picked.floor = 0; }), /picked floor is not the ceiling's slot/);
  assert.match(wrong((t) => { t.skybox.picked.noceiling = 1; }), /world.skybox reads the picked sector/);
  assert.match(wrong((t) => { t.planes.plain.ceiling = 0; }), /plain-sky picker's planes name 1 and 0/);
  assert.match(wrong((t) => { t.skybox.plain.nofloor = 0; }), /world.skybox reads the plain-sky sector/);
  assert.match(wrong((t) => { t.skybox.anchor.ceiling = { class: "SkyViewpoint", tid: 5 }; }), /stack's ceiling/);
  assert.match(wrong((t) => { t.sector[8].skybox.class = "SkyViewpoint"; }), /EE skybox's ceiling shows/);
  assert.match(wrong((t) => { t.planes.keys.ceilingflags = PLANEF.NORENDER; }), /UDMF keys' planes/);
  assert.match(wrong((t) => { t.planes.keys = null; }), /UDMF keys' planes read null/);
  assert.match(wrong((t) => { t.lineports.eeWallCopy.transferred = -1; }), /EE skybox's wall copy holds slot -1, not the skybox's 8/);
});

// [Doruk-Aksoy] The tables after script 2: the SkyCamCompat gone, the new one in its slot 8, the wall copy cleared.
function swappedTables() {
  const t = goodTables();
  t.sector[8].skybox = { class: "SkyCamCompat", tid: 0 };
  t.planes.eeSky = { ...t.planes.eeSky, ceiling: 0 };
  t.planes.eeSky2 = { ...t.planes.eeSky2, ceiling: 8 };
  t.lineports.eeWallCopy = { transferred: 1 };
  return t;
}

test("the swap judge wants the freed slot taken and no wall copy naming it", () => {
  assert.deepEqual(judgeSwap(goodTables(), swappedTables()), []);
  const wrong = (edit) => { const t = swappedTables(); edit(t); return judgeSwap(goodTables(), t).join("; "); };
  assert.match(wrong((t) => { t.lineports.eeWallCopy.transferred = 8; }), /wall copy names slot 8, not the plain sky/);
  assert.match(wrong((t) => { t.planes.eeSky.ceiling = 8; }), /removed skybox's sector names slot 8/);
  assert.match(wrong((t) => { t.planes.eeSky2.ceiling = 9; }), /new skybox took slot 9 \(undefined\), not the freed 8/);
  assert.match(wrong((t) => { t.sector[8].skybox = null; }), /new skybox took slot 8 \(null\)/);
});

test("a save round trip is held to the same tables, and the reads go through world.portals and world.skybox", async () => {
  const t = goodTables();
  assert.deepEqual(tableChanges(t, JSON.parse(JSON.stringify(t))), []);
  assert.match(tableChanges(t, { ...t, line: [] }).join(), /differ/);
  const calls = [];
  const c = { rpc: async (cmd, args) => { calls.push([cmd, args]); return cmd === "world.skybox" ? { sector: { index: args.sector } }
    : args.sector !== undefined ? { planes: { index: args.sector } } : args.line !== undefined ? { lineportal: { index: args.line } }
    : { sector: [{ skybox: null }], line: [] }; } };
  const read = await readTables(c);
  assert.equal(read.planes.keys.index, S.keys);
  assert.equal(read.skybox.picked.index, S.picked);
  assert.equal(read.lineports.q2.index, L.q2);
  assert.equal(read.defaultSkybox, null);
  assert.equal(calls.filter(([cmd]) => cmd === "world.skybox").length, Object.keys(S).length);
  const empty = await readTables({ rpc: async () => null });
  assert.deepEqual(empty.sector, []);
  assert.equal(empty.planes.lower, null);
});
