// [Doruk-Aksoy] Actors looping by a jump only the server judges, each with a client-side spawner somewhere in its loop: exit 0 when every client makes each pass's effects once,
// [Doruk-Aksoy] whichever frame spawns them, a drawn one, a zero-tic one before the jump, or one leading the label it goes back to.
//
// usage:  node scenarios/netmirrorloops.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, AcsScript, callFunc, ACSF, PCD, SCRIPT } from "../src/acs.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { addPlayerStarts, actorRows, who, result } from "../src/netacs.mjs";
import { readEngineLog, SNAP_SERVER_CVARS } from "../src/netplay.mjs";
import { drawsOf, drawFaults } from "./netjumpdraw.mjs";

export const MARK = "NmlMark", TICKET = "NmlTicket", LOOPING = "Looping", ENDING = "Ending";
export const HURT = 100, PASSES = 20, LEAD_TICS = 105, SETTLE_TICS = 35, MORE = 350;
// [Doruk-Aksoy] MAP02's time freezer, given to the players when every loop is under way and taken again over 4 seconds later, past the 127 tics a record's age can tell, before it would blink.
export const FREEZER = "NmlFreezer", FREEZE_AT = 30, FREEZE_TICS = 160;
export const LANE_X = 256, ROOM = [1024, 2432];
// [Doruk-Aksoy] Each frame of a slow client burned this long in microseconds, so an inline one reads two server tics before one fill and a pass's first frame of one tic is over by then.
export const SLOW_US = 50000;
const FX = `A_SpawnItemEx("${MARK}", 0, 0, 0, 0, 0, 0, 0, SXF_NOCHECKPOSITION | SXF_CLIENTSIDE)`;
// [Doruk-Aksoy] The tests a mirror can't make: an inventory's and an expression's.
const HELD = `A_JumpIfInventory("${TICKET}", 1, "${LOOPING}")`, HALE = `A_JumpIf(health > ${HURT}, "${LOOPING}")`;

