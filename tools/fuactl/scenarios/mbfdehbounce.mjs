// [Doruk-Aksoy] DeHackEd things given MBF's BOUNCES: exit 0 when the patch loads and only a bouncer whose class had a see state before the patch bleeds,
// offline, on a server and in UZDoom; the engine crashed on the first patched bouncer (NT2F_FIN.wad).
//
// usage:  node scenarios/mbfdehbounce.mjs [port] [--uzdoom]   (--uzdoom runs the same checks in a UZDoom build instead)
import fs from "node:fs";
import path from "node:path";
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callFunc, checksScript, counterValue, judgeChecksCounter, ACSF } from "../src/acs.mjs";
import { runScenarioIfMain, compareOfflineAndOnline, isMain, MUTE } from "../src/template.mjs";
import { runUzdoom } from "../src/uzdoom.mjs";
import { tempDir } from "../src/tempdir.mjs";
import * as cap from "../src/capture.mjs";
import { addPlayerStarts, result } from "../src/netacs.mjs";
import { SNAP_SERVER_CVARS } from "../src/netplay.mjs";

export const COUNTER_CVAR = "zx_dehbounce";
export const STRINGS = [COUNTER_CVAR, "NOBLOOD", "VULNERABLE"];
const S = Object.fromEntries(STRINGS.map((s, i) => [s, i]));
export const TID = { pool: 10, runtime: 11, patched: 12, monster: 13 };
const IMP = 3001;

// [Doruk-Aksoy] Thing 164 carries NT2F_FIN.wad's own number, thing 600 lies past the pool so its class is made at load, 165 gets its see state here (installed after its bits are read, as in UZDoom), and 12 is the Imp.
export const DEHACKED = [
  "Patch File for DeHackEd v3.0", "", "Doom version = 2021", "Patch format = 6", "",
  "Thing 164", "ID # = 20410", "Bits = -1610578928", "",
  "Thing 600", "ID # = 20411", "Bits = BOUNCES+NOGRAVITY", "",
  "Thing 165", "ID # = 20412", "Initial frame = 1100", "First moving frame = 1100", "Bits = BOUNCES+NOGRAVITY", "",
  "Thing 12 (Imp)", "Bits = SOLID+SHOOTABLE+COUNTKILL+BOUNCES", "",
  "Frame 1100", "Duration = -1", "Next frame = 1100", "",
].join("\n");

export const READ = { flag: ([tid, name]) => callFunc(ACSF.CheckFlag, [tid, S[name]]) };

// [Doruk-Aksoy] What ours and UZDoom both read: [what, kind, arg, want].
export const CHECKS = [
  ["a pool thing with no see state does not bleed", "flag", [TID.pool, "NOBLOOD"], 1],
  ["a pool thing's BOUNCES took", "flag", [TID.pool, "VULNERABLE"], 1],
  ["a run-time thing with no see state does not bleed", "flag", [TID.runtime, "NOBLOOD"], 1],
  ["a run-time thing's BOUNCES took", "flag", [TID.runtime, "VULNERABLE"], 1],
  ["a thing whose see state is the patch's own does not bleed", "flag", [TID.patched, "NOBLOOD"], 1],
  ["that thing's BOUNCES took", "flag", [TID.patched, "VULNERABLE"], 1],
  ["a patched Imp bleeds", "flag", [TID.monster, "NOBLOOD"], 0],
  ["the Imp's BOUNCES took", "flag", [TID.monster, "VULNERABLE"], 1],
];

export function buildDehBounceMap() {
  const m = new UdmfMap();
  m.room(0, 0, 1024, 1024, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 256, y: 640, angle: 270, type: 20410, id: TID.pool });
  m.thing({ x: 448, y: 640, angle: 270, type: 20411, id: TID.runtime });
  m.thing({ x: 640, y: 640, angle: 270, type: 20412, id: TID.patched });
  m.thing({ x: 832, y: 832, angle: 90, type: IMP, id: TID.monster, ambush: true });
  m.thing({ x: 512, y: 128, angle: 90, type: 1 });
  addPlayerStarts(m, [[384, 128], [640, 128]]);
  return m;
}

export function buildDehBouncePk3() {
  const behavior = acsScripts([{ code: checksScript(CHECKS, READ), open: false, number: 1 }], STRINGS);
  return pk3([
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", buildDehBounceMap(), { behavior })) },
    { name: "dehacked.txt", data: DEHACKED },
    { name: "cvarinfo.txt", data: `server int ${COUNTER_CVAR} = 0;\n` },
  ]);
}

async function runChecks(c, { waitTics = cap.waitTics, exec = (cc, text) => cap.exec(cc, text, { quietMs: 400 }) } = {}) {
  await waitTics(c, 10);
  await exec(c, "puke 1");
  await waitTics(c, 5);
  return judgeChecksCounter(CHECKS, counterValue(await exec(c, COUNTER_CVAR), COUNTER_CVAR));
}

const PASSED = "the patch loaded, and of its bouncers only the Imp bleeds";

export async function judgeLaunch(c, inst, label, files = {}, deps = {}) {
  return result(label, await runChecks(c, deps), PASSED);
}

export async function judgeNetplay(set, label, deps = {}) {
  return result(label, (await runChecks(set.server.c, deps)).map((f) => `the server: ${f}`), PASSED);
}

export const UZDOOM_CHAIN = `wait 35;puke 1;wait 10;${COUNTER_CVAR};wait 2;quit`;

// [Doruk-Aksoy] The same pk3 and checks in UZDoom, read from its log.
export function runInUzdoom({ dir = tempDir("mbfdehbounce-uz-"), run = runUzdoom } = {}) {
  const file = path.join(dir, "mbfdehbounce.pk3");
  fs.writeFileSync(file, buildDehBouncePk3());
  return result("uzdoom", judgeChecksCounter(CHECKS, counterValue(run({ pk3: file, map: "MAP01", chain: UZDOOM_CHAIN, dir }), COUNTER_CVAR)), PASSED);
}

export const SIDES = [{ name: "vk", launchCvars: { ...MUTE, sv_nomonsters: 0 } }];
export const CONFIGS = [{ name: "snap3", players: 1, observers: 1, serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 } }];

if (process.argv.includes("--uzdoom") && isMain(import.meta.url)) {
  const r = runInUzdoom();
  console.log(r.line);
  process.exit(r.failed);
} else {
  runScenarioIfMain(import.meta.url, () => ({ name: "mbfdehbounce", wad: buildDehBouncePk3(), maps: ["MAP01"], sides: SIDES, configs: CONFIGS, judgeLaunch, judgeNetplay }),
    compareOfflineAndOnline);
}
