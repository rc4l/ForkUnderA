// [Doruk-Aksoy] sv_fua_weaponanimspeed and fua_MinAnimTics (features/subtic): exit 0 when each test gun, fired with the button held for WINDOW
// tics, shoots exactly its case's count. An 8-tic Fire loop scales with the speed; at speed 20 the default minimum holds a run to 1 tic and
// fua_MinAnimTics "Fire", 4 holds it to 4; a gun whose author wrote a half-tic loop keeps it. A build without the feature shoots every gun at speed 1,
// and one without the minimum shoots 2.5 times a tic at speed 20.
//
// usage:  node scenarios/subticweapon.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, AcsScript, PCD, SCRIPT } from "../src/acs.mjs";
import { runScenarioIfMain, compareEachLaunch, MUTE } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";

// [Doruk-Aksoy] Two 4-tic Fire frames and a 0-tic refire, so a held gun shoots every CYCLE tics at speed 1.
export const CYCLE = 8;
// [Doruk-Aksoy] 320 tics is a whole number of cycles in every case (8, 6.4, 10, 4, 1, 4 and 0.5 tics).
export const WINDOW = 320;
export const STRINGS = ["sw", " ", "ZxStShot"];
const S = Object.fromEntries(STRINGS.map((s, i) => [s, i]));

// [Doruk-Aksoy] Each case's gun, speed and cycle in tics.
export const CASES = [
  { gun: "ZxStGun", speed: 1, cycle: 8 },
  { gun: "ZxStGun", speed: 1.25, cycle: 6.4 },
  { gun: "ZxStGun", speed: 0.8, cycle: 10 },
  { gun: "ZxStGun", speed: 2, cycle: 4 },
  { gun: "ZxStGun", speed: 20, cycle: 1, what: "the default minimum of 1 tic" },
  { gun: "ZxStGunMin4", speed: 20, cycle: 4, what: "fua_MinAnimTics \"Fire\", 4" },
  { gun: "ZxStGunMin4", speed: 1.25, cycle: 6.4, what: "fua_MinAnimTics above its minimum" },
  { gun: "ZxStGunQuick", speed: 1, cycle: 0.5, what: "its author's own half-tic loop" },
];
export const shotsOf = (k) => Math.round(WINDOW / k.cycle);

const gun = (name, parent, fire, extra = "") => `actor ${name} : ${parent}
{
${extra}\tstates
\t{
\tFire:
${fire}
\t\tPISG A 0 A_ReFire
\t\tgoto Ready
\t}
}`;

export const DECORATE = `actor ZxStShot : Inventory
{
\tInventory.MaxAmount 1000000
}
actor ZxStGun : Weapon
{
\tWeapon.SelectionOrder 1
\tWeapon.AmmoUse 0
\t+WEAPON.NOAUTOFIRE
\t+WEAPON.CHEATNOTWEAPON
\tstates
\t{
\tReady:
\t\tPISG A 1 A_WeaponReady
\t\tloop
\tDeselect:
\t\tPISG A 1 A_Lower
\t\tloop
\tSelect:
\t\tPISG A 1 A_Raise
\t\tloop
\tFire:
\t\tPISG B ${CYCLE / 2} A_GiveInventory("ZxStShot", 1)
\t\tPISG C ${CYCLE / 2}
\t\tPISG A 0 A_ReFire
\t\tgoto Ready
\t}
}
${gun("ZxStGunMin4", "ZxStGun", `\t\tPISG B ${CYCLE / 2} A_GiveInventory("ZxStShot", 1)\n\t\tPISG C ${CYCLE / 2}`, '\tfua_MinAnimTics "Fire", 4\n')}
${gun("ZxStGunQuick", "ZxStGun", '\t\tPISG B 0.25 A_GiveInventory("ZxStShot", 1)\n\t\tPISG C 0.25')}`;

const shots = () => [PCD.BEGINPRINT, PCD.PUSHNUMBER, S.sw, PCD.PRINTSTRING, PCD.PUSHNUMBER, S[" "], PCD.PRINTSTRING,
  PCD.PUSHNUMBER, S.ZxStShot, PCD.CHECKINVENTORY, PCD.PRINTNUMBER, PCD.ENDLOG];

// [Doruk-Aksoy] Script 1, puked while the button is held: the shots so far, then again WINDOW tics later.
export const script1 = (at) => new AcsScript().emit(...shots(), PCD.DELAYDIRECT, WINDOW, ...shots(), PCD.TERMINATE).words(at);

export function buildWeaponPk3() {
  const m = new UdmfMap();
  m.room(0, 0, 512, 512, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 },
    () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 256, y: 64, angle: 90, type: 1 });
  const behavior = acsScripts([{ code: script1, type: SCRIPT.CLOSED, number: 1 }], STRINGS);
  return pk3([{ name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m, { behavior })) }, { name: "decorate.txt", data: Buffer.from(DECORATE, "latin1") }]);
}

export function readShots(text) {
  return [...String(text).matchAll(/(?:^|\n)sw (\d+)/g)].map((m) => Number(m[1]));
}

export const caseName = (k) => `${k.gun} at speed ${k.speed}${k.what ? ` (${k.what})` : ""}`;

export function caseFaults(k, counts) {
  if (counts.length < 2) return [`logged ${counts.length} shot counts, not 2`];
  const got = counts[1] - counts[0], want = shotsOf(k);
  return got === want ? [] : [`${caseName(k)} shot ${got} times in ${WINDOW} tics, not ${want}`];
}

export async function judgeCase(c, label, k) {
  await cap.exec(c, `sv_fua_weaponanimspeed ${k.speed}`);
  await cap.exec(c, `give ${k.gun}`);
  await cap.waitTics(c, 2);
  await cap.exec(c, `use ${k.gun}`);
  await cap.waitTics(c, 40);
  await cap.exec(c, "+attack");
  // [Doruk-Aksoy] A few cycles first, so the reads fall in a steady refire loop.
  await cap.waitTics(c, 3 * CYCLE * 2);
  const heard = cap.listen(c);
  await cap.exec(c, "puke 1", { quietMs: 60 });
  await cap.waitTics(c, WINDOW + 10);
  heard.off();
  await cap.exec(c, "-attack");
  const faults = caseFaults(k, readShots(heard.text()));
  return { line: faults.length ? `FAIL ${label}: ${faults.join("; ")}` : `PASS ${label}: ${caseName(k)} shot ${shotsOf(k)} times in ${WINDOW} tics`, failed: faults.length ? 1 : 0 };
}

// [Doruk-Aksoy] One launch per case, so each starts its gun from rest.
export async function compareCases(opts) {
  const lines = [];
  let failed = 0;
  for (const [i, k] of CASES.entries()) {
    const side = { name: `case${i + 1}`, launchCvars: { ...MUTE } };
    const r = await compareEachLaunch({ ...opts, name: `subticweapon-${i + 1}`, wad: buildWeaponPk3(), maps: ["MAP01"], sides: [side], judgeLaunch: (c, inst, label) => judgeCase(c, label, k) });
    lines.push(...r.lines);
    failed += r.failed;
  }
  return { lines, failed };
}

runScenarioIfMain(import.meta.url, () => ({ name: "subticweapon", maps: ["MAP01"] }), compareCases);
