// [Doruk-Aksoy] Actors and a weapon with a script call in one frame's argument and a client-side spawner in others: exit 0 when every client makes each frame's effects once,
// [Doruk-Aksoy] draws the server's A_Jump branches, and runs none of the server's scripts, a frame whose own argument or { } block calls one being refused.
//
// usage:  node scenarios/netframespecials.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callFunc, ACSF, PCD, SCRIPT } from "../src/acs.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { addPlayerStarts, actorRows, who, result } from "../src/netacs.mjs";
import { readEngineLog, SNAP_SERVER_CVARS } from "../src/netplay.mjs";
import { drawsOf, drawFaults } from "./netjumpdraw.mjs";

export const MARK = "NfsMark", WEAPON = "NfsGun";
// [Doruk-Aksoy] The gun's entries by button: the client-side casing each spawns and the server's own spawn that counts its presses. Another client fires Fire itself, and has a Reload from its records alone.
export const PRESSES = [{ button: "attack", casing: "NfsCasing", shot: "NfsShot" }, { button: "reload", casing: "NfsClip", shot: "NfsReload" }];
const [FIRE, RELOAD] = PRESSES;
export const ROUNDS = 16, ROUND_TICS = 6, LEAD_TICS = 105, STEP = 8;
export const SHOTS = 5, PRESS_TICS = 4, SHOT_GAP = 35, SETTLE_TICS = 35, MORE = 350;
export const LANE_X = 256, ROOM = [1024, 1920];

// [Doruk-Aksoy] The server's script: logs the lane it is called for and gives 1.
export const ROLL = "NfsRoll", BRANCH = "NfsBranch", DONE = "NfsDone";
export const LOG = { [ROLL]: "nfs roll ", [BRANCH]: "nfs branch ", [DONE]: "nfs done " };
export const roll = (id) => `ACS_NamedExecuteWithResult("${ROLL}", ${id})`;
const spawnAt = (x) => `A_SpawnItemEx("${MARK}", ${x}, 0, 0, 0, 0, 0, 0, SXF_NOCHECKPOSITION | SXF_CLIENTSIDE)`;
const spawn = (i) => spawnAt(STEP * (i + 1));
const each = (f) => Array.from({ length: ROUNDS }, (_, i) => f(i)).flat();
const plain = (i) => `BAL1 A ${ROUND_TICS} ${spawn(i)}`;
// [Doruk-Aksoy] The frame that puts the class among those with a script call in an argument.
const special = (id) => `BAL1 A 0 A_SetScale(${roll(id)})`;
const all = each((i) => i + 1);

// [Doruk-Aksoy] A lane whose rounds draw an A_Jump, after a frame of the same tic where one is given, and the branch it takes: its number told apart by lane.
export const branchArg = (id, i) => id * 100 + i + 1;
const jumping = (id, before = null) => ({ id, want: null,
  rounds: each((i) => [...(before ? [`BAL1 A 0 ${before}`] : []), `BAL1 A ${ROUND_TICS / 2} A_Jump(128, "B${i}")`, `BAL1 A ${ROUND_TICS / 2}`, `R${i}:`]),
  after: each((i) => [`B${i}:`, `BAL1 B 0 ACS_NamedExecuteAlways("${BRANCH}", 0, ${branchArg(id, i)})`, `BAL1 B ${ROUND_TICS / 2} ${spawn(i)}`, `Goto R${i}`]) });

