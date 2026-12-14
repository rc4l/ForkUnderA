// [Kaori-Chani] Two monsters whose rounds call Actor methods a mirror must not act on: exit 0 when
// no client's mirror takes the inventory a spawning block gives and each client takes the branch
// the server's FindInventory picks, one marker a round, which a record brings.
//
// usage:  node scenarios/netmirrormethods.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callSpecial, PCD, SCRIPT } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { addPlayerStarts, actorRows, who, result } from "../src/netacs.mjs";
import { SNAP_SERVER_CVARS, LEGACY_SERVER_CVARS } from "../src/netplay.mjs";

// [Kaori-Chani] The lanes: a spawning block that also calls GiveInventory, and a block whose
// A_Jump sits behind FindInventory of a key the server's monster holds and its mirror lacks.
export const LANES = [
  { name: "give", actor: "ZxMethGive", ed: 20494, mark: "ZxMethGiveMark", y: 384 },
  { name: "find", actor: "ZxMethFind", ed: 20495, mark: "ZxMethHas", y: 640 },
];
export const TOKEN = "ZxMethToken", KEY = "ZxMethKey", WRONG = "ZxMethHasnt";
export const METH_TID = 32, ROUNDS = 20, LEAD_TICS = 350;
// [Kaori-Chani] The server-only scripts each lane starts, and the find lane's branch, and the line
// each logs.
export const startScript = (lane) => `ZxMethStart_${lane.name}`;
export const doneScript = (lane) => `ZxMethDone_${lane.name}`;
export const HAS_SCRIPT = "ZxMethHasBranch";
export const startLog = (lane) => `zxmeth ${lane.name} start`;
export const doneLog = (lane) => `zxmeth ${lane.name} done`;
export const HAS_LOG = "zxmeth has branch";
// [Kaori-Chani] A round's tics on the server, and those past the rounds' end the judge waits for
// the servers' last lines.
export const ROUND_TICS = 18, MORE = 350;
export const ROOM = [1024, 1024], LANE_X = 256;
// [Kaori-Chani] How far ahead of its lane's monster each round's marker spawns, a step a round,
// so a client's markers name their rounds.
export const STEP = 8;

const spawn = (mark, i) => `A_SpawnItemEx("${mark}", ${STEP * i}, 0, 0, 0, 0, 0, 0, `
  + "SXF_NOCHECKPOSITION | SXF_CLIENTSIDE)";
const after = (i) => (i + 1 < ROUNDS ? `R${i + 1}` : "Done");

// [Kaori-Chani] A round of each lane. Give: a spawning block gives the monster a token. Find: the
// key held, the block jumps to H, whose marker is the round's; the fall-through spawns nothing.
export const ROUND = {
  give: (i) => `  R${i}:\n    TROO A 6\n`
    + `    TROO B 4 { ${spawn(LANES[0].mark, i)}; GiveInventory("${TOKEN}", 1); }\n`
    + "    TROO C 8\n",
  find: (i) => `  R${i}:\n    TROO A 6\n`
    + `    TROO A 0 { if (FindInventory("${KEY}")) { return A_Jump(256, "H${i}"); } `
    + `return A_Jump(256, "N${i}"); }\n`
    + `    TROO A 12\n    Goto ${after(i)}\n`
    + `  H${i}:\n    TROO B 0 ACS_NamedExecute("${HAS_SCRIPT}", 0)\n`
    + `    TROO B 4 ${spawn(LANES[1].mark, i)}\n    TROO C 8\n    Goto ${after(i)}\n`
    + `  N${i}:\n    TROO D 4 ${spawn(WRONG, i)}\n    TROO C 8\n    Goto ${after(i)}\n`,
};

const rounds = (lane) => Array.from({ length: ROUNDS }, (_, i) => ROUND[lane.name](i)).join("");
// [Kaori-Chani] The find lane's monster is given its key as it wakes, before the lead-in.
const wake = (lane) => (lane.name === "find" ? `    TROO A 0 A_GiveInventory("${KEY}", 1)\n` : "");

const marker = (name) => `
Actor ${name}
{
  +CLIENTSIDEONLY
  +NOINTERACTION
  States
  {
  Spawn:
    TNT1 A 3000
    Stop
  }
}
`;

const item = (name) => `
Actor ${name} : Inventory
{
  Inventory.MaxAmount ${ROUNDS}
}
`;

