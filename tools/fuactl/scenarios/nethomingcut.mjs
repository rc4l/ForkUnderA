// [Kaori-Chani] Homing missiles after a moving target while the link is cut: for cuts of 3, 6, 10
// and 30 tics at 100 ms, and for 5% loss, on level 3 and on legacy, the tics each client held a
// missile still and how far it jumped as it went on.
// [Kaori-Chani] A client carries a homing missile on its last heading, 65 tics past its newest
// record, or 15 where it was turning (ComputeVelocityCapMS), as these mostly do, circling a target
// they can't hit. Exit 1 where a cut of CARRIED tics or fewer held one at level 3 for over
// HOLD_MOST, or there was nothing to measure; how far they jump is only told.
//
// usage:  node scenarios/nethomingcut.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { addPlayerStarts, actorRows, repliesEachTic, who } from "../src/netacs.mjs";
import { SNAP_SERVER_CVARS } from "../src/netplay.mjs";

export const HOMING = "ZxHomingShot", TARGET = "ZxHomingTarget", TARGET_ED = 20690;
export const ROOM = 4096, MIDDLE = ROOM / 2, SPEED = 10, SHOTS = 8;
// [Kaori-Chani] The target's speed and the tics it goes each way, at which it turns the missiles.
export const TARGET_SPEED = 6, LEG = 50;
// [Kaori-Chani] The cuts measured, how many of each, the tics from one to the next, and the tics
// before the first, after the last, and of a run with loss alone.
export const CUTS = [3, 6, 10, 30], TIMES = 4, EVERY = 70, LEAD = 35, AFTER = 35, LOSS_TICS = 420;

// [Kaori-Chani] The longest cut the shorter carry covers, and the tics a late frame may show one
// still.
export const CARRIED = 10, HOLD_MOST = 3;

const legs = [[0, 1], [1, 0], [0, -1], [-1, 0]].map(([x, y]) => `    BAL1 A ${LEG} `
  + `A_ChangeVelocity(${x * TARGET_SPEED}, ${y * TARGET_SPEED}, 0, CVF_REPLACE)\n`).join("");
// [Kaori-Chani] The target makes the missiles, so it is each one's owner, which they never hit, and
// they take it for their tracer, which has to be shootable.
export const DECORATE = `
Actor ${TARGET} ${TARGET_ED}
{
  +NOGRAVITY
  +SHOOTABLE
  +INVULNERABLE
  Radius 8
  Height 16
  States
  {
  Spawn:
    BAL1 A 35
${Array.from({ length: SHOTS }, (_, k) => `    BAL1 A 0 A_SpawnItemEx("${HOMING}", `
  + `${-400 - 100 * k}, ${(k % 2 ? 1 : -1) * 150 * k}, 0, ${SPEED}, 0, 0, 0, `
  + "SXF_NOCHECKPOSITION)\n").join("")}  Moving:
${legs}    Loop
  }
}
Actor ${HOMING}
{
  Projectile
  +SEEKERMISSILE
  +THRUACTORS
  Radius 6
  Height 8
  Speed ${SPEED}
  Damage 0
  States
  {
  Spawn:
    BAL1 A 1
    BAL1 A 0 A_RearrangePointers(AAPTR_DEFAULT, AAPTR_DEFAULT, AAPTR_TARGET)
  Fly:
    BAL1 AB 2 A_SeekerMissile(6, 12)
    Loop
  Death:
    BAL1 CDE 6
    Stop
  }
}
`;

export function buildHomingPk3() {
  const m = new UdmfMap();
  m.room(0, 0, ROOM, ROOM, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8",
    textureceiling: "CEIL3_5", lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: MIDDLE, y: 256, angle: 90, type: 1 });
  addPlayerStarts(m, [-128, 128, 256].map((dx) => [MIDDLE + dx, 256]));
  m.thing({ x: MIDDLE, y: MIDDLE, height: 64, angle: 0, type: TARGET_ED });
  return pk3([{ name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m)) },
    { name: "decorate.txt", data: DECORATE }]);
}

// [Kaori-Chani] What a client's reads show of its missiles, each read { tic, places } with a place
// by id: the tics read, those one stood still, the longest it did, and past its own speed the units
// it moved as it went on, the most and on average, and the most in any read, held first or not.
export function heldIn(reads) {
  const at = new Map(), out = { tics: 0, held: 0, holds: 0, longest: 0, jumps: [], most: 0 };
  for (const { tic, places } of reads) {
    for (const [id, p] of places) {
      const was = at.get(id);
      at.set(id, { tic, p, still: 0 });
      if (!was) continue;
      const n = tic - was.tic, moved = Math.hypot(...p.map((v, a) => v - was.p[a]));
      out.tics += n;
      out.most = Math.max(out.most, moved - (SPEED * n));
      if (moved < 0.1 * SPEED * n) {
        out.held += n;
        out.holds += was.still ? 0 : 1;
        at.get(id).still = was.still + n;
        out.longest = Math.max(out.longest, was.still + n);
      } else if (was.still) out.jumps.push(Math.max(0, moved - (SPEED * n)));
    }
  }
  return out;
}

