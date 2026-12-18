// [Doruk-Aksoy] Decorations whose loop spawns client-side sparks behind A_CheckSightOrRange or A_CheckRange: exit 0 when every client, a late joiner too, holds the sparks of those near a player, the second player's walked-to one included, and none of those in a sealed room past the range, as a 3.3 client's own copy stopped them, and a mirror whose check jumps to a chain that ends leaves no marks as its server copy ends, on snapshot level 3.
//
// usage:  node scenarios/netrangegate.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callSpecial, PCD, SCRIPT } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import { onSnapshots, addPlayerStarts, who, countsByName } from "../src/netacs.mjs";
import { addClient } from "../src/netplay.mjs";
import * as cap from "../src/capture.mjs";

const ROOM = { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };
const WALL = { texturemiddle: "STARTAN2" };
export const DECO = "ZxRangeGate";
export const SPARK = "ZxRangeGateSpark";
export const TICK = "ZxRangeGateTick";
// [Doruk-Aksoy] A far decoration whose check, once activated, jumps to a chain that ends, and the mark its mirror leaves each time it goes on past that check.
export const END = "ZxRangeGateEnd";
export const END_MARK = "ZxRangeGateEndMark";
export const END_TID = 30120;
export const END_SPOT = [2560, 832];
export const END_SCRIPT = 1;
// [Doruk-Aksoy] The checks' range: the near row stands 320 units from the starts, the far room over 1,000 away, the walked-to one 832 from the second start.
export const RANGE = 512;

// [Doruk-Aksoy] Each decoration by its check and room: a check's near copy sparks, its far copy stops, the unchecked far copy shows a far mirror animates at all, the walked-to one sparks only measured from where the second player now is, and the block's check runs where its spawner does.
export const KINDS = [
  { name: "SightNear", check: "A_CheckSightOrRange", far: false, ednum: 30111 },
  { name: "SightFar", check: "A_CheckSightOrRange", far: true, ednum: 30112 },
  { name: "RangeNear", check: "A_CheckRange", far: false, ednum: 30113 },
  { name: "RangeFar", check: "A_CheckRange", far: true, ednum: 30114 },
  { name: "PlainFar", check: null, far: true, ednum: 30115 },
  { name: "RangeBy", check: "A_CheckRange", far: true, by: true, ednum: 30116 },
  { name: "BlockFar", check: "A_CheckRange", far: true, block: true, ednum: 30117 },
];

// [Doruk-Aksoy] The second player's start in the third room, and the decoration it walks north to.
export const WALK_START = [4608, 128];
export const BY_SPOT = [4608, 960];
export const WALK_MS = 2500;

// [Doruk-Aksoy] A loop as DnD's torches have it: the check jumps past the spawner to the lit frame when no player is near.
export function decoration(kind) {
  const call = `${kind.check}(${RANGE}, 2)`;
  const check = !kind.check ? "" : kind.block ? `{ A_SpawnItemEx("${TICK}"); return ${call}; }` : call;
  return `actor ${DECO}${kind.name} ${kind.ednum}
{
  Radius 8
  Height 32
  +NOGRAVITY
  States
  {
  Spawn:
    SMRT A 1
    SMRT A 0 ${check}
    SMRT A 0 A_SpawnItemEx("${SPARK}${kind.name}", 0, 0, 40, 0, 0, 1)
    SMRT A 2 bright
    Goto Spawn+1
  }
}
`;
}

// [Doruk-Aksoy] Still until activated, then a loop whose check ends the server's copy, and a mark that never expires behind it.
export function endDecoration() {
  return `actor ${END_MARK}
{
  +NOBLOCKMAP
  +NOGRAVITY
  +NOINTERACTION
  +CLIENTSIDEONLY
  States
  {
  Spawn:
    TNT1 A -1
    Stop
  }
}

actor ${END} : SwitchableDecoration 30118
{
  Radius 8
  Height 32
  +NOGRAVITY
  States
  {
  Spawn:
    SMRT A -1
    Stop
  Active:
    SMRT A 1
    SMRT A 0 A_CheckRange(${RANGE}, "Gone")
    SMRT A 0 A_SpawnItemEx("${END_MARK}", 0, 0, 40, 0, 0, 1)
    SMRT A 2 bright
    Goto Active
  Gone:
    TNT1 A 0
    Stop
  }
}
`;
}

