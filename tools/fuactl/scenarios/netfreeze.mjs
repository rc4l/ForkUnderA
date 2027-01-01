// [Kaori-Chani] A player's time freezer, picked up on an even level tic and again on an odd one, as
// three clients see it: exit 0 when each client's level freezes, blinks and thaws for the runs of
// tics the server's does, a ball in flight hangs where the server's does, and a mirror's walk goes
// on from where the freeze left it.
//
// usage:  node scenarios/netfreeze.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, AcsScript, callFunc, ACSF, PCD, SCRIPT, SCRIPTF } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { addPlayerStarts, actorRows, drawnRows, who, result } from "../src/netacs.mjs";
import { readEngineLog, LEGACY_SERVER_CVARS, SNAP_SERVER_CVARS } from "../src/netplay.mjs";

export const FREEZER = "ZxFreezePower", CLOCK = "ZxFreezeClock", MARK = "ZxFreezeMark";
export const GUNNER = "ZxFreezeGunner", BALL = "ZxFreezeBall";
export const CANARY = "ZxFreezeCanary", LOCAL_CANARY = "ZxFreezeLocalCanary";
export const CLOCK_ED = 20545, GUNNER_ED = 20546, CANARY_ED = 20547, LOCAL_CANARY_ED = 20548;
export const GUNNER_TID = 40, CANARY_TID = 41, LOCAL_CANARY_TID = 42;
// [Kaori-Chani] The freezer's tics, the last 128 blinking, as APowerTimeFreezer::DoEffect counts.
export const FREEZE_TICS = 280, BLINK_TICS = 128;
// [Kaori-Chani] The tics of the clock's walk, whose last state spawns a client-side mark, and those
// the two freezes hold; a walk run on through them ends 11 off at 24, but 3, in the slack, at 20.
export const PERIOD = 24, HELD_TICS = 443;
export const BALL_SPEED = 4;
// [Kaori-Chani] The ball's flight before the freeze, and the freeze's tics before the balls are
// read, inside its solid part and past the second a client carries a missile for.
export const FLIGHT_TICS = 20, HANG_TICS = 80;
// [Kaori-Chani] The tics that give a client's marks a steady phase, before and after the freezes.
export const STEADY_TICS = 6 * PERIOD;
// [Kaori-Chani] How far a run may be off, as a client's clock steps past or waits on a late
// snapshot, how far their sum, how many blinks one may merge or split, how far the phase of the
// walk, and a hanging ball in units.
export const RUN_SLACK = 2, SUM_SLACK = 4, BLINK_SLACK = 2, PHASE_SLACK = 3;
export const HANG_SLACK = BALL_SPEED + 2;
// [Kaori-Chani] A thaw of more tics than this ends a freeze; a shorter one is its blink's.
export const THAW_TICS = 32;
export const ROOM = [4096, 1024], LANE_Y = 256;

const quiet = "  +NOINTERACTION\n  -NOTIMEFREEZE\n";
const canary = (name, ed, flags) => `Actor ${name} ${ed}\n{\n${flags}  var int user_ran;\n`
  + "  States\n  {\n  Spawn:\n    TNT1 A 1 A_SetUserVar(\"user_ran\", user_ran + 1)\n    Loop\n"
  + "  }\n}\n";

