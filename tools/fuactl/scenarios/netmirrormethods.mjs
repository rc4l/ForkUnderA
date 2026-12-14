// [Kaori-Chani] Four monsters whose rounds call what a mirror must not act on: exit 0 when no
// client's mirror takes a token a spawning block gives and each takes the server's branch.
//
// usage:  node scenarios/netmirrormethods.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callSpecial, PCD, SCRIPT } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { addPlayerStarts, actorRows, who, result } from "../src/netacs.mjs";
import { SNAP_SERVER_CVARS, LEGACY_SERVER_CVARS } from "../src/netplay.mjs";

export const TOKEN = "ZxMethToken", CALL_TOKEN = "ZxMethCallToken", KEY = "ZxMethKey";
export const WRONG = "ZxMethHasnt", TICK_OFF = "ZxMethTickOff";
// [Kaori-Chani] The lanes, a monster each on its own row, a token being what the server gives the
// monster and no client's mirror may take.
export const LANES = [
  // [Kaori-Chani] A spawning block that also calls GiveInventory.
  { name: "give", actor: "ZxMethGive", ed: 20494, mark: "ZxMethGiveMark", y: 384, token: TOKEN },
  // [Kaori-Chani] A block whose A_Jump sits behind FindInventory of a key the server's monster
  // holds and its mirror lacks.
  { name: "find", actor: "ZxMethFind", ed: 20495, mark: "ZxMethHas", y: 640 },
  // [Kaori-Chani] A spawning block that also calls A_GiveInventory.
  { name: "call", actor: "ZxMethCall", ed: 20496, mark: "ZxMethCallMark", y: 512,
    token: CALL_TOKEN },
  // [Kaori-Chani] A block whose A_Jump sits behind the game tic, which a client counts its own,
  // off marking the branch the round doesn't take.
  { name: "tick", actor: "ZxMethTick", ed: 20497, mark: "ZxMethTickOn", y: 768, off: TICK_OFF },
];
export const TOKENS = LANES.filter((l) => l.token).map((l) => l.token);
export const METH_TID = 32, ROUNDS = 20, LEAD_TICS = 350;
// [Kaori-Chani] The server-only scripts each lane starts, and the find and tick lanes' branches,
// and the line each logs.
export const startScript = (lane) => `ZxMethStart_${lane.name}`;
export const doneScript = (lane) => `ZxMethDone_${lane.name}`;
export const HAS_SCRIPT = "ZxMethHasBranch", TICK_SCRIPT = "ZxMethTickBranch";
export const startLog = (lane) => `zxmeth ${lane.name} start`;
export const doneLog = (lane) => `zxmeth ${lane.name} done`;
export const HAS_LOG = "zxmeth has branch", TICK_LOG = "zxmeth tick branch";
// [Kaori-Chani] The tick lane's test, on the server's game tic: true for 3 of every 7, so the
// rounds, 18 tics apart, take both branches.
export const TICK_TEST = "gametic % 7 < 3";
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
const markOf = (name) => LANES.find((l) => l.name === name).mark;

// [Kaori-Chani] A round whose block jumps to H where test holds, logging and spawning the lane's
// marker, else to N, spawning off; the fall-through spawns nothing.
const branchRound = (test, script, name, off) => (i) => `  R${i}:\n    TROO A 6\n`
  + `    TROO A 0 { if (${test}) { return A_Jump(256, "H${i}"); } `
  + `return A_Jump(256, "N${i}"); }\n`
  + `    TROO A 12\n    Goto ${after(i)}\n`
  + `  H${i}:\n    TROO B 0 ACS_NamedExecute("${script}", 0)\n`
  + `    TROO B 4 ${spawn(markOf(name), i)}\n    TROO C 8\n    Goto ${after(i)}\n`
  + `  N${i}:\n    TROO D 4 ${spawn(off, i)}\n    TROO C 8\n    Goto ${after(i)}\n`;

