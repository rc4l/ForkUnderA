// [Kaori-Chani] Actors whose Death is over in its first tic and jumps on its way, so their mirrors
// have only their last record to go by: exit 0 when each client shows a marker for every state the
// server's Death went through, once, and none for one it didn't. The server's own actors, spawned
// beside each marker, say which way it went.
//
// usage:  node scenarios/netgoneturns.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callSpecial, PCD, SCRIPT } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { addPlayerStarts, actorRows, who, result } from "../src/netacs.mjs";
import { SNAP_SERVER_CVARS } from "../src/netplay.mjs";

// [Kaori-Chani] Each case's Death: a letter is a state that leaves its marker and says so, any
// other word a line of its own, with Go, Far and Quiet the labels it may jump to.
export const CASES = [
  // [Kaori-Chani] A marker, then an A_Jump always taken.
  { name: "jump", death: ["A", "A_Jump(256, \"Go\")", "B", "Stop", "Go:", "C", "Stop"],
    ways: ["AC"] },
  // [Kaori-Chani] Two A_Jumps of one chance, for the ones where only the first was taken.
  { name: "first", death: ["A_Jump(128, \"Go\")", "Stop", "Go:", "A", "A_Jump(128, \"Far\")", "B",
    "Stop", "Far:", "C", "Stop"], ways: ["", "AB", "AC"], needs: "AB" },
  { name: "quiet", death: ["A", "A_Jump(256, \"Quiet\")", "B", "Stop", "Quiet:", "Nothing", "Stop"],
    ways: ["A"] },
  // [Kaori-Chani] A jump no mirror makes itself, taken, and one that isn't before one of two ways.
  { name: "if", death: ["A", "A_JumpIf(health <= 0, \"Go\")", "B", "Stop", "Go:", "C", "Stop"],
    ways: ["AC"] },
  { name: "ways", death: ["A_JumpIf(health > 0, \"Quiet\")", "A",
    "A_Jump(256, \"Go\", \"Far\")", "Stop", "Quiet:", "Nothing", "Stop", "Go:", "B", "Stop",
    "Far:", "C", "Stop"], ways: ["AB", "AC"] },
];
export const LETTERS = ["A", "B", "C"];
export const className = (c) => `ZxTurn${c.name[0].toUpperCase()}${c.name.slice(1)}`;
export const MARK = "ZxTurnMark", SAID = "ZxTurnSaid";
// [Kaori-Chani] The actors of a case, a quarter in a thousand cases short of a way it needs; the
// first half die on their spawn tic, and the rest once their mirrors have stood.
export const SPOTS = 24, SPOT_X = 80, SPOT_DX = 72, ROW_Y = 384, ROW_DY = 96, FIRST_TID = 100;
export const HOLD_TICS = 70, GAP_TICS = 8, SETTLE_TICS = 105;
export const PCD_SPAWN = 149, SCRIPT_NUMBER = 1;
export const spotOf = (c, k) => ({ x: SPOT_X + k * SPOT_DX, y: ROW_Y + c * ROW_DY,
  tid: FIRST_TID + c * SPOTS + k });

const spawns = (cls, flags) => `    TNT1 A 0 A_SpawnItemEx("${cls}", 0, 0, 0, 0, 0, 0, 0, `
  + `${flags})\n`;
// [Kaori-Chani] A Death's lines, in the order given.
export const deathText = (words) => words.map((w) => {
  if (LETTERS.includes(w)) return spawns(SAID + w, "SXF_NOCHECKPOSITION")
    + spawns(MARK + w, "SXF_NOCHECKPOSITION | SXF_CLIENTSIDE");
  if (w.endsWith(":")) return `  ${w}\n`;
  if (w === "Nothing") return "    TNT1 A 0\n";
  return w === "Stop" ? "    Stop\n" : `    TNT1 A 0 ${w}\n`;
}).join("");

const lasting = (name, client) => `Actor ${name}\n{\n${client ? "  +CLIENTSIDEONLY\n" : ""}`
  + "  +NOINTERACTION\n  States\n  {\n  Spawn:\n    TNT1 A 3000\n    Stop\n  }\n}\n";
export const DECORATE = CASES.map((c) => `Actor ${className(c)}
{
  +SOLID
  +SHOOTABLE
  +NOBLOOD
  Radius 16
  Height 32
  Health 10
  States
  {
  Spawn:
    BAR1 A -1
    Stop
  Death:
${deathText(c.death)}  }
}
`).join("\n") + LETTERS.map((l) => lasting(MARK + l, true) + lasting(SAID + l, false)).join("");

