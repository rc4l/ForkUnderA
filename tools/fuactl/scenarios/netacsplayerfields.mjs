// [Doruk-Aksoy] Player fields on a netgame (features/acs-player-fields): exit 0 when a server script's writes to player 0's fields read the same on
// the server, the player's client, an observer and a late joiner, a client's own write is refused, and the player's predicted walking speed under
// the server's ForwardMove matches the server's; on the legacy netcode and on snapshots.
//
// usage:  node scenarios/netacsplayerfields.mjs
import { PCD, SCRIPT } from "../src/acs.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { addClient, LEGACY_SERVER_CVARS } from "../src/netplay.mjs";
import { withNetCopies, addPlayerStarts, runSteps, mergeLogs, judgeEach, result, NET_CONFIGS } from "../src/netacs.mjs";
import { S, fn, logChecks, judgeChecks, buildPlayerFieldsPk3 } from "./acsplayerfields.mjs";

const ONE = 65536;
const AAPTR_PLAYER1 = 0x40;
const P1 = fn("GetActorHandle", 0, AAPTR_PLAYER1);
const get = (name, index) => fn("GetField", P1, S[name], ...(index === undefined ? [] : [index]));
const set = (name, value, index) => fn("SetField", P1, S[name], value, ...(index === undefined ? [] : [index]));
const textIs = (name, want, index) => fn("StrCmp", get(name, index), S[want]);
export const GET_VEL_X = 9;

// [Doruk-Aksoy] Script 11, the server's writes to player 0's pawn, routed ones among them.
export const WRITES = [
  { what: "UseRange 100", words: set("UseRange", 100 * ONE), want: 1 },
  { what: "ViewBob 0.25", words: set("ViewBob", ONE / 4), want: 1 },
  { what: "ForwardMove1 0.5", words: set("ForwardMove1", ONE / 2), want: 1 },
  { what: "ForwardMove2 0.5", words: set("ForwardMove2", ONE / 2), want: 1 },
  { what: "GroundFriction 4.5", words: set("GroundFriction", 9 * ONE / 2), want: 1 },
  { what: "EffectActors[2] BulletPuff", words: set("EffectActors", S.BulletPuff, 2), want: 1 },
  { what: "MorphWeapon Chainsaw", words: set("MorphWeapon", S.Chainsaw), want: 1 },
  { what: "JumpZ 16", words: set("JumpZ", 16 * ONE), want: 1 },
  { what: "ViewHeight 30", words: set("ViewHeight", 30 * ONE), want: 1 },
  { what: "MaxHealth 150", words: set("MaxHealth", 150), want: 1 },
];

// [Doruk-Aksoy] Script 12, what every machine must then read of player 0's pawn.
export const READS = [
  { what: "UseRange", words: get("UseRange"), want: 100 * ONE },
  { what: "ViewBob", words: get("ViewBob"), want: ONE / 4 },
  { what: "ForwardMove1", words: get("ForwardMove1"), want: ONE / 2 },
  { what: "ForwardMove2", words: get("ForwardMove2"), want: ONE / 2 },
  { what: "GroundFriction", words: get("GroundFriction"), want: 9 * ONE / 2 },
  { what: "EffectActors[2] is BulletPuff", words: textIs("EffectActors", "BulletPuff", 2), want: 0 },
  { what: "MorphWeapon is Chainsaw", words: textIs("MorphWeapon", "Chainsaw"), want: 0 },
  { what: "JumpZ", words: get("JumpZ"), want: 16 * ONE },
  { what: "ViewHeight", words: get("ViewHeight"), want: 30 * ONE },
  { what: "MaxHealth", words: get("MaxHealth"), want: 150 },
  { what: "HandlePlayer", words: fn("HandlePlayer", P1), want: 0 },
];

// [Doruk-Aksoy] Script 13, a client's own write, which must be refused; script 14, the activator's x speed.
export const CLIENT_WRITE = [{ what: "a client's SetField(UseRange)", words: set("UseRange", ONE), want: 0 }];
export const SPEED = [{ what: "x speed", words: [PCD.PUSHNUMBER, 0, PCD.CALLFUNC, 1, GET_VEL_X], want: null }];

