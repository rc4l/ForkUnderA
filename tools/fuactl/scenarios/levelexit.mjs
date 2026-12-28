// [Doruk-Aksoy] The level exit event (features/level-exit) in single player: exit 0 when every way a map ends a level fires GAMEEVENT_FUA_LEVELEXIT once with the right kind, source, line, player and map, on UDMF, Doom and Hexen
// [Doruk-Aksoy] maps, a held exit resumes to the map, position, skill and flags it had, a refused one leaves its line usable, one held is saved and loaded, sv_fua_nodeathexits makes floor exits plain, and without the GAMEINFO key exits are as before.
//
// usage:  node scenarios/levelexit.mjs [port]
import fs from "node:fs";
import path from "node:path";
import { fileURLToPath } from "node:url";
import { UdmfMap, wad, mapLumps, hexenMapLumps, doomMapLumps, pk3 } from "../src/udmf.mjs";
import { runScenarioIfMain, FREEDOOM2, MUTE } from "../src/template.mjs";
import { launchInstance, stopInstance } from "../src/launch.mjs";
import { attach } from "../src/session.mjs";
import { waitForFile } from "../src/fixtures.mjs";
import { readWorld } from "../src/netdiff.mjs";
import { tempDir } from "../src/tempdir.mjs";
import { DOCS, bccPaths, compileBcs, docExamples } from "../src/docexamples.mjs";
import { readEngineLog } from "../src/netplay.mjs";
import * as cap from "../src/capture.mjs";

export const KIND = { NORMAL: 0, SECRET: 1, MAP: 2, ENDGAME: 3 };
export const SOURCE = { LINE: 0, SCRIPT: 1, BOSS: 2, SECTOR: 3 };
export const ANSWER = { DENY: -1, HOLD: 0, ALLOW: 1, CHANGELEVEL: 2 };
const EXIT = { normal: 243, secret: 244, newMap: 74, endGame: 75, execute: 80, executeResult: 84 };
const KEEPFACING = 1;
const ROOM = { heightfloor: 0, heightceiling: 128, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };
const PITCH = 768;	// from one room's west wall to the next's

const SWITCH = { texturemiddle: "SW1STRTN" };
// [Doruk-Aksoy] MAP01's rooms, each one way to end the level: a west wall's line, a line across the floor, a boss, or a floor.
export const ROOMS = [
  { name: "use", wall: { special: EXIT.normal, arg0: 1, playeruse: true }, side: SWITCH, act: "use", want: { kind: KIND.NORMAL, source: SOURCE.LINE, position: 1, map: "MAP02" } },
  { name: "walk", across: { special: EXIT.secret, arg0: 1, playercross: true }, act: "walk", want: { kind: KIND.SECRET, source: SOURCE.LINE, position: 1, map: "MAP03" } },
  { name: "shoot", wall: { special: EXIT.newMap, arg0: 3, arg1: 1, arg2: 1, impact: true }, side: SWITCH, act: "shoot", want: { kind: KIND.MAP, source: SOURCE.LINE, position: 1, flags: KEEPFACING, map: "MAP03" } },
  { name: "endgame", wall: { special: EXIT.endGame, playeruse: true }, side: SWITCH, act: "use", want: { kind: KIND.ENDGAME, source: SOURCE.LINE, map: "" } },
  { name: "execute", wall: { special: EXIT.execute, arg0: 15, playeruse: true, repeatspecial: true }, side: SWITCH, act: "use", want: { kind: KIND.NORMAL, source: SOURCE.SCRIPT, map: "MAP02" } },
  { name: "executeresult", wall: { special: EXIT.executeResult, arg0: 15, playeruse: true, repeatspecial: true }, side: SWITCH, act: "use", want: { kind: KIND.NORMAL, source: SOURCE.SCRIPT, map: "MAP02" } },
  { name: "bossflag", boss: 20601, act: "kill", want: { kind: KIND.NORMAL, source: SOURCE.BOSS, map: "MAP02" } },
  { name: "bossaction", boss: 20602, act: "kill", want: { kind: KIND.SECRET, source: SOURCE.BOSS, map: "MAP03" } },
  { name: "brain", boss: 20603, act: "kill", want: { kind: KIND.NORMAL, source: SOURCE.BOSS, map: "MAP02" } },
  { name: "damagefloor", floor: 75, act: "stand", health: 25, everyTic: true, want: { kind: KIND.NORMAL, source: SOURCE.SECTOR, map: "MAP02" } },
  { name: "deathexit", floor: 0x8200, act: "stand", everyTic: true, want: { kind: KIND.NORMAL, source: SOURCE.SECTOR, map: "MAP02" } },
  { name: "deathsecret", floor: 0x8300, act: "stand", everyTic: true, want: { kind: KIND.SECRET, source: SOURCE.SECTOR, map: "MAP03" } },
];
// [Doruk-Aksoy] The Doom-format map's lines, by Doom's numbers, and its damage floor; and the Hexen-format map's one line, which no translator reads.
export const DOOM_ROOMS = [
  { name: "doom use", wall: { special: 11 }, side: SWITCH, act: "use", want: { kind: KIND.NORMAL, source: SOURCE.LINE, map: "MAP02" } },
  { name: "doom walk", across: { special: 52 }, act: "walk", want: { kind: KIND.NORMAL, source: SOURCE.LINE, map: "MAP02" } },
  { name: "doom floor", floor: 11, act: "stand", health: 25, everyTic: true, want: { kind: KIND.NORMAL, source: SOURCE.SECTOR, map: "MAP02" } },
];
export const HEXEN_ROOMS = [
  { name: "hexen use", wall: { special: EXIT.normal, arg0: 1, playeruse: true }, side: SWITCH, act: "use", want: { kind: KIND.NORMAL, source: SOURCE.LINE, position: 1, map: "MAP02" } },
];
export const bossTid = (i) => 100 + i;
// [Doruk-Aksoy] What script 13 does for each number, and the exit each asks for.
export const SCRIPTED = [
  { how: 1, name: "Exit_Normal", want: { kind: KIND.NORMAL, position: 1, map: "MAP02" } },
  { how: 2, name: "Exit_Secret", want: { kind: KIND.SECRET, position: 1, map: "MAP03" } },
  { how: 3, name: "Teleport_NewMap", want: { kind: KIND.MAP, position: 1, flags: KEEPFACING, map: "MAP03" } },
  { how: 4, name: "Teleport_EndGame", want: { kind: KIND.ENDGAME, map: "" } },
  { how: 5, name: "ChangeLevel", want: { kind: KIND.MAP, position: 1, flags: KEEPFACING, skill: 1, map: "MAP03" } },
  { how: 6, name: "ChangeLevel of no map", want: { kind: KIND.ENDGAME, map: "" } },
];