// [Kaori-Chani] A round of each lane, as its LANES entry says, with one marker a round, a jumping
// block's fall-through spawning nothing.
export const ROUND = {
  give: (i) => `  R${i}:\n    TROO A 6\n`
    + `    TROO B 4 { ${spawn(markOf("give"), i)}; GiveInventory("${TOKEN}", 1); }\n`
    + "    TROO C 8\n",
  find: branchRound(`FindInventory("${KEY}")`, HAS_SCRIPT, "find", WRONG),
  call: (i) => `  R${i}:\n    TROO A 6\n`
    + `    TROO B 4 { ${spawn(markOf("call"), i)}; A_GiveInventory("${CALL_TOKEN}", 1); }\n`
    + "    TROO C 8\n",
  tick: branchRound(TICK_TEST, TICK_SCRIPT, "tick", TICK_OFF),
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

export const DECORATE = [...TOKENS, KEY].map(item).join("") + LANES.map(actor).join("")
  + [...LANES.map((l) => l.mark), WRONG, TICK_OFF].map(marker).join("");

export const STRINGS = [...LANES.flatMap((l) => [startLog(l), doneLog(l)]), HAS_LOG, TICK_LOG];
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
  { name: TICK_SCRIPT, type: SCRIPT.CLOSED, code: logLine(2 * LANES.length + 1) },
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

// [Kaori-Chani] What a machine's rows hold: each lane's markers by round, off ones among them, with
// those naming none, the wrong branch's, each token held and made by a client, and the keys.
export function tally(rows) {
  const byToken = () => Object.fromEntries(TOKENS.map((k) => [k, 0]));
  const t = { rounds: Object.fromEntries(LANES.map((l) => [l.name,
    { rounds: Array(ROUNDS).fill(0), stray: 0, off: 0 }])), wrong: 0, held: byToken(),
  made: byToken(), keys: 0 };
  for (const r of rows || []) {
    const lane = LANES.find((l) => l.mark === r.c || (l.off && l.off === r.c));
    if (lane) {
      if (r.c === lane.off) t.rounds[lane.name].off += 1;
      const i = roundOf(r, lane);
      if (i < 0) t.rounds[lane.name].stray += 1;
      else t.rounds[lane.name].rounds[i] += 1;
    }
    if (r.c === WRONG) t.wrong += 1;
    if (TOKENS.includes(r.c)) {
      t.held[r.c] += 1;
      if (!r.netid && !r.mirror) t.made[r.c] += 1;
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

// [Kaori-Chani] The server's faults: a lane not run through, a find round without its key, a tick
// lane on one branch, a lane's token not given, or a marker, which only a client makes.
export function serverFaults(text, t) {
  const faults = [];
  for (const l of LANES)
    if (lineCount(text, startLog(l)) !== 1 || lineCount(text, doneLog(l)) !== 1)
      faults.push(`its ${l.name} lane logged ${lineCount(text, startLog(l))} starts and `
        + `${lineCount(text, doneLog(l))} ends of the rounds, not one each`);
  if (lineCount(text, HAS_LOG) !== ROUNDS)
    faults.push(`its find lane took the key's branch ${lineCount(text, HAS_LOG)} times in `
      + `${ROUNDS} rounds`);
  const on = lineCount(text, TICK_LOG);
  if (on < 1 || on >= ROUNDS)
    faults.push(`its tick lane took the tic's branch ${on} times in ${ROUNDS} rounds, not both`);
  for (const l of LANES.filter((x) => x.token && t.held[x.token] < 1))
    faults.push(`its ${l.name} lane's monster holds no ${l.token}`);
  const marks = LANES.map((l) => made(t.rounds[l.name])).reduce((a, b) => a + b, 0) + t.wrong;
  if (marks)
    faults.push(`it made ${marks} markers, which only a client makes`);
  return faults;
}

// [Kaori-Chani] A client's faults: a token made, a wrong branch's marker, the tic's branch taken
// other than tickOn times, or a lane short of a marker for each server round, rounds off one.
export function clientFaults(t, tickOn) {
  const faults = [];
  for (const k of TOKENS.filter((x) => t.made[x]))
    faults.push(`it made ${t.made[k]} ${k}, which the server's monster alone holds`);
  if (t.wrong)
    faults.push(`it made ${t.wrong} ${WRONG}, the branch the server's key never takes`);
  const tick = t.rounds.tick, tickMade = made(tick) - tick.off;
  if (tickMade !== tickOn)
    faults.push(`it made ${tickMade} ${markOf("tick")} where the server took the tic's branch `
      + `${tickOn} times`);
  for (const l of LANES) {
    const off = offRounds(t.rounds[l.name]);
    if (off.length)
      faults.push(`it made ${made(t.rounds[l.name])} ${l.mark} for the ${l.name} lane's `
        + `${ROUNDS} rounds (${off.join(", ")})`);
  }
  return faults;
}

// [Kaori-Chani] A client's counts for the result line.
export const clientCounts = (t) => `${made(t.rounds.give)} give, ${made(t.rounds.call)} call, `
  + `${made(t.rounds.find)} has, ${t.wrong} hasnt, `
  + `${made(t.rounds.tick)} tick (${made(t.rounds.tick) - t.rounds.tick.off} on), `
  + `${TOKENS.reduce((n, k) => n + t.made[k], 0)} tokens made, ${t.keys} keys`;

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
  const tickOn = lineCount(text, TICK_LOG);
  const named = [];
  for (const m of set.clients) {
    const t = tally(await actorRows(m.c, { all: true, owned: true }));
    faults.push(...clientFaults(t, tickOn).map((f) => `${who(m)}: ${f}`));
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