// [Kaori-Chani] Each lane wakes on a puke, waits out the lead-in, runs its rounds once and holds.
const actor = (lane) => `
Actor ${lane.actor} ${lane.ed}
{
  Monster
  Radius 16
  Height 56
  Health 1000
  +LOOKALLAROUND
  States
  {
  Spawn:
    TROO A 2 A_Look
    Loop
  See:
${wake(lane)}    TROO A ${LEAD_TICS}
    TROO A 0 ACS_NamedExecute("${startScript(lane)}", 0)
${rounds(lane)}  Done:
    TROO A 0 ACS_NamedExecute("${doneScript(lane)}", 0)
    TROO A -1
    Stop
  }
}
`;

export const DECORATE = item(TOKEN) + item(KEY) + LANES.map(actor).join("")
  + [...LANES.map((l) => l.mark), WRONG].map(marker).join("");

export const STRINGS = [...LANES.flatMap((l) => [startLog(l), doneLog(l)]), HAS_LOG];
const logLine = (i) => [PCD.BEGINPRINT, PCD.PUSHNUMBER, i, PCD.PRINTSTRING, PCD.ENDLOG,
  PCD.TERMINATE];

// [Kaori-Chani] Script 1, puked on the server, wakes the lanes; the named ones only log.
export const SCRIPTS = [
  { number: 1, type: SCRIPT.CLOSED,
    code: [...callSpecial(SPECIAL.Thing_Activate, [METH_TID]), PCD.TERMINATE] },
  ...LANES.flatMap((l, k) => [
    { name: startScript(l), type: SCRIPT.CLOSED, code: logLine(2 * k) },
    { name: doneScript(l), type: SCRIPT.CLOSED, code: logLine(2 * k + 1) }]),
  { name: HAS_SCRIPT, type: SCRIPT.CLOSED, code: logLine(2 * LANES.length) },
];

export function buildMethodsMap() {
  const m = new UdmfMap();
  m.room(0, 0, ROOM[0], ROOM[1], { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8",
    textureceiling: "CEIL3_5", lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 640, y: 512, angle: 180, type: 1 });
  addPlayerStarts(m, [[640, 384], [640, 640], [768, 512]]);
  for (const lane of LANES)
    m.thing({ x: LANE_X, y: lane.y, angle: 0, type: lane.ed, id: METH_TID, dormant: true });
  return m;
}

export function buildMethodsPk3() {
  const behavior = acsScripts(SCRIPTS, STRINGS);
  return pk3([
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", buildMethodsMap(), { behavior })) },
    { name: "decorate.txt", data: DECORATE },
  ]);
}

// [Kaori-Chani] How often a machine's console shows a line.
export const lineCount = (text, line) => String(text || "").split(line).length - 1;

// [Kaori-Chani] A marker's round, from its distance to its lane's monster, or -1 where that names
// none.
export function roundOf(row, lane) {
  const step = Math.hypot(row.x - LANE_X, row.y - lane.y) / STEP;
  const i = Math.round(step);
  return (Math.abs(step - i) < 0.25 && i >= 0 && i < ROUNDS) ? i : -1;
}

// [Kaori-Chani] What a machine's rows hold: each lane's markers by round with those naming none,
// the wrong branch's markers, and the tokens and keys, those a client made apart.
export function tally(rows) {
  const t = { rounds: Object.fromEntries(LANES.map((l) => [l.name,
    { rounds: Array(ROUNDS).fill(0), stray: 0 }])), wrong: 0, tokens: 0, madeTokens: 0, keys: 0 };
  for (const r of rows || []) {
    const lane = LANES.find((l) => l.mark === r.c);
    if (lane) {
      const i = roundOf(r, lane);
      if (i < 0) t.rounds[lane.name].stray += 1;
      else t.rounds[lane.name].rounds[i] += 1;
    }
    if (r.c === WRONG) t.wrong += 1;
    if (r.c === TOKEN) {
      t.tokens += 1;
      if (!r.netid && !r.mirror) t.madeTokens += 1;
    }
    if (r.c === KEY) t.keys += 1;
  }
  return t;
}

// [Kaori-Chani] A lane's markers, all told.
const made = (m) => m.rounds.reduce((a, b) => a + b, 0) + m.stray;

