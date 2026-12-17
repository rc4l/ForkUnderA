// [Doruk-Aksoy] Decorations whose loop spawns client-side sparks behind A_CheckSightOrRange or A_CheckRange: exit 0 when every client, a late joiner too, holds the sparks of those near the players and none of those in a sealed room past the range, as a 3.3 client's own copy stopped them, on snapshot level 3.
//
// usage:  node scenarios/netrangegate.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import { onSnapshots, addPlayerStarts, who, countsByName } from "../src/netacs.mjs";
import { addClient } from "../src/netplay.mjs";
import * as cap from "../src/capture.mjs";

const ROOM = { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };
const WALL = { texturemiddle: "STARTAN2" };
export const DECO = "ZxRangeGate";
export const SPARK = "ZxRangeGateSpark";
// [Doruk-Aksoy] The checks' range: the near row stands 320 units from the starts, the far room over 1,000 away.
export const RANGE = 512;

// [Doruk-Aksoy] Each decoration by its check and room: a check's near copy sparks, its far copy stops, and the unchecked far copy shows a far mirror animates at all.
export const KINDS = [
  { name: "SightNear", check: "A_CheckSightOrRange", far: false, ednum: 30111 },
  { name: "SightFar", check: "A_CheckSightOrRange", far: true, ednum: 30112 },
  { name: "RangeNear", check: "A_CheckRange", far: false, ednum: 30113 },
  { name: "RangeFar", check: "A_CheckRange", far: true, ednum: 30114 },
  { name: "PlainFar", check: null, far: true, ednum: 30115 },
];

// [Doruk-Aksoy] A loop as DnD's torches have it: the check jumps past the spawner to the lit frame when no player is near.
export function decoration(kind) {
  const check = kind.check ? `${kind.check}(${RANGE}, 2)` : "";
  return `actor ${DECO}${kind.name} ${kind.ednum}
{
  Radius 8
  Height 32
  +NOGRAVITY
  States
  {
  Spawn:
    SMRT A 1
    SMRT A 0 ${check}
    SMRT A 0 A_SpawnItemEx("${SPARK}${kind.name}", 0, 0, 40, 0, 0, 1)
    SMRT A 2 bright
    Goto Spawn+1
  }
}
`;
}

export function decorate() {
  const spark = `actor ${SPARK}
{
  RenderStyle Add
  +NOBLOCKMAP
  +NOGRAVITY
  +NOINTERACTION
  +CLIENTSIDEONLY
  States
  {
  Spawn:
    PUFF ABCD 4 bright
    Stop
  }
}
`;
  return [spark, ...KINDS.map((k) => `actor ${SPARK}${k.name} : ${SPARK} {}\n`), ...KINDS.map(decoration)].join("\n");
}

// [Doruk-Aksoy] The players' room with the near row, and a sealed room 1,024 units east with the far row, which no player can see or reach.
export function buildMap() {
  const m = new UdmfMap();
  m.room(0, 0, 1024, 1024, ROOM, () => ({ side: WALL }));
  m.room(2048, 0, 3072, 1024, ROOM, () => ({ side: WALL }));
  m.thing({ x: 512, y: 128, angle: 90, type: 1 });
  addPlayerStarts(m, [[448, 128], [576, 128], [384, 128]]);
  const near = KINDS.filter((k) => !k.far);
  const far = KINDS.filter((k) => k.far);
  near.forEach((k, i) => m.thing({ x: 416 + i * 192, y: 448, angle: 270, type: k.ednum }));
  far.forEach((k, i) => m.thing({ x: 2368 + i * 192, y: 512, angle: 270, type: k.ednum }));
  return m;
}

export function buildRangeGatePk3() {
  return pk3([
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", buildMap())) },
    { name: "decorate.txt", data: decorate() },
  ]);
}

// [Doruk-Aksoy] A decoration sparking every 2 tics, each spark living 16, keeps 8 alive; fewer than 3 is one that stopped.
export const MIN_SPARKS = 3;

export const sparksOf = (reply) => countsByName(reply, SPARK, KINDS.map((k) => k.name));
// [Doruk-Aksoy] A world.actors reply's decorations by name, a level-3 client's mirrors among them, which world.thinkers leaves out.
export const decorationsOf = (reply) => countsByName({ thinkers: (reply?.actors || []).map((a) => ({ class: a.c, count: 1 })) }, DECO, KINDS.map((k) => k.name));

// [Doruk-Aksoy] Each decoration a machine lacks, and each whose sparks are wrong: a checked far one must hold none, every other at least MIN_SPARKS.
export function gateFaults(decos, sparks) {
  const faults = [];
  for (const k of KINDS) {
    const n = sparks[k.name] || 0;
    if ((decos[k.name] || 0) < 1) faults.push(`no ${DECO}${k.name}`);
    else if (k.far && k.check && n > 0) faults.push(`${n} ${SPARK}${k.name} past ${k.check}'s range`);
    else if (!(k.far && k.check) && n < MIN_SPARKS) faults.push(`${n} ${SPARK}${k.name}`);
  }
  return faults;
}

export async function judgeNetplay(set, label) {
  const lines = [];
  let failed = 0;
  const report = (name, faults, pass) => {
    lines.push(faults.length ? `FAIL ${label} ${name}: ${faults.join("; ")}` : `PASS ${label} ${name}: ${pass}`);
    if (faults.length) failed++;
  };
  const sweep = async (phase, members) => {
    for (const m of members) {
      const decos = decorationsOf(await m.c.rpc("world.actors", {}));
      const sparks = sparksOf(await m.c.rpc("world.thinkers", { class: SPARK }));
      report(`${who(m)} ${phase}`, gateFaults(decos, sparks), `sparks ${KINDS.map((k) => sparks[k.name]).join("/")}`);
    }
  };
  const serverDecos = decorationsOf(await set.server.c.rpc("world.actors", {}));
  report("server", KINDS.filter((k) => serverDecos[k.name] !== 1).map((k) => `the server holds ${serverDecos[k.name]} ${DECO}${k.name}`), "holds every decoration");
  await cap.waitTics(set.server.c, 70);
  await sweep("in play", set.clients);
  // [Doruk-Aksoy] A late joiner makes every mirror at once, mid-loop.
  const late = await addClient(set, { role: "latejoin" });
  await cap.waitTics(late.c, 70);
  await sweep("after joining", [late]);
  return { lines, failed };
}

export const CONFIGS = onSnapshots([
  { name: "snap3", players: 1, observers: 1, serverCvars: { fua_snap_nolegacy: 3 } },
  { name: "snap3ping100", players: 1, observers: 1, lag: "100,100", serverCvars: { fua_snap_nolegacy: 3 } },
]);

runScenarioIfMain(import.meta.url, () => ({ name: "netrangegate", wad: buildRangeGatePk3(), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
