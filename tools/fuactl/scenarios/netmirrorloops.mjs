// [Doruk-Aksoy] Actors looping by a jump only the server judges, each with a client-side spawner somewhere in its loop: exit 0 when every client makes each pass's effects once,
// [Doruk-Aksoy] whichever frame spawns them, a drawn one, a zero-tic one before the jump, or one leading the label it goes back to.
//
// usage:  node scenarios/netmirrorloops.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callFunc, ACSF, PCD, SCRIPT } from "../src/acs.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { addPlayerStarts, actorRows, who, result } from "../src/netacs.mjs";
import { readEngineLog, SNAP_SERVER_CVARS } from "../src/netplay.mjs";

export const MARK = "NmlMark", TICKET = "NmlTicket", LOOPING = "Looping", ENDING = "Ending";
export const HURT = 100, PASSES = 20, LEAD_TICS = 105, SETTLE_TICS = 35, MORE = 350;
export const LANE_X = 256, ROOM = [1024, 1792];
const FX = `A_SpawnItemEx("${MARK}", 0, 0, 0, 0, 0, 0, 0, SXF_NOCHECKPOSITION | SXF_CLIENTSIDE)`;
// [Doruk-Aksoy] The tests a mirror can't make: an inventory's and an expression's.
const HELD = `A_JumpIfInventory("${TICKET}", 1, "${LOOPING}")`, HALE = `A_JumpIf(health > ${HURT}, "${LOOPING}")`;

// [Doruk-Aksoy] Each lane: its loop's frames after the Looping label, the tics of one pass and the marks each makes; `rest` where the frame after the jump never ends, `closed` where its own Loop does without one.
export const LANES = [
  { name: "frozen", loop: ["BAL1 AAA 4", `BAL1 AAA 0 ${FX}`, `BAL1 A 1 ${HELD}`], lap: 12, marks: 3 },
  { name: "zero", loop: ["BAL1 A 6", `BAL1 A 0 ${FX}`, `BAL1 A 1 ${HELD}`], lap: 6, marks: 1 },
  { name: "lead", loop: [`BAL1 A 0 ${FX}`, "BAL1 A 6", `BAL1 A 1 ${HELD}`], lap: 6, marks: 1 },
  { name: "drawn", loop: [`BAL1 A 6 ${FX}`, `BAL1 A 1 ${HELD}`], lap: 6, marks: 1 },
  { name: "long", loop: [`BAL1 A 12 ${FX}`, `BAL1 A 1 ${HALE}`], lap: 12, marks: 1 },
  { name: "ticks", loop: [`BAL1 AAA 1 ${FX}`, `BAL1 A 1 ${HELD}`], lap: 3, marks: 3 },
  { name: "second", loop: ["BAL1 A 4", `BAL1 A 4 ${FX}`, `BAL1 A 1 ${HELD}`], lap: 8, marks: 1 },
  { name: "instant", loop: [`BAL1 A 6 ${FX}`, `BAL1 A 0 ${HELD}`], lap: 6, marks: 1 },
  { name: "block", loop: ["BAL1 A 6", `BAL1 A 1 { ${FX}; return ${HELD}; }`], lap: 6, marks: 1 },
  { name: "rest", loop: [`BAL1 A 6 ${FX}`, `BAL1 A 1 ${HELD}`], lap: 6, marks: 1, rest: true },
  // [Doruk-Aksoy] A mirror walks on into the long frame past a zero-tic jump before the pass's event comes.
  { name: "passed", loop: [`BAL1 A 0 ${FX}`, "BAL1 A 4", `BAL1 A 0 ${HELD}`], lap: 4, marks: 1 },
  { name: "quick", loop: ["BAL1 A 3", `BAL1 A 0 ${FX}`, `BAL1 A 0 ${HELD}`], lap: 3, marks: 1 },
  // [Doruk-Aksoy] A random stay, its passes counted down by the ticket each spends, as no script knows their tics; its second may be lost, read as the first the mirror walked into on a stay of its own.
  { name: "random", loop: [`BAL1 A 0 ${FX}`, "BAL1 A random(4, 8)", `BAL1 A 0 A_TakeInventory("${TICKET}", 1)`, `BAL1 A 0 ${HELD}`], lap: 8, marks: 1, spends: true, loses: 1 },
  // [Doruk-Aksoy] The two shapes that worked before, kept as guards against an effect made twice.
  { name: "three", loop: [`BAL1 AAA 4 ${FX}`, `BAL1 A 1 ${HELD}`], lap: 12, marks: 3 },
  { name: "chain", loop: [`BAL1 A 6 ${FX}`, "Loop"], lap: 6, marks: 1, closed: true },
].map((l, k) => ({ ...l, actor: `Nml${l.name[0].toUpperCase()}${l.name.slice(1)}`, y: 128 + 128 * k, k }));

