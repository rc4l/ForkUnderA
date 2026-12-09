// [Doruk-Aksoy] ID24 interlevel lumps (uzdoom@e88d91289, features/mapinfo-id24-interlevel): exit 0 when a UMAPINFO map's exitanim draws its tally, its next map's enteranim the entering screen, each layer and anim by its conditions, a blinking anim moves, the lump's music plays, and a lump naming a missing picture falls back to the plain screen.
//
// usage:  node scenarios/id24interlevel.mjs
import { Buffer } from "node:buffer";
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { acsScripts, PCD, SCRIPT, callSpecial } from "../src/acs.mjs";
import { runScenarioIfMain, compareEachLaunch } from "../src/template.mjs";
import { readEngineLog } from "../src/netplay.mjs";
import * as cap from "../src/capture.mjs";

const ROOM = { heightfloor: 0, heightceiling: 128, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };
const WALL = () => ({ side: { texturemiddle: "STARTAN2" } });
export const MUSIC = "ZXILMUS";

// [Doruk-Aksoy] ID24's condition numbers.
const COND = { greater: 1, equal: 2, visited: 3, notSecret: 4, secretVisited: 5, tally: 6, entering: 7 };
const still = (image) => [{ image, type: 1, duration: 0, maxduration: 0 }];
const anim = (conditions, frames, x = 16, y = 16) => ({ x, y, frames, conditions: conditions.map(([condition, param]) => ({ condition, param: param ?? 0 })) });

// [Doruk-Aksoy] Every anim and whether it shows on the tally of MAP01 and on the entering screen of MAP02, in the report's order.
export const ANIMS = [
  { id: "1.1", tally: true, entering: true, why: "MAP01 was visited" },
  { id: "1.2", tally: false, entering: false, why: "MAP05 was not visited" },
  { id: "2.1", tally: true, entering: false, why: "the tally layer, on MAP01" },
  { id: "3.1", tally: false, entering: true, why: "the entering layer, on MAP02" },
  { id: "3.2", tally: false, entering: true, why: "MAP02's number is above 1" },
  { id: "3.3", tally: false, entering: false, why: "MAP02's number is not above 2" },
  { id: "3.4", tally: false, entering: true, why: "MAP02 is no secret map" },
  { id: "3.5", tally: false, entering: false, why: "no secret map was visited" },
  { id: "3.6", tally: false, entering: false, why: "an anim's own tally condition on the entering screen" },
];

export const INTERLEVEL = JSON.stringify({
  type: "interlevel",
  version: "1.0.0",
  metadata: { comment: "fuactl id24interlevel" },
  data: {
    music: MUSIC,
    backgroundimage: "INTERPIC",
    layers: [
      { anims: [anim([[COND.visited, 1]], still("M_SKULL1")), anim([[COND.visited, 5]], still("M_SKULL2"))] },
      {
        conditions: [{ condition: COND.tally, param: 0 }],
        anims: [anim([[COND.equal, 1]], [{ image: "M_SKULL1", type: 2, duration: 0.2, maxduration: 0 }, { image: "M_SKULL2", type: 2, duration: 0.2, maxduration: 0 }])],
      },
      {
        conditions: [{ condition: COND.entering, param: 0 }],
        anims: [anim([[COND.equal, 2]], still("M_SKULL1")), anim([[COND.greater, 1]], still("M_SKULL1")), anim([[COND.greater, 2]], still("M_SKULL1")),
          anim([[COND.notSecret]], still("M_SKULL1")), anim([[COND.secretVisited]], still("M_SKULL1")), anim([[COND.tally]], still("M_SKULL1"))],
      },
    ],
  },
}, null, 2);

// [Doruk-Aksoy] A lump that reads well but names a picture no wad has, which falls back to the plain screen.
export const BROKEN = JSON.stringify({ type: "interlevel", data: { music: MUSIC, backgroundimage: "ZXNOPIC" } });

export const UMAPINFO = `map MAP01
{
	levelname = "Interlevel Out"
	next = "MAP02"
	exitanim = "ZXEXIT"
}

map MAP02
{
	levelname = "Interlevel In"
	enteranim = "ZXENTER"
}

map MAP03
{
	levelname = "Interlevel Broken"
	next = "MAP02"
	exitanim = "ZXBROKEN"
}
`;

// [Doruk-Aksoy] Each map a room whose closed script 2 exits it.
export function buildInterlevelPk3() {
  const files = [];
  for (const name of ["MAP01", "MAP02", "MAP03"]) {
    const m = new UdmfMap();
    m.room(0, 0, 512, 512, ROOM, WALL);
    m.thing({ x: 256, y: 64, angle: 90, type: 1 });
    const scripts = [{ code: [...callSpecial(SPECIAL.Exit_Normal, [0]), PCD.TERMINATE], type: SCRIPT.CLOSED, number: 2 }];
    files.push({ name: `maps/${name}.wad`, data: wad(mapLumps(name, m, { behavior: acsScripts(scripts, []) })) });
  }
  return pk3([
    ...files,
    { name: "umapinfo.txt", data: UMAPINFO },
    { name: "zxexit.json", data: INTERLEVEL },
    { name: "zxenter.json", data: INTERLEVEL },
    { name: "zxbroken.json", data: BROKEN },
    // [Doruk-Aksoy] Music played at volume 0 is never decoded, so any bytes stand for a song.
    { name: `music/${MUSIC.toLowerCase()}.mid`, data: Buffer.from("MThd") },
  ]);
}

