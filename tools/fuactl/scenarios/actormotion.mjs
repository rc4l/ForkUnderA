// [Doruk-Aksoy] fua_GetActorMotion (features/actor-motion): exit 0 when, sampled every tic for WINDOW tics, a wandering monster's motion adds up to where it walked
// and its total matches the path it took while GetActorVelX reads 0, a gliding thing's motion is exactly its velocity with y read back from the channel array,
// and a monster stopped in a still frame reads 0 once its last step's interval has passed; offline, on the server at snapshot level 2, and on the legacy
// netcode's server and clients, whose copies walk the server's directions themselves.
//
// usage:  node scenarios/actormotion.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callFunc, AcsScript, ACSF, PCD, SCRIPT } from "../src/acs.mjs";
import { runScenarioIfMain, compareOfflineAndOnline, MUTE } from "../src/template.mjs";
import { onSnapshots, runSteps, result, withNetCopies, who } from "../src/netacs.mjs";
import { LEGACY_SERVER_CVARS } from "../src/netplay.mjs";
import * as cap from "../src/capture.mjs";

export const FN = { GetActorMotion: 24015 };
const ONE = 65536;
export const TID = { walker: 5, glider: 6 };
export const WINDOW = 105, SPEED = 8, STEP_TICS = 4, STILL_WAIT = STEP_TICS + 2;
export const GLIDE = { vx: 3, vy: -2 };
// [Doruk-Aksoy] Map variable 0 holds the channel array zt-bcc's ActorMotion reads y and z back from.
const CHANNEL = 0;
export const STRINGS = ["am", " ", "amstill", "Hold"];
const S = Object.fromEntries(STRINGS.map((s, i) => [s, i]));

// [Doruk-Aksoy] A wanderer stepping SPEED every STEP_TICS with a still frame to stop in, and a thing that glides on its velocity through everything.
export const DECORATE = [
  `actor ZxAmWalker 20600\n{\n\tMonster\n\tSpeed ${SPEED}\n\tRadius 20\n\tHeight 56\n\tstates\n\t{\n\tSpawn:\n\t\tPOSS AB ${STEP_TICS} A_Wander\n\t\tloop\n\tHold:\n\t\tPOSS A -1\n\t\tstop\n\t}\n}`,
  "actor ZxAmGlider 20601\n{\n\t+NOGRAVITY\n\t+NOFRICTION\n\t+NOCLIP\n\t+NOBLOCKMAP\n\tRadius 4\n\tHeight 4\n\tstates\n\t{\n\tSpawn:\n\t\tBAL1 A -1\n\t\tstop\n\t}\n}",
].join("\n");

const fx = (v) => Math.round(v * ONE);
const motion = (tid) => callFunc(FN.GetActorMotion, [tid, CHANNEL]);
const channel = (i) => [PCD.PUSHNUMBER, i, PCD.PUSHMAPARRAY, CHANNEL];
const pos = (tid) => [PCD.GETACTORX, PCD.GETACTORY, PCD.GETACTORZ].map((op) => [PCD.PUSHNUMBER, tid, op]);
const log = (tag, values) => [PCD.BEGINPRINT, PCD.PUSHNUMBER, S[tag], PCD.PRINTSTRING,
  ...values.flatMap((v) => [PCD.PUSHNUMBER, S[" "], PCD.PRINTSTRING, ...v, PCD.PRINTNUMBER]), PCD.ENDLOG];

// [Doruk-Aksoy] One row a tic: the walker's x, y, z, motion x, y, z and GetActorVelX, then the glider's motion x, y and velocity x, y.
export const ROW = ["x", "y", "z", "mx", "my", "mz", "vx", "gmx", "gmy", "gvx", "gvy"];
const row = log("am", [...pos(TID.walker), motion(TID.walker), channel(0), channel(1), callFunc(ACSF.GetActorVelX, [TID.walker]),
  motion(TID.glider), channel(0), callFunc(ACSF.GetActorVelX, [TID.glider]), callFunc(ACSF.GetActorVelY, [TID.glider])]);

// [Doruk-Aksoy] Script 1: the glider set going, a row every tic for WINDOW tics, then the walker held still and its motion logged STILL_WAIT tics later.
export const script1 = (at) => new AcsScript()
  .emit(...callFunc(ACSF.SetActorVelocity, [TID.glider, fx(GLIDE.vx), fx(GLIDE.vy), 0, 0, 0]), PCD.DROP)
  .label("tic").emit(...row, PCD.DELAYDIRECT, 1, PCD.INCSCRIPTVAR, 0, PCD.PUSHSCRIPTVAR, 0, PCD.PUSHNUMBER, WINDOW, PCD.LT).jump(PCD.IFGOTO, "tic")
  .emit(PCD.PUSHNUMBER, TID.walker, PCD.PUSHNUMBER, S.Hold, PCD.PUSHNUMBER, 1, PCD.SETACTORSTATE, PCD.DROP, PCD.DELAYDIRECT, STILL_WAIT,
    ...log("amstill", [motion(TID.walker), channel(0), channel(1)]), PCD.TERMINATE)
  .words(at);

