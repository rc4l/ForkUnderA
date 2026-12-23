// [Doruk-Aksoy] A UDMF noattack sector stops monsters starting attacks: three imps caged in sight of the player never hurt them on MAP01, where the cage is noattack, and
// do on MAP02, where it is not, which proves they would; exit 0 when both hold.
//
// usage:  node scenarios/udmfnoattack.mjs [port]
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { runScenarioIfMain, compareEachLaunch } from "../src/template.mjs";
import { actorRows } from "../src/netacs.mjs";
import * as cap from "../src/capture.mjs";

const ROOM = { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 224 };
export const IMP = 3001, IMPS_X = [416, 512, 608], WATCH_TICS = 350;

// [Doruk-Aksoy] The room, the player at its south end, and the imps in a cage at its north end that monsters cannot leave.
export function buildNoAttackMap(noattack) {
  const m = new UdmfMap();
  const room = m.room(0, 0, 1024, 1024, ROOM, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.block(320, 704, 704, 896, { ...ROOM, ...(noattack ? { noattack: true } : {}) }, room, () => ({}), () => ({}), () => ({ blockmonsters: true }));
  m.thing({ x: 512, y: 128, angle: 90, type: 1 });
  for (const x of IMPS_X) m.thing({ x, y: 800, angle: 270, type: IMP });
  return m;
}

export function buildNoAttackWad() {
  return wad([...mapLumps("MAP01", buildNoAttackMap(true)), ...mapLumps("MAP02", buildNoAttackMap(false))]);
}

// [Doruk-Aksoy] A map's fault from the player's health after the watch: untouched where the cage is noattack, hurt where it is not.
export function judgeHealth(map, health) {
  if (typeof health !== "number") return ["the player is missing"];
  if (map === "MAP01") return health === 100 ? [] : [`the caged imps attacked from their noattack sector, leaving the player at ${health}`];
  return health < 100 ? [] : ["the imps never attacked from a plain sector, so the noattack map proves nothing"];
}

export async function judgeLaunch(c, inst, label) {
  const map = label.split(" ")[0];
  await cap.waitTics(c, 5);
  // [Doruk-Aksoy] A locked launch starts in god mode, which this toggles off.
  await cap.exec(c, "god");
  await cap.waitTics(c, WATCH_TICS);
  const player = (await actorRows(c, { players: 1 })).find((r) => r.player === 0);
  const faults = judgeHealth(map, player?.health);
  return faults.length ? { line: `FAIL ${label}: ${faults.join("; ")}`, failed: 1 }
    : { line: `PASS ${label}: ${map === "MAP01" ? "the caged imps never attacked" : "the imps attacked from a plain sector"}`, failed: 0 };
}

// [Doruk-Aksoy] Monsters, which launches leave out.
export const SIDES = [{ name: "vk", launchCvars: { sv_nomonsters: 0 } }];

runScenarioIfMain(import.meta.url, () => ({ name: "udmfnoattack", wad: buildNoAttackWad(), maps: ["MAP01", "MAP02"], sides: SIDES, judgeLaunch }), compareEachLaunch);