// [Doruk-Aksoy] A row of closed rooms after the start's, each room's exit line index noted, or -1.
export function buildRooms(rooms) {
  const m = new UdmfMap();
  const plain = { texturemiddle: "STARTAN2" };
  m.room(0, 0, 512, 512, ROOM, () => ({ side: plain }));
  m.thing({ x: 128, y: 256, angle: 90, type: 1 });
  const lines = rooms.map((r, i) => {
    const x = (i + 1) * PITCH;
    const first = m.lines.length;
    const s = m.room(x, 0, x + 512, 512, { ...ROOM, ...(r.floor ? { special: r.floor } : {}) },
      (edge) => ({ side: edge === "west" && r.side ? r.side : plain, line: edge === "west" && r.wall ? r.wall : {} }));
    if (r.boss) m.thing({ x: x + 256, y: 256, angle: 0, type: r.boss, id: bossTid(i) });
    if (r.across) return m.opening(x + 160, 0, x + 160, 512, s, s, {}, {}, r.across);
    return r.wall ? first : -1;
  });
  return { map: m, lines };
}

// [Doruk-Aksoy] The maps exits lead to: a start for position 0 facing north and one for position 1 facing east.
export function buildNext() {
  const m = new UdmfMap();
  m.room(0, 0, 512, 512, ROOM, () => ({ side: { texturemiddle: "BROWN1" } }));
  m.thing({ x: 128, y: 256, angle: 90, type: 1 });
  m.thing({ x: 384, y: 256, angle: 0, type: 1, arg0: 1 });
  return m;
}

const boss = (name, ednum, flags, death) => `actor ${name} ${ednum}
{
  Health 1000
  Radius 20
  Height 56
  Monster
  ${flags}
  States
  {
  Spawn:
    POSS A -1
    Stop
  Death:
    POSS H 2
    POSS L -1 ${death}
    Stop
  }
}
`;
export const DECORATE = [boss("ZxFlagBoss", 20601, "+E2M8BOSS", "A_BossDeath"), boss("ZxActionBoss", 20602, "", "A_BossDeath"), boss("ZxBrain", 20603, "", "A_BrainDie")].join("");

const fixture = () => fs.readFileSync(fileURLToPath(new URL("../fixtures/levelexit/lexit.o", import.meta.url)));
// [Doruk-Aksoy] `script` is an event script fua_eventscript lists for exits alone.
export const mapinfo = (key, script = null) => `${key ? `gameinfo\n{\n\tfua_levelexitevents = true\n${script ? `\tfua_eventscript = "${script}", "GAMEEVENT_FUA_LEVELEXIT"\n` : ""}}\n` : ""}${["MAP01", "MAP02", "MAP03", "MAP04", "MAP05"].map((name, i) => `map ${name} "${name}"
{
	levelnum = ${i + 1}
	next = "MAP02"
	secretnext = "MAP03"
	nointermission
	e2m8special
	specialaction_exitlevel
	specialaction = "ZxActionBoss", "Exit_Secret", 0
}
`).join("")}`;