export const SCRIPTS = [{ number: END_SCRIPT, type: SCRIPT.CLOSED, code: [...callSpecial(SPECIAL.Thing_Activate, [END_TID]), PCD.TERMINATE] }];

export function decorate() {
  const spark = `actor ${SPARK}
{
  RenderStyle Add
  +NOBLOCKMAP
  +NOGRAVITY
  +NOINTERACTION
  +CLIENTSIDEONLY
  States
  {
  Spawn:
    PUFF ABCD 4 bright
    Stop
  }
}
`;
  // [Doruk-Aksoy] What the block spawns beside its check, so a mirror runs the block.
  const tick = `actor ${TICK}\n{\n  +NOBLOCKMAP\n  +NOINTERACTION\n  +CLIENTSIDEONLY\n  States\n  {\n  Spawn:\n    TNT1 A 1\n    Stop\n  }\n}\n`;
  return [spark, tick, endDecoration(), ...KINDS.map((k) => `actor ${SPARK}${k.name} : ${SPARK} {}\n`), ...KINDS.map(decoration)].join("\n");
}

// [Doruk-Aksoy] The players' room with the near row, a sealed room 1,024 units east with the far row, which no player can see or reach, and a third holding the second start and the walked-to decoration.
export function buildMap() {
  const m = new UdmfMap();
  m.room(0, 0, 1024, 1024, ROOM, () => ({ side: WALL }));
  m.room(2048, 0, 3072, 1024, ROOM, () => ({ side: WALL }));
  m.room(4096, 0, 5120, 1024, ROOM, () => ({ side: WALL }));
  m.thing({ x: 512, y: 128, angle: 90, type: 1 });
  addPlayerStarts(m, [WALK_START, [576, 128], [384, 128]]);
  const near = KINDS.filter((k) => !k.far);
  const far = KINDS.filter((k) => k.far && !k.by);
  KINDS.filter((k) => k.by).forEach((k) => m.thing({ x: BY_SPOT[0], y: BY_SPOT[1], angle: 270, type: k.ednum }));
  near.forEach((k, i) => m.thing({ x: 416 + i * 192, y: 448, angle: 270, type: k.ednum }));
  far.forEach((k, i) => m.thing({ x: 2368 + i * 192, y: 512, angle: 270, type: k.ednum }));
  m.thing({ x: END_SPOT[0], y: END_SPOT[1], angle: 270, type: 30118, id: END_TID });
  return m;
}

export function buildRangeGatePk3() {
  return pk3([
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", buildMap(), { behavior: acsScripts(SCRIPTS, [], { enhanced: true }) })) },
    { name: "decorate.txt", data: decorate() },
  ]);
}

// [Doruk-Aksoy] A decoration sparking every 2 tics, each spark living 16, keeps 8 alive; fewer than 3 is one that stopped.
export const MIN_SPARKS = 3;

export const sparksOf = (reply) => countsByName(reply, SPARK, KINDS.map((k) => k.name));
// [Doruk-Aksoy] A world.actors reply's decorations by name, a level-3 client's mirrors among them, which world.thinkers leaves out.
export const decorationsOf = (reply) => countsByName({ thinkers: (reply?.actors || []).map((a) => ({ class: a.c, count: 1 })) }, DECO, KINDS.map((k) => k.name));

// [Doruk-Aksoy] Each decoration a machine lacks, and each whose sparks are wrong: a checked far one no player stands by must hold none, every other at least MIN_SPARKS.
export function gateFaults(decos, sparks) {
  const faults = [];
  for (const k of KINDS) {
    const n = sparks[k.name] || 0;
    const gated = k.far && k.check && !k.by;
    if ((decos[k.name] || 0) < 1) faults.push(`no ${DECO}${k.name}`);
    else if (gated && n > 0) faults.push(`${n} ${SPARK}${k.name} past ${k.check}'s range`);
    else if (!gated && n < MIN_SPARKS) faults.push(`${n} ${SPARK}${k.name}${k.by ? " by the second player" : ""}`);
  }
  return faults;
}

