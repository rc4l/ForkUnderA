import { test } from "node:test";
import assert from "node:assert/strict";
import { PAWNS, buildSpritePk3, judgeSprites } from "../scenarios/reversegravitysprite.mjs";
import { readPk3 } from "../src/udmf.mjs";
import { image } from "./quarterimage.mjs";

// [MGOOOOOO] Each pawn's box in a 1280x720 frame as the fixed build draws it: the floor ones across the middle, the hung ones from the ceiling's row (223), the kept ones lower.
const BOXES = [[358, 339, 394, 397], [433, 223, 469, 281], [509, 252, 545, 310], [584, 339, 620, 397],
  [660, 223, 696, 281], [745, 368, 762, 397], [819, 221, 838, 254], [893, 280, 915, 311]];
const frame = (reads, boxes = BOXES) => image(1280, 720, boxes.map((b, i) => [...b, reads[i]]));
const READS = PAWNS.map((p) => p.reads);

test("the pk3 holds a pawn class per pawn, with its flags, and the voxel", () => {
  const files = readPk3(buildSpritePk3());
  const decorate = Buffer.from(files.find((f) => f.name === "decorate.txt").data).toString();
  for (const p of PAWNS) {
    const block = decorate.slice(decorate.indexOf(`actor ${p.cls} : PlayerPawn`)).split("\n}")[0];
    assert.ok(block.length > 0, p.cls);
    for (const f of p.flags) assert.ok(block.includes(`+${f}`), `${p.cls} +${f}`);
  }
  assert.ok(files.some((f) => f.name === "voxels/ZXVX.kvx"));
});

test("a frame drawn as each pawn should be passes", () => {
  assert.deepEqual(judgeSprites(frame(READS)), []);
});

test("a reversed pawn drawn upright is named, and so is one that does not hang from its top", () => {
  const upright = PAWNS.map((p) => (p.cls === "ZxRgQuadRev" ? "RGBY" : p.cls === "ZxRgRotRev" ? "OWOW" : p.reads));
  assert.deepEqual(judgeSprites(frame(upright)), ["ZxRgQuadRev reads RGBY, not YBGR", "ZxRgRotRev reads OWOW, not WBWB"]);
  const unhung = BOXES.map((b, i) => (i === 1 ? [433, 252, 469, 310] : b));
  assert.match(judgeSprites(frame(READS, unhung)).join("; "), /ZxRgQuadRev \(rows 252-309\) does not hang above ZxRgQuadKeep/);
});

test("a pawn on the wrong plane, or a sprite missing, is named", () => {
  const sunk = BOXES.map((b, i) => (i === 6 ? [819, 368, 838, 397] : b));
  assert.match(judgeSprites(frame(READS, sunk)).join("; "), /ZxRgVoxRev is not on the ceiling/);
  const risen = BOXES.map((b, i) => (i === 0 ? [358, 223, 394, 281] : b));
  assert.match(judgeSprites(frame(READS, risen)).join("; "), /ZxRgQuadPlain is not on the floor/);
  assert.match(judgeSprites(frame(READS.slice(1), BOXES.slice(1)))[0], /7 sprites, not 8/);
});