// [Doruk-Aksoy] fua_interlevel's report as the lump on screen and each anim's shown frame, or null for one hidden.
export function parseReport(text) {
  const head = /interlevel "([^"]*)" background "([^"]*)" music "([^"]*)"/.exec(String(text));
  const anims = {};
  for (const m of String(text).matchAll(/anim (\d+\.\d+) (?:frame (\d+)|hidden)/g)) anims[m[1]] = m[2] === undefined ? null : Number(m[2]);
  return { lump: head ? head[1] : null, background: head ? head[2] : null, music: head ? head[3] : null, none: /interlevel none/.test(String(text)), anims };
}

// [Doruk-Aksoy] What is wrong with a report of screen ("tally" or "entering") against the lump it should show.
export function judgeScreen(report, screen, lump) {
  if (report.lump !== lump) return [`the ${screen} screen shows ${report.none ? "no interlevel" : report.lump ? `"${report.lump}"` : "nothing fua_interlevel knows"}, not "${lump}"`];
  const faults = [];
  for (const a of ANIMS) {
    const shown = report.anims[a.id] !== undefined && report.anims[a.id] !== null;
    if (report.anims[a.id] === undefined) faults.push(`the ${screen} report has no anim ${a.id}`);
    else if (shown !== a[screen]) faults.push(`anim ${a.id} is ${shown ? "shown" : "hidden"} on the ${screen} screen, though ${a.why}`);
  }
  return faults;
}

// [Doruk-Aksoy] What is wrong with fua_music's report against the lump's music.
export function judgeMusic(reply, want) {
  const m = /music "([^"]*)"/.exec(String(reply));
  if (!m) return [`fua_music reported nothing (${String(reply).trim().slice(0, 120)})`];
  return m[1].toUpperCase() === want ? [] : [`the intermission plays "${m[1]}", not "${want}"`];
}

const report = async (c) => parseReport(await cap.exec(c, "fua_interlevel", { quietMs: 250 }));

// [Doruk-Aksoy] Leaves MAP01 for the tally, then presses use until the entering screen of MAP02 shows.
async function judgeGood(c) {
  await cap.exec(c, "puke 2");
  await cap.waitTics(c, 20);
  const faults = judgeScreen(await report(c), "tally", "ZXEXIT");
  faults.push(...judgeMusic(await cap.exec(c, "fua_music", { quietMs: 250 }), MUSIC));
  // [Doruk-Aksoy] The blink's two frames each last 7 tics.
  const frames = new Set();
  for (let i = 0; i < 8; i++) {
    frames.add((await report(c)).anims["2.1"]);
    await cap.waitTics(c, 3);
  }
  if (!(frames.has(0) && frames.has(1))) faults.push(`the tally's blinking anim showed frames ${[...frames].join(",")}, not both 0 and 1`);
  let entering = null;
  for (let i = 0; i < 20 && !entering; i++) {
    await cap.exec(c, "+use", { quietMs: 60 });
    await cap.exec(c, "-use", { quietMs: 60 });
    await cap.waitTics(c, 5);
    const r = await report(c);
    if (r.lump === "ZXENTER") entering = r;
  }
  if (!entering) faults.push("the entering screen never showed ZXENTER");
  else faults.push(...judgeScreen(entering, "entering", "ZXENTER"));
  return faults;
}

// [Doruk-Aksoy] Leaves MAP03, whose lump names a missing picture: the plain tally, and the reason in red in the log.
async function judgeBroken(c, inst) {
  const said = await cap.exec(c, "puke 2", { quietMs: 600 });
  await cap.waitTics(c, 20);
  return judgeFallback(await report(c), said + readEngineLog(inst));
}

// [Doruk-Aksoy] What is wrong with the tally after a refused lump: anything but the plain screen, or no reason given.
export function judgeFallback(report, log) {
  const faults = report.none ? [] : [`the tally shows ${report.lump ? `"${report.lump}"` : "something fua_interlevel cannot name"}, not the plain screen`];
  if (!/Failed to parse intermission anim definition ZXBROKEN: Texture ZXNOPIC not found!/.test(String(log)))
    faults.push("nothing says why ZXBROKEN was refused");
  return faults;
}

export async function judgeLaunch(c, inst, label) {
  await cap.waitTics(c, 10);
  const faults = label.startsWith("MAP03") ? await judgeBroken(c, inst) : await judgeGood(c);
  const what = label.startsWith("MAP03") ? "a lump naming a missing picture falls back to the plain tally" : "the tally and the entering screen draw their lumps' anims by their conditions, with the lump's music";
  return { line: faults.length ? `FAIL ${label}: ${faults.join("; ")}` : `PASS ${label}: ${what}`, failed: faults.length ? 1 : 0 };
}

runScenarioIfMain(import.meta.url, () => ({ name: "id24interlevel", wad: buildInterlevelPk3(), maps: ["MAP01", "MAP03"], sides: [{ name: "vk" }], judgeLaunch }), compareEachLaunch);
