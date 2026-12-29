// [Doruk-Aksoy] Sub-tic speeds on the player's own body (features/subtic): exit 0 when a player stepped a tic at a time shows its walking, attack and
// pain frames for exactly as long as its speeds say. One launch plays DoomPlayer's stock times, one a class with fua_AnimSpeed on See, Missile and
// Pain, and one the stock class given the same speeds by ACS on the player; Melee, which nothing speeds, keeps its time in all three. A build
// without the feature fails to load the class.
//
// usage:  node scenarios/subticplayer.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callFunc, AcsScript, PCD, SCRIPT } from "../src/acs.mjs";
import { runScenarioIfMain, compareEachLaunch, MUTE } from "../src/template.mjs";
import { runsOf } from "./subticmonsters.mjs";
import * as cap from "../src/capture.mjs";

const SET_ANIM_SPEED = 24120;
export const STRINGS = ["See", "Missile", "Pain"];
const S = Object.fromEntries(STRINGS.map((s, i) => [s, i]));
export const TRACE = 620;

// [Doruk-Aksoy] DoomPlayer's frames at speed 1: one 4-tic frame a walking letter; a shot shows Melee's F 6 then Missile's E 12; pain G 4 twice.
// [Doruk-Aksoy] The weapon's code pointer sets F mid-tic, before the body counts down its own tics, so F 6 shows 5 reads.
const STOCK = { walk: { A: 4, B: 4, C: 4, D: 4 }, melee: { F: 5 }, attack: { E: 12 }, pain: { G: 8 } };
const SPED = { walk: { A: 2, B: 2, C: 2, D: 2 }, melee: { F: 5 }, attack: { E: 24 }, pain: { G: 4 } };
const SPEEDS = [["See", 2], ["Missile", 0.5], ["Pain", 2]];

export const DECORATE = `actor ZxPlainPlayer : DoomPlayer\n{\n\tPlayer.DisplayName "ZxPlain"\n}\n` +
  `actor ZxQuickPlayer : DoomPlayer\n{\n\tPlayer.DisplayName "ZxQuick"\n${SPEEDS.map(([p, v]) => `\tfua_AnimSpeed "${p}", ${v}\n`).join("")}}\n`;
const MAPINFO = `gameinfo\n{\n\tplayerclasses = "ZxPlainPlayer", "ZxQuickPlayer"\n}\nmap MAP01 "Player"\n{\n}\n`;

// [Doruk-Aksoy] Each launch: its player class, whether ACS speeds the player, and the times it must show.
export const SIDES = [
  { name: "plain", launchCvars: { ...MUTE, playerclass: "ZxPlain" }, cls: "ZxPlainPlayer", acs: false, times: STOCK },
  { name: "class", launchCvars: { ...MUTE, playerclass: "ZxQuick" }, cls: "ZxQuickPlayer", acs: false, times: SPED },
  { name: "acs", launchCvars: { ...MUTE, playerclass: "ZxPlain" }, cls: "ZxPlainPlayer", acs: true, times: SPED },
];

// [Doruk-Aksoy] The player sent to its Pain state, since the harness's god mode refuses any damage.
const pain = [PCD.PUSHNUMBER, 0, PCD.PUSHNUMBER, S.Pain, PCD.PUSHNUMBER, 0, PCD.SETACTORSTATE, PCD.DROP];
// [Doruk-Aksoy] 1: the player in pain three times, 30 tics apart; 2: the player's own See, Missile and Pain speeds.
const SCRIPTS = [
  (at) => new AcsScript().emit(...pain, PCD.DELAYDIRECT, 30, ...pain, PCD.DELAYDIRECT, 30, ...pain, PCD.TERMINATE).words(at),
  (at) => new AcsScript().emit(...SPEEDS.flatMap(([p, v]) => [...callFunc(SET_ANIM_SPEED, [S[p], v * 65536]), PCD.DROP]), PCD.TERMINATE).words(at),
];

