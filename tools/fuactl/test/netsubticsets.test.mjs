import test from "node:test";
import assert from "node:assert/strict";
import { ONE, READ_SLACK, RESPAWN_SCRIPT, SELF, SCRIPTED, GUN, ENDS, END_COUNT, SCRIPTS, STRINGS, MAPINFO, GIVE_SCRIPT, READ_SCRIPT, GUN_SCRIPT,
  lastNumbers, readFaults, gunFaults, endFaults, endCounts, buildSubticSetsPk3 } from "../scenarios/netsubticsets.mjs";

test("lastNumbers takes the numbers of the last line after its prefix", () => {
  assert.deepEqual(lastNumbers("zxset read 1 2\nzxset read 131072 196608\n", "zxset read"), [131072, 196608]);
  assert.deepEqual(lastNumbers("zxset gun -5", "zxset gun"), [-5]);
  assert.equal(lastNumbers("nothing", "zxset read"), null);
  assert.equal(lastNumbers(undefined, "zxset read"), null);
});

test("readFaults holds both monsters' reads to their speeds and names a missing read", () => {
  const want = `zxset read ${SELF.speed * ONE} ${SCRIPTED.speed * ONE}`;
  assert.deepEqual(readFaults(want, "at the start"), []);
  assert.deepEqual(readFaults(`zxset read ${ONE} ${ONE}`, "at the start"), [
    "the See its own frame's set reads 65536 for 131072 at the start",
    "the Melee the server's ACS set reads 65536 for 196608 at the start"]);
  assert.deepEqual(readFaults(`zxset read ${SELF.speed * ONE + 1} ${SCRIPTED.speed * ONE - READ_SLACK}`, "now"), [], "a unit or two off");
  assert.deepEqual(readFaults("", "back"), ["it logged no read back"]);
});

test("gunFaults holds the player's gun read to the set speed", () => {
  assert.deepEqual(gunFaults(`zxset gun ${GUN.speed * ONE}`, "now"), []);
  assert.deepEqual(gunFaults(`zxset gun ${ONE}`, "now"), ["its gun's Fire reads 65536 for 131072 now"]);
  assert.deepEqual(gunFaults("", "now"), ["it logged no gun read now"]);
});

test("endFaults holds the frac lane's markers to its whole twin's, and too few of the twin's invalidates it", () => {
  const rows = (lane, n) => Array.from({ length: n }, () => ({ c: `ZxSetMark_${lane}` }));
  assert.deepEqual(endFaults([...rows("whole", END_COUNT), ...rows("frac", END_COUNT)]), []);
  assert.deepEqual(endFaults([...rows("whole", END_COUNT - 2), ...rows("frac", END_COUNT - 2)]), [], "a spawn lost to both");
  assert.deepEqual(endFaults(rows("whole", END_COUNT)), [`it made 0 frac lane markers for the whole lane's ${END_COUNT}`]);
  assert.deepEqual(endFaults(null), [`it made 0 of the ${END_COUNT} whole lane's markers, so the fixture is invalid`]);
  assert.deepEqual(endCounts([...rows("frac", 2), { c: "Other" }]), { whole: 0, frac: 2 });
  assert.equal(ENDS.length, 2);
});

test("the scripts are the kinds the judge pukes, and both hub maps are built", () => {
  const byNumber = (n) => SCRIPTS.find((s) => s.number === n);
  assert.equal(byNumber(GIVE_SCRIPT).flags, 1, "the give is NET, puked by the player");
  assert.equal(byNumber(READ_SCRIPT).flags, 2, "the reads are CLIENTSIDE");
  assert.equal(byNumber(GUN_SCRIPT).flags, 2);
  assert.equal(byNumber(RESPAWN_SCRIPT).type, 2, "a RESPAWN script");
  assert.deepEqual(byNumber(RESPAWN_SCRIPT).code, byNumber(GIVE_SCRIPT).code);
  assert.ok(STRINGS.includes(GUN.cls));
  assert.match(MAPINFO, /cluster 1\n\{\n\thub\n\}/);
  assert.match(MAPINFO, /map MAP02 "MAP02"\n\{\n\tcluster = 1/);
  assert.ok(buildSubticSetsPk3().length > 0);
});