// [Doruk-Aksoy] The map the guide's examples run on: a use switch, and two imps for the one that counts kills.
export const GUIDE_ROOMS = [ROOMS[0], { name: "imp", boss: 3001 }, { name: "imp", boss: 3001 }];

// [Doruk-Aksoy] An example of docs/modding/acs/Level_exits.html compiled as { name, data }, or null when no zt-bcc is found.
export function guideLibrary(name, paths = bccPaths(), compile = compileBcs) {
  if (!fs.existsSync(paths.exe)) return null;
  const example = docExamples(fs.readFileSync(path.join(DOCS, "Level_exits.html"), "utf8")).find((e) => e.library === name);
  return { name, data: compile(example.code, name, tempDir("fua-exitguide-"), paths) };
}

// [Doruk-Aksoy] `key` sets GAMEINFO's fua_levelexitevents, `library` ({ name, data }) is the event script loaded, null for none, over `rooms`.
export function buildLevelExitPk3({ key = true, library = { name: "lexit", data: fixture() }, rooms = ROOMS } = {}) {
  const next = buildNext();
  return pk3([
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", buildRooms(rooms).map)) },
    { name: "maps/MAP02.wad", data: wad(mapLumps("MAP02", next)) },
    { name: "maps/MAP03.wad", data: wad(mapLumps("MAP03", next)) },
    { name: "maps/MAP04.wad", data: wad(doomMapLumps("MAP04", buildRooms(DOOM_ROOMS).map)) },
    { name: "maps/MAP05.wad", data: wad(hexenMapLumps("MAP05", buildRooms(HEXEN_ROOMS).map)) },
    { name: "decorate.txt", data: DECORATE },
    { name: "mapinfo.txt", data: mapinfo(key, library && library.name === "lexit" ? "ZxLevelExit" : null) },
    ...(library ? [{ name: `acs/${library.name}.o`, data: library.data }, { name: "LOADACS.txt", data: `${library.name}\n` }] : []),
  ]);
}

// [Doruk-Aksoy] Each line the fixture logged with this tag, as the numbers and the map it names.
export function reports(text, tag = "zxexit") {
  const line = new RegExp(`${tag} kind (-?\\d+) source (-?\\d+) held (-?\\d+) position (-?\\d+) flags (-?\\d+) skill (-?\\d+) line (-?\\d+) player (-?\\d+) tid (-?\\d+) map <([^>]*)>`, "g");
  return [...String(text).matchAll(line)].map((m) => {
    const [kind, source, held, position, flags, skill, at, player, tid] = m.slice(1, 10).map(Number);
    return { kind, source, held, position, flags, skill, line: at, player, tid, map: m[10] };
  });
}
export const resumes = (text) => [...String(text).matchAll(/zxresume (-?\d+)/g)].map((m) => Number(m[1]));

// [Doruk-Aksoy] What differs between a report and what was wanted, unnamed facts at their values for a plain exit.
export function reportFaults(what, got, want) {
  if (!got) return [`${what}: no event`];
  const full = { position: 0, flags: 0, skill: -1, line: -1, player: 0, tid: 0, ...want };
  return Object.entries(full).filter(([k, v]) => got[k] !== v).map(([k, v]) => `${what}: ${k} ${JSON.stringify(got[k])}, not ${JSON.stringify(v)}`);
}

// [Doruk-Aksoy] One room's events: its first as wanted, and one alone unless its floor asks every tic.
export function roomFaults(room, text, want) {
  const got = reports(text);
  const faults = reportFaults(room.name, got[0], want);
  if (/zxwrong/.test(text)) faults.push(`${room.name}: the event's arguments differ from fua_LevelExitInfo, or it resumed inside the event`);
  if (room.everyTic ? got.length < 2 : got.length > 1) faults.push(`${room.name}: ${got.length} events, not ${room.everyTic ? "one a tic" : "one"}`);
  return faults;
}

const exec = (c, text, quietMs = 60) => cap.exec(c, text, { quietMs });
const say = (c, text) => cap.exec(c, text, { quietMs: 250 });
const mapOf = async (c) => (await c.rpc("sim.tic").catch(() => ({})))?.map;

