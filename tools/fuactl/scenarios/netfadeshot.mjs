// [MGOOOOOO] A missile a player fires ends in the air by itself, its last instant frames making an effect on each client, and two others leave one every tic and hit a wall, with no Death, a tic past those the server flew them ahead for and in the midst of them: exit 0 when every client makes each effect once, near where the server's own beside it stands, with and without a ping the server flew the missile ahead for.
// [MGOOOOOO] So too for those that end in the midst of them by themselves, after a first frame a random start cut, with a Death that lasts as well, and with an effect of the frame they are fired in, in flight for longer, run again after a cut stay, and not run where the first tic hits a wall.
//
// usage:  node scenarios/netfadeshot.mjs [port]
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { addPlayerStarts, actorRows, who, result } from "../src/netacs.mjs";
import { SNAP_SERVER_CVARS } from "../src/netplay.mjs";
import { lasting } from "./netgoneturns.mjs";

export const SHOTS = 6;
// [MGOOOOOO] Each kind of shot, whose effects have classes of its own: how many the server makes at the least, and the ways it is fired.
export const KINDS = [{ name: "fading", least: 6 }, { name: "near", least: 30, ways: [-90, 180] }, { name: "short", least: 6, ways: [45] }, { name: "cut", least: 2, ways: [-90] }, { name: "bursting", least: 2, ways: [-90] },
  { name: "muzzle", least: 12, ways: [-90, 0], twin: true }, { name: "restless", least: 12, ways: [-90, 0], twin: true }, { name: "stopped", least: 0, ways: [-90], twin: true }].map((k) => ({ ...k, shot: `ZxShot_${k.name}`, mark: `ZxMark_${k.name}`, said: `ZxSaid_${k.name}` }));
// [MGOOOOOO] The missile's speed and life, the tics from shot to shot, and how far off the server's effect a client's may stand: a tic's flight and the wire's rounding.
export const SPEED = 20, LIFE = 20, APART = 40, SLACK = SPEED + 2;
// [MGOOOOOO] At this speed the wall beside the shooter, 58 units off, is hit on a missile's fourth tic.
const FOURTH = 17;
// [MGOOOOOO] And at this one on its first, past the few units a new missile is tried on.
const FIRST = 60;
const spawns = (cls, flags) => `A_SpawnItemEx("${cls}", 0, 0, 0, 0, 0, 0, 0, SXF_NOCHECKPOSITION${flags})`, CLIENT = " | SXF_CLIENTSIDE";
const both = (k) => [`TNT1 A 0 ${spawns(k.said, "")}`, `TNT1 A 0 ${spawns(k.mark, CLIENT)}`], trail = (k) => [`TNT1 A 0 ${spawns(k.said, "")}`, `TNT1 A 1 ${spawns(k.mark, CLIENT)}`];
const states = (lines) => `  States\n  {\n${lines.map((l) => `    ${l}\n`).join("")}  }\n`;
const missile = (name, speed, lines, flags = "") => `actor ${name}\n{\n  Projectile\n  Radius 6\n  Height 8\n  Speed ${speed}\n  Damage 0\n${flags}${states(lines)}}\n`;
const FRAMES = {
  fading: (k) => missile(k.shot, SPEED, ["Spawn:", `BAL1 A ${LIFE}`, ...both(k), "Stop", "Death:", "BAL1 B 5", "Stop"]),
  near: (k) => missile(k.shot, SPEED, ["Spawn:", "TNT1 A 0", "Fly:", ...trail(k), "Goto Fly"]),
  short: (k) => missile(k.shot, SPEED, ["Spawn:", "BAL1 A 3", ...both(k), "Stop"]),
  cut: (k) => missile(k.shot, FOURTH, ["Spawn:", "BAL1 A 4", "Fly:", ...trail(k), "Goto Fly"], "  +RANDOMIZE\n"),
  bursting: (k) => missile(k.shot, FOURTH, ["Spawn:", "BAL1 A 4", "Fly:", ...trail(k), "Goto Fly", "Death:", "BAL1 B 8", "Stop"], "  +RANDOMIZE\n"),
  // [MGOOOOOO] A frame has one action, so a second missile beside it makes the server's own effects.
  muzzle: (k) => twins(k, FOURTH),
  stopped: (k) => twins(k, FIRST),
  // [MGOOOOOO] The second here makes that of the first frame alone, as each is cut by a chance of its own.
  restless: (k) => missile(k.shot, FOURTH, ["Spawn:", `BAL1 A 4 NoDelay ${spawns(k.mark, CLIENT)}`, `TNT1 A 0 ${spawns(k.said, "")}`, "Loop"], "  +RANDOMIZE\n")
    + missile(`${k.shot}Twin`, FOURTH, ["Spawn:", `TNT1 A 1 NoDelay ${spawns(k.said, "")}`, "Stop"]),
};
const twins = (k, speed) => [[k.shot, k.mark, CLIENT], [`${k.shot}Twin`, k.said, ""]].map(([name, cls, flags]) => missile(name, speed, ["Spawn:", `BAL1 A 2 NoDelay ${spawns(cls, flags)}`, "Loop"])).join("");
const fire = KINDS.flatMap((k) => (k.ways ?? []).flatMap((a) => [k.shot, ...(k.twin ? [`${k.shot}Twin`] : [])].map((c) => `A_FireCustomMissile("${c}", ${a}, 0)`)));
export const DECORATE = `actor ZxFader : DoomPlayer\n{\n  Player.StartItem "ZxFadeGun"\n}\n`
  + KINDS.map((k) => FRAMES[k.name](k) + lasting(k.mark, true) + lasting(k.said, false)).join("")
  + `actor ZxFadeGun : Weapon\n{\n  +WEAPON.NOAUTOAIM\n${states(["Ready:", "TNT1 A 1 A_WeaponReady", "Loop", "Deselect:", "TNT1 A 1 A_Lower", "Loop", "Select:", "TNT1 A 1 A_Raise", "Loop",
    "Fire:", `TNT1 A ${APART} A_FireCustomMissile("${KINDS[0].shot}", 0, 0)`, "Goto Ready", "AltFire:", ...fire.map((f, i) => `TNT1 A ${i < fire.length - 1 ? 0 : APART} ${f}`), "Goto Ready"])}}\n`;

