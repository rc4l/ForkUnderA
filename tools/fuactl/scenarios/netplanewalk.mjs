// [Kaori-Chani] Gunners firing slow missiles east down six lanes, one lane over a lift, with a lift
// and a crusher moving in a room apart, the client alternating fua_csnap_planelocal: exit 0 when
// its walks for a moved plane a tic with it on are under a quarter of those with it off, and both
// are above 0.
//
// usage:  node scenarios/netplanewalk.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callSpecial, PCD, SCRIPT } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import { SNAP_SERVER_CVARS, readEngineLog } from "../src/netplay.mjs";
import * as cap from "../src/capture.mjs";
import { who, result } from "../src/netacs.mjs";

export const GUNNER = "ZxLaneGunner", GUNNER_ED = 20471, ROCKET = "ZxLaneRocket";
// [Kaori-Chani] The missiles' speed, size, the gunners' tics between shots and the height they
// fire at, clear of the lift's top.
export const SPEED = 12, ROCKET_RADIUS = 6, FIRE_TICS = 6, FIRE_HEIGHT = 128;
// [Kaori-Chani] The hall, its lanes' y, the gunners' x, and the lane the lift lies under.
export const HALL_X = 2048, HALL_Y = 896, GUNNER_X = 64;
export const LANES = [128, 256, 384, 512, 640, 768], LIFT_LANE = 2;
// [Kaori-Chani] The lane's lift, from LIFT_X along the lane, LIFT_HALF either side of it, its top.
export const LIFT_TAG = 1, LIFT_X = 768, LIFT_LENGTH = 512, LIFT_HALF = 48, LIFT_HEIGHT = 64;
// [Kaori-Chani] The room apart, east of the hall past any missile's sweep, its lift and crusher.
export const SIDE_X = 2560, SIDE_SIZE = 512, SIDE_LIFT_TAG = 2, CRUSH_TAG = 3;
// [Kaori-Chani] The lifts' speed and wait, and the crusher's speed.
export const LIFT_SPEED = 32, LIFT_WAIT = 8, CRUSH_SPEED = 16;
// [Kaori-Chani] fua_snap_stats's windows, each phase's, and the client's fua_csnap_planelocal in
// each phase, alternating so drift falls on both.
export const STATS_S = 2, WINDOWS = 3, PHASES = [0, 1, 0, 1];
// [Kaori-Chani] The most the walks a tic with the boxes may be of those without.
export const SHARE = 0.25;

export const DECORATE = `
Actor ${GUNNER} ${GUNNER_ED}
{
  Radius 16
  Height 56
  +SOLID
  States
  {
  Spawn:
    TROO F ${FIRE_TICS} A_SpawnProjectile("${ROCKET}", ${FIRE_HEIGHT}, 0, 0, CMF_AIMDIRECTION)
    Loop
  }
}

Actor ${ROCKET}
{
  Projectile
  Radius ${ROCKET_RADIUS}
  Height 8
  Speed ${SPEED}
  Damage 0
  States
  {
  Spawn:
    MISL A 8
    Loop
  Death:
    MISL B 4
    Stop
  }
}
`;

const ROOM = { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8",
  textureceiling: "CEIL3_5", lightlevel: 192 };

// [Kaori-Chani] Run at the map's start on the server: both lifts rise and fall for good and the
// crusher crushes and raises.
export const SCRIPTS = [{ number: 1, type: SCRIPT.OPEN, code: [
  ...callSpecial(SPECIAL.Plat_PerpetualRaise, [LIFT_TAG, LIFT_SPEED, LIFT_WAIT]),
  ...callSpecial(SPECIAL.Plat_PerpetualRaise, [SIDE_LIFT_TAG, LIFT_SPEED, LIFT_WAIT]),
  ...callSpecial(SPECIAL.Ceiling_CrushAndRaise, [CRUSH_TAG, CRUSH_SPEED, 0]),
  PCD.TERMINATE] }];

