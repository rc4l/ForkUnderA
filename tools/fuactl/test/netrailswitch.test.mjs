// [Kaori-Chani] The rail switch scenario: its guns, its configs, and the judge against observers
// that give a rail its own gun's sound and decal and ones that give it the last gun's.
import test from "node:test";
import assert from "node:assert/strict";
import { GUNS, SWITCHES, WAIT_TICS, PRESS_TICS, GAP_TICS, CYCLE_TICS, DECORATE, SNDINFO, CONFIGS,
  buildRailSwitchPk3, heardIn, switchLine, fixtureFaults, shotFaults, judgeNetplay }
  from "../scenarios/netrailswitch.mjs";

const [PLAIN, SCAR] = GUNS;

test("the guns differ in sound and decal, and shoot once a press", () => {
  assert.ok(!PLAIN.decal && SCAR.decal);
  assert.notEqual(PLAIN.sound, SCAR.sound);
  for (const g of GUNS) {
    assert.ok(DECORATE.includes(`actor ${g.cls} : Weapon`));
    assert.ok(DECORATE.includes(`AttackSound "${g.sound}"`));
    assert.ok(SNDINFO.includes(`${g.sound} ${g.lump}\n`));
    assert.ok(g.lump.length <= 8);
  }
  assert.equal(DECORATE.split("\tDecal ").length, 2);
  assert.ok(CYCLE_TICS > PRESS_TICS && GAP_TICS > CYCLE_TICS);
  assert.ok(buildRailSwitchPk3().length > 0);
  assert.equal(switchLine(SCAR),
    `use ZxRailScar;wait ${WAIT_TICS};+attack;wait ${PRESS_TICS};-attack`);
});

test("legacy is the control, and level 3 is judged on three links", () => {
  assert.deepEqual(CONFIGS.map((c) => [c.name, !!c.control, c.serverCvars.fua_snap_nolegacy]),
    [["legacy", true, 0], ["snap3", false, 3], ["snap3jitter", false, 3], ["snap3loss", false, 3]]);
});

test("heardIn names the guns playing, from listsoundchannels' lines alone", () => {
  const line = (s) => `${s} at (1.0, 2.0, 3.0), channel 1, flags 0x0, sample 5\n`;
  assert.deepEqual(heardIn(line(PLAIN.sound) + line("weapons/pistol") + "2 sounds playing\n"),
    [PLAIN.cls]);
  assert.deepEqual(heardIn(line(SCAR.sound) + line(PLAIN.sound)), [PLAIN.cls, SCAR.cls]);
  assert.deepEqual(heardIn("0 sounds playing\n"), []);
});

test("each fault names its switch: the server's shots, the sound and the mark", () => {
  assert.deepEqual(fixtureFaults(3, SCAR, { [PLAIN.cls]: 0, [SCAR.cls]: 1 }), []);
  assert.match(fixtureFaults(3, SCAR, { [PLAIN.cls]: 1, [SCAR.cls]: 1 })[0],
    /^switch 3: the server shot ZxRailPlain 1 times and ZxRailScar 1 times, so the fixture/);
  assert.deepEqual(shotFaults(1, SCAR, { heard: [SCAR.cls], walls: 1 }), []);
  assert.deepEqual(shotFaults(1, SCAR, { heard: [PLAIN.cls], walls: 0 }),
    ["switch 1: heard ZxRailPlain for ZxRailScar's rail",
      "switch 1: 0 marks from ZxRailScar's, which has a decal"]);
  assert.deepEqual(shotFaults(0, PLAIN, { heard: [], walls: 1 }),
    ["switch 0: heard no gun for ZxRailPlain's rail",
      "switch 0: 1 marks from ZxRailPlain's, which has no decal"]);
});

// [Kaori-Chani] A fake netgame whose server shoots each switch's gun once, `silent` never, and
// whose observer gives the rail to that gun, or, `behind`, to the one put away.
function fakeWorld({ behind = false, silent = false } = {}) {
  const server = { role: "server", c: {} }, player = { role: "player", c: {} };
  const observer = { role: "observer", c: {} };
  const marks = [];
  let walls = 0, playing = null, ready = SCAR;
  const exec = async (c, cmd) => {
    if (cmd === "fua_decal_report")
      return `decal report:\n  live: ${walls} wall decals, 0 floor and ceiling marks\n`;
    if (cmd !== "listsoundchannels") return "";
    return playing ? `${playing.sound} at (0.0, 0.0, 0.0), channel 1\n` : "0 sounds playing\n";
  };
  const send = async (c, line) => {
    const shot = GUNS.find((g) => line.startsWith(`use ${g.cls};`));
    if (silent) return;
    marks.push({ c: shot.mark });
    playing = behind ? ready : shot;
    if (playing.decal) ++walls;
    ready = shot;
  };
  return { set: { server, clients: [player, observer] },
    deps: { exec, send, rows: async () => [...marks], waitTics: async () => {} } };
}

test("an observer that gives each rail its own gun's passes", async () => {
  const w = fakeWorld();
  const r = await judgeNetplay(w.set, "x", { config: CONFIGS[1] }, w.deps);
  assert.equal(r.failed, 0, r.line);
  assert.equal(r.line, `PASS x: the observer heard and marked each of ${SWITCHES} rails as its own `
    + "gun's");
});

test("one behind the switch fails at level 3, and is reported on legacy", async () => {
  const w = fakeWorld({ behind: true });
  const r = await judgeNetplay(w.set, "x", { config: CONFIGS[1] }, w.deps);
  assert.equal(r.failed, 1);
  assert.ok(r.line.includes("switch 1: heard ZxRailPlain for ZxRailScar's rail"), r.line);
  assert.ok(r.line.includes("switch 2: 1 marks from ZxRailPlain's, which has no decal"), r.line);
  const w0 = fakeWorld({ behind: true });
  const legacy = await judgeNetplay(w0.set, "x", { config: CONFIGS[0] }, w0.deps);
  assert.equal(legacy.failed, 0);
  assert.ok(legacy.line.includes(`reported: ${2 * SWITCHES} wrong: switch 0: heard`), legacy.line);
});

test("a server that never shot is an invalid fixture on legacy too", async () => {
  const w = fakeWorld({ silent: true });
  const r = await judgeNetplay(w.set, "x", { config: CONFIGS[0] }, w.deps);
  assert.equal(r.failed, 1);
  assert.ok(r.line.includes("so the fixture is invalid"), r.line);
});
