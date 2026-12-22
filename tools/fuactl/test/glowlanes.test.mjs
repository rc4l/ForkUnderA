// [Doruk-Aksoy] glowlanes' map and the fua_seams lines its counters read.
import { test } from "node:test";
import assert from "node:assert/strict";
import { buildGlowLanesWad, COUNTER, GLOW_FLATS, PER_BLOCK } from "../scenarios/glowlanes.mjs";
import { judgeCounter } from "../src/template.mjs";
import { readWad, parseUdmf } from "../src/udmf.mjs";

test("glowlanes' map has a camera spot, one glowing block per flat with a chunk of candles each, the camera texture and the glows", () => {
  const wad = readWad(buildGlowLanesWad());
  const map = parseUdmf(wad.find((l) => l.name === "TEXTMAP").data.toString("latin1"));
  const things = map.things || map.thing, sectors = map.sectors || map.sector;
  assert.ok(things.some((t) => t.type === 9001 && t.id === 5));
  assert.equal(things.filter((t) => t.type === 34).length, GLOW_FLATS.length * PER_BLOCK);
  for (const flat of GLOW_FLATS) assert.ok(sectors.some((s) => s.texturefloor === flat && s.lightlevel === 255));
  assert.match(wad.find((l) => l.name === "ANIMDEFS").data.toString("latin1"), /cameratexture GLOWCAM/);
  const gldefs = wad.find((l) => l.name === "GLDEFS").data.toString("latin1");
  for (const flat of GLOW_FLATS) assert.match(gldefs, new RegExp(`\\b${flat}\\b`));
  assert.ok(wad.some((l) => l.name === "BEHAVIOR"));
});

const table = (entries, violations, total) =>
  `copy/fill                        handoff            120 entries        0 violations\n` +
  `texture/glow_color               main          ${entries} entries        ${violations} violations\n` +
  `${total} violations; 0 locks taken while holding another; 0 seams declared with a second owner; 2 seams declared in all\n`;

test("glowlanes' counters pass every flat read on the main thread and fail a lane's read or a flat never read", () => {
  const judge = (text) => COUNTER.map((k) => judgeCounter("MAP01", text, k).failed);
  assert.deepEqual(judge(table(8, 0, 0)), [0, 0, 0]);
  assert.deepEqual(judge(table(8, 3, 3)), [0, 1, 1]);
  assert.deepEqual(judge(table(5, 0, 0)), [1, 0, 0]);
  // [Doruk-Aksoy] A seam never reached has no row, which fails rather than passing.
  assert.deepEqual(judge("0 violations; 0 locks taken while holding another\n"), [1, 1, 0]);
});
