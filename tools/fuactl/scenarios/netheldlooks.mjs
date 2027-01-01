// [MGOOOOOO] What clients show and make of actors a script holds (fua_HoldActor): the pose of one in a state that keeps its picture, a later pose after that, one a script moves on while it is posed, and the effects of ones held in their first tics, let go in their last ones or removed while held: exit 0 when each client has the server's picture in each hold and after it, and each effect once.
// [MGOOOOOO] And of pictures taken over from another frame: an afterimage's, and copies onto ones that go round, in states that keep what they find or in their class's own sprite, which a copy outlasts till a state shows another; one copied twice onto a thing at rest and posed over that; and the place of the last effect of one that rose while held, and none of an item picked up then.
// [MGOOOOOO] And of ones let go near the end of their state, whose next keeps the picture it finds or makes a copy of it, and what a client that joins last, in the middle of a hold, shows of the ones that rest in an earlier state's or in a copy; and all of it on the next map and back in the first one.
//
// usage:  node scenarios/netheldlooks.mjs [port] [--config snap3|snap3cuts]
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, ACSF, callFunc, callSpecial, PCD, SCRIPT } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { MARINE, MARINE_ED, PCD_SETMARINESPRITE, SOURCE } from "./netmarinesprite.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { addPlayerStarts, actorRows, changeMap, who } from "../src/netacs.mjs";
import { SNAP_SERVER_CVARS, addClient } from "../src/netplay.mjs";

