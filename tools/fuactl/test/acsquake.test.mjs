import { test } from "node:test";
import assert from "node:assert/strict";
import { FULL, QF, PUSH, START, MAX_TRAVEL, UZDOOM_SPEEDS, AT, ROLL, QUAKER, DECORATE, judgeQuaker, SCRIPT_FULL, SCRIPT_BARRELS, SCRIPT_STATUS, SCRIPT_ROLL, UZDOOM_CHAIN, pushScript, buildQuakeWad,
  judgeFull, parsePush, judgePush, parseStatus, judgeBarrels, judgeRoll } from "../scenarios/acsquake.mjs";
import { NET_QUAKE, SCRIPT_NET, STARTS, CARRIED, buildNetQuakeWad, judgeQuake, judgeNetplay,
  SAME_TIC, SAME_TID, SAME_SPOT, NET_STRINGS, QUAKE_SOUND, THING_SPAWN, BARREL_SPAWN,
  SCRIPT_SAME_TIC, quakeChannels, CONFIGS } from "../scenarios/netacsquake.mjs";
import { ACSF, PCD } from "../src/acs.mjs";

const fx = (v) => Math.round(v * 65536);
const row = (over = {}) => ({ netid: 7, countdown: 60, start: FULL.duration, flags: FULL.flags, intensity: FULL.intensity, wave: FULL.wave, falloff: FULL.falloff,
  highpoint: FULL.highpoint, minicount: 10, roll: FULL.roll, rollwave: FULL.rollwave, damrad: FULL.damrad, tremrad: FULL.tremrad, damagemul: FULL.damagemul,
  thrustmul: FULL.thrustmul, damage: FULL.damage, ...over });

test("the scripts call QuakeEx with all nineteen arguments, and Radius_Quake for the push", () => {
  const at = SCRIPT_FULL.indexOf(PCD.CALLFUNC);
  assert.equal(SCRIPT_FULL[at + 1], 19);
  assert.equal(SCRIPT_FULL[at + 2], ACSF.QuakeEx);
  assert.ok(SCRIPT_BARRELS.filter((w) => w === ACSF.QuakeEx).length >= 3);
  assert.ok(SCRIPT_STATUS.includes(PCD.GETACTORPROPERTY) && SCRIPT_ROLL.includes(fx(ROLL)));
  const push = pushScript(0);
  assert.ok(push.includes(120) && push.includes(ACSF.GetActorVelX) && push.includes(PCD.GETACTORY));
  assert.ok(buildQuakeWad().length > 0 && buildNetQuakeWad().length > 0);
  assert.ok(UZDOOM_CHAIN.includes("puke 2") && UZDOOM_CHAIN.includes("puke 4"));
});

test("script 1's quake is held to every argument it gave", () => {
  assert.deepEqual(judgeFull([row()]), []);
  assert.match(judgeFull([]).join(), /no quake of 70 tics running/);
  assert.match(judgeFull([row({ roll: 0, highpoint: 0 })]).join(), /highpoint is 0, not 20.*roll is 0, not 3/);
});

test("the push is read from its log lines and held to UZDoom's speeds and a short carry", () => {
  const line = (vx, vy, x, y) => `vel ${fx(vx)} ${fx(vy)} ${fx(x)} ${fx(y)}`;
  const good = UZDOOM_SPEEDS.map((v, i) => line(v, 0, START[0] + i, START[1])).join("\n");
  const samples = parsePush(good);
  assert.equal(samples.length, PUSH.samples);
  assert.ok(Math.abs(samples[0].speed - UZDOOM_SPEEDS[0]) < 1e-4 && Math.abs(samples[2].travel - 2) < 1e-4);
  assert.deepEqual(judgePush(samples), []);
  assert.equal(parsePush("nothing"), null);
  assert.match(judgePush(null).join(), /logged no speeds/);
  const thrown = parsePush(UZDOOM_SPEEDS.map(() => line(0, 0, 16, 496)).join("\n"));
  const faults = judgePush(thrown).join();
  assert.match(faults, new RegExp(`threw the player \\d+ units, not under ${MAX_TRAVEL}`));
  assert.match(faults, /speeds are 0.000/);
});

test("the barrels: the QF_AFFECTACTORS one dead, the rest whole, the shaken one moved", () => {
  const status = (hit, far, plain, shaken, x) => `status ${hit} ${far} ${plain} ${shaken} ${fx(x)}`;
  const s = parseStatus(status(0, 20, 20, 20, 250));
  assert.deepEqual(judgeBarrels(s), []);
  assert.equal(parseStatus("nothing"), null);
  assert.match(judgeBarrels(null).join(), /logged no barrels/);
  const bad = judgeBarrels(parseStatus(status(20, 10, 5, 1, AT.shaken[0]))).join();
  assert.match(bad, /QF_AFFECTACTORS quake has 20 health/);
  assert.match(bad, /outside its radius has 10/);
  assert.match(bad, /without QF_AFFECTACTORS has 5/);
  assert.match(bad, /QF_SHAKEONLY quake has 1/);
  assert.match(bad, /never pushed its barrel/);
});

test("the roll turns the view while the quake runs, within twice its intensity, and not after", () => {
  assert.deepEqual(judgeRoll([0, 3.2, -7.5], 0), []);
  assert.match(judgeRoll([0, 0], 0).join(), /never rolled the view/);
  assert.match(judgeRoll([12], 0).join(), /rolled 12.00 degrees, past 10/);
  assert.match(judgeRoll([1], 2).join(), /still rolls 2.00/);
});