export function buildFadePk3() {
  const m = new UdmfMap();
  m.room(0, 0, 1024, 512, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 128, y: 64, angle: 0, type: 1 });
  addPlayerStarts(m, [[128, 256], [128, 384]]);
  return pk3([{ name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m)) }, { name: "decorate.txt", data: DECORATE },
    { name: "mapinfo.txt", data: 'gameinfo\n{\n  playerclasses = "ZxFader"\n}\nmap MAP01 "Fade"\n{\n}\n' }]);
}

// [MGOOOOOO] What is wrong with a client's effects, from every actor it and the server have.
export function fadeFaults(rows, said) {
  return KINDS.flatMap(({ name, mark, said: own }) => {
    const mine = rows.filter((r) => r.c === mark), theirs = said.filter((r) => r.c === own);
    const off = mine.filter((r) => !theirs.some((s) => Math.hypot(r.x - s.x, r.y - s.y) <= SLACK)).length;
    return [...(mine.length === theirs.length ? [] : [`it made ${mine.length} effects where the server's ${name} missiles made ${theirs.length}`]), ...(off ? [`${off} of its ${name} effects stand over ${SLACK} units off the server's`] : [])];
  });
}

export async function judgeNetplay(set, label) {
  const sc = set.server.c, [shooter] = set.clients;
  await cap.waitTics(sc, 35);
  for (const key of ["attack", "altattack"]) {
    await cap.exec(shooter.c, `+${key}`, { quietMs: 20 });
    await cap.waitTics(sc, APART * (SHOTS - 1) + APART / 2);
    await cap.exec(shooter.c, `-${key}`, { quietMs: 20 });
    await cap.waitTics(sc, APART + LIFE + 70);
  }
  const read = (m) => actorRows(m.c, { all: true }), said = await read(set.server), made = KINDS.map((k) => said.filter((r) => r.c === k.said).length), n = made.reduce((a, b) => a + b, 0);
  const faults = KINDS.flatMap((k, i) => (made[i] >= k.least ? [] : [`${who(set.server)}: its ${k.name} missiles made ${made[i]} effects, not at least ${k.least}, so nothing was judged`]));
  for (const m of set.clients) faults.push(...fadeFaults(await read(m), said).map((f) => `${who(m)}: ${f}`));
  return result(label, faults, `each client made the ${n} effects of the missiles once`);
}

const level3 = { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 }, seats = { players: 1, observers: 1 };
export const CONFIGS = [{ name: "snap3", ...seats, serverCvars: level3 }, { name: "snap3ping100", ...seats, lag: "100", serverCvars: level3 },
  // [MGOOOOOO] Flown ahead for more tics than a client runs an effect behind.
  { name: "snap3ping300", ...seats, lag: "300", serverCvars: level3 }];

runScenarioIfMain(import.meta.url, () => ({ name: "netfadeshot", wad: buildFadePk3(), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