export const STEPS = [{ script: 11, tags: ["n1"], clients: false }, { script: 12, tags: ["n2"] }, { script: 13, tags: ["n3"], server: false }, { script: 12, tags: ["n2b"] }];
export const LATE = [{ script: 12, tags: ["n2"], server: false }];


export function buildNetPlayerFieldsPk3() {
  return buildPlayerFieldsPk3({
    withScripts: (s) => withNetCopies([...s,
      { code: [...logChecks("n1", WRITES), PCD.TERMINATE], type: SCRIPT.CLOSED, number: 11 },
      { code: [...logChecks("n2", READS), PCD.TERMINATE], type: SCRIPT.CLOSED, number: 12 },
      { code: [...logChecks("n3", CLIENT_WRITE), PCD.TERMINATE], type: SCRIPT.CLOSED, number: 13 },
      { code: [...logChecks("n4", SPEED), PCD.TERMINATE], type: SCRIPT.CLOSED, number: 14 }], [11, 12, 13, 14]),
    withMap: (m) => addPlayerStarts(m, [[64, 960], [960, 64], [960, 960]]),
  });
}

// [Doruk-Aksoy] What is wrong with one machine's logs; the player's client is also held to the server's speed within 35%, as the two sample a few tics apart while a missed ForwardMove write doubles it.
export function judgeMachine(logs, member, serverSpeed) {
  const faults = [];
  if (member.role === "server") faults.push(...judgeChecks(logs.n1, "n1", WRITES));
  faults.push(...judgeChecks(logs.n2, "n2", READS));
  if (member.role !== "server" && member.role !== "latejoin") faults.push(...judgeChecks(logs.n3, "n3", CLIENT_WRITE));
  if (logs.n2b !== undefined) faults.push(...judgeChecks(logs.n2b, "n2", READS).map((f) => `after the clients' writes, ${f}`));
  if (logs.n4 !== undefined) {
    const speed = logged4(logs.n4);
    if (member.role === "server" && !(speed > ONE)) faults.push(`the player walked at ${speed / ONE} units a tic, not more than 1`);
    if (member.role !== "server" && !(Math.abs(speed - serverSpeed) <= 0.35 * Math.abs(serverSpeed))) faults.push(`the predicted speed ${speed / ONE} differs from the server's ${serverSpeed / ONE}`);
  }
  return faults;
}

function logged4(text) {
  const m = /n4 (-?\d+)/.exec(String(text));
  return m ? Number(m[1]) : NaN;
}

export async function judgeNetplay(set, label) {
  await cap.waitTics(set.server.c, 35);
  const by = set.clients[0];
  const rounds = [await runSteps(set, STEPS, { by })];
  await cap.exec(by.c, "+forward", { quietMs: 60 });
  await cap.waitTics(set.server.c, 35);
  rounds.push(await runSteps(set, [{ script: 14, tags: ["n4"], tics: 4 }], { by, on: [by] }));
  await cap.exec(by.c, "-forward", { quietMs: 60 });
  const joiner = await addClient(set, { role: "latejoin" });
  await cap.waitTics(set.server.c, 35);
  rounds.push(await runSteps(set, LATE, { on: [joiner], server: false, by }));
  const logs = mergeLogs(rounds);
  const serverSpeed = logged4(logs.get(set.server)?.n4);
  return result(label, judgeEach(logs, (l, m) => judgeMachine(l, m, serverSpeed)),
    `${WRITES.length} server writes read alike on every machine and a late joiner, a client's write refused, the player's predicted speed the server's`);
}

export const CONFIGS = [...NET_CONFIGS, { name: "legacy", players: 1, observers: 1, serverCvars: LEGACY_SERVER_CVARS }];

runScenarioIfMain(import.meta.url, () => ({ name: "netacsplayerfields", wad: buildNetPlayerFieldsPk3(), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
