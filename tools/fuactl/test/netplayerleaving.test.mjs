// [Doruk-Aksoy] The netplayerleaving and playerleaving scenarios' files, configs and log reading.
import test from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { DatabaseSync } from "node:sqlite";
import { atLevel3 } from "../src/netplay.mjs";
import { tempDir } from "../src/tempdir.mjs";
import { ANSWER, buildLeavingPk3, configs, DEAD, DECORATE, leaveFaults, leavesIn, mapinfo, savedIn, SCRIPT, WHOLE, WHY } from "../scenarios/netplayerleaving.mjs";
import { BOT, judgeLaunch } from "../scenarios/playerleaving.mjs";

const leave = (o = {}) => {
  const f = { ...WHOLE, player: 1, why: 0, activator: 1, account: "abc", ...o };
  return `zxleave player ${f.player} why ${f.why} activator ${f.activator} ingame ${f.ingame} spectator ${f.spectator} loggedin ${f.loggedin} health ${f.health} shells ${f.shells} shotgun ${f.shotgun} custom ${f.custom} saved ${f.saved} class ${f.class} account <${f.account}>`;
};
const later = (kind, player = 1) => `zx${kind} player ${player}${kind === "left" ? " reason 0" : ""}`;
const all = (o) => `${leave(o)}\nother\n${later("disconnect")}\n${later("left")}\n`;

test("the leave lines are read in the order they were logged", () => {
  assert.deepEqual(leavesIn(all()).map((l) => l.kind), ["leave", "disconnect", "left"]);
  const [got] = leavesIn(leave({ health: -40, account: "" }));
  assert.deepEqual([got.health, got.account, got.class, got.saved], [-40, "", "ZxPlayer", 17]);
  assert.deepEqual(leavesIn("nothing"), []);
});

test("a leave is judged by its order, its player and the event's facts", () => {
  const order = "leave disconnect left", by = { why: WHY.DISCONNECT };
  assert.deepEqual(leaveFaults("w", all(), 1, order, by), []);
  assert.deepEqual(leaveFaults("w", all(), 1, "disconnect left"), ["w: logged <leave disconnect left>, not <disconnect left>"]);
  assert.deepEqual(leaveFaults("w", `${later("disconnect")}\n${leave()}`, 1, "leave disconnect"), ["w: logged <disconnect leave>, not <leave disconnect>"]);
  assert.equal(leaveFaults("w", all({ activator: -1 }), 1, order, by).length, 1);
  assert.equal(leaveFaults("w", all({ shells: 0 }), 1, order, by).length, 1);
  assert.equal(leaveFaults("w", all({ custom: 0 }), 1, order, by).length, 1);
  assert.equal(leaveFaults("w", all(), 1, order, { why: WHY.SPECTATE }).length, 1);
  assert.equal(leaveFaults("w", all({ player: 2 }), 1, order, by).length, 1);
  assert.deepEqual(leaveFaults("w", "", 1, ""), []);
  assert.deepEqual(leaveFaults("w", later("left"), 1, "left"), []);
});

test("a dead player's health is any at or below 0, and only a player without an account may lack its name", () => {
  const order = "leave disconnect left";
  assert.deepEqual(leaveFaults("w", all({ health: -5 }), 1, order, { health: DEAD }), []);
  assert.deepEqual(leaveFaults("w", all({ health: 5 }), 1, order, { health: DEAD }), ["w: health 5"]);
  assert.deepEqual(leaveFaults("w", all({ account: "" }), 1, order), ["w: no account name"]);
  assert.deepEqual(leaveFaults("w", all({ account: "", loggedin: 0 }), 1, order, { loggedin: 0 }), []);
});

test("the library knows every answer and script the judges use", () => {
  const source = fs.readFileSync(new URL("../fixtures/playerleaving/leaving.bcs", import.meta.url), "utf8");
  const names = /enum \{ ([^}]*) \}/.exec(source)[1].split(", ");
  assert.deepEqual(names, Object.keys(ANSWER).map((k) => `ANSWER_${k}`));
  assert.deepEqual(Object.values(ANSWER), names.map((_, i) => i));
  for (const n of Object.values(SCRIPT)) assert.match(source, new RegExp(`^script ${n} \\(`, "m"));
  for (const state of ["ZxGone", "ZxSkull"]) assert.ok(source.includes(`"${state}"`) && DECORATE.includes(`${state}:`));
});

test("only the unhandled config's MAPINFO keeps the event from its script", () => {
  assert.doesNotMatch(mapinfo(), /fua_eventscript/);
  assert.match(mapinfo(false), /fua_eventscript = "ZxLeaving", "GAMEEVENT_CHAT"/);
  assert.ok(buildLeavingPk3().includes("LOADACS.txt"));
  const all = configs("dir");
  assert.deepEqual(all.filter((c) => c.wad).map((c) => c.name), ["unhandled"]);
  assert.ok(all.every(atLevel3));
});

test("a saved number is read from the server's file", () => {
  const file = path.join(tempDir("fua-leavingtest-"), "a.db");
  const db = new DatabaseSync(file);
  db.exec("CREATE TABLE Zandronum (Namespace TEXT, KeyName TEXT, Value TEXT); INSERT INTO Zandronum VALUES ('zxleave', 'abc', '17')");
  db.close();
  assert.equal(savedIn(file, "abc"), 17);
  assert.equal(savedIn(file, "other"), null);
});

test("the offline scenario judges bots", () => {
  assert.equal(BOT, 1);
  assert.equal(typeof judgeLaunch, "function");
});
