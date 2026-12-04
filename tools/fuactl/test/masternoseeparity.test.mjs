import test from "node:test";
import assert from "node:assert/strict";
import { ACTORS, EXPECTED, actorDef, buildMap, buildMasterNoSeePk3 } from "../uzdoom/masternoseeparity.mjs";

test("only the flagged sprite whose master is the player is hidden", () => {
  assert.equal(EXPECTED, "RB");
  assert.deepEqual(ACTORS.map((a) => a.colour), ["R", "Y", "B"]);
});

test("a mastered sprite takes player 1 as its master a tic in, and only flagged ones carry MASTERNOSEE", () => {
  const hidden = actorDef(ACTORS[1], 20291), masterless = actorDef(ACTORS[2], 20292), plain = actorDef(ACTORS[0], 20290);
  assert.match(hidden, /ZXNY A 1\n\t\tZXNY A 0 A_TransferPointer\(AAPTR_DEFAULT, AAPTR_DEFAULT, AAPTR_PLAYER1, AAPTR_MASTER\)/);
  assert.match(hidden, /\+MASTERNOSEE/);
  assert.doesNotMatch(masterless, /A_TransferPointer/);
  assert.doesNotMatch(plain, /MASTERNOSEE/);
});

test("the sprites stand in a row before the player, who faces them", () => {
  const [a, b, c, player] = buildMap().things;
  assert.ok(a.x < b.x && b.x < c.x && a.y === c.y);
  assert.equal(player.type, 1);
  assert.equal(player.angle, 90);
  assert.ok(a.y > player.y + 128);
  const text = buildMasterNoSeePk3().toString("latin1");
  for (const name of ["maps/MAP01.wad", "decorate.txt", "sprites/ZXNYA0.png", "textures/ZXGRAY.png"]) assert.ok(text.includes(name), name);
});