const HOLD_ACTOR = 24223, KEPT_ED = 14340, KEPT = 10, SLIDE = 11, REST = 12, GIVER = 13, PLAYER = 14, NAMED = 20, MARINE_TID = 21, FIX = 65536;
// [MGOOOOOO] How long one is held, how many of each sort are, and how far apart, a few tics between them so a lost snapshot falls on any of their first ones.
export const HELD = 70, MANY = 16, GAP = 48, EVERY = 3;
export const SORTS = [{ name: "Early", tid: 100, y: 640 }, { name: "Eager", tid: 200, y: 768 }, { name: "Gone", tid: 300, y: 896 }, { name: "Out", tid: 400, y: 544 }, { name: "Cut", tid: 500, y: 352 }];
// [MGOOOOOO] The rows of ones that rise, each let go a tic after the last, so the snapshots a cut takes fall on every tic about the end of a hold.
export const ROWS = 8, RISES = Array.from({ length: ROWS }, (_, k) => ({ name: "Rise", tid: 700 + k * MANY, y: 560 + k * GAP }));
// [MGOOOOOO] The tics to the last frames of ones made a tic apart, so those held to their removal stand on both sides of the 35 within which a server tells an end, and how long into its hold that comes.
export const LEFT = 42, REMOVED = 60;
// [MGOOOOOO] How many of each kind go round, a few tics apart so a copy finds each in either state, how long before the copy, and how long after the last one's they are looked at, before a client is told their state for its age (70).
export const WALKERS = 8, ROUND = 10, COPIED = 40, LOOKED = 16;
const mark = (name) => `A_SpawnItemEx("ZxHeldMark${name}", 0, 0, 0, 0, 0, 0, 0, SXF_NOCHECKPOSITION | SXF_CLIENTSIDE)`;
const thing = (name, states, ed = "", props = "") => `Actor ${name} ${ed}\n{\n  Radius 8\n  Height 16\n${props}  States\n  {\n${states}  }\n}\n`;
export const DECORATE = [
  thing("ZxHeldKept", '  Spawn:\n    POSS A 10\n    "####" B -1\n    Stop\n  Pain:\n    TROO H 8\n    Stop\n  Go:\n    POSS C -1\n    Stop\n', KEPT_ED, "  Health 100\n"),
  thing("ZxHeldSlide", '  Spawn:\n    POSS A 10\n    "####" B -1\n    Stop\n  Pain:\n    TROO H 8\n    Stop\n  Slide:\n    BOSS C 0\n    "####" D -1\n    Stop\n', KEPT_ED + 1, "  Health 100\n"),
  thing("ZxHeldMaker", '  Spawn:\n    BAL1 B 1\n    BAL1 B 1 A_SpawnItemEx("ZxHeldStill", -48, 0, 0, 0, 0, 0, 0, SXF_NOCHECKPOSITION | SXF_TRANSFERSPRITEFRAME)\n    BAL1 B -1 A_SpawnItemEx("ZxHeldImage", 48, 0, 0, 0, 0, 0, 0, SXF_NOCHECKPOSITION | SXF_TRANSFERSPRITEFRAME)\n    Stop\n', KEPT_ED + 2),
  thing("ZxHeldImage", '  Spawn:\n    "####" A 10\n    "####" C -1\n    Stop\n', "", "  +NOINTERACTION\n"),
  thing("ZxHeldStill", '  Spawn:\n    "####" A -1\n    Stop\n', "", "  +NOINTERACTION\n"),
  thing("ZxHeldPlain", `  Spawn:\n    POSS A 1\n    POSS A 1 A_SpawnItemEx("ZxHeldCopier", 0, 0, 0, 0, 0, 0, 0, SXF_NOCHECKPOSITION | SXF_SETMASTER)\n  Idle:\n    POSS A ${ROUND}\n    POSS B ${ROUND}\n    Goto Idle\n  Pain:\n    TROO H 8\n    Goto Idle\n`),
  thing("ZxHeldWalker", `  Spawn:\n    POSS A 1\n    POSS A 1 A_SpawnItemEx("ZxHeldCopier", 0, 0, 0, 0, 0, 0, 0, SXF_NOCHECKPOSITION | SXF_SETMASTER)\n  Idle:\n    "####" A ${ROUND}\n    "####" B ${ROUND}\n    Goto Idle\n  Pain:\n    TROO H 8\n    Goto Idle\n`),
  thing("ZxHeldCopier", `  Spawn:\n    PLAY D ${COPIED}\n    PLAY D 1 A_CopySpriteFrame(AAPTR_DEFAULT, AAPTR_MASTER)\n    Stop\n`, "", "  +NOINTERACTION\n"),
  // [MGOOOOOO] One at rest whose child copies its picture onto it as told, first in another frame than its own.
  thing("ZxHeldRest", `  Spawn:\n    POSS A 1\n    POSS A 1 A_SpawnItemEx("ZxHeldGiver", 0, 0, 0, 0, 0, 0, 0, SXF_NOCHECKPOSITION | SXF_SETMASTER, 0, ${GIVER})\n    POSS A -1\n    Stop\n  Go:\n    "####" C -1\n    Stop\n  Slide:\n    POSS D 10\n    "####" "#" -1\n    Stop\n  Pain:\n    TROO H 8\n    Stop\n`, KEPT_ED + 3, "  Health 100\n"),
  thing("ZxHeldGiver", '  Spawn:\n    PLAY D -1\n    Stop\n  Go:\n    PLAY D 1 A_CopySpriteFrame(AAPTR_DEFAULT, AAPTR_MASTER)\n    Goto Spawn\n  Slide:\n    PLAY A 1 A_CopySpriteFrame(AAPTR_DEFAULT, AAPTR_MASTER)\n    Goto Spawn\n', "", "  +NOINTERACTION\n"),
  // [MGOOOOOO] One that rests in a state of its own sprite and the frame it finds.
  thing("ZxHeldNamed", '  Spawn:\n    POSS A 10\n    POSS "#" -1\n    Stop\n  Pain:\n    TROO H 8\n    Stop\n', KEPT_ED + 5, "  Health 100\n"),
  // [MGOOOOOO] One that stands in the frame it last walked in, from one such state into the next, and one copied onto that goes on into such a state.
  thing("ZxHeldStands", '  Spawn:\n    POSS ABC 4\n  Idle:\n    TROO "##" 45\n    Loop\n', KEPT_ED + 6),
  thing("ZxHeldInto", `  Spawn:\n    POSS A 1\n    POSS A 1 A_SpawnItemEx("ZxHeldCopier", 0, 0, 0, 0, 0, 0, 0, SXF_NOCHECKPOSITION | SXF_SETMASTER)\n    POSS A ${COPIED + 10}\n    TROO "#" -1\n    Stop\n`, KEPT_ED + 7),
  // [MGOOOOOO] And ones there in the very frame such a state is written with: one that walked in with it, which none joining would find, and one copied onto after it walked in with another.
  thing("ZxHeldFirst", '  Spawn:\n    POSS C 1\n    POSS A 4\n    TROO "#" -1\n    Stop\n', KEPT_ED + 8),
  thing("ZxHeldGiven", '  Spawn:\n    POSS D 1\n    POSS D 1 A_SpawnItemEx("ZxHeldGives", 0, 0, 0, 0, 0, 0, 0, SXF_NOCHECKPOSITION | SXF_SETMASTER)\n    TROO "#" -1\n    Stop\n', KEPT_ED + 9),
  thing("ZxHeldGives", "  Spawn:\n    TROO A 10\n    TROO A 1 A_CopySpriteFrame(AAPTR_DEFAULT, AAPTR_MASTER)\n    Stop\n", "", "  +NOINTERACTION\n"),
  // [MGOOOOOO] One that was never copied onto and rests in the picture of the state before.
  thing("ZxHeldOwn", '  Spawn:\n    POSS A 1\n    TROO A 5\n    "####" B -1\n    Stop\n', KEPT_ED + 4),
  // [MGOOOOOO] Ones that go on into a state that keeps its picture, let go before that from a pose, in another frame than their own or in the same.
  ...["", "Same"].map((as) => thing(`ZxHeldSlip${as}`, `  Spawn:\n    POSS A ${LEFT}\n    "####" B -1\n    Stop\n  Pain:\n    TROO ${as ? "A" : "H"} 8\n    Stop\n`, "", "  Health 100\n")),
  // [MGOOOOOO] One that rises a unit a tic, held or not, and marks where it ended on the server too.
  thing("ZxHeldRise", `  Spawn:\n    BAL1 A 1 NoDelay A_ChangeVelocity(0, 0, 1)\n    BAL1 A ${LEFT - 1}\n    BAL1 B 0 A_SpawnItemEx("ZxHeldTrail", 0, 0, 0, 0, 0, 0, 0, SXF_NOCHECKPOSITION | SXF_TRANSFERSPRITEFRAME | SXF_CLIENTSIDE)\n    TNT1 A 0 A_SpawnItemEx("ZxHeldRef", 0, 0, 0, 0, 0, 0, 0, SXF_NOCHECKPOSITION)\n    TNT1 A 0 ${mark("Rise")}\n    Stop\n  Pain:\n    TROO H 8\n    Stop\n`, "", "  Health 100\n  +NOGRAVITY\n"),
  thing("ZxHeldTrail", '  Spawn:\n    "####" "#" 6000\n    Stop\n', "", "  +CLIENTSIDEONLY\n  +NOINTERACTION\n"),
  thing("ZxHeldRef", "  Spawn:\n    TNT1 A 6000\n    Stop\n", "", "  +NOINTERACTION\n"),
  thing("ZxHeldItem : CustomInventory", `  Spawn:\n    BON1 A ${LEFT}\n    TNT1 A 0 ${mark("Item")}\n    Stop\n  Pickup:\n    TNT1 A 0 A_SpawnItemEx("ZxHeldTook", 0, 0, 0, 0, 0, 0, 0, SXF_NOCHECKPOSITION)\n    Stop\n`, "", "  Inventory.MaxAmount 1\n"),
  thing("ZxHeldTook", "  Spawn:\n    TNT1 A 6000\n    Stop\n", "", "  +NOINTERACTION\n"),
  ...["Gone", "Out", "Cut"].map((name) => thing(`ZxHeld${name}`, `  Spawn:\n    BAL1 A ${LEFT}\n    TNT1 A 0 ${mark(name)}\n    Stop\n`, "", "  Health 100\n")),
  thing("ZxHeldEarly", `  Spawn:\n    TNT1 A 0\n    BAL1 A 2 ${mark("Early")}\n    BAL1 B -1\n    Stop\n`, "", "  Health 100\n"),
  thing("ZxHeldEager", `  Spawn:\n    BAL1 A 5 NoDelay ${mark("Eager")}\n    BAL1 B -1\n    Stop\n`, "", "  Health 100\n"),
  ...[...SORTS, RISES[0], { name: "Item" }].map(({ name }) => thing(`ZxHeldMark${name}`, "  Spawn:\n    TNT1 A 6000\n    Stop\n", "", "  +CLIENTSIDEONLY\n  +NOINTERACTION\n")),
].join("");

