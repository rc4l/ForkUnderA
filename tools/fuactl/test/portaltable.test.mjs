import { test } from "node:test";
import assert from "node:assert/strict";
import { PORTS, PORTSF_SKYFLATONLY, PORTF_VISIBLE, PLANEF, STACK_DX, LINE_STACK_DX, TAG, LINE_ID, PICKED_TID, LAYOUT,
  buildPortalMap, buildPortalWad, readTables, judgeTables, tableChanges } from "../scenarios/portaltable.mjs";
import { SPECIAL, THING } from "../src/doomnums.mjs";

const S = LAYOUT.sectors, L = LAYOUT.lines;

test("the map makes each portal form once, on the sectors and lines the judge names", () => {
  const { map } = buildPortalMap();
  const specials = (n) => map.lines.filter((l) => l.special === n);
  assert.equal(specials(SPECIAL.Line_SetPortal).length, 3);
  assert.equal(specials(SPECIAL.Line_QuickPortal).length, 2);
  assert.deepEqual(specials(SPECIAL.Sector_SetPortal).map((l) => l.arg1).sort(), [0, 0, 1, 1, 2, 3, 4, 5]);
  assert.equal(map.sectors[S.anchor].id, TAG.STACK);
  assert.equal(map.sectors[S.eeSky].id, TAG.EE_SKY);
  assert.equal(map.lines[L.a].id, LINE_ID.A);
  assert.equal(map.lines[L.b].arg0, LINE_ID.A);
  assert.equal(map.lines[L.wallCopy].arg3, TAG.PLANE);
  assert.ok(map.lines[L.q1].twosided && map.lines[L.q2].id === LINE_ID.QUICK);
  assert.equal(map.sectors[S.keys].portal_ceil_overlaytype, "additive");
  assert.ok(map.things.some((t) => t.type === THING.SkyCamCompat));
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
    { index: 0, origin: L.a, destination: L.b, type: 0, flags: PORTF_VISIBLE, defflags: PORTF_VISIBLE, angle: 180 },
    { index: 1, origin: L.b, destination: L.a, type: 0, flags: PORTF_VISIBLE, angle: 180 },
    { index: 2, origin: L.lone, destination: -1, flags: 0 },
    { index: 3, origin: L.q1, destination: L.q2, type: 0, flags: PORTF_VISIBLE },
    { index: 4, origin: L.q2, destination: L.q1, type: 0, flags: PORTF_VISIBLE },
  ];
  const p = (floor, ceiling, floorflags = 0, ceilingflags = 0) => ({ floor, ceiling, floorflags, ceilingflags });
  const planes = { lower: p(0, 2), upper: p(3, 0), anchor: p(0, 4), reference: p(0, 0), copyFront: p(0, 4), copyTagged: p(0, 4),
    plane: p(5, 0), horizon: p(0, 6), picked: p(7, 7), plain: p(1, 1), eeSky: p(0, 8), keys: p(0, 0, PLANEF.NOPASS, PLANEF.NORENDER | PLANEF.ADDITIVE) };
  const skybox = { picked: { ceiling: sky("SkyViewpoint", PICKED_TID), noceiling: 0 }, plain: { ceiling: null, noceiling: 1, nofloor: 1 },
    anchor: { ceiling: null, noceiling: 0 } };
  const lineports = { wallCopy: { transferred: 5 }, a: { portal: 0 }, b: { portal: 1 }, lone: { portal: 2 }, q1: { portal: 3 }, q2: { portal: 4 } };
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
  assert.match(wrong((t) => { t.line[0].type = 1; }), /line a's portal: type 1, not 0/);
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
