// [MGOOOOOO] Each sound a server's world makes is heard once by each client: a missile's and a fast projectile's launch and hit, an ambient loop and a timed ambient, a teleport's two fogs, an item coming back, the boss brain's cube,
// a spark and a spike switched on, a missile's Stick and Burrow states and an earthquake's rumble, which ends with the quake; and none starts over or is cut short: a looping active sound, a ripper's
// sound that is not to restart, and a monster's cry its idle sound waits for; exit 0 when no client misses one, plays one twice or is left with one.
//
// usage:  node scenarios/netsoundonce.mjs [port] [--config level2|legacy|snap3]
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callSpecial, PCD, SCRIPT } from "../src/acs.mjs";
import { SPECIAL, THING } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { who, actorRows, addPlayerStarts } from "../src/netacs.mjs";
import { LEVEL2_SNAP_CVARS, SNAP_SERVER_CVARS, LEGACY_SERVER_CVARS } from "../src/netplay.mjs";
import { silentWav } from "./netmusic.mjs";

const RATE = 11025, QUAKE_SPOT = 50, MOVER = 60, DEST = 61, WIND = 62, SWITCHED = 63, QUAKE = 1, TELEPORT = 2, BLOW = 3, SWITCH = 4, TALK = 5, QUAKE_TICS = 70, TALKER = 64, TALKERS = 10;
// [MGOOOOOO] Each sound under a name of its own: its lump and its length in seconds.
const SOUNDS = { "zx/launch": ["zxlaunch", 1], "zx/burst": ["zxburst", 1], "zx/bolt": ["zxbolt", 1], "zx/crack": ["zxcrack", 1], "zx/hum": ["zxhum", 2], "zx/tick": ["zxtick", 0.5], "world/quake": ["zxquake", 2], "misc/spawn": ["zxspawn", 1], "misc/teleport": ["zxtele", 1], "brain/spit": ["zxspit", 1], "brain/spawn": ["zxfire", 1], "zx/wind": ["zxwind", 2], "world/spark": ["zxspark", 1], "ThrustSpikeLower": ["zxspike", 1], "zx/stick": ["zxstick", 1], "zx/dig": ["zxdig", 1], "zx/drone": ["zxdrone", 2], "zx/rip": ["zxrip", 1], "zx/cry": ["zxcry", 2], "zx/idle": ["zxidle", 0.3] };
const SNDINFO = Object.entries(SOUNDS).map(([name, [lump]]) => `${name} ${lump}\n$limit ${name} 0\n`).join("")
  + "$ambient 1 zx/hum point continuous 1.0\n$ambient 2 zx/tick point periodic 2.0 1.0\n$ambient 3 zx/wind point continuous 1.0\n";