async function enter(c, map) {
  await cap.exec(c, `map ${map}`, cap.SLOW_COMMAND);
  await cap.waitInLevel(c);
  await cap.waitTics(c, 5);
}
// [Doruk-Aksoy] Starts `map` afresh, with the event script answering `answer` from here on.
async function start(c, map, answer) {
  await enter(c, map);
  await exec(c, `puke 10 ${answer}`);
  await cap.waitTics(c, 2);
}

// [Doruk-Aksoy] Does one room's act from where the player stands for it, and returns what the console said; the player is taken out of the room after.
async function act(c, rooms, i, { leave = true } = {}) {
  const room = rooms[i], x = (i + 1) * PITCH;
  const heard = cap.listen(c);
  if (room.health) { await exec(c, `puke 19 ${room.health}`); await cap.waitTics(c, 2); }
  await c.rpc("player.setpos", { x: x + (room.act === "walk" ? 220 : room.act === "use" ? 40 : 100), y: 256, z: 0, angle: 180, pitch: 0 });
  await cap.waitTics(c, 3);
  if (room.act === "use" || room.act === "shoot" || room.act === "walk") {
    const button = { use: "use", shoot: "attack", walk: "forward" }[room.act];
    await exec(c, `+${button}`);
    // [Doruk-Aksoy] A pistol held 14 tics fires again, and a held exit's line is still there to be shot.
    await cap.waitTics(c, room.act === "walk" ? 14 : 4);
    await exec(c, `-${button}`);
  } else if (room.act === "kill") await exec(c, `puke 14 ${bossTid(i)}`);
  await cap.waitTics(c, room.health ? 40 : 14);
  if (leave) await c.rpc("player.setpos", { x: 128, y: 256, z: 0, angle: 90, pitch: 0 }).catch(() => {});
  await cap.sleep(120);
  heard.off();
  return heard.text();
}

// [Doruk-Aksoy] Waits until the level is `map` and settled, and returns what script 18 says of the player there.
async function arrived(c, map) {
  const deadline = Date.now() + 20000;
  while ((await mapOf(c)) !== map && Date.now() < deadline) await cap.sleep(100);
  await cap.waitInLevel(c);
  await cap.waitTics(c, 5);
  const m = /zxhere skill (\d+) health (-?\d+) angle (-?\d+) x (-?\d+)/.exec(await say(c, "puke 18"));
  return { map: await mapOf(c), skill: Number(m?.[1]), health: Number(m?.[2]), angle: Number(m?.[3]), x: Number(m?.[4]) };
}
// [Doruk-Aksoy] The player's start in the next map for a position, in script 18's terms.
const STAND = { 0: { x: 128 }, 1: { x: 384 } };
export function arrivalFaults(what, got, want) {
  // [Doruk-Aksoy] A player who walked over the exit line may still be walking, so a start spot is met within 64 units.
  return Object.entries(want).filter(([k, v]) => (k === "x" ? !(Math.abs(got.x - v) <= 64) : got[k] !== v)).map(([k, v]) => `${what}: arrived with ${k} ${got[k]}, not ${v}`);
}

// [Doruk-Aksoy] The texture on a MAP01 exit line's wall now.
const switchShows = async (c, map, line) => (await readWorld(c)).sides.find((s) => s.i === map.lines[line].sidefront)?.mid;

// [Doruk-Aksoy] Every room and every scripted exit held in turn on the maps of each format, the level going on through all of them.
export async function judgeEvents(c) {
  const faults = [];
  for (const [map, rooms] of [["MAP01", ROOMS], ["MAP04", DOOM_ROOMS], ["MAP05", HEXEN_ROOMS]]) {
    const { lines } = buildRooms(rooms);
    await start(c, map, ANSWER.HOLD);
    for (let i = 0; i < rooms.length; i++) {
      const room = rooms[i], byLine = room.want.source === SOURCE.LINE;
      const text = await act(c, rooms, i);
      faults.push(...roomFaults(room, text, { ...room.want, held: i > 0 ? 1 : 0, line: byLine ? lines[i] : -1,
        ...(room.act === "kill" ? { player: -1, tid: bossTid(i) } : {}) }));
      if ((await mapOf(c)) !== map) { faults.push(`${room.name}: the level ended though its exit was held`); break; }
      if (room.name === "deathexit" || room.name === "deathsecret") {
        const m = /health (-?\d+)/.exec(await say(c, "puke 18"));
        if (!(Number(m?.[1]) > 0)) faults.push(`${room.name}: the player died though the exit was held`);
      }
      if (room.health) { await exec(c, "puke 19 100"); await cap.waitTics(c, 2); }
    }
  }
  await start(c, "MAP01", ANSWER.HOLD);
  for (const s of SCRIPTED) {
    const text = await say(c, `puke 13 ${s.how}`);
    faults.push(...roomFaults(s, text, { ...s.want, source: SOURCE.SCRIPT, held: s.how > 1 ? 1 : 0 }));
    if (!text.includes(`zxran on ${s.how}`)) faults.push(`${s.name}: the script that asked did not run on`);
  }
  return faults;
}