// [Doruk-Aksoy] Each lane: its loop's frames after the Looping label, the tics of one pass and the marks each makes, `draws` where its synced draws are judged; `rest` where the frame after the jump never ends, `closed` where its own Loop does without one.
export const LANES = [
  { name: "frozen", loop: ["BAL1 AAA 4", `BAL1 AAA 0 ${FX}`, `BAL1 A 1 ${HELD}`], lap: 12, marks: 3 },
  { name: "zero", loop: ["BAL1 A 6", `BAL1 A 0 ${FX}`, `BAL1 A 1 ${HELD}`], lap: 6, marks: 1 },
  { name: "lead", loop: [`BAL1 A 0 ${FX}`, "BAL1 A 6", `BAL1 A 1 ${HELD}`], lap: 6, marks: 1 },
  { name: "drawn", loop: [`BAL1 A 6 ${FX}`, `BAL1 A 1 ${HELD}`], lap: 6, marks: 1 },
  { name: "long", loop: [`BAL1 A 12 ${FX}`, `BAL1 A 1 ${HALE}`], lap: 12, marks: 1 },
  // [Doruk-Aksoy] Off a freeze its mirror may wake a tic late, as the client guesses the freeze until told, and the next pass's record then sets it past one frame of one tic.
  { name: "ticks", loop: [`BAL1 AAA 1 ${FX}`, `BAL1 A 1 ${HELD}`], lap: 3, marks: 3, wakes: 1 },
  { name: "second", loop: ["BAL1 A 4", `BAL1 A 4 ${FX}`, `BAL1 A 1 ${HELD}`], lap: 8, marks: 1 },
  { name: "instant", loop: [`BAL1 A 6 ${FX}`, `BAL1 A 0 ${HELD}`], lap: 6, marks: 1 },
  { name: "block", loop: ["BAL1 A 6", `BAL1 A 1 { ${FX}; return ${HELD}; }`], lap: 6, marks: 1 },
  { name: "rest", loop: [`BAL1 A 6 ${FX}`, `BAL1 A 1 ${HELD}`], lap: 6, marks: 1, rest: true },
  // [Doruk-Aksoy] A mirror walks on into the long frame past a zero-tic jump before the pass's event comes.
  { name: "passed", loop: [`BAL1 A 0 ${FX}`, "BAL1 A 4", `BAL1 A 0 ${HELD}`], lap: 4, marks: 1 },
  { name: "quick", loop: ["BAL1 A 3", `BAL1 A 0 ${FX}`, `BAL1 A 0 ${HELD}`], lap: 3, marks: 1 },
  // [Doruk-Aksoy] A random stay, its passes counted down by the ticket each spends, as no script knows their tics; its second may be lost, read as the first the mirror walked into on a stay of its own.
  { name: "random", loop: [`BAL1 A 0 ${FX}`, "BAL1 A random(4, 8)", `BAL1 A 0 A_TakeInventory("${TICKET}", 1)`, `BAL1 A 0 ${HELD}`], lap: 8, marks: 1, spends: true, loses: 1 },
  // [Doruk-Aksoy] A block that spawns and returns a range check, which jumps to the next frame, no player being that near, and one that spawns and draws a synced A_Jump, ahead of another draw of the same tic past the loop's own jump.
  { name: "check", loop: ["BAL1 A 6", `BAL1 A 0 { ${FX}; return A_CheckRange(1, 1); }`, `BAL1 A 1 ${HELD}`], lap: 6, marks: 1 },
  { name: "draw", loop: ["BAL1 A 0 A_Jump(128, 1)", "BAL1 A 6", `BAL1 A 0 { ${FX}; return A_Jump(128, 1); }`, `BAL1 A 1 ${HELD}`], lap: 6, marks: 1, draws: true },
  // [Doruk-Aksoy] The two shapes that worked before, kept as guards against an effect made twice.
  { name: "three", loop: [`BAL1 AAA 4 ${FX}`, `BAL1 A 1 ${HELD}`], lap: 12, marks: 3 },
  { name: "chain", loop: [`BAL1 A 6 ${FX}`, "Loop"], lap: 6, marks: 1, closed: true },
  // [Doruk-Aksoy] A first frame of one tic with a look of its own, so the record past it changes the mirror's look, as the ticks lane's never does.
  { name: "looks", loop: [`BAL1 A 1 ${FX}`, "BAL1 B 2", `BAL1 A 1 ${HELD}`], lap: 3, marks: 1, wakes: 1 },
].map((l, k) => ({ ...l, actor: `Nml${l.name[0].toUpperCase()}${l.name.slice(1)}`, y: 128 + 128 * k, k }));

