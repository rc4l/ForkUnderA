// [Kaori-Chani] The pitch scenario: its emitters and sounds, the configs, and the judge of each
// client's listsoundchannels pitches against the server's.
import test from "node:test";
import assert from "node:assert/strict";
import { PCD, SCRIPT } from "../src/acs.mjs";
import { EMITTERS, EMITTER_TID, REPEAT_TICS, SOUND_SECONDS, DECORATE, SNDINFO, SCRIPTS, CONFIGS,
  MUTED, wirePitch, buildPitchMap, buildPitchPk3, soundPitches, pitchFaults }
  from "../scenarios/netsoundpitch.mjs";

test("a rate goes out as ComputeChannelPitch makes it, each emitter's apart and off 128", () => {
  assert.equal(wirePitch(1), 128);
  assert.equal(wirePitch(0.75), 96);
  assert.equal(wirePitch(1.25), 160);
  assert.equal(wirePitch(0.625), 80);
  assert.equal(wirePitch(0.001), 1);
  assert.equal(wirePitch(1000), 32767);
  const pitches = EMITTERS.map((e) => wirePitch(e.rate));
  assert.equal(new Set([...pitches, 128]).size, EMITTERS.length + 1);
});

test("a pitched A_PlaySound one-shot and loop and a pitched A_StartSound, on one tid", () => {
  assert.ok(DECORATE.includes(
    'A_PlaySound("fua/pitchshot", CHAN_BODY, 1.0, false, ATTN_NORM, false, 0.75)'));
  assert.ok(DECORATE.includes(
    'A_PlaySound("fua/pitchloop", CHAN_BODY, 1.0, true, ATTN_NORM, false, 1.25)'));
  assert.ok(DECORATE.includes(
    'A_StartSound("fua/pitchstart", CHAN_BODY, 0, 1.0, ATTN_NORM, 0.625)'));
  for (const e of EMITTERS)
    assert.ok(DECORATE.includes(`Actor ${e.cls} : SwitchableDecoration ${e.ed}`), e.cls);
  assert.equal((DECORATE.match(new RegExp(`TNT1 A ${REPEAT_TICS} A_`, "g")) || []).length, 2);
  assert.ok(DECORATE.includes("TNT1 A 0 A_PlaySound(\"fua/pitchloop\""));
  assert.ok(REPEAT_TICS / 35 < SOUND_SECONDS / Math.max(...EMITTERS.map((e) => e.rate)),
    "a one-shot repeats before its sound ends");
  const things = buildPitchMap().things;
  for (const e of EMITTERS) {
    const [t] = things.filter((x) => x.type === e.ed);
    assert.deepEqual([t.x, t.y, t.id], [...e.spot, EMITTER_TID]);
  }
  assert.equal(things.filter((t) => t.type >= 1 && t.type <= 3).length, 3);
});

test("no sound takes a random pitch or shares a lump, and the pk3 holds its six lumps", () => {
  assert.ok(SNDINFO.startsWith("$pitchshiftrange 0\n"));
  for (const e of EMITTERS) assert.ok(SNDINFO.includes(`${e.sound} ${e.lump}\n`), e.sound);
  const lumps = EMITTERS.map((e) => e.lump);
  assert.equal(new Set(lumps).size, EMITTERS.length);
  for (const l of lumps) assert.ok(l.length <= 8, l);
  const text = buildPitchPk3().toString("latin1");
  for (const name of ["maps/MAP01.wad", ...lumps.map((l) => `sounds/${l}.wav`), "SNDINFO",
    "DECORATE"])
    assert.ok(text.includes(name), name);
  assert.deepEqual(SCRIPTS.map((s) => [s.number, s.type, s.code.at(-1)]),
    [[1, SCRIPT.CLOSED, PCD.TERMINATE]]);
});

test("listsoundchannels' lines give each emitter's sound its pitches, and nothing else's", () => {
  const text = [
    "fua/pitchshot at (256.00000, 0.00000, 256.00000), channel 4, flags 0x1, volume 1.00, "
      + "gain 0.0000, pitch 96, rate 0.750, sample 10",
    "fua/pitchloop at (256.00000, 0.00000, 320.00000), channel 4, flags 0x9, volume 1.00, "
      + "gain 0.0000, pitch 128, rate 1.000, sample 10",
    "fua/pitchloop at (256.00000, 0.00000, 320.00000), channel 4+, flags 0x9, volume 1.00, "
      + "gain 0.0000, pitch 160, rate 1.250, sample 10",
    "imp/attack at (0.00000, 0.00000, 0.00000), channel 2, flags 0x1, volume 1.00, "
      + "gain 0.0000, pitch 77, rate 1.000, sample 0",
    "3 sounds playing",
  ].join("\n");
  const got = soundPitches(text);
  assert.deepEqual(got.get("fua/pitchshot"), [96]);
  assert.deepEqual(got.get("fua/pitchloop"), [128, 160]);
  assert.deepEqual(got.get("fua/pitchstart"), []);
  assert.equal(got.size, EMITTERS.length);
});

test("a client passes on every sound at the sent pitch, and fails a missing or default one", () => {
  const all = (p) => new Map(EMITTERS.map((e) => [e.sound, p(e)]));
  assert.deepEqual(pitchFaults("the player's client", all((e) => [wirePitch(e.rate)])), []);
  const faults = pitchFaults("the player's client", new Map([
    ["fua/pitchshot", [96]], ["fua/pitchloop", [128]], ["fua/pitchstart", []]]));
  assert.deepEqual(faults, [
    "the player's client plays fua/pitchloop at pitch 128, not the server's 160",
    "the player's client plays no fua/pitchstart"]);
  assert.equal(pitchFaults("x", all(() => [])).length, EMITTERS.length);
});

test("legacy and level 3, each with a player and an observer, muted", () => {
  assert.deepEqual(CONFIGS.map((c) => c.name), ["legacy", "snap3"]);
  for (const c of CONFIGS) {
    assert.deepEqual([c.players, c.observers, c.clientCvars], [1, 1, MUTED]);
    assert.equal(c.serverCvars.fua_snap_nolegacy, c.name === "snap3" ? 3 : 0);
    assert.equal(c.serverCvars.fua_snap !== 0, c.name === "snap3");
  }
});
