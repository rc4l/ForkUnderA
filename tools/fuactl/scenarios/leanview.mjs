// [Doruk-Aksoy] A flyer turning on the spot before a camera that looks west, drawn with a slight fua_BankAngle lean and with none: at every bearing the lean must leave the sprite's side and height as they are (features/fine-chase, features/sprites).
//
// usage:  node scenarios/leanview.mjs [port]
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { runScenarioIfMain, compareEachLaunch, MUTE } from "../src/template.mjs";
import { decodePNG, boxDiff } from "../src/pngcore.mjs";
import { captureVulkan, stepPausedTics } from "../src/shot.mjs";
import * as cap from "../src/capture.mjs";

// [Doruk-Aksoy] It turns by 6 degrees a tic, so a lean is full, and is looked at every 30 degrees.
export const TURN = 6, EVERY = 5, SHOTS = 12, START_TIC = 105, LEAN = 1;
export const KINDS = [{ map: "MAP01", name: "LvLean", num: 20400, props: `fua_BankAngle ${LEAN}` }, { map: "MAP02", name: "LvLevel", num: 20401, props: "" }];
// [Doruk-Aksoy] The sprite's place on the screen, and the most a picture may differ there by a lean of a degree, where two sides differ by 5.6 or more.
export const BOX = [0.4, 0.3, 0.6, 0.7], SAME = 3;
const DIST = 320;

export const DECORATE = KINDS.map(({ name, num, props }) => `actor ${name} ${num}
{
	Radius 24
	Height 64
	+FLOAT
	+NOGRAVITY
	${props}
	States
	{
	Spawn:
		HEAD A 1 Bright A_SetAngle(angle + ${TURN})
		Loop
	}
}
`).join("");

export function buildMap(num) {
  const m = new UdmfMap(), s = m.sector({ heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 });
  for (const p of [[0, 512, 1024, 512], [1024, 512, 1024, 0], [1024, 0, 0, 0], [0, 0, 0, 512]]) m.wall(...p, s, { texturemiddle: "STARTAN2" });
  m.thing({ x: 400, y: 256, height: 12, angle: 0, type: num });
  m.thing({ x: 400 + DIST, y: 256, angle: 180, type: 1 });
  return m;
}
export const buildWad = () => wad([...KINDS.flatMap(({ map, num }) => mapLumps(map, buildMap(num))), { name: "DECORATE", data: DECORATE }]);

// [Doruk-Aksoy] The verdict from the differences between the two at each bearing, null for a picture that was not taken.
export function judgeViews(label, diffs) {
  if (diffs.length < SHOTS || diffs.includes(null)) return { line: `FAIL ${label}: ${diffs.filter((d) => d !== null).length} of ${SHOTS} pictures were taken`, failed: 1 };
  const wrong = diffs.flatMap((d, i) => (d > SAME ? [`picture ${i} (${d.toFixed(1)})`] : [])), most = Math.max(...diffs).toFixed(1);
  if (wrong.length) return { line: `FAIL ${label}: a lean of ${LEAN} degree changed its side or height in ${wrong.join(", ")}`, failed: 1 };
  return { line: `PASS ${label}: a lean of ${LEAN} degree changes a picture by ${most} at most`, failed: 0 };
}

export async function judgeLaunch(c, inst, label) {
  const dir = fs.mkdtempSync(path.join(os.tmpdir(), "fuactl-leanview-")).split(path.sep).join("/"), views = {};
  for (const { map } of KINDS) {
    await cap.exec(c, `map ${map}`, { quietMs: 200 });
    await cap.sleep(300);
    await cap.waitInLevel(c, 30000);
    await c.rpc("sim.pause", {});
    const now = Number(/copied tic (\d+)/.exec(await cap.exec(c, "fua_copy_monsters", { quietMs: 60 }))?.[1] ?? NaN);
    if (!(now < START_TIC)) return { line: `FAIL ${label}: paused at tic ${now}, later than ${START_TIC}`, failed: 1 };
    await stepPausedTics(c, START_TIC - now);
    views[map] = [];
    for (let i = 0; i < SHOTS; i++) {
      const file = await captureVulkan(c, `${dir}/${map}_${i}.png`);
      views[map].push(file ? decodePNG(file) : null);
      await stepPausedTics(c, EVERY);
    }
    await c.rpc("sim.resume", {});
  }
  const [lean, level] = KINDS.map(({ map }) => views[map]);
  return judgeViews(label, lean.map((p, i) => (p && level[i] ? boxDiff(p, level[i], BOX, 1) : null)));
}

export const SIDES = [{ name: "vk", launchCvars: { ...MUTE, sv_cheats: 1, screenblocks: 12, r_drawplayersprites: 0, crosshair: 0, show_messages: 0 } }];

runScenarioIfMain(import.meta.url, () => ({ name: "leanview", wad: buildWad(), maps: [KINDS[0].map], sides: SIDES, judgeLaunch }), compareEachLaunch);
