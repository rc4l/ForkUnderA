import { test } from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { overTimeSteps, stepPausedTics, captureSteps, BUILD_TARGETS, PK3_TARGETS, repeatedCaptures, repeatNote, compile, TOOL_OUTPUT_LIMIT, buildThreads, msbuildWidth } from "../src/shot.mjs";
import { shotCommand } from "../src/capture.mjs";
import { tempDir } from "../src/tempdir.mjs";

// [Doruk-Aksoy] A build from an empty tree prints tens of megabytes, which spawnSync's 1 MB default cut off as a bare "build failed" while its compilers ran on.
test("a build may print far past spawnSync's default, and one Node stopped says why", () => {
  const root = tempDir("fuactl-compile-");
  try {
    let limit = 0;
    compile("cmake", root, "build-win", ["zdoom"], () => {}, "Release", (cm, args, opts) => { limit = opts.maxBuffer; return { status: 0, stdout: "Build succeeded.\n" }; });
    assert.ok(limit === TOOL_OUTPUT_LIMIT && limit >= 64 << 20, `output limit ${limit}`);
    assert.equal(fs.readFileSync(path.join(root, "build-win", "build.log"), "utf8"), "Build succeeded.\n");
    const stopped = () => ({ status: null, stdout: "  maprotation_compute.cpp\n", error: Object.assign(new Error("spawnSync cmake ENOBUFS"), { code: "ENOBUFS" }) });
    assert.throws(() => compile("cmake", root, "build-win", null, () => {}, "Release", stopped), /cmake --build build-win did not finish: ENOBUFS/);
    assert.equal(fs.readFileSync(path.join(root, "build-win", "build.log"), "utf8"), "  maprotation_compute.cpp\n", "the log keeps what it printed before it was stopped");
    assert.throws(() => compile("cmake", root, "build-win", null, () => {}, "Release", () => ({ status: 1, stdout: "x.cpp(1): error C2065: nope\n" })), /build failed/);
  } finally {
    fs.rmSync(root, { recursive: true, force: true });
  }
});

// [Doruk-Aksoy] A bare -m ran a project per CPU, each /MP as wide as the machine, and a coverage build took the machine past the 85% the desktop needs.
test("a build runs at most its thread budget of compilers, half the machine unless FUACTL_BUILD_THREADS says otherwise", () => {
  assert.equal(buildThreads({}, 32), 16);
  assert.equal(buildThreads({}, 1), 1);
  assert.equal(buildThreads({ FUACTL_BUILD_THREADS: "9" }, 32), 9);
  for (const bad of ["0", "-3", "2.5", "lots"]) assert.equal(buildThreads({ FUACTL_BUILD_THREADS: bad }, 32), 16, bad);
  assert.deepEqual(msbuildWidth(16), ["-m:2", "-p:CL_MPCount=8"]);
  assert.deepEqual(msbuildWidth(9), ["-m:2", "-p:CL_MPCount=4"]);
  assert.deepEqual(msbuildWidth(1), ["-m:1", "-p:CL_MPCount=1"]);
  let args = null;
  compile("cmake", tempDir("fuactl-width-"), "build-win", ["zdoom"], () => {}, "Release", (cm, a) => { args = a; return { status: 0, stdout: "" }; }, 6);
  assert.deepEqual(args.slice(args.indexOf("--") + 1), ["-m:2", "-p:CL_MPCount=3"]);
});

// [MGOOOOOO] A burst marks each capture equal to the one before, and a failed capture repeats nothing.
test("a burst finds the captures that repeat the one before", () => {
  const a = Buffer.from("frame a"), b = Buffer.from("frame b");
  assert.deepEqual(repeatedCaptures([a, b, Buffer.from("frame b"), b, a]), [2, 3]);
  assert.deepEqual(repeatedCaptures([a, null, null, a]), []);
  assert.deepEqual(repeatedCaptures([a]), []);
  assert.deepEqual(repeatedCaptures([]), []);
});

// [MGOOOOOO] The note names the causes seen so far, and the slow Vulkan HUD capture only for a Vulkan burst.
test("a burst's repeat note names the causes to rule out", () => {
  assert.equal(repeatNote([]), null);
  assert.match(repeatNote([1]), /^capture 1 repeats the one before byte for byte: a still scene does that, .*fua_render_in_background 0/);
  assert.match(repeatNote([1, 2]), /^captures 1, 2 repeat the one before byte for byte: /);
  assert.doesNotMatch(repeatNote([3]), /NOT RESPONDING|fuactl hang/);
});

