import { test } from "node:test";
import assert from "node:assert/strict";
import { CASES, PROBES, PROBE, TAG, LABELS, UZDOOM_HEALTHS, UZDOOM_CHAIN, RUN_TICS, buildDamageMap, buildScript, buildDamageWad, setDamageWords,
  parseHealths, judgeHealths, judgeLaunch } from "../scenarios/sectordamage.mjs";
import { PCD } from "../src/acs.mjs";

test("each damaging sector and probe is in the map with its keys, and script 1 reads a health for each", () => {
  const m = buildDamageMap();
  for (const [i, c] of CASES.entries()) {
    const sec = m.sectors.find((s) => s.id === TAG(i));
    assert.ok(sec, c.name);
    for (const [k, v] of Object.entries(c.sector || {})) assert.equal(sec[k], v, `${c.name} ${k}`);
  }
  assert.equal(m.things.filter((t) => t.id >= PROBE.tid0 && t.id < PROBE.tid0 + PROBES.length).length, PROBES.length);
  assert.equal(m.things.filter((t) => t.type === PROBE.floatEdnum && t.height === 32).length, PROBES.filter((p) => p.floats).length);
  const words = buildScript();
  assert.equal(words.filter((w) => w === PCD.SETACTORPOSITION).length, CASES.length + 1);
  assert.equal(words.filter((w) => w === PCD.PRINTNUMBER).length, LABELS.length);
  assert.equal(UZDOOM_HEALTHS.length, LABELS.length);
  assert.ok(setDamageWords().includes(214) && setDamageWords().includes(94));
  assert.ok(buildDamageWad().length > 0 && UZDOOM_CHAIN.includes(`wait ${RUN_TICS}`));
});

test("the healths are read back and held to UZDoom's", async () => {
  const log = `sd ${UZDOOM_HEALTHS.join(" ")}`;
  assert.deepEqual(parseHealths(log), UZDOOM_HEALTHS);
  assert.deepEqual(judgeHealths(parseHealths(log)), []);
  assert.equal(parseHealths("nothing"), null);
  assert.match(judgeHealths(null).join(), /logged no healths/);
  assert.match(judgeHealths([1, 2], null).join(), /no UZDoom reference/);
  const off = UZDOOM_HEALTHS.slice();
  off[0] = 100;
  assert.match(judgeHealths(off).join(), /the player on nukage \(71\) ends at 100 health, not UZDoom's 90/);
  // [Doruk-Aksoy] The launch turns god mode off when the sandbox turned it on, and listens past the whole run.
  const sent = [];
  let heardOff = false;
  const deps = (godReply) => ({
    exec: async (c, t) => { sent.push(t); return t === "god" ? godReply : ""; },
    waitTics: async () => {},
    listen: () => ({ text: () => log, off: () => { heardOff = true; } }),
  });
  const ok = await judgeLaunch({}, {}, "MAP01 vk", deps("Degreelessness Mode ON"));
  assert.equal(ok.failed, 0, ok.line);
  assert.deepEqual(sent, ["god", "god", "puke 1"]);
  assert.ok(heardOff);
  sent.length = 0;
  await judgeLaunch({}, {}, "MAP01 vk", deps("Degreelessness Mode OFF"));
  assert.deepEqual(sent, ["god", "puke 1"]);
});

test("the netgame: every machine's sector damage held to the server's, a late joiner included", async () => {
  const { STARTS, LABELS: NET_LABELS, damageOf, judgeMachine, judgeServer, judgeNetplay, buildNetDamageWad } = await import("../scenarios/netsectordamage.mjs");
  assert.equal(STARTS.length, 3);
  assert.ok(buildNetDamageWad().length > 0);
  const n = NET_LABELS.length;
  const rows = (amounts) => [{ i: 0, damage: [0, 0, 0, 0], damageType: "None" }, ...amounts.map((a, k) => ({ i: k + 1, damage: [a, 8, 0, 0], damageType: "None" }))];
  const set = CASES.findIndex((c) => c.setDamage);
  const amounts = Array.from({ length: n }, (_, k) => (k === set ? CASES[set].setDamage[0] : 0));
  const server = damageOf(rows(amounts));
  assert.equal(server[set], `${CASES[set].setDamage[0]},8,0,0 None`);
  assert.deepEqual(damageOf(null), Array(n).fill(null));
  assert.deepEqual(judgeServer(server), []);
  assert.match(judgeServer(damageOf(rows(Array(n).fill(0)))).join(), /the server's Sector_SetDamage 2 every 8 tics holds 0,8,0,0/);
  assert.deepEqual(judgeMachine(server, server), []);
  assert.match(judgeMachine(Array(n).fill(null), server).join(), /holds nothing/);
  const member = (role, a) => ({ role, c: { rpc: async () => ({ sectors: rows(a) }) } });
  const deps = (joinerAmounts) => ({ exec: async () => "", waitTics: async () => {}, join: async () => member("latejoin", joinerAmounts) });
  const good = await judgeNetplay({ server: member("server", amounts), clients: [member("player", amounts)] }, "MAP01 lan", {}, deps(amounts));
  assert.equal(good.failed, 0, good.line);
  const bad = await judgeNetplay({ server: member("server", amounts), clients: [member("player", amounts)] }, "MAP01 lan", {}, deps(Array(n).fill(0)));
  assert.match(bad.line, /the late joiner: Sector_SetDamage 2 every 8 tics holds 0,8,0,0 None, not 2,8,0,0 None/);
});