// [Doruk-Aksoy] What a machine holds of the ending decoration after its activation: none of it, and none of the marks a mirror leaves going on past its check.
export function endFaults(actors, marks) {
  const faults = [];
  const left = (actors?.actors || []).filter((a) => a.c === END).length;
  const n = (marks?.thinkers || []).filter((t) => t.class === END_MARK).reduce((sum, t) => sum + t.count, 0);
  if (left > 0) faults.push(`${left} ${END} left`);
  if (n > 0) faults.push(`${n} ${END_MARK} from a mirror going on past its check`);
  return faults;
}

// [Doruk-Aksoy] Whether a player.camera reply stands within RANGE of the walked-to decoration.
export const reachedBy = (cam) => cam != null && Math.hypot(cam.x - BY_SPOT[0], cam.y - BY_SPOT[1]) < RANGE;

// [Doruk-Aksoy] Each client by its player number, which is the order the set joined them in, and the late joiner.
const nameOf = (m, i) => (m.role === "latejoin" ? who(m) : `player ${i + 1}'s client`);

export async function judgeNetplay(set, label) {
  const lines = [];
  let failed = 0;
  const report = (name, faults, pass) => {
    lines.push(faults.length ? `FAIL ${label} ${name}: ${faults.join("; ")}` : `PASS ${label} ${name}: ${pass}`);
    if (faults.length) failed++;
  };
  const sweep = async (phase, members) => {
    for (const [i, m] of members.entries()) {
      const decos = decorationsOf(await m.c.rpc("world.actors", {}));
      const sparks = sparksOf(await m.c.rpc("world.thinkers", { class: SPARK }));
      report(`${nameOf(m, i)} ${phase}`, gateFaults(decos, sparks), `sparks ${KINDS.map((k) => sparks[k.name]).join("/")}`);
    }
  };
  const serverDecos = decorationsOf(await set.server.c.rpc("world.actors", {}));
  report("server", KINDS.filter((k) => serverDecos[k.name] !== 1).map((k) => `the server holds ${serverDecos[k.name]} ${DECO}${k.name}`), "holds every decoration");
  // [Doruk-Aksoy] The second player walks from out of range to the decoration, which other clients measure from its mirror.
  const walker = set.clients[1];
  await cap.exec(walker.c, "+forward", { quietMs: 40 });
  await cap.sleep(WALK_MS);
  await cap.exec(walker.c, "-forward", { quietMs: 40 });
  const cam = await walker.c.rpc("player.camera", {}).catch(() => null);
  report("second player", reachedBy(cam) ? [] : [`stands at ${cam?.x},${cam?.y}, not within ${RANGE} of ${BY_SPOT}`], `walked to ${Math.round(cam?.x)},${Math.round(cam?.y)}`);
  await cap.waitTics(set.server.c, 70);
  await sweep("in play", set.clients);
  // [Doruk-Aksoy] A late joiner makes every mirror at once, mid-loop.
  const late = await addClient(set, { role: "latejoin" });
  await cap.waitTics(late.c, 70);
  await sweep("after joining", [late]);
  // [Doruk-Aksoy] Every machine holds the ending decoration before the server activates it.
  // [Doruk-Aksoy] The set's clients, which addClient joined the late one to.
  const members = set.clients.includes(late) ? set.clients : [...set.clients, late];
  for (const [i, m] of members.entries()) {
    const held = ((await m.c.rpc("world.actors", {}))?.actors || []).some((a) => a.c === END);
    report(`${nameOf(m, i)} before the end`, held ? [] : [`no ${END}`], `holds ${END}`);
  }
  await cap.exec(set.server.c, `puke ${END_SCRIPT}`);
  await cap.waitTics(set.server.c, 70);
  for (const [i, m] of [{ c: set.server.c, role: "server" }, ...members].entries()) {
    const name = m.role === "server" ? "server" : nameOf(m, i - 1);
    const faults = endFaults(await m.c.rpc("world.actors", {}), await m.c.rpc("world.thinkers", { class: END_MARK }));
    report(`${name} after the end`, faults, `no ${END} and no ${END_MARK}`);
  }
  return { lines, failed };
}

export const CONFIGS = onSnapshots([
  { name: "snap3", players: 2, observers: 0, serverCvars: { fua_snap_nolegacy: 3 } },
  { name: "snap3ping100", players: 2, observers: 0, lag: "100,100", serverCvars: { fua_snap_nolegacy: 3 } },
]);

runScenarioIfMain(import.meta.url, () => ({ name: "netrangegate", wad: buildRangeGatePk3(), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
