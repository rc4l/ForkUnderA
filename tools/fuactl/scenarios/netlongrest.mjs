// [Kaori-Chani] Monsters that stand over 64 tics and then act, by their own long frames at three
// speeds, by a server's and by a client's script, through a freeze, on a lift, one a player walks
// up to and one a client's script pushes by a kept handle: exit 0 when each acts on its tic on every
// client, the pushed one stands still as the server's again, and its mirror rested before.
//
// usage:  node scenarios/netlongrest.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, AcsScript, callFunc, ACSF, PCD, SCRIPT, SCRIPTF } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { actorRows, addPlayerStarts, who, result } from "../src/netacs.mjs";
import { readEngineLog, SNAP_SERVER_CVARS } from "../src/netplay.mjs";
import { nameByNumber } from "./netpawnfollow.mjs";

// [Kaori-Chani] The long frame, past a rest's longest 64 tics, and the one-tic one after it.
export const LONG = 89, PERIOD = LONG + 1;
// [Kaori-Chani] What a script's set state lasts up to its mark, and how often each script sets it.
export const ACT = 40, SET_EVERY = 150;
export const FREEZE_TICS = 200, WATCH_TICS = 640, AFTER_TICS = FREEZE_TICS + 230;
// [Kaori-Chani] How far a mark may be off: a client's clock steps past or waits on a late packet
// and a freeze's blink. A rest paid wrong is off by all it slept.
export const SLACK = 8;
// [Kaori-Chani] The slowest clock's cycle, run before any mark counts, as a client that joined in a
// double-speed frame has its phase only from its next one.
export const WARM_TICS = 2 * PERIOD + 20;
// [Kaori-Chani] At double speed its frames are twice as long, so it stands as long as the plain.
const clock = (name, speed) => ({ name, speed, times: Math.max(1, speed),
  every: PERIOD * Math.max(1, speed) / speed });
export const KINDS = [clock("plain", 1), clock("half", 0.5), clock("double", 2),
  { name: "record", every: SET_EVERY, set: "server" },
  { name: "script", every: SET_EVERY, set: "client" }];
export const CANARY = "ZxRestCanary", RIDER = "ZxRestRider", POST = "ZxRestPost";
export const PUSHED_TID = 99, PUSH = 5 * 65536;
export const CANARY_TID = 90, KIND_TID = 91, PLAYER_TID = 200, LIFT_TAG = 7, RISE = 64;
// [Kaori-Chani] The walk, from where the post's mirror isn't solid yet up to touching it.
export const WALK = { x: 1792, from: 128, post: 1400, radius: 32, tics: 220 };
export const STOP_Y = WALK.post - WALK.radius - 16;

const markOf = (k) => `ZxRestMark${k}`;
const mark = (k) => `A_SpawnItemEx("${markOf(k)}", 0, 0, 0, 0, 0, 0, 0, `
  + "SXF_NOCHECKPOSITION | SXF_CLIENTSIDE)";
const monster = (name, ed, flags, states) => `Actor ${name} ${ed}\n{\n  Radius 16\n  Height 56\n`
  + `${flags}  States\n  {\n${states}  }\n}\n`;
const kindText = (c, k) => `${monster(`ZxRest${k}`, 20610 + k,
  c.speed ? `  fua_AnimSpeed "*", ${c.speed}\n` : "",
  // [Kaori-Chani] The set state draws the stand's picture, so no old record pulls a mirror back.
  c.speed ? `  Spawn:\n    TROO A ${LONG * c.times}\n    TROO B ${c.times} ${mark(k)}\n    Loop\n`
    : `  Spawn:\n    TROO A -1\n    Stop\n  Act:\n    TROO A ${ACT}\n    TROO A 1 ${mark(k)}\n`
      + "    Goto Spawn\n")}
Actor ${markOf(k)}\n{\n  +CLIENTSIDEONLY\n  +NOINTERACTION\n  States\n  {\n  Spawn:\n    TNT1 A -1
    Stop\n  }\n}\n`;
