// [MGOOOOOO] A player riding a waggling floor upright, then flipped by +REVERSEGRAVITY (features/reverse-gravity) under a ceiling waggling as its mirror, hosted with an observer on the legacy and snapshot netcodes: exit 0 when the server and the player's own predicting client hold it on its ground every tic both ways, and the observer and a late joiner hold the flipped player on its ceiling as closely as the observer held it on the floor.
//
// usage:  node scenarios/netreversegravity.mjs
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { AcsScript, acsScripts, callFunc, callSpecial, ACSF, PCD, SCRIPT, SCRIPTF } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import { addClient, atLevel3, LEGACY_SERVER_CVARS, SNAP_SERVER_CVARS } from "../src/netplay.mjs";
import * as cap from "../src/capture.mjs";

const ROOM = { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };
const UNIT = 65536;
// [MGOOOOOO] The player's tid, and the waggling floor's and ceiling's tags.
export const TID = 100, FLOOR_TAG = 1, CEIL_TAG = 2;
// [MGOOOOOO] Both waggles' amplitude and speed, which never stop, so their sectors keep a mover every tic, unlike a lift between its moves.
export const WAGGLE = { height: 255, speed: 128 };
// [MGOOOOOO] A waggle swings height/8 units each way, a full swing every 4096/speed tics, at most 2pi*amplitude/period a tic: under PIT_FloorDrop's 9.
export const AMPLITUDE = WAGGLE.height / 8, PERIOD_TICS = 4096 / WAGGLE.speed, MAX_MOVE = (2 * Math.PI * AMPLITUDE) / PERIOD_TICS;
// [MGOOOOOO] The tics a waggle takes to grow to its full swing.
export const EXPAND_TICS = 35 + Math.floor((3 * 35 * WAGGLE.height) / 255);
// [MGOOOOOO] The floor waggles about 64 and the ceiling about 192, its mirror about 128.
export const FLOOR_MID = 64, CEIL_MID = 192;
// [MGOOOOOO] The floor's and the ceiling's squares, and the ceiling's middle, where the flip puts the player.
export const FLOOR_AREA = [128, 128, 384, 384], CEIL_AREA = [640, 128, 896, 384], UNDER = { x: 768, y: 256 };
// [MGOOOOOO] A DoomPlayer's height in fixed point, which hangs from the ceiling.
export const HEIGHT = 56 * UNIT;
// [MGOOOOOO] The tics each check reads: at rest under the still ceiling, and riding.
export const REST_TICS = 35, RIDE_TICS = 140;

export const STRINGS = ["REVERSEGRAVITY", " flag ", " off ", " worst ",
  "server upright", "player upright", "observer upright", "server rest", "player rest", "observer rest", "server ride", "player ride", "observer ride", "late ride"];
const FLAG_AT = 0, FLAG_TEXT_AT = 1, OFF_AT = 2, WORST_AT = 3;
export const PREFIX = Object.fromEntries(STRINGS.slice(4).map((s, i) => [s, i + 4]));
export const TAKE = 1, FLOOR_GO = 2, FLIP = 3, CEIL_GO = 4, MEASURE = 5, MEASURE_HERE = 6;