const STRINGS = ["Pain", "Go", "ZxHeldEarly", "ZxHeldEager", "Slide", "ZxHeldWalker", "ZxHeldGone", "ZxHeldOut", "ZxHeldCut", "ZxHeldPlain", "ZxHeldRise", "ZxHeldItem", "ZxHeldSlip", "ZxHeldSlipSame", SOURCE, "ZombieMan"];
const hold = (tid, ...pose) => [...callFunc(HOLD_ACTOR, [tid, HELD, ...pose]), PCD.DROP];
const placed = (cls, x, y, tid) => [...callFunc(ACSF.SpawnForced, [cls, x * FIX, y * FIX, 0, tid, 0]), PCD.DROP];
const xOf = (i) => 96 + GAP * i;
const PLAIN = 600, SLIP = 1000, SAME = 2000;
export const RUN = { kept: 2, later: 3, early: 4, eager: 5, slide: 6, walkers: 7, gone: 8, out: 9, cut: 10, pain: 11, first: 12, second: 13, posed: 14, rise: 15, item: 16, long: 17, over: 18, free: 19, odd: 28, on: 29, stand: 30, dress: 31, row: 20 };

// [MGOOOOOO] A hub, whose first map is as it was left.
const MAPINFO = `cluster 1\n{\n  hub\n}\n${["MAP01", "MAP02"].map((name) => `map ${name} "${name}"\n{\n  cluster = 1\n  nointermission\n}\n`).join("")}`;