// [Doruk-Aksoy] Each lane: its rounds' frames, the steps its marks stand at on a client (null for the server's branches), and any other frames, properties or parent.
export const LANES = [
  { name: "missile", id: 0, props: ["Speed 0", "Radius 4", "Height 8", "+MISSILE"], rounds: each(plain), want: all },
  { name: "child", id: 0, parent: "NfsMissile", want: all },
  { name: "own", id: 2, rounds: each((i) => `BAL1 A ${ROUND_TICS} ${spawnAt(`${STEP * (i + 1)} * ${roll(2)}`)}`), want: [] },
  { name: "block", id: 3, rounds: each((i) => `BAL1 A ${ROUND_TICS} { ${spawn(i)}; }`), want: all },
  { name: "gated", id: 4, rounds: each((i) => `BAL1 A ${ROUND_TICS} { ${roll(4)}; ${spawn(i)}; }`), want: [] },
  { name: "blockarg", id: 5, rounds: each((i) => `BAL1 A ${ROUND_TICS} { ${spawnAt(`${STEP * (i + 1)} * ${roll(5)}`)}; }`), want: [] },
  { name: "jump", ...jumping(6) },
  // [Doruk-Aksoy] A frame a mirror refuses ahead of the draw, which the server numbered: a spawning block, an A_Jump calling a script, and one steered by a read a mirror lacks, both jumps landing on the next frame either way.
  { name: "afterblock", ...jumping(10, `{ ${roll(10)}; ${spawn(ROUNDS)}; }`) },
  { name: "afterjump", ...jumping(11, `A_Jump(128, ${roll(11)})`) },
  { name: "afterread", ...jumping(12, "A_Jump(gametic > 0 ? 128 : 0, 1)") },
  // [Doruk-Aksoy] A refused block whose own A_Jump the server numbers besides it.
  { name: "afterboth", ...jumping(13, `{ ${roll(13)}; ${spawn(ROUNDS)}; return A_Jump(128, 1); }`) },
  // [Doruk-Aksoy] A script call in A_Jump's second label, each naming the next frame, so the walk reads every label given.
  { name: "label", id: 7, rounds: each((i) => [`BAL1 A 1 A_Jump(256, 1, ${roll(7)})`, `BAL1 A ${ROUND_TICS - 1} ${spawn(i)}`]), want: all },
  // [Doruk-Aksoy] A user variable a script sets, stepped and read by frames that call none.
  { name: "uservar", id: 8, vars: ["var int user_n;"], first: `BAL1 A 0 A_SetUserVar("user_n", ${roll(8)})`,
    rounds: each(() => ['BAL1 A 0 A_SetUserVar("user_n", user_n + 1)', `BAL1 A ${ROUND_TICS} ${spawnAt(`${STEP} * user_n`)}`]), want: all.map((n) => n + 1) },
  { name: "setup", id: 9, rounds: [], after: ["ClientSetup:", `TNT1 A 0 ${spawn(0)}`, "Stop"], want: [1] },
].map((l, k) => ({ ...l, actor: `Nfs${l.name[0].toUpperCase()}${l.name.slice(1)}`, y: 128 + 128 * k, k }));

const states = (lane) => ["Spawn:", "BAL1 A 1", lane.first ?? special(lane.id), `BAL1 A ${LEAD_TICS}`, ...lane.rounds,
  `BAL1 A 0 ACS_NamedExecuteAlways("${DONE}", 0, ${lane.id})`, "BAL1 A -1", "Stop", ...(lane.after ?? [])];
export const decorateOf = (lane) => (lane.parent ? `actor ${lane.actor} : ${lane.parent}\n{\n}\n`
  : `actor ${lane.actor}\n{\n  +NOGRAVITY\n${[...(lane.props ?? []), ...(lane.vars ?? [])].map((p) => `  ${p}\n`).join("")}`
    + `  States\n  {\n${states(lane).map((s) => `    ${s}\n`).join("")}  }\n}\n`);
const lasting = (name) => `actor ${name}\n{\n  +NOINTERACTION\n  States\n  {\n  Spawn:\n    TNT1 A 3500\n    Stop\n  }\n}\n`;
const casing = (cls, flags) => `A_SpawnItemEx("${cls}", 0, 0, 32, 0, 0, 0, 0${flags})`;

// [Doruk-Aksoy] The gun's script call sits in a frame no one fires.
export const DECORATE = [MARK, ...PRESSES.flatMap((p) => [p.casing, p.shot])].map(lasting).join("") + LANES.map(decorateOf).join("") + `actor ${WEAPON} : Weapon
{
  Weapon.SelectionOrder 1
  Weapon.AmmoUse 0
  States
  {
  Ready:
    PISG A 1 A_WeaponReady(WRF_ALLOWRELOAD)
    Loop
  Deselect:
    PISG A 1 A_Lower
    Loop
  Select:
    PISG A 1 A_Raise
    Loop
  Fire:
    PISG A 0 ${casing(FIRE.shot, "")}
    PISG B 6 ${casing(FIRE.casing, ", SXF_CLIENTSIDE")}
    PISG C 6
    Goto Ready
  Reload:
    PISG A 0 ${casing(RELOAD.shot, "")}
    PISG B 6 ${casing(RELOAD.casing, ", SXF_CLIENTSIDE")}
    PISG C 6
    Goto Ready
  AltFire:
    PISG A 6 A_SetScale(${roll(20)})
    Goto Ready
  }
}
`;

