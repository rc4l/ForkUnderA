// [MGOOOOOO] The smoke a dyed, half see-through shot leaves behind it on each client: every puff takes the shot's colours, alpha and style by A_SpawnItemEx's SXF_TRANSFER flags, those of the shot's first tics too, also where packets are lost
// and a shot comes late. Exit 0 when a client has nearly all the puffs of every shot and none in the class's own look.
//
// usage:  node scenarios/nettraillooks.mjs [port] [--config level2|level2loss|legacy|snap3|snap3loss]
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, PCD, SCRIPT } from "../src/acs.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { who, actorRows } from "../src/netacs.mjs";
import { LEVEL2_SNAP_CVARS, SNAP_SERVER_CVARS, LEGACY_SERVER_CVARS } from "../src/netplay.mjs";

const DYER_ED = 14340, DYER = 7;
export const SHOTS = 12, PUFFS = 8, GAP = 14;
const TAKES = "SXF_TRANSFERTRANSLATION | SXF_TRANSFERALPHA | SXF_TRANSFERRENDERSTYLE";
export const DECORATE = `ACTOR ZxPuff
{
  +NOINTERACTION
  +CLIENTSIDEONLY
  States
  {
  Spawn:
    BAL2 A -1
    Stop
  }
}
ACTOR ZxShot
{
  Radius 4
  Height 8
  Speed 16
  Projectile
  States
  {
  Spawn:
    BAL1 A 0
${Array.from({ length: PUFFS }, () => `    BAL1 A 1 A_SpawnItemEx("ZxPuff", 0, 0, 0, 0, 0, 0, 0, SXF_CLIENTSIDE | SXF_NOCHECKPOSITION | ${TAKES})`).join("\n")}
    BAL1 B 4
    Stop
  }
}
ACTOR ZxDyer ${DYER_ED}
{
  +NOGRAVITY
  RenderStyle Add
  Alpha 0.5
  Translation "112:127=176:191"
  States
  {
  Spawn:
    SKUL A -1
    Stop
  Go:
${Array.from({ length: SHOTS }, () => `    SKUL B ${GAP} A_SpawnItemEx("ZxShot", 0, 0, 0, 16, 0, 0, 0, SXF_NOCHECKPOSITION | ${TAKES})`).join("\n")}
    SKUL B -1
    Stop
  }
}
`;

export function buildTrailPk3() {
  const m = new UdmfMap();
  m.room(0, 0, 1024, 1024, { heightfloor: 0, heightceiling: 192, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 255 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  for (const type of [1, 2, 3, 4]) m.thing({ x: 200 + 128 * type, y: 256, angle: 90, type });
  m.thing({ x: 256, y: 600, height: 64, angle: 0, type: DYER_ED, id: DYER });
  const go = [PCD.PUSHNUMBER, DYER, PCD.PUSHNUMBER, 0, PCD.PUSHNUMBER, 1, PCD.SETACTORSTATE, PCD.DROP, PCD.TERMINATE];
  return pk3([{ name: "DECORATE", data: DECORATE }, { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m, { behavior: acsScripts([{ number: 1, type: SCRIPT.CLOSED, code: go }], ["Go"]) })) }]);
}

// [MGOOOOOO] A client's puffs by whether each has the shot's look, the server's own shooter's being the same.
export function sortPuffs(rows, dyer) {
  const puffs = rows.filter((r) => r.c === "ZxPuff");
  const near = (a, b) => Math.abs((a ?? 1) - (b ?? 1)) < 0.02;
  const wrong = puffs.filter((r) => (r.tr ?? 0) !== (dyer.tr ?? 0) || (r.style ?? 0) !== (dyer.style ?? 0) || !near(r.alpha, dyer.alpha));
  return { all: puffs.length, wrong: wrong.length };
}

export async function judgeNetplay(set, label, { config }) {
  const sc = set.server.c, lines = [], due = SHOTS * PUFFS, enough = config.enough || due;
  await cap.waitTics(sc, 105);
  await cap.exec(sc, "puke 1", { quietMs: 20 });
  await cap.waitTics(sc, SHOTS * GAP + 105);
  const dyer = (await actorRows(sc, { all: true })).find((r) => r.c === "ZxDyer");
  for (const m of set.clients) {
    const rows = await actorRows(m.c, { all: true, mirrors: true }), { all, wrong } = sortPuffs(rows, dyer);
    // [MGOOOOOO] How many puffs stand at each step of the way, a shot made twice adding one to every step.
    if (process.env.ZX_CHANGES_LOG) console.log(m.player, Object.entries(Object.groupBy(rows.filter((r) => r.c === "ZxPuff"), (r) => Math.round(r.x))).map(([x, l]) => `${x}:${l.length}`).join(" "));
    lines.push(`${all >= enough && all <= due ? "PASS" : "FAIL"} ${label} ${who(m)} has ${all} of ${due} puffs`);
    lines.push(`${wrong === 0 ? "PASS" : "FAIL"} ${label} ${who(m)} has ${wrong} of ${all} in the class's own look`);
  }
  return { lines, failed: lines.filter((l) => l.startsWith("FAIL")).length };
}

const seats = { players: 2, observers: 0 }, level3 = { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 };
// [MGOOOOOO] With a fifth of the packets lost a few puffs may go with them.
const lossy = { ...seats, loss: "0,20", enough: SHOTS * PUFFS * 0.7 };
export const CONFIGS = [
  { name: "level2", ...seats, serverCvars: { ...LEVEL2_SNAP_CVARS } },
  { name: "level2loss", ...lossy, serverCvars: { ...LEVEL2_SNAP_CVARS } },
  { name: "legacy", ...seats, serverCvars: { ...LEGACY_SERVER_CVARS } },
  { name: "snap3", ...seats, serverCvars: level3 },
  { name: "snap3loss", ...lossy, serverCvars: level3 },
];

runScenarioIfMain(import.meta.url, () => ({ name: "nettraillooks", wad: buildTrailPk3(), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