export function buildHeldPk3() {
  const m = new UdmfMap();
  m.room(0, 0, 1024, 1024, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 512, y: 128, angle: 90, type: 1 });
  addPlayerStarts(m, [[640, 128], [768, 128]]);
  m.thing({ x: 512, y: 448, angle: 270, type: KEPT_ED, id: KEPT });
  m.thing({ x: 640, y: 448, angle: 270, type: KEPT_ED + 1, id: SLIDE });
  m.thing({ x: 384, y: 448, angle: 270, type: KEPT_ED + 2 });
  m.thing({ x: 768, y: 448, angle: 270, type: KEPT_ED + 3, id: REST });
  m.thing({ x: 256, y: 448, angle: 270, type: KEPT_ED + 4 });
  m.thing({ x: 128, y: 448, angle: 270, type: KEPT_ED + 5, id: NAMED });
  m.thing({ x: 960, y: 448, angle: 270, type: KEPT_ED + 6 });
  m.thing({ x: 64, y: 448, angle: 270, type: KEPT_ED + 7 });
  m.thing({ x: 960, y: 400, angle: 270, type: KEPT_ED + 8 });
  m.thing({ x: 64, y: 400, angle: 270, type: KEPT_ED + 9 });
  m.thing({ x: 896, y: 448, angle: 270, type: MARINE_ED, id: MARINE_TID, dormant: true });
  const each = (one) => Array.from({ length: MANY }, (_, i) => one(i)).flat();
  // [MGOOOOOO] Ones made a tic apart, one of each kind, and held at once, `wait` tics after the last.
  const stair = (kinds, wait, ...pose) => [...each((i) => [...kinds.flatMap(([cls, { y, tid }]) => placed(cls, xOf(i), y, tid + i)), PCD.DELAYDIRECT, 1]), PCD.DELAYDIRECT, wait, ...each((i) => kinds.flatMap(([, { tid }]) => hold(tid + i, ...pose)))];
  const removed = ({ tid }) => [PCD.DELAYDIRECT, REMOVED, ...each((i) => callSpecial(SPECIAL.Thing_Remove, [tid + i]))];
  const sets = (tid, state) => [PCD.PUSHNUMBER, tid, PCD.PUSHNUMBER, state, PCD.PUSHNUMBER, 1, PCD.SETACTORSTATE, PCD.DROP];
  const scripts = [
    { number: RUN.kept, type: SCRIPT.CLOSED, code: [...hold(KEPT, 0), PCD.TERMINATE] },
    { number: RUN.later, type: SCRIPT.CLOSED, code: [PCD.PUSHNUMBER, KEPT, PCD.PUSHNUMBER, 1, PCD.PUSHNUMBER, 1, PCD.SETACTORSTATE, PCD.DROP, PCD.DELAYDIRECT, 10, ...hold(KEPT, 0), PCD.TERMINATE] },
    // [MGOOOOOO] Held on its second tic, past its effect but still in that frame.
    { number: RUN.early, type: SCRIPT.CLOSED, code: [...each((i) => [...placed(2, xOf(i), SORTS[0].y, SORTS[0].tid + i), PCD.DELAYDIRECT, 1, ...hold(SORTS[0].tid + i), PCD.DELAYDIRECT, EVERY - 1]), PCD.TERMINATE] },
    // [MGOOOOOO] And before its first, whose effect the server makes as it is let go and a client as the hold begins.
    { number: RUN.eager, type: SCRIPT.CLOSED, code: [...each((i) => [...placed(3, xOf(i), SORTS[1].y, SORTS[1].tid + i), ...hold(SORTS[1].tid + i)]), PCD.TERMINATE] },
    { number: RUN.slide, type: SCRIPT.CLOSED, code: [...hold(SLIDE, 0), PCD.DELAYDIRECT, 10, PCD.PUSHNUMBER, SLIDE, PCD.PUSHNUMBER, 4, PCD.PUSHNUMBER, 1, PCD.SETACTORSTATE, PCD.DROP, PCD.TERMINATE] },
    { number: RUN.walkers, type: SCRIPT.CLOSED, code: [...Array.from({ length: WALKERS }, (_, i) => [...placed(5, xOf(i), 256, PLAIN), ...placed(9, xOf(i), 192, PLAIN), PCD.DELAYDIRECT, EVERY]).flat(), PCD.TERMINATE] },
    { number: RUN.gone, type: SCRIPT.CLOSED, code: [...stair([[6, SORTS[2]]], 1), ...removed(SORTS[2]), PCD.TERMINATE] },
    // [MGOOOOOO] Held with 1 tic to their end and more, one more in each.
    { number: RUN.out, type: SCRIPT.CLOSED, code: [...stair([[7, SORTS[3]]], LEFT - MANY), PCD.TERMINATE] },
    { number: RUN.cut, type: SCRIPT.CLOSED, code: [...stair([[8, SORTS[4]]], LEFT - MANY - 2), ...removed(SORTS[4]), PCD.TERMINATE] },
    { number: RUN.pain, type: SCRIPT.CLOSED, code: [...sets(PLAIN, 0), PCD.TERMINATE] },
    { number: RUN.first, type: SCRIPT.CLOSED, code: [...sets(GIVER, 1), PCD.TERMINATE] },
    { number: RUN.second, type: SCRIPT.CLOSED, code: [...sets(GIVER, 4), PCD.TERMINATE] },
    { number: RUN.posed, type: SCRIPT.CLOSED, code: [...hold(REST, 0), PCD.TERMINATE] },
    { number: RUN.rise, type: SCRIPT.CLOSED, code: [...RISES.flatMap((_, k) => [...callSpecial(SPECIAL.ACS_Execute, [RUN.row + k]), PCD.DELAYDIRECT, 1]), PCD.TERMINATE] },
    { number: RUN.long, type: SCRIPT.CLOSED, code: [...callFunc(HOLD_ACTOR, [REST, 35 * 60]), PCD.DROP, PCD.TERMINATE] },
    // [MGOOOOOO] Copied onto in the middle of its hold.
    { number: RUN.over, type: SCRIPT.CLOSED, code: [...hold(REST), PCD.DELAYDIRECT, 20, ...sets(GIVER, 1), PCD.TERMINATE] },
    // [MGOOOOOO] The pose of one whose state keeps its frame, and of a scripted marine that wears an imp's sprite.
    { number: RUN.odd, type: SCRIPT.CLOSED, code: [PCD.PUSHNUMBER, MARINE_TID, PCD.PUSHNUMBER, STRINGS.indexOf(SOURCE), PCD_SETMARINESPRITE, PCD.DELAYDIRECT, 10, ...hold(NAMED, 0), ...hold(MARINE_TID, 0), PCD.TERMINATE] },
    { number: RUN.on, type: SCRIPT.CLOSED, code: [...sets(REST, 1), PCD.TERMINATE] },
    { number: RUN.stand, type: SCRIPT.CLOSED, code: [...sets(REST, 4), PCD.TERMINATE] },
    // [MGOOOOOO] The marine given another sprite in the middle of its pose.
    { number: RUN.dress, type: SCRIPT.CLOSED, code: [...hold(MARINE_TID, 0), PCD.DELAYDIRECT, 10, PCD.PUSHNUMBER, MARINE_TID, PCD.PUSHNUMBER, STRINGS.indexOf("ZombieMan"), PCD_SETMARINESPRITE, PCD.TERMINATE] },
    { number: RUN.free, type: SCRIPT.CLOSED, code: [...callFunc(HOLD_ACTOR, [REST, 0]), PCD.DROP, PCD.TERMINATE] },
    ...RISES.map((row, k) => ({ number: RUN.row + k, type: SCRIPT.CLOSED, code: [...stair([[10, row], [12, { y: row.y, tid: row.tid + SLIP }], [13, { y: row.y, tid: row.tid + SAME }]], LEFT - MANY, 0), PCD.TERMINATE] })),
    // [MGOOOOOO] Held with half its tics left, and the player pushed over it while it is.
    { number: RUN.item, type: SCRIPT.CLOSED, code: [...callFunc(ACSF.SetActivatorToPlayer, [0]), PCD.DROP, ...callSpecial(SPECIAL.Thing_ChangeTID, [0, PLAYER]), ...placed(11, 512, 192, PLAYER + 1), PCD.DELAYDIRECT, LEFT / 2, ...hold(PLAYER + 1), PCD.DELAYDIRECT, LEFT, ...callFunc(ACSF.SetActorVelocity, [PLAYER, 0, 12 * FIX, 0, 0, 0]), PCD.DROP, PCD.TERMINATE] },
  ];
  const map = (name) => ({ name: `maps/${name}.wad`, data: wad(mapLumps(name, m, { behavior: acsScripts(scripts, STRINGS) })) });
  return pk3([map("MAP01"), map("MAP02"), { name: "mapinfo.txt", data: MAPINFO }, { name: "decorate.txt", data: DECORATE }]);
}

