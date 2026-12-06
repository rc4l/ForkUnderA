import { test } from "node:test";
import assert from "node:assert/strict";
import { scaled, timeoutScale } from "../src/timeouts.mjs";

test("timeouts stretch by FUACTL_TIMEOUT_SCALE and never shrink", () => {
  assert.equal(timeoutScale({}), 1);
  assert.equal(timeoutScale({ FUACTL_TIMEOUT_SCALE: "20" }), 20);
  assert.equal(timeoutScale({ FUACTL_TIMEOUT_SCALE: "0.5" }), 1);
  assert.equal(timeoutScale({ FUACTL_TIMEOUT_SCALE: "fast" }), 1);
  assert.equal(scaled(8000, { FUACTL_TIMEOUT_SCALE: "2.5" }), 20000);
  assert.equal(scaled(8000, {}), 8000);
});

// [Doruk-Aksoy] hwshadernames and hwmaterials timed out at 8 s under fua_dg_spirv_optimize 1 on a busy machine, the optimizer compiling every shader about 6 times slower.
test("a slow cvar stretches an engine's waits, and only at the value that is slow", async () => {
  const { slowCvarScale, slowCvarsSet, SLOW_CVARS } = await import("../src/timeouts.mjs");
  assert.equal(SLOW_CVARS.fua_dg_spirv_optimize[1], 4);
  assert.equal(slowCvarScale({ fua_dg_spirv_optimize: 1 }), 4);
  assert.equal(slowCvarScale({ fua_dg_spirv_optimize: " 1" }), 4);
  assert.equal(slowCvarScale({ fua_dg_spirv_optimize: 0 }), 1);
  assert.equal(slowCvarScale({ fua_dg_spirv_optimize: -1 }), 1);
  assert.equal(slowCvarScale({ snd_sfxvolume: 0 }), 1);
  assert.equal(slowCvarScale(undefined), 1);
  assert.equal(slowCvarScale({ a: 1, b: 2 }, { a: { 1: 3 }, b: { 2: 5 } }), 5);
});

test("a console line's slow cvar sets are read, in every form a scenario writes them", async () => {
  const { slowCvarsSet } = await import("../src/timeouts.mjs");
  assert.deepEqual(slowCvarsSet("fua_dg_spirv_optimize 1"), { fua_dg_spirv_optimize: "1" });
  assert.deepEqual(slowCvarsSet("set fua_dg_spirv_optimize \"0\""), { fua_dg_spirv_optimize: "0" });
  assert.deepEqual(slowCvarsSet("r_drawplayersprites 0; seta fua_dg_spirv_optimize 1\nmap MAP01"), { fua_dg_spirv_optimize: "1" });
  assert.deepEqual(slowCvarsSet("fua_dg_spirv_optimize"), {});
  assert.deepEqual(slowCvarsSet("map MAP01"), {});
  assert.deepEqual(slowCvarsSet(""), {});
  assert.deepEqual(slowCvarsSet(undefined), {});
});

test("a level load beside other scenarios waits twice as long, through every await, and alone as usual", async () => {
  const { levelLoadScale, runBeside, BESIDE_LOAD_SCALE } = await import("../src/timeouts.mjs");
  assert.equal(BESIDE_LOAD_SCALE, 2);
  assert.equal(levelLoadScale(), 1);
  const inside = await runBeside(async () => { await new Promise((r) => setTimeout(r, 1)); return levelLoadScale(); });
  assert.equal(inside, 2);
  assert.equal(levelLoadScale(), 1);
});