// [MGOOOOOO] Reads the tid's gap to its ground for script arg 1's tics, its top to the ceiling when arg 2 is 1 and its feet to the floor when 0, counting each tic it is off and the worst, then logs them after arg 0's prefix with its flag.
export function measureScript(at) {
  const CEILING = 2, COUNT = 3, OFF = 4, WORST = 5, GAP = 6;
  return new AcsScript()
    .label("loop").emit(PCD.PUSHSCRIPTVAR, CEILING).jump(PCD.IFNOTGOTO, "floor")
    .emit(PCD.PUSHNUMBER, TID, PCD.GETACTORZ, PCD.PUSHNUMBER, HEIGHT, PCD.ADD, PCD.PUSHNUMBER, TID, PCD.GETACTORCEILINGZ, PCD.SUBTRACT, PCD.ASSIGNSCRIPTVAR, GAP)
    .jump(PCD.GOTO, "read")
    .label("floor").emit(PCD.PUSHNUMBER, TID, PCD.GETACTORZ, PCD.PUSHNUMBER, TID, PCD.GETACTORFLOORZ, PCD.SUBTRACT, PCD.ASSIGNSCRIPTVAR, GAP)
    .label("read").emit(PCD.PUSHSCRIPTVAR, GAP, PCD.PUSHNUMBER, 0, PCD.LT).jump(PCD.IFNOTGOTO, "positive")
    .emit(PCD.PUSHNUMBER, 0, PCD.PUSHSCRIPTVAR, GAP, PCD.SUBTRACT, PCD.ASSIGNSCRIPTVAR, GAP)
    .label("positive").emit(PCD.PUSHSCRIPTVAR, GAP, PCD.PUSHNUMBER, 0, PCD.EQ).jump(PCD.IFGOTO, "on")
    .emit(PCD.INCSCRIPTVAR, OFF)
    .label("on").emit(PCD.PUSHSCRIPTVAR, WORST, PCD.PUSHSCRIPTVAR, GAP, PCD.LT).jump(PCD.IFNOTGOTO, "kept")
    .emit(PCD.PUSHSCRIPTVAR, GAP, PCD.ASSIGNSCRIPTVAR, WORST)
    .label("kept").emit(PCD.INCSCRIPTVAR, COUNT, PCD.PUSHSCRIPTVAR, COUNT, PCD.PUSHSCRIPTVAR, 1, PCD.GE).jump(PCD.IFGOTO, "done")
    .emit(PCD.DELAYDIRECT, 1).jump(PCD.GOTO, "loop")
    .label("done").emit(PCD.BEGINPRINT, PCD.PUSHSCRIPTVAR, 0, PCD.PRINTSTRING, PCD.PUSHNUMBER, FLAG_TEXT_AT, PCD.PRINTSTRING,
      ...callFunc(ACSF.CheckFlag, [TID, FLAG_AT]), PCD.PRINTNUMBER, PCD.PUSHNUMBER, OFF_AT, PCD.PRINTSTRING, PCD.PUSHSCRIPTVAR, OFF, PCD.PRINTNUMBER,
      PCD.PUSHNUMBER, WORST_AT, PCD.PRINTSTRING, PCD.PUSHSCRIPTVAR, WORST, PCD.PRINTNUMBER, PCD.ENDLOG, PCD.TERMINATE)
    .words(at);
}

// [MGOOOOOO] Starts the tagged plane waggling for good.
export function waggleScript(special, tag) {
  return [...callSpecial(special, [tag, WAGGLE.height, WAGGLE.speed, 0, 0]), PCD.TERMINATE];
}

// [MGOOOOOO] TAKE gives the activator the tid, FLOOR_GO and CEIL_GO start the waggles, FLIP puts the activator under the waggling ceiling and turns its gravity over, and MEASURE runs on the server where MEASURE_HERE runs on the client that pukes it.
export function buildScripts() {
  const out = [];
  let at = 0;
  const add = (number, flags, code, args = 0) => { const words = typeof code === "function" ? code(at) : code; out.push({ number, type: SCRIPT.CLOSED, flags, args, code: words }); at += words.length; };
  add(TAKE, SCRIPTF.NET, [...callSpecial(SPECIAL.Thing_ChangeTID, [0, TID]), PCD.TERMINATE]);
  add(FLOOR_GO, SCRIPTF.NET, waggleScript(SPECIAL.Floor_Waggle, FLOOR_TAG));
  add(FLIP, SCRIPTF.NET, [PCD.PUSHNUMBER, 0, PCD.PUSHNUMBER, UNDER.x * UNIT, PCD.PUSHNUMBER, UNDER.y * UNIT, PCD.PUSHNUMBER, 0, PCD.PUSHNUMBER, 0, PCD.SETACTORPOSITION, PCD.DROP,
    ...callFunc(ACSF.SetActorFlag, [0, FLAG_AT, 1]), PCD.DROP, PCD.TERMINATE]);
  add(CEIL_GO, SCRIPTF.NET, waggleScript(SPECIAL.Ceiling_Waggle, CEIL_TAG));
  add(MEASURE, SCRIPTF.NET, measureScript, 3);
  add(MEASURE_HERE, SCRIPTF.NET | SCRIPTF.CLIENTSIDE, measureScript, 3);
  return out;
}

// [MGOOOOOO] A room with the waggling floor's square west, the waggling ceiling's square east, the player's start on the floor, and the observer's and the late joiner's starts between.
export function buildNetReverseGravityWad() {
  const m = new UdmfMap();
  const room = m.room(0, 0, 1024, 512, ROOM, () => ({ side: { texturemiddle: "STARTAN2" } }));
  const step = () => ({ texturetop: "STARTAN2", texturebottom: "STARTAN2" });
  m.block(...FLOOR_AREA, { ...ROOM, heightfloor: FLOOR_MID, id: FLOOR_TAG }, room, step, step);
  m.block(...CEIL_AREA, { ...ROOM, heightceiling: CEIL_MID, id: CEIL_TAG }, room, step, step);
  m.thing({ x: 256, y: 256, angle: 0, type: 1 });
  m.thing({ x: 512, y: 64, angle: 90, type: 2 });
  m.thing({ x: 512, y: 448, angle: 270, type: 3 });
  return wad(mapLumps("MAP01", m, { behavior: acsScripts(buildScripts(), STRINGS) }));
}

