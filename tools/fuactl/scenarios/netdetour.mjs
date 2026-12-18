// [Doruk-Aksoy] Decorations a server sends through a zero-tic detour, Thing_Activate's and Thing_Deactivate's and ACS SetActorState's, back to their loop or on to a timed state elsewhere, whose spawners leave client-side markers: exit 0 when every client, a late joiner too, holds exactly one marker of each detour and of each landed state's own spawner, on snapshot level 3.
//
// usage:  node scenarios/netdetour.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callSpecial, PCD, SCRIPT } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import { onSnapshots, addPlayerStarts, who } from "../src/netacs.mjs";
import { addClient } from "../src/netplay.mjs";
import * as cap from "../src/capture.mjs";

const ROOM = { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };
const WALL = { texturemiddle: "STARTAN2" };
export const DECO = "ZxDetour";
export const MARK = "ZxDetourMark";
export const PROOF = "ZxDetourProof";
export const SWITCH_TID = 30201;
export const FLASH_TID = 30202;
export const AWAY_TID = 30203;
export const ACTIVATE_SCRIPT = 1;
export const DEACTIVATE_SCRIPT = 2;
// [Doruk-Aksoy] A marker outlives the check after its detour and is gone before the next one.
export const MARK_TICS = 70;
export const CHECK_AFTER = 35;
export const SETTLE_TICS = 80;

// [Doruk-Aksoy] Each detour by the decoration that takes it and the script that sends it there; one lands in a timed state elsewhere whose own spawner leaves `lands`, a branch's.
export const DETOURS = [
  { name: "Active", deco: "Switch", script: ACTIVATE_SCRIPT },
  { name: "Inactive", deco: "Switch", script: DEACTIVATE_SCRIPT },
  { name: "Flash", deco: "Flash", script: ACTIVATE_SCRIPT },
  { name: "Away", deco: "Away", script: ACTIVATE_SCRIPT, lands: "Landed" },
];

// [Doruk-Aksoy] Every marker a detour leaves, its own and its landed state's.
const marksFor = (detours) => detours.flatMap((d) => (d.lands ? [d.name, d.lands] : [d.name]));
export const MARKS = marksFor(DETOURS);

// [Doruk-Aksoy] A detour's two calls: the client's marker, and the server's networked proof that it ran.
const detourCalls = (name) => `    SMRT A 0 A_SpawnItemEx("${MARK}${name}", 0, 0, 64)
    SMRT A 0 A_SpawnItemEx("${PROOF}", 0, 0, 64)
    Goto Spawn+1`;

// [Doruk-Aksoy] The two decorations, each looping its lit frame, which a detour leaves and comes back to in one tic.
export function decorate() {
  const mark = `actor ${MARK}
{
  RenderStyle Add
  +NOBLOCKMAP
  +NOGRAVITY
  +NOINTERACTION
  +CLIENTSIDEONLY
  States
  {
  Spawn:
    PUFF A ${MARK_TICS} bright
    Stop
  }
}
`;
  const proof = `actor ${PROOF}
{
  +NOINTERACTION
  States
  {
  Spawn:
    TNT1 A ${MARK_TICS}
    Stop
  }
}
`;
  const marks = MARKS.map((name) => `actor ${MARK}${name} : ${MARK} {}\n`).join("");
  const loop = `  Spawn:
    SMRT A 1
    SMRT A 2 bright
    Goto Spawn+1`;
  const switchable = `actor ${DECO}Switch : SwitchableDecoration 30211
{
  Radius 8
  Height 32
  +NOGRAVITY
  States
  {
${loop}
  Active:
${detourCalls("Active")}
  Inactive:
${detourCalls("Inactive")}
  }
}
`;
  const flash = `actor ${DECO}Flash 30212
{
  Radius 8
  Height 32
  +NOGRAVITY
  States
  {
${loop}
  Flash:
${detourCalls("Flash")}
  }
}
`;
  // [Doruk-Aksoy] Its detour rests 20 tics in a frame of its own, so the capture sees a branch to it.
  const away = `actor ${DECO}Away 30213
{
  Radius 8
  Height 32
  +NOGRAVITY
  States
  {
${loop}
  Away:
    SMRT A 0 A_SpawnItemEx("${MARK}Away", 0, 0, 64)
    SMRT A 0 A_SpawnItemEx("${PROOF}", 0, 0, 64)
    SMRT B 20 A_SpawnItemEx("${MARK}Landed", 0, 0, 64)
    Goto Spawn+1
  }
}
`;
  return [mark, proof, marks, switchable, flash, away].join("\n");
}

