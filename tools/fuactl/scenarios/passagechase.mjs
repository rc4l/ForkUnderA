// [Doruk-Aksoy] A closed room of monsters and the player's, joined only by a pair of mouths (fua_dev_smartchase_passage): every follower must come through, by A_Chase, A_fua_Chase and a boss's size, and the plain chase's must stay, also past a mouth beside a wall, one that swings to and fro, and where a long way round is open too (features/smart-chase).
//
// usage:  node scenarios/passagechase.mjs [port]
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { runScenarioIfMain, compareEachLaunch, MUTE } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";

export const ROOM = 1024, GAP = 256, FAR = ROOM + GAP, WIDTH = FAR + ROOM, PLAYER = [WIDTH - 96, 96], ROUND = 3400, WAIT_TICS = 60 * 35;
const LIT = { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };
export const KINDS = [
  { name: "PgWalk", num: 20410, count: 6, radius: 20, height: 56, speed: 10, props: "+FUA_SMARTCHASE", chase: 'A_Chase("", "")', goes: true },
  { name: "PgFine", num: 20411, count: 6, radius: 20, height: 56, speed: 10, props: "", chase: 'A_fua_Chase("", "")', goes: true },
  { name: "PgBoss", num: 20412, count: 2, radius: 40, height: 110, speed: 14, props: "+FUA_SMARTCHASE", chase: 'A_Chase("", "")', goes: true },
  { name: "PgPlain", num: 20413, count: 4, radius: 20, height: 56, speed: 10, props: "+FUA_NOSMARTCHASE", chase: 'A_Chase("", "")', goes: false },
];
export const DECORATE = KINDS.map((k) => `actor ${k.name} ${k.num}
{
	Monster
	Health 1000
	Radius ${k.radius}
	Height ${k.height}
	Speed ${k.speed}
	${k.props}
	States
	{
	Spawn:
		POSS A 5 A_Look
		Loop
	See:
		POSS AABB 3 ${k.chase}
		Loop
	}
}
`).join("");

// [Doruk-Aksoy] Which mouths each case has: x1 y1 x2 y2 radius, and how far the first swings.
export const CASES = [
  { name: "open floor", map: "MAP01", mouths: [700, 512, FAR + 400, 512, 56] },
  { name: "beside a wall", map: "MAP01", mouths: [700, 512, FAR + 76, 512, 56] },
  { name: "swinging", map: "MAP01", mouths: [700, 512, FAR + 400, 512, 56, 200] },
  { name: "a way round", map: "MAP02", mouths: [700, 512, FAR + 400, 512, 56], round: true },
];

// [Doruk-Aksoy] The rooms, with a slit between them that sound passes and nobody else does, and with `round` a corridor far north from one to the other.
export function buildMap(round = false, starts = 1) {
  const m = new UdmfMap(), a = m.sector(LIT), b = m.sector(LIT), slit = m.sector({ ...LIT, heightceiling: 8 }), c = round ? m.sector(LIT) : null, W = 192;
  const xs = [0, W, ROOM, FAR, WIDTH - W, WIDTH], ys = [0, 900, 932, ROOM, ROUND - W, ROUND];
  const pick = (i, j) => (j >= 3 ? (j === 4 || i === 0 || i === 4 ? c : null) : i < 2 ? a : i > 2 ? b : j === 1 ? slit : null);
  m.tiles(xs, ys, pick, { texturemiddle: "STARTAN2" });
  let n = 0;
  for (const k of KINDS) for (let i = 0; i < k.count; i++, n++) m.thing({ x: 100 + (n % 4) * 110, y: 120 + Math.floor(n / 4) * 130, angle: 0, type: k.num });
  for (let i = 0; i < starts; i++) m.thing({ x: PLAYER[0], y: PLAYER[1] + 96 * i, angle: 270, type: i + 1 });
  return m;
}
export const buildWad = (starts = 1) => wad([...mapLumps("MAP01", buildMap(false, starts)), ...mapLumps("MAP02", buildMap(true, starts)), { name: "DECORATE", data: DECORATE }]);