const STAND = "  Spawn:\n    TROO A -1\n    Stop\n";
export const DECORATE = `
Actor ZxRestFreezer : PowerTimeFreezer\n{\n  Powerup.Duration ${FREEZE_TICS}\n}
Actor ${CANARY} 20620\n{\n  +CLIENTSIDEONLY\n  +NOINTERACTION\n  -NOTIMEFREEZE
  var int user_ran;\n  States\n  {\n  Spawn:
    TNT1 A 1 A_SetUserVar("user_ran", user_ran + 1)\n    Loop\n  }\n}
${KINDS.map(kindText).join("")}${monster(RIDER, 20621, "", STAND)}
${monster(POST, 20622, `  Radius ${WALK.radius}\n  Height 128\n  +SOLID\n`, STAND)}
${monster("ZxRestPushed", 20623, "", STAND)}`;

export const STRINGS = ["user_ran", "zxmark ", "zxset ", "zxwalk ", "zxpush ", " ", "Act",
  "ZxRestFreezer",
  ...KINDS.map((_, k) => markOf(k))];
const S = (s) => STRINGS.indexOf(s);
const num = (n) => [PCD.PUSHNUMBER, n];
const ran = callFunc(ACSF.GetUserVariable, [CANARY_TID, S("user_ran")]);
const log = (label, k, words) => [PCD.BEGINPRINT, ...num(S(label)), PCD.PRINTSTRING, ...num(k),
  PCD.PRINTNUMBER, ...num(S(" ")), PCD.PRINTSTRING, ...words, PCD.PRINTNUMBER, PCD.ENDLOG];

// [Kaori-Chani] A kind's new marks by the count of the tics this client's level ran, which a freeze
// holds as it does the monster.
const watchScript = (k) => (at) => new AcsScript().label("tic")
  .emit(...num(S(markOf(k))), ...num(0), PCD.THINGCOUNTNAME, PCD.ASSIGNSCRIPTVAR, 0)
  .emit(PCD.PUSHSCRIPTVAR, 0, PCD.PUSHSCRIPTVAR, 1, PCD.EQ).jump(PCD.IFGOTO, "none")
  .emit(...log("zxmark ", k, ran), PCD.PUSHSCRIPTVAR, 0, PCD.ASSIGNSCRIPTVAR, 1)
  .label("none").emit(PCD.DELAYDIRECT, 1).jump(PCD.GOTO, "tic").words(at);
const setScript = (k) => (at) => new AcsScript().label("set").emit(PCD.DELAYDIRECT, SET_EVERY)
  .emit(...(KINDS[k].set === "client" ? log("zxset ", k, ran) : []))
  .emit(...num(KIND_TID + k), ...num(S("Act")), ...num(1), PCD.SETACTORSTATE, PCD.DROP)
  .jump(PCD.GOTO, "set").words(at);
// [Kaori-Chani] By a handle taken once: pushed mid-rest, which the next visit undoes, then read.
const HANDLE = [PCD.PUSHSCRIPTVAR, 0];
const pushScript = (at) => new AcsScript()
  .emit(...callFunc(ACSF.fua_GetActorHandle, [PUSHED_TID]), PCD.ASSIGNSCRIPTVAR, 0)
  .label("push").emit(PCD.DELAYDIRECT, 100)
  .emit(...callFunc(ACSF.SetActorVelocity, [HANDLE, PUSH, 0, 0, 0, 0]), PCD.DROP)
  .emit(PCD.DELAYDIRECT, 8, ...log("zxpush ", 0, callFunc(ACSF.GetActorVelX, [HANDLE])))
  .jump(PCD.GOTO, "push").words(at);
const walkScript = (at) => new AcsScript().label("tic")
  .emit(...log("zxwalk ", 0, [...num(PLAYER_TID), PCD.GETACTORY]), PCD.DELAYDIRECT, 1)
  .jump(PCD.GOTO, "tic").words(at);
const start = (n) => [...num(n), ...num(0), PCD.LSPEC1 + 1, SPECIAL.ACS_ExecuteAlways];
const local = { type: SCRIPT.CLOSED, flags: SCRIPTF.CLIENTSIDE };
const SETS = KINDS.map((c, k) => ({ ...c, k })).filter((c) => c.set);
export const SCRIPTS = [
  { number: 1, type: SCRIPT.CLOSED, code: [...KINDS.flatMap((_, k) => start(10 + k)),
    ...SETS.flatMap((c) => start(20 + c.k)), ...start(5), ...start(6), PCD.TERMINATE] },
  { number: 2, type: SCRIPT.CLOSED, flags: SCRIPTF.NET,
    code: [...num(S("ZxRestFreezer")), ...num(1), PCD.GIVEINVENTORY, PCD.TERMINATE] },
  { number: 3, type: SCRIPT.CLOSED, code: [...num(LIFT_TAG), ...num(8), ...num(RISE),
    PCD.LSPEC1 + 2, SPECIAL.Floor_RaiseByValue, PCD.TERMINATE] },
  { number: 4, type: SCRIPT.ENTER, code: nameByNumber(PLAYER_TID) },
  { number: 5, ...local, code: walkScript },
  { number: 6, ...local, code: pushScript },
  ...KINDS.map((_, k) => ({ number: 10 + k, ...local, code: watchScript(k) })),
  ...SETS.map((c) => ({ number: 20 + c.k, ...(c.set === "client" ? local : { type: SCRIPT.CLOSED }),
    code: setScript(c.k) })),
];