export function buildPlaneWalkMap() {
  const m = new UdmfMap();
  const wall = () => ({ side: { texturemiddle: "STARTAN2" } });
  const hall = m.room(0, 0, HALL_X, HALL_Y, ROOM, wall);
  const y = LANES[LIFT_LANE];
  m.block(LIFT_X, y - LIFT_HALF, LIFT_X + LIFT_LENGTH, y + LIFT_HALF,
    { ...ROOM, heightfloor: LIFT_HEIGHT, id: LIFT_TAG }, hall,
    () => ({ texturebottom: "STARTAN2" }));
  const side = m.room(SIDE_X, 0, SIDE_X + SIDE_SIZE, SIDE_SIZE, ROOM, wall);
  m.block(SIDE_X + 64, 64, SIDE_X + 192, 192, { ...ROOM, heightfloor: LIFT_HEIGHT,
    id: SIDE_LIFT_TAG }, side, () => ({ texturebottom: "STARTAN2" }));
  m.block(SIDE_X + 256, 256, SIDE_X + 448, 448, { ...ROOM, id: CRUSH_TAG }, side,
    () => ({ texturetop: "STARTAN2" }));
  m.thing({ x: 128, y: HALL_Y - 48, angle: 0, type: 1 });
  for (const ly of LANES) m.thing({ x: GUNNER_X, y: ly, angle: 0, type: GUNNER_ED });
  return m;
}

export function buildPlaneWalkPk3() {
  const behavior = acsScripts(SCRIPTS, []);
  return pk3([
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", buildPlaneWalkMap(), { behavior })) },
    { name: "decorate.txt", data: DECORATE },
  ]);
}

// [Kaori-Chani] The newest extrap clamps line's walks for a moved plane, their mean a tic, and the
// traced mirrors, null with no line.
export function readWalks(text) {
  const re = new RegExp(String.raw`\[snap\] extrap clamps: [^\n]*?\| (\d+) walks for a moved `
    + String.raw`plane, ([\d.]+) a tic[^|\n]*\| (\d+) traced:`, "g");
  const all = [...String(text ?? "").matchAll(re)];
  if (!all.length) return null;
  const [, walks, perTic, traced] = all[all.length - 1].map(Number);
  return { walks, perTic, traced };
}

const mean = (xs) => xs.reduce((n, x) => n + x, 0) / xs.length;

// [Kaori-Chani] The verdict over the phases, each { local, walks }: missiles traced in each, moved
// planes walked them again in each, and with the boxes under SHARE of the walks without.
export function judgeWalks(label, phases) {
  const faults = [];
  for (const [k, p] of phases.entries()) {
    const name = `phase ${k + 1} (fua_csnap_planelocal ${p.local})`;
    if (!p.walks) {
      faults.push(`${name}: no extrap clamps line with the walks for a moved plane`);
      continue;
    }
    if (p.walks.traced === 0) faults.push(`${name}: no missile traced`);
    else if (p.walks.walks === 0) {
      faults.push(`${name}: no walk for a moved plane, so ` + (p.local
        ? "the lane over the lift was never read again" : "no plane moved near a trace"));
    }
  }
  const read = (local) => phases.filter((p) => (p.local === local) && p.walks)
    .map((p) => p.walks.perTic);
  const off = read(0), on = read(1);
  let summary = "no phases read";
  if (off.length && on.length) {
    const offTic = mean(off), onTic = mean(on);
    if (!(onTic < SHARE * offTic)) {
      faults.push(`walks for a moved plane a tic ${onTic.toFixed(2)} with the boxes, not under `
        + `${SHARE} of ${offTic.toFixed(2)} without`);
    }
    summary = `walks for a moved plane a tic ${offTic.toFixed(2)} walking every trace and `
      + `${onTic.toFixed(2)} by the boxes`;
  }
  return result(label, faults, summary);
}

export async function judgeNetplay(set, label) {
  const [client] = set.clients;
  await cap.exec(client.c, `fua_snap_stats ${STATS_S}`, { quietMs: 100 });
  const phases = [];
  for (const local of PHASES) {
    await cap.exec(client.c, `fua_csnap_planelocal ${local}`, { quietMs: 100 });
    const from = readEngineLog(client.inst).length;
    await cap.sleep(STATS_S * 1000 * WINDOWS);
    phases.push({ local, walks: readWalks(readEngineLog(client.inst).slice(from)) });
  }
  await cap.exec(client.c, "fua_csnap_planelocal 1", { quietMs: 100 });
  await cap.exec(client.c, "fua_snap_stats 0", { quietMs: 100 });
  return judgeWalks(`${label} ${who(client)}`, phases);
}

// [Kaori-Chani] Level 3 and one player.
export const CONFIGS = [{ name: "snap3", players: 1,
  serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 } }];

runScenarioIfMain(import.meta.url, () => ({ name: "netplanewalk", wad: buildPlaneWalkPk3(),
  maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