// [Kaori-Chani] A canary counts the tics it ran, so a script beside it sees which were frozen: the
// clients' is their own, going by their level's flag, and the server's is the server's.
export const DECORATE = `
Actor ${FREEZER} : PowerTimeFreezer
{
  Powerup.Duration ${FREEZE_TICS}
}

Actor ${CLOCK} ${CLOCK_ED}
{
  Radius 16
  Height 56
  States
  {
  Spawn:
    TROO A ${PERIOD - 1}
    TROO B 1 A_SpawnItemEx("${MARK}", 0, 0, 0, 0, 0, 0, 0, SXF_NOCHECKPOSITION | SXF_CLIENTSIDE)
    Loop
  }
}

Actor ${MARK}
{
  +CLIENTSIDEONLY
  +NOINTERACTION
  States
  {
  Spawn:
    TNT1 A -1
    Stop
  }
}

Actor ${GUNNER} ${GUNNER_ED}
{
  Radius 16
  Height 56
  States
  {
  Spawn:
    TROO A -1
    Stop
  Shoot:
    TROO F 1 A_SpawnProjectile("${BALL}", 32, 0, 0, CMF_AIMDIRECTION)
    Goto Spawn
  }
}

Actor ${BALL}
{
  Projectile
  Radius 6
  Height 8
  Speed ${BALL_SPEED}
  Damage 0
  States
  {
  Spawn:
    MISL A 1
    Loop
  Death:
    MISL B 4
    Stop
  }
}

${canary(CANARY, CANARY_ED, quiet)}
${canary(LOCAL_CANARY, LOCAL_CANARY_ED, `  +CLIENTSIDEONLY\n${quiet}`)}`;

export const STRINGS = ["user_ran", "zxrun ", "zxphase ", MARK, FREEZER, "Shoot"];
const S = Object.fromEntries(STRINGS.map((s, i) => [s, i]));
const V = { ran: 0, last: 1, frozen: 2, run: 3, marks: 4, seen: 5 };
const get = (v) => [PCD.PUSHSCRIPTVAR, V[v]];
const set = (v, words) => [...words, PCD.ASSIGNSCRIPTVAR, V[v]];
const num = (n) => [PCD.PUSHNUMBER, n];
const log = (label, words) => [PCD.BEGINPRINT, ...num(S[label]), PCD.PRINTSTRING, ...words,
  PCD.PRINTNUMBER, PCD.ENDLOG];

// [Kaori-Chani] Every tic, whether the canary ran on it: a run of frozen or unfrozen tics is logged
// as it ends, and a new mark by the canary's count at it in the clock's period.
export const watchScript = (tid) => (at) => new AcsScript()
  .label("tic")
  .emit(...set("ran", callFunc(ACSF.GetUserVariable, [tid, S.user_ran])))
  .emit(...get("ran"), ...get("last"), PCD.EQ, ...get("frozen"), PCD.EQ)
  .jump(PCD.IFGOTO, "same")
  .emit(...log("zxrun ", get("run")), ...set("run", num(0)))
  .emit(...set("frozen", [...num(1), ...get("frozen"), PCD.SUBTRACT]))
  .label("same")
  .emit(PCD.INCSCRIPTVAR, V.run, ...set("last", get("ran")))
  .emit(...set("marks", [...num(S[MARK]), ...num(0), PCD.THINGCOUNTNAME]))
  .emit(...get("marks"), ...get("seen"), PCD.EQ)
  .jump(PCD.IFGOTO, "none")
  .emit(...log("zxphase ", [...get("ran"), ...num(PERIOD), PCD.MODULUS]))
  .emit(...set("seen", get("marks")))
  .label("none")
  .emit(PCD.DELAYDIRECT, 1)
  .jump(PCD.GOTO, "tic")
  .words(at);

// [Kaori-Chani] Waits for a level tic of the parity it is given, then gives its activator the
// freezer, whose InitEffect sets the level's flag only on an even one.
const giveScript = (at) => new AcsScript()
  .emit(...num(GUNNER_TID), ...num(S.Shoot), ...num(1), PCD.SETACTORSTATE, PCD.DROP)
  .emit(PCD.DELAYDIRECT, FLIGHT_TICS)
  .label("wait")
  .emit(PCD.TIMER, ...num(2), PCD.MODULUS, PCD.PUSHSCRIPTVAR, 0, PCD.EQ)
  .jump(PCD.IFGOTO, "give")
  .emit(PCD.DELAYDIRECT, 1)
  .jump(PCD.GOTO, "wait")
  .label("give")
  .emit(...num(S[FREEZER]), ...num(1), PCD.GIVEINVENTORY, PCD.TERMINATE)
  .words(at);