export const STRINGS = [LOG[ROLL], LOG[BRANCH], LOG[DONE], ...LANES.map((l) => l.actor)];
const logArg = (i) => [PCD.BEGINPRINT, PCD.PUSHNUMBER, i, PCD.PRINTSTRING, PCD.PUSHSCRIPTVAR, 0, PCD.PRINTNUMBER, PCD.ENDLOG];
export const SCRIPTS = [
  { number: 1, type: SCRIPT.CLOSED, code: [...LANES.flatMap((l) => [
    ...callFunc(ACSF.SpawnForced, [3 + l.k, LANE_X * 65536, l.y * 65536, 32 * 65536, 0, 0]), PCD.DROP]), PCD.TERMINATE] },
  { name: ROLL, type: SCRIPT.CLOSED, args: 1, code: [...logArg(0), PCD.PUSHNUMBER, 1, PCD.SETRESULTVALUE, PCD.TERMINATE] },
  { name: BRANCH, type: SCRIPT.CLOSED, args: 1, code: [...logArg(1), PCD.TERMINATE] },
  { name: DONE, type: SCRIPT.CLOSED, args: 1, code: [...logArg(2), PCD.TERMINATE] },
];

export function buildFrameSpecialsPk3() {
  const m = new UdmfMap();
  m.room(0, 0, ROOM[0], ROOM[1], { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 },
    () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 768, y: 512, angle: 180, type: 1 });
  addPlayerStarts(m, [[768, 640], [768, 768], [768, 896]]);
  return pk3([{ name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m, { behavior: acsScripts(SCRIPTS, STRINGS) })) },
    { name: "decorate.txt", data: DECORATE }]);
}

// [Doruk-Aksoy] The numbers a machine's console logged after a script's line, in order.
export const logged = (text, script) => [...String(text || "").matchAll(new RegExp(`${LOG[script]}(\\d+)`, "g"))].map((m) => Number(m[1]));

// [Doruk-Aksoy] The lanes that draw, and the rounds whose branch the server logged for one.
export const DRAWN = LANES.filter((l) => !l.want);
export const branchesOf = (log, lane) => logged(log, BRANCH).filter((n) => Math.floor(n / 100) === lane.id).map((n) => n % 100);

// [Doruk-Aksoy] The steps a lane's marks stand at on one machine, in order.
export const stepsOf = (rows, lane) => (rows || []).filter((r) => r.c === MARK && Math.abs(r.y - lane.y) < 32)
  .map((r) => Math.round((r.x - LANE_X) / STEP)).sort((a, b) => a - b);
const text = (list) => (list.length ? list.join("/") : "none");
const sorted = (list) => [...list].sort((a, b) => a - b);
export const countOf = (rows, cls) => (rows || []).filter((r) => r.c === cls).length;

// [Doruk-Aksoy] The server's faults: a lane that never called its script or ended, no A_Jump branch or no other, shots missing, or a client's effect.
export function serverFaults(log, rows) {
  const faults = [], rolls = logged(log, ROLL), done = logged(log, DONE);
  for (const l of LANES) {
    if (!rolls.includes(l.id)) faults.push(`its ${l.name} lane never ran ${ROLL}`);
    if (!done.includes(l.id)) faults.push(`its ${l.name} lane never ended`);
  }
  for (const l of DRAWN) {
    const took = branchesOf(log, l).length;
    if (took < 1 || took > ROUNDS) faults.push(`its ${l.name} lane took ${took} branches in ${ROUNDS} rounds, so nothing was judged`);
  }
  for (const p of PRESSES)
    if (countOf(rows, p.shot) !== SHOTS) faults.push(`it ran ${countOf(rows, p.shot)} ${p.button} entries, not ${SHOTS}`);
  for (const cls of [MARK, ...PRESSES.map((p) => p.casing)])
    if (countOf(rows, cls)) faults.push(`it made ${countOf(rows, cls)} ${cls}, which only a client makes`);
  return faults;
}

