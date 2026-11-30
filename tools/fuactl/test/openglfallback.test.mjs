import { test } from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { CASES, DRAWN_COLOURS, frameColours, judgeFallback } from "../scenarios/openglfallback.mjs";
import { writeInstanceIni } from "../src/launch.mjs";

// [Doruk-Aksoy] The probe runs before any +set, so a pretended version reaches the engine through its ini.
test("a launch's start cvars are written into its ini's global settings, after the video mode", () => {
  const ini = path.join(fs.mkdtempSync(path.join(os.tmpdir(), "fuactl-ini-")), "fua-bridge.ini");
  writeInstanceIni(ini, { width: 640, height: 400, startCvars: { fua_dev_opengl_version: "4.1" } });
  assert.equal(fs.readFileSync(ini, "utf8"), "[GlobalSettings]\nvid_defwidth=640\nvid_defheight=400\nfullscreen=false\nfua_dev_opengl_version=4.1\n");
  writeInstanceIni(ini, { width: 640, height: 400 });
  assert.doesNotMatch(fs.readFileSync(ini, "utf8"), /fua_dev/);
  fs.rmSync(path.dirname(ini), { recursive: true, force: true });
});

const [gl41, gl43, own] = CASES;
const SAID = "OpenGL could not start (OpenGL 4.1 is below the 4.3 the backend's storage buffers need on NVIDIA GeForce RTX 2070 SUPER/PCIe/SSE2); drawing with GL (Legacy) instead.\n";

test("a pretended 4.1 must fall back to GL (Legacy), say why and draw; 4.3 and the driver's own stay on OpenGL", () => {
  assert.deepEqual(CASES.map((c) => [c.name, c.version, c.want]), [["gl41", "4.1", "gl"], ["gl43", "4.3", "opengl"], ["own", "", "opengl"]]);
  assert.deepEqual(judgeFallback(gl41, { mode: "gl", log: SAID, colours: 200 }), []);
  assert.deepEqual(judgeFallback(gl43, { mode: "opengl", log: "", colours: null }), []);
  assert.deepEqual(judgeFallback(own, { mode: "opengl", log: "", colours: null }), []);
});

// [Doruk-Aksoy] The fallback had never run: each way it can go wrong names itself.
test("a launch that stayed on OpenGL, kept quiet, drew nothing or fell back unasked fails, saying which", () => {
  assert.deepEqual(judgeFallback(gl41, { mode: "opengl", log: "", colours: null }), ["it draws with opengl, not gl", "its log never says why OpenGL could not start"]);
  assert.deepEqual(judgeFallback(gl41, { mode: "gl", log: SAID, colours: 3 }), [`GL (Legacy)'s frame holds 3 colours, not a drawn level`]);
  assert.deepEqual(judgeFallback(gl43, { mode: "gl", log: SAID.replace("4.1", "4.3"), colours: null }), ["it draws with gl, not opengl", `its log says OpenGL could not start: ${SAID.replace("4.1", "4.3").trim()}`]);
  assert.deepEqual(judgeFallback(own, { mode: null, log: "", colours: null }), ["it draws with no renderer, not opengl"]);
});

test("a frame's colours are counted on every fourth pixel, so a blank one holds one", () => {
  const img = (fill) => { const data = Buffer.alloc(8 * 8 * 3); for (let i = 0; i < 64; i++) fill(data, i); return { w: 8, h: 8, channels: 3, colorType: 2, data }; };
  assert.equal(frameColours(img(() => {})), 1);
  // [Doruk-Aksoy] Every pixel its own colour, of which the four sampled (0,0) (4,0) (0,4) (4,4) count.
  assert.equal(frameColours(img((d, i) => { d[i * 3] = i; })), 4);
  assert.ok(DRAWN_COLOURS > 4);
});