const start = (n) => [...num(n), ...num(0), PCD.LSPEC1 + 1, SPECIAL.ACS_ExecuteAlways];
// [Kaori-Chani] 1, puked on the server, starts each machine's watch; 2, by the freezer's client.
export const SCRIPTS = [
  { number: 1, type: SCRIPT.CLOSED, code: [...start(3), ...start(4), PCD.TERMINATE] },
  { number: 2, type: SCRIPT.CLOSED, flags: SCRIPTF.NET, args: 1, code: giveScript },
  { number: 3, type: SCRIPT.CLOSED, code: watchScript(CANARY_TID) },
  { number: 4, type: SCRIPT.CLOSED, flags: SCRIPTF.CLIENTSIDE,
    code: watchScript(LOCAL_CANARY_TID) },
];

export function buildFreezeMap() {
  const m = new UdmfMap();
  m.room(0, 0, ROOM[0], ROOM[1], { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8",
    textureceiling: "CEIL3_5", lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 256, y: 640, angle: 270, type: 1 });
  addPlayerStarts(m, [[384, 640], [512, 640], [640, 640]]);
  m.thing({ x: 64, y: LANE_Y, angle: 0, type: GUNNER_ED, id: GUNNER_TID });
  m.thing({ x: 384, y: 448, angle: 0, type: CLOCK_ED });
  m.thing({ x: 768, y: 896, angle: 0, type: CANARY_ED, id: CANARY_TID });
  m.thing({ x: 832, y: 896, angle: 0, type: LOCAL_CANARY_ED, id: LOCAL_CANARY_TID });
  return m;
}

export function buildFreezePk3() {
  const behavior = acsScripts(SCRIPTS, STRINGS);
  return pk3([
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", buildFreezeMap(), { behavior })) },
    { name: "decorate.txt", data: DECORATE },
  ]);
}

// [Kaori-Chani] A machine's runs, the first unfrozen up to the first freeze and left out, as its
// watch began when it was told to; then frozen and unfrozen by turns.
export const runsOf = (text) => [...String(text ?? "").matchAll(/zxrun (\d+)/g)].slice(1)
  .map((r) => Number(r[1]));
// [Kaori-Chani] A client's marks' phases, in order.
export const phasesOf = (text) => [...String(text ?? "").matchAll(/zxphase (-?\d+)/g)]
  .map((r) => Number(r[1]));
export const frozenTics = (runs) => runs.filter((_, k) => k % 2 === 0).reduce((a, b) => a + b, 0);

// [Kaori-Chani] The steps between two phases round the clock's period, the shorter way.
export function phaseGap(a, b) {
  const d = ((((a - b) % PERIOD) + PERIOD) % PERIOD);
  return Math.min(d, PERIOD - d);
}

// [Kaori-Chani] The server's faults: fewer frozen tics than its freezes hold solid, or no blink.
export function serverFaults(runs, balls) {
  const faults = [], solid = 2 * (FREEZE_TICS - BLINK_TICS);
  if (frozenTics(runs) < solid)
    faults.push(`its level froze for ${frozenTics(runs)} tics, under the ${solid} its two freezes `
      + "hold solid");
  if (runs.length < 21) faults.push(`its level froze and thawed ${runs.length} times, so no blink`);
  if (balls.some((b) => !b.length)) faults.push("a freeze found no ball in flight");
  return faults;
}

// [Kaori-Chani] A machine's freezes, each its runs up to a thaw of over THAW_TICS, and those thaws.
export function freezesOf(runs) {
  const freezes = [[]], thaws = [];
  runs.forEach((r, k) => {
    if ((k % 2 === 1) && (r > THAW_TICS)) { thaws.push(r); freezes.push([]); }
    else freezes.at(-1).push(r);
  });
  return { freezes, thaws };
}