// [Doruk-Aksoy] Holding, resuming, refusing and replacing, by what the level and its lines do.
export async function judgeAnswers(c) {
  const faults = [];
  const at = (name) => ROOMS.findIndex((r) => r.name === name);
  const { map, lines } = buildRooms(ROOMS);
  const say1 = async (text, want, what) => { const got = resumes(await say(c, text)); if (got[0] !== want) faults.push(`${what}: fua_ResumeLevelExit returned ${got[0]}, not ${want}`); };

  // [Doruk-Aksoy] A one-time switch used twice while held: two events, the switch back each time; then resumed.
  await start(c, "MAP01", ANSWER.HOLD);
  await say1("puke 12", 0, "with nothing held");
  for (const n of [1, 2]) {
    const text = await act(c, ROOMS, at("use"));
    faults.push(...roomFaults(ROOMS[at("use")], text, { ...ROOMS[at("use")].want, held: n - 1, line: lines[at("use")] }).map((f) => `use ${n} of a one-time switch: ${f}`));
    await cap.waitTics(c, 45);
    if ((await switchShows(c, map, lines[at("use")])) !== "SW1STRTN") faults.push(`use ${n} of a one-time switch: it did not pop back`);
  }
  const info = reports(await say(c, "puke 11"), "zxinfo")[0];
  faults.push(...reportFaults("the held exit", info, { ...ROOMS[at("use")].want, held: 1, line: lines[at("use")] }));
  await cap.waitTics(c, 70);
  if ((await mapOf(c)) !== "MAP01") faults.push("the held exit ended the level by itself");
  let heard = cap.listen(c);
  await exec(c, "puke 12");
  faults.push(...arrivalFaults("a resumed switch", await arrived(c, "MAP02"), { map: "MAP02", ...STAND[1] }));
  heard.off();
  const unloads = [...heard.text().matchAll(/zxunload held (\d) resumed (\d)/g)].map((m) => `${m[1]}${m[2]}`);
  if (unloads.join() !== "00") faults.push(`UNLOADING ran ${unloads.length} times over the resume, reading held and resumed ${unloads.join()}, not once with 00`);
  if (resumes(heard.text())[0] !== 1) faults.push("fua_ResumeLevelExit did not return true for a held exit");

  // [Doruk-Aksoy] ChangeLevel's skill, position and facing; the player faced west, and the start faces east.
  await start(c, "MAP01", ANSWER.HOLD);
  await say(c, "puke 13 5");
  await c.rpc("player.setpos", { x: 128, y: 256, z: 0, angle: 180, pitch: 0 });
  await cap.waitTics(c, 3);
  await exec(c, "puke 12");
  faults.push(...arrivalFaults("a resumed ChangeLevel", await arrived(c, "MAP03"), { map: "MAP03", skill: 1, angle: 128, ...STAND[1] }));

  // [Doruk-Aksoy] Refused: the level and the line stay, and the secret exit held before is still the one resumed.
  await start(c, "MAP01", ANSWER.HOLD);
  await say(c, "puke 13 2");
  await exec(c, `puke 10 ${ANSWER.DENY}`);
  await cap.waitTics(c, 2);
  for (const name of ["use", "shoot"]) for (const n of [1, 2]) {
    const got = reports(await act(c, ROOMS, at(name)));
    if (got.length !== 1) faults.push(`${name} ${n} of a refused line: ${got.length} events, not one`);
    const shows = await switchShows(c, map, lines[at(name)]);
    if (shows !== "SW1STRTN") faults.push(`${name} ${n} of a refused line: its switch shows ${shows}`);
  }
  await exec(c, "puke 12");
  faults.push(...arrivalFaults("a resume after refusals", await arrived(c, "MAP03"), { map: "MAP03" }));

  // [Doruk-Aksoy] A second hold replaces the first; allowed exits end the level at once.
  await start(c, "MAP01", ANSWER.HOLD);
  await say(c, "puke 13 2");
  await say(c, "puke 13 1");
  await exec(c, "puke 12");
  faults.push(...arrivalFaults("a second hold", await arrived(c, "MAP02"), { map: "MAP02", ...STAND[1] }));
  await start(c, "MAP01", ANSWER.ALLOW);
  await act(c, ROOMS, at("walk"), { leave: false });
  faults.push(...arrivalFaults("an allowed line", await arrived(c, "MAP03"), { map: "MAP03", ...STAND[1] }));

  // [Doruk-Aksoy] A handler that ends the level itself: its map, and no second event.
  await start(c, "MAP01", ANSWER.CHANGELEVEL);
  heard = cap.listen(c);
  await exec(c, "puke 13 1");
  faults.push(...arrivalFaults("a handler's own ChangeLevel", await arrived(c, "MAP03"), { map: "MAP03" }));
  heard.off();
  if (reports(heard.text()).length !== 1) faults.push(`a handler's own ChangeLevel: ${reports(heard.text()).length} events, not one`);

  // [Doruk-Aksoy] changemap while held: at once, no event, nothing held after.
  await start(c, "MAP01", ANSWER.HOLD);
  await say(c, "puke 13 2");
  heard = cap.listen(c);
  await exec(c, "changemap MAP02");
  faults.push(...arrivalFaults("changemap while held", await arrived(c, "MAP02"), { map: "MAP02" }));
  heard.off();
  if (reports(heard.text()).length) faults.push("changemap fired the event");
  await say1("puke 12", 0, "after changemap");

  // [Doruk-Aksoy] The rotation changed while an exit is held: the resume follows it.
  for (const line of ["clearmaplist", "addmap MAP02", "addmap MAP03", "addmap MAP05", "sv_maprotation 1"]) await exec(c, line);
  await start(c, "MAP01", ANSWER.HOLD);
  await say(c, "puke 13 1");
  await exec(c, "puke 17 3");
  await cap.waitTics(c, 2);
  const rotated = reports(await say(c, "puke 11"), "zxinfo")[0];
  if (rotated?.map !== "MAP05") faults.push(`after a changed rotation the held exit leads to ${rotated?.map}, not MAP05`);
  await exec(c, "puke 12");
  faults.push(...arrivalFaults("a changed rotation", await arrived(c, "MAP05"), { map: "MAP05" }));
  await exec(c, "sv_maprotation 0");
  await exec(c, "clearmaplist");
  return faults;
}

