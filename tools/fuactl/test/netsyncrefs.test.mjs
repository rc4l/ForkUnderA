import { test } from "node:test";
import assert from "node:assert/strict";
import { censusFaults, judgeLaunch, judgeNetplay, buildNetSyncRefsPk3, CENSUS, CONFIGS, REMOVE, SET } from "../scenarios/netsyncrefs.mjs";

const HELD = "zxrefs 2 1 1 1 0 1", CLIENT = "zxrefs 2 1 1 0 1 1", GONE = "zxrefs 2 0 0 0 0 0";

test("a census passes as wanted and each wrong answer is named", () => {
  assert.deepEqual(censusFaults(HELD, { client: false, gone: false }), []);
  assert.deepEqual(censusFaults(CLIENT, { client: true, gone: false }), []);
  assert.deepEqual(censusFaults(GONE, { client: true, gone: true }), []);
  assert.match(censusFaults(HELD, { client: true, gone: false }).join(), /the plain reference names the owner gave 1, not 0/);
  assert.match(censusFaults("zxrefs 2 0 1 0 0 1", { client: true, gone: false }).join(), /the net reference names the owner gave 0, not 1/);
  assert.match(censusFaults("nothing", { client: true, gone: false }).join(), /no census \(nothing\)/);
});

test("single player is judged with the owner and once it is gone", async () => {
  const play = (after) => {
    let gone = false;
    return judgeLaunch({}, {}, "MAP01 vk", {}, { waitTics: async () => {}, exec: async (_c, text) => {
      if (text === `puke ${REMOVE}`) gone = true;
      return text === `puke ${CENSUS}` ? (gone ? after : HELD) : "";
    } });
  };
  assert.equal((await play(GONE)).failed, 0);
  assert.match((await play(HELD)).line, /once it was gone, the net reference names the owner gave 1, not 0/);
});

test("the server sets, a late joiner comes, and every machine is judged twice", async () => {
  const machine = (role) => ({ role, c: { role } });
  const play = async (late) => {
    const log = [], set = { server: machine("server"), clients: [machine("player")] };
    let gone = false;
    const verdict = await judgeNetplay(set, "MAP01 snap3", {}, {
      waitTics: async () => {},
      exec: async (_c, text) => { log.push(text); if (text === `puke ${REMOVE}`) gone = true; },
      join: async (s) => { log.push("join"); s.clients.push(machine("latejoin")); },
      run: async (s) => new Map([...s.clients.map((m) => [m, { c: gone ? GONE : m.role === "latejoin" ? late : CLIENT }]), [s.server, { c: gone ? GONE : HELD }]]),
    });
    return { ...verdict, log };
  };
  const good = await play("zxrefs 2 1 1 0 0 1");
  assert.equal(good.failed, 0);
  assert.match(good.line, /naming the pet itself on the player's client$/);
  assert.deepEqual(good.log, [`puke ${SET}`, "join", `puke ${REMOVE}`]);
  assert.match((await play("zxrefs 1 0 0 0 0 0")).line, /FAIL .*the late joiner with the owner: the keys set gave 1, not 2/);
});

test("it runs at level 3 with both keys declared", () => {
  assert.deepEqual(CONFIGS.map((c) => c.serverCvars.fua_snap_nolegacy), [3]);
  assert.ok(buildNetSyncRefsPk3().toString("latin1").includes("fuasync.txt"));
});