export const startScript = (lane) => `NmlStart_${lane.name}`, endScript = (lane) => `NmlEnd_${lane.name}`;
export const endLog = (lane) => `nml end ${lane.name};`;
// [Doruk-Aksoy] The tics a lane's script waits before making its loop's test fail, `frozen` of them stopped by the freezer, inside its last pass whether the script first runs on the tic the loop began or the next, so that pass ends whole.
export const delayOf = (lane, frozen = 0) => lane.lap * PASSES - 2 + frozen;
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
actor ${FREEZER} : PowerTimeFreezer
{
  Powerup.Duration ${8 * FREEZE_TICS}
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

export const STRINGS = [ENDING, TICKET, ...LANES.map((l) => l.actor), ...LANES.map(endLog), FREEZER];
const FAIL = [PCD.PUSHNUMBER, 1, PCD.TAGSTRING, PCD.PUSHNUMBER, 1, PCD.TAKEINVENTORY,
  PCD.PUSHNUMBER, 0, PCD.PUSHNUMBER, 0, PCD.PUSHNUMBER, HURT, PCD.SETACTORPROPERTY];
const LEAVE = [PCD.PUSHNUMBER, 0, PCD.PUSHNUMBER, 0, PCD.TAGSTRING, PCD.PUSHNUMBER, 0, PCD.SETACTORSTATE, PCD.DROP];
const endLine = (l) => [PCD.BEGINPRINT, PCD.PUSHNUMBER, 2 + LANES.length + l.k, PCD.PRINTSTRING, PCD.ENDLOG, PCD.TERMINATE];
// [Doruk-Aksoy] With no activator every player takes the freezer, whose InitEffect stops the level at once on an even tic alone, so the lanes stop for just FREEZE_TICS.
const freezer = (op) => [PCD.PUSHNUMBER, 2 + 2 * LANES.length, PCD.TAGSTRING, PCD.PUSHNUMBER, 1, op];
const freezeScript = (at) => new AcsScript()
  .emit(PCD.DELAYDIRECT, LEAD_TICS + FREEZE_AT)
  .label("wait").emit(PCD.TIMER, PCD.PUSHNUMBER, 2, PCD.MODULUS).jump(PCD.IFNOTGOTO, "even").emit(PCD.DELAYDIRECT, 1).jump(PCD.GOTO, "wait")
  .label("even").emit(...freezer(PCD.GIVEINVENTORY), PCD.DELAYDIRECT, FREEZE_TICS, ...freezer(PCD.TAKEINVENTORY), PCD.TERMINATE)
  .words(at);
export const scriptsOf = (frozen = 0) => [
  { number: 1, type: SCRIPT.CLOSED, code: [...LANES.flatMap((l) => [
    ...callFunc(ACSF.SpawnForced, [2 + l.k, LANE_X * 65536, l.y * 65536, 32 * 65536, 0, 0]), PCD.DROP]), PCD.TERMINATE] },
  // [Doruk-Aksoy] Each lane's test fails from then on, its ticket gone and its health down, or its own Loop is left, and the pass it is in ends before the line.
  ...LANES.map((l) => (l.spends ? { name: endScript(l), type: SCRIPT.CLOSED, code: endLine(l) }
    : { name: startScript(l), type: SCRIPT.CLOSED, code: [PCD.DELAYDIRECT, delayOf(l, frozen), ...(l.closed ? LEAVE : FAIL), PCD.DELAYDIRECT, SETTLE_TICS, ...endLine(l)] })),
  ...(frozen ? [{ number: 2, type: SCRIPT.CLOSED, code: freezeScript }] : []),
];

export function buildLoopsPk3() {
  const m = new UdmfMap();
  m.room(0, 0, ROOM[0], ROOM[1], { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 },
    () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 768, y: 768, angle: 180, type: 1 });
  addPlayerStarts(m, [[768, 896], [768, 1024], [768, 1152]]);
  const map = (name, frozen) => ({ name: `maps/${name}.wad`, data: wad(mapLumps(name, m, { behavior: acsScripts(scriptsOf(frozen), STRINGS) })) });
  return pk3([map("MAP01"), map("MAP02", FREEZE_TICS), { name: "decorate.txt", data: DECORATE }]);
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

// [Doruk-Aksoy] A client's faults: a lane whose marks aren't the server's passes', give or take the pass it `loses`, and the mark it loses as a freeze ends (`wakes`) where the config has one; `lossy` where datagrams are late or lost, which may lose a pass, counted, but never make one twice.
export const clientFaults = (rows, { lossy = false, frozen = 0 } = {}) => LANES.flatMap((l) => {
  const made = marksOf(rows, l), want = wantOf(l);
  return made > want || (!lossy && made < want - (l.loses ?? 0) - (frozen ? l.wakes ?? 0 : 0)) ? [`its ${l.name} loop made ${made} of ${want} marks`] : [];
});

// [Doruk-Aksoy] The marks a client lost of all the lanes', and the lanes that lost them.
export function lostText(rows) {
  const lost = LANES.map((l) => [l.name, wantOf(l) - marksOf(rows, l)]).filter(([, n]) => n > 0);
  return `${lost.reduce((a, [, n]) => a + n, 0)} of ${LANES.reduce((a, l) => a + wantOf(l), 0)} marks lost`
    + `${lost.length ? ` (${lost.map(([name, n]) => `${name} ${n}`).join(", ")})` : ""}`;
}

// [Doruk-Aksoy] A client's draws against the server's for the lanes that draw, judged where no lag or freeze moves a mirror's walk off the server's tics.
export const loopDrawFaults = (mirror, server, { lossy = false, frozen = 0 } = {}) => (lossy || frozen ? [] : drawFaults(mirror, server));

export async function judgeNetplay(set, label, { config } = {}) {
  const frozen = config?.frozen ?? 0, sc = set.server.c, machines = [set.server, ...set.clients];
  for (const m of machines) await cap.exec(m.c, "fua_snap_debug_jumplog 1", { quietMs: 120 });
  // [Doruk-Aksoy] Once in the game, as a slow client would only take longer to join.
  if (config?.slow) for (const m of set.clients) await cap.exec(m.c, `fua_debug_framestall_us ${SLOW_US}`, { quietMs: 120 });
  const from = new Map(machines.map((m) => [m, readEngineLog(m.inst).length]));
  const logOf = (m) => readEngineLog(m.inst).slice(from.get(m)), log = () => logOf(set.server);
  await cap.exec(sc, frozen ? "puke 1; puke 2" : "puke 1", { quietMs: 100 });
  const end = LEAD_TICS + PASSES * Math.max(...LANES.map((l) => l.lap)) + frozen + MORE;
  for (let t = 0; t < end && !LANES.every((l) => ended(log(), l)); t += 5) await cap.waitTics(sc, 5);
  await cap.waitTics(sc, SETTLE_TICS);
  const faults = serverFaults(log(), await actorRows(sc, { all: true })).map((f) => `${who(set.server)}: ${f}`), named = [];
  const draws = drawsOf(log(), "server");
  if (!draws.length) faults.push(`${who(set.server)}: it logged no synced draw, so none was judged`);
  for (const m of set.clients) {
    const rows = await actorRows(m.c, { all: true });
    faults.push(...[...clientFaults(rows, config), ...loopDrawFaults(drawsOf(logOf(m), "mirror"), draws, config)].map((f) => `${who(m)}: ${f}`));
    named.push(`${who(m)} ${lostText(rows)}`);
  }
  const r = result(label, faults, config?.lossy ? "no client makes a pass's effects twice" : `each client makes the effects of all ${PASSES} passes of each loop once${frozen ? `, held ${frozen} tics by a time freezer` : ""}`);
  return { ...r, line: `${r.line}; ${named.join("; ")}` };
}

const SNAP3 = { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 };
export const CONFIGS = [
  { name: "snap3", players: 1, observers: 1, maps: ["MAP01"], serverCvars: SNAP3 },
  { name: "snap3slow", players: 1, observers: 1, maps: ["MAP01"], slow: true, serverCvars: SNAP3, clientCvars: { fua_client_gamethread: 0 } },
  { name: "snap3slowthreaded", players: 1, observers: 1, maps: ["MAP01"], slow: true, serverCvars: SNAP3, clientCvars: { fua_client_gamethread: 1 } },
  { name: "snap3freeze", players: 1, observers: 1, maps: ["MAP02"], frozen: FREEZE_TICS, serverCvars: SNAP3 },
  { name: "snap3lag", maps: ["MAP01"], players: 1, observers: 1, lag: "100", lossy: true, serverCvars: SNAP3 },
  { name: "snap3loss5", maps: ["MAP01"], players: 1, observers: 1, lag: "100", loss: "5", lossy: true, serverCvars: SNAP3 },
];

runScenarioIfMain(import.meta.url, () => ({ name: "netmirrorloops", wad: buildLoopsPk3(), maps: ["MAP01", "MAP02"], configs: CONFIGS, judgeNetplay }), compareNetplay);
