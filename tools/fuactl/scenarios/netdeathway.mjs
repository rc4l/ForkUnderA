// [Doruk-Aksoy] Deaths that jump in their first tic and last: exit 0 when each client shows a marker for every state the server's Death went through, before a jump and after it, once and in order, and one that joins later shows none.
//
// usage:  node scenarios/netdeathway.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, SCRIPT } from "../src/acs.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { addPlayerStarts, actorRows, who, result } from "../src/netacs.mjs";
import { SNAP_SERVER_CVARS, addClient } from "../src/netplay.mjs";
import { LETTERS, MARK, SAID, SPOTS, SCRIPT_NUMBER, READ_TICS, PLAYER_Y, className, deathText, lasting,
  killCode, lettersAt, serverFaults, clientFaults, waysText } from "./netgoneturns.mjs";

// [Doruk-Aksoy] A run of client effects in one tic, of an actor that lasts a tic.
const PUFF = "ZxWayPuff", PUFFS = "PUFFS";
export const PUFF_LINE = `    TNT1 ${"A".repeat(20)} 0 A_SpawnItemEx("${PUFF}", 0, 0, 0, 0, 0, 0, 0, `
  + "SXF_NOCHECKPOSITION | SXF_CLIENTSIDE)\n";
export const PUFF_LINES = 5;

// [MGOOOOOO] A ring: an effect a quarter turn after another, each beside one of the server's own that shows its place, and one more turn past the last.
export const RAY = "ZxWayRay", RAY_SAID = "ZxWaySaidRay", RAYS = 4, RAY_OUT = 24, RAY_SLACK = 2;
const RING = "RING";
export const RING_LINES = Array.from({ length: RAYS }, () => [[RAY_SAID, "SXF_NOCHECKPOSITION"], [RAY, "SXF_NOCHECKPOSITION | SXF_CLIENTSIDE"]]
  .map(([cls, flags]) => `    TNT1 A 0 A_SpawnItemEx("${cls}", ${RAY_OUT}, 0, 0, 0, 0, 0, 0, ${flags})\n`).join("") + "    TNT1 A 0 A_SetAngle(angle + 90)\n").join("");

// [Doruk-Aksoy] A Stop is a rest of 35 tics first, or for good with `rests`, and `held` puts a rest of 35 on the jump's own frame.
export const CASES = [
  { name: "jump", missile: true, death: ["A", "A_Jump(256, \"Go\")", "B", "Stop", "Go:", "C",
    "Stop"], ways: ["AC"] },
  // [Doruk-Aksoy] A shared routine's shape, its jump back on a timed frame, and a crater left.
  { name: "held", missile: true, rests: true, death: ["A", "HOLD A_Jump(256, \"Go\")", "B", "Stop",
    "Go:", "C", "Stop"], ways: ["AC"] },
  { name: "ways", missile: true, death: ["A", "A_Jump(256, \"Go\", \"Far\")", "Stop", "Go:", "B",
    "Stop", "Far:", "C", "Stop"], ways: ["AB", "AC"], needs: "AB" },
  // [Doruk-Aksoy] A chance in the last branch, whose turn the record leaves at not taken.
  { name: "after", missile: true, death: ["A", "A_Jump(256, \"Go\")", "Stop", "Go:", "B",
    "A_Jump(128, \"Far\")", "C", "Stop", "Far:", "Nothing", "Stop"], ways: ["AB", "ABC"],
    needs: "ABC" },
  // [Doruk-Aksoy] As many effects ahead of the jump as a mod's big explosion makes.
  { name: "long", missile: true, death: ["A", PUFFS, "B", "A_Jump(256, \"Go\")", "Stop", "Go:", "C",
    "Stop"], ways: ["ABC"] },
  // [Doruk-Aksoy] No jump, whose one branch tells it all as before.
  { name: "plain", missile: true, death: ["A", "B", "Stop"], ways: ["AB"] },
  // [Doruk-Aksoy] Killed from outside its tick, by a jump no mirror makes itself, a decoration and a monster that leaves its corpse.
  { name: "if", death: ["A", "A_JumpIf(health <= 0, \"Go\")", "B", "Stop", "Go:", "C", "Stop"],
    ways: ["AC"] },
  { name: "corpse", monster: true, rests: true, death: ["A", "A_Jump(256, \"Go\")", "B", "Stop",
    "Go:", "C", "Stop"], ways: ["AC"] },
  // [MGOOOOOO] Effects sent a way each by the turns between them, ahead of a jump whose branch turns too.
  { name: "ring", death: ["A", RING, "A_Jump(256, \"Go\")", "B", "Stop", "Go:", "A_SetAngle(angle + 45)", "C", "Stop"], ways: ["AC"] },
];
export const HOLD = "HOLD ";