// [Doruk-Aksoy] Floor exits: a death exit kills only as it happens, and with sv_fua_nodeathexits no floor hurts anyone.
export async function judgeFloors(c) {
  const faults = [];
  const at = (name) => ROOMS.findIndex((r) => r.name === name);
  for (const plain of [0, 1]) {
    await exec(c, `sv_fua_nodeathexits ${plain}`);
    await start(c, "MAP01", ANSWER.HOLD);
    await exec(c, "puke 19 77");
    await act(c, ROOMS, at("deathexit"));
    await exec(c, "puke 12");
    // [Doruk-Aksoy] A player killed by the exit starts the next map anew with 100 health.
    faults.push(...arrivalFaults(`a death exit with sv_fua_nodeathexits ${plain}`, await arrived(c, "MAP02"), { map: "MAP02", health: plain ? 77 : 100 }));
  }
  await start(c, "MAP01", ANSWER.HOLD);
  await exec(c, "puke 19 77");
  const room = { ...ROOMS[at("damagefloor")], health: 0 };
  const rooms = ROOMS.map((r) => (r.name === "damagefloor" ? room : r));
  faults.push(...roomFaults(room, await act(c, rooms, at("damagefloor")), { ...room.want, held: 0 }).map((f) => `sv_fua_nodeathexits: ${f}`));
  await exec(c, "puke 12");
  faults.push(...arrivalFaults("a plain damage floor", await arrived(c, "MAP02"), { map: "MAP02", health: 77 }));
  await exec(c, "sv_fua_nodeathexits 0");
  return faults;
}

// [Doruk-Aksoy] Without the key, or with no event script: each exit ends the level at once, and no event is logged.
export async function judgePlain(c, { events }) {
  const faults = [];
  const at = (name) => ROOMS.findIndex((r) => r.name === name);
  for (const [name, map] of [["use", "MAP02"], ["walk", "MAP03"], ["shoot", "MAP03"], ["bossflag", "MAP02"], ["bossaction", "MAP03"], ["brain", "MAP02"], ["damagefloor", "MAP02"], ["deathexit", "MAP02"], ["deathsecret", "MAP03"]]) {
    if (events) await start(c, "MAP01", ANSWER.HOLD);
    else await enter(c, "MAP01");
    // [Doruk-Aksoy] No fixture script runs without the library, so only what needs none is done there.
    if (!events && ["kill"].includes(ROOMS[at(name)].act)) continue;
    const text = await act(c, ROOMS, at(name), { leave: false });
    if (reports(text).length) faults.push(`${name}: an event fired`);
    const deadline = Date.now() + 15000;
    while ((await mapOf(c)) !== map && Date.now() < deadline) await cap.sleep(100);
    if ((await mapOf(c)) !== map) faults.push(`${name}: the level is ${await mapOf(c)}, not ${map}`);
    await cap.waitInLevel(c);
  }
  return faults;
}