// [Doruk-Aksoy] An over-time pair waits intervalMs with the sim running by default, and steps tics in a paused one when asked.
test("an over-time pair is timed by default and stepped when asked", () => {
  assert.deepEqual(overTimeSteps(), [{ name: "0" }, { name: "1", waitMs: 600 }]);
  assert.deepEqual(overTimeSteps({ intervalMs: 250 }), [{ name: "0" }, { name: "1", waitMs: 250 }]);
  assert.deepEqual(overTimeSteps({ intervalMs: 250, stepTics: 5 }), [{ name: "0" }, { name: "1", stepTics: 5 }]);
  assert.deepEqual(overTimeSteps({ stepTics: 0 }), [{ name: "0" }, { name: "1", waitMs: 600 }]);
});

// [Doruk-Aksoy] A step listens for the refreeze before asking for it, so an engine that steps at once cannot be missed, and returns only once it arrives.
test("stepping a paused sim listens for the refreeze before asking for the step", async () => {
  const calls = [];
  let release;
  const c = {
    waitEvent: (name, timeoutMs) => { calls.push(["wait", name, timeoutMs]); return new Promise((r) => { release = r; }); },
    rpc: async (cmd, args) => { calls.push(["rpc", cmd, args]); },
  };
  let done = false;
  const stepping = stepPausedTics(c, 5, 1234).then(() => { done = true; });
  await new Promise((r) => setImmediate(r));
  assert.deepEqual(calls, [["wait", "stepped", 1234], ["rpc", "sim.step", { tics: 5 }]]);
  assert.equal(done, false, "it waits for the stepped event");
  release();
  await stepping;
  assert.equal(done, true);
});

// [MGOOOOOO] A fake bridge whose tic moves only when a step's stepped event fires, so a read before the step lands sees the old tic.
test("steps reads each tic after its step lands, lets the action go before tic release, and captures nothing when told", async () => {
  let tic = 0, landed = 0, stepped = null;
  const sent = [], seen = [];
  const c = {
    onEvent: () => () => {},
    waitEvent: (name) => new Promise((r) => { stepped = r; }),
    rpc: async (cmd, args) => {
      if (cmd === "console.exec") sent.push(`${args.text}@${landed}`);
      if (cmd === "sim.tic") return { gametic: tic += 100 };
      if (cmd === "sim.step") setTimeout(() => { landed++; stepped(); }, 5);
      if (cmd === "player.camera") { seen.push(landed); return { z: 10 * landed, viewz: 10 * landed + 41 }; }
      return {};
    },
  };
  const out = await captureSteps(c, { tag: "jump", hold: "+jump", count: 3, release: 1, capture: false, settleTics: 1 });
  assert.deepEqual(seen, [1, 2, 3], "each read follows its own step");
  assert.deepEqual(out, [{ name: "jump_00", z: 10, viewz: 51, vk: null }, { name: "jump_01", z: 20, viewz: 61, vk: null },
    { name: "jump_02", z: 30, viewz: 71, vk: null }]);
  assert.deepEqual(sent, ["-jump@0", "+jump@0", "-jump@1", "-jump@3"], "released before the second tic, and again at the end");
});

test("a build compiles the engine, its data pk3s and the server registry", () => {
  for (const t of ["zdoom", ...PK3_TARGETS, "forkundera-server-registry"]) assert.ok(BUILD_TARGETS.includes(t), t);
  for (const t of ["brightmaps_pk3", "lights_pk3"]) assert.ok(PK3_TARGETS.includes(t), `${t}: the stock extras the engine autoloads from beside it`);
});

// [MGOOOOOO] In quotes the console reads \c as a colour code, so a client.png named with backslashes was never written.
test("a picture's path reaches the console with slashes alone", () => {
  assert.equal(shotCommand(["a dir", "client.png"].join(path.sep)), 'fua_diligent_shot "a dir/client.png"');
});

test("a frozen shot resumes the sim after its picture unless told to leave it paused", async () => {
  const { shotFrozen } = await import("../src/shot.mjs");
  const { encodePNG } = await import("../src/pngcore.mjs");
  const dir = tempDir("fua frozen-");
  const fake = (calls) => ({ onEvent: () => () => {}, rpc: async (m, a) => {
    calls.push(m);
    // [MGOOOOOO] The folder's name holds a space, which the console ends an argument at outside quotes.
    const shot = /^fua_diligent_shot "([^"]+)"$/.exec(m === "console.exec" ? a.text : "");
    if (shot) fs.writeFileSync(shot[1], encodePNG(4, 4, Buffer.alloc(48, 90)));
    return {};
  } });
  const resumed = [], held = [];
  assert.ok((await shotFrozen(fake(resumed), "r", { outDir: dir })).vk);
  assert.ok((await shotFrozen(fake(held), "h", { outDir: dir, resume: false })).vk);
  assert.equal(resumed.at(-1), "sim.resume");
  assert.ok(!held.includes("sim.resume"));
});
