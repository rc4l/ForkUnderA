// [Doruk-Aksoy] The MAKEFOOTSTEPS scenario: its lumps, both engines' TERRAIN, the sound and splash judges and UZDoom's chain.
import test from "node:test";
import assert from "node:assert/strict";
import { FLOORS, MAPS, SPLASH, FOOTSTEP_VOLUME, terrainLump, SNDINFO, DECORATE, MAPINFO, buildFootstepsPk3, stepSounds, walkFaults, silentFaults,
  loggedSplashes, stepCountFaults, uzdoomChain, runInUzdoom } from "../scenarios/decoratefootsteps.mjs";

test("our TERRAIN keeps the seconds keywords for MAP02 and UZDoom's copy gives the same times in tics", () => {
  assert.match(terrainLump(), /walkingsteptime 0\.3/);
  assert.doesNotMatch(terrainLump({ uzdoom: true }), /walkingsteptime|runningsteptime/);
  assert.equal(terrainLump({ uzdoom: true }).match(/walksteptics 10/g).length, 2);
  for (const f of Object.values(FLOORS)) assert.match(terrainLump(), new RegExp(`floor ${f.flat} ${f.terrain}`));
  assert.match(SNDINFO, /\$limit zx\/stepgen 0/);
  assert.match(DECORATE, /\+PLAYERPAWN\.MAKEFOOTSTEPS/);
  assert.match(MAPINFO, /playerclasses = "ZxStepper"/);
  const text = buildFootstepsPk3().toString("latin1");
  for (const s of [...MAPS.map((m) => `maps/${m}.wad`), "terrain.txt", "sounds/dszxsg.lmp"]) assert.ok(text.includes(s), s);
});

const line = (name, volume) => `${name} at (1.00000, 2.00000, 3.00000), channel 4, flags 0x0, volume ${volume}, gain 0.5000, pitch 128, rate 1.000, sample 9`;

test("stepSounds reads each step sound's copies and volumes", () => {
  assert.deepEqual(stepSounds([line("zx/stepl", "0.50"), line("zx/stepl", "0.50"), line("weapons/pistol", "1.00")].join("\n")), { "zx/stepl": [0.5, 0.5] });
});

test("walkFaults wants each sound at the floor's volume times the cvar's and none of the others", () => {
  const floor = FLOORS.MAP02;
  const at = (floor.volume * FOOTSTEP_VOLUME).toFixed(2);
  assert.deepEqual(walkFaults("p", [line("zx/stepl", at), line("zx/stepr", at)].join("\n"), floor), []);
  assert.deepEqual(walkFaults("p", line("zx/stepl", at), floor), ["p plays no zx/stepr"]);
  assert.match(walkFaults("p", [line("zx/stepl", "1.00"), line("zx/stepr", at)].join("\n"), floor)[0], /zx\/stepl at 1, not 0\.50/);
  assert.match(walkFaults("p", [line("zx/stepl", at), line("zx/stepr", at), line("zx/stepgen", at)].join("\n"), floor)[0], /does not step/);
});

test("silentFaults names the step sounds still playing", () => {
  assert.deepEqual(silentFaults("s", "1 sounds playing"), []);
  assert.deepEqual(silentFaults("s", line("zx/stepd", "0.30")), ["s still plays zx/stepd"]);
});

test("the splash count is read from the log and allowed a step either way", () => {
  assert.equal(loggedSplashes("x\nzxsplash 5\n"), 5);
  assert.equal(loggedSplashes("nothing"), null);
  assert.deepEqual(stepCountFaults("g", 4, FLOORS.MAP03), []);
  assert.deepEqual(stepCountFaults("g", null, FLOORS.MAP03), ["g logged no splash count"]);
  assert.match(stepCountFaults("g", 2, FLOORS.MAP03)[0], /splashed 2 times/);
});

test("UZDoom walks with cl_run off, counts by script and quits, one launch per map", () => {
  assert.deepEqual(uzdoomChain().split(";").slice(0, 3), ["cl_run 0", "wait 35", "+forward"]);
  const maps = [];
  const r = runInUzdoom({ run: ({ map }) => { maps.push(map); return `zxsplash ${FLOORS[map].steps}`; } });
  assert.deepEqual(maps, MAPS);
  assert.equal(r.failed, 0);
  assert.equal(runInUzdoom({ run: () => "" }).failed, 1);
  assert.ok(SPLASH);
});