// [Doruk-Aksoy] A script waiting with an exit held, saved: loaded here and in a fresh launch it resumes to the same place; a save with nothing held forgets the one held now.
async function judgeSave(c, dir) {
  const faults = [];
  const file = (name) => path.join(dir, `${name}.zds`).replace(/\\/g, "/");
  await start(c, "MAP01", ANSWER.HOLD);
  await say(c, `save "${file("nothing")}"`);
  await waitForFile(file("nothing"), 30000);
  await say(c, "puke 13 1");
  await exec(c, "puke 16 175");
  await say(c, `save "${file("held")}"`);
  await waitForFile(file("held"), 30000);
  await cap.exec(c, `load "${file("nothing")}"`, cap.SLOW_COMMAND);
  await cap.waitInLevel(c);
  const none = reports(await say(c, "puke 11"), "zxinfo")[0];
  if (none?.held !== 0) faults.push(`a save made with nothing held loaded with held ${none?.held}`);
  faults.push(...await judgeLoad(c, file("held"), "loaded in the session that saved it"));
  return { faults, held: file("held") };
}
async function judgeLoad(c, file, what) {
  await cap.exec(c, `load "${file}"`, cap.SLOW_COMMAND);
  await cap.waitInLevel(c);
  const info = reports(await say(c, "puke 11"), "zxinfo")[0];
  return [...reportFaults(`${what}, the held exit`, info, { kind: KIND.NORMAL, source: SOURCE.SCRIPT, held: 1, position: 1, map: "MAP02" }),
    ...arrivalFaults(`${what}, resumed by the script that waited`, await arrived(c, "MAP02"), { map: "MAP02", ...STAND[1] })];
}

// [Doruk-Aksoy] Every log in a folder, since the engine adds the date to the name it is given.
export const readLogs = (dir) => fs.readdirSync(dir).map((f) => fs.readFileSync(path.join(dir, f), "latin1")).join("");

// [Doruk-Aksoy] Starts the engine's own log, the only text a mid-screen Print reaches, and returns a reader of it.
export async function logPrints(c) {
  const dir = tempDir("fua-exitprints-");
  await cap.exec(c, `logfile "${path.join(dir, "log").replaceAll("\\", "/")}"`, cap.SLOW_COMMAND);
  return () => readLogs(dir);
}