export function buildMotionPk3() {
  const m = new UdmfMap();
  m.room(0, 0, 1024, 1024, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 },
    () => ({ side: { texturemiddle: "STARTAN2" } }));
  for (const [type, x] of [[1, 128], [2, 192], [3, 256]]) m.thing({ x, y: 64, angle: 90, type });
  m.thing({ x: 512, y: 512, angle: 0, type: 20600, id: TID.walker });
  m.thing({ x: 128, y: 900, height: 128, angle: 0, type: 20601, id: TID.glider });
  const scripts = withNetCopies([{ code: script1, type: SCRIPT.CLOSED, number: 1 }], [1]);
  const behavior = acsScripts(scripts, STRINGS, { arrays: [{ mapvar: CHANNEL, size: 2 }] });
  return pk3([{ name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m, { behavior })) }, { name: "decorate.txt", data: Buffer.from(DECORATE, "latin1") }]);
}

// [Doruk-Aksoy] The rows and the still line a log holds.
export function readRows(text) {
  const rows = [...String(text).matchAll(/(?:^|\n)am((?: -?\d+){11})/g)].map((m) => Object.fromEntries(m[1].trim().split(" ").map((v, i) => [ROW[i], Number(v)])));
  const still = /(?:^|\n)amstill((?: -?\d+){3})/.exec(String(text));
  return { rows, still: still ? still[1].trim().split(" ").map(Number) : null };
}

// [Doruk-Aksoy] Two steps either way, the larger a far walker's double step, which is how far a running sum of shares trails or leads the walk.
export const TRAIL = 2 * 2 * SPEED * ONE;

// [Doruk-Aksoy] What is wrong with one machine's rows: the walker's running sum against its walk and its path, its velocity, the glider, and the still read.
export function motionFaults({ rows, still }) {
  if (rows.length < WINDOW) return [`logged ${rows.length} rows, not ${WINDOW}`];
  const faults = [];
  let sx = 0, sy = 0, worst = 0, path = 0, moved = 0;
  for (let k = 1; k < rows.length; k++) {
    const r = rows[k], p = rows[k - 1];
    sx += r.mx; sy += r.my;
    worst = Math.max(worst, Math.abs(sx - (r.x - rows[0].x)), Math.abs(sy - (r.y - rows[0].y)));
    path += Math.hypot(r.x - p.x, r.y - p.y);
    moved += Math.hypot(r.mx, r.my);
  }
  if (worst > TRAIL) faults.push(`the walker's summed motion strayed ${(worst / ONE).toFixed(2)} from its walk, past ${TRAIL / ONE}`);
  if (path < 20 * SPEED * ONE) faults.push(`the walker walked only ${(path / ONE).toFixed(1)}`);
  else if (Math.abs(moved - path) > 0.1 * path) faults.push(`the walker's motion came to ${(moved / ONE).toFixed(1)} over a path of ${(path / ONE).toFixed(1)}`);
  if (rows.some((r) => r.vx !== 0)) faults.push("the walker's GetActorVelX was not 0");
  const glide = rows.find((r) => r.gmx !== fx(GLIDE.vx) || r.gmy !== fx(GLIDE.vy) || r.gvx !== fx(GLIDE.vx) || r.gvy !== fx(GLIDE.vy));
  if (glide) faults.push(`the glider's motion (${glide.gmx}, ${glide.gmy}) is not its velocity (${glide.gvx}, ${glide.gvy}) of (${fx(GLIDE.vx)}, ${fx(GLIDE.vy)})`);
  if (!still) faults.push("no still line");
  else if (still.some((v) => v !== 0)) faults.push(`the held walker's motion is (${still.join(", ")}), not 0`);
  return faults;
}

const PASSED = `over ${WINDOW} tics the walker's motion followed its walk and path while its velocity read 0, the glider's was its velocity, and a held walker read 0`;

export async function judgeLaunch(c, inst, label) {
  await cap.waitTics(c, 10);
  const heard = cap.listen(c);
  await cap.exec(c, "puke 1", { quietMs: 60 });
  await cap.waitTics(c, WINDOW + STILL_WAIT + 10);
  heard.off();
  return result(label, motionFaults(readRows(heard.text())), PASSED);
}

// [Doruk-Aksoy] Script 1 from the server's console on the server, and its copy on each legacy client; a snapshot client's mirror walks by records, not steps, so only the server is judged there.
export const CONFIGS = [
  { name: "legacy", players: 1, observers: 1, serverCvars: LEGACY_SERVER_CVARS, clients: true },
  ...onSnapshots([{ name: "snap", players: 1, observers: 1, clients: false }]),
];

export async function judgeNetplay(set, label, { config }, deps = {}) {
  const { run = runSteps, waitTics = cap.waitTics } = deps;
  await waitTics(set.server.c, 35);
  const step = { script: 1, tags: ["am"], tics: WINDOW + STILL_WAIT + 10, clients: config.clients };
  const logs = await run(set, [step], { by: set.server });
  const judged = [...logs].filter(([m]) => config.clients || m.role === "server");
  const faults = judged.flatMap(([m, l]) => motionFaults(readRows(l.am)).map((f) => `${who(m)}: ${f}`));
  return result(label, faults, `${PASSED}, on the server${config.clients ? " and each client" : ""}`);
}

export const SIDES = [{ name: "vk", launchCvars: { ...MUTE, sv_nomonsters: 0 } }];

runScenarioIfMain(import.meta.url, () => ({ name: "actormotion", wad: buildMotionPk3(), maps: ["MAP01"], sides: SIDES, configs: CONFIGS, judgeLaunch, judgeNetplay }),
  compareOfflineAndOnline);
