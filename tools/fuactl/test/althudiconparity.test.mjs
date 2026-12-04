import test from "node:test";
import assert from "node:assert/strict";
import { ICONS, EXPECTED, DECORATE, MAPINFO, HUD_CVARS, hueOf, countColours, shown, buildMap, buildAltHudIconPk3 } from "../uzdoom/althudiconparity.mjs";

test("the alternative HUD draws the AltHUDIcon and the plain item's Icon, never the Icon the AltHUDIcon replaces", () => {
  assert.equal(EXPECTED, "MB");
  assert.deepEqual(ICONS.map((i) => i.colour), ["M", "C", "B"]);
  assert.match(DECORATE, /Inventory\.Icon "ZXOWNICN"\n\tInventory\.AltHUDIcon "ZXALTICN"/);
  assert.match(DECORATE, /Player\.StartItem "ZxAltIconItem"\n\tPlayer\.StartItem "ZxPlainIconItem"/);
  assert.match(MAPINFO, /playerclasses = "ZxIconPlayer"/);
  assert.deepEqual(HUD_CVARS, { screenblocks: 11, hud_althud: 1 });
});

test("a pixel's icon colour is read by hue, so a translucent icon still counts and grey and fonts do not", () => {
  assert.equal(hueOf([150, 50, 150]), "M");
  assert.equal(hueOf([40, 200, 210]), "C");
  assert.equal(hueOf([20, 20, 230]), "B");
  assert.equal(hueOf([128, 128, 128]), null);
  assert.equal(hueOf([200, 180, 40]), null);
  assert.equal(hueOf([40, 200, 40]), null);
});

test("the icons a picture shows are those with enough pixels, in ICONS order", () => {
  const img = { w: 2, h: 1, channels: 3, colorType: 2, data: Buffer.from([150, 50, 150, 20, 20, 230]) };
  assert.deepEqual(countColours(img), { M: 1, C: 0, B: 1 });
  assert.equal(shown({ M: 400, C: 10, B: 64 }), "MB");
  assert.equal(shown({ M: 0, C: 400, B: 400 }), "CB");
});

test("the player starts in a grey room with the icons and the player class packed", () => {
  const [player] = buildMap().things;
  assert.equal(player.type, 1);
  const text = buildAltHudIconPk3().toString("latin1");
  for (const name of ["maps/MAP01.wad", "decorate.txt", "mapinfo.txt", "graphics/ZXALTICN.png", "graphics/ZXOWNICN.png", "graphics/ZXPLNICN.png", "textures/ZXGRAY.png"])
    assert.ok(text.includes(name), name);
});
