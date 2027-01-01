// [MGOOOOOO] A player whose skull pops off lives on in the skull, as the server has it: every client sees one skull, whoever turns to watch that player afterwards looks from it, and from the new body once they respawn.
// And whoever turns to a player who died a while ago finds the body lying as it is, and doesn't watch and hear the death over again.
// A frozen player who breaks lives on in the ice head the same way, and everyone else sees the server's pieces, none of their own.
// The skull hangs some 70 units over the body, so a view's height tells which of the two it is taken from.
//
// usage:  node scenarios/netskullwatch.mjs [port] [--config level2|legacy|snap3]
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, PCD, SCRIPT } from "../src/acs.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { who, actorRows, drawnRows, addPlayerStarts } from "../src/netacs.mjs";
import { LEVEL2_SNAP_CVARS, SNAP_SERVER_CVARS, LEGACY_SERVER_CVARS } from "../src/netplay.mjs";

const SOURCE = "netskullwatch.mjs", NAME = 1, KILL = 2, GIB = 3, NAME_AGAIN = 4, FREEZE = 5, ICE = 24, PLAYER_TID = 900, CEILING = 320, EYES = 30, HIGH = 60;
const num = (v) => [PCD.PUSHNUMBER, v];
const DECORATE = `
ACTOR ZxSkull : PlayerChunk { Radius 4 Height 4 +NOBLOCKMAP +NOGRAVITY +CANNOTPUSH +NOBLOCKMONST States { Spawn: BON1 ABCDCB 5 | Loop } }
ACTOR ZxPopper : DoomPlayer { States { Death: PLAY H 10 | PLAY I 10 A_PlayerScream | PLAY J 10 A_NoBlocking | PLAY KLM 10 | PLAY N -1 | Stop | XDeath: PLAY O 5 | PLAY P 5 | PLAY R 5 A_SkullPop("ZxSkull") | PLAY STUV 5 | PLAY W -1 | Stop | Death.Ice: PLAY G 5 A_FreezeDeath | PLAY G 1 A_FreezeDeathChunks | Wait } }`.replaceAll(" | ", "\n");

export function buildSkullPk3() {
  const m = new UdmfMap();
  m.room(0, 0, 1024, 1024, { heightfloor: 0, heightceiling: CEILING, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 128, y: 512, angle: 0, type: 1 });
  addPlayerStarts(m, [[640, 512], [128, 256], [128, 768]]);
  const dies = (number, damage, type = 0) => ({ number, type: SCRIPT.CLOSED, code: [...num(PLAYER_TID + 1), ...num(damage), ...num(type), PCD.LSPEC1 + 2, 119, PCD.TERMINATE] });
  const scripts = [
    ...[[NAME, SCRIPT.ENTER], [NAME_AGAIN, SCRIPT.RESPAWN]].map(([number, type]) => ({ number, type, code: [...num(0), ...num(PLAYER_TID), PCD.PLAYERNUMBER, PCD.ADD, PCD.LSPEC1 + 1, 176, PCD.TERMINATE] })),
    dies(KILL, 110), dies(GIB, 1000), dies(FREEZE, 1000, ICE),
  ];
  return pk3([{ name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m, { behavior: acsScripts(scripts, [SOURCE]) })) },
    { name: "decorate.txt", data: DECORATE }, { name: "mapinfo.txt", data: 'gameinfo { playerclasses = "ZxPopper" }\n' }]);
}

const LYING = "PLAYN", LOOKS = 12, NOBLOCKMAP = 0x10;
const bodyOf = async (c, player) => (await actorRows(c, { all: true })).find((r) => r.player === player && r.c === "ZxPopper");
// [MGOOOOOO] The body a skull left, which on the old netcode is nobody's there and lies where the skull's first moves took it.
const headless = async (c) => (await actorRows(c, { all: true })).find((r) => r.c === "ZxPopper" && r.health <= 0 && r.sprite !== LYING);
const drawn = async (c, cls) => drawnRows(await actorRows(c, { all: true, mirrors: true })).filter((r) => r.c === cls);
const skulls = (c) => drawn(c, "ZxSkull");
// [MGOOOOOO] Where a client looks from, in whole units, as player.camera's own place is that client's body.
async function view(c) {
  const [t, p] = await Promise.all([c.rpc("view.angle"), c.rpc("player.camera")]);
  return [t.viewx, t.viewy, p.viewz].map(Math.round);
}

// [MGOOOOOO] What a view stands at, the skull or the body, or "neither", a height of one over the place of the other.
export function standsAt([x, y, z], skull, body) {
  const at = (p, up) => !!p && Math.hypot(x - p.x, y - p.y) < 24 && z >= p.z && z - p.z < up;
  return at(skull, 24) ? "the skull" : at(body, 24) ? "the body" : "neither";
}

// [MGOOOOOO] Turns a client to the player whose body stands at x 640, the only one past x 400.
async function watch(sc, c) {
  for (let i = 0; i < 4 && (await view(c))[0] < 400; i++) { await cap.exec(c, "spynext", { quietMs: 60 }); await cap.waitTics(sc, 8); }
  return view(c);
}

