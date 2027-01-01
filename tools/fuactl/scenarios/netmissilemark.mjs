// [MGOOOOOO] The marks a server's missiles leave: rockets and fast projectiles a script fires at a wall and at the floor each scorch them once on every client, as fua_decal_report counts them; exit 0 when each client made every mark.
//
// usage:  node scenarios/netmissilemark.mjs [port] [--config level2|legacy|snap3]
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, PCD, SCRIPT } from "../src/acs.mjs";
import { THING } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { who, addPlayerStarts } from "../src/netacs.mjs";
import { LEVEL2_SNAP_CVARS, SNAP_SERVER_CVARS, LEGACY_SERVER_CVARS } from "../src/netplay.mjs";
import { parseDecalReport } from "./decalrules.mjs";

const SPOT = 10, WALLS = 5, FLOORS = 3, SHOTS = [["Rocket", "rockets"], ["ZxBolt", "fast projectiles"]];
const DECORATE = `ACTOR ZxBolt : FastProjectile { Radius 4 Height 4 Speed 20 Damage 0 Decal "Scorch" States { Spawn: BAL1 A 1 | Loop | Death: BAL1 C 4 | Stop } }`.replaceAll(" | ", "\n");
const num = (v) => [PCD.PUSHNUMBER, v];
// [MGOOOOOO] One at 20 units a tic from a spot 64 up, level at the wall 768 units east or falling onto the floor 128 units on.
const shot = (tid, fall, cls) => [...num(tid), ...num(cls), PCD.TAGSTRING, ...num(0), ...num(160), ...num(fall), ...num(0), ...num(0), PCD.SPAWNPROJECTILE];

export function buildMarkPk3() {
  const m = new UdmfMap();
  m.room(0, 0, 1024, 1024, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 64, y: 64, angle: 0, type: 1 });
  addPlayerStarts(m, [[64, 128], [64, 192]]);
  for (let k = 0; k < WALLS + FLOORS; k++) m.thing({ x: 256, y: 256 + 96 * k, height: 64, angle: 0, type: THING.MapSpot, id: SPOT + k });
  const fires = (cls) => ({ number: cls + 1, type: SCRIPT.CLOSED, code: [...Array.from({ length: WALLS + FLOORS }, (_, k) => shot(SPOT + k, k < WALLS ? 0 : -80, cls)).flat(), PCD.TERMINATE] });
  return pk3([{ name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m, { behavior: acsScripts(SHOTS.map((_, i) => fires(i)), SHOTS.map(([cls]) => cls)) })) }, { name: "decorate.txt", data: DECORATE }]);
}

export async function judgeNetplay(set, label) {
  const sc = set.server.c, lines = [];
  for (const [i, [, what]] of SHOTS.entries()) {
    for (const { c } of set.clients) await cap.exec(c, "fua_decal_report reset");
    await cap.waitTics(sc, 20);
    await cap.exec(sc, `puke ${i + 1}`, { quietMs: 30 });
    await cap.waitTics(sc, 90);
    for (const seen of set.clients) {
      const { counts } = parseDecalReport(await cap.exec(seen.c, "fua_decal_report", { quietMs: 400 }));
      const walls = counts["wall made"] || 0, floors = counts["floor made"] || 0;
      lines.push(`${walls === WALLS && floors === FLOORS ? "PASS" : "FAIL"} ${label} ${who(seen)}: ${walls} of ${WALLS} ${what} marked the wall, ${floors} of ${FLOORS} the floor`);
    }
  }
  return { lines, failed: lines.filter((l) => l.startsWith("FAIL")).length };
}

export const CONFIGS = [
  { name: "level2", players: 1, observers: 1, serverCvars: { ...LEVEL2_SNAP_CVARS } },
  { name: "legacy", players: 1, observers: 1, serverCvars: { ...LEGACY_SERVER_CVARS } },
  { name: "snap3", players: 1, observers: 1, serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 } },
];

runScenarioIfMain(import.meta.url, () => ({ name: "netmissilemark", wad: buildMarkPk3(), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
