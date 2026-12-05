// [Doruk-Aksoy] The DSDHacked sounds scenario: its patch, sound lumps and checks, and its judges.
import test from "node:test";
import assert from "node:assert/strict";
import { DEHACKED, LISTED, MAPS, THING_TID, buildDehSoundsMap, buildDehSoundsPk3, dmxSound, missingListed, weaponSoundFault, judgeLaunch, judgeNetplay } from "../scenarios/mbfdehsounds.mjs";

test("the patch names sound 1000 on a thing before its [SOUNDS] block gives 1000 and 1 their lumps", () => {
  assert.ok(DEHACKED.indexOf("Alert sound = 1000") < DEHACKED.indexOf("[SOUNDS]"));
  for (const s of ["1000 = ZXSND", "1 = ZXPIS", "Patch format = 6", "FRAME 1141 = WeaponSound", "Args1 = 1"]) assert.ok(DEHACKED.includes(s), s);
  const text = buildDehSoundsPk3().toString("latin1");
  for (const s of ["sounds/dszxsnd.lmp", "sounds/dszxpis.lmp", "dehacked.txt", "zxlocal.txt", 'soundinfo = "zxlocal.txt"']) assert.ok(text.includes(s), s);
  assert.deepEqual(MAPS, ["MAP01", "MAP02"]);
  assert.equal(buildDehSoundsMap().things.filter((t) => t.id === THING_TID).length, 1);
});

test("dmxSound writes a format 3 header and its samples", () => {
  const b = dmxSound(4);
  assert.deepEqual([b.readUInt16LE(0), b.readUInt16LE(2), b.readUInt32LE(4), b.length], [3, 11025, 4, 12]);
});

test("missingListed names each sound list line an instance lacks", () => {
  assert.deepEqual(missingListed(LISTED.join("\n")), []);
  assert.deepEqual(missingListed(LISTED[0]), [`its sound list lacks "${LISTED[1]}"`]);
});

test("weaponSoundFault wants the pistol playing", () => {
  assert.equal(weaponSoundFault("weapons/pistol at (1, 2, 3), channel 1"), null);
  assert.equal(weaponSoundFault("misc/spawn at (1, 2, 3)"), "A_WeaponSound's pistol is not playing");
});

const PLAYING = "weapons/pistol at (1, 2, 3), channel 1\n1 sounds playing";
// [Doruk-Aksoy] A fake engine whose counter reads `value`, whose sound list is `list` and whose playing sounds are `channels`.
const fake = (value, list = LISTED.join("\n"), channels = PLAYING) => ({ waitTics: async () => {},
  exec: async (c, text) => (text === "zx_dehsounds" ? `"zx_dehsounds" is "${value}"` : text === "soundlist" ? list
    : text === "listsoundchannels" ? channels : "") });

test("judgeLaunch passes the check and both lumps, and names a failure", async () => {
  assert.equal((await judgeLaunch("c", null, "MAP01 vk", {}, fake(1))).failed, 0);
  const bad = await judgeLaunch("c", null, "MAP01 vk", {}, fake(1 + 2, ""));
  assert.match(bad.line, /named before \[SOUNDS\]/);
  assert.match(bad.line, /DSZXPIS/);
  assert.match((await judgeLaunch("c", null, "MAP01 vk", {}, fake(1, LISTED.join("\n"), ""))).line, /A_WeaponSound's pistol is not playing/);
});

test("judgeNetplay judges the server and every client's sound list", async () => {
  const set = { server: { c: "s", role: "server" }, clients: [{ c: "p", role: "player", player: 0 }] };
  assert.equal((await judgeNetplay(set, "MAP01 lan", fake(1))).failed, 0);
  assert.equal((await judgeNetplay(set, "MAP01 lan", fake(1, LISTED[0]))).failed, 1);
  assert.equal((await judgeNetplay(set, "MAP01 lan", fake(1, LISTED.join("\n"), ""))).failed, 1);
});