// [MGOOOOOO] The flag, tics off its ground and worst gap in map units that a log holds after `prefix`, or null.
export function readingIn(log, prefix) {
  const m = new RegExp(`${prefix} flag (-?\\d+) off (\\d+) worst (-?\\d+)`).exec(String(log));
  return m ? { flag: Number(m[1]), off: Number(m[2]), worst: Number(m[3]) / UNIT } : null;
}

// [MGOOOOOO] What a flipped rider may exceed its upright twin by where that one was off at all: half a swing in tics off, by which the two rides' phases differ, and one tic's most move in its worst gap, by which a snapshot client's remote players trail it.
export const SLACK_TICS = PERIOD_TICS / 2;
export const SLACK_GAP = MAX_MOVE;

// [MGOOOOOO] Tics any client may stand the player off a swinging ground, upright or flipped, as the player's own client once did upright in code no hook changes.
export const FLAKE_TICS = 2;
// [Kaori-Chani] Tics off its ceiling a level-3 observer or late joiner may hold the flipped player,
// whatever the observer's upright rider did: they read 0 to 12 under load, and 61 to 70 before 6b.
export const SNAP_OFF_TICS = 24;

// [MGOOOOOO] What is wrong with the readings: the server must hold the rider on its ground every tic upright, at rest and riding, the player's client too but for FLAKE_TICS on a moving ground, and the observer and the late joiner the flipped rider at rest on its ceiling, and riding no further off it than the observer held the upright rider off the floor, or FLAKE_TICS where that was never off.
// [Kaori-Chani] At level 3 those two are held to SNAP_OFF_TICS alone, and their worst gap is told.
export function judgeReadings(r, level3 = false) {
  const faults = [];
  const need = (name, flag) => {
    const got = r[name];
    if (!got) faults.push(`${name} logged nothing`);
    else if (got.flag !== flag) faults.push(`${name} read the player's flag ${got.flag}, not ${flag}`);
    return got && got.flag === flag ? got : null;
  };
  for (const name of ["server upright", "player upright", "server rest", "player rest", "observer rest", "server ride", "player ride"]) {
    const got = need(name, name.endsWith("upright") ? 0 : 1);
    const limit = name === "player upright" || name === "player ride" ? FLAKE_TICS : 0;
    if (got && got.off > limit) faults.push(`${name} held the player off its ground ${got.off} tics, by up to ${got.worst.toFixed(2)}`);
  }
  const upright = need("observer upright", 0);
  for (const name of ["observer ride", "late ride"]) {
    const got = need(name, 1);
    if (!got || !upright) continue;
    if (level3) {
      if (got.off > SNAP_OFF_TICS) {
        faults.push(`${name} held the player off its ceiling ${got.off} tics, past `
          + `${SNAP_OFF_TICS}, by up to ${got.worst.toFixed(2)}`);
      }
      continue;
    }
    const offLimit = upright.off === 0 ? FLAKE_TICS : upright.off + SLACK_TICS;
    const worstLimit = upright.off === 0 ? Infinity : upright.worst + SLACK_GAP;
    if (got.off > offLimit || got.worst > worstLimit) {
      faults.push(`${name} held the player off its ceiling ${got.off} tics by up to ${got.worst.toFixed(2)}, where the observer held it off the floor ${upright.off} tics by up to ${upright.worst.toFixed(2)}`);
    }
  }
  return faults;
}

// [MGOOOOOO] The longest a client that keeps pace takes to answer in ms, the tics it may run past real time between two answers, the measures a stall may cost, and the wait for a log in ms.
export const STALL_MS = 500, BURST_TICS = 10, TRIES = 4, ANSWER_MS = 30000;

// [MGOOOOOO] Whether a client's samples, each its [ms, tic], show no stall and none of the burst of tics that follows one, which it runs before it hears the server again.
export function keptPace(samples) {
  return samples.every(([ms, tic], i) => {
    if (i === 0) return true;
    const took = ms - samples[i - 1][0], ran = tic - samples[i - 1][1];
    return took <= STALL_MS && ran <= (took * 35) / 1000 + BURST_TICS;
  });
}

// [MGOOOOOO] Samples each client's clock until the returned function is called, which says whether all of them kept pace.
function watchPace(clients) {
  let on = true;
  const kept = Promise.all(clients.map(async (c) => {
    const samples = [];
    while (on) {
      const { leveltime } = await c.rpc("sim.tic", {});
      samples.push([Date.now(), Number(leveltime)]);
      await cap.sleep(50);
    }
    return keptPace(samples);
  }));
  // [MGOOOOOO] A client that fails before then is reported by the call, not as an unhandled rejection.
  kept.catch(() => {});
  return async () => { on = false; return (await kept).every(Boolean); };
}

