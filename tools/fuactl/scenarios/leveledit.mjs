// [Doruk-Aksoy] The map's geometry changed by ACS (features/level-edit), by fixtures/leveledit: exit 0 when a split wall pushed into the hall is solid where it stands and clears the barrel in its way, a platform moves and turns with what stands on it, an added sector rises by its tag and stops a barrel, what doesn't fit is refused, a saved game holds all of it, a reset undoes it, what was added goes again and leaves its place to the next, and a wall pushes a row of imps.
//
// usage:  node scenarios/leveledit.mjs [port]
import fs from "node:fs";
import { fileURLToPath } from "node:url";
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { THING } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareEachLaunch, MUTE } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";

const ROOM = { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };
const WALL = { side: { texturemiddle: "STARTAN2" } };
const WALL_IDS = { west: 20, north: 22, east: 23, south: 24 };

export const library = () => [{ name: "acs/edit.o", data: fs.readFileSync(fileURLToPath(new URL("../fixtures/leveledit/edit.o", import.meta.url))) }, { name: "LOADACS.txt", data: "edit\n" }];

export function buildMap(withMap = () => {}) {
  const m = new UdmfMap();
  const hall = m.room(0, 0, 1024, 1024, ROOM, (edge) => ({ ...WALL, line: { id: WALL_IDS[edge] } }));
  const trim = () => ({ texturebottom: "STARTAN2" });
  m.block(256, 256, 384, 384, { ...ROOM, heightfloor: 32, id: 3 }, hall, trim);
  m.thing({ x: 40, y: 500, angle: 0, type: THING.ExplosiveBarrel, id: 40 });
  m.thing({ x: 350, y: 300, angle: 0, type: THING.ExplosiveBarrel, id: 41 });
  m.thing({ x: 700, y: 700, angle: 0, type: THING.ExplosiveBarrel, id: 42 });
  m.thing({ x: 560, y: 700, angle: 0, type: THING.ExplosiveBarrel, id: 43 });
  m.thing({ x: 60, y: 200, angle: 0, type: THING.ExplosiveBarrel, id: 44 });
  m.thing({ x: 60, y: 824, angle: 0, type: THING.ExplosiveBarrel, id: 45 });
  m.thing({ x: 512, y: 128, angle: 90, type: 1 });
  withMap(m);
  return m;
}

export const buildPk3 = () => pk3([{ name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", buildMap())) }, ...library()]);

const STATE = [["sectors", 3], ["lines", 15], ["lastvertex", 7320645], ["behindwall", -1], ["beforewall", 0], ["newfloor", 48], ["platform", 384], ["rider", 4040350], ["lifted", 48]];
const LEFT = [["sectors", 5], ["lines", 23], ["gone", 0], ["whole", 1024], ["pillar", 864], ["corners", 5]];
// [Doruk-Aksoy] What each script says, in order; 920 is run, then 921 after a save and a load, then 922 and 924, and 925 after another; 923 is netleveledit's.
export const WANT = {
  920: [["seen", 1], ["split", 512], ["parts", 1024], ["pushed", 1], ["wanted", 960512], ["ends", 1], ["same", 0], ["parts", 520], ["ids", 1], ["clear", 1], ["inwall", 0], ["seen", 0], ["traced", 120],
    ["moved", 1], ["rider", 4140300], ["ridez", 32], ["ridden", 1], ["turned", 1], ["rider", 4040350], ["facing", 0x4000],
    ["through", 0], ["over", 0], ["badvertex", 0], ["badline", -1], ["nosector", 0], ["inwalls", -1], ["toofar", -1], ["twocorners", -1],
    ["added", 2], ["inside", 1], ["sides", 6], ["sideid", 1], ["lifted", 48], ["stopped", 1], ...STATE, ["done", 1]],
  921: [...STATE, ["done", 1]],
  923: [["split", -1], ["vertex", 0], ["line", 0], ["sector", 0], ["turn", 0], ["add", -1], ["reset", 0], ["ends", 1], ["unsplit", 0], ["remove", 0], ["sectors", 2], ["lines", 8], ["corner", 0]],
  922: [["reset", 1], ["behindwall", 0], ["platform", 320], ["rows", 1], ["wider", 0], ["done", 1]],
  924: [["corner", 0], ["joined", 1], ["again", 0], ["whole", 1024], ["ids", 1], ["mapsown", 0], ["removed", 1], ["tagged", -1], ["under", 0], ["fell", 0],
    ["reused", 2], ["within", 3], ["ids", 1], ["holds", 0], ["inner", 1], ["outer", 1], ["pillar", 4],
    ["closing", 1], ["first", 10720512], ["second", 10320512], ["item", 10720700], ...LEFT, ["done", 1]],
  925: [...LEFT, ["outer", 1], ["split", 256], ["ids", 1], ["lines", 23], ["done", 1]],
};

// [Doruk-Aksoy] What is wrong with one script's output.
export function judge(script, text, wants = WANT) {
  const got = [...String(text ?? "").matchAll(/GEO (\w+) (-?\d+)/g)].map((m) => [m[1], Number(m[2])]);
  const want = wants[script];
  if (got.length !== want.length) return [`script ${script} said ${got.length} values, not ${want.length} (${String(text).trim().slice(-160)})`];
  return want.flatMap(([what, value], i) => (got[i][0] === what && got[i][1] === value ? [] : [`${script} ${what} is ${got[i].join(" ")}, not ${value}`]));
}

const SAVE = "fuactl_leveledit.zds";
// [Doruk-Aksoy] Runs a scenario's scripts in turn, "reload" between them a save and a load, and says `what` when each gave what it should.
export const launchJudge = (steps, wants, what) => async (c, inst, label, _files, { exec = cap.exec, waitTics = cap.waitTics, waitInLevel = cap.waitInLevel } = {}) => {
  const faults = [];
  await waitTics(c, 10);
  for (const step of steps) {
    if (step !== "reload") {
      faults.push(...judge(step, await exec(c, `puke ${step}`, { quietMs: 3000, maxMs: 15000, until: /GEO done/ }), wants));
      continue;
    }
    await exec(c, `save ${SAVE}`, { quietMs: 500 });
    await waitTics(c, 10);
    await exec(c, `load ${SAVE}`, { quietMs: 500 });
    await waitInLevel(c);
    await waitTics(c, 10);
  }
  const values = steps.reduce((n, s) => n + (wants[s]?.length ?? 0), 0);
  return { line: faults.length ? `FAIL ${label}: ${faults.join("; ")}` : `PASS ${label}: ${values} values right: ${what}`, failed: faults.length ? 1 : 0 };
};
export const judgeLaunch = launchJudge([920, "reload", 921, 922, 924, "reload", 925], WANT, "a wall split and pushed in, a platform moved and turned with its barrel, a sector added, raised and removed, a row of imps pushed by a wall, refusals, two saves and a reset");

runScenarioIfMain(import.meta.url, () => ({ name: "leveledit", wad: buildPk3(), maps: ["MAP01"], sides: [{ name: "vk", launchCvars: { ...MUTE, sv_nomonsters: 0 } }], judgeLaunch }), compareEachLaunch);
