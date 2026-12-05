import { test } from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { CASES, DRAWN_COLOURS, frameColours, judgeFallback, judgeFatal } from "../scenarios/devicefallback.mjs";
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

const [vulkanFails, gl41, gl43, own, neither] = CASES;
const GPU = "NVIDIA GeForce RTX 2070 SUPER/PCIe/SSE2";
const VK_SAID = "Vulkan could not start (fua_dev_vulkan_fail pretends no Vulkan device can be made); drawing with OpenGL instead.\n";
const GL_SAID = `OpenGL could not start (OpenGL 4.1 is below the 4.3 the backend's storage buffers need on ${GPU}); drawing with Vulkan instead.\n`;
const FATAL = `No renderer could start: Vulkan could not start (fua_dev_vulkan_fail pretends no Vulkan device can be made); OpenGL could not start (OpenGL 4.1 is below the 4.3 the backend's storage buffers need on ${GPU}).`;

test("each API falls to the other, saying why; 4.3 and the driver's own stay on OpenGL; neither starting is fatal", () => {
  assert.deepEqual(CASES.map((c) => [c.name, c.api, c.want]), [["vulkanfails", "vulkan", "opengl"], ["gl41", "opengl", "vulkan"], ["gl43", "opengl", "opengl"], ["own", "opengl", "opengl"], ["neither", "vulkan", null]]);
  assert.deepEqual(judgeFallback(vulkanFails, { mode: "opengl", log: VK_SAID, colours: 200 }), []);
  assert.deepEqual(judgeFallback(gl41, { mode: "vulkan", log: GL_SAID, colours: 200 }), []);
  assert.deepEqual(judgeFallback(gl43, { mode: "opengl", log: "", colours: null }), []);
  assert.deepEqual(judgeFallback(own, { mode: "opengl", log: "", colours: null }), []);
  assert.deepEqual(judgeFatal(neither, FATAL), []);
});

// [Doruk-Aksoy] Each way the fallback can go wrong names itself.
test("a launch that stayed put, kept quiet, drew nothing, fell back unasked or died quietly fails, saying which", () => {
  assert.deepEqual(judgeFallback(vulkanFails, { mode: "vulkan", log: "", colours: null }), ["it draws with vulkan, not opengl", "its log never says why its first API could not start"]);
  assert.deepEqual(judgeFallback(gl41, { mode: "vulkan", log: GL_SAID, colours: 3 }), ["its frame holds 3 colours, not a drawn level"]);
  assert.deepEqual(judgeFallback(gl43, { mode: "vulkan", log: GL_SAID, colours: null }), ["it draws with vulkan, not opengl", `its log says a device could not start: ${GL_SAID.trim()}`]);
  assert.deepEqual(judgeFallback(own, { mode: null, log: "", colours: null }), ["it draws with no renderer, not opengl"]);
  assert.deepEqual(judgeFatal(neither, null), ["it never stopped with a fatal error"]);
  assert.deepEqual(judgeFatal(neither, "No renderer could start: Vulkan could not start (x)."), ["its fatal error does not name both failures: No renderer could start: Vulkan could not start (x)."]);
});

test("a frame's colours are counted on every fourth pixel, so a blank one holds one", () => {
  const img = (fill) => { const data = Buffer.alloc(8 * 8 * 3); for (let i = 0; i < 64; i++) fill(data, i); return { w: 8, h: 8, channels: 3, colorType: 2, data }; };
  assert.equal(frameColours(img(() => {})), 1);
  // [Doruk-Aksoy] Every pixel its own colour, of which the four sampled (0,0) (4,0) (0,4) (4,4) count.
  assert.equal(frameColours(img((d, i) => { d[i * 3] = i; })), 4);
  assert.ok(DRAWN_COLOURS > 4);
});
