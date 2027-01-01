// [MGOOOOOO] What Hexen's and Heretic's own classes make on each client, their debris, smoke, sparks, leaves, dirt and feathers, which the server makes for itself alone and tells nobody of; exit 0 when
// every client draws each effect, and none twice.
//
// usage:  node scenarios/netravenfx.mjs [port] [--config level2|legacy|snap3]
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callSpecial, PCD, SCRIPT } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { who, addPlayerStarts, repliesEachTic } from "../src/netacs.mjs";
import { LEVEL2_SNAP_CVARS, SNAP_SERVER_CVARS, LEGACY_SERVER_CVARS } from "../src/netplay.mjs";

const WAKE = 1, CELL = 512, COLUMNS = 4, LEFT = 768, TICS = 105, FIRST_TID = 100, SPIKES = 6;
const loop = (action) => ["Spawn: TNT1 A -1", "Stop", `Go: TNT1 A 1 ${action}`, "Loop", "Melee:", "Stop", "Missile:", "Stop"];
// [MGOOOOOO] A thing whose first frame's sprite no loaded file has isn't put on the map, so the ones that play their own states begin with none.
const OWN = ["Spawn: TNT1 A 1", "Goto Super::Spawn"];
const once = (action) => ["Spawn: TNT1 A -1", "Stop", `Go: TNT1 A 5 ${action}`, "TNT1 A -1", "Stop"];
// [MGOOOOOO] Each effect: the class whose it is, its states unless its own play, how it is started, what it makes, and the fewest and most of them on screen at one time.
export const SUBJECTS = [
  { says: "a fire demon's rocks", parent: "FireDemon", states: once("A_FiredRocks"), makes: /^FireDemonRock\d$/, least: 5, most: 5 },
  { says: "a fire demon blown apart", parent: "FireDemon", states: once("A_FiredSplotch"), makes: /^FireDemonSplotch\d$/, least: 2, most: 2 },
  { says: "a broken pot", parent: "Pottery1", states: once("A_PotteryExplode"), makes: /^PotteryBit$/, least: 3, most: 6 },
  { says: "a dead chicken's feathers", parent: "Chicken", how: "kill", makes: /^Feather$/, least: 5, most: 8 },
  { says: "an ice guy's breath", parent: "IceGuy", states: loop("A_IceGuyLook"), makes: /^IceGuyWisp\d$/ },
  { says: "a walking ice guy's breath", parent: "IceGuy", states: loop("A_IceGuyChase"), makes: /^IceGuyWisp\d$/ },
  { says: "a wraith's missile's trail", parent: "WraithFX1", props: "-MISSILE", states: loop("A_WraithFX2"), makes: /^WraithFX2$/ },
  { says: "a wraith's blow", parent: "Wraith", states: loop("A_WraithFX3"), makes: /^WraithFX3$/ },
  { says: "a flying wraith's sparks", parent: "Wraith", states: loop("A_WraithChase"), makes: /^WraithFX[45]$/ },
  { says: "a wraith out of the ground", parent: "WraithBuried", how: "switch", angle: 180, dormant: true, makes: /^Dirt\d$/ },
  { says: "spikes out of the ground", parent: "ThrustFloorDown", how: "switch", count: SPIKES, makes: /^Dirt\d$/ },
  { says: "a hanging corpse's blood", parent: "ZCorpseLynchedNoHeart", states: loop("A_CorpseBloodDrip"), height: 96, makes: /^CorpseBloodDrip$/ },
  { says: "fog", parent: "FogSpawner", args: [10, 10, 1, 10], makes: /^FogPatch/ },
  { says: "leaves", parent: "LeafSpawner", height: 64, makes: /^Leaf\d$/ },
];
const DECORATE = SUBJECTS.map((s, i) => `ACTOR ZxFx${i} : ${s.parent} ${30650 + i}\n{\n${s.states ? "Speed 0" : ""}\n${s.props || ""}\nStates\n{\n${(s.states || OWN).join("\n")}\n}\n}\n`).join("\n");
export const placeOf = (i) => ({ x: LEFT + CELL * (i % COLUMNS), y: CELL * (Math.floor(i / COLUMNS) + 0.5) });
const num = (v) => [PCD.PUSHNUMBER, v];
const START = {
  state: (tid) => [...num(tid), ...num(0), ...num(1), PCD.SETACTORSTATE, PCD.DROP],
  kill: (tid) => callSpecial(SPECIAL.Thing_Damage, [tid, 1000, 0]),
  switch: (tid) => callSpecial(SPECIAL.Thing_Activate, [tid]),
};