export function buildLongRestPk3() {
  const m = new UdmfMap();
  const flat = { heightceiling: 384, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5",
    lightlevel: 192 };
  const room = m.room(0, 0, 2048, 2048, { heightfloor: 0, ...flat },
    () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.block(256, 1200, 512, 1456, { heightfloor: 0, id: LIFT_TAG, ...flat }, room,
    () => ({ texturebottom: "STARTAN2" }));
  m.thing({ x: WALK.x, y: WALK.from, angle: 90, type: 1 });
  addPlayerStarts(m, [[1000, 300], [1100, 300], [1200, 300]]);
  m.thing({ x: 64, y: 64, angle: 0, type: 20620, id: CANARY_TID });
  KINDS.forEach((_, k) => m.thing({ x: 400 + 160 * k, y: 800, angle: 270, type: 20610 + k,
    id: KIND_TID + k }));
  for (const x of [320, 448]) m.thing({ x, y: 1328, angle: 270, type: 20621 });
  m.thing({ x: WALK.x, y: WALK.post, angle: 270, type: 20622 });
  m.thing({ x: 1400, y: 800, angle: 270, type: 20623, id: PUSHED_TID });
  const behavior = acsScripts(SCRIPTS, STRINGS);
  return pk3([{ name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m, { behavior })) },
    { name: "decorate.txt", data: DECORATE }]);
}

const logged = (text, label, k) => [...String(text ?? "")
  .matchAll(new RegExp(`${label} ${k} (-?\\d+)`, "g"))].map((r) => Number(r[1]));
export const marksOf = (text, k) => logged(text, "zxmark", k);
export const setsOf = (text, k) => logged(text, "zxset", k);

// [Kaori-Chani] A kind's marks apart as its frames are, a client script's each ACT past its set.
export function markFaults(marks, sets, c, least) {
  if (marks.length < least) return [`its ${c.name} monster acted ${marks.length} times, under the `
    + `${least} its time holds`];
  const off = marks.slice(2).map((m, i) => m - marks[i + 1] - c.every)
    .filter((d) => Math.abs(d) > SLACK);
  const late = sets.slice(0, -1).map((s) => (marks.find((m) => m >= s) ?? Infinity) - s - ACT)
    .filter((d) => Math.abs(d) > SLACK);
  const faults = off.length ? [`its ${c.name} monster acted ${off.join(", ")} tics off its `
    + `${c.every}`] : [];
  return [...faults, ...(late.length ? [`its ${c.name} monster acted ${late.join(", ")} tics off `
    + `the ${ACT} after its client's script set it`] : [])];
}

// [Kaori-Chani] The walk up to the post: it stops touching it, and is never drawn inside it.
export function walkFaults(ys) {
  const top = Math.max(...ys.map((y) => y / 65536));
  if (!ys.length || (top < STOP_Y - 2)) return ["the walk never reached the post"];
  return top > STOP_Y + 1 ? [`the walk went ${(top - STOP_Y).toFixed(1)} units into the post`] : [];
}

// [Kaori-Chani] The speeds read after each push by the handle: the server's own, none.
export function pushFaults(read) {
  if (read.length < 3) return [`its script pushed a monster ${read.length} times, under 3`];
  const kept = read.filter((a) => a !== 0).length;
  return kept ? [`${kept} of ${read.length} pushes by a handle stayed on the mirror`] : [];
}

