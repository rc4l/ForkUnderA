import { test } from "node:test";
import assert from "node:assert/strict";
import { FN, CHECKS, WANT, logged, judgeAnswers, buildQzPk3 } from "../scenarios/acsqzandronum.mjs";
import { CONFIGS, SCRIPTS, judgeServer, judgeNetplay, buildNetQzPk3 } from "../scenarios/netacsqzandronum.mjs";
import { SNAP_SERVER_CVARS } from "../src/netplay.mjs";

const GOOD = WANT.map((w) => (Array.isArray(w) ? w[0] : w));

test("the Q-Zandronum functions sit at 24110-24116 and every check has its answer", () => {
  assert.deepEqual(["CheckSolidFooting", "GetNetworkState", "UnlaggedReconcile", "UnlaggedRestore", "TagActive", "InCampaign", "VelIntercept"].map((n) => FN[n]),
    [24110, 24111, 24112, 24113, 24114, 24115, 24116]);
  assert.equal(CHECKS.length, WANT.length);
});

test("a log's numbers read after their tag, negative ones too", () => {
  assert.deepEqual(logged("x\nqz 1 -2 3\n", "qz"), [1, -2, 3]);
  assert.equal(logged("qzt 1", "qz"), null);
  assert.equal(logged(undefined, "qz"), null);
});

test("each answer is judged exactly, the lead within its range, and the mover must have stopped", () => {
  assert.deepEqual(judgeAnswers(GOOD, [0]), []);
  assert.deepEqual(judgeAnswers(GOOD.map((v, i) => (i === 12 ? 6720 : v)), [0]), []);
  assert.match(judgeAnswers(GOOD.map((v, i) => (i === 12 ? 0 : v)), [0]).join(), /crossing target gave 0, not 5450 to 6720/);
  assert.match(judgeAnswers(GOOD.map((v, i) => (i === 1 ? 1 : v)), [0]).join(), /rider on the box gave 1, not 2/);
  assert.match(judgeAnswers(GOOD, [1]).join(), /after the floor stopped gave 1/);
  assert.match(judgeAnswers(GOOD, null).join(), /after the floor stopped gave null/);
  assert.deepEqual(judgeAnswers(null, [0]), ["script 1 logged nothing"]);
});

test("the server's rewind is judged by its tics, the strafer's place, and a second rewind after a Delay", () => {
  assert.deepEqual(judgeServer([7, 100, 200, 3], [7, 7], true), []);
  assert.deepEqual(judgeServer([0, 100, 100, 3], [0, 0], false), []);
  assert.deepEqual(judgeServer([1, 100, 100, 3], [1, 2], false), []);
  assert.match(judgeServer(null, [1, 1], false).join(), /ended the game/);
  assert.match(judgeServer([7, 100, 200, 2], [7, 7], true).join(), /not NETSTATE_SERVER 3/);
  assert.match(judgeServer([-1, 100, 200, 3], [7, 7], false).join(), /UnlaggedReconcile gave -1/);
  assert.match(judgeServer([0, 100, 200, 3], [7, 7], true).join(), /rewound nothing at 200 ms/);
  assert.match(judgeServer([7, 100, 100, 3], [7, 7], true).join(), /stood where it stands now/);
  assert.match(judgeServer([7, 100, 200, 3], [7, 0], true).join(), /gave 7 then 0, as the first was never put back/);
  assert.match(judgeServer([1, 100, 100, 3], [1, 0], false).join(), /gave 1 then 0/);
  assert.match(judgeServer([1, 100, 100, 3], null, false).join(), /script 2 logged nothing/);
});

const row = (angle) => ({ actors: [{ c: "ZxQzTurret", angle }] });

async function play({ config = {}, server = {}, angles = {}, states = {} } = {}) {
  const sent = [];
  const set = { server: { c: "server", role: "server" }, clients: [{ c: "shooter", role: "player" }, { c: "target", role: "player" }] };
  const rpcs = { server: row(angles.server ?? 33.69), shooter: row(angles.shooter ?? 33.69), target: row(angles.target ?? 33.69) };
  for (const m of [set.server, ...set.clients]) { const name = m.c; m.c = { name, rpc: async () => rpcs[name] }; }
  const lines = { "puke 1": "qzn " + (server.n ?? "7 100 200 3"), "puke 2": "qzh " + (server.h ?? "7 7"), "puke 3": "qzv 1234" };
  let last = "";
  const deps = {
    exec: async (c, text) => { sent.push(`${c.name}:${text}`); last = text; },
    listen: (c) => ({ text: () => (c.name === "server" ? lines[last] || "" : `qzs ${states[c.name] ?? 2}`), off: () => {} }),
    waitTics: async () => {}, sleep: async () => sent.push("sleep"),
  };
  return { r: await judgeNetplay(set, "MAP01 x", { config }, deps), sent };
}

test("the net judge passes a server and clients that agree, strafing through the first script only", async () => {
  const { r, sent } = await play({ config: { strafe: true } });
  assert.equal(r.failed, 0, r.line);
  assert.deepEqual(sent.slice(0, 4), ["target:+moveright", "sleep", "shooter:puke 1", "target:-moveright"]);
  assert.ok(sent.includes("shooter:puke 30000 1004"));
});

test("the net judge fails a client's network state, an unturned turret and a client holding another angle", async () => {
  assert.match((await play({ states: { target: 3 } })).r.line, /second player's client|player's client: GetNetworkState gave 3/);
  assert.match((await play({ angles: { server: 90, shooter: 90, target: 90 } })).r.line, /left the turret at 90/);
  assert.match((await play({ angles: { target: 90 } })).r.line, /the turret faces 90, not the server's 33.69/);
  assert.match((await play({ server: { n: "" } })).r.line, /ended the game/);
});

test("both configs run their server on snapshots, the lagged one strafing, and every script is NET", () => {
  assert.deepEqual(CONFIGS.map((c) => [c.name, c.players, !!c.strafe, c.lag]), [["lan", 2, false, undefined], ["ping200", 2, true, "200"]]);
  for (const c of CONFIGS) assert.deepEqual(c.serverCvars, SNAP_SERVER_CVARS);
  assert.ok(SCRIPTS.every((s) => s.flags === 1));
});

test("both pk3s build", () => {
  assert.ok(buildQzPk3().length > 0 && buildNetQzPk3().length > 0);
});