export const STRINGS = ["Flash", "Away"];
// [Doruk-Aksoy] SetActorState(tid, STRINGS[str]), its result dropped, as ACC compiles it.
const setState = (tid, str) => [PCD.PUSHNUMBER, tid, PCD.PUSHNUMBER, str, PCD.TAGSTRING, PCD.PUSHNUMBER, 0, PCD.SETACTORSTATE, PCD.DROP];
export const SCRIPTS = [
  { number: ACTIVATE_SCRIPT, type: SCRIPT.CLOSED, code: [...callSpecial(SPECIAL.Thing_Activate, [SWITCH_TID]), ...setState(FLASH_TID, 0), ...setState(AWAY_TID, 1), PCD.TERMINATE] },
  { number: DEACTIVATE_SCRIPT, type: SCRIPT.CLOSED, code: [...callSpecial(SPECIAL.Thing_Deactivate, [SWITCH_TID]), PCD.TERMINATE] },
];

// [Doruk-Aksoy] The three decorations 320 units ahead of the starts.
export function buildMap() {
  const m = new UdmfMap();
  m.room(0, 0, 1024, 1024, ROOM, () => ({ side: WALL }));
  m.thing({ x: 512, y: 128, angle: 90, type: 1 });
  addPlayerStarts(m, [[448, 128], [576, 128], [384, 128]]);
  m.thing({ x: 448, y: 448, angle: 270, type: 30211, id: SWITCH_TID });
  m.thing({ x: 576, y: 448, angle: 270, type: 30212, id: FLASH_TID });
  m.thing({ x: 704, y: 448, angle: 270, type: 30213, id: AWAY_TID });
  return m;
}

export function buildDetourPk3() {
  const behavior = acsScripts(SCRIPTS, STRINGS, { enhanced: true });
  return pk3([
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", buildMap(), { behavior })) },
    { name: "decorate.txt", data: decorate() },
  ]);
}

// [Doruk-Aksoy] A world.thinkers reply's live counts by class.
export const classCounts = (reply) => Object.fromEntries((reply?.thinkers || []).map((t) => [t.class, t.count]));

// [Doruk-Aksoy] A world.thinkers reply's markers by name.
export function marksOf(reply) {
  const counts = classCounts(reply);
  return Object.fromEntries(MARKS.map((name) => [name, counts[`${MARK}${name}`] || 0]));
}

// [Doruk-Aksoy] Each marker whose count is not what the script sent: one for each of `sent`, none for the rest, so a landed state run twice shows.
export function markFaults(counts, sent) {
  return MARKS.filter((name) => (counts[name] || 0) !== (sent.includes(name) ? 1 : 0))
    .map((name) => `${counts[name] || 0} ${MARK}${name}, want ${sent.includes(name) ? 1 : 0}`);
}

export async function judgeNetplay(set, label) {
  const lines = [];
  let failed = 0;
  const report = (name, faults, pass) => {
    lines.push(faults.length ? `FAIL ${label} ${name}: ${faults.join("; ")}` : `PASS ${label} ${name}: ${pass}`);
    if (faults.length) failed++;
  };
  // [Doruk-Aksoy] Runs a script on the server, holds the server to its proofs first, then each member to its markers.
  const phase = async (name, script, members) => {
    const detours = DETOURS.filter((d) => d.script === script);
    const sent = marksFor(detours);
    await cap.exec(set.server.c, `puke ${script}`);
    await cap.waitTics(set.server.c, CHECK_AFTER);
    const proofs = classCounts(await set.server.c.rpc("world.thinkers", { class: PROOF }))[PROOF] || 0;
    report(`server ${name}`, proofs === detours.length ? [] : [`${proofs} ${PROOF}, want ${detours.length}`], `${proofs} proofs`);
    for (const m of members) {
      const counts = marksOf(await m.c.rpc("world.thinkers", { class: MARK }));
      report(`${who(m)} ${name}`, markFaults(counts, sent), `markers ${MARKS.map((n) => counts[n]).join("/")}`);
    }
    await cap.waitTics(set.server.c, SETTLE_TICS);
  };
  await cap.waitTics(set.server.c, CHECK_AFTER);
  await phase("after activation", ACTIVATE_SCRIPT, set.clients);
  await phase("after deactivation", DEACTIVATE_SCRIPT, set.clients);
  // [Doruk-Aksoy] A late joiner holds every mirror before the next detour, which reaches it as it reaches the rest.
  const late = await addClient(set, { role: "latejoin" });
  await cap.waitTics(late.c, SETTLE_TICS);
  await phase("after a late join's activation", ACTIVATE_SCRIPT, set.clients.includes(late) ? set.clients : [...set.clients, late]);
  return { lines, failed };
}

export const CONFIGS = onSnapshots([
  { name: "snap3", players: 1, observers: 1, serverCvars: { fua_snap_nolegacy: 3 } },
  { name: "snap3ping100", players: 1, observers: 1, lag: "100,100", serverCvars: { fua_snap_nolegacy: 3 } },
]);

runScenarioIfMain(import.meta.url, () => ({ name: "netdetour", wad: buildDetourPk3(), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