// [Kaori-Chani] The riders' heights, read together on the server and a client as the lift goes and
// once it stands: within `slack` of the server's then, and on them at the end.
export function riderFaults(pairs, slack) {
  const at = (rows) => rows.filter((r) => r.c === RIDER).map((r) => r.z).sort((a, b) => a - b);
  const last = pairs.at(-1).map(at);
  if ((last[0].length !== 2) || last[0].some((z) => z !== RISE)) return ["the lift never rose"];
  const worst = Math.max(...pairs.map(([s, c]) => Math.max(...at(s)
    .map((z, i) => Math.abs(z - (at(c)[i] ?? Infinity))))));
  if (last[1].some((z) => z !== RISE)) return [`its riders stand at ${last[1].join(", ")}`];
  return worst > slack ? [`its riders were ${worst.toFixed(1)} units off the server's`] : [];
}

// [Kaori-Chani] The [snap] rests lines since, summed.
export function restsOf(text) {
  const rows = [...String(text ?? "").matchAll(
    /rests: (\d+) visits passed over.*?(\d+) checked, (\d+) differed(?: \(([^)]*)\))?/g)];
  const sum = (k) => rows.reduce((n, r) => n + Number(r[k]), 0);
  return { skipped: sum(1), checked: sum(2), differed: sum(3), first: rows.find((r) => r[4])?.[4] };
}
export function restFaults(r, check) {
  if (!r.skipped) return ["no mirror of its rested"];
  if (!check) return [];
  if (!r.checked) return ["no rest of its was checked"];
  return r.differed ? [`${r.differed} of ${r.checked} rests checked differed (${r.first})`] : [];
}

export async function judgeNetplay(set, label, { config = {} } = {}) {
  const sc = set.server.c, player = set.clients[0];
  for (const m of set.clients)
    await cap.exec(m.c, `fua_snap_stats 2; fua_csnap_restcheck ${config.check ? 1 : 0}`,
      { quietMs: 100 });
  await cap.exec(sc, "puke 1", { quietMs: 100 });
  await cap.waitTics(sc, WARM_TICS);
  const froms = new Map(set.clients.map((m) => [m, readEngineLog(m.inst).length]));
  const logOf = (m) => readEngineLog(m.inst).slice(froms.get(m));
  await cap.send(player.c, "+forward");
  await cap.waitTics(sc, WALK.tics);
  await cap.exec(player.c, "-forward", { quietMs: 60 });
  await cap.exec(sc, "puke 3", { quietMs: 60 });
  const read = () => Promise.all([sc, player.c].map((c) => actorRows(c, { mirrors: true })));
  const pairs = [];
  for (let k = 0; k < 12; k++) { pairs.push(await read()); await cap.waitTics(sc, 5); }
  await cap.waitTics(sc, WATCH_TICS - WALK.tics - 240);
  pairs.push(await read());
  const early = new Map(set.clients.map((m) => [m, logOf(m)]));
  await cap.exec(player.c, "puke 2", { quietMs: 60 });
  await cap.waitTics(sc, AFTER_TICS);
  const faults = [], named = [];
  for (const m of set.clients) {
    const text = logOf(m), rests = restsOf(text);
    const own = KINDS.flatMap((c, k) => markFaults(marksOf(c.set ? early.get(m) : text, k),
      setsOf(early.get(m), k), c, Math.floor(WATCH_TICS / c.every) - 2));
    own.push(...pushFaults(logged(text, "zxpush", 0)));
    if (m === player) own.push(...walkFaults(logged(text, "zxwalk", 0)),
      ...riderFaults(pairs, config.lag ? 24 : 10));
    faults.push(...[...own, ...restFaults(rests, config.check)].map((f) => `${who(m)}: ${f}`));
    named.push(`${who(m)} passed over ${rests.skipped} visits`
      + (config.check ? `, ${rests.checked} checked` : ""));
  }
  const r = result(label, faults, "every monster that stood long acted on its tic");
  return { ...r, line: `${r.line}; ${named.join("; ")}` };
}

const level3 = { players: 1, observers: 1, serverCvars: { ...SNAP_SERVER_CVARS } };
export const CONFIGS = [
  { name: "snap3", ...level3 },
  // [Kaori-Chani] Each rest visited once on the way, at any of its tics, which must change nothing.
  { name: "snap3check", ...level3, check: true },
  { name: "snap3ping100", ...level3, lag: "100,100" },
];

runScenarioIfMain(import.meta.url, () => ({ name: "netlongrest", wad: buildLongRestPk3(),
  maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
