// [Kaori-Chani] The fire scripts scenario: its weapons, its configs, and the judges of the script
// runs and the sounds another client had of a player's shots.
import test from "node:test";
import assert from "node:assert/strict";
import { WEAPONS, WEAPON, LOOPER, TWIN, PLAIN, MARK, JITTER_MS, LOSS_PERCENT, OWN, SENT, RUNS,
  SHOTS, LANES, DECORATE, SNDINFO, CONFIGS, SOUND_SECONDS, buildFireScriptsPk3, runsIn, playingIn,
  shotSounds, soundFaults, serverFaults, scriptFaults } from "../scenarios/netfirescripts.mjs";

const line = (name, sample) => `${name} at (1.00000, 2.00000, 3.00000), channel 1, flags 0x0, `
  + `volume 1.00, gain 1.0000, pitch 128, rate 1.000, sample ${sample}`;
const poll = (own, sent) => ({ [OWN]: own, [SENT]: sent });
const [single, , held] = LANES;

test("each script's runs are counted by its argument", () => {
  assert.deepEqual(runsIn("zxfired 1\nother 1\nzxfired 2\nzxfired 1\n"), { 1: 2, 2: 1 });
  assert.deepEqual(runsIn(""), {});
});

test("a lane's scripts run once a shot, a loss or a double named by where it runs", () => {
  assert.deepEqual(scriptFaults(single, 5, { 1: 5, 2: 5, 3: 5 }), []);
  assert.deepEqual(scriptFaults(single, 5, { 2: 5, 3: 6 }), [
    "ran the Fire head script 0 times for 5 single shots",
    "ran the later Fire state script 6 times for 5 single shots"]);
});

test("a script past a jump the server took is a fault, but the control's is its own", () => {
  const jump = LANES.find((l) => l.name === "head jump");
  assert.deepEqual(scriptFaults(jump, 5, { 10: 5, 12: 5, 13: 5 }), []);
  assert.deepEqual(scriptFaults(jump, 5, { 10: 5, 11: 2, 12: 5, 13: 5 }),
    ["ran the head jump's untaken script 2 times, where the server jumped"]);
  assert.deepEqual(scriptFaults(jump, 5, { 10: 9, 11: 5, 12: 5, 13: 5 }, { control: true }), []);
  assert.deepEqual(scriptFaults(jump, 5, { 12: 5, 13: 5 }, { control: true }), []);
  assert.deepEqual(scriptFaults(jump, 5, { 10: 5, 11: 5, 12: 5 }, { control: true }),
    ["ran the head jump's branch state script 0 times for 5 head jump shots"]);
});

test("a lossy link is judged on the branches of the weapon's own jumps alone", () => {
  const lossy = { loss: "0,5" }, jump = LANES.find((l) => l.name === "held timed jump");
  assert.deepEqual(scriptFaults(jump, 5, { 14: 4, 15: 1, 16: 5, 17: 5 }, lossy), []);
  assert.deepEqual(scriptFaults(jump, 5, { 14: 5, 16: 6, 17: 5 }, lossy),
    ["ran the timed jump's branch head script 6 times for 5 held timed jump shots"]);
  assert.deepEqual(scriptFaults(held, 5, {}, lossy), []);
  assert.deepEqual(LANES.filter((l) => l.branch).map((l) => l.name),
    ["head jump", "held head jump", "timed jump", "held timed jump"]);
});

test("the control's counts are its own, but it runs each script", () => {
  assert.deepEqual(scriptFaults(held, 5, { 1: 4, 2: 6, 3: 5 }, { control: true }), []);
  assert.deepEqual(scriptFaults(held, 5, { 1: 4, 2: 6 }, { control: true }),
    ["ran the later Fire state script 0 times for 5 held shots"]);
});

test("the server's shots validate the fixture, exactly for single shots, two or more held", () => {
  assert.deepEqual(serverFaults(single, SHOTS), []);
  assert.deepEqual(serverFaults(held, 2), []);
  assert.deepEqual(serverFaults(single, 4),
    ["the server fired 4 single shots, not 5, so the fixture is invalid"]);
  assert.deepEqual(serverFaults(held, 1),
    ["the server fired 1 held shots, not two or more, so the fixture is invalid"]);
  assert.deepEqual(serverFaults(single, SHOTS + 3, true), [], "sv_fastweapons refires a press");
});