export const actorText = (c) => `Actor ${className(c)}
{
${c.missile ? "  PROJECTILE\n" : "  +SOLID\n  +SHOOTABLE\n  +NOBLOOD\n  Health 10\n"}${c.monster ? "  MONSTER\n" : ""}  Radius 8
  Height 8
  States
  {
  Spawn:
    BAL1 A 5
    Loop
  Death:
${deathText(c.death, `    TNT1 A ${c.rests ? -1 : 35}\n    Stop\n`)
    .replaceAll(` 0 ${HOLD}`, " 35 ")
    .replace(`    TNT1 A 0 ${PUFFS}\n`, PUFF_LINE.repeat(PUFF_LINES))
    .replace(`    TNT1 A 0 ${RING}\n`, RING_LINES)}  }
}
`;
export const DECORATE = CASES.map(actorText).join("\n")
  + LETTERS.map((l) => lasting(MARK + l, true) + lasting(SAID + l, false)).join("")
  + lasting(PUFF, true).replace("3000", "1") + lasting(RAY, true) + lasting(RAY_SAID, false);

export function buildDeathWayPk3() {
  const m = new UdmfMap();
  m.room(0, 0, 1920, 2048, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8",
    textureceiling: "CEIL3_5", lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 960, y: PLAYER_Y, angle: 90, type: 1 });
  addPlayerStarts(m, [832, 1088, 1216].map((x) => [x, PLAYER_Y]));
  const scripts = [{ number: SCRIPT_NUMBER, type: SCRIPT.CLOSED, code: killCode(CASES) }];
  return pk3([{ name: "maps/MAP01.wad",
    data: wad(mapLumps("MAP01", m, { behavior: acsScripts(scripts, CASES.map(className)) })) },
  { name: "decorate.txt", data: DECORATE }]);
}

// [Doruk-Aksoy] How many markers a client made before one of an earlier letter at the same spot, the rows being in the order they were made.
export function outOfOrder(rows) {
  const last = new Map();
  let n = 0;
  for (const r of (rows || []).filter((q) => String(q.c).startsWith(MARK))) {
    const key = `${Math.round(r.x)} ${Math.round(r.y)}`, letter = r.c.slice(MARK.length);
    if (letter < (last.get(key) ?? "")) n++;
    last.set(key, letter);
  }
  return n;
}

// [MGOOOOOO] A client's faults over the rings: the server's rays that have none of its own on them, and how many it made in all.
export function ringFaults(rows, said) {
  const of = (list, cls) => (list || []).filter((r) => r.c === cls), mine = of(rows, RAY), theirs = of(said, RAY_SAID);
  const bare = theirs.filter((s) => !mine.some((r) => Math.hypot(r.x - s.x, r.y - s.y) <= RAY_SLACK)).length;
  return bare || mine.length !== theirs.length ? [`${bare} of the ${theirs.length} rays of the rings point another way, with ${mine.length} made`] : [];
}

export async function judgeNetplay(set, label) {
  const sc = set.server.c;
  await cap.exec(sc, `puke ${SCRIPT_NUMBER}`, { quietMs: 100 });
  await cap.waitTics(sc, READ_TICS);
  const rows = await actorRows(sc, { all: true }), said = lettersAt(rows, SAID, CASES);
  const faults = serverFaults(rows, CASES).map((f) => `${who(set.server)}: ${f}`), rays = rows.filter((r) => r.c === RAY_SAID).length;
  if (rays !== RAYS * SPOTS) faults.push(`${who(set.server)}: ${rays} rays stand, not ${RAYS * SPOTS}, so the fixture is invalid`);
  const seen = await Promise.all(set.clients.map((m) => actorRows(m.c, { all: true })));
  for (const [i, m] of set.clients.entries()) {
    faults.push(...clientFaults(seen[i], said, CASES).map((f) => `${who(m)}: ${f}`));
    faults.push(...ringFaults(seen[i], rows).map((f) => `${who(m)}: ${f}`));
    const odd = outOfOrder(seen[i]);
    if (odd) faults.push(`${who(m)}: ${odd} markers were made out of order`);
  }
  const late = await addClient(set, { role: "latejoin" });
  await cap.waitTics(sc, 70);
  const old = (await actorRows(late.c, { all: true })).filter((r) => String(r.c).startsWith(MARK) || r.c === RAY);
  if (old.length) faults.push(`${who(late)}: ${old.length} markers of Deaths from before it came`);
  const r = result(label, faults, "each client's markers follow the way each Death went");
  return { ...r, line: `${r.line}; the server's: ${waysText(said, CASES)}` };
}

const level3 = { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 };
export const CONFIGS = [
  { name: "snap3", players: 1, observers: 1, serverCvars: level3 },
  { name: "snap3ping100loss", players: 1, observers: 1, lag: "100", loss: "5",
    serverCvars: level3 },
  // [MGOOOOOO] Each Death's first copy lost, and with it the angle its actor turned to.
  { name: "snap3ping100deathloss", players: 1, observers: 1, lag: "100",
    serverCvars: { ...level3, fua_snap_debug_deathloss: 1 } },
];

runScenarioIfMain(import.meta.url, () => ({ name: "netdeathway", wad: buildDeathWayPk3(),
  maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
