// [Kaori-Chani] A dormant monster woken to shoot the one player dead with a single hitscan: exit 0
// when every client's obituary names the monster and the dead player's view turns to face it, where
// at level 3 KillPlayer found no actor for the mirrored monster, so a client printed the generic
// death and the dead view never turned.
//
// usage:  node scenarios/netobituary.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callSpecial, PCD, SCRIPT } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { addPlayerStarts, actorRows, who, result } from "../src/netacs.mjs";
import { readEngineLog, SNAP_SERVER_CVARS, LEGACY_SERVER_CVARS } from "../src/netplay.mjs";

export const KILLER = "ZxKiller", KILLER_ED = 20440, KILLER_TID = 21;
export const OBITUARY = "was shot by the zx killer.";
// [Kaori-Chani] The player starts facing east, away from the killer 256 units west of it.
export const PLAYER_SPOT = [512, 256], KILLER_SPOT = [256, 256];
// [Kaori-Chani] How far the dead view may sit from the killer's bearing, which P_DeathThink turns
// toward at up to 5 degrees a tic, then by an eighth of the gap left.
export const FACING_DEGREES = 5;
// [Kaori-Chani] Tics from the wake to the reads: about 20 to the shot, then about 60 to turn.
export const WAIT_TICS = 140;

// [Kaori-Chani] One bullet of 1000, so the shot kills at once and the death is the killer's.
export const DECORATE = `
Actor ${KILLER} ${KILLER_ED}
{
  Monster
  Radius 16
  Height 56
  Health 1000
  +LOOKALLAROUND
  Obituary "%o ${OBITUARY}"
  HitObituary "%o ${OBITUARY}"
  States
  {
  Spawn:
    TROO A 10 A_Look
    Loop
  See:
    TROO E 10 A_FaceTarget
    TROO F 8 A_CustomBulletAttack(0, 0, 1, 1000, "BulletPuff", 0, CBAF_NORANDOM)
    Goto Spawn
  }
}
`;

// [Kaori-Chani] Puked on the server: the killer wakes.
export const SCRIPTS = [
  { number: 1, type: SCRIPT.CLOSED,
    code: [...callSpecial(SPECIAL.Thing_Activate, [KILLER_TID]), PCD.TERMINATE] },
];

export function buildObituaryMap() {
  const m = new UdmfMap();
  m.room(0, 0, 1024, 512, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8",
    textureceiling: "CEIL3_5", lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: PLAYER_SPOT[0], y: PLAYER_SPOT[1], angle: 0, type: 1 });
  addPlayerStarts(m, [[896, 64], [896, 448], [960, 256]]);
  m.thing({ x: KILLER_SPOT[0], y: KILLER_SPOT[1], angle: 0, type: KILLER_ED, id: KILLER_TID,
    dormant: true });
  return m;
}

export function buildObituaryPk3() {
  const behavior = acsScripts(SCRIPTS, []);
  return pk3([
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", buildObituaryMap(), { behavior })) },
    { name: "decorate.txt", data: DECORATE },
  ]);
}

// [Kaori-Chani] The degrees between two bearings, 0 to 180.
export function bearingGap(a, b) {
  const d = (((a - b) % 360) + 360) % 360;
  return Math.min(d, 360 - d);
}

// [Kaori-Chani] The bearing in degrees from one map point to another, as a view's yaw reads.
export const bearing = ([x0, y0], [x1, y1]) =>
  ((Math.atan2(y1 - y0, x1 - x0) * 180) / Math.PI + 360) % 360;

// [Kaori-Chani] The obituary lines in a stretch of a client's log: the killer's or the generic one.
export const deathLines = (text) => String(text).split(/\r?\n/)
  .filter((l) => / died\.|zx killer/.test(l)).map((l) => l.trim());

// [Kaori-Chani] One client's faults from its log since the wake: an obituary, and the killer's.
export function obituaryFaults(lines) {
  if (lines.length === 0) return ["printed no obituary"];
  return lines.some((l) => l.includes(OBITUARY)) ? []
    : [`printed "${lines.join(" | ")}", not the killer's obituary`];
}

// [Kaori-Chani] How far from the killer the view must start, so that facing it later is a turn.
export const TURN_DEGREES = 45;

// [Kaori-Chani] The dead player's faults: a view turned away from the killer before the wake, then
// dead and within FACING_DEGREES of it.
export function viewFaults({ health, before, yaw, at, killer }) {
  if (!killer) return [`the server lists no ${KILLER}`];
  const aim = bearing(at, killer);
  if (bearingGap(before, aim) < TURN_DEGREES)
    return [`the view faced the ${KILLER} before the wake (yaw ${before.toFixed(1)})`];
  if (health > 0) return [`the player was not killed (health ${health})`];
  const gap = bearingGap(yaw, aim);
  return gap <= FACING_DEGREES ? []
    : [`the dead view sits ${gap.toFixed(1)} degrees off the ${KILLER}, at yaw ${yaw.toFixed(1)}`];
}

export async function judgeNetplay(set, label) {
  const sc = set.server.c;
  const player = set.clients.find((m) => m.role === "player");
  await cap.waitTics(sc, 35);
  const before = (await player.c.rpc("player.camera"))?.yaw ?? 0;
  const from = new Map(set.clients.map((m) => [m, readEngineLog(m.inst).length]));
  await cap.exec(sc, "puke 1", { quietMs: 100 });
  await cap.waitTics(sc, WAIT_TICS);
  const faults = [];
  for (const m of set.clients) {
    const lines = deathLines(readEngineLog(m.inst).slice(from.get(m)));
    faults.push(...obituaryFaults(lines).map((f) => `${who(m)}: ${f}`));
  }
  const row = (await actorRows(sc)).find((a) => a.c === KILLER);
  const pawn = await player.c.rpc("state.player");
  const view = await player.c.rpc("player.camera");
  faults.push(...viewFaults({ health: pawn?.health ?? 1, before, yaw: view?.yaw ?? 0,
    at: [view?.x ?? 0, view?.y ?? 0], killer: row ? [row.x, row.y] : null })
    .map((f) => `${who(player)}: ${f}`));
  return result(label, faults, `every client printed the ${KILLER}'s obituary and the dead `
    + "view turned to it");
}

// [Kaori-Chani] Legacy as the control, where a client holds the monster itself, then levels 2
// and 3, where it holds a mirror, at level 2 beside the hidden legacy copy.
export const CONFIGS = [
  { name: "legacy", players: 1, observers: 1, serverCvars: LEGACY_SERVER_CVARS },
  { name: "snap", players: 1, observers: 1, serverCvars: SNAP_SERVER_CVARS },
  { name: "snap3", players: 1, observers: 1,
    serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 } },
];

runScenarioIfMain(import.meta.url, () => ({ name: "netobituary", wad: buildObituaryPk3(),
  maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