export async function judgeNetplay(set, label) {
  const sc = set.server.c, [turns, dies] = set.clients.filter((c) => c.role === "player"), watched = set.clients.find((c) => c.role === "observer"), lines = [];
  const line = (ok, what, says) => lines.push(`${ok ? "PASS" : "FAIL"} ${label} ${what}: ${says}`);
  await cap.waitTics(sc, 35);
  const home = async () => { for (let i = 0; i < 4 && (await view(turns.c))[0] > 400; i++) { await cap.exec(turns.c, "spynext", { quietMs: 60 }); await cap.waitTics(sc, 8); } };
  const respawns = async () => { await cap.exec(dies.c, "+use", { quietMs: 60 }); await cap.waitTics(sc, 20); await cap.exec(dies.c, "-use", { quietMs: 60 }); await cap.waitTics(sc, 35); };
  await cap.exec(sc, `puke ${KILL}`, { quietMs: 30 });
  await cap.waitTics(sc, 120);
  const lies = await bodyOf(sc, dies.player);
  await cap.exec(turns.c, "spynext", { quietMs: 0 });
  const seen = [];
  for (let i = 0; i < LOOKS; i++) { seen.push((await bodyOf(turns.c, dies.player))?.sprite); await cap.waitTics(sc, 3); }
  const late = seen.slice(2);
  line(lies?.sprite === LYING && late.every((s) => s === LYING), "one who turns to a player long dead", `the server's body lies as ${lies?.sprite}, theirs goes through ${[...new Set(late)].join(", ")}`);
  await home();
  await respawns();
  const alive = await watch(sc, watched.c);
  await cap.exec(sc, `puke ${GIB}`, { quietMs: 30 });
  await cap.waitTics(sc, 120);
  const at = (await skulls(sc)).map((r) => Math.round(r.z));
  line(at.length === 1 && at[0] > HIGH && alive[0] > 400 && alive[2] < HIGH, "the skull", `the server has ${at.length}, at height ${at.join(", ") || "none"}, over a player watched from ${alive.join(" ")}`);
  const rows = await Promise.all(set.clients.map((m) => skulls(m.c)));
  line(rows.every((r) => r.length === 1), "one skull on every screen", set.clients.map((m, i) => `${who(m)} has ${rows[i].length} at ${rows[i].map((r) => Math.round(r.z)).join(", ") || "none"}`).join("; "));
  if (process.env.ZX_ROWS) lines.push(`ROWS ${JSON.stringify(rows)}`);
  const stays = await view(watched.c);
  const eyes = standsAt(stays, rows[set.clients.indexOf(watched)][0], await headless(watched.c));
  line(eyes !== "neither", "one who watched already", `looks from ${stays.join(" ")}, ${eyes}`);
  const from = await watch(sc, turns.c), more = await skulls(turns.c);
  line(standsAt(from, more.find((r) => r.z > EYES), null) === "the skull", "one who turns to watch afterwards", `looks from ${from.join(" ")}`);
  line(more.length === 1, "and sees no second skull fly", `${more.length} at ${more.map((r) => Math.round(r.z)).join(", ")}`);
  await respawns();
  const back = (await actorRows(sc, { all: true })).find((r) => r.player === dies.player && r.health > 0);
  const again = await view(turns.c);
  line(!!back && Math.abs(again[0] - back.x) < 32 && Math.abs(again[1] - back.y) < 32 && again[2] > back.z + EYES && again[2] < HIGH, "that one after the respawn", back ? `looks from ${again.join(" ")}, the new body at ${[back.x, back.y, back.z].map(Math.round).join(" ")}` : "they never came back");
  // [MGOOOOOO] The second blow breaks what the first froze, while one client watches that player and the other looks from its own eyes.
  await home();
  for (const tics of [20, 10]) { await cap.exec(sc, `puke ${FREEZE}`, { quietMs: 30 }); await cap.waitTics(sc, tics); }
  const [served, ...seenIce] = await Promise.all([set.server, ...set.clients].map(async (m) => ({ m, heads: await drawn(m.c, "IceChunkHead"), pieces: (await drawn(m.c, "IceChunk")).length })));
  // [MGOOOOOO] The player's own client, and every one with the old netcode, breaks the body itself.
  const asServed = ({ m, pieces }) => m === dies || label.endsWith("legacy") ? pieces > 0 : Math.abs(pieces - served.pieces) <= 2;
  line(served.pieces >= 24 && seenIce.every((s) => s.heads.length === 1 && asServed(s)), "a frozen player who breaks", `the server has ${served.heads.length} head and ${served.pieces} pieces; ${seenIce.map((s) => `${who(s.m)} ${s.heads.length} and ${s.pieces}`).join("; ")}`);
  if (!label.endsWith("legacy")) {
    const left = await Promise.all([turns, watched].map(async (m) => (await actorRows(m.c, { all: true })).filter((r) => r.player === dies.player && r.c === "ZxPopper" && !(r.fl & NOBLOCKMAP)).length));
    line(left.every((n) => n === 0), "the body that broke", [turns, watched].map((m, i) => `${who(m)} has ${left[i]} of it in its world`).join("; "));
    await watch(sc, turns.c);
    const looks = await Promise.all([turns, watched].map(async (m) => ({ m, at: await view(m.c), head: (await drawn(m.c, "IceChunkHead"))[0] })));
    line(looks.every((l) => standsAt(l.at, l.head, null) === "the skull"), "who turns to them and who watched", looks.map((l) => `${who(l.m)} looks from ${l.at.join(" ")}, the head at ${l.head ? [l.head.x, l.head.y, l.head.z].map(Math.round).join(" ") : "none"}`).join("; "));
  }
  return { lines, failed: lines.filter((l) => l.startsWith("FAIL")).length };
}

export const CONFIGS = [
  { name: "level2", players: 2, observers: 1, serverCvars: { ...LEVEL2_SNAP_CVARS } },
  { name: "legacy", players: 2, observers: 1, serverCvars: { ...LEGACY_SERVER_CVARS } },
  { name: "snap3", players: 2, observers: 1, serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 } },
];

runScenarioIfMain(import.meta.url, () => ({ name: "netskullwatch", wad: buildSkullPk3(), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
