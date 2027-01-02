// [MGOOOOOO] A look a server told of one actor stays with that actor: a player scaled up while another watches through them, who leaves and joins again as their class stands, and a scripted marine
// given an imp's sprite, whose net id an actor of the next map takes; exit 0 when every client draws both newcomers as the server's stand.
//
// usage:  node scenarios/netlookkept.mjs [port] [--config level2|legacy|snap3]
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, PCD, SCRIPT } from "../src/acs.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { who, actorRows, addPlayerStarts, changeMap } from "../src/netacs.mjs";
import { LEVEL2_SNAP_CVARS, SNAP_SERVER_CVARS, LEGACY_SERVER_CVARS } from "../src/netplay.mjs";
import { drawnBody } from "./netplayerseen.mjs";
import { MARINE_ED, MARINE_TID, PCD_SETMARINESPRITE, SOURCE, WANT } from "./netmarinesprite.mjs";

const DRESS = 1, NAME = 2, SCALE = 3, PLAYER_TID = 900, APROP_SCALEX = 29, APROP_SCALEY = 30, BIG = 2, BARREL_ED = 2035, BARRELS = 48;
const num = (v) => [PCD.PUSHNUMBER, v];
const floor = { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };

function room(things) {
  const m = new UdmfMap();
  m.room(0, 0, 1024, 1024, floor, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 128, y: 512, angle: 0, type: 1 });
  addPlayerStarts(m, [[128, 384], [128, 640]]);
  for (const t of things) m.thing(t);
  return m;
}

export function buildLookPk3() {
  const scale = (prop) => [...num(PLAYER_TID + 1), ...num(prop), ...num(BIG * 65536), PCD.SETACTORPROPERTY];
  const scripts = [
    { number: DRESS, type: SCRIPT.CLOSED, code: [...num(MARINE_TID), ...num(0), PCD_SETMARINESPRITE, PCD.TERMINATE] },
    { number: NAME, type: SCRIPT.ENTER, code: [...num(0), ...num(PLAYER_TID), PCD.PLAYERNUMBER, PCD.ADD, PCD.LSPEC1 + 1, 176, PCD.TERMINATE] },
    { number: SCALE, type: SCRIPT.CLOSED, code: [...scale(APROP_SCALEX), ...scale(APROP_SCALEY), PCD.TERMINATE] },
  ];
  // [MGOOOOOO] The next map's barrels are more than the first map's things, so one of them takes the marine's net id.
  const barrels = Array.from({ length: BARRELS }, (_, i) => ({ x: 384 + 64 * (i % 8), y: 256 + 64 * Math.floor(i / 8), angle: 0, type: BARREL_ED }));
  const lumps = (name, things) => ({ name: `maps/${name}.wad`, data: wad(mapLumps(name, room(things), { behavior: acsScripts(scripts, [SOURCE]) })) });
  return pk3([lumps("MAP01", [{ x: 640, y: 512, angle: 180, type: MARINE_ED, id: MARINE_TID, dormant: true }]), lumps("MAP02", barrels)]);
}

export async function judgeNetplay(set, label) {
  const sc = set.server.c, eye = set.clients.find((c) => c.player === 0), left = set.clients.find((c) => c.player === 1), lines = [];
  const line = (ok, what, says) => lines.push(`${ok ? "PASS" : "FAIL"} ${label} ${what}: ${says}`);
  const scaleOf = async (c) => Number(drawnBody(await actorRows(c, { all: true, mirrors: true }), 1)?.sx ?? NaN);
  await cap.waitTics(sc, 35);
  await cap.exec(eye.c, "spynext", { quietMs: 60 });
  await cap.waitTics(sc, 10);
  await cap.exec(sc, `puke ${SCALE}`, { quietMs: 30 });
  await cap.waitTics(sc, 20);
  const grown = await scaleOf(sc);
  await cap.exec(left.c, "spectate", { quietMs: 60 });
  await cap.waitTics(sc, 35);
  await cap.exec(left.c, "join", { quietMs: 60 });
  await cap.waitTics(sc, 60);
  const [is, drawn] = [await scaleOf(sc), await scaleOf(eye.c)];
  line(grown / is > BIG * 0.9 && Math.abs(drawn - is) < 0.01, "a watched player who left and joined again", `the client that watched draws them ${(drawn / is).toFixed(2)} of their size (they were grown ${(grown / is).toFixed(2)} times)`);

  await cap.exec(sc, `puke ${DRESS}`, { quietMs: 30 });
  await cap.waitTics(sc, 35);
  const dressed = (await actorRows(sc, { all: true })).filter((r) => String(r.sprite).startsWith(WANT)).length;
  const missing = await changeMap(set, "MAP02");
  const wrong = await Promise.all(set.clients.map(async ({ c }) => (await actorRows(c, { all: true, mirrors: true })).filter((r) => r.c === "ExplosiveBarrel" && String(r.sprite).startsWith(WANT)).length));
  line(dressed === 1 && !missing.length && wrong.every((n) => n === 0), "a marine's borrowed sprite on the next map", missing.length ? missing.join(", ") : set.clients.map((m, i) => `${who(m)} draws ${wrong[i]} barrels as the imp`).join(", "));
  return { lines, failed: lines.filter((l) => l.startsWith("FAIL")).length };
}

export const CONFIGS = [
  { name: "level2", players: 1, observers: 1, serverCvars: { ...LEVEL2_SNAP_CVARS } },
  { name: "legacy", players: 1, observers: 1, serverCvars: { ...LEGACY_SERVER_CVARS } },
  { name: "snap3", players: 1, observers: 1, serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 } },
];

runScenarioIfMain(import.meta.url, () => ({ name: "netlookkept", wad: buildLookPk3(), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
