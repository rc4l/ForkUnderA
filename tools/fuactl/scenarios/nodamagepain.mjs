// [MGOOOOOO] A +NODAMAGE target blasted again and again: exit 0 when it enters its Pain state on each blast and still never dies, which it stopped doing while AActor::TakeSpecialDamage kept the NODAMAGE check uzdoom@d940c6a2e moved into P_DamageMobj.
//
// usage:  node scenarios/nodamagepain.mjs [port]
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { runScenarioIfMain, compareEachLaunch } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";

// [MGOOOOOO] The target is not a monster, like MM8BDM v6c's shield hitboxes; its pain and its death each give the player an item, and the blaster beside it explodes every 10 tics, enough to kill it in three blasts were it not NODAMAGE.
export const DECORATE = `actor ZXPainHit : Inventory
{
  Inventory.MaxAmount 1000000
}
actor ZXNoDamageDied : Inventory
{
}
actor ZXNoDamageTarget 31118
{
  +SOLID
  +SHOOTABLE
  +NODAMAGE
  +NOBLOOD
  Health 100
  PainChance 256
  Radius 16
  Height 56
  States
  {
  Spawn:
    TNT1 A -1
    Stop
  Pain:
    TNT1 A 0 A_RadiusGive("ZXPainHit", 4096, RGF_PLAYERS | RGF_NOSIGHT, 1)
    Goto Spawn
  Death:
    TNT1 A 0 A_RadiusGive("ZXNoDamageDied", 4096, RGF_PLAYERS | RGF_NOSIGHT, 1)
    Stop
  }
}
actor ZXNoDamageBlaster 31119
{
  +NOINTERACTION
  States
  {
  Spawn:
    TNT1 A 10
    TNT1 A 0 A_Explode(40, 96, 0)
    Loop
  }
}
`;

export function buildNoDamagePainWad() {
  const m = new UdmfMap();
  m.room(0, 0, 512, 768, { heightfloor: 0, heightceiling: 192, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5",
    lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 256, y: 128, angle: 90, type: 1 });
  m.thing({ x: 256, y: 640, angle: 270, type: 31118 });
  m.thing({ x: 256, y: 608, angle: 270, type: 31119 });
  return wad([...mapLumps("MAP01", m), { name: "DECORATE", data: DECORATE }]);
}

export const SIDES = [{ name: "vk", noGl: true }];

// [MGOOOOOO] An item's amount from printinv's line for it, 0 when the player has none.
export function itemAmount(text, item) {
  const m = new RegExp(`${item} #\\d+ \\((\\d+)/`).exec(String(text));
  return m ? Number(m[1]) : 0;
}

// [MGOOOOOO] A blast lands every 10 tics for at least 75 tics: the target must have felt several, and never died.
export function judgeNoDamagePain(label, { hits, died }) {
  if (died) return { line: `FAIL ${label}: the NODAMAGE target died, so its blasts did damage`, failed: 1 };
  if (hits < 3) return { line: `FAIL ${label}: the NODAMAGE target entered its Pain state ${hits} time(s) while blasted every 10 tics`, failed: 1 };
  return { line: `PASS ${label}: the NODAMAGE target entered its Pain state ${hits} times and never died`, failed: 0 };
}

export async function judgeLaunch(c, inst, label) {
  await c.rpc("sim.resume", {}).catch(() => {});
  await cap.waitTics(c, 75);
  const text = await cap.exec(c, "printinv", { quietMs: 400 });
  return judgeNoDamagePain(label, { hits: itemAmount(text, "ZXPainHit"), died: itemAmount(text, "ZXNoDamageDied") > 0 });
}

runScenarioIfMain(import.meta.url, () => ({ name: "nodamagepain", wad: buildNoDamagePainWad(), maps: ["MAP01"], sides: SIDES, judgeLaunch }),
  compareEachLaunch);