export const passedOf = (text) => Number(/mouths: (\d+) walkers went through/.exec(String(text))?.[1] ?? NaN);

// [Doruk-Aksoy] Whether everybody who was to come came, and by the mouths; the plain chase's may only take a way round.
export function judgeRooms(label, c, actors, passed) {
  const faults = [], told = [];
  for (const k of KINDS) {
    const all = actors.filter((a) => a.c === k.name), over = all.filter((a) => a.x > FAR - 32).length;
    told.push(`${k.name} ${over} of ${all.length}`);
    if (all.length !== k.count) faults.push(`${all.length} of ${k.count} ${k.name} live`);
    else if (k.goes && over < k.count) faults.push(`${k.count - over} ${k.name} did not come over`);
    else if (!k.goes && !c.round && over > 0) faults.push(`${over} ${k.name} came over`);
    const stuck = all.filter((a) => a.x < -1 || a.x > WIDTH + 1 || (a.x > ROOM + 1 && a.x < FAR - 1 && a.y < ROOM));
    if (stuck.length) faults.push(`${stuck.length} ${k.name} stand outside the rooms`);
  }
  const followers = KINDS.filter((k) => k.goes).reduce((n, k) => n + k.count, 0);
  if (!(passed >= followers)) faults.push(`${passed} went through the mouths, not ${followers}`);
  return { line: `${faults.length ? "FAIL" : "PASS"} ${label} ${c.name}: ${[...faults, `${told.join(", ")}; ${passed} went through`].join("; ")}`, failed: faults.length ? 1 : 0 };
}

export const monstersOn = async (c) => ((await c.rpc("world.actors", { limit: 1000 })).actors ?? []).filter((a) => a.c.startsWith("Pg"));

// [Doruk-Aksoy] Shoots until one of them moves, the trigger pulled anew each time, since one held while the gun comes up fires nothing.
export async function wake(server, shooter) {
  const before = await monstersOn(server);
  for (let k = 0; k < 20; k++) {
    await cap.waitTics(server, 35);
    await cap.exec(shooter, "+attack");
    await cap.waitTics(server, 10);
    await cap.exec(shooter, "-attack");
    const now = await monstersOn(server);
    if (now.some((a) => before.some((b) => b.netid === a.netid && b.c === a.c && Math.hypot(a.x - b.x, a.y - b.y) > 8))) return true;
  }
  return false;
}

// [Doruk-Aksoy] Wakes them by a shot and waits until the followers are over, WAIT_TICS at the most.
export async function runCase(c, kase, { server = c, shooter = c } = {}) {
  await cap.exec(server, `fua_dev_smartchase_passage ${kase.mouths.join(" ")}`);
  await cap.exec(server, "fua_dev_smartchase_do reset");
  await cap.exec(shooter, "god");
  await wake(server, shooter);
  let actors = [];
  for (let waited = 0; waited < WAIT_TICS; waited += 70) {
    await cap.waitTics(server, 70);
    actors = await monstersOn(server);
    if (KINDS.every((k) => !k.goes || actors.filter((a) => a.c === k.name && a.x > FAR - 32).length === k.count)) break;
  }
  return { actors, passed: passedOf(await cap.exec(server, "fua_dev_smartchase_do stats", { quietMs: 200 })) };
}

export async function judgeLaunch(c, inst, label) {
  const lines = [];
  let failed = 0;
  for (const kase of CASES) {
    await cap.exec(c, `map ${kase.map}`);
    await cap.sleep(300);
    await cap.waitInLevel(c, 30000);
    const { actors, passed } = await runCase(c, kase), v = judgeRooms(label, kase, actors, passed);
    lines.push(v.line);
    failed += v.failed;
  }
  return { line: lines.join("\n"), failed };
}

export const SIDES = [{ name: "vk", launchCvars: { ...MUTE, sv_nomonsters: 0, sv_fua_smartchase: 1, sv_cheats: 1, i_timescale: 4 } }];

runScenarioIfMain(import.meta.url, () => ({ name: "passagechase", wad: buildWad(), maps: ["MAP01"], sides: SIDES, judgeLaunch }), compareEachLaunch);