// [Doruk-Aksoy] A client's faults: a server script run, a lane's marks other than its frames make, or casings other than the server's shots.
export function clientFaults(log, rows, serverLog) {
  const faults = [];
  for (const script of [ROLL, BRANCH, DONE])
    if (logged(log, script).length) faults.push(`it ran the server's ${script} for ${text(logged(log, script))}`);
  for (const l of LANES) {
    const want = text(sorted(l.want ?? branchesOf(serverLog, l))), got = text(stepsOf(rows, l));
    if (got !== want) faults.push(`its ${l.name} lane's marks stand at ${got}, not ${want}`);
  }
  for (const p of PRESSES)
    if (countOf(rows, p.casing) !== SHOTS) faults.push(`it holds ${countOf(rows, p.casing)} ${p.casing} of ${SHOTS} ${p.button} entries`);
  return faults;
}

export async function judgeNetplay(set, label) {
  const sc = set.server.c, [player] = set.clients, machines = [set.server, ...set.clients];
  for (const m of machines) await cap.exec(m.c, "fua_snap_debug_jumplog 1", { quietMs: 120 });
  const from = new Map(machines.map((m) => [m, readEngineLog(m.inst).length]));
  const logOf = (m) => readEngineLog(m.inst).slice(from.get(m));
  await cap.exec(player.c, `give ${WEAPON}`);
  await cap.exec(player.c, `use ${WEAPON}`);
  await cap.waitTics(sc, SETTLE_TICS);
  await cap.exec(sc, "puke 1", { quietMs: 100 });
  const ended = () => LANES.every((l) => logged(logOf(set.server), DONE).filter((id) => id === l.id).length
    === LANES.filter((o) => o.id === l.id).length);
  for (let t = 0; t < LEAD_TICS + ROUNDS * ROUND_TICS + MORE && !ended(); t += 5) await cap.waitTics(sc, 5);
  for (const { button } of Array.from({ length: SHOTS }, () => PRESSES).flat()) {
    await cap.exec(player.c, `+${button}`, { quietMs: 60 });
    await cap.waitTics(sc, PRESS_TICS);
    await cap.exec(player.c, `-${button}`, { quietMs: 60 });
    await cap.waitTics(sc, SHOT_GAP);
  }
  await cap.waitTics(sc, SETTLE_TICS);
  const log = logOf(set.server), draws = drawsOf(log, "server");
  const faults = serverFaults(log, await actorRows(sc, { all: true })).map((f) => `${who(set.server)}: ${f}`);
  const named = [];
  for (const m of set.clients) {
    const rows = await actorRows(m.c, { all: true });
    faults.push(...[...clientFaults(logOf(m), rows, log), ...jumpFaults(drawsOf(logOf(m), "mirror"), draws)].map((f) => `${who(m)}: ${f}`));
    named.push(`${who(m)} ${LANES.map((l) => `${l.name} ${stepsOf(rows, l).length}`).join(", ")}, ${PRESSES.map((p) => `${p.button} ${countOf(rows, p.casing)}`).join(", ")}`);
  }
  const r = result(label, faults, "each client makes every frame's effects once, and runs no script of the server's");
  return { ...r, line: `${r.line}; the server took ${DRAWN.map((l) => `${branchesOf(log, l).length} ${l.name}`).join("/")} of ${ROUNDS} branches; ${named.join("; ")}` };
}

// [Doruk-Aksoy] A client's draws against the server's for the drawing lanes' actors alone, as the label lane's are refused.
export function jumpFaults(mirror, server) {
  const drew = new Set(mirror.map((d) => d.id));
  return drew.size === DRAWN.length ? drawFaults(mirror, server.filter((d) => drew.has(d.id)))
    : [`its mirrors drew A_Jump for ${drew.size} actors, not the ${DRAWN.length} drawing lanes'`];
}

export const CONFIGS = [
  { name: "snap3", players: 1, observers: 1, serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 } },
];

runScenarioIfMain(import.meta.url, () => ({ name: "netframespecials", wad: buildFrameSpecialsPk3(), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