export const startScript = (lane) => `NmlStart_${lane.name}`, endScript = (lane) => `NmlEnd_${lane.name}`;
export const endLog = (lane) => `nml end ${lane.name};`;
// [Doruk-Aksoy] The tics a lane's script waits before making its loop's test fail, inside its last pass whether the script first runs on the tic the loop began or the next, so that pass ends whole.
export const delayOf = (lane) => lane.lap * PASSES - 2;
export const wantOf = (lane) => lane.marks * PASSES;

export const decorateOf = (l) => `actor ${l.actor}
{
  +NOGRAVITY
  Health 1000
  States
  {
  Spawn:
    BAL1 A ${LEAD_TICS}
    BAL1 A 0 A_GiveInventory("${TICKET}", ${l.spends ? PASSES : 1})
${l.spends ? "" : `    BAL1 A 0 ACS_NamedExecute("${startScript(l)}", 0)\n`}  ${LOOPING}:
${l.loop.map((s) => `    ${s}\n`).join("")}${l.rest ? "    BAL1 C -1\n    Stop\n" : l.closed ? "" : "    Goto Falls\n"}  Falls:
    BAL1 C 35
    ${l.spends ? `Goto ${ENDING}` : "Loop"}
  ${ENDING}:
${l.spends ? `    BAL1 D 0 ACS_NamedExecute("${endScript(l)}", 0)\n` : ""}    BAL1 D -1
    Stop
  }
}
`;
export const DECORATE = `actor ${TICKET} : Inventory
{
  Inventory.MaxAmount ${PASSES}
}
actor ${MARK}
{
  +NOINTERACTION
  States
  {
  Spawn:
    TNT1 A 3500
    Stop
  }
}
${LANES.map(decorateOf).join("")}`;

export const STRINGS = [ENDING, TICKET, ...LANES.map((l) => l.actor), ...LANES.map(endLog)];
const FAIL = [PCD.PUSHNUMBER, 1, PCD.TAGSTRING, PCD.PUSHNUMBER, 1, PCD.TAKEINVENTORY,
  PCD.PUSHNUMBER, 0, PCD.PUSHNUMBER, 0, PCD.PUSHNUMBER, HURT, PCD.SETACTORPROPERTY];
const LEAVE = [PCD.PUSHNUMBER, 0, PCD.PUSHNUMBER, 0, PCD.TAGSTRING, PCD.PUSHNUMBER, 0, PCD.SETACTORSTATE, PCD.DROP];
const endLine = (l) => [PCD.BEGINPRINT, PCD.PUSHNUMBER, 2 + LANES.length + l.k, PCD.PRINTSTRING, PCD.ENDLOG, PCD.TERMINATE];
export const SCRIPTS = [
  { number: 1, type: SCRIPT.CLOSED, code: [...LANES.flatMap((l) => [
    ...callFunc(ACSF.SpawnForced, [2 + l.k, LANE_X * 65536, l.y * 65536, 32 * 65536, 0, 0]), PCD.DROP]), PCD.TERMINATE] },
  // [Doruk-Aksoy] Each lane's test fails from then on, its ticket gone and its health down, or its own Loop is left, and the pass it is in ends before the line.
  ...LANES.map((l) => (l.spends ? { name: endScript(l), type: SCRIPT.CLOSED, code: endLine(l) }
    : { name: startScript(l), type: SCRIPT.CLOSED, code: [PCD.DELAYDIRECT, delayOf(l), ...(l.closed ? LEAVE : FAIL), PCD.DELAYDIRECT, SETTLE_TICS, ...endLine(l)] })),
];

