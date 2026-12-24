import { test } from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { fileURLToPath } from "node:url";
import { viewpoint, SANDBOX, HOLD_TICS, ticOf, sleep, SLOW_COMMAND, launchModeOf, echoedCvar, RENDERER_PROBE, waitInLevel, GS_INTERMISSION, listen, exec } from "../src/capture.mjs";
import { send } from "../src/capture.mjs";

const here = path.dirname(fileURLToPath(import.meta.url));
// This tool's own directory -- NOT tools/, which holds unrelated CI tripwires that drive nothing.
const fuactlDir = path.resolve(here, "..");

test("the viewing camera stands back ALONG the firing direction and looks down at the target", () => {
  // Facing east (yaw 0): the camera must end up west of the target, above it, pitched down.
  const v = viewpoint({ x: 100, y: 0, z: 50 }, 0, { back: 100, up: 100 });

  assert.ok(Math.abs(v.x - 0) < 1e-6, "camera should be back along -x");
  assert.ok(Math.abs(v.y - 0) < 1e-6);
  assert.equal(v.z, 150);
  assert.ok(v.pitch > 0, "positive pitch looks DOWN; a negative one photographs the ceiling");
  assert.ok(Math.abs(v.pitch - 45) < 1e-6);
});

test("closing in keeps the angle and only shortens the distance", () => {
  // The retry when a camera lands inside a wall must not swing the view somewhere else, or the
  // retry frames a different thing than the shot it is standing in for.
  const full = viewpoint({ x: 0, y: 0, z: 0 }, 37, { back: 200, up: 100, frac: 1 });
  const near = viewpoint({ x: 0, y: 0, z: 0 }, 37, { back: 200, up: 100, frac: 0.4 });

  assert.ok(Math.abs(full.pitch - near.pitch) < 1e-9, "pitch must not change when closing in");
  assert.equal(near.yaw, full.yaw);
  const dist = (v) => Math.hypot(v.x, v.y, v.z);
  assert.ok(dist(near) < dist(full));
});

test("the sandbox holds still, aims freely, and does not set freelook to the bit that disables it", () => {
  // [rc4l] sv_freelook is a MASK cvar over DF_NO_FREELOOK|DF_YES_FREELOOK. `sv_freelook 1` sets the
  // NO bit -- the engine then centres the view every tic, pitch is silently discarded, and every
  // shot aimed at a floor or ceiling join is fired level. This asserts the value, not the intent.
  assert.ok(SANDBOX.includes("sv_freelook 2"), "2 is the YES bit");
  assert.ok(!SANDBOX.includes("sv_freelook 1"), "1 is the NO bit and turns freelook OFF");
  assert.ok(SANDBOX.includes("sv_nofreelook 0"));
  assert.ok(SANDBOX.includes("sv_nofreeaim 0"), "projectiles must follow the crosshair");

  for (const stiller of ["god", "notarget", "kill monsters"]) {
    assert.ok(SANDBOX.includes(stiller), `${stiller} keeps the camera where it was put`);
  }
});

test("the BFG is held long enough to actually fire", () => {
  // It winds up for about a second before the ball leaves. Releasing on the next tic, as a rocket
  // does, produces a capture of a wall the shot never reached and a report that the weapon is broken.
  assert.ok(HOLD_TICS("BFG9000") > 35);
  assert.ok(HOLD_TICS("RocketLauncher") < 35);
});

test("there is exactly one way to drive the engine, and it is this CLI", () => {
  // [rc4l] The harness against re-inventing all of the above.
  //
  // These checks used to live in eight hand-written shell scripts beside this file, plus a fresh
  // one improvised whenever a check needed a shape the eight did not have. Each improvisation
  // repeated the same mistakes -- level not reset, monsters left on, a camera forced inside a wall,
  // a stale log tailed for a result -- because a script in a scratch directory has no tests and no
  // second reader. A capability that is missing belongs in capture.mjs with a subcommand over it.
  //
  // So: no scripts in the tool directory. If this fails, the fix is to port the script's job into a
  // subcommand and delete it, not to widen the list.
  const strays = fs.readdirSync(fuactlDir).filter((f) => f.endsWith(".sh"));
  assert.deepEqual(strays, [], `drive the engine through fuactl, not: ${strays.join(", ")}`);
});

test("the tic counter is read from gametic, and a missing one is an error not a NaN", () => {
  // [rc4l] This field name was guessed, and a guess that misses produces NaN rather than a failure:
  // the wait then never advanced and every capture died with an unexplained 30-second timeout.
  // leveltime is the wrong one regardless -- it restarts at zero on a map change, so a wait spanning
  // one sits forever watching a counter that went backwards.
  assert.equal(ticOf({ gametic: 3088, leveltime: 714, inlevel: true }), 3088);
  assert.throws(() => ticOf({ leveltime: 714 }), /gametic/);
  assert.throws(() => ticOf(null), /gametic/);
});

test("sleep waits about as long as it is asked, and a slow command waits longer than a quick one", async () => {
  const started = Date.now();
  await sleep(20);
  assert.ok(Date.now() - started >= 15);
  assert.ok(SLOW_COMMAND.quietMs > 220 && SLOW_COMMAND.maxMs > 4000);
});