// [MGOOOOOO] How many effects a client has of each actor of a sort, by where they stand.
export function marksOf(rows, { name, y }) {
  const counts = Array(MANY).fill(0);
  for (const r of rows) if (r.c === `ZxHeldMark${name}` && Math.abs(r.y - y) < 1) counts[Math.round((r.x - xOf(0)) / GAP)]++;
  return counts;
}

export async function judgeNetplay(set, label) {
  const sc = set.server.c, lines = [];
  const say = (ok, text) => lines.push(`${ok ? "PASS" : "FAIL"} ${label} ${text}`);
  const puke = (n) => cap.exec(sc, `puke ${n}`, { quietMs: 0 });
  const rowsOf = (m) => actorRows(m.c, { all: true, mirrors: true });
  const shows = async (what, want, cls = "ZxHeldKept", on = set.clients) => {
    const picture = (rows) => rows.filter((r) => r.c === cls).sort((a, b) => (b.mirror || 0) - (a.mirror || 0))[0]?.sprite;
    const theirs = picture(await actorRows(sc, { all: true }));
    say(theirs === want, `${what}: the server shows ${theirs}, ${want} expected`);
    for (const m of on) { const ours = picture(await rowsOf(m)); say(ours === theirs, `${what}: ${who(m)} shows ${ours}, the server ${theirs}`); }
  };
  const stands = () => shows("one that stands in the frame it walked in", "TROOC", "ZxHeldStands");
  await cap.waitTics(sc, 70);
  await shows("one in a state that keeps its picture", "POSSB");
  await shows("an afterimage that began as another frame", "BAL1C", "ZxHeldImage");
  await shows("one that stays in the frame it was given", "BAL1B", "ZxHeldStill");
  await shows("one copied onto that went on into its own sprite", "TROOD", "ZxHeldInto");
  await shows("one that walked in with the frame its state is written with", "TROOA", "ZxHeldFirst");
  await shows("one given that frame there", "TROOA", "ZxHeldGiven");
  await stands();
  await puke(RUN.first);
  await cap.waitTics(sc, 12);
  await stands();
  await shows("a copy in another frame than the state's", "PLAYD", "ZxHeldRest");
  await puke(RUN.second);
  await cap.waitTics(sc, 12);
  await shows("another in the state's own", "PLAYA", "ZxHeldRest");
  await puke(RUN.posed);
  await puke(RUN.kept);
  await cap.waitTics(sc, 30);
  await shows("held there in a pose", "TROOH");
  await stands();
  await shows("held in a pose over a copy", "TROOH", "ZxHeldRest");
  await cap.waitTics(sc, HELD);
  await shows("let go again", "POSSB");
  await shows("let go again under the copy", "PLAYA", "ZxHeldRest");
  await puke(RUN.later);
  await cap.waitTics(sc, 40);
  await shows("held in a pose in a later state", "TROOH");
  await stands();
  await cap.waitTics(sc, HELD);
  await shows("let go in that one", "POSSC");
  await puke(RUN.slide);
  await cap.waitTics(sc, 40);
  await shows("moved on by a script in its pose", "BOSSD", "ZxHeldSlide");
  await stands();
  await cap.waitTics(sc, HELD);
  await shows("let go after that", "BOSSD", "ZxHeldSlide");
  await puke(RUN.odd);
  await cap.waitTics(sc, 40);
  await shows("held in a pose in a state that keeps its frame", "TROOH", "ZxHeldNamed");
  await shows("a scripted marine held in a pose in an imp's sprite", "TROOG", MARINE);
  await cap.waitTics(sc, HELD);
  await shows("let go in that state", "POSSA", "ZxHeldNamed");
  await shows("the marine let go", "TROOA", MARINE);
  await puke(RUN.dress);
  await cap.waitTics(sc, 40);
  await shows("the marine given another sprite in its pose", "POSSG", MARINE);
  await cap.waitTics(sc, HELD);
  await shows("let go in that sprite", "POSSA", MARINE);
  await puke(RUN.walkers);
  await cap.waitTics(sc, (WALKERS - 1) * EVERY + COPIED + LOOKED);
  const wear = async (what, cls, sprite, on = set.clients, many = WALKERS) => {
    const worn = (rows) => rows.filter((r) => r.c === cls && String(r.sprite).startsWith(sprite)).length;
    const theirs = worn(await actorRows(sc, { all: true }));
    say(theirs === many, `${what}: the server shows ${sprite} on ${theirs} of ${many}`);
    for (const m of on) { const ours = worn((await rowsOf(m)).filter((r) => r.mirror)); say(ours === many, `${what}: ${who(m)} shows ${sprite} on ${ours} of ${many}`); }
  };
  await wear("a sprite copied onto ones in states that keep it", "ZxHeldWalker", "PLAY");
  await wear("a sprite copied onto ones in their own", "ZxHeldPlain", "PLAY");
  await cap.waitTics(sc, 4 * ROUND);
  await wear("two rounds later", "ZxHeldWalker", "PLAY");
  await wear("two rounds later", "ZxHeldPlain", "PLAY");
  await puke(RUN.pain);
  await cap.waitTics(sc, 30);
  await wear("after a state with another sprite", "ZxHeldPlain", "POSS");
  await wear("after it in states that keep that one", "ZxHeldWalker", "TROO");
  const effects = async (what, sort, want) => {
    for (const m of set.clients) {
      const counts = marksOf(await rowsOf(m), sort), off = counts.filter((n) => n !== want).length;
      say(off === 0, `${what}: ${who(m)} has other than ${want} effect${want === 1 ? "" : "s"} of ${off} of ${MANY}${off ? ` (${counts.join(" ")})` : ""}`);
    }
  };
  await puke(RUN.early);
  await cap.waitTics(sc, MANY * EVERY + 20);
  await effects("held on their second tic", SORTS[0], 1);
  await puke(RUN.eager);
  await cap.waitTics(sc, HELD + 35);
  await effects("held before their first tic, then let go", SORTS[1], 1);
  await puke(RUN.gone);
  await puke(RUN.out);
  await puke(RUN.cut);
  await puke(RUN.rise);
  await cap.waitTics(sc, LEFT + HELD + MANY + ROWS + 40);
  await effects("removed while held", SORTS[2], 0);
  await effects("let go in their last tics", SORTS[3], 1);
  await effects("removed while held in their last tics", SORTS[4], 0);
  const ends = (rows, cls) => RISES.map(({ y }) => rows.filter((r) => r.c === cls && Math.abs(r.y - y) < 1).sort((a, b) => a.x - b.x).map((r) => r.z));
  const refs = ends(await actorRows(sc, { all: true }), "ZxHeldRef");
  say(refs.every((row) => row.length === MANY), `ones that rise, let go in their last tics: the server ended ${refs.flat().length} of ${ROWS * MANY}`);
  // [MGOOOOOO] By no more than the snapshots lost in a row, as one held when they began may have ended on any of those tics.
  const lost = CONFIGS.find((c) => label.endsWith(` ${c.name}`)).serverCvars.fua_snap_debug_cut ?? 0;
  for (const m of set.clients) {
    const made = ends(await rowsOf(m), "ZxHeldMarkRise"), off = made.flatMap((row, k) => row.map((z, i) => Math.abs(z - refs[k][i])));
    say(made.every((row) => row.length === MANY) && off.every((d) => d <= lost), `their last effects are where they ended: ${who(m)} has ${off.length} of ${ROWS * MANY}, ${off.filter((d) => !(d <= lost)).length} of them off by more than ${lost}, up to ${Math.max(0, ...off).toFixed(1)} units`);
  }
  for (const m of set.clients) {
    const trails = (await rowsOf(m)).filter((r) => r.c === "ZxHeldTrail"), wrong = trails.filter((r) => r.sprite !== "BAL1B");
    say(trails.length === ROWS * MANY && wrong.length === 0, `copies of their own picture as they end, let go from a pose: ${who(m)} has ${trails.length} of ${ROWS * MANY}, ${wrong.length} of them in another${wrong.length ? ` (${wrong[0].sprite})` : ""}`);
  }
  await wear("let go from a pose just before a state that keeps the picture", "ZxHeldSlip", "POSSB", set.clients, ROWS * MANY);
  await wear("let go from one in the same frame", "ZxHeldSlipSame", "POSSB", set.clients, ROWS * MANY);
  await puke(RUN.item);
  await cap.waitTics(sc, 2 * LEFT + 60);
  const took = (await actorRows(sc, { all: true })).filter((r) => r.c === "ZxHeldTook").length;
  say(took === 1, `an item held and picked up: the server's player took it, ${took} of 1`);
  for (const m of set.clients) { const made = (await rowsOf(m)).filter((r) => r.c === "ZxHeldMarkItem").length; say(made === 0, `an item held and picked up: ${who(m)} has ${made} of its last effect, the server made none`); }
  await puke(RUN.long);
  const late = [await addClient(set, { role: "latejoin" })];
  await cap.waitTics(sc, 20);
  await wear("states that keep an earlier one's picture", "ZxHeldWalker", "TROO", late);
  await wear("let go from a pose", "ZxHeldSlip", "POSSB", late, ROWS * MANY);
  await shows("one that rests in an earlier state's picture", "TROOB", "ZxHeldOwn", late);
  await shows("an afterimage that began as another frame", "BAL1C", "ZxHeldImage", late);
  await shows("held in a copy as a client joins", "PLAYA", "ZxHeldRest");
  await puke(RUN.free);
  await cap.waitTics(sc, 12);
  await shows("let go in that copy", "PLAYA", "ZxHeldRest");
  await puke(RUN.over);
  await cap.waitTics(sc, HELD + 20);
  await shows("copied onto while held", "PLAYD", "ZxHeldRest");
  await puke(RUN.second);
  await cap.waitTics(sc, 12);
  await puke(RUN.posed);
  await cap.waitTics(sc, 12);
  // [MGOOOOOO] Away while it is held in a pose, to things of the same net ids, and back to what the level kept.
  for (const m of await changeMap(set, "MAP02")) say(false, m);
  await shows("one never copied onto on the next map", "POSSA", "ZxHeldRest");
  await shows("one that rests in an earlier state's picture there", "TROOB", "ZxHeldOwn");
  for (const m of await changeMap(set, "MAP01")) say(false, m);
  await cap.waitTics(sc, HELD + 50);
  await shows("back where it was held, in the copy it had", "PLAYA", "ZxHeldRest");
  await puke(RUN.stand);
  await cap.waitTics(sc, 24);
  await shows("on in that copy into a state that keeps its frame too", "PLAYD", "ZxHeldRest");
  await puke(RUN.on);
  await cap.waitTics(sc, 12);
  await shows("on into a state that keeps that copy", "PLAYC", "ZxHeldRest");
  return { lines, failed: lines.filter((l) => l.startsWith("FAIL")).length };
}

const both = { players: 1, observers: 1, serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 } };
export const CONFIGS = [{ name: "snap3", ...both }, { name: "snap3cuts", ...both, serverCvars: { ...both.serverCvars, fua_snap_debug_cut: 3, fua_snap_debug_cutfrom: 1, fua_snap_debug_cutevery: 8 } }];

runScenarioIfMain(import.meta.url, () => ({ name: "netheldlooks", wad: buildHeldPk3(), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