// [MGOOOOOO] A state a line, which is how DECORATE tells them apart.
const DECORATE = [
  'ACTOR ZxShot { Radius 6 Height 8 Speed 10 Damage 0 Projectile SeeSound "zx/launch" DeathSound "zx/burst" States { Spawn: BAL1 AB 4 Bright | Loop | Death: BAL1 CDE 6 Bright | Stop } }',
  'ACTOR ZxBolt : FastProjectile { Radius 2 Height 4 Speed 60 Damage 0 SeeSound "zx/bolt" DeathSound "zx/crack" States { Spawn: BAL1 A 1 Bright | Loop | Death: BAL1 CDE 6 Bright | Stop } }',
  'ACTOR ZxGun 30501 { +NOGRAVITY Radius 8 Height 16 States { Spawn: TNT1 A 70 | TNT1 A 1 A_CustomMissile("ZxShot", 0, 0, 0, 2, 0) | Loop } }',
  // [MGOOOOOO] No loaded file has its sprite, without which its first frame would keep it off the map.
  "ACTOR ZxSpike : ThrustFloorDown 30504 { States { Spawn: TNT1 A 1 | Goto Super::Spawn } }",
  'ACTOR ZxGlue { Radius 6 Height 8 Speed 10 Damage 0 Projectile +STICKY States { Spawn: BAL1 AB 4 Bright | Loop | Stick: BAL1 C 35 A_PlaySound("zx/stick") | Stop } }',
  'ACTOR ZxDrill { Radius 6 Height 8 Speed 10 Damage 0 Projectile +CANBURROW +BURROWDEADENDS BurrowDistance 32 States { Spawn: BAL1 AB 4 Bright | Loop | Burrow: BAL1 D 35 A_PlaySound("zx/dig") | Stop } }',
  ...["ZxGlue", "ZxDrill", "ZxBolt"].map((shot, i) => `ACTOR ${shot}Gun ${[30505, 30506, 30512][i]} { +NOGRAVITY Radius 8 Height 16 States { Spawn: TNT1 A 70 | TNT1 A 1 A_CustomMissile("${shot}", 0, 0, 0, 2, 0) | Loop } }`),
  'ACTOR ZxHummer 30508 { Radius 20 Height 56 ActiveSound "zx/drone" States { Spawn: POSS A 8 A_LoopActiveSound | Loop } }',
  // [MGOOOOOO] Forty tics inside the block at 2 units a tic, a little more than its sound lasts.
  'ACTOR ZxRipper { Radius 6 Height 8 Speed 2 Damage 1 RipSound "zx/rip" Projectile +RIPPER +RIPSOUNDNORESTART States { Spawn: BAL1 A 100 | Stop | Death: BAL1 C 4 | Stop } }',
  'ACTOR ZxRipperGun 30509 { +NOGRAVITY Radius 8 Height 16 States { Spawn: TNT1 A 105 | TNT1 A 1 A_CustomMissile("ZxRipper", 0, 0, 0, 2, 0) | Loop } }',
  "ACTOR ZxBlock 30510 { Radius 40 Height 64 Health 1000000 Mass 100000 +SOLID +SHOOTABLE +NOBLOOD +DONTTHRUST States { Spawn: POSS A -1 | Stop } }",
  // [MGOOOOOO] It cries, then asks for its idle sound 3 times in 256 at each of 60 tics.
  `ACTOR ZxTalker 30511 { Radius 16 Height 56 Health 1000 Speed 0 ActiveSound "zx/idle" Monster States { Spawn: POSS A 5 A_Look | Loop | See: POSS B -1 | Stop | Talk: POSS C 1 A_PlaySound("zx/cry", CHAN_VOICE) | ${Array(6).fill('POSS CCCCCCCCCC 1 A_Chase("", "", CHF_DONTMOVE)').join(" | ")} | POSS C -1 | Stop } }`,
  "ACTOR ZxBonus : HealthBonus 30502 { +INVENTORY.ALWAYSRESPAWN Inventory.RespawnTics 105 }",
  "ACTOR ZxWalker 30503 { Radius 20 Height 56 Health 1000 +SOLID +SHOOTABLE States { Spawn: POSS A -1 | Stop } }",
].join("\n").replaceAll(" | ", "\n");

export function buildSoundPk3() {
  const m = new UdmfMap();
  m.room(0, 0, 1024, 1024, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 128, y: 128, angle: 0, type: 1 });
  addPlayerStarts(m, [[128, 512], [128, 640]]);
  m.thing({ x: 172, y: 128, angle: 0, type: 30502 });
  m.thing({ x: 512, y: 128, angle: 0, type: 30501 });
  m.thing({ x: 768, y: 192, height: 32, angle: 0, type: 30505 });
  m.thing({ x: 768, y: 256, height: 32, angle: 0, type: 30506 });
  m.thing({ x: 512, y: 64, height: 32, angle: 0, type: 30512 });
  // [MGOOOOOO] Within the 400 units a spark is heard over, of both starts.
  m.thing({ x: 256, y: 320, angle: 0, type: 9026, id: SWITCHED });
  m.thing({ x: 256, y: 384, angle: 0, type: 30504, id: SWITCHED });
  m.thing({ x: 512, y: 256, angle: 0, type: THING.AmbientSound, arg0: 1 });
  m.thing({ x: 512, y: 320, angle: 0, type: THING.AmbientSound, arg0: 2 });
  m.thing({ x: 512, y: 384, angle: 0, type: THING.AmbientSound, arg0: 3, id: WIND, dormant: true });
  m.thing({ x: 512, y: 512, angle: 0, type: THING.MapSpot, id: QUAKE_SPOT });
  m.thing({ x: 512, y: 640, angle: 0, type: 30503, id: MOVER });
  m.thing({ x: 704, y: 640, angle: 0, type: THING.MapSpot, id: DEST });
  m.thing({ x: 320, y: 896, angle: 270, type: 89 });
  m.thing({ x: 640, y: 896, angle: 0, type: 30508 });
  m.thing({ x: 384, y: 768, height: 16, angle: 0, type: 30509 });
  m.thing({ x: 480, y: 768, angle: 0, type: 30510 });
  for (let i = 0; i < TALKERS; i++) m.thing({ x: 912, y: 400 + 40 * i, angle: 180, type: 30511, id: TALKER });
  // [MGOOOOOO] The cubes land in a room of their own, so no monster of theirs meets the player.
  m.room(1536, 768, 1792, 1024, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 1664, y: 896, angle: 0, type: 87 });
  const scripts = [{ number: QUAKE, type: SCRIPT.CLOSED, code: [...callSpecial(SPECIAL.Radius_Quake, [4, QUAKE_TICS, 0, 32, QUAKE_SPOT]), PCD.TERMINATE] },
    { number: TELEPORT, type: SCRIPT.CLOSED, code: [...callSpecial(SPECIAL.TeleportOther, [MOVER, DEST, 1]), PCD.TERMINATE] },
    { number: BLOW, type: SCRIPT.CLOSED, code: [...callSpecial(SPECIAL.Thing_Activate, [WIND]), PCD.TERMINATE] },
    { number: SWITCH, type: SCRIPT.CLOSED, code: [...callSpecial(SPECIAL.Thing_Activate, [SWITCHED]), PCD.TERMINATE] },
    { number: TALK, type: SCRIPT.CLOSED, code: [PCD.PUSHNUMBER, TALKER, PCD.PUSHNUMBER, 0, PCD.PUSHNUMBER, 1, PCD.SETACTORSTATE, PCD.DROP, PCD.TERMINATE] }];
  return pk3([{ name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m, { behavior: acsScripts(scripts, ["Talk"]) })) }, { name: "decorate.txt", data: DECORATE }, { name: "sndinfo.txt", data: SNDINFO },
    ...Object.values(SOUNDS).map(([lump, seconds]) => ({ name: `sounds/${lump}.wav`, data: silentWav(seconds, RATE) }))]);
}