// [Kaori-Chani] A lane's rounds without one marker, as "rN xC", and the markers naming no round.
export function offRounds(m) {
  const off = m.rounds.map((c, i) => [i, c]).filter(([, c]) => c !== 1)
    .map(([i, c]) => `r${i} x${c}`);
  if (m.stray) off.push(`${m.stray} in no round`);
  return off;
}

// [Kaori-Chani] The server's faults: a lane not run once through, a find round that missed its
// key, no token given, or a marker, which only a client makes.
export function serverFaults(text, t) {
  const faults = [];
  for (const l of LANES)
    if (lineCount(text, startLog(l)) !== 1 || lineCount(text, doneLog(l)) !== 1)
      faults.push(`its ${l.name} lane logged ${lineCount(text, startLog(l))} starts and `
        + `${lineCount(text, doneLog(l))} ends of the rounds, not one each`);
  if (lineCount(text, HAS_LOG) !== ROUNDS)
    faults.push(`its find lane took the key's branch ${lineCount(text, HAS_LOG)} times in `
      + `${ROUNDS} rounds`);
  if (t.tokens < 1)
    faults.push(`its give lane's monster holds no ${TOKEN}`);
  const marks = LANES.map((l) => made(t.rounds[l.name])).reduce((a, b) => a + b, 0) + t.wrong;
  if (marks)
    faults.push(`it made ${marks} markers, which only a client makes`);
  return faults;
}

// [Kaori-Chani] A client's faults: a token it made, a wrong branch's marker, or a lane without one
// marker for each of the server's rounds, with the rounds off one.
export function clientFaults(t) {
  const faults = [];
  if (t.madeTokens)
    faults.push(`it made ${t.madeTokens} ${TOKEN}, which the server's monster alone holds`);
  if (t.wrong)
    faults.push(`it made ${t.wrong} ${WRONG}, the branch the server's key never takes`);
  for (const l of LANES) {
    const off = offRounds(t.rounds[l.name]);
    if (off.length)
      faults.push(`it made ${made(t.rounds[l.name])} ${l.mark} for the ${l.name} lane's `
        + `${ROUNDS} rounds (${off.join(", ")})`);
  }
  return faults;
}

// [Kaori-Chani] A client's counts for the result line.
export const clientCounts = (t) => `${made(t.rounds.give)} give, ${made(t.rounds.find)} has, `
  + `${t.wrong} hasnt, ${t.madeTokens} tokens made, ${t.keys} keys`;

// [Kaori-Chani] Each lane's monster's net id on the server, by lane name, 0 where none stands.
export function laneIds(rows) {
  return Object.fromEntries(LANES.map((l) => [l.name,
    (rows || []).find((r) => (r.c === l.actor) && r.netid)?.netid || 0]));
}

export async function judgeNetplay(set, label) {
  const sc = set.server.c;
  const heard = cap.listen(sc);
  await cap.exec(sc, "puke 1", { quietMs: 100 });
  const end = LEAD_TICS + ROUNDS * ROUND_TICS + MORE;
  const done = () => LANES.every((l) => lineCount(heard.text(), doneLog(l)));
  for (let t = 0; t < end && !done(); t += 5)
    await cap.waitTics(sc, 5);
  await cap.waitTics(sc, 35);
  const text = heard.text();
  heard.off();
  const serverRows = await actorRows(sc, { all: true, owned: true });
  const faults = serverFaults(text, tally(serverRows)).map((f) => `${who(set.server)}: ${f}`);
  const named = [];
  for (const m of set.clients) {
    const t = tally(await actorRows(m.c, { all: true, owned: true }));
    faults.push(...clientFaults(t).map((f) => `${who(m)}: ${f}`));
    named.push(`${who(m)} ${clientCounts(t)}`);
  }
  const r = result(label, faults, `no client acts on a method, ${ROUNDS} rounds a lane`);
  const ids = laneIds(serverRows);
  return { ...r, line: `${r.line}; ${named.join("; ")}; lane ids: `
    + `${LANES.map((l) => `${l.name} ${ids[l.name]}`).join(", ")}` };
}

// [Kaori-Chani] Legacy as the control, each client's copy server-handled, then level 3.
export const CONFIGS = [
  { name: "legacy", players: 1, observers: 1, serverCvars: LEGACY_SERVER_CVARS },
  { name: "snap3", players: 1, observers: 1,
    serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 } },
];

runScenarioIfMain(import.meta.url, () => ({ name: "netmirrormethods", wad: buildMethodsPk3(),
  maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
