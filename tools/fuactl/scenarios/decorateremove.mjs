// [MGOOOOOO] A_RemoveChildren, A_RemoveSiblings and A_RemoveMaster written as Zandronum 3.2.1's mods write them, with no flags, remove any actor, as MM8BDM's Ring Boomerang and Knight Crusher rely on, and with UZDoom's flags they remove what the flags name; exit 0 when each count is right.
//
// usage:  node scenarios/decorateremove.mjs [port]
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, PCD, SCRIPT } from "../src/acs.mjs";
import { runScenarioIfMain, compareEachLaunch, MUTE } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { readEngineLog } from "../src/netplay.mjs";

// [MGOOOOOO] The three kinds a host leads: a decoration, a missile and a monster.
const KINDS = { deco: "+NOBLOCKMAP", shot: "Projectile", monster: "Monster" };
// [MGOOOOOO] Each case: what the host runs and what one of its children runs, and how many of the host and of each kind are left; `flags` ones are UZDoom's form, which 3.2.1 can't read.
export const CASES = [
  { id: "children", host: "A_RemoveChildren(TRUE)", left: { host: 1, deco: 0, shot: 0, monster: 0 } },
  { id: "living", host: "A_RemoveChildren", left: { host: 1, deco: 1, shot: 1, monster: 1 } },
  { id: "siblings", deco: "A_RemoveSiblings(TRUE)", left: { host: 1, deco: 1, shot: 0, monster: 0 } },
  { id: "master", deco: "A_RemoveMaster", left: { host: 0, deco: 1, shot: 1, monster: 1 } },
  { id: "chosen", flags: true, host: "A_RemoveChildren(TRUE, RMVF_MISSILES|RMVF_NOMONSTERS)", left: { host: 1, deco: 1, shot: 0, monster: 1 } },
  { id: "nochoice", flags: true, host: "A_RemoveChildren(TRUE, 0)", left: { host: 1, deco: 1, shot: 1, monster: 0 } },
  { id: "chosenmaster", flags: true, deco: "A_RemoveMaster(RMVF_MISSILES)", left: { host: 1, deco: 1, shot: 1, monster: 1 } },
];
const name = (c, what) => `Zx${c.id}${what}`;
const calls = (code) => (code ? `TNT1 A 1 ${code}` : "TNT1 A 1");

// [MGOOOOOO] What is under test runs on the tenth tic, when each child has its host for its master: a monster by SXF_SETMASTER, which 3.2.1 heeds only of a monster led by one, the others by taking their target.
const actorsOf = (c, k) => [
  `ACTOR ${name(c, "host")} ${30600 + k} { +NOGRAVITY +NOBLOCKMAP Radius 8 Height 16 States { Spawn: TNT1 A 2 | ${Object.keys(KINDS).map((kind) => `TNT1 A 0 A_SpawnItemEx("${name(c, kind)}", 0, 0, 0, 0, 0, 0, 0, SXF_NOCHECKPOSITION|SXF_SETMASTER)`).join(" | ")} | TNT1 A 8 | ${calls(c.host)} | TNT1 A -1 | Stop } }`,
  ...Object.entries(KINDS).map(([kind, props]) => `ACTOR ${name(c, kind)} { ${props} +NOGRAVITY +NOINTERACTION Radius 8 Height 16 Speed 0 Health 100 States { Spawn: TNT1 A 1 | TNT1 A 8 ${kind === "monster" ? "" : "A_RearrangePointers(AAPTR_DEFAULT, AAPTR_TARGET)"} | ${calls(c[kind])} | TNT1 A -1 | Stop } }`),
];

const num = (v) => [PCD.PUSHNUMBER, v];
export function buildPk3({ old = false } = {}) {
  const cases = CASES.filter((c) => !(old && c.flags)), strings = [], str = (s) => { const at = strings.indexOf(s); return at >= 0 ? at : strings.push(s) - 1; };
  const m = new UdmfMap();
  m.room(0, 0, 1024, 512, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 64, y: 64, angle: 0, type: 1 });
  cases.forEach((c, k) => m.thing({ x: 128 + 96 * k, y: 256, angle: 0, type: 30600 + CASES.indexOf(c) }));
  const code = [...num(35), PCD.DELAY];
  for (const c of cases) for (const what of ["host", ...Object.keys(KINDS)])
    code.push(PCD.BEGINPRINT, ...num(str(`zxleft ${c.id} ${what} `)), PCD.PRINTSTRING, ...num(str(name(c, what))), ...num(0), PCD.THINGCOUNTNAME, PCD.PRINTNUMBER, PCD.ENDLOG);
  code.push(PCD.TERMINATE);
  return pk3([{ name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m, { behavior: acsScripts([{ number: 1, type: SCRIPT.OPEN, code }], strings) })) },
    { name: "decorate.txt", data: cases.flatMap((c) => actorsOf(c, CASES.indexOf(c))).join("\n").replaceAll(" | ", "\n") }]);
}

// [MGOOOOOO] What a log's counts say against each case's.
export function judgeLog(log, { old = false } = {}) {
  const got = new Map([...String(log).matchAll(/zxleft (\w+) (\w+) (-?\d+)/g)].map((m) => [`${m[1]} ${m[2]}`, Number(m[3])]));
  return CASES.filter((c) => !(old && c.flags)).map((c) => {
    const off = Object.entries(c.left).filter(([what, want]) => !(old && what === "monster") && got.get(`${c.id} ${what}`) !== want);
    return { ok: !off.length, says: `${c.host || `a child's ${c.deco}`}: ${off.length ? off.map(([what, want]) => `${got.get(`${c.id} ${what}`) ?? "no count"} of the ${what} left, not ${want}`).join(", ") : "right"}` };
  });
}

export async function judgeLaunch(c, inst, label) {
  await cap.waitTics(c, 45);
  const lines = judgeLog(readEngineLog(inst)).map(({ ok, says }) => `${ok ? "PASS" : "FAIL"} ${label} ${says}`);
  return { lines, line: lines.join("\n"), failed: lines.filter((l) => l.startsWith("FAIL")).length };
}

runScenarioIfMain(import.meta.url, () => ({ name: "decorateremove", wad: buildPk3(), maps: ["MAP01"], sides: [{ name: "vk", launchCvars: { ...MUTE } }], judgeLaunch }), compareEachLaunch);