export function buildLoopsPk3() {
  const m = new UdmfMap();
  m.room(0, 0, ROOM[0], ROOM[1], { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 },
    () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 768, y: 768, angle: 180, type: 1 });
  addPlayerStarts(m, [[768, 896], [768, 1024], [768, 1152]]);
  return pk3([{ name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m, { behavior: acsScripts(SCRIPTS, STRINGS) })) },
    { name: "decorate.txt", data: DECORATE }]);
}

// [Doruk-Aksoy] Whether a console shows a lane's end, and a lane's marks on one machine.
export const ended = (log, lane) => String(log || "").includes(endLog(lane));
export const marksOf = (rows, lane) => (rows || []).filter((r) => r.c === MARK && Math.abs(r.y - lane.y) < 32).length;

// [Doruk-Aksoy] The server's faults: a loop its script never ended, or a mark, which only a client makes.
export function serverFaults(log, rows) {
  const made = (rows || []).filter((r) => r.c === MARK).length;
  return [...LANES.filter((l) => !ended(log, l)).map((l) => `its ${l.name} loop never ended`),
    ...(made ? [`it made ${made} ${MARK}, which only a client makes`] : [])];
}

// [Doruk-Aksoy] A client's faults: a lane whose marks aren't the server's passes', give or take the pass it `loses`; `lossy` where datagrams are late or lost, which may lose a pass, counted, but never make one twice.
export const clientFaults = (rows, lossy = false) => LANES.flatMap((l) => {
  const made = marksOf(rows, l), want = wantOf(l);
  return made > want || (!lossy && made < want - (l.loses ?? 0)) ? [`its ${l.name} loop made ${made} of ${want} marks`] : [];
});

// [Doruk-Aksoy] The marks a client lost of all the lanes', and the lanes that lost them.
export function lostText(rows) {
  const lost = LANES.map((l) => [l.name, wantOf(l) - marksOf(rows, l)]).filter(([, n]) => n > 0);
  return `${lost.reduce((a, [, n]) => a + n, 0)} of ${LANES.reduce((a, l) => a + wantOf(l), 0)} marks lost`
    + `${lost.length ? ` (${lost.map(([name, n]) => `${name} ${n}`).join(", ")})` : ""}`;
}

export async function judgeNetplay(set, label, { config } = {}) {
  const sc = set.server.c, from = readEngineLog(set.server.inst).length;
  const log = () => readEngineLog(set.server.inst).slice(from);
  await cap.exec(sc, "puke 1", { quietMs: 100 });
  const end = LEAD_TICS + PASSES * Math.max(...LANES.map((l) => l.lap)) + MORE;
  for (let t = 0; t < end && !LANES.every((l) => ended(log(), l)); t += 5) await cap.waitTics(sc, 5);
  await cap.waitTics(sc, SETTLE_TICS);
  const faults = serverFaults(log(), await actorRows(sc, { all: true })).map((f) => `${who(set.server)}: ${f}`), named = [];
  for (const m of set.clients) {
    const rows = await actorRows(m.c, { all: true });
    faults.push(...clientFaults(rows, config?.lossy).map((f) => `${who(m)}: ${f}`));
    named.push(`${who(m)} ${lostText(rows)}`);
  }
  const r = result(label, faults, config?.lossy ? "no client makes a pass's effects twice" : `each client makes the effects of all ${PASSES} passes of each loop once`);
  return { ...r, line: `${r.line}; ${named.join("; ")}` };
}

const SNAP3 = { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 };
export const CONFIGS = [
  { name: "snap3", players: 1, observers: 1, serverCvars: SNAP3 },
  { name: "snap3lag", players: 1, observers: 1, lag: "100", lossy: true, serverCvars: SNAP3 },
  { name: "snap3loss5", players: 1, observers: 1, lag: "100", loss: "5", lossy: true, serverCvars: SNAP3 },
];

runScenarioIfMain(import.meta.url, () => ({ name: "netmirrorloops", wad: buildLoopsPk3(), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
