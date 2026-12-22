import { test } from "node:test";
import assert from "node:assert/strict";
import { playing, fogFaults, buildFogPk3, buildFogMap, SCRIPTS, SEE_SOUND, JUMPER_TID, DEST_TID, JUMPER_ED } from "../scenarios/netfogsound.mjs";
import { readPk3 } from "../src/udmf.mjs";
import { SPECIAL, THING } from "../src/doomnums.mjs";

test("a client passes only with the fog's SeeSound on no channel", () => {
  const text = `${SEE_SOUND} at (480, 128, 0), channel 2, flags 0x1, volume 1.00, gain 0\nmisc/teleport at (480, 384, 0), channel 2, flags 0x1, volume 1.00, gain 0\n`;
  assert.equal(playing(text, SEE_SOUND), 1);
  assert.equal(playing(text, "misc/teleport"), 1);
  assert.equal(playing("misc/teleport at (1, 2, 3)", SEE_SOUND), 0);
  assert.deepEqual(fogFaults(0, 2), []);
  assert.deepEqual(fogFaults(2, 2), [`${SEE_SOUND} plays on 2 channel(s), which offline and UZDoom never start`]);
  assert.deepEqual(fogFaults(0, 0), ["no misc/teleport plays, so the jumper never teleported"]);
});

test("the jumper arrives in and leaves a TeleportFog with a SeeSound, and script 1 teleports it with fog", () => {
  const files = readPk3(buildFogPk3());
  const decorate = files.find((f) => f.name === "decorate.txt").data.toString();
  assert.match(decorate, new RegExp(`actor FuaSeeFog : TeleportFog \\{ SeeSound "${SEE_SOUND}" \\}`));
  assert.match(decorate, /TeleFogSourceType "FuaSeeFog"/);
  assert.match(decorate, /TeleFogDestType "FuaSeeFog"/);
  assert.ok(files.some((f) => f.name === "sounds/zxfogsee.wav"));
  const code = SCRIPTS[0].code;
  const at = code.indexOf(SPECIAL.TeleportOther);
  assert.ok(at > 0);
  const things = buildFogMap().things;
  assert.ok(things.some((t) => t.type === JUMPER_ED && t.id === JUMPER_TID));
  assert.ok(things.some((t) => t.type === THING.TeleportDest && t.id === DEST_TID));
});