// [Doruk-Aksoy] Each example of the guide, alone in an engine on MAP01: what using the exit switch does with it.
const useExit = (c) => act(c, GUIDE_ROOMS, 0, { leave: false });
async function reaches(c, map, seconds) {
  const deadline = Date.now() + seconds * 1000;
  while ((await mapOf(c)) !== map && Date.now() < deadline) await cap.sleep(100);
  return (await mapOf(c)) === map;
}
const stays = async (c, tics, what) => { await cap.waitTics(c, tics); const at = await mapOf(c); return at === "MAP01" ? [] : [`${what}: the level is ${at}`]; };
const ends = async (c, seconds, what) => ((await reaches(c, "MAP02", seconds)) ? [] : [`${what}: MAP02 not reached in ${seconds} s`]);
const says = (text, want, what) => (want.test(text) ? [] : [`${what}: the console does not say ${want}`]);
export const GUIDE = {
  async fuaexlog(c) {
    const line = buildRooms(GUIDE_ROOMS).lines[0];
    return [...says(await useExit(c), new RegExp(`exit of kind 0 from source 0, line ${line}, player 0, to MAP02`), "the log"), ...await ends(c, 10, "a logged exit")];
  },
  async fuaexit(c) {
    await useExit(c);
    const faults = await stays(c, 70, "under the scoreboard");
    await useExit(c);
    return [...faults, ...await stays(c, 105, "after a second use"), ...await ends(c, 15, "after ten seconds")];
  },
  async fuavote(c) { await useExit(c); return ends(c, 5, "a lone player's vote"); },
  async fuahalf(c) {
    const prints = await logPrints(c);
    await useExit(c);
    const faults = [...says(prints(), /Kill 1 more to leave/, "the refusal"), ...await stays(c, 35, "with every monster alive")];
    await cap.exec(c, "kill monsters", cap.SLOW_COMMAND);
    await cap.waitTics(c, 40);
    await useExit(c);
    return [...faults, ...await ends(c, 10, "with the monsters dead")];
  },
  async fuahard(c) {
    const skill = async () => Number(/"?skill"? is "?(\d+)/.exec(await say(c, "skill"))?.[1]);
    const before = await skill();
    await useExit(c);
    const faults = await ends(c, 10, "the harder exit");
    await cap.waitInLevel(c);
    const after = await skill();
    return after === before + 1 ? faults : [...faults, `the next map has skill ${after} after ${before}`];
  },
};

// [Doruk-Aksoy] What an engine that could not go on was doing: its state, and its console's last lines.
async function lastWords(c, inst, readLog) {
  if (!inst) return "";
  const state = c ? JSON.stringify(await c.rpc("sim.tic").catch((e) => e.message)) : "no bridge";
  let log = "";
  try { log = readLog(inst).trim().split(/\r?\n/).slice(-8).join(" | "); } catch { /* the folder has no log */ }
  return ` (state ${state}; log ends ${log})`;
}

// [Doruk-Aksoy] The launches, which --config picks from.
export const RUNS = ["events", "answers", "floors", "save", "restart", "keyoff", "noscript", "guide"].map((name) => ({ name }));

// [Doruk-Aksoy] Every launch and what it judges, each its own PASS or FAIL line; the save's fresh launch follows the one that made it.
export async function compareLevelExit({ port = 7797, engine, configs = RUNS } = {}, deps = {}) {
  const { launch = launchInstance, stop = stopInstance, connect = attach, readLog = readEngineLog, guide = guideLibrary } = deps;
  const dir = tempDir("fua-levelexit-");
  const lines = [];
  let failed = 0, held = null;
  const wanted = (name) => configs.some((r) => r.name === name);
  const run = async (name, passed, pk3Data, judge, at = port) => {
    // [Doruk-Aksoy] Named for what it holds, since a save loads only beside files of the names it was made with.
    const file = path.join(dir, `levelexit-${pk3Data.length}.pk3`);
    fs.writeFileSync(file, pk3Data);
    let faults;
    let c = null, inst = null;
    try {
      inst = await launch({ engine, port: at, iwad: FREEDOOM2, map: "MAP01", extraArgs: ["-file", file], cvars: { ...MUTE, sv_nomonsters: 0, fua_render_in_background: 1 } });
      c = await connect(inst);
      await cap.waitInLevel(c);
      faults = await judge(c);
    } catch (e) { faults = [`${e.message}${await lastWords(c, inst, readLog)}`]; } finally { if (c) c.close(); if (inst) await stop(inst); }
    if (faults.length) failed++;
    lines.push(faults.length ? `FAIL ${name}: ${faults.join("; ")}` : `PASS ${name}: ${passed}`);
  };
  const on = buildLevelExitPk3();
  if (wanted("events")) await run("events", `${ROOMS.length + DOOM_ROOMS.length + HEXEN_ROOMS.length} rooms on three map formats and ${SCRIPTED.length} scripted exits each fired the event as they should and were held`, on, judgeEvents);
  if (wanted("answers")) await run("answers", "held exits resumed as asked for, refused ones left their lines, and a handler's own exit, changemap and a changed rotation went where they should", on, judgeAnswers);
  if (wanted("floors")) await run("floors", "a death exit killed only as it happened, and sv_fua_nodeathexits made floor exits hurt nobody", on, judgeFloors);
  if (wanted("save")) await run("save", "a held exit came back with its waiting script, and a save without one held nothing", on, async (c) => { const r = await judgeSave(c, dir); held = r.held; return r.faults; });
  if (held && wanted("restart")) await run("restart", "the held exit came back in a fresh launch", on, (c) => judgeLoad(c, held, "loaded in a fresh launch"));
  if (wanted("keyoff")) await run("keyoff", "without the key no exit fired the event and each ended the level", buildLevelExitPk3({ key: false }), (c) => judgePlain(c, { events: true }));
  if (wanted("noscript")) await run("noscript", "with the key and no event script each exit ended the level", buildLevelExitPk3({ library: null }), (c) => judgePlain(c, { events: false }));
  if (wanted("guide")) {
    // [Doruk-Aksoy] Two engines at a time, each example in one of its own, since two event scripts would answer the same exit.
    const names = Object.keys(GUIDE);
    const lane = async (at) => {
      for (let name = names.shift(); name; name = names.shift()) {
        const library = guide(name);
        if (!library) lines.push(`SKIP guide ${name}: no zt-bcc (set FUACTL_BCC)`);
        else await run(`guide ${name}`, "the example does what the page says", buildLevelExitPk3({ library, rooms: GUIDE_ROOMS }), async (c) => { await enter(c, "MAP01"); return GUIDE[library.name](c); }, at);
      }
    };
    await Promise.all([lane(port), lane(port + 1)]);
  }
  return { lines, failed };
}
compareLevelExit.judgedAlone = true;

runScenarioIfMain(import.meta.url, () => ({ name: "levelexit", configs: RUNS }), compareLevelExit);
