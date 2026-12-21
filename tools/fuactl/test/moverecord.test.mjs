import test from "node:test";
import assert from "node:assert/strict";
import { readPk3, readWad } from "../src/udmf.mjs";
import { buildMoveRecordPk3, readLines, moveFaults, clientFaults, judgeNetplay, DECORATE, STYLE, INTO_HOLD, CONFIGS, FN } from "../scenarios/moverecord.mjs";

const ONE = 65536;
// [Doruk-Aksoy] The log of a build that records, puts back and leaves the unflagged monster alone.
const good = (over = {}) => {
  const lines = {
    mrbase: [0, 0, 0, ONE, STYLE.normal, ONE],
    mrmid: [2, 40, 40 + 6 + INTO_HOLD, 1, 1, 1, ONE / 2, STYLE.translucent, ONE / 4],
    mrout: [1, 0, -1, 1, 0, 0, 1, ONE, STYLE.normal, ONE, 0],
    mrmelee: [1, 1, 0, 1],
    mrplain: [0, 0, 1, 1, 0, ONE / 2, STYLE.translucent, ONE / 4],
    ...over,
  };
  return Object.entries(lines).filter(([, v]) => v).map(([tag, v]) => `${tag} ${v.join(" ")}`).join("\n") + "\n";
};

test("the move template holds the three monsters, the ruler, script 1 and the opt-in flag", () => {
  const files = Object.fromEntries(readPk3(buildMoveRecordPk3()).map((f) => [f.name, f.data]));
  const behavior = readWad(files["maps/MAP01.wad"]).find((l) => l.name === "BEHAVIOR").data;
  assert.ok(behavior.length > 64);
  const decorate = files["decorate.txt"].toString();
  assert.equal((decorate.match(/\+FUA_RECORDSTATEBITS/g) || []).length, 2);
  assert.match(DECORATE, /actor ZxMrPlain 20612\n\{\n(?:(?!FUA_RECORDSTATEBITS)[\s\S])*?\}\n\}/);
  assert.deepEqual(FN, { GetActorMove: 24142, GetActorMoveTic: 24143, InterruptActorMove: 24144 });
});

test("the move judge reads each tagged line and passes a recording build", () => {
  const lines = readLines(good());
  assert.deepEqual(lines.mrmelee, [1, 1, 0, 1]);
  assert.equal(lines.mrnone, null);
  assert.deepEqual(moveFaults(lines), []);
});

test("the move judge names an old build that never records or restores", () => {
  const faults = moveFaults(readLines(good({
    mrmid: [0, 0, 50, 1, 1, 1, ONE / 2, STYLE.translucent, ONE / 4],
    mrout: [0, 0, 0, 0, 1, 1, 1, ONE / 2, STYLE.translucent, ONE / 4, 0],
    mrmelee: [0, 0, 0, 0],
    mrnone: [8],
  })));
  assert.ok(faults.some((f) => /mrmid: its move never started/.test(f)));
  assert.ok(faults.some((f) => /fua_GetActorMove read 0, not 2/.test(f)));
  assert.ok(faults.some((f) => /returned 0, not 1/.test(f)));
  assert.ok(faults.some((f) => /after the interrupt the move read 0 from tic 0/.test(f)));
  assert.ok(faults.some((f) => /did not send the monster to Hold/.test(f)));
  assert.ok(faults.some((f) => /after the interrupt GHOST 1, not 0/.test(f)));
  assert.ok(faults.some((f) => /after the interrupt alpha 32768/.test(f)));
  assert.ok(faults.some((f) => /the melee move read 0/.test(f)));
});

test("the move judge names a restore that drops a script's NOPAIN, a wrong tic, a second interrupt and an unflagged record", () => {
  const faults = moveFaults(readLines(good({
    mrmid: [2, 10, 40, 1, 1, 1, ONE / 2, STYLE.translucent, ONE / 4],
    mrout: [1, 0, -1, 1, 0, 0, 0, ONE, STYLE.normal, ONE, 1],
    mrplain: [2, 1, 0, 0, 0, ONE, STYLE.normal, ONE],
  })));
  assert.ok(faults.some((f) => /30 tics before/.test(f)));
  assert.ok(faults.some((f) => /after the interrupt NOPAIN 0, not 1/.test(f)));
  assert.ok(faults.some((f) => /a second interrupt returned 1/.test(f)));
  assert.ok(faults.some((f) => /unflagged monster's move read 2/.test(f)));
  assert.ok(faults.some((f) => /unflagged monster's GHOST 0, not 1/.test(f)));
});

test("the move judge names every missing line and a moved ruler", () => {
  assert.deepEqual(moveFaults(readLines("")), ["no mrbase line"]);
  const faults = moveFaults(readLines(`mrbase 0 0 0 ${ONE} 64 ${ONE}\n`));
  assert.deepEqual(faults, ["the ruler's render style 64, not 1", "no mrmid line", "no mrout line", "no mrmelee line", "no mrplain line"]);
});

test("the client judge wants the interrupted monster drawn as the ruler and the unflagged one changed", () => {
  const ruler = { c: "ZxMrRuler", alpha: 1, style: 1 };
  const restored = { c: "ZxMrMissile", alpha: 1, style: 1 }, changed = { c: "ZxMrPlain", alpha: 0.508, style: 64, grav: 0.25 };
  assert.deepEqual(clientFaults([restored, changed, ruler]), []);
  assert.deepEqual(clientFaults([{ ...restored, alpha: 0.5 }, { ...restored, mirror: 1 }, changed, ruler]), []);
  assert.deepEqual(clientFaults([restored, ruler]), ["the client holds no ZxMrMissile, ZxMrPlain or ZxMrRuler"]);
  const faults = clientFaults([{ ...restored, alpha: 0.5, style: 64, grav: 0.25 }, { ...changed, alpha: 1, style: 1, grav: undefined }, ruler]);
  assert.match(faults[0], /alpha 0\.5, style 64, gravity 0\.25, not 1, 1, 1/);
  assert.match(faults[1], /alpha 1, style 1, gravity 1, not its move's/);
});

test("the netplay judge runs script 1 on the server alone and reads each client's monsters", async () => {
  const server = { role: "server", c: {} }, client = { role: "player", c: {} };
  const set = { server, clients: [client] };
  let step;
  const run = async (_set, steps) => { step = steps[0]; return new Map([[server, { mr: good() }], [client, { mr: "" }]]); };
  let asked;
  const rows = async (_c, extra) => { asked = extra; return [{ c: "ZxMrMissile", alpha: 1, style: 1 }, { c: "ZxMrPlain", alpha: 0.5, style: 64, grav: 0.25 }, { c: "ZxMrRuler", alpha: 1, style: 1 }]; };
  const r = await judgeNetplay(set, "snap", {}, { run, rows, waitTics: async () => {} });
  assert.equal(step.clients, false);
  assert.deepEqual(asked, { mirrors: 1 });
  assert.equal(r.failed, 0, r.line);
  const bad = await judgeNetplay(set, "snap", {}, { run, rows: async () => [], waitTics: async () => {} });
  assert.equal(bad.failed, 1);
  assert.equal(CONFIGS[0].serverCvars.fua_snap, 1);
});