const STRINGS = CASES.map(className);
export const spawnAt = (c, k) => {
  const { x, y, tid } = spotOf(c, k);
  return [PCD.PUSHNUMBER, c, PCD.PUSHNUMBER, x * 65536, PCD.PUSHNUMBER, y * 65536,
    PCD.PUSHNUMBER, 0, PCD.PUSHNUMBER, tid, PCD.PUSHNUMBER, 64, PCD_SPAWN, PCD.DROP];
};
export const killAt = (c, k) => callSpecial(SPECIAL.Thing_Destroy, [spotOf(c, k).tid, 0]);
const range = (from, to) => Array.from({ length: to - from }, (_, i) => from + i);
// [Kaori-Chani] The held half spawned, then a column at a time each case's spawn and kill in a
// tic, then the held ones' kills the same way.
export function killCode() {
  const half = SPOTS / 2, cases = CASES.map((_, c) => c);
  const wait = (n) => [PCD.DELAYDIRECT, n];
  return [...cases.flatMap((c) => range(half, SPOTS).flatMap((k) => spawnAt(c, k))),
    ...wait(HOLD_TICS),
    ...range(0, half).flatMap((k) => [...cases.flatMap((c) => [...spawnAt(c, k), ...killAt(c, k)]),
      ...wait(GAP_TICS)]),
    ...range(half, SPOTS).flatMap((k) => [...cases.flatMap((c) => killAt(c, k)),
      ...wait(GAP_TICS)]),
    PCD.TERMINATE];
}
export const READ_TICS = HOLD_TICS + SPOTS * GAP_TICS + SETTLE_TICS;

export function buildGoneTurnsPk3() {
  const m = new UdmfMap();
  m.room(0, 0, 1920, 1024, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8",
    textureceiling: "CEIL3_5", lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 960, y: 128, angle: 90, type: 1 });
  addPlayerStarts(m, [832, 1088, 1216].map((x) => [x, 128]));
  const scripts = [{ number: SCRIPT_NUMBER, type: SCRIPT.CLOSED, code: killCode() }];
  return pk3([{ name: "maps/MAP01.wad",
    data: wad(mapLumps("MAP01", m, { behavior: acsScripts(scripts, STRINGS) })) },
  { name: "decorate.txt", data: DECORATE }]);
}

// [Kaori-Chani] What stands at each spot, by case: the letters of the classes named `prefix`, in
// order, one for each there, and how many stand off every spot.
export function lettersAt(rows, prefix) {
  const at = CASES.map(() => Array(SPOTS).fill(""));
  let off = 0;
  for (const r of rows || []) {
    const letter = String(r.c).startsWith(prefix) ? r.c.slice(prefix.length) : null;
    if (!LETTERS.includes(letter)) continue;
    const c = Math.round((r.y - ROW_Y) / ROW_DY), k = Math.round((r.x - SPOT_X) / SPOT_DX);
    if (at[c]?.[k] === undefined) off++;
    else at[c][k] = [...at[c][k], letter].sort().join("");
  }
  return { at, off };
}

const invalid = (f) => `${f}, so the fixture is invalid`;
// [Kaori-Chani] The server's faults: an actor left, a way no Death can go, or one needed and not
// gone, and a marker, which only a client makes.
export function serverFaults(rows) {
  const { at } = lettersAt(rows, SAID), faults = [];
  const left = (rows || []).filter((r) => STRINGS.includes(r.c)).length;
  if (left) faults.push(invalid(`${left} actors are left`));
  for (const [c, { name, ways, needs }] of CASES.entries()) {
    const odd = at[c].filter((w) => !ways.includes(w));
    if (odd.length) faults.push(invalid(`the ${name} case went by "${odd[0]}"`));
    if (needs && !at[c].includes(needs)) faults.push(invalid(`no ${name} case went by "${needs}"`));
  }
  if ((rows || []).some((r) => String(r.c).startsWith(MARK)))
    faults.push(invalid("it made a marker, which only a client makes"));
  return faults;
}

// [Kaori-Chani] A client's faults: a case's spots whose markers aren't the server's way, by which
// it was and what they showed.
export function clientFaults(rows, said) {
  const { at, off } = lettersAt(rows, MARK), faults = [];
  for (const [c, { name }] of CASES.entries()) {
    const wrong = new Map();
    for (const [k, way] of said.at[c].entries()) {
      if (at[c][k] === way) continue;
      const key = `"${at[c][k]}" where the server's went by "${way}"`;
      wrong.set(key, (wrong.get(key) ?? 0) + 1);
    }
    for (const [key, n] of wrong) faults.push(`the ${name} case left ${key} at ${n} of ${SPOTS}`);
  }
  if (off) faults.push(`${off} markers stand off the spots`);
  return faults;
}

// [Kaori-Chani] How many of each case went each way.
export const waysText = ({ at }) => CASES.map(({ name, ways }, c) => `${name} ` + ways.map((w) =>
  `${at[c].filter((s) => s === w).length} "${w}"`).join(", ")).join("; ");

export async function judgeNetplay(set, label) {
  const sc = set.server.c;
  await cap.exec(sc, `puke ${SCRIPT_NUMBER}`, { quietMs: 100 });
  await cap.waitTics(sc, READ_TICS);
  const rows = await actorRows(sc, { all: true }), said = lettersAt(rows, SAID);
  const faults = serverFaults(rows).map((f) => `${who(set.server)}: ${f}`);
  for (const m of set.clients) {
    faults.push(...clientFaults(await actorRows(m.c, { all: true }), said)
      .map((f) => `${who(m)}: ${f}`));
  }
  const r = result(label, faults, "each client's markers follow the way each Death went");
  return { ...r, line: `${r.line}; the server's: ${waysText(said)}` };
}

const level3 = { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 };
export const CONFIGS = [
  { name: "snap3", players: 1, observers: 1, serverCvars: level3 },
  { name: "snap3ping100loss", players: 1, observers: 1, lag: "100", loss: "5",
    serverCvars: level3 },
];

runScenarioIfMain(import.meta.url, () => ({ name: "netgoneturns", wad: buildGoneTurnsPk3(),
  maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
