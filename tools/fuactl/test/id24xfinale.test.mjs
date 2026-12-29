import { test } from "node:test";
import assert from "node:assert/strict";
import { parseFinale, judgeMember, judgeSound, judgeInMap, judgeBroken, buildFinalePk3, CAST, BUNNY, UMAPINFO, PLACEHOLDER } from "../scenarios/id24xfinale.mjs";

const castRead = (state, lump, shown = "ZX TROOPER") => parseFinale(
  'finale gamestate 2 map MAP01\nfinale screen IntermissionScreenXCast tic 12 background "BOSSBACK"\n' +
  `finale cast "ZX_CC_TROOPER" "${shown}" ${state} frame "${lump}" found 1 flipped 0\nfinale sounds 2 last 1000 "${PLACEHOLDER}"`);
const trooper = { name: "ZX_CC_TROOPER", shown: "ZX TROOPER", state: "alive", frames: ["POSSA1", "POSSB1"], what: "w" };

test("fua_finale's report reads as the screen, the member or overlay and the last sound", () => {
  const r = castRead("dying", "POSSH0");
  assert.equal(r.gamestate, 2);
  assert.equal(r.map, "MAP01");
  assert.equal(r.screen, "IntermissionScreenXCast");
  assert.deepEqual(r.cast, { name: "ZX_CC_TROOPER", shown: "ZX TROOPER", state: "dying", lump: "POSSH0", found: true, flipped: false });
  assert.deepEqual(r.sounds, { count: 2, last: 1000, name: PLACEHOLDER });
  const o = parseFinale('finale gamestate 2 map MAP02\nfinale screen IntermissionScreenXImage tic 3 background "INTERPIC"\nfinale overlay "STTNUM1" found 1');
  assert.deepEqual(o.overlay, { name: "STTNUM1", found: true });
  assert.equal(parseFinale("finale gamestate 0 map MAP05\nfinale none").none, true);
  assert.equal(parseFinale('Unknown command "fua_finale"').screen, null);
});

test("a member passes on its own frames and fails on another state, name or screen", () => {
  assert.deepEqual(judgeMember(castRead("alive", "POSSB1"), trooper), []);
  assert.deepEqual(judgeMember(castRead("dying", "POSSH0"), trooper), ["w: ZX_CC_TROOPER is dying, not alive", "w: ZX_CC_TROOPER shows POSSH0, not one of POSSA1, POSSB1"]);
  assert.deepEqual(judgeMember(castRead("alive", "POSSA1", "ZX_CC_TROOPER"), trooper), ['w: ZX_CC_TROOPER\'s name reads "ZX_CC_TROOPER", not "ZX TROOPER"']);
  assert.deepEqual(judgeMember(parseFinale("finale gamestate 0 map MAP02\nfinale none"), trooper), ["w: the screen is no finale, not the cast call"]);
  const unfound = parseFinale('finale screen IntermissionScreenXCast tic 1 background "X"\nfinale cast "ZX_CC_TROOPER" "ZX TROOPER" alive frame "POSSA1" found 0 flipped 0');
  assert.deepEqual(judgeMember(unfound, trooper), ['w: the background is "X", not BOSSBACK', "w: POSSA1 is no sprite"]);
});

test("the sound, the map handed on to and a refused finale are judged by what they read", () => {
  assert.deepEqual(judgeSound(castRead("alive", "POSSA1"), 1000, PLACEHOLDER, "g"), []);
  assert.deepEqual(judgeSound(castRead("alive", "POSSA1"), 1, "weapons/pistol", "g"), [`g: the last sound was 1000 "${PLACEHOLDER}", not 1 "weapons/pistol"`]);
  assert.deepEqual(judgeSound(parseFinale(""), 1, "x", "g"), ["g: fua_finale reported no sounds"]);
  assert.deepEqual(judgeInMap(parseFinale("finale gamestate 0 map MAP05\nfinale none"), "MAP05", "a"), []);
  assert.deepEqual(judgeInMap(castRead("alive", "POSSA1"), "MAP05", "a"), ["a: the game is on MAP01 in state 2 showing IntermissionScreenXCast, not playing MAP05"]);
  const endPic = parseFinale('finale screen IntermissionScreen tic 4 background "CREDIT"');
  assert.deepEqual(judgeBroken(endPic, "UMAPINFO MAP04 endfinale: ZXBAD: finale: a bunny scroller on an art screen"), []);
  assert.deepEqual(judgeBroken(endPic, ""), ["nothing says why ZXBAD was refused"]);
  assert.equal(judgeBroken(castRead("alive", "POSSA1"), "").length, 2);
});

test("the pk3 holds each map, the finales and the patch naming sound 1000", () => {
  const pk3 = buildFinalePk3();
  for (const name of ["maps/MAP01.wad", "maps/MAP07.wad", "maps/MAP08.wad", "umapinfo.txt", "dehacked.txt", "language.txt", "zxcast.json", "zxbunny.json", "zxart.json", "zxbad.json"])
    assert.ok(pk3.includes(Buffer.from(name)), name);
  assert.match(UMAPINFO, /map MAP01 \{[^}]*endfinale = "ZXCAST"/);
  assert.equal(CAST.data.castrollcall.castanims.length, 2);
  assert.equal(BUNNY.data.donextmap, true);
});
