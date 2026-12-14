import { test } from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { CASES, DRAWN_COLOURS, builtApisOf, casesFor, frameColours, judgeFallback, judgeFatal } from "../scenarios/devicefallback.mjs";
import { writeInstanceIni } from "../src/launch.mjs";

// [Doruk-Aksoy] The probe runs before any +set, so a pretended version reaches the engine through its ini.
test("a launch's start cvars are written into its ini's global settings after the video mode, its sections after them", () => {
  const ini = path.join(fs.mkdtempSync(path.join(os.tmpdir(), "fuactl-ini-")), "fua-bridge.ini");
  writeInstanceIni(ini, { width: 640, height: 400, startCvars: { fua_dev_opengl_version: "4.1" } });
  assert.equal(fs.readFileSync(ini, "utf8"), "[GlobalSettings]\nvid_defwidth=640\nvid_defheight=400\nfullscreen=false\nfua_dev_opengl_version=4.1\n");
  writeInstanceIni(ini, { width: 640, height: 400 });
  assert.doesNotMatch(fs.readFileSync(ini, "utf8"), /fua_dev/);
  writeInstanceIni(ini, { width: 640, height: 400, iniSections: { "Doom.LocalServerInfo": { sv_autocompat: false }, LastRun: { "Version-fua": 6 } } });
  assert.equal(fs.readFileSync(ini, "utf8"), "[GlobalSettings]\nvid_defwidth=640\nvid_defheight=400\nfullscreen=false\n[Doom.LocalServerInfo]\nsv_autocompat=false\n[LastRun]\nVersion-fua=6\n");
  fs.rmSync(path.dirname(ini), { recursive: true, force: true });
});

const [vulkanFails, gl41, gl43, own, neither] = CASES;
const GPU = "NVIDIA GeForce RTX 2070 SUPER/PCIe/SSE2";
const pretends = (name) => `${name} could not start (fua_dev_fail_apis pretends no ${name} device can be made)`;
const GL_FAILS = `OpenGL could not start (OpenGL 4.1 is below the 4.3 the backend's storage buffers need on ${GPU})`;
const VK_SAID = `${pretends("Vulkan")}; drawing with OpenGL instead.\n`;
const GL_SAID = `${GL_FAILS}; drawing with Vulkan instead.\n`;
const FATAL = `No renderer could start: ${pretends("Vulkan")}; ${GL_FAILS}.`;

test("each API falls to the other, saying why; 4.3 and the driver's own stay on OpenGL; neither starting is fatal", () => {
  assert.deepEqual(CASES.map((c) => [c.name, c.api, c.want]), [["vulkanfails", "vulkan", "opengl"], ["gl41", "opengl", "vulkan"], ["gl43", "opengl", "opengl"], ["own", "opengl", "opengl"], ["none", "vulkan", null]]);
  assert.deepEqual(vulkanFails.startCvars, { fua_dev_fail_apis: "vulkan" });
  assert.deepEqual(neither.startCvars, { fua_dev_fail_apis: "vulkan", fua_dev_opengl_version: "4.1" });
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
  assert.deepEqual(judgeFatal(neither, "No renderer could start: Vulkan could not start (x)."), ["its fatal error does not name every API's failure: No renderer could start: Vulkan could not start (x)."]);
});

// [Doruk-Aksoy] A Direct3D build walks on past OpenGL through Direct3D 12 and 11, falls from 11 back to Vulkan, and its fatal error names all four.
test("a Direct3D build's cases fall through Direct3D 12 and 11, back from 11 to Vulkan, and name all four when none starts", () => {
  const cases = casesFor(["vulkan", "opengl", "d3d12", "d3d11"]);
  assert.deepEqual(cases.map((c) => [c.name, c.api, c.want]), [
    ["vulkanfails", "vulkan", "opengl"], ["gl41", "opengl", "vulkan"], ["gl43", "opengl", "opengl"], ["own", "opengl", "opengl"],
    ["tod3d12", "vulkan", "d3d12"], ["d3d12own", "d3d12", "d3d12"], ["tod3d11", "vulkan", "d3d11"], ["d3d11fails", "d3d11", "vulkan"], ["d3d11own", "d3d11", "d3d11"], ["none", "vulkan", null]]);
  const byName = Object.fromEntries(cases.map((c) => [c.name, c]));
  assert.deepEqual(byName.tod3d11.startCvars, { fua_dev_fail_apis: "vulkan,d3d12", fua_dev_opengl_version: "4.1" });
  assert.deepEqual(byName.none.startCvars, { fua_dev_fail_apis: "vulkan,d3d12,d3d11", fua_dev_opengl_version: "4.1" });
  const said = `${pretends("Vulkan")}; ${GL_FAILS}; ${pretends("Direct3D 12")}; drawing with Direct3D 11 instead.\n`;
  assert.deepEqual(judgeFallback(byName.tod3d11, { mode: "d3d11", log: said, colours: 200 }), []);
  assert.deepEqual(judgeFallback(byName.d3d11fails, { mode: "vulkan", log: `${pretends("Direct3D 11")}; drawing with Vulkan instead.\n`, colours: 200 }), []);
  assert.deepEqual(judgeFallback(byName.d3d12own, { mode: "d3d12", log: "", colours: null }), []);
  assert.deepEqual(judgeFatal(byName.none, `No renderer could start: ${pretends("Vulkan")}; ${GL_FAILS}; ${pretends("Direct3D 12")}; ${pretends("Direct3D 11")}.`), []);
  assert.equal(judgeFatal(byName.none, FATAL).length, 1);
  // [Doruk-Aksoy] A build with Direct3D 11 alone skips 12 on the way.
  assert.deepEqual(casesFor(["vulkan", "opengl", "d3d11"]).find((c) => c.name === "tod3d11").startCvars, { fua_dev_fail_apis: "vulkan", fua_dev_opengl_version: "4.1" });
});

test("dumprenderer's list names the build's APIs, and a build without it has Vulkan and OpenGL", () => {
  assert.deepEqual(builtApisOf("renderer=vulkan\nbackend_api=Vulkan\nbackend_apis_built=vulkan,opengl,d3d12,d3d11\n"), ["vulkan", "opengl", "d3d12", "d3d11"]);
  assert.deepEqual(builtApisOf("renderer=vulkan\n"), ["vulkan", "opengl"]);
});

test("a frame's colours are counted on every fourth pixel, so a blank one holds one", () => {
  const img = (fill) => { const data = Buffer.alloc(8 * 8 * 3); for (let i = 0; i < 64; i++) fill(data, i); return { w: 8, h: 8, channels: 3, colorType: 2, data }; };
  assert.equal(frameColours(img(() => {})), 1);
  // [Doruk-Aksoy] Every pixel its own colour, of which the four sampled (0,0) (4,0) (0,4) (4,4) count.
  assert.equal(frameColours(img((d, i) => { d[i * 3] = i; })), 4);
  assert.ok(DRAWN_COLOURS > 4);
});
