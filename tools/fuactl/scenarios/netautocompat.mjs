// [rc4l] autocompat.mjs's missile hall (MAP02) hosted with a player and an observer: exit 0 when sv_autocompat, on by default, turned off and later on reaches every client, a late joiner too, and the player's rocket then clears the lamp and kills the barrel on the server with every client holding the server's world, on loopback and at 100 ms of ping.
//
// usage:  node scenarios/netautocompat.mjs [port]
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import { addClient, SNAP_SERVER_CVARS } from "../src/netplay.mjs";
import { clientAgreement } from "../src/netdiff.mjs";
import * as cap from "../src/capture.mjs";
import { buildPk3, CASES } from "./autocompat.mjs";
import { readCvarSettled, cvarOn } from "./netmonsterstairs.mjs";

export const MAPS = ["MAP02"];
const CVAR = "sv_autocompat";

// [rc4l] Each client that does not hold the cvar as wanted, named.
export function cvarVerdict(label, answers, want) {
  const wrong = answers.filter((a) => cvarOn(a.text, CVAR) !== want).map((a) => a.who);
  return wrong.length ? { line: `FAIL ${label}: ${CVAR} ${want ? "on" : "off"} never reached ${wrong.join(", ")}`, failed: 1 }
    : { line: `PASS ${label}: ${CVAR} ${want ? "on" : "off"} for ${answers.map((a) => a.who).join(", ")}`, failed: 0 };
}

// [rc4l] The server's barrels still standing.
export function standingBarrels(actors) {
  return actors.filter((a) => a.c === "ExplosiveBarrel" && a.health > 0).length;
}

export function barrelVerdict(label, standing) {
  return standing === 0 ? { line: `PASS ${label}: the rocket cleared the lamp and killed the barrel on the server`, failed: 0 }
    : { line: `FAIL ${label}: the barrel still stands on the server, so the rocket hit the lamp`, failed: 1 };
}

const settled = (set, want) => readCvarSettled(set, 4000, { name: CVAR, want });

export async function judgeNetplay(set, label) {
  const sc = set.server.c;
  const lines = [];
  let failed = 0;
  const add = (r) => { lines.push(r.line); failed += r.failed; };
  // [Doruk-Aksoy] On by default, turned off after they joined so it reaches them as a change (SendSyncedCVar), then to a joiner at connect (SendSyncedCVarsTo), whose own default is on.
  add(cvarVerdict(`${label} by default`, await settled(set, true), true));
  await cap.exec(sc, `${CVAR} 0`);
  add(cvarVerdict(`${label} after turning it off`, await settled(set, false), false));
  await addClient(set, { role: "latejoin" });
  await cap.waitTics(sc, 35);
  add(cvarVerdict(`${label} with the late joiner`, await settled(set, false), false));
  await cap.exec(sc, `${CVAR} 1`);
  add(cvarVerdict(`${label} after turning it on`, await settled(set, true), true));
  const shooter = set.clients.find((c) => c.role === "player");
  for (const [step] of [["give rocketlauncher"], [2], ["use RocketLauncher"], [60], ["+attack"], [4], ["-attack"], [100]])
    await (typeof step === "number" ? cap.waitTics(sc, step) : cap.exec(shooter.c, step));
  add(barrelVerdict(label, standingBarrels((await sc.rpc("world.actors", { limit: 100000 }))?.actors || [])));
  const agreed = await clientAgreement(sc, set.clients, label);
  return { lines: [...lines, ...agreed.lines], failed: failed + agreed.failed };
}

export const CONFIGS = [
  { name: "lan", players: 1, observers: 1, serverCvars: { ...SNAP_SERVER_CVARS } },
  { name: "ping100", players: 1, observers: 1, lag: "100", serverCvars: { ...SNAP_SERVER_CVARS } },
];

const MISSILE_CASE = CASES.find((c) => c.name === "missile-autocompat");
runScenarioIfMain(import.meta.url, () => ({ name: "netautocompat", wad: buildPk3(MISSILE_CASE), maps: MAPS, configs: CONFIGS, judgeNetplay }), compareNetplay);
