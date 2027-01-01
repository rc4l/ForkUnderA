// [MGOOOOOO] A player whose Death is over at once, its effect made and its body at rest, as one that bursts: exit 0 when every client makes that effect once a death, also after the body is left at a respawn and where a client's view comes to the dead one or leaves it.
//
// usage:  node scenarios/netdeathonce.mjs [port] [--config snap3|level2]
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callSpecial, PCD, SCRIPT } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { addPlayerStarts, actorRows, who } from "../src/netacs.mjs";
import { SNAP_SERVER_CVARS, LEVEL2_SNAP_CVARS } from "../src/netplay.mjs";

const TID = 900, KILL = 10, MARK = "ZxBurst";
// [MGOOOOOO] The tics after a death a view changes: before any client would take that death for an old one, and past those a legacy copy's effects are kept for.
export const SOON = 6, LATER = 20;
const DECORATE = `Actor ZxBurster : DoomPlayer
{
  States
  {
  Death:
    PLAY H 0 A_NoBlocking
    PLAY H 0 A_SpawnItemEx("${MARK}", 0, 0, 0, 0, 0, 0, 0, SXF_NOCHECKPOSITION | SXF_CLIENTSIDE)
    PLAY N -1
    Stop
  }
}
Actor ${MARK}
{
  +CLIENTSIDEONLY
  +NOINTERACTION
  States
  {
  Spawn:
    TNT1 A 6000
    Stop
  }
}
`;

export function buildOncePk3() {
  const m = new UdmfMap();
  m.room(0, 0, 1024, 1024, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 256, y: 256, angle: 90, type: 1 });
  addPlayerStarts(m, [[512, 256], [768, 256]]);
  const name = [PCD.PUSHNUMBER, 0, PCD.PUSHNUMBER, TID, PCD.PLAYERNUMBER, PCD.ADD, PCD.LSPEC1 + 1, SPECIAL.Thing_ChangeTID, PCD.TERMINATE];
  const scripts = [{ number: 1, type: SCRIPT.ENTER, code: name }, { number: 2, type: SCRIPT.RESPAWN, code: name },
    // [MGOOOOOO] By no more than the player's health, or it would be gibbed, and the body gives up its TID to the next one.
    { number: KILL, type: SCRIPT.CLOSED, code: [...callSpecial(SPECIAL.Thing_Damage, [TID, 100, 0]), PCD.DELAYDIRECT, 1, ...callSpecial(SPECIAL.Thing_ChangeTID, [TID, 0]), PCD.TERMINATE] }];
  return pk3([{ name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m, { behavior: acsScripts(scripts, []) })) }, { name: "decorate.txt", data: DECORATE },
    { name: "mapinfo.txt", data: 'gameinfo\n{\n  playerclasses = "ZxBurster"\n}\nmap MAP01 "Once"\n{\n}\n' }]);
}

export async function judgeNetplay(set, label) {
  const sc = set.server.c, player = set.clients.find((c) => c.role === "player"), eye = set.clients.find((c) => c !== player), lines = [];
  const marks = async (m) => (await actorRows(m.c, { all: true, mirrors: true })).filter((r) => r.c === MARK).length;
  const look = async (command) => cap.exec(eye.c, command, { quietMs: 0 });
  const respawns = async (wait = 60) => { await cap.waitTics(sc, wait); await cap.exec(player.c, "+use"); await cap.waitTics(sc, 15); await cap.exec(player.c, "-use"); await cap.waitTics(sc, 45); };
  let before = await Promise.all(set.clients.map(marks));
  const judged = async (what) => {
    const now = await Promise.all(set.clients.map(marks)), made = now.map((n, i) => n - before[i]);
    before = now;
    lines.push(`${made.every((n) => n === 1) ? "PASS" : "FAIL"} ${label} ${what}: ${set.clients.map((m, i) => `${who(m)} made ${made[i]} of 1`).join(", ")}`);
  };
  const dies = async (tics) => { await cap.exec(sc, `puke ${KILL}`, { quietMs: 0 }); await cap.waitTics(sc, tics); };
  await cap.waitTics(sc, 70);
  await dies(60);
  await respawns();
  await judged("a death, its body then left");
  await look("spynext");
  await cap.waitTics(sc, 35);
  await dies(LATER);
  await look("spycancel");
  await cap.waitTics(sc, 40);
  await judged("a watched death the view leaves");
  await respawns();
  before = await Promise.all(set.clients.map(marks));
  await dies(SOON);
  await look("spynext");
  await cap.waitTics(sc, LATER - SOON);
  await look("spycancel");
  await cap.waitTics(sc, 40);
  await judged("a death the view comes to and leaves");
  // [MGOOOOOO] The body's new id comes while its death is still young enough for a client to take it for a new one.
  await respawns();
  await cap.exec(sc, "sv_respawndelaytime 0", { quietMs: 0 });
  before = await Promise.all(set.clients.map(marks));
  await dies(SOON);
  await respawns(2);
  await judged("a death, its body left at once");
  return { lines, failed: lines.filter((l) => l.startsWith("FAIL")).length };
}

const both = { players: 1, observers: 1 };
export const CONFIGS = [{ name: "snap3", ...both, serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 } }, { name: "level2", ...both, serverCvars: { ...LEVEL2_SNAP_CVARS } }];

runScenarioIfMain(import.meta.url, () => ({ name: "netdeathonce", wad: buildOncePk3(), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