test("the sounds playing are read with each channel's sample", () => {
  const text = [line(OWN, 40), line(SENT, 7), line(SENT, 9), line("weapons/pistol", 1),
    "4 sounds playing"].join("\n");
  assert.deepEqual(playingIn(text), poll([40], [7, 9]));
  assert.deepEqual(playingIn("0 sounds playing"), poll([], []));
});

test("a shot's sound is heard, twice at once, or started over", () => {
  const once = shotSounds([poll([], []), poll([10], [5]), poll([400], [390]), poll([], [])]);
  assert.deepEqual(once, { [OWN]: { heard: true, twice: false, again: false },
    [SENT]: { heard: true, twice: false, again: false } });
  const bad = shotSounds([poll([400], [1, 2]), poll([10], [300])]);
  assert.deepEqual(bad, { [OWN]: { heard: true, twice: false, again: true },
    [SENT]: { heard: true, twice: true, again: false } });
  assert.equal(shotSounds([poll([], [1])])[OWN].heard, false);
  assert.equal(shotSounds([poll([400], []), poll([0], [])])[OWN].again, false, "just ended");
  assert.equal(shotSounds([poll([400], []), poll([0], []), poll([90], [])])[OWN].again, true);
  assert.deepEqual(soundFaults([once, once]), []);
  assert.deepEqual(soundFaults([once, bad, shotSounds([poll([], [1])])]), [
    "lost the weapon's own sound of 1 of 3 shots",
    "started the weapon's own sound over in 1 shots",
    "played the sent sound twice in 1 shots"]);
});

test("the weapons run every script, the looper from one timed state", () => {
  for (const arg of Object.keys(RUNS))
    assert.equal(DECORATE.split(`A_ClientsideACSExecute("ZxFired", ${arg})`).length, 2, arg);
  const run = LANES.flatMap((l) => [...l.args, l.never ?? l.args[0]]);
  assert.deepEqual([...new Set(run)].sort((a, b) => a - b), Object.keys(RUNS).map(Number));
  assert.deepEqual([...new Set(LANES.map((l) => l.weapon))].sort(), [...WEAPONS].sort());
  for (const cls of WEAPONS) assert.ok(DECORATE.includes(`actor ${cls} : Weapon`));
  assert.equal(DECORATE.split(`A_SpawnItemEx("${MARK}"`).length, WEAPONS.length + 2);
  const fire = DECORATE.split("Fire:")[1].split("Alt")[0];
  const cycle = [...fire.matchAll(/PISG \w (\d+)/g)].reduce((n, [, t]) => n + Number(t), 0);
  assert.ok(cycle > SOUND_SECONDS * 35, `${cycle} tics`);
  const timed = (cls) => [...DECORATE.slice(DECORATE.indexOf(`actor ${cls}`)).split("Fire:")[1]
    .split("Goto")[0].matchAll(/PISG \w ([1-9])/g)].map(([, tics]) => Number(tics));
  assert.deepEqual(timed(LOOPER), [8]);
  assert.deepEqual(timed(TWIN), [1, 1]);
  assert.deepEqual(timed(PLAIN), [8]);
  const plain = DECORATE.slice(DECORATE.indexOf(`actor ${PLAIN}`)).split("actor ")[1];
  assert.ok(!plain.includes("A_ReFire"), "it fires again out of Ready alone");
  assert.ok(SNDINFO.includes(OWN) && SNDINFO.includes(SENT));
  assert.ok(buildFireScriptsPk3().toString("latin1").includes("SNDINFO"));
});

test("legacy is the control, level 3 judged on a LAN, at 100 ms, jittered, fast and lossy", () => {
  assert.deepEqual(CONFIGS.map((c) => [c.name, !!c.control, c.serverCvars.fua_snap_nolegacy]),
    [["legacy", true, 0], ["snap3", false, 3], ["snap3ping100", false, 3],
      ["snap3jitter", false, 3], ["snap3fast", false, 3], ["snap3loss", false, 3]]);
  assert.equal(CONFIGS[5].loss, `0,${LOSS_PERCENT}`, "the observer's link alone");
  assert.deepEqual(CONFIGS.filter((c) => c.fast).map((c) => c.serverCvars.sv_fastweapons), [2]);
  assert.equal(CONFIGS[3].jitter, `0,${JITTER_MS}`, "the observer's link, not the shooter's");
});