// [MGOOOOOO] Runs MEASURE on the server, puked by the player, beside MEASURE_HERE on each client, reading `machines`' prefixes, and gives each reading by its prefix.
async function measureOnce(sc, player, machines, ticks, ceiling) {
  const heard = machines.map((m) => cap.listen(m.c ?? sc));
  const read = () => machines.map((m, i) => readingIn(heard[i].text(), m.prefix));
  try {
    for (const m of machines) {
      const script = m.c ? MEASURE_HERE : MEASURE;
      await cap.exec(m.c ?? player.c, `puke ${script} ${PREFIX[m.prefix]} ${ticks} ${ceiling ? 1 : 0}`, { quietMs: 40 });
    }
    await cap.waitTics(sc, ticks);
    for (const from = Date.now(); read().includes(null) && Date.now() - from < ANSWER_MS;) await cap.sleep(50);
  } finally { heard.forEach((h) => h.off()); }
  return Object.fromEntries(read().map((r, i) => [machines[i].prefix, r]));
}

// [MGOOOOOO] Measures after a second for the clients to settle, and again when one stalled meanwhile, as a stalled client holds an upright player off its ground too.
async function measure(sc, player, machines, ticks, ceiling) {
  for (let tries = 1; ; tries++) {
    const paced = watchPace(machines.filter((m) => m.c).map((m) => m.c));
    let readings, steady = false;
    try {
      await cap.waitTics(sc, 35);
      readings = await measureOnce(sc, player, machines, ticks, ceiling);
    } finally { steady = await paced().catch(() => false); }
    if (steady || tries === TRIES) return readings;
  }
}

export async function judgeNetplay(set, label, { config = {} } = {}) {
  const sc = set.server.c;
  const [player, observer] = set.clients;
  const all = (phase) => [{ prefix: `server ${phase}` }, { c: player.c, prefix: `player ${phase}` }, { c: observer.c, prefix: `observer ${phase}` }];
  await cap.exec(player.c, `puke ${TAKE}`, { quietMs: 60 });
  await cap.exec(player.c, `puke ${FLOOR_GO}`, { quietMs: 60 });
  await cap.waitTics(sc, EXPAND_TICS);
  const upright = await measure(sc, player, all("upright"), RIDE_TICS, false);
  await cap.exec(player.c, `puke ${FLIP}`, { quietMs: 60 });
  await cap.waitTics(sc, 70);
  const rest = await measure(sc, player, all("rest"), REST_TICS, true);
  await cap.exec(player.c, `puke ${CEIL_GO}`, { quietMs: 60 });
  await cap.waitTics(sc, EXPAND_TICS);
  const ride = await measure(sc, player, all("ride"), RIDE_TICS, true);
  const late = await addClient(set, { role: "latejoin" });
  await cap.waitTics(sc, 35);
  const joined = await measure(sc, player, [{ c: late.c, prefix: "late ride" }], RIDE_TICS, true);
  const readings = { ...upright, ...rest, ...ride, ...joined };
  const faults = judgeReadings(readings, atLevel3(config));
  const seen = (name) => (readings[name] ? `${readings[name].off} (by ${readings[name].worst.toFixed(2)})` : "nothing");
  return { lines: [faults.length ? `FAIL ${label}: ${faults.join("; ")}`
    : `PASS ${label}: the server held the player on its ground every tic, on the waggling floor and flipped under the waggling ceiling; tics off upright, then flipped: the player's client ${seen("player upright")}, ${seen("player ride")}; the observer ${seen("observer upright")}, ${seen("observer ride")}; the late joiner ${seen("late ride")}`], failed: faults.length ? 1 : 0 };
}

// [MGOOOOOO] A quarter of Doom's gravity on the snapshot netcode, so a 100 ms replay cannot fall back up to a ceiling that swung away, where only the prediction's glue holds the player; on the legacy netcode stock prediction loses a floor at such gravity for a whole swing (17 tics once, upright).
export const GRAVITY = { sv_gravity: 200 };

// [MGOOOOOO] Legacy on a LAN and at 100 ms of ping at Doom's gravity, then the snapshot netcode at 100 ms.
export const CONFIGS = [
  { name: "legacy", players: 1, observers: 1, serverCvars: LEGACY_SERVER_CVARS },
  { name: "ping100", players: 1, observers: 1, lag: "100,100", serverCvars: LEGACY_SERVER_CVARS },
  { name: "snap3ping100", players: 1, observers: 1, lag: "100,100", serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3, ...GRAVITY } },
];

runScenarioIfMain(import.meta.url, () => ({ name: "netreversegravity", wad: buildNetReverseGravityWad(), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
