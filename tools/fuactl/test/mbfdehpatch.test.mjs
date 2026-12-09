// [Doruk-Aksoy] The DeHackEd fixes scenario: its patch, map and checks, and its judges.
import test from "node:test";
import assert from "node:assert/strict";
import { DEHACKED, CHECKS, AMMO_CHECK, HEALTH_CHECK, TID, checksFor, buildDehPatchPk3, buildDehPatchMap, judgeLaunch, judgeNetplay } from "../scenarios/mbfdehpatch.mjs";
import { judgeChecksCounter as judgeCounter } from "../src/acs.mjs";

test("the patch drops nothing for the zombieman, gives the sergeant a nail bomb death, a DEHEXTRA monster a RadiusDamage death and the shotgun a ConsumeAmmo fire frame", () => {
  for (const line of ["Dropped item = 0", "Death frame = 1100", "FRAME 1100 = NailBomb", "Death frame = 1104", "FRAME 1104 = RadiusDamage", "Shooting frame = 1102", "FRAME 1102 = ConsumeAmmo", "MBF21 Bits = BOSS", "MBF21 Bits = HIGHERMPROB"])
    assert.ok(DEHACKED.includes(line), line);
  const text = buildDehPatchPk3().toString("latin1");
  for (const s of ["dehacked.txt", "decorate.txt", "cvarinfo.txt", "A_AddFlags(8388608)"]) assert.ok(text.includes(s), s);
  const things = buildDehPatchMap().things;
  for (const tid of Object.values(TID)) assert.equal(things.filter((t) => t.id === tid).length, 1, `tid ${tid}`);
});

test("the ammo and health checks run offline alone", () => {
  assert.deepEqual(checksFor(false), CHECKS);
  assert.deepEqual(checksFor(true), [...CHECKS, AMMO_CHECK, HEALTH_CHECK]);
});

test("judgeCounter names each failed check from the counter's bits", () => {
  assert.deepEqual(judgeCounter(CHECKS, 1), []);
  assert.deepEqual(judgeCounter(CHECKS, 1 + 2 + 4), [CHECKS[0][0], CHECKS[1][0]]);
  assert.deepEqual(judgeCounter(CHECKS, null), ["the checks never ran"]);
  assert.deepEqual(judgeCounter(CHECKS, 0), ["the checks never ran"]);
});

// [Doruk-Aksoy] A fake engine whose counter reads `value`, recording the commands sent.
function fake(value) {
  const sent = [];
  return { sent, waitTics: async () => {}, exec: async (c, text) => { sent.push(text); return text === "zx_dehpatch" ? `"zx_dehpatch" is "${value}"` : ""; } };
}

test("judgeLaunch fires the patched shotgun, kills, pukes the offline checks and judges the counter", async () => {
  const f = fake(1);
  const r = await judgeLaunch("c", null, "MAP01 vk", {}, f);
  assert.equal(r.failed, 0, r.line);
  assert.deepEqual(f.sent.slice(0, 7), ["god", "give shotgun", "use Shotgun", "puke 3", "+attack", "-attack", "kill monsters"]);
  assert.ok(f.sent.includes("puke 1"));
  const bad = await judgeLaunch("c", null, "MAP01 vk", {}, fake(1 + 2 ** (CHECKS.length + 1)));
  assert.match(bad.line, /A_ConsumeAmmo takes the patched shotgun's shells/);
});

test("judgeNetplay runs the shared checks on the server", async () => {
  const f = fake(1);
  const r = await judgeNetplay({ server: { c: "s" }, clients: [] }, "MAP01 lan", f);
  assert.equal(r.failed, 0, r.line);
  assert.ok(f.sent.includes("puke 2"));
});