// [Doruk-Aksoy] The console commands at each tic of the trace: walking, three single shots, then the pain script.
export const INPUTS = { 0: ["+forward"], 240: ["-forward"], 260: ["+attack"], 262: ["-attack"], 340: ["+attack"], 342: ["-attack"], 420: ["+attack"], 422: ["-attack"], 500: ["puke 1"] };

export function buildPlayerPk3() {
  const m = new UdmfMap();
  m.room(0, 0, 4096, 512, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 },
    () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 64, y: 256, angle: 0, type: 1 });
  const behavior = acsScripts(SCRIPTS.map((code, i) => ({ code, type: SCRIPT.CLOSED, number: i + 1 })), STRINGS);
  return pk3([{ name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m, { behavior })) }, { name: "decorate.txt", data: Buffer.from(DECORATE, "latin1") },
    { name: "mapinfo.txt", data: Buffer.from(MAPINFO, "latin1") }]);
}

// [Doruk-Aksoy] A run is whole when the frame after it is the one its sequence goes on to: walking letters in turn, Melee into Missile, Missile and pain back to standing or walking.
const FOLLOWS = { A: ["B"], B: ["C"], C: ["D"], D: ["A"], F: ["E"], E: ["A", "B", "C", "D"], G: ["A", "B", "C", "D"] };
const ENOUGH = { walk: 8, melee: 3, attack: 3, pain: 2 };
// [Doruk-Aksoy] Where in the trace each group is judged: walking only while walking, so a step into standing is not one.
const SPANS = { walk: [0, 240], melee: [240, 500], attack: [240, 500], pain: [500, TRACE] };

// [Doruk-Aksoy] What is wrong with the player's trace against the times its launch must show.
export function playerFaults(side, letters, classes) {
  const faults = [];
  if (!classes.every((c) => c === side.cls)) faults.push(`the player is ${[...new Set(classes)].join(", ")}, not ${side.cls}`);
  for (const [group, times] of Object.entries(side.times)) {
    const [from, to] = SPANS[group];
    const runs = runsOf(letters.slice(from, to));
    const whole = runs.filter((r) => r.letter in times && !r.first && r.next !== null && FOLLOWS[r.letter].includes(r.next));
    if (whole.length < ENOUGH[group]) faults.push(`showed ${whole.length} whole ${group} frames, not ${ENOUGH[group]} or more`);
    const wrong = whole.filter((r) => r.len !== times[r.letter]);
    if (wrong.length) faults.push(`${group}: ${wrong.slice(0, 4).map((r) => `${r.letter} ${r.len} tics, not ${times[r.letter]}`).join(", ")}`);
  }
  return faults;
}

export async function judgeLaunch(c, inst, label, { side }) {
  await cap.waitTics(c, 5);
  if (side.acs) await cap.exec(c, "puke 2", { quietMs: 60 });
  await cap.waitTics(c, 3);
  // [Doruk-Aksoy] Held tics, not the bridge's pause, so each input lands in the tic it is given.
  await cap.exec(c, "fua_debug_holdtics 1", { quietMs: 60 });
  const letters = [], classes = [];
  for (let t = 0; t < TRACE; t++) {
    for (const cmd of INPUTS[t] || []) await cap.exec(c, cmd, { quietMs: 60 });
    await cap.stepTic(c);
    const rows = (await c.rpc("world.actors", { all: 1, players: 1, limit: 4096 }))?.actors || [];
    const me = rows.find((r) => r.player === 0);
    letters.push(String(me?.sprite || "?").slice(-1));
    classes.push(me?.c ?? "none");
  }
  await cap.exec(c, "fua_debug_holdtics 0", { quietMs: 60 });
  const faults = playerFaults(side, letters, classes);
  return { line: faults.length ? `FAIL ${label}: ${faults.join("; ")}` : `PASS ${label}: the player's walking, attack and pain frames showed exactly its speeds' times`, failed: faults.length ? 1 : 0 };
}

runScenarioIfMain(import.meta.url, () => ({ name: "subticplayer", wad: buildPlayerPk3(), maps: ["MAP01"], sides: SIDES, judgeLaunch }), compareEachLaunch);
