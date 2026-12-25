import { test } from "node:test";
import assert from "node:assert/strict";
import { judgeReads, judgeNetplay, buildNetRefToolsPk3, CONFIGS, SCRIPTS, WANT, WANT_SERVER, SET_SCRIPT, CLIENT_SCRIPT } from "../scenarios/netreftools.mjs";
import { FN } from "../scenarios/reftools.mjs";

test("a machine's reads pass as wanted and each wrong one is named", () => {
  assert.deepEqual(judgeReads("a client", { ...WANT }, WANT), []);
  assert.match(judgeReads("a client", { ...WANT, zx_own: 2 }, WANT).join(), /a client read zx_own 2, not 1/);
});

test("the server sets, a late joiner comes, and every machine is judged", async () => {
  const log = [];
  const machine = (id) => ({ c: { id } });
  const judge = async (wrong) => judgeNetplay({ server: machine("server"), clients: [machine("player")] }, "MAP01 snap3", {}, {
    exec: async (c, text) => { log.push(`${c.id} ${text}`); const v = { ...WANT, ...WANT_SERVER, ...(wrong[c.id] || {}) }[text]; return v === undefined ? "" : `"${text}" is "${v}"`; },
    waitTics: async () => {},
    join: async () => { log.push("join"); return machine("late"); },
  });
  assert.equal((await judge({})).failed, 0);
  assert.ok(log.indexOf(`server puke ${SET_SCRIPT}`) < log.indexOf("join"));
  const bad = await judge({ late: { zx_friend: 0 }, server: { zx_sset: 0 } });
  assert.equal(bad.failed, 1);
  assert.match(bad.line, /the server read zx_sset 0, not 1; the late joiner read zx_friend 0, not 1/);
});

test("it runs at level 3 and its scripts set a pointer on both sides", () => {
  assert.deepEqual(CONFIGS.map((c) => c.serverCvars.fua_snap_nolegacy), [3]);
  assert.ok(SCRIPTS[SET_SCRIPT].includes(FN.SetPointer) && SCRIPTS[CLIENT_SCRIPT].includes(FN.SetPointer));
  assert.ok(buildNetRefToolsPk3().toString("latin1").includes("maps/MAP01.wad"));
});