// [rc4l] An engine that answers each console line with what `answer` gives, counting the lines asked.
function answering(answer) {
  let handler = null, asked = 0;
  return {
    asked: () => asked,
    onEvent(h) { handler = h; return () => { handler = null; }; },
    async rpc(_method, { text }) { asked++; if (handler) handler("out", { text: answer(text) }); return {}; },
  };
}

const REPORT = (renderer, api) => `MCP_RENDERER\nrenderer=${renderer}\nbackend_api=${api}\n"vid_backend" is "1"\n`;

// [MGOOOOOO] An engine whose answer comes late, after a slow frame, as on a loaded machine.
function answeringLate(answer, lateMs) {
  let handler = null;
  return {
    onEvent(h) { handler = h; return () => { handler = null; }; },
    async rpc(_method, { text }) { setTimeout(() => handler && handler("out", { text: answer(text) }), lateMs); return {}; },
  };
}

test("a known answer is waited for past the quiet window, and a quiet window alone gives up on a late one", async () => {
  const late = () => answeringLate(() => "God mode off.\n", 300);
  assert.equal(await exec(late(), "god", { quietMs: 120 }), "", "the quiet window closes before a late answer");
  assert.equal(await exec(late(), "god", { quietMs: 120, until: /God mode/ }), "God mode off.\n");
  const started = Date.now();
  assert.equal(await exec(answeringLate(() => "", 0), "god", { quietMs: 120, until: /God mode/, maxMs: 200 }), "");
  assert.ok(Date.now() - started >= 200, "an answer that never comes is waited for until maxMs");
});

// [Kaori-Chani] A console that prints every 10 ms, as a server draining its stats report does.
function chatty() {
  const sent = [];
  let handler = null;
  const timer = setInterval(() => handler && handler("out", { text: "[snap] line\n" }), 10);
  return { sent, stop: () => clearInterval(timer),
    onEvent(h) { handler = h; return () => { handler = null; }; },
    async rpc(_method, { text }) { sent.push(text); return {}; } };
}

test("a sent command returns at once, where exec on a busy console waits its maxMs", async () => {
  const c = chatty();
  try {
    let started = Date.now();
    await send(c, "puke 1");
    assert.ok(Date.now() - started < 100, "send returns at once");
    started = Date.now();
    await exec(c, "puke 2", { quietMs: 100, maxMs: 400 });
    assert.ok(Date.now() - started >= 400, "exec never finds its quiet window");
    assert.deepEqual(c.sent, ["puke 1", "puke 2"]);
  } finally { c.stop(); }
});

test("a launch's mode is read from dumprenderer: the backend's API names it, and a launch that named none has no mode", () => {
  assert.equal(launchModeOf(REPORT("vulkan", "Vulkan")), "vulkan");
  assert.equal(launchModeOf(REPORT("vulkan", "WebGPU")), "webgpu");
  assert.equal(launchModeOf(REPORT("vulkan", "OpenGL")), "opengl");
  assert.equal(launchModeOf(REPORT("vulkan", "Direct3D 12")), "d3d12");
  assert.equal(launchModeOf(REPORT("vulkan", "Direct3D 11")), "d3d11");
  assert.equal(launchModeOf(REPORT("vulkan", "Metal")), "vulkan", "an API play.mjs has no mode for reads as the backend's own");
  assert.equal(launchModeOf(REPORT("software", "Vulkan")), null);
  assert.equal(launchModeOf("Unknown command"), null);
  assert.equal(echoedCvar(REPORT("vulkan", "Vulkan"), "vid_backend"), "1");
  assert.equal(echoedCvar("", "vid_backend"), null);
  assert.equal(RENDERER_PROBE, "dumprenderer");
});

// [rc4l] A bridge that reports each sim.tic in turn, the last one for good, and keeps every console line it is sent.
function ticking(states) {
  const sent = [];
  return { sent, onEvent: () => () => {}, rpc: async (cmd, args) => {
    if (cmd === "console.exec") { sent.push(args.text); return {}; }
    return states.length > 1 ? states.shift() : states[0];
  } };
}

// [rc4l] fuactl travel sat at the single-player tally until it timed out, since nothing pressed a key there.
test("waiting for a level presses use through an intermission only when asked, and gives up on time", async () => {
  const through = ticking([{ gamestate: GS_INTERMISSION }, { gamestate: GS_INTERMISSION }, { gamestate: 0, inlevel: true }]);
  assert.deepEqual(await waitInLevel(through, 5000, { pressThrough: true, pollMs: 1 }), { gamestate: 0, inlevel: true });
  assert.deepEqual(through.sent, ["+use", "-use", "+use", "-use"]);
  const waiting = ticking([{ gamestate: GS_INTERMISSION }, { gamestate: 0, inlevel: true }]);
  await waitInLevel(waiting, 5000, { pollMs: 1 });
  assert.deepEqual(waiting.sent, []);
  await assert.rejects(waitInLevel(ticking([{ gamestate: GS_INTERMISSION }]), 30, { pollMs: 1 }), /instance never reached GS_LEVEL/);
});

test("listen gathers an instance's console output until it is switched off", async () => {
  const c = answering((text) => `${text} said\n`);
  const heard = listen(c);
  await c.rpc("console.exec", { text: "one" });
  await c.rpc("console.exec", { text: "two" });
  heard.off();
  await c.rpc("console.exec", { text: "three" });
  assert.equal(heard.text(), "one said\ntwo said\n");
});