export function buildRavenPk3() {
  const m = new UdmfMap(), height = CELL * Math.ceil(SUBJECTS.length / COLUMNS);
  m.room(0, 0, LEFT + CELL * COLUMNS, height, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 128, y: height / 2, angle: 0, type: 1 });
  addPlayerStarts(m, [[128, height / 2 - 128], [128, height / 2 + 128]]);
  SUBJECTS.forEach((s, i) => {
    const { x, y } = placeOf(i), args = Object.fromEntries((s.args || []).map((v, a) => [`arg${a}`, v]));
    for (let n = 0; n < (s.count || 1); ++n) m.thing({ x: x + 40 * (n % 3), y: y + 40 * Math.floor(n / 3), height: s.height || 0, angle: s.angle || 0, type: 30650 + i, id: FIRST_TID + i, ...(s.dormant ? { dormant: true } : {}), ...args });
  });
  const code = SUBJECTS.flatMap((s, i) => (s.states ? START.state : START[s.how] || (() => []))(FIRST_TID + i));
  return pk3([{ name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m, { behavior: acsScripts([{ number: WAKE, type: SCRIPT.CLOSED, code: [...code, PCD.TERMINATE] }], ["Go"]) })) },
    { name: "decorate.txt", data: DECORATE }, { name: "mapinfo.txt", data: 'map MAP01 "Raven"\n{\n}\n' }]);
}

// [MGOOOOOO] The most of a subject's effects one reading of a client's world held, near where the subject stands.
export function mostOf(reads, i) {
  const { x, y } = placeOf(i);
  const near = (r) => Math.abs(r.x - x) < CELL / 2 && Math.abs(r.y - y) < CELL / 2;
  return Math.max(0, ...reads.map((rows) => rows.filter((r) => SUBJECTS[i].makes.test(r.c) && near(r)).length));
}

export async function judgeNetplay(set, label) {
  const sc = set.server.c;
  await cap.waitTics(sc, 35);
  const watch = Promise.all(set.clients.map(async ({ c }) => (await repliesEachTic(c, TICS, [["world.actors", { limit: 100000, all: true, mirrors: true }]])).map((t) => t.replies[0]?.actors || [])));
  await cap.exec(sc, `puke ${WAKE}`, { quietMs: 30 });
  const seen = await watch;
  const lines = SUBJECTS.map((s, i) => {
    const got = seen.map((reads) => mostOf(reads, i)), least = s.least || 1, most = s.most || Infinity;
    const ok = got.every((n) => n >= least && n <= most);
    return `${ok ? "PASS" : "FAIL"} ${label} ${s.says}: ${set.clients.map((m, k) => `${who(m)} drew ${got[k]}`).join(", ")}, ${s.most ? `${least === most ? least : `${least} to ${most}`} due` : "some due"}`;
  });
  return { lines, failed: lines.filter((l) => l.startsWith("FAIL")).length };
}

export const CONFIGS = [
  { name: "level2", players: 1, observers: 1, serverCvars: { ...LEVEL2_SNAP_CVARS } },
  { name: "legacy", players: 1, observers: 1, serverCvars: { ...LEGACY_SERVER_CVARS } },
  { name: "snap3", players: 1, observers: 1, serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 } },
];

runScenarioIfMain(import.meta.url, () => ({ name: "netravenfx", wad: buildRavenPk3(), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
