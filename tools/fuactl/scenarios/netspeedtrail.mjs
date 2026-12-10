// [Kaori-Chani] A player picks up a speed sphere in its run lane and runs: exit 0 when its client
// holds no trail mirror and makes its own, the observer's trails reported, not judged.
//
// usage:  node scenarios/netspeedtrail.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { result } from "../src/netacs.mjs";
import { SNAP_SERVER_CVARS, LEGACY_SERVER_CVARS } from "../src/netplay.mjs";

export const TRAIL = "PlayerSpeedTrail", GIVER = "ZxSpeedGiver", GIVER_ED = 20480;
export const LEAD_TICS = 10, RUN_TICS = 70, READ_TICS = 120;

// [Kaori-Chani] A speed sphere, picked up as a player would, which the server announces to every
// client.
export const DECORATE = `actor ${GIVER} : PowerupGiver ${GIVER_ED}
{
\t+INVENTORY.AUTOACTIVATE
\tInventory.MaxAmount 0
\tPowerup.Type "PowerSpeed"
\tPowerup.Duration 1050
\tStates
\t{
\tSpawn:
\t\tSOUL A -1
\t\tStop
\t}
}
`;

export function buildSpeedTrailPk3() {
  const m = new UdmfMap();
  m.room(0, 0, 4096, 512, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8",
    textureceiling: "CEIL3_5", lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  // [Kaori-Chani] The player runs east from start 1 through the sphere, and the observer stands at
  // start 2.
  m.thing({ x: 128, y: 160, angle: 0, type: 1 });
  m.thing({ x: 128, y: 384, angle: 0, type: 2 });
  m.thing({ x: 224, y: 160, angle: 0, type: GIVER_ED });
  return pk3([{ name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m)) },
    { name: "decorate.txt", data: DECORATE }]);
}

// [Kaori-Chani] How a trail row is drawn: its sprite and frame, translation and scale, not the
// alpha, which fades.
export function lookOf(r) {
  return `${r.sprite} tr ${r.tr} scale ${r.sx}x${r.sy}`;
}

// [Kaori-Chani] One machine's trail rows over its reads, its own and mirrored apart, each summed
// over the tics, and how the first of each kind was drawn.
export function tally(reads) {
  const t = { own: 0, mirror: 0, ownLook: null, mirrorLook: null };
  for (const rows of reads) {
    for (const r of (rows || []).filter((row) => row.c === TRAIL)) {
      if (r.mirror) {
        t.mirror += 1;
        t.mirrorLook ??= lookOf(r);
      } else {
        t.own += 1;
        t.ownLook ??= lookOf(r);
      }
    }
  }
  return t;
}

// [Kaori-Chani] The faults in the server's and the player's client's tallies.
export function trailFaults({ server, player }) {
  const faults = [];
  if (server.own === 0)
    faults.push("the server made no trails, so the player never ran fast and the fixture is "
      + "invalid");
  if (player.mirror > 0)
    faults.push(`the player's client held ${player.mirror} trail-tics of mirrors`);
  if (player.own === 0) faults.push("the player's client made no trails of its own");
  return faults;
}

// [Kaori-Chani] A machine's tally for the PASS and FAIL lines, its sum against the server's.
export function tallyText(name, t, serverOwn) {
  const look = (l) => l ?? "none";
  const all = t.own + t.mirror;
  const share = serverOwn > 0 ? ` = ${Math.round((100 * all) / serverOwn)}%` : "";
  return `${name} own ${t.own} (${look(t.ownLook)}), mirrored ${t.mirror} `
    + `(${look(t.mirrorLook)}), all ${all}${share}`;
}

// [Kaori-Chani] One machine's world.actors on each of its own tics, from the first read for `tics`.
async function readEachTic(c, tics) {
  const reads = [];
  let first = null, last = null;
  for (;;) {
    const reply = await c.rpc("world.actors", { limit: 100000, all: true });
    const t = reply?.tic;
    if (typeof t === "number" && t !== last) {
      if (first === null) first = t;
      last = t;
      reads.push(reply.actors || []);
      if (t - first >= tics) return reads;
    }
    await cap.sleep(5);
  }
}

export async function judgeNetplay(set, label) {
  const sc = set.server.c;
  const player = set.clients.find((m) => m.role === "player");
  const observer = set.clients.find((m) => m.role === "observer");
  const reading = Promise.all([set.server, player, observer]
    .map((m) => readEachTic(m.c, READ_TICS)));
  await cap.waitTics(sc, LEAD_TICS);
  await cap.exec(player.c, "+speed", { quietMs: 60 });
  await cap.exec(player.c, "+forward", { quietMs: 60 });
  await cap.waitTics(sc, RUN_TICS);
  await cap.exec(player.c, "-forward", { quietMs: 60 });
  await cap.exec(player.c, "-speed", { quietMs: 60 });
  const [s, p, o] = (await reading).map(tally);
  const r = result(label, trailFaults({ server: s, player: p }),
    "the player's client made its own trails and held no mirror of them");
  return { ...r, line: `${r.line}; trail-tics: ${tallyText("server", s, s.own)}; `
    + `${tallyText("player's client", p, s.own)}; observer, not judged: `
    + tallyText("observer's client", o, s.own) };
}

// [Kaori-Chani] Legacy as the control, then level 3.
export const CONFIGS = [
  { name: "legacy", players: 1, observers: 1, serverCvars: LEGACY_SERVER_CVARS },
  { name: "snap3", players: 1, observers: 1,
    serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 } },
];

runScenarioIfMain(import.meta.url, () => ({ name: "netspeedtrail", wad: buildSpeedTrailPk3(),
  maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
