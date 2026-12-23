// [Kaori-Chani] The fire scripts scenario: its weapons, its configs, and the judges of the script
// runs and the sounds another client had of a player's shots.
import test from "node:test";
import assert from "node:assert/strict";
import { WEAPON, LOOPER, MARK, OWN, SENT, RUNS, SHOTS, LANES, DECORATE, SNDINFO, CONFIGS,
  SOUND_SECONDS, buildFireScriptsPk3, runsIn, playingIn, shotSounds, soundFaults, serverFaults,
  scriptFaults } from "../scenarios/netfirescripts.mjs";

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

test("the control's counts are its own, but it runs each script", () => {
  assert.deepEqual(scriptFaults(held, 5, { 1: 4, 2: 6, 3: 5 }, true), []);
  assert.deepEqual(scriptFaults(held, 5, { 1: 4, 2: 6 }, true),
    ["ran the later Fire state script 0 times for 5 held shots"]);
});

test("the server's shots validate the fixture, exactly for single shots, two or more held", () => {
  assert.deepEqual(serverFaults(single, SHOTS), []);
  assert.deepEqual(serverFaults(held, 2), []);
  assert.deepEqual(serverFaults(single, 4),
    ["the server fired 4 single shots, not 5, so the fixture is invalid"]);
  assert.deepEqual(serverFaults(held, 1),
    ["the server fired 1 held shots, not two or more, so the fixture is invalid"]);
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
  assert.deepEqual(soundFaults([once, once]), []);
  assert.deepEqual(soundFaults([once, bad, shotSounds([poll([], [1])])]), [
    "lost the weapon's own sound of 1 of 3 shots",
    "started the weapon's own sound over in 1 shots",
    "played the sent sound twice in 1 shots"]);
});

test("the weapons run every script, the looper from one timed state", () => {
  for (const arg of Object.keys(RUNS))
    assert.equal(DECORATE.split(`A_ClientsideACSExecute("ZxFired", ${arg})`).length, 2, arg);
  assert.deepEqual([...new Set(LANES.flatMap((l) => l.args))].sort(),
    Object.keys(RUNS).map(Number));
  for (const cls of [WEAPON, LOOPER]) assert.ok(DECORATE.includes(`actor ${cls} : Weapon`));
  assert.equal(DECORATE.split(`A_SpawnItemEx("${MARK}"`).length, 4);
  const fire = DECORATE.split("Fire:")[1].split("Alt")[0];
  const cycle = [...fire.matchAll(/PISG \w (\d+)/g)].reduce((n, [, t]) => n + Number(t), 0);
  assert.ok(cycle > SOUND_SECONDS * 35, `${cycle} tics`);
  const loop = DECORATE.slice(DECORATE.indexOf(`actor ${LOOPER}`)).split("Fire:")[1];
  assert.equal([...loop.matchAll(/PISG \w [1-9]/g)].length, 1);
  assert.ok(SNDINFO.includes(OWN) && SNDINFO.includes(SENT));
  assert.ok(buildFireScriptsPk3().toString("latin1").includes("SNDINFO"));
});

test("legacy is the control and level 3 is judged on a LAN and at 100 ms", () => {
  assert.deepEqual(CONFIGS.map((c) => [c.name, !!c.control, c.serverCvars.fua_snap_nolegacy]),
    [["legacy", true, 0], ["snap3", false, 3], ["snap3ping100", false, 3]]);
});
