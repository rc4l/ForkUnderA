// [Doruk-Aksoy] Two facing mirrors in a room with mirrored rooms walled off beyond each: exit 0 when a frame draws only the reflections that can be seen, as SSNX MAP16's 67 mirrors each drew the world again inside every other's reflection until memory ran out.
//
// usage:  node scenarios/mirrorrooms.mjs [port]
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { runScenarioIfMain, compareEachLaunch } from "../src/template.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { parseConsoleJson, execSlow } from "../src/telemetry.mjs";
import { parseDynStats } from "../src/costs.mjs";
import * as cap from "../src/capture.mjs";

const W = 256, H = 256, GAP = 64;
// [Doruk-Aksoy] Enough hidden mirrors to multiply a broken build's frame into hundreds of passes, too few to hang its GPU.
export const HIDDEN_ROOMS = 4;
export const RECURSIONS = 3;
export const SIZE = [1280, 720];

// [Doruk-Aksoy] A column of closed rooms, each with a mirror at its north and south ends; the player's is the middle one.
export function buildMirrorRoomsWad() {
  const m = new UdmfMap();
  for (let i = 0; i <= HIDDEN_ROOMS; i++) {
    const y = i * (H + GAP);
    m.room(0, y, W, y + H, { heightfloor: 0, heightceiling: 160, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 },
      (edge) => (edge === "north" || edge === "south")
        ? { side: { texturemiddle: "STARTAN2" }, line: { special: SPECIAL.Line_Mirror } }
        : { side: { texturemiddle: edge === "west" ? "BRICK1" : "COMPBLUE" } });
  }
  m.thing({ x: W / 2, y: EYE_Y, angle: 90, type: 1 });
  return wad(mapLumps("MAP01", m));
}

export const EYE_Y = (HIDDEN_ROOMS / 2) * (H + GAP) + 100;

// [Doruk-Aksoy] Facing one mirror of two, each reflection shows one more, so a frame has RECURSIONS of them and no picture beyond, in the 8 bytes a pixel of the scene's colour at most; another map says what its own `want`s.
export function judgeMirrorRooms(label, { passes, pictureBytes }, [w, h] = SIZE, want = { passes: RECURSIONS, pictures: RECURSIONS }) {
  if (passes === null || pictureBytes === null) return { line: `FAIL ${label}: the engine reported no passes or no mirror pictures`, failed: 1 };
  const most = want.pictures * w * h * 8;
  const got = `${passes} mirror passes a frame, ${(pictureBytes / 1048576).toFixed(1)} MB of pictures`;
  if (passes < want.passes) return { line: `FAIL ${label}: ${got}, fewer than the ${want.passes} reflections in sight`, failed: 1 };
  if (passes > want.passes || pictureBytes > most)
    return { line: `FAIL ${label}: ${got}, more than the ${want.passes} reflections in sight (${(most / 1048576).toFixed(1)} MB) need`, failed: 1 };
  return { line: `PASS ${label}: ${got}`, failed: 0 };
}

// [Doruk-Aksoy] The bytes of every mirror picture's textures in a fua_stats json reply, or null when it names none.
export function mirrorPictureBytes(text) {
  const rows = parseConsoleJson(text).filter((r) => r.name.startsWith("gpu/mem/tag/fua mirror picture"));
  return rows.length ? rows.reduce((sum, r) => sum + r.last, 0) : null;
}

// [Doruk-Aksoy] What a frame drawn from `at` draws and holds, as judgeMirrorRooms takes it.
export async function readMirrorCosts(c, at) {
  await c.rpc("player.setpos", at);
  await cap.sleep(1200);
  const list = parseDynStats(await execSlow(c, "fua_dg_dynstats")).passList;
  const passes = list.length ? list.filter((p) => p.name === "mirror").length : null;
  return { passes, pictureBytes: mirrorPictureBytes(await execSlow(c, "fua_stats json gpu/mem/tag/")) };
}

export async function judgeLaunch(c, inst, label) {
  return judgeMirrorRooms(label, await readMirrorCosts(c, { x: W / 2, y: EYE_Y, z: 0, angle: 90, pitch: 0 }));
}

runScenarioIfMain(import.meta.url, () => ({ name: "mirrorrooms", wad: buildMirrorRoomsWad(), maps: ["MAP01"], size: SIZE,
  sides: [{ name: "vk", launchCvars: { r_mirror_recursions: RECURSIONS } }], judgeLaunch }), compareEachLaunch);
