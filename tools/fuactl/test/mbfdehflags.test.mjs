// [Doruk-Aksoy] The MBF21 flag-handling scenario: its pk3, its rebound tracking and its judges.
import test from "node:test";
import assert from "node:assert/strict";
import { BALLS, DROP, CLASSIC, GRENADE, BOTH_COLOURS, buildMbfDehFlagsPk3, buildDehFlagsMap, trackApex, judgeApex, judgeFlags, judgeLaunch, judgeNetplay, DECORATE } from "../scenarios/mbfdehflags.mjs";

test("the pk3 holds the map, its drop script and the actors, the balls tagged where the script finds them", () => {
  const text = buildMbfDehFlagsPk3().toString("latin1");
  for (const s of ["maps/MAP01.wad", "decorate.txt", "A_AddFlags(536870912)", "A_RemoveFlags(512)", "A_JumpIfFlagsSet(\"Seen\", 201326592)"]) assert.ok(text.includes(s) || DECORATE.includes(s), s);
  const things = buildDehFlagsMap().things;
  for (const b of Object.values(BALLS)) assert.equal(things.filter((t) => t.id === b.tid).length, 1);
});

// [Doruk-Aksoy] One ball's samples: a fall to the floor, then a rebound to `apex`.
const fall = (name, apex) => [DROP, 200, 2, apex / 2, apex, apex / 2, 1].map((z) => [{ c: name, z }]);

test("trackApex follows each ball to the floor and keeps its highest point after, preferring a mirror's row", () => {
  const tracks = {};
  for (const rows of fall("ZxBounceLow", 80)) trackApex(tracks, rows);
  assert.deepEqual(tracks.ZxBounceLow, { min: 2, landed: true, apex: 80 });
  trackApex(tracks, [{ c: "ZxBounceFloat", z: 2 }, { c: "ZxBounceFloat", z: 300, mirror: 1 }]);
  assert.deepEqual(tracks.ZxBounceFloat, { min: 300, landed: false, apex: 0 });
});

test("judgeApex wants each rebound near MBF's factor squared", () => {
  const good = { ZxBounceLow: { landed: true, apex: DROP * BALLS.ZxBounceLow.ratio }, ZxBounceFloat: { landed: true, apex: DROP * BALLS.ZxBounceFloat.ratio } };
  assert.deepEqual(judgeApex(good), []);
  const old = { ZxBounceLow: { landed: true, apex: DROP * 0.49 }, ZxBounceFloat: { landed: false, apex: 0 } };
  assert.deepEqual(judgeApex(old), ["ZxBounceLow rebounded to 0.49 of its drop, MBF's 0.20", "ZxBounceFloat never rebounded"]);
});

const rowsOk = [{ c: "ZxColour", tr: BOTH_COLOURS }, { c: "ZxSwitch", bounce: CLASSIC }, { c: "ZxColourSeen" }, { c: "ZxBounceSeen" }];

test("judgeFlags reads the translation, the switched bounce and the markers off legacy rows", () => {
  assert.deepEqual(judgeFlags(rowsOk), []);
  assert.deepEqual(judgeFlags([{ c: "ZxColour", tr: 0 }, { c: "ZxSwitch", bounce: 5 }]), [
    `ZxColour's translation 0, not ${BOTH_COLOURS}`, `ZxSwitch's bounce flags 5, not Doom's classic ${CLASSIC}`,
    "no ZxColourSeen: A_JumpIfFlagsSet missed its bits", "no ZxBounceSeen: A_JumpIfFlagsSet missed its bits"]);
  assert.deepEqual(judgeFlags([], { markers: false }), ["ZxColour's translation missing, not " + BOTH_COLOURS, "ZxSwitch's bounce flags missing, not Doom's classic " + CLASSIC]);
});

// [Kaori-Chani] A level-3 client's rows: its mirrors, holding the server's translation and bounce flags.
const mirrorsOk = [{ c: "ZxColour", tr: BOTH_COLOURS, mirror: 1 }, { c: "ZxSwitch", bounce: CLASSIC, mirror: 1 }];

test("judgeFlags reads a level-3 client's mirrors, and nothing else, with mirrors", () => {
  assert.deepEqual(judgeFlags(mirrorsOk, { markers: false, mirrors: true }), []);
  assert.deepEqual(judgeFlags(mirrorsOk, { markers: false }), ["ZxColour's translation missing, not " + BOTH_COLOURS, "ZxSwitch's bounce flags missing, not Doom's classic " + CLASSIC]);
  const stale = [{ c: "ZxColour", tr: 0, mirror: 1 }, { c: "ZxSwitch", bounce: GRENADE, mirror: 1 }, ...rowsOk];
  assert.deepEqual(judgeFlags(stale, { markers: false, mirrors: true }), [`ZxColour's translation 0, not ${BOTH_COLOURS}`, `ZxSwitch's bounce flags ${GRENADE}, not Doom's classic ${CLASSIC}`]);
});

// [Doruk-Aksoy] A fake engine: each rows call steps both balls one sample through a fall to the given rebounds.
// [Kaori-Chani] `after` gives each instance's rows once the falls are done.
function fake(apexLow, apexFloat, after = () => rowsOk) {
  const low = fall("ZxBounceLow", apexLow), flt = fall("ZxBounceFloat", apexFloat);
  const at = new Map();
  return {
    waitTics: async () => {}, sleep: async () => {}, samples: low.length, exec: async () => "",
    rows: async (c) => { const i = at.get(c) || 0; at.set(c, i + 1); return i < low.length ? [...low[i], ...flt[i]] : after(c); },
  };
}

test("judgeLaunch passes MBF's rebounds and names the old build's", async () => {
  const pass = await judgeLaunch("c", null, "MAP01 vk", {}, fake(DROP * 0.2, DROP * 0.72));
  assert.equal(pass.failed, 0, pass.line);
  const fail = await judgeLaunch("c", null, "MAP01 vk", {}, fake(DROP * 0.49, DROP * 0.49));
  assert.match(fail.line, /^FAIL MAP01 vk: ZxBounceLow rebounded to 0.49/);
});

test("judgeNetplay judges the server and each client, the markers on the server alone", async () => {
  const set = { server: { c: "s", role: "server" }, clients: [{ c: "p", role: "player", player: 0 }] };
  const r = await judgeNetplay(set, "MAP01 lan", {}, fake(DROP * 0.2, DROP * 0.72));
  assert.equal(r.failed, 0, r.line);
});

test("judgeNetplay at level 3 reads each client's mirrors, and the server's own actors", async () => {
  const set = { server: { c: "s", role: "server" }, clients: [{ c: "p", role: "player", player: 0 }] };
  const snap3 = { config: { serverCvars: { fua_snap_nolegacy: 3 } } };
  const after = (c) => (c === "s" ? rowsOk : mirrorsOk);
  const r = await judgeNetplay(set, "MAP01 snap3", snap3, fake(DROP * 0.2, DROP * 0.72, after));
  assert.equal(r.failed, 0, r.line);
  const below = await judgeNetplay(set, "MAP01 snap", { config: { serverCvars: { fua_snap_nolegacy: 2 } } }, fake(DROP * 0.2, DROP * 0.72, after));
  assert.match(below.line, /^FAIL MAP01 snap: .*ZxColour's translation missing/);
});
