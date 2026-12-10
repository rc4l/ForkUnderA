// [Kaori-Chani] The crowd scenario: its hummers and limited death sound, the starts in and past the
// cull, the configs, and the judge of each client's hums and warnings.
import test from "node:test";
import assert from "node:assert/strict";
import { PCD, SCRIPT } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { HUMMER, HUMMER_ED, HUMMER_TID, HUM, DEATH, CLIENT_CVARS, HUMMER_SPOTS, NEAR_START,
  MID_START, FAR_STARTS, LIMIT_RANGE, CULL_DIST, DECORATE, SNDINFO, SCRIPTS, CONFIGS,
  buildCrowdMap, buildCrowdPk3, humming, warned, crowdFaults, mustHear }
  from "../scenarios/netloopcrowd.mjs";

const dist = ([x, y], [u, v]) => Math.hypot(x - u, y - v);
const nearest = (s) => Math.min(...HUMMER_SPOTS.map((h) => dist(s, h)));
const farthest = (s) => Math.max(...HUMMER_SPOTS.map((h) => dist(s, h)));

test("the hummers share the limit's range, and the starts are near, in and past the cull", () => {
  for (const a of HUMMER_SPOTS) for (const b of HUMMER_SPOTS) assert.ok(dist(a, b) < LIMIT_RANGE);
  assert.ok(farthest(NEAR_START) < LIMIT_RANGE);
  assert.ok(nearest(MID_START) > 2 * LIMIT_RANGE && farthest(MID_START) < CULL_DIST - 512);
  for (const s of FAR_STARTS) assert.ok(nearest(s) > CULL_DIST + 512 && s[0] < 5120, String(s));
  const things = buildCrowdMap().things;
  const starts = things.filter((t) => t.type >= 1 && t.type <= 4).sort((a, b) => a.type - b.type);
  assert.deepEqual(starts.map((t) => [t.type, t.x, t.y]),
    [[1, ...NEAR_START], ...[MID_START, ...FAR_STARTS].map((s, i) => [i + 2, ...s])]);
  const hummers = things.filter((t) => t.type === HUMMER_ED);
  assert.deepEqual(hummers.map((t) => [t.x, t.y, t.id]),
    HUMMER_SPOTS.map((s) => [...s, HUMMER_TID]));
});

test("each hummer loops the hum on CHAN_VOICE and screams on it at full volume", () => {
  assert.ok(DECORATE.includes(`Actor ${HUMMER} ${HUMMER_ED}`));
  assert.ok(DECORATE.includes(`A_PlaySound("${HUM}", CHAN_VOICE, 1.0, true, ATTN_NONE)`));
  assert.ok(DECORATE.includes(`DeathSound "${DEATH}"`) && DECORATE.includes("A_Scream"));
  assert.ok(DECORATE.includes("+FULLVOLDEATH"), "A_Scream's ATTN_NONE, so no client is culled");
  assert.ok(DECORATE.includes("Health 1") && DECORATE.includes("+SHOOTABLE"));
  assert.ok(/TROO J -1/.test(DECORATE), "the corpses stay, so nothing clears their loops");
});

test("each sound has its own lump, the death sound is limited to one, one call kills all", () => {
  assert.equal(SNDINFO, `${HUM} zxwhum\n${DEATH} zxwdeath\n$limit ${DEATH} 1\n`);
  const text = buildCrowdPk3().toString("latin1");
  for (const name of ["maps/MAP01.wad", "zxwhum.wav", "zxwdeath.wav", "SNDINFO", "DECORATE"])
    assert.ok(text.includes(name), name);
  const [script] = SCRIPTS;
  assert.deepEqual([script.number, script.type, script.code.at(-1)],
    [1, SCRIPT.CLOSED, PCD.TERMINATE]);
  assert.ok(script.code.includes(SPECIAL.Thing_Damage));
});

test("the hum lines and the missing-actor warnings are counted, and nothing else", () => {
  const listing = [
    "zx/crowdhum at (224.00000, 0.00000, 224.00000), channel 2, flags 0x100, volume 1.00, "
      + "gain 0.0000, pitch 128, rate 1.000, sample 10",
    "zx/crowddeath at (224.00000, 0.00000, 224.00000), channel 2, flags 0x1, volume 1.00, "
      + "gain 0.0000, pitch 128, rate 1.000, sample 10",
  ].join("\n");
  assert.equal(humming(listing), 1);
  assert.equal(humming(""), 0);
  const log = "SoundActor: couldn't find actor: 12\nStopSound: couldn't find actor: 12\n"
    + "SoundActor: couldn't find actor: 13\n";
  assert.equal(warned(log), 2);
  assert.equal(warned(""), 0);
});

test("a client fails on missing hums it must hear, any hum after, or any warning", () => {
  const ok = { before: 4, after: 0, warnings: 0, mustHear: true };
  assert.deepEqual(crowdFaults("x", ok), []);
  assert.deepEqual(crowdFaults("x", { ...ok, before: 0, mustHear: false }), []);
  assert.deepEqual(crowdFaults("x", { ...ok, before: 3 }),
    [`x played ${HUM} on 3 channel(s) before the deaths, not 4`]);
  assert.deepEqual(crowdFaults("x", { ...ok, after: 3 }),
    [`x still plays ${HUM} on 3 channel(s) after the deaths`]);
  assert.deepEqual(crowdFaults("x", { ...ok, warnings: 4 }),
    [`x warned "couldn't find actor" 4 time(s) at the deaths`]);
});

test("all must hear the hums at legacy; at level 3 one that hears none is past the cull", () => {
  assert.equal(mustHear("legacy", 0), true);
  assert.equal(mustHear("snap3", 4), true);
  assert.equal(mustHear("snap3", 0), false);
});

test("legacy and level 3, each with a player and two observers, muted and showing warnings", () => {
  assert.deepEqual(CONFIGS.map((c) => c.name), ["legacy", "snap3"]);
  assert.deepEqual(CLIENT_CVARS, { snd_sfxvolume: 0, cl_showwarnings: 1 });
  for (const c of CONFIGS) {
    assert.deepEqual([c.players, c.observers, c.clientCvars], [1, 2, CLIENT_CVARS]);
    assert.equal(c.serverCvars.fua_snap_nolegacy, c.name === "snap3" ? 3 : 0);
    assert.equal(c.serverCvars.fua_snap !== 0, c.name === "snap3");
  }
});