// [MGOOOOOO] The channels listsoundchannels shows: each one's sound and the sample it is at.
export const channelsIn = (text) => [...String(text).matchAll(/^(\S+) at \(.*sample (\d+)\s*$/gm)].map(([, name, at]) => ({ name, at: Number(at) }));

// [MGOOOOOO] What reads of one client's channels, each { ms, channels }, say of one sound: how often it started, the most playing at once, and the furthest any channel of it got; sample 0 is one that ended and is still listed, or one the next read shows begun.
export function heard(reads, name, rate = RATE) {
  let was = [], then = null, starts = 0, most = 0, furthest = 0;
  for (const { ms, channels } of reads) {
    const now = channels.filter((c) => c.name === name && c.at > 0).map((c) => c.at).sort((a, b) => b - a);
    const room = then === null ? 0 : (ms - then) * rate / 1000 + rate / 4, left = [...was];
    for (const at of now) {
      const k = left.findIndex((p) => at >= p && at - p <= room);
      if (k < 0) starts++; else left.splice(k, 1);
      furthest = Math.max(furthest, at);
    }
    most = Math.max(most, now.length);
    [was, then] = [now, ms];
  }
  return { starts, most, furthest };
}

// [MGOOOOOO] Every client's channels over `tics` tics, read all at the same time.
export async function listen(set, tics) {
  return Promise.all(set.clients.map(async ({ c }) => {
    const reads = [], end = Date.now() + tics * 1000 / 35;
    while (Date.now() < end) reads.push({ ms: Date.now(), channels: channelsIn(await cap.exec(c, "listsoundchannels", { quietMs: 40 })) });
    return reads;
  }));
}

export async function judgeNetplay(set, label) {
  const sc = set.server.c, player = set.clients.find((c) => c.role === "player"), lines = [];
  const line = (ok, what, says) => lines.push(`${ok ? "PASS" : "FAIL"} ${label} ${what}: ${says}`);
  const each = (reads, name, says) => reads.map((r, i) => `${who(set.clients[i])} ${says(heard(r, name))}`).join(", ");
  const every = (reads, name, ok) => reads.every((r) => ok(heard(r, name)));
  await cap.waitTics(sc, 35);
  const calm = await listen(set, 245);
  for (const [name, says] of [["zx/launch", "a missile's launch"], ["zx/burst", "a missile's hit"], ["zx/bolt", "a fast projectile's launch"], ["zx/crack", "a fast projectile's hit"]])
    line(every(calm, name, (h) => h.starts >= 3 && h.starts <= 4), says, each(calm, name, (h) => `heard ${h.starts} of 3 or 4`));
  for (const [name, says] of [["zx/stick", "a missile's Stick state"], ["zx/dig", "a missile's Burrow state"]])
    line(every(calm, name, (h) => h.starts >= 3 && h.starts <= 4 && h.most === 1), says, each(calm, name, (h) => `heard ${h.starts} of 3 or 4, ${h.most} at once`));
  line(every(calm, "zx/hum", (h) => h.most === 1), "an ambient loop", each(calm, "zx/hum", (h) => `plays ${h.most} at once`));
  line(every(calm, "zx/tick", (h) => h.starts >= 3 && h.starts <= 4 && h.most === 1), "a timed ambient", each(calm, "zx/tick", (h) => `heard ${h.starts} of 3 or 4, ${h.most} at once`));
  line(every(calm, "zx/drone", (h) => h.most === 1 && h.furthest > RATE), "a looping active sound", each(calm, "zx/drone", (h) => `plays ${h.most} at once and gets to sample ${h.furthest} of ${RATE * 2}`));
  // [MGOOOOOO] Each of up to three rippers is in the block for some 46 tics, and its sound lasts 35.
  line(every(calm, "zx/rip", (h) => h.starts >= 2 && h.starts <= 7), "a ripper's sound", each(calm, "zx/rip", (h) => `heard ${h.starts} of 4 to 7`));
  line(every(calm, "brain/spit", (h) => h.most === 2), "the boss brain's cube", each(calm, "brain/spit", (h) => `plays ${h.most} at once, not the brain's and the cube's own`));

  await cap.exec(sc, `puke ${BLOW}`, { quietMs: 30 });
  await cap.waitTics(sc, 20);
  const blown = await listen(set, 35);
  line(every(blown, "zx/wind", (h) => h.most === 1), "an ambient loop switched on", each(blown, "zx/wind", (h) => `plays ${h.most} at once`));

  await cap.exec(sc, `puke ${SWITCH}`, { quietMs: 30 });
  const switched = await listen(set, 30);
  for (const [name, says] of [["world/spark", "a spark switched on"], ["ThrustSpikeLower", "a spike switched on"]])
    line(every(switched, name, (h) => h.starts === 1), says, each(switched, name, (h) => `heard ${h.starts}`));

  await cap.exec(sc, `puke ${TALK}`, { quietMs: 30 });
  await cap.waitTics(sc, 46);
  const talked = await listen(set, 3);
  line(every(talked, "zx/cry", (h) => h.most === TALKERS), "monsters' cries over their idle sounds", each(talked, "zx/cry", (h) => `still plays ${h.most} of ${TALKERS} after 1.3 of their 2 seconds`));

  await cap.exec(sc, `puke ${TELEPORT}`, { quietMs: 30 });
  const moved = await listen(set, 30);
  line(every(moved, "misc/teleport", (h) => h.most === 2), "a teleport", each(moved, "misc/teleport", (h) => `plays ${h.most} at once of its 2 fogs`));

  await cap.exec(sc, `puke ${QUAKE}`, { quietMs: 30 });
  const shook = await listen(set, QUAKE_TICS - 10);
  await cap.waitTics(sc, 70);
  const calmed = await listen(set, 20);
  line(every(shook, "world/quake", (h) => h.most === 1 && h.furthest > RATE), "an earthquake", each(shook, "world/quake", (h) => `plays ${h.most} at once and gets to sample ${h.furthest} of ${RATE * 2}`));
  line(every(calmed, "world/quake", (h) => h.most === 0), "after the earthquake", each(calmed, "world/quake", (h) => `still plays ${h.most}`));

  // [MGOOOOOO] Walked until the server's item is taken, and on past it, so its return finds nobody on it.
  const item = async () => (await actorRows(sc, { all: true })).find((r) => r.c === "ZxBonus")?.sprite;
  await cap.exec(player.c, "+forward", { quietMs: 30 });
  let taken = await item();
  for (const end = Date.now() + 5000; Date.now() < end && !taken?.startsWith("TNT1"); taken = await item()) await cap.waitTics(sc, 2);
  await cap.waitTics(sc, 14);
  await cap.exec(player.c, "-forward", { quietMs: 30 });
  const fogs = set.clients.map(() => 0);
  const [back] = await Promise.all([listen(set, 140), ...set.clients.map(async ({ c }, i) => {
    for (const end = Date.now() + 4000; Date.now() < end;) { fogs[i] = Math.max(fogs[i], (await actorRows(c, { all: true, mirrors: true })).filter((r) => r.c === "ItemFog").length); await cap.sleep(60); }
  })]);
  line(every(back, "misc/spawn", (h) => h.starts === 1) && fogs.every((f) => f === 1), "an item coming back", each(back, "misc/spawn", (h) => `heard ${h.starts}`) + `; fogs drawn ${fogs.join(" and ")}; the item, once walked over, ${taken}`);
  return { lines, failed: lines.filter((l) => l.startsWith("FAIL")).length };
}

export const CONFIGS = [
  { name: "level2", players: 1, observers: 1, serverCvars: { ...LEVEL2_SNAP_CVARS } },
  { name: "legacy", players: 1, observers: 1, serverCvars: { ...LEGACY_SERVER_CVARS } },
  { name: "snap3", players: 1, observers: 1, serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 } },
];

runScenarioIfMain(import.meta.url, () => ({ name: "netsoundonce", wad: buildSoundPk3(), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