// [Kaori-Chani] One freeze's runs against the server's: its solid part, and each run of its blink,
// or, where a late snapshot merged or split up to BLINK_SLACK blinks of a tic or two, the whole.
function freezeFaults(runs, server, name) {
  const faults = [], total = (list) => list.reduce((a, b) => a + b, 0);
  const off = runs.map((r, k) => ({ k, r, s: server[k] }))
    .filter(({ r, s }) => Math.abs(r - s) > RUN_SLACK);
  const merged = Math.abs(runs.length - server.length) / 2;
  if (merged > BLINK_SLACK)
    faults.push(`${name} blinked in ${runs.length} runs, not the server's ${server.length}`);
  if ((merged > 0) ? !!(off.length && (off[0].k === 0)) : !!off.length) {
    faults.push(`${name}: ${merged ? 1 : off.length} runs are over ${RUN_SLACK} tics off the `
      + `server's, the first run ${off[0].k + 1}, ${off[0].r} tics to ${off[0].s}`);
  }
  if (Math.abs(total(runs) - total(server)) > SUM_SLACK)
    faults.push(`${name} ended ${total(runs)} tics on, not the server's ${total(server)}`);
  return faults;
}

// [Kaori-Chani] A client's runs against the server's: as many freezes, each its server's, the thaws
// between them by the tic, with no blink's room, and the tics frozen in sum.
export function runFaults(runs, server) {
  const got = freezesOf(runs), want = freezesOf(server);
  if (got.freezes.length !== want.freezes.length)
    return [`its level froze ${got.freezes.length} times, thawed over ${THAW_TICS} tics between, `
      + `not the server's ${want.freezes.length}`];
  const faults = want.thaws.flatMap((w, k) => (Math.abs(got.thaws[k] - w) > RUN_SLACK
    ? [`it thawed for ${got.thaws[k]} tics after freeze ${k + 1}, not the server's ${w}`] : []));
  faults.push(...want.freezes.flatMap((w, k) => freezeFaults(got.freezes[k], w,
    `freeze ${k + 1}`)));
  const sum = frozenTics(runs) - frozenTics(server);
  if (Math.abs(sum) > SUM_SLACK)
    faults.push(`its level froze for ${Math.abs(sum)} tics ${sum > 0 ? "more" : "fewer"} than the `
      + "server's");
  return faults;
}

// [Kaori-Chani] A client's balls, read while frozen, against the server's: each freeze's nearest
// along the lane, in order.
export function hangFaults(balls, server) {
  return server.flatMap((want, k) => {
    const got = balls[k];
    if (got.length !== want.length)
      return [`freeze ${k + 1}: it shows ${got.length} balls, not the server's ${want.length}`];
    const worst = Math.max(...want.map((x, i) => Math.abs(got[i] - x)));
    return worst > HANG_SLACK ? [`freeze ${k + 1}: a ball hangs ${worst.toFixed(1)} units off the `
      + "server's"] : [];
  });
}

// [Kaori-Chani] The most units a client's balls hang off the server's, over both freezes, or null
// where it shows another number of them: the control's figure, reported and not judged.
export function hangFigure(balls, server) {
  if (server.some((want, k) => balls[k].length !== want.length)) return null;
  return Math.max(0, ...server.flatMap((want, k) => want.map((x, i) => Math.abs(balls[k][i] - x))));
}

