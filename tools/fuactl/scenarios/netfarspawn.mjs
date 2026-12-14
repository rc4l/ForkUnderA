// [Kaori-Chani] A near and a far spawner at one cadence, the clients' frames slowed past a tic
// apart: exit 0 when each client's own markers from the far one, a FAR mirror at level 3, match the
// near one's, so the frames its rotor skips lose none of its spawns.
//
// usage:  node scenarios/netfarspawn.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { addPlayerStarts, actorRows, who, result } from "../src/netacs.mjs";
import { SNAP_SERVER_CVARS, LEGACY_SERVER_CVARS } from "../src/netplay.mjs";

// [Kaori-Chani] The spawners, the far one well past the clients' lowered far radius, each spawning
// its own marker every PERIOD tics.
export const SPAWNERS = [
  { name: "near", cls: "ZxNearSpawner", ed: 20501, mark: "ZxNearMark", at: [256, 448] },
  { name: "far", cls: "ZxFarSpawner", ed: 20502, mark: "ZxFarMark", at: [3584, 448] },
];
export const PERIOD = 7, ROOM = [3840, 896];
// [Kaori-Chani] The clients' cull radii, the far one under the far spawner's distance by more than
// the hysteresis band, so it is FAR the whole run.
export const CULL_NEAR = 64, CULL_FAR = 128;
// [Kaori-Chani] Each client's frames slowed to about 5 tics apart, as netmirrorworld's part K
// slows them, a FAR mirror's alternate-tic visits then 10 or more tics apart; then the window.
export const STALL_US = 150000, SETTLE_TICS = 70, STALL_TICS = 350;
// [Kaori-Chani] How far the far spawner's markers may fall from the near one's, a phase apart, and
// the fewest the near one must show for the window to count.
export const SLACK = 2, MIN_MARKS = Math.floor(STALL_TICS / PERIOD / 2);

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

const spawner = ({ cls, ed, mark }) => `
Actor ${cls} ${ed}
{
  Radius 8
  Height 16
  States
  {
  Spawn:
    CAND A 1
  Fire:
    CAND A ${PERIOD} A_SpawnItemEx("${mark}", 0, 0, 0, 0, 0, 0, 0, SXF_NOCHECKPOSITION)
    Loop
  }
}
`;

export const DECORATE = SPAWNERS.map((s) => marker(s.mark) + spawner(s)).join("");

export function buildFarMap() {
  const m = new UdmfMap();
  m.room(0, 0, ROOM[0], ROOM[1], { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8",
    textureceiling: "CEIL3_5", lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 128, y: 384, angle: 0, type: 1 });
  addPlayerStarts(m, [[128, 512], [128, 256], [128, 640]]);
  for (const s of SPAWNERS) m.thing({ x: s.at[0], y: s.at[1], angle: 0, type: s.ed });
  return m;
}

export function buildFarPk3() {
  return pk3([
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", buildFarMap())) },
    { name: "decorate.txt", data: DECORATE },
  ]);
}

// [Kaori-Chani] A machine's own markers by spawner, the server's none of a client's.
export const markCounts = (rows) => Object.fromEntries(SPAWNERS.map((s) =>
  [s.name, (rows || []).filter((r) => (r.c === s.mark) && !r.mirror).length]));

// [Kaori-Chani] A client's faults: too few near markers for the window to count, or far markers
// more than the slack under or over the near one's.
export function markFaults(counts) {
  const faults = [];
  if (counts.near < MIN_MARKS)
    faults.push(`it shows ${counts.near} ZxNearMark, under ${MIN_MARKS}, so the window didn't `
      + "run");
  if (Math.abs(counts.far - counts.near) > SLACK)
    faults.push(`it shows ${counts.far} ZxFarMark against ${counts.near} ZxNearMark, more than `
      + `${SLACK} apart, so the far spawner's mirror lost ${counts.near - counts.far} spawns`);
  return faults;
}

export async function judgeNetplay(set, label) {
  const sc = set.server.c;
  await cap.waitTics(sc, SETTLE_TICS);
  for (const m of set.clients) {
    await cap.exec(m.c, "fua_gamethread 0");
    await cap.exec(m.c, `fua_debug_framestall_us ${STALL_US}`);
  }
  await cap.waitTics(sc, STALL_TICS);
  for (const m of set.clients) await cap.exec(m.c, "fua_debug_framestall_us 0");
  // [Kaori-Chani] Ten tics for the clients' last slowed frames to land before the read.
  await cap.waitTics(sc, 10);
  const faults = [];
  const named = [];
  for (const m of set.clients) {
    const counts = markCounts(await actorRows(m.c, { all: true }));
    faults.push(...markFaults(counts).map((f) => `${who(m)}: ${f}`));
    named.push(`${who(m)} near ${counts.near}, far ${counts.far}`);
  }
  return result(label, faults,
    `the far spawner's markers match the near one's: ${named.join("; ")}`);
}

// [Kaori-Chani] Legacy as the control, where each client's own copies spawn, then level 3; the
// clients' cull radii lowered and their game thread off, so the stall slows their tics' frames.
export const CLIENT_CVARS = { fua_csnap_cull_near: CULL_NEAR, fua_csnap_cull_far: CULL_FAR };
export const CONFIGS = [
  { name: "legacy", players: 1, observers: 1, serverCvars: LEGACY_SERVER_CVARS,
    clientCvars: CLIENT_CVARS },
  { name: "snap3", players: 1, observers: 1,
    serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 }, clientCvars: CLIENT_CVARS },
];

runScenarioIfMain(import.meta.url, () => ({ name: "netfarspawn", wad: buildFarPk3(),
  maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
