import test from "node:test";
import assert from "node:assert/strict";
import { CASES, MAPINFO, WEAPON_CVARS, decorate, blockSize, scaleFault, buildMap, buildWeaponScalePk3 } from "../uzdoom/weaponscaleparity.mjs";

test("the scaled weapon doubles Doom's 1.0 by 1.2, and the plain one leaves both lines out", () => {
  assert.deepEqual(CASES, { scaled: [2, 2.4], plain: null });
  assert.match(decorate(CASES.scaled), /\tWeapon\.WeaponScaleX 2\n\tWeapon\.WeaponScaleY 2\.4\n/);
  assert.doesNotMatch(decorate(CASES.plain), /WeaponScale/);
  assert.match(decorate(null), /Player\.StartItem "ZxScaleGun"/);
  assert.match(MAPINFO, /playerclasses = "ZxScalePlayer"/);
  assert.deepEqual(WEAPON_CVARS, { r_drawplayersprites: 1, screenblocks: 11 });
});

test("the block's size is its widest row and tallest column of magenta, as shares of the picture", () => {
  const M = [200, 0, 200], G = [128, 128, 128];
  const rows = [[M, M, G, G], [M, G, G, G]];
  const img = { w: 4, h: 2, channels: 3, colorType: 2, data: Buffer.from(rows.flat(2)) };
  assert.deepEqual(blockSize(img), { w: 0.5, h: 1 });
});

test("the scaled block must be twice the plain one each way, within 10%", () => {
  const plain = { w: 0.166, h: 0.161 };
  assert.equal(scaleFault({ w: 0.334, h: 0.322 }, plain), null);
  assert.match(scaleFault({ w: 0.334, h: 0.077 }, plain), /2\.01 by 0\.48 times/);
  assert.match(scaleFault(plain, plain), /1\.00 by 1\.00 times/);
  assert.match(scaleFault({ w: 0, h: 0 }, plain), /the weapon is missing/);
});

test("the player starts in a grey room with the weapon's frame packed", () => {
  const [player] = buildMap().things;
  assert.equal(player.type, 1);
  const text = buildWeaponScalePk3(CASES.scaled).toString("latin1");
  for (const name of ["maps/MAP01.wad", "decorate.txt", "mapinfo.txt", "sprites/ZXWSA0.png", "textures/ZXGRAY.png"]) assert.ok(text.includes(name), name);
});
