// [Kaori-Chani] The loop-cut scenario: its hummer and sounds, the starts near and far, the configs,
// and the judge of each client's listsoundchannels before and after the death.
import test from "node:test";
import assert from "node:assert/strict";
import { PCD, SCRIPT } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { HUMMER, HUMMER_ED, HUMMER_TID, HUM, DEATH, MUTED, HUMMER_SPOT, NEAR_START, FAR_STARTS,
  EARSHOT, CULL_DIST, DECORATE, SNDINFO, SCRIPTS, CONFIGS, buildCutMap, buildCutPk3, humming,
  cutFaults } from "../scenarios/netloopcut.mjs";

const away = ([x, y]) => Math.hypot(x - HUMMER_SPOT[0], y - HUMMER_SPOT[1]);

test("the player starts in earshot, and every other start past it but inside the cull", () => {
  assert.ok(away(NEAR_START) < EARSHOT / 2);
  for (const s of FAR_STARTS) assert.ok(away(s) > EARSHOT + 512 && away(s) < CULL_DIST, String(s));
  const things = buildCutMap().things;
  const starts = things.filter((t) => t.type >= 1 && t.type <= 4).sort((a, b) => a.type - b.type);
  assert.deepEqual(starts.map((t) => [t.type, t.x, t.y]),
    [[1, ...NEAR_START], ...FAR_STARTS.map((s, i) => [i + 2, ...s])]);
  const [hummer] = things.filter((t) => t.type === HUMMER_ED);
  assert.deepEqual([hummer.x, hummer.y, hummer.id], [...HUMMER_SPOT, HUMMER_TID]);
});

test("the hummer loops the hum on CHAN_VOICE, heard everywhere, and screams on its slot", () => {
  assert.ok(DECORATE.includes(`Actor ${HUMMER} ${HUMMER_ED}`));
  assert.ok(DECORATE.includes(`A_PlaySound("${HUM}", CHAN_VOICE, 1.0, true, ATTN_NONE)`));
  assert.ok(DECORATE.includes(`DeathSound "${DEATH}"`));
  assert.ok(DECORATE.includes("A_Scream"));
  assert.ok(DECORATE.includes("Health 1") && DECORATE.includes("+SHOOTABLE"));
  assert.ok(/TROO J -1/.test(DECORATE), "the corpse stays, so nothing clears its loops");
  assert.ok(!/^\s*Monster/m.test(DECORATE), "it never wakes");
});

test("each sound has its own lump, and the script kills the hummer", () => {
  assert.equal(SNDINFO, `${HUM} zxchum\n${DEATH} zxcdeath\n`);
  const text = buildCutPk3().toString("latin1");
  for (const name of ["maps/MAP01.wad", "zxchum.wav", "zxcdeath.wav", "SNDINFO", "DECORATE"])
    assert.ok(text.includes(name), name);
  const [script] = SCRIPTS;
  assert.deepEqual([script.number, script.type, script.code.at(-1)],
    [1, SCRIPT.CLOSED, PCD.TERMINATE]);
  assert.ok(script.code.includes(SPECIAL.Thing_Damage));
});

test("listsoundchannels' hum lines are counted, and nothing else's", () => {
  const text = [
    "zx/cuthum at (256.00000, 0.00000, 256.00000), channel 2, flags 0x100, volume 1.00, "
      + "gain 0.0000, pitch 128, rate 1.000, sample 10",
    "zx/cutdeath at (256.00000, 0.00000, 256.00000), channel 2, flags 0x1, volume 1.00, "
      + "gain 0.0000, pitch 128, rate 1.000, sample 10",
    "2 sounds playing",
  ].join("\n");
  assert.equal(humming(text), 1);
  assert.equal(humming(""), 0);
});

test("a client fails on no hum before the death, or on any hum after it", () => {
  assert.deepEqual(cutFaults("the player's client", 1, 0), []);
  assert.deepEqual(cutFaults("the observer's client", 1, 1),
    [`the observer's client still plays ${HUM} on 1 channel(s) after the death`]);
  assert.deepEqual(cutFaults("x", 0, 0), [`x never played ${HUM} before the death`]);
  assert.equal(cutFaults("x", 0, 2).length, 2);
});

test("legacy and level 3, each with a player and an observer, muted", () => {
  assert.deepEqual(CONFIGS.map((c) => c.name), ["legacy", "snap3"]);
  for (const c of CONFIGS) {
    assert.deepEqual([c.players, c.observers, c.clientCvars], [1, 1, MUTED]);
    assert.equal(c.serverCvars.fua_snap_nolegacy, c.name === "snap3" ? 3 : 0);
    assert.equal(c.serverCvars.fua_snap !== 0, c.name === "snap3");
  }
});
