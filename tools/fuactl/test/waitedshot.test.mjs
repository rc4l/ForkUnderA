import { test } from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { buildWaitedShotWad, waitedLine, shotCommand, readShot, judgeShots, OTHERS, SHOTS, SIDES, CONFIGS } from "../scenarios/waitedshot.mjs";
import { parseSeamReport } from "../src/seams.mjs";
import { encodePNG } from "../src/pngcore.mjs";

const CLEAN = parseSeamReport("render/scene  main  80 entries  0 violations\n0 violations; 0 locks taken while holding another\n");
const DIRTY = parseSeamReport("render/scene  main  80 entries  2 violations\n2 violations, the first in render/scene on the game thread in DrawSceneOnce:1391; 0 locks taken while holding another\n"
  + "  violated render/scene in DrawSceneOnce:1391 by the game thread, a tic running, main thread drawing: 2\n");
const SHOT = (n, sum = n) => ({ file: `C:/t/${n}.png`, valid: true, sum });
const RUN = {
  crashed: false, shots: [SHOT(1), SHOT(2)], seams: CLEAN, others: OTHERS,
  out: "wrote C:/t/1.png (4x4)\nwrote C:/t/2.png (4x4)\nSW1GARG: 64x128, alpha 0 in 0.0%\nslots 9, batches 6\nDiligent: 5 frames, GPU n/a (no timestamp queries)\nDiligent scale probe: 12 tris/copy\ntexture cache and every binding dropped; they rebuild next frame\nuploaded 24 verts\n",
};

test("each command in the line waits first, and a shot's path is quoted", () => {
  assert.equal(waitedLine([shotCommand("C:/t/a.png"), "fua_diligent_bench 5"], 5), 'wait 5; fua_diligent_shot "C:/t/a.png"; wait 5; fua_diligent_bench 5');
});

test("a clean run has no fault", () => assert.deepEqual(judgeShots(RUN), []));

test("a crash is the one fault named", () => assert.deepEqual(judgeShots({ ...RUN, crashed: true, shots: [] }), ["the engine crashed"]));

test("a missing picture, a missing report and a doubled one each fail", () => {
  assert.deepEqual(judgeShots({ ...RUN, shots: [{ ...SHOT(1), valid: false }, SHOT(2)] }), ["1.png is not a whole picture"]);
  assert.deepEqual(judgeShots({ ...RUN, out: RUN.out.replace("wrote C:/t/2.png (4x4)\n", "") }), ["2.png was reported 0 times"]);
  assert.deepEqual(judgeShots({ ...RUN, out: `${RUN.out}wrote C:/t/2.png (4x4)\n` }), ["2.png was reported 2 times"]);
});

test("shots of a turning player that are all alike fail", () => {
  assert.match(judgeShots({ ...RUN, shots: [SHOT(1, 7), SHOT(2, 7)] })[0], /same picture/);
});

test("another command that prints nothing, or refuses, fails", () => {
  assert.deepEqual(judgeShots({ ...RUN, out: RUN.out.replace("uploaded 24 verts", "") }), ["fua_diligent_scene reported nothing"]);
  assert.deepEqual(judgeShots({ ...RUN, out: `${RUN.out}FAILED: not in a level\n` }), ['a command printed "FAILED: not in a level"']);
});

test("a renderer or archive seam entered by the game thread fails, another feature's does not", () => {
  assert.match(judgeShots({ ...RUN, seams: DIRTY })[0], /ran off the main thread: render\/scene in DrawSceneOnce:1391 by the game thread/);
  assert.deepEqual(judgeShots({ ...RUN, seams: { ...CLEAN, sites: ["sound/channels in X:1 by the main thread"] } }), []);
  assert.match(judgeShots({ ...RUN, seams: { ...CLEAN, sites: ["wad/read in X:1 by the game thread"] } })[0], /ran off the main thread: wad\/read/);
  assert.deepEqual(judgeShots({ ...RUN, seams: parseSeamReport("") }), ["fua_seams listed nothing"]);
});

test("a shot is read as a picture only when whole", () => {
  const dir = fs.mkdtempSync(path.join(os.tmpdir(), "fua-waitedshot-test-"));
  try {
    const file = path.join(dir, "a.png");
    assert.equal(readShot(file).valid, false);
    fs.writeFileSync(file, encodePNG(4, 4, Buffer.alloc(48, 90)));
    const a = readShot(file);
    assert.equal(a.valid, true);
    fs.writeFileSync(file, encodePNG(4, 4, Buffer.alloc(48, 91)));
    assert.notEqual(readShot(file).sum, a.sum);
  } finally { fs.rmSync(dir, { recursive: true, force: true }); }
});

test("it runs threaded, inline and on a client, twenty shots each", () => {
  assert.ok(buildWaitedShotWad().includes("TEXTMAP"));
  assert.equal(SHOTS, 20);
  assert.deepEqual(SIDES.map((s) => s.name), ["vk", "inline"]);
  assert.equal(SIDES[1].cvars.fua_gamethread, 0);
  assert.ok(CONFIGS.length > 0);
});
