// [MGOOOOOO] A client that hops from one server to another with other files, its engine restarting in place: exit 0 when an effect a DECORATE user variable steers (a ring of client-side sparks round an emitter) turns on it as on a
// client started for that server, where a client that kept what it had worked out about the first server's classes drew every spark in one spot.
//
// usage:  node scenarios/nethopwads.mjs [port] [--config level2|legacy|snap3]
import fs from "node:fs";
import path from "node:path";
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { repliesEachTic } from "../src/netacs.mjs";
import { slashed } from "../src/launch.mjs";
import { tempDir } from "../src/tempdir.mjs";
import { LEVEL2_SNAP_CVARS, SNAP_SERVER_CVARS, LEGACY_SERVER_CVARS, closeNetplay, joinFromConsole, joinGame, launchNetplay } from "../src/netplay.mjs";

const ED = 14350, AT = [512, 512], STEP = 30;
// [MGOOOOOO] Of the twelve ways a spark goes out a round, the fewest a client must be seen to have.
export const WAYS = 9;
const emitter = (name, spark) => `ACTOR ${spark}
{
  +NOINTERACTION
  +CLIENTSIDEONLY
  States
  {
  Spawn:
    BAL2 A 20
    Stop
  }
}
ACTOR ${name} ${ED}
{
  +NOGRAVITY
  var int user_ang;
  States
  {
  Spawn:
    BAL1 A 2 A_SetUserVar("user_ang", user_ang + ${STEP})
    BAL1 B 2 A_SpawnItemEx("${spark}", 48, 0, 8, 0, 0, 0, user_ang, SXF_NOCHECKPOSITION | SXF_CLIENTSIDE)
    Loop
  }
}
`;
// [MGOOOOOO] The second server's classes come after others, so none has the number or the place the first server's had.
const FILL = Array.from({ length: 60 }, (_, i) => `ACTOR ZxFill${i}\n{\n  States\n  {\n  Spawn:\n    TNT1 A -1\n    Stop\n  }\n}\n`).join("");

function buildPack(decorate) {
  const m = new UdmfMap();
  m.room(0, 0, 1024, 1024, { heightfloor: 0, heightceiling: 160, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  for (const type of [1, 2, 3, 4]) m.thing({ x: 96, y: 192 * type, angle: 0, type });
  m.thing({ x: AT[0], y: AT[1], angle: 0, type: ED });
  return pk3([{ name: "DECORATE", data: decorate }, { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m)) }]);
}
export const buildFirstPk3 = () => buildPack(emitter("ZxTurner", "ZxTurnerSpark"));
export const buildSecondPk3 = () => buildPack(FILL + emitter("ZxSpiral", "ZxSpiralSpark"));

// [MGOOOOOO] The ways, in steps of the emitter's turn, that sparks were seen to lie from it over a stretch of reads.
export function sparkWays(watched, spark) {
  const ways = new Set();
  for (const { replies: [r] } of watched) for (const a of (r?.actors || []).filter((x) => x.c === spark)) ways.add(Math.round((Math.atan2(a.y - AT[1], a.x - AT[0]) * 180) / Math.PI / STEP + 12) % 12);
  return ways;
}
const waysOn = async (c, spark) => sparkWays(await repliesEachTic(c, 70, [["world.actors", { limit: 100000, all: true, mirrors: true }]]), spark);

export async function judgeNetplay(set, label, { config }) {
  const hopper = set.clients[0], lines = [];
  await cap.waitTics(set.server.c, 105);
  const line = (ways, what) => lines.push(`${ways.size >= WAYS ? "PASS" : "FAIL"} ${label} ${what}: its sparks lie ${ways.size} of 12 ways round their emitter (at least ${WAYS})`);
  line(await waysOn(hopper.c, "ZxTurnerSpark"), "the first server's client");
  const file = path.join(tempDir("nethopwads-"), "zxsecond.pk3");
  fs.writeFileSync(file, buildSecondPk3());
  const second = await launchNetplay({ iwad: set.iwad, map: "MAP01", files: [file], players: 1, basePort: set.basePort + 12, gamePort: set.gamePort + 12, cvars: config.serverCvars });
  try {
    await cap.exec(hopper.c, "disconnect", { quietMs: 400 });
    // [MGOOOOOO] The files changed as joining from the browser changes them, the engine restarting in its own process.
    await cap.exec(hopper.c, `wad_reload - ${slashed(file)} map=MAP01`, { quietMs: 600 });
    await cap.sleep(3000);
    await cap.waitInLevel(hopper.c);
    await cap.waitTics(hopper.c, 20);
    await joinFromConsole(hopper.c, `127.0.0.1:${second.gamePort}`);
    await cap.waitInLevel(hopper.c);
    const { joined } = await joinGame({ ...hopper, player: -1 }, second.server.c);
    if (!joined) lines.push(`FAIL ${label} the client never joined the second server`);
    await cap.waitTics(second.server.c, 105);
    line(await waysOn(second.clients[0].c, "ZxSpiralSpark"), "the second server's own client");
    line(await waysOn(hopper.c, "ZxSpiralSpark"), "the client that came from the first server");
  } finally {
    await closeNetplay(second);
  }
  return { lines, failed: lines.filter((l) => l.startsWith("FAIL")).length };
}

export const CONFIGS = [
  { name: "level2", players: 1, observers: 0, serverCvars: { ...LEVEL2_SNAP_CVARS } },
  { name: "legacy", players: 1, observers: 0, serverCvars: { ...LEGACY_SERVER_CVARS } },
  { name: "snap3", players: 1, observers: 0, serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 } },
];

runScenarioIfMain(import.meta.url, () => ({ name: "nethopwads", wad: buildFirstPk3(), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
