// [Doruk-Aksoy] camerablends' map and its judge of the camera pass's translucent draws.
import { test } from "node:test";
import assert from "node:assert/strict";
import { buildCameraBlendsWad, judgeCameraBlends } from "../scenarios/camerablends.mjs";
import { readWad, parseUdmf } from "../src/udmf.mjs";

test("camerablends' map has half-alpha panes, the picture on a tagged wall, a camera spot and its texture", () => {
  const wad = readWad(buildCameraBlendsWad());
  const map = parseUdmf(wad.find((l) => l.name === "TEXTMAP").data.toString("latin1"));
  const things = map.things || map.thing, lines = map.linedefs || map.linedef, sides = map.sidedefs || map.sidedef;
  assert.equal(lines.filter((l) => l.alpha === 0.5).length, 8);
  const screen = lines.find((l) => l.id === 2);
  assert.ok(screen);
  assert.equal(sides[screen.sidefront].texturemiddle, "BLNDCAM");
  assert.ok(things.some((t) => t.id === 5));
  assert.match(wad.find((l) => l.name === "ANIMDEFS").data.toString("latin1"), /cameratexture BLNDCAM/);
  assert.ok(wad.some((l) => l.name === "BEHAVIOR"));
});

test("judgeCameraBlends passes an equal count and fails a rise, a missing count, no panes or no camera pass", () => {
  assert.equal(judgeCameraBlends("vk", { withCamera: 16, withoutCamera: 16, cameraDrawn: true }).failed, 0);
  const rose = judgeCameraBlends("vk", { withCamera: 24, withoutCamera: 16, cameraDrawn: true });
  assert.equal(rose.failed, 1);
  assert.match(rose.line, /8 translucent draws/);
  assert.equal(judgeCameraBlends("vk", { withCamera: null, withoutCamera: 16, cameraDrawn: true }).failed, 1);
  assert.equal(judgeCameraBlends("vk", { withCamera: 0, withoutCamera: 0, cameraDrawn: true }).failed, 1);
  assert.match(judgeCameraBlends("vk", { withCamera: 16, withoutCamera: 16, cameraDrawn: false }).line, /no camera pass/);
});