export function heldText({ tics, held, holds, longest, jumps, most }) {
  if (!tics) return "no missile read";
  const mean = jumps.reduce((a, b) => a + b, 0) / (jumps.length || 1);
  return `${held} of ${tics} tics held in ${holds} holds, ${longest} the longest, jumping `
    + `${mean.toFixed(0)} units on average and ${Math.max(0, ...jumps).toFixed(0)} the most, `
    + `${most.toFixed(0)} the most in any read`;
}

// [Kaori-Chani] Whether a client carried its missiles on through a cut, or it was longer than that.
export const carriedOn = (cut, { longest }) => (cut > CARRIED) || (longest <= HOLD_MOST);

const placesOf = (reply) => new Map((reply?.actors || []).filter((r) => r.c === HOMING)
  .map((r) => [r.netid, [r.x, r.y, r.z]]));
const levelTic = async (c) => Number((await c.rpc("sim.tic")).leveltime);

// [Kaori-Chani] Cuts the link `TIMES` times for `cut` tics from level tic `at`: the server's
// snapshots at level 3, and on legacy, whose moves they aren't, every packet of each client.
async function cutLink(set, cut, at, level3) {
  const sc = set.server.c;
  if (level3) {
    await cap.exec(sc, `fua_snap_debug_cutevery ${EVERY}`, { quietMs: 20 });
    await cap.exec(sc, `fua_snap_debug_cutfrom ${at}`, { quietMs: 20 });
    await cap.exec(sc, `fua_snap_debug_cut ${cut}`, { quietMs: 20 });
    await cap.waitTics(sc, at + (TIMES * EVERY) - await levelTic(sc));
    await cap.exec(sc, "fua_snap_debug_cut 0", { quietMs: 20 });
    return;
  }
  const all = (loss) => Promise.all(set.clients.map((m) =>
    cap.exec(m.c, `fua_net_fakeloss ${loss}`, { quietMs: 0 })));
  for (let k = 0; k < TIMES; k++) {
    await cap.waitTics(sc, Math.max(1, at + (k * EVERY) - await levelTic(sc)));
    await all(100);
    await cap.waitTics(sc, cut);
    await all(0);
  }
  await cap.waitTics(sc, Math.max(1, at + (TIMES * EVERY) - await levelTic(sc)));
}

export async function judgeNetplay(set, label, { config = {} } = {}) {
  const sc = set.server.c, level3 = config.serverCvars.fua_snap !== 0, lines = [], held = [];
  let measured = true;
  await cap.waitTics(sc, 70);
  const runs = config.loss ? [null] : CUTS;
  for (const cut of runs) {
    const tics = cut ? LEAD + (TIMES * EVERY) + AFTER : LOSS_TICS;
    const at = (await levelTic(sc)) + LEAD;
    const [, ...reads] = await Promise.all([cut ? cutLink(set, cut, at, level3) : null,
      ...set.clients.map((m) => repliesEachTic(m.c, tics, [["world.actors", { limit: 1000 }]]))]);
    const each = reads.map((r) => heldIn(r.map(({ tic, replies }) => ({ tic,
      places: placesOf(replies[0]) }))));
    measured = measured && each.every((h) => h.tics > 0);
    if (cut && level3) each.forEach((h, k) => {
      if (!carriedOn(cut, h)) held.push(`${who(set.clients[k])} held one ${h.longest} tics `
        + `in a cut of ${cut}`);
    });
    lines.push(`${cut ? `${TIMES} cuts of ${cut} tics` : `${config.loss}% loss`}: `
      + set.clients.map((m, k) => `${who(m)} ${heldText(each[k])}`).join("; "));
  }
  const flying = (await actorRows(sc)).filter((r) => r.c === HOMING).length;
  if (flying !== SHOTS) lines.push(`${flying} of ${SHOTS} missiles still fly on the server`);
  const ok = measured && (flying === SHOTS) && !held.length;
  return { line: `${ok ? "PASS" : "FAIL"} ${label}: ${[...held, ...lines].join("\n  ")}`,
    failed: ok ? 0 : 1 };
}

const both = { players: 1, observers: 1, lag: "100" };
const level3 = { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 };
export const CONFIGS = [
  { name: "snap3ping100cuts", ...both, serverCvars: level3 },
  { name: "legacyping100cuts", ...both, serverCvars: { fua_snap: 0 } },
  { name: "snap3ping100loss", ...both, loss: "5", serverCvars: level3 },
  { name: "legacyping100loss", ...both, loss: "5", serverCvars: { fua_snap: 0 } },
];

runScenarioIfMain(import.meta.url, () => ({ name: "nethomingcut", wad: buildHomingPk3(),
  maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
