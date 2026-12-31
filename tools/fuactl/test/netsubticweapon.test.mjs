import test from "node:test";
import assert from "node:assert/strict";
import { WEAPONS, DECORATE, SCRIPTS, STRINGS, scriptOf, fireSpeed, ticEndFrames, shares, shareFaults, framesOf, holds, weaponFaults,
  buildSubticWeaponPk3 } from "../scenarios/netsubticweapon.mjs";

const byName = (n) => WEAPONS.find((w) => w.name === n);

test("a player holds the weapon its own layer names, not the last one's or a flash's", () => {
  const reply = (owner, layer = 1) => ({ layers: [{ layer, owner, frame: 0 }] });
  assert.equal(holds(reply("ZxSubGunSped"), "ZxSubGunSped"), true);
  assert.equal(holds(reply("ZxSubGunFrac"), "ZxSubGunSped"), false);
  assert.equal(holds(reply("ZxSubGunSped", 1000), "ZxSubGunSped"), false);
  assert.equal(holds(undefined, "ZxSubGunSped"), false);
});

test("a held fire shows at each tic's end the frame its time has reached, at its weapon's or its shot's speed", () => {
  assert.equal(ticEndFrames(byName("whole"), 8).join(""), "12341234");
  assert.equal(ticEndFrames(byName("frac"), 8).join(""), "12341234");
  assert.equal(ticEndFrames(byName("sped"), 6).join(""), "131313");
  assert.equal(ticEndFrames(byName("flip"), 12).join(""), "131234131234");
  assert.equal(ticEndFrames(byName("rflip"), 12).join(""), "131234131234", "a set Ready leaves the fire's own frames as they are");
  assert.equal(fireSpeed(byName("sped")), 2);
  assert.equal(fireSpeed(byName("rflip")), 0);
});

test("the weapons' fires are the shape the judge reads, and the speed script is NET and names its weapon", () => {
  assert.match(DECORATE, /actor ZxSubGunFrac : Weapon[\s\S]*?Fire:\n\t\tPISG B 0\.75\n\t\tPISG C 0\.75\n\t\tPISG D 1\.5\n\t\tPISG E 1\n/);
  assert.match(DECORATE, /actor ZxSubGunFlip : Weapon[\s\S]*?Fire:\n\t\tPISG A 0 A_fua_SetAnimSpeed\("Fire", 2\)\n[\s\S]*?A_fua_SetAnimSpeed\("Fire", 1\)/);
  assert.equal(SCRIPTS[0].flags, 1);
  assert.deepEqual(STRINGS.slice(0, 2), ["Fire", "ZxSubGunSped"]);
  // [Doruk-Aksoy] Each set weapon has a NET script of its own, the ready flip's setting its Ready.
  const rflip = SCRIPTS.find((sc) => sc.number === scriptOf(byName("rflip")));
  assert.equal(SCRIPTS.length, 2);
  assert.equal(rflip.flags, 1);
  assert.equal(scriptOf(byName("sped")), 5);
  assert.ok(rflip.code.includes(STRINGS.indexOf("Ready")) && rflip.code.includes(STRINGS.indexOf("ZxSubGunReadyFlip")));
  assert.match(DECORATE, /actor ZxSubGunReadyFlip : Weapon[\s\S]*?A_fua_SetAnimSpeed\("Fire", 2\)[\s\S]*?A_fua_SetAnimSpeed\("Fire", 1\)/);
  assert.ok(buildSubticWeaponPk3().length > 0);
});

test("shares count only the fire's frames, and shareFaults names the frames that stray past the limit", () => {
  assert.deepEqual(shares([1, 2, 3, 4, 0, null]), [0.25, 0.25, 0.25, 0.25]);
  assert.deepEqual(shares([]), [0, 0, 0, 0]);
  assert.deepEqual(shareFaults([0.25, 0.25, 0.25, 0.25], [0.5, 0, 0.25, 0.25], 0.08), ["B 0.50 for 0.25", "C 0.00 for 0.25"]);
  assert.deepEqual(framesOf([{ replies: [{ layers: [{ layer: 1, frame: 3 }, { layer: 2, frame: 1 }] }] }, { replies: [null] }]), [3, null]);
});

test("weaponFaults refuses a server off its own shot, then holds each client to the server", () => {
  const frac = byName("frac");
  const server = ticEndFrames(frac, 200);
  assert.deepEqual(weaponFaults(frac, server, [{ who: "the observer", frames: server }]), []);
  assert.deepEqual(weaponFaults(frac, server, [{ who: "the observer", frames: server.map((f) => (f === 2 ? 3 : f)) }]),
    ["the observer's frac fire shows C 0.00 for 0.25, D 0.50 for 0.25 of the server's"]);
  assert.match(weaponFaults(byName("sped"), server, [])[0], /^the server's sped fire shows .* so the fixture is invalid$/);
});
