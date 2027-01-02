// [Doruk-Aksoy] sv_accuratecrosshair in a netgame (features/accurate-aim): a client fires a bullet, a rail and a missile off to one side at a wall, next to the server, 150 ms from it and crouched; exit 0 when the server's all end on the point the client's eye sees with the setting on and off it with the setting off, and every client's copies, the shooter's own predicted puffs among them, end where the server's do.
//
// usage:  node scenarios/netaccurateaim.mjs [port] [--config on|lag|crouched|off]
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import { SNAP_SERVER_CVARS } from "../src/netplay.mjs";
import { drawnRows } from "./netburrow.mjs";
import * as cap from "../src/capture.mjs";

const ROOM = { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };
// [Doruk-Aksoy] The shooter looks level down the room at its far wall, so their eye sees (WALL, STAND.y, EYE).
export const STAND = { x: 128, y: 256 }, WALL = 640, EYE = 41, CROUCHED_EYE = EYE / 2;
// [Doruk-Aksoy] HIT is how near the point a shot must end, MISS how far from it Doom's all do, SAME how far a copy may be from the server's.
export const HIT = 1.5, MISS = 3, SAME = 1.5;
// [Doruk-Aksoy] How long a shot's end stays to be read, far past any client's lag.
const STAY = 350;
export const SHOTS = { ZXNetAimPuff: {}, ZXNetAimRail: {}, ZXNetAimShot: { height: 8 } };

const puff = (name) => `\nActor ${name}\n{\n  +NOINTERACTION\n  +ALWAYSPUFF\n  States\n  {\n  Spawn:\n    PUFF A ${STAY}\n    Stop\n  }\n}\n`;
export const DECORATE = `${puff("ZXNetAimPuff")}${puff("ZXNetAimRail")}
Actor ZXNetAimShot
{
  Projectile
  Radius 2
  Height ${SHOTS.ZXNetAimShot.height}
  Speed 20
  States
  {
  Spawn:
    BAL1 A -1
    Stop
  Death:
    BAL1 C ${STAY}
    Stop
  }
}
Actor ZXNetAimGun : Weapon
{
  +WEAPON.NOALERT
  States
  {
  Ready:
    PISG A 1 A_WeaponReady
    Loop
  Deselect:
    PISG A 1 A_Lower
    Loop
  Select:
    PISG A 1 A_Raise
    Loop
  Fire:
    PISG A 2 A_FireBullets(0, 0, 1, 1, "ZXNetAimPuff", FBF_NORANDOMPUFFZ)
    PISG A 2 A_RailAttack(1, 8, 0, "none", "none", RGF_SILENT|RGF_NORANDOMPUFFZ, 0, "ZXNetAimRail")
    PISG A ${STAY} A_FireCustomMissile("ZXNetAimShot", 0, 0, 10, 6)
    Goto Ready
  }
}
`;

export function buildNetAccurateAimPk3() {
  const m = new UdmfMap();
  m.room(0, 0, WALL, 512, ROOM, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ ...STAND, angle: 0, type: 1 });
  m.thing({ x: 64, y: 64, angle: 0, type: 2 });
  return pk3([{ name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m)) }, { name: "decorate.txt", data: DECORATE }]);
}

// [Doruk-Aksoy] Where a shot ended across the wall: its middle's place beside and over the point the eye sees.
const ended = (row, eye) => ({ side: row.y - STAND.y, over: row.z + (SHOTS[row.c].height ?? 0) / 2 - eye });
const show = (e) => `(${e.side.toFixed(2)}, ${e.over.toFixed(2)})`;

// [Doruk-Aksoy] What is wrong with where one firing's shots ended, as { server: rows, clients: [{ role, rows }] }.
export function judgeEnds({ server, clients }, on, eye = EYE) {
  const faults = [];
  for (const cls of Object.keys(SHOTS)) {
    const mine = server.filter((r) => r.c === cls);
    if (mine.length !== 1) { faults.push(`the server has ${mine.length} ${cls}, not 1`); continue; }
    const at = ended(mine[0], eye), miss = Math.hypot(at.side, at.over);
    if (on ? miss > HIT : miss < MISS) faults.push(`the server's ${cls} ends ${show(at)} from the crosshair's point, ${on ? `over ${HIT}` : `under Doom's ${MISS}`}`);
    for (const { role, rows } of clients) {
      const copies = rows.filter((r) => r.c === cls).map((r) => ended(r, eye));
      if (!copies.length) faults.push(`the ${role} has no ${cls}`);
      for (const c of copies) if (Math.hypot(c.side - at.side, c.over - at.over) > SAME) faults.push(`the ${role}'s ${cls} ends ${show(c)}, the server's ${show(at)}`);
    }
  }
  return faults;
}

const actorsOf = async (c, extra = {}) => (await c.rpc("world.actors", { all: true, limit: 4096, ...extra }))?.actors || [];

export async function judgeNetplay(set, label, { config }) {
  const sc = set.server.c, player = set.clients.find((c) => c.role === "player").c;
  const on = config.serverCvars.sv_accuratecrosshair === 1;
  // [Doruk-Aksoy] The clients' first tics in a map are their slowest.
  await cap.waitTics(sc, 35);
  await cap.exec(player, "give ZXNetAimGun");
  await cap.exec(player, "use ZXNetAimGun");
  await cap.waitTics(sc, 50);
  if (config.crouched) {
    await cap.exec(player, "+crouch", { quietMs: 60 });
    await cap.waitTics(sc, 35);
  }
  await cap.exec(player, "+attack", { quietMs: 60 });
  await cap.waitTics(sc, 15);
  await cap.exec(player, "-attack", { quietMs: 60 });
  // [Doruk-Aksoy] The missile needs 26 tics to the wall, and the clients their lag.
  await cap.waitTics(sc, 60);
  const [server, ...seen] = await Promise.all([actorsOf(sc), ...set.clients.map((c) => actorsOf(c.c, { mirrors: 1 }))]);
  const faults = judgeEnds({ server, clients: seen.map((rows, i) => ({ role: set.clients[i].role, rows: drawnRows(rows) })) }, on, config.crouched ? CROUCHED_EYE : EYE);
  return { lines: [faults.length ? `FAIL ${label}: ${faults.join("; ")}` : `PASS ${label}: the bullet, rail and missile end ${on ? "on" : "off"} the crosshair's point on the server and on every client`], failed: faults.length ? 1 : 0 };
}

const config = (name, sv_accuratecrosshair, { lag, crouched } = {}) => ({ name, crouched, players: 1, observers: 1, ...(lag ? { lag } : {}), serverCvars: { ...SNAP_SERVER_CVARS, sv_noautoaim: 1, sv_accuratecrosshair }, clientCvars: { cl_unlagged: 1, cl_clientsidepuffs: 1 } });
export const CONFIGS = [config("on", 1), config("lag", 1, { lag: "150,150" }), config("crouched", 1, { lag: "150,150", crouched: true }), config("off", 0)];

runScenarioIfMain(import.meta.url, () => ({ name: "netaccurateaim", wad: buildNetAccurateAimPk3(), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
