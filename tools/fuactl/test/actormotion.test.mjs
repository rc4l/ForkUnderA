import test from "node:test";
import assert from "node:assert/strict";
import { readPk3, readWad } from "../src/udmf.mjs";
import { buildMotionPk3, readRows, motionFaults, judgeNetplay, CONFIGS, WINDOW, SPEED, STEP_TICS, GLIDE, TRAIL, DECORATE } from "../scenarios/actormotion.mjs";

const ONE = 65536;
const line = (r) => `am ${[r.x, r.y, r.z, r.mx, r.my, r.mz, r.vx, r.gmx, r.gmy, r.gvx, r.gvy].join(" ")}`;
const glide = { gmx: GLIDE.vx * ONE, gmy: GLIDE.vy * ONE, gvx: GLIDE.vx * ONE, gvy: GLIDE.vy * ONE };

// [Doruk-Aksoy] A walker stepping SPEED east every STEP_TICS, its motion the step's share from the step's tic on, or 0 where `still`.
function walk({ still = false, vx = 0 } = {}) {
  const rows = [];
  let x = 512 * ONE;
  for (let t = 0; t < WINDOW; t++) {
    if (t % STEP_TICS === 0) x += SPEED * ONE;
    rows.push({ x, y: 0, z: 0, mx: still ? 0 : (SPEED * ONE) / STEP_TICS, my: 0, mz: 0, vx, ...glide });
  }
  return rows.map(line).join("\n") + "\namstill 0 0 0\n";
}

test("the motion template holds the walker, the glider, a channel array and script 1 with its clientside copy", () => {
  const files = Object.fromEntries(readPk3(buildMotionPk3()).map((f) => [f.name, f.data]));
  const behavior = readWad(files["maps/MAP01.wad"]).find((l) => l.name === "BEHAVIOR").data;
  assert.equal(behavior.toString("latin1", 0, 4), "ACSE");
  const aray = behavior.indexOf(Buffer.from("ARAY", "latin1"));
  assert.ok(aray > 0);
  assert.equal(behavior.readInt32LE(aray + 4), 8);
  assert.equal(behavior.readInt32LE(aray + 8), 0);
  assert.equal(behavior.readInt32LE(aray + 12), 2);
  assert.match(DECORATE, new RegExp(`POSS AB ${STEP_TICS} A_Wander`));
  assert.match(files["decorate.txt"].toString(), /actor ZxAmGlider 20601/);
});

test("the motion judge reads rows and the still line", () => {
  const { rows, still } = readRows("noise\nam 1 2 3 4 5 6 7 8 9 10 11\namstill 0 -1 2\n");
  assert.deepEqual(rows[0], { x: 1, y: 2, z: 3, mx: 4, my: 5, mz: 6, vx: 7, gmx: 8, gmy: 9, gvx: 10, gvy: 11 });
  assert.deepEqual(still, [0, -1, 2]);
  assert.equal(readRows("").still, null);
});

test("the motion judge passes a walk its motion follows", () => {
  assert.deepEqual(motionFaults(readRows(walk())), []);
});

test("the motion judge fails motion that reads 0 like the velocity, and a velocity that is not 0", () => {
  const faults = motionFaults(readRows(walk({ still: true })));
  assert.ok(faults.some((f) => /strayed/.test(f)), faults.join("; "));
  assert.ok(faults.some((f) => /motion came to 0\.0/.test(f)), faults.join("; "));
  assert.ok(motionFaults(readRows(walk({ vx: 1 }))).some((f) => /GetActorVelX was not 0/.test(f)));
  assert.ok(TRAIL < 210 * ONE);
});

test("the motion judge fails short logs, a short walk, a glider off its velocity and a held walker still moving", () => {
  assert.match(motionFaults(readRows("am 1 2 3 4 5 6 7 8 9 10 11\n"))[0], /logged 1 rows/);
  const standing = Array.from({ length: WINDOW }, () => line({ x: 0, y: 0, z: 0, mx: 0, my: 0, mz: 0, vx: 0, ...glide })).join("\n");
  assert.ok(motionFaults(readRows(standing)).some((f) => /walked only 0\.0/.test(f)));
  assert.ok(motionFaults(readRows(standing)).some((f) => /no still line/.test(f)));
  const off = walk().replace(/^am (\S+ \S+ \S+ \S+ \S+ \S+ \S+) \S+/gm, "am $1 0");
  assert.ok(motionFaults(readRows(off)).some((f) => /glider's motion \(0,/.test(f)));
  assert.ok(motionFaults(readRows(walk().replace("amstill 0 0 0", "amstill 5 0 0"))).some((f) => /held walker's motion is \(5, 0, 0\)/.test(f)));
});

test("the motion configs judge legacy clients and only the server on snapshots", async () => {
  const by = Object.fromEntries(CONFIGS.map((c) => [c.name, c]));
  assert.equal(by.legacy.clients, true);
  assert.equal(by.snap.clients, false);
  assert.equal(by.snap.serverCvars.fua_snap_nolegacy, 2);
  const server = { role: "server", c: {} }, player = { role: "player", c: {} };
  let asked;
  const run = async (set, steps, opts) => { asked = { steps, opts }; return new Map([[server, { am: walk() }], [player, { am: "" }]]); };
  const out = await judgeNetplay({ server, clients: [player] }, "legacy", { config: by.legacy }, { run, waitTics: async () => {} });
  assert.equal(asked.steps[0].clients, true);
  assert.equal(asked.opts.by, server);
  assert.equal(out.line, "FAIL legacy: the player's client: logged 0 rows, not 105");
  const passed = await judgeNetplay({ server, clients: [player] }, "snap", { config: by.snap }, { run, waitTics: async () => {} });
  assert.match(passed.line, /^PASS snap: .* on the server$/);
});