// [Kaori-Chani] A client's walk: the marks before the freezes and after them at one phase of its
// level's own tics, by the medians, as a walk that ran on through a freeze comes out at another.
export function walkFaults(before, after) {
  if ((before.length < 3) || (after.length < 3))
    return [`its clock left ${before.length} marks before the freezes and ${after.length} after, `
      + "too few to judge its walk by"];
  const mid = (list) => {
    const base = list[0];
    const turned = list.map((p) => ((p - base + PERIOD * 1.5) % PERIOD) - PERIOD / 2);
    return base + turned.sort((a, b) => a - b)[Math.floor(turned.length / 2)];
  };
  const gap = phaseGap(mid(before), mid(after));
  return gap > PHASE_SLACK ? [`its clock's walk came out of the freezes ${gap} tics off where it `
    + "went in"] : [];
}

const ballsOf = async (c) => drawnRows(await actorRows(c, { all: true, mirrors: true }))
  .filter((r) => r.c === BALL).map((r) => r.x).sort((a, b) => a - b);

// [Kaori-Chani] Two seats are players, so the first is named for the freezer it picks up.
const seat = (set, m) => (m === set.clients[0] ? "the freezer's own client" : who(m));

export async function judgeNetplay(set, label, { config = {} } = {}) {
  const sc = set.server.c, all = [set.server, ...set.clients];
  const froms = new Map(all.map((m) => [m, readEngineLog(m.inst).length]));
  const logOf = (m) => readEngineLog(m.inst).slice(froms.get(m));
  await cap.exec(sc, "puke 1", { quietMs: 100 });
  await cap.waitTics(sc, STEADY_TICS);
  const before = new Map(set.clients.map((m) => [m, phasesOf(logOf(m))]));
  const balls = new Map(all.map((m) => [m, []]));
  for (const parity of [0, 1]) {
    await cap.exec(set.clients[0].c, `puke 2 ${parity}`, { quietMs: 60 });
    await cap.waitTics(sc, FLIGHT_TICS + HANG_TICS);
    const read = await Promise.all(all.map((m) => ballsOf(m.c)));
    all.forEach((m, k) => balls.get(m).push(read[k]));
    await cap.waitTics(sc, FREEZE_TICS - HANG_TICS + 35);
  }
  const marks = new Map(set.clients.map((m) => [m, phasesOf(logOf(m)).length]));
  await cap.waitTics(sc, STEADY_TICS);
  const want = runsOf(logOf(set.server));
  const faults = serverFaults(want, balls.get(set.server)).map((f) => `${who(set.server)}: ${f}`);
  const named = [];
  for (const m of set.clients) {
    const text = logOf(m), runs = runsOf(text);
    const hung = [balls.get(m), balls.get(set.server)];
    faults.push(...[...runFaults(runs, want), ...(config.control ? [] : hangFaults(...hung)),
      ...walkFaults(before.get(m), phasesOf(text).slice(marks.get(m)))]
      .map((f) => `${seat(set, m)}: ${f}`));
    const off = hangFigure(...hung);
    named.push(`${seat(set, m)} ${runs.length}/${frozenTics(runs)}, balls `
      + (off === null ? "miscounted" : `${off.toFixed(1)} units off`));
  }
  const r = result(label, faults, "each client's level froze and blinked by the server's tics, and "
    + `${config.control ? "" : "its ball and "}its clock's walk kept to them`);
  named.unshift(`the server ${want.length}/${frozenTics(want)}`);
  return { ...r, line: `${r.line}; runs/frozen tics: ${named.join("; ")}` };
}

// [Kaori-Chani] The freezer's own client, another player's and an observer's, on the legacy
// commands and at level 3, there on a LAN and at 100 ms. Legacy is the control, whose client may
// carry a ball on past the freeze, so its balls are reported and not judged.
const seats = { players: 2, observers: 1 };
const level3 = { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 };
export const CONFIGS = [
  { name: "legacy", ...seats, control: true, serverCvars: LEGACY_SERVER_CVARS },
  { name: "snap3", ...seats, serverCvars: level3 },
  { name: "snap3ping100", ...seats, lag: "100,100", serverCvars: level3 },
];

runScenarioIfMain(import.meta.url, () => ({ name: "netfreeze", wad: buildFreezePk3(),
  maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
