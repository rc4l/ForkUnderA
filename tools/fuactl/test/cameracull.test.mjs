// [Doruk-Aksoy] cameracull's map and its judge of what a camera's view derives.
import { test } from "node:test";
import assert from "node:assert/strict";
import { buildCameraCullWad, judgeCameraSweep, judgeFills, MOST_FILLS, HIDDEN_COLUMNS, SEEN_COLUMNS } from "../scenarios/cameracull.mjs";
import { readWad, parseUdmf } from "../src/udmf.mjs";

test("cameracull's map holds the camera, the columns it sees and the hall behind its wall", () => {
  const map = parseUdmf(readWad(buildCameraCullWad()).find((l) => l.name === "TEXTMAP").data.toString("latin1"));
  const things = map.things || map.thing;
  assert.ok(things.some((t) => t.type === 9001 && t.id === 5));
  assert.equal(things.filter((t) => t.type === 30 && t.x < 2304).length, SEEN_COLUMNS);
  assert.equal(things.filter((t) => t.type === 30 && t.x > 2368).length, HIDDEN_COLUMNS);
});

test("judgeCameraSweep passes the room's columns alone and fails the hall, an empty cone or no camera", () => {
  const said = (cone, derived) => `  last camera texture: ${cone} actors in its cone, ${derived} derived\n`;
  assert.equal(judgeCameraSweep("vk", said(380, 3)).failed, 0);
  assert.equal(judgeCameraSweep("vk", said(380, 380)).failed, 1);
  assert.equal(judgeCameraSweep("vk", said(380, 0)).failed, 1);
  assert.match(judgeCameraSweep("vk", said(3, 3)).line, /not behind its wall/);
  assert.equal(judgeCameraSweep("vk", undefined).failed, 1);
});

test("judgeFills passes a few fills or a device without the array, and fails an array filled over and over", () => {
  assert.equal(judgeFills("vk", ` | array built ${MOST_FILLS} times, 3 remap uploads`).failed, 0);
  assert.equal(judgeFills("vk", " | array built 124 times, 3 remap uploads").failed, 1);
  assert.equal(judgeFills("vk", "bindless off").failed, 0);
});
