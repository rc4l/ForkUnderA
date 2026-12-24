// [Doruk-Aksoy] The map's monster total in survival on the snapshot netcode, some monsters dead at each reset: exit 0 when every client, a late joiner included, holds the server's total after
// joining and after each map reset (survival resets at FIGHT and after everyone dies), where a client that counted its mirrors beside the monsters showed more.
//
// usage:  node scenarios/netresettotals.mjs
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { addPlayerStarts, who } from "../src/netacs.mjs";
import { addClient, SNAP_SERVER_CVARS } from "../src/netplay.mjs";

export const MONSTERS = 3000;
export const KILLED = 1500;
export const RESETS = 2;
const ZOMBIEMAN = 3004, IMP = 3001;

// [Doruk-Aksoy] The players' room and a sealed room of deaf monsters idling unseen, so a reset respawns the dead imps and every monster its idle loop left off its first frame, as on a big map.
export function buildResetTotalsWad() {
  const m = new UdmfMap();
  const look = { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };
  const walls = () => ({ side: { texturemiddle: "STARTAN2" } });
  m.room(0, 0, 1024, 512, look, walls);
  m.room(0, 1024, 2560, 4096, look, walls);
  addPlayerStarts(m, [[128, 128], [256, 128], [384, 128], [512, 128]]);
  for (let i = 0; i < MONSTERS; i++) m.thing({ x: 96 + (i % 50) * 48, y: 1120 + Math.floor(i / 50) * 48, angle: 270, type: i < KILLED ? IMP : ZOMBIEMAN, ambush: true });
  return wad(mapLumps("MAP01", m));
}

// [Doruk-Aksoy] Each machine whose monster total is not the server's, or the server's when it is not the map's, at one moment.
export function totalFaults(when, totals) {
  const faults = [];
  const server = totals.find((t) => t.role === "server");
  if (server.total !== MONSTERS) faults.push(`${when}: the server counts ${server.total} monsters, not the map's ${MONSTERS}`);
  for (const t of totals) if (t.role !== "server" && t.total !== server.total) faults.push(`${when}: ${who(t)} counts ${t.total} monsters, the server ${server.total}`);
  return faults;
}

async function readTotals(set) {
  const out = [];
  for (const m of [set.server, ...set.clients]) out.push({ role: m.role, total: (await m.c.rpc("sim.tic", {}))?.totalmonsters });
  return out;
}

export async function judgeNetplay(set, label) {
  const sc = set.server.c;
  await cap.waitTics(sc, 70);
  const faults = totalFaults("after joining", await readTotals(set));
  for (let i = 1; i <= RESETS; i++) {
    await cap.exec(set.clients[0].c, "kill DoomImp");
    await cap.waitTics(sc, 70);
    faults.push(...totalFaults(`after killing the imps before reset ${i}`, await readTotals(set)));
    await cap.exec(sc, "resetmap");
    await cap.waitTics(sc, 105);
    faults.push(...totalFaults(`after reset ${i}`, await readTotals(set)));
  }
  await addClient(set, { role: "latejoin" });
  await cap.waitTics(sc, 70);
  faults.push(...totalFaults("after a late join", await readTotals(set)));
  return { lines: [faults.length ? `FAIL ${label}: ${faults.join("; ")}` : `PASS ${label}: every machine counted the map's ${MONSTERS} monsters through ${RESETS} resets and a late join`], failed: faults.length ? 1 : 0 };
}

// [Doruk-Aksoy] Survival with a countdown that outlasts the run, so only resetmap resets the map; level 2 is the default and level 3 counts each mirror itself.
const SURVIVAL = { survival: 1, sv_survivalcountdowntime: 600 };
export const CONFIGS = [
  { name: "snap", players: 1, observers: 1, serverCvars: { ...SNAP_SERVER_CVARS, ...SURVIVAL } },
  { name: "snap3", players: 1, observers: 1, serverCvars: { ...SNAP_SERVER_CVARS, ...SURVIVAL, fua_snap_nolegacy: 3 } },
];

runScenarioIfMain(import.meta.url, () => ({ name: "netresettotals", wad: buildResetTotalsWad(), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