test("the netgame: each client's quake on the server's barrel, every carried field the same", async () => {
  assert.equal(NET_QUAKE.duration, 350);
  assert.ok(NET_QUAKE.flags & QF.WAVE && SCRIPT_NET.includes(ACSF.QuakeEx) && STARTS.length === 3);
  const server = row({ start: NET_QUAKE.duration });
  assert.deepEqual(judgeQuake(server, [row({ start: NET_QUAKE.duration, countdown: 1, damrad: 0, damage: 0 })]), [], "a client's own damage fields are its own");
  assert.match(judgeQuake(null, []).join(), /server holds no quake/);
  assert.match(judgeQuake(server, [row({ netid: 8 })]).join(), /no quake on the barrel's net id 7/);
  assert.match(judgeQuake(server, [row({ start: NET_QUAKE.duration, wave: [0, 0, 0], roll: 0 })]).join(), /wave is \[0,0,0\].*roll is 0/);
  assert.ok(CARRIED.includes("rollwave") && !CARRIED.includes("damage"));
  const member = (role, rows) => ({ role, c: { rpc: async () => ({ quakes: rows }) } });
  const sent = [];
  const deps = { exec: async (c, t) => { sent.push(t); return ""; }, waitTics: async () => {} };
  // [Kaori-Chani] Script 6's quake on the barrel, and script 7's on the barrel it spawned.
  const same = row({ start: SAME_TIC.duration, netid: 90 });
  const both = [server, same];
  const good = await judgeNetplay({ server: member("server", both),
    clients: [member("player", both), member("observer", both)] }, "MAP01 lan", {}, deps);
  assert.equal(good.failed, 0, good.line);
  assert.deepEqual(sent, ["puke 6", "puke 7", "listsoundchannels", "listsoundchannels"]);
  assert.equal(good.lines[1], `NOTE MAP01 lan: channels playing ${QUAKE_SOUND}: `
    + "the player's client 0, the observer's client 0");
  const bad = await judgeNetplay({ server: member("server", both),
    clients: [member("player", both), member("observer", [])] }, "MAP01 lan", {}, deps);
  assert.match(bad.line, /the observer's client: no quake on the barrel's net id 7/);
  const late = await judgeNetplay({ server: member("server", both),
    clients: [member("player", both), member("observer", [server])] }, "MAP01 lan", {}, deps);
  assert.match(late.line,
    /the observer's client: the same-tic quake: no quake on the barrel's net id 90/);
  const none = await judgeNetplay({ server: member("server", []), clients: [] }, "MAP01 lan", {}, deps);
  assert.match(none.line, /the server: no quake of the script's length/);
});

test("script 7 spawns a barrel and quakes on it in one tic, with the stock sound", () => {
  assert.deepEqual(SCRIPT_SAME_TIC.slice(0, 10), [PCD.PUSHNUMBER, SAME_SPOT, PCD.PUSHNUMBER,
    BARREL_SPAWN, PCD.PUSHNUMBER, 0, PCD.PUSHNUMBER, SAME_TID, PCD.LSPEC1 + 3, THING_SPAWN]);
  assert.ok(SCRIPT_SAME_TIC.includes(ACSF.QuakeEx) && SCRIPT_SAME_TIC.includes(SAME_TID));
  assert.equal(NET_STRINGS[NET_STRINGS.length - 1], "world/quake");
  assert.ok(buildNetQuakeWad().toString("latin1").includes("world/quake"));
  assert.notEqual(SAME_TIC.duration, NET_QUAKE.duration);
  assert.equal(quakeChannels("world/quake at (1.0, 2.0, 3.0), channel 2\n"
    + "world/quake at (4.0, 5.0, 6.0), channel 2\n"
    + "plats/pt1_mid at (0.0, 0.0, 0.0), channel 1\n3 sounds playing\n"), 2);
  assert.equal(quakeChannels(""), 0);
  assert.deepEqual(CONFIGS.map((c) => c.name), ["lan", "ping100", "snap3"]);
  assert.deepEqual(CONFIGS.map((c) => c.serverCvars.fua_snap_nolegacy), [2, 2, 3]);
});

test("the DECORATE actor calls A_QuakeEx with every newer parameter, and its quake is held to them", () => {
  assert.match(DECORATE, /actor ZxQuaker 20501/);
  assert.ok(DECORATE.includes(`A_QuakeEx(1.5, 1, 0, 700, 0, 32, "", QF_SHAKEONLY, 1, 1, 1, 16, 5, 2, 0.5, 1.5, 0.25, 7)`));
  const quaker = { start: QUAKER.duration, intensity: QUAKER.intensity, wave: QUAKER.wave, flags: QUAKER.flags, falloff: QUAKER.falloff, highpoint: QUAKER.highpoint,
    roll: QUAKER.roll, rollwave: QUAKER.rollwave, tremrad: QUAKER.tremrad, damagemul: QUAKER.damagemul, thrustmul: QUAKER.thrustmul, damage: QUAKER.damage };
  assert.deepEqual(judgeQuaker([quaker]), []);
  assert.match(judgeQuaker([]).join(), /A_QuakeEx started no quake of 700 tics/);
  assert.match(judgeQuaker([{ ...quaker, damage: 0 }]).join(), /A_QuakeEx's damage is 0, not 7/);
});
