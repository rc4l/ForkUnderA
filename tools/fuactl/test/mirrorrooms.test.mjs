// [Doruk-Aksoy] mirrorrooms' map and its judge of a frame's mirror passes and pictures.
import { test } from "node:test";
import assert from "node:assert/strict";
import { buildMirrorRoomsWad, judgeMirrorRooms, mirrorPictureBytes, HIDDEN_ROOMS, RECURSIONS, SIZE, EYE_Y } from "../scenarios/mirrorrooms.mjs";
import { readWad, parseUdmf } from "../src/udmf.mjs";

test("mirrorrooms' map has two mirrors a room, every room closed and the player in the middle one", () => {
  const map = parseUdmf(readWad(buildMirrorRoomsWad()).find((l) => l.name === "TEXTMAP").data.toString("latin1"));
  const lines = map.linedefs || map.linedef, sectors = map.sectors || map.sector, things = map.things || map.thing;
  assert.equal(sectors.length, HIDDEN_ROOMS + 1);
  assert.equal(lines.filter((l) => l.special === 182).length, 2 * (HIDDEN_ROOMS + 1));
  assert.ok(lines.every((l) => l.sideback === undefined || l.sideback === -1));
  assert.equal(things.find((t) => t.type === 1).y, EYE_Y);
});

test("judgeMirrorRooms passes a pass and a picture a reflection and fails more, fewer or none read", () => {
  const picture = SIZE[0] * SIZE[1] * 8;
  assert.equal(judgeMirrorRooms("vk", { passes: RECURSIONS, pictureBytes: RECURSIONS * picture }).failed, 0);
  assert.match(judgeMirrorRooms("vk", { passes: 60, pictureBytes: RECURSIONS * picture }).line, /^FAIL vk: 60 mirror passes.*more than/);
  assert.equal(judgeMirrorRooms("vk", { passes: RECURSIONS, pictureBytes: (RECURSIONS + 1) * picture }).failed, 1);
  assert.match(judgeMirrorRooms("vk", { passes: 1, pictureBytes: picture }).line, /fewer than/);
  assert.equal(judgeMirrorRooms("vk", { passes: null, pictureBytes: picture }).failed, 1);
  assert.equal(judgeMirrorRooms("vk", { passes: RECURSIONS, pictureBytes: null }).failed, 1);
});

test("mirrorPictureBytes sums the mirror pictures' textures alone", () => {
  const row = (name, last) => ({ name: `gpu/mem/tag/${name}`, last });
  assert.equal(mirrorPictureBytes(JSON.stringify([row("fua mirror picture colour", 5), row("fua mirror picture depth", 3), row("fua mirror depth", 9)])), 8);
  assert.equal(mirrorPictureBytes(JSON.stringify([row("fua mirror depth", 9)])), null);
});
