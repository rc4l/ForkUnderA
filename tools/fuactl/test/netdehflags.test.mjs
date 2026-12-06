import test from "node:test";
import assert from "node:assert/strict";
import { buildDehFlagsPk3, judgeServer, judgeAgreement, judgeNetplay, CHANGE_SCRIPT, TRANS_BOUNCES, RF_ZDOOMTRANS, MF8_MAP07BOSS1 } from "../scenarios/netdehflags.mjs";

const row = (c, o = {}) => ({ c, style: 1, alpha: 1, rf: RF_ZDOOMTRANS, fl: 0, fl8: 0, bounce: 0, ...o });
const BEFORE = [row("ZxDehShadow"), row("ZxDehTrans")];
const AFTER = [row("ZxDehShadow", { style: 9, rf: 0, fl: 0x40000 }), row("ZxDehTrans", { style: 5, alpha: 0.5, rf: 0, bounce: 3, fl8: MF8_MAP07BOSS1, fl: 0x20000000 })];

test("the pk3 gives both actors ZDOOMTRANS and the codepointers, and the script sets both states before it logs", () => {
  const text = buildDehFlagsPk3().toString("latin1");
  for (const s of ["+ZDOOMTRANS", "A_AddFlags(262144)", `A_AddFlags(${TRANS_BOUNCES}, 1024)`, "maps/MAP01.wad"]) assert.ok(text.includes(s), s);
  assert.equal(TRANS_BOUNCES, -1610612736);
  assert.equal(CHANGE_SCRIPT.filter((w) => w === 334).length, 2);
});

test("judgeServer holds the server to every change A_AddFlags makes", () => {
  assert.deepEqual(judgeServer(BEFORE, AFTER), []);
  assert.deepEqual(judgeServer([], AFTER), ["the server lists no ZxDehShadow or ZxDehTrans"]);
  assert.match(judgeServer(BEFORE, [AFTER[0], row("ZxDehTrans", { alpha: 0.5, rf: 0, bounce: 3 })]).join(), /MAP07BOSS1 left ZxDehTrans/);
  assert.match(judgeServer(BEFORE, [row("ZxDehShadow", { fl: 0x40000 }), AFTER[1]]).join(), /SHADOW left ZxDehShadow/);
  assert.match(judgeServer([row("ZxDehShadow", { rf: 0 }), BEFORE[1]], AFTER).join(), /started without ZDOOMTRANS/);
});

test("judgeAgreement names each field a client holds unlike its server, a mirror's render fields too", () => {
  assert.deepEqual(judgeAgreement(AFTER, AFTER), []);
  const client = [row("ZxDehShadow", { style: 1, rf: 0, fl: 0x40000 }), { ...AFTER[1], alpha: 1 }];
  assert.deepEqual(judgeAgreement(AFTER, client), ["ZxDehShadow style 1, the server's 9", "ZxDehTrans alpha 1, the server's 0.5"]);
  assert.deepEqual(judgeAgreement(AFTER, [AFTER[0]]), ["no ZxDehTrans"]);
  // [Doruk-Aksoy] A snapshot client's NOSECTOR on its hidden legacy copy is not a difference, nor a mirror's gameplay words.
  const hidden = [{ ...AFTER[0], fl: 0x40008 }, AFTER[1], { ...AFTER[1], mirror: 1, fl8: 0, bounce: 0, rf: RF_ZDOOMTRANS }];
  assert.deepEqual(judgeAgreement(AFTER, hidden), [`ZxDehTrans's mirror rf ${RF_ZDOOMTRANS}, the server's 0`]);
  assert.deepEqual(judgeAgreement(AFTER, [AFTER[0], { ...AFTER[1], mirror: 1 }]), ["no ZxDehTrans"]);
  // [Doruk-Aksoy] A mirror's alpha a 63rd off is the snapshot's step; a legacy row's is not.
  assert.deepEqual(judgeAgreement(AFTER, [...AFTER, { ...AFTER[1], mirror: 1, alpha: 32 / 63 }]), []);
  assert.deepEqual(judgeAgreement(AFTER, [AFTER[0], { ...AFTER[1], alpha: 32 / 63 }]).length, 1);
});

// [Kaori-Chani] At level 3 the mirror is held to every field, its first word less the bits the module sets on a mirror itself.
test("judgeAgreement at level 3 holds a mirror to the flag words, the module's own bits aside", () => {
  const mirror = (r, o = {}) => ({ ...r, mirror: 1, ...o });
  assert.deepEqual(judgeAgreement(AFTER, AFTER.map((r) => mirror(r, { fl: r.fl | 0x1210 })), 3), []);
  assert.deepEqual(judgeAgreement(AFTER, AFTER, 3), ["no ZxDehShadow mirror", "no ZxDehTrans mirror"]);
  assert.deepEqual(judgeAgreement(AFTER, [mirror(AFTER[0], { fl: 0 }), mirror(AFTER[1], { fl8: 0, bounce: 0 })], 3),
    ["ZxDehShadow's mirror fl 0, the server's 262144", "ZxDehTrans's mirror fl8 0, the server's 4194304", "ZxDehTrans's mirror bounce 0, the server's 3"]);
  assert.deepEqual(judgeAgreement(AFTER, [mirror(AFTER[0]), mirror(AFTER[1], { rf: RF_ZDOOMTRANS })], 3), [`ZxDehTrans's mirror rf ${RF_ZDOOMTRANS}, the server's 0`]);
});

test("judgeNetplay at level 3 judges the mirrors, which the configuration's legacy level says", async () => {
  const server = { role: "server", c: "s" }, player = { role: "player", c: "p" }, joiner = { role: "latejoin", c: "j" };
  let changed = false;
  const held = { s: () => (changed ? AFTER : BEFORE), p: () => AFTER, j: () => AFTER.map((r) => ({ ...r, mirror: 1 })) };
  const r = await judgeNetplay({ server, clients: [player] }, "level3", {
    waitTics: async () => {}, join: async () => joiner, run: async () => { changed = true; }, rows: async (c) => held[c](), config: { serverCvars: { fua_snap_nolegacy: 3 } },
  });
  assert.equal(r.line, "FAIL level3: the player's client: no ZxDehShadow mirror; the player's client: no ZxDehTrans mirror");
});

test("judgeNetplay changes the actors on the server, then holds every client and a late joiner to it", async () => {
  const server = { role: "server", c: "s" }, player = { role: "player", c: "p" }, joiner = { role: "latejoin", c: "j" };
  let changed = false;
  const held = { s: () => (changed ? AFTER : BEFORE), p: () => (changed ? AFTER : BEFORE), j: () => [AFTER[0], { ...AFTER[1], bounce: 0 }] };
  const r = await judgeNetplay({ server, clients: [player] }, "lan", {
    waitTics: async () => {}, join: async () => joiner, run: async () => { changed = true; }, rows: async (c) => held[c](),
  });
  assert.equal(r.failed, 1);
  assert.equal(r.line, "FAIL lan: the late joiner: ZxDehTrans bounce 0, the server's 3");
});
