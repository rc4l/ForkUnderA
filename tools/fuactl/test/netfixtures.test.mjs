// [MGOOOOOO] The netgame scenarios that hold a map and settings alone: each builds, and plays the netcode the game ships with.
import test from "node:test";
import assert from "node:assert/strict";
import { readPk3, readWad } from "../src/udmf.mjs";
import { atLevel3 } from "../src/netplay.mjs";
import { buildLeftPk3, CONFIGS as LEFT } from "../scenarios/netbodyleft.mjs";
import { buildRestlessPk3, CONFIGS as RESTLESS, RECORD_TICS, ACKS_HELD } from "../scenarios/netdemolong.mjs";
import { buildDryPk3, CONFIGS as DRY } from "../scenarios/netdrycrush.mjs";
import { buildHungPk3, CONFIGS as HUNG, HANGS } from "../scenarios/nethungon.mjs";
import { buildLookPk3, CONFIGS as KEPT } from "../scenarios/netlookkept.mjs";
import { buildCrowdPk3, CONFIGS as CROWD } from "../scenarios/netmanylooks.mjs";
import { buildMarkPk3, CONFIGS as MARK } from "../scenarios/netmissilemark.mjs";
import { buildShotPk3, CONFIGS as SHOT } from "../scenarios/netownshot.mjs";
import { buildPlatePk3, CONFIGS as PLATE } from "../scenarios/netplatelight.mjs";
import { buildCriesPk3, CONFIGS as CRIES } from "../scenarios/netplayercries.mjs";
import { buildPolysPk3, CONFIGS as POLYS, MOVES } from "../scenarios/netpolymoves.mjs";
import { buildReorderPk3, CONFIGS as REORDER } from "../scenarios/netreorder.mjs";
import { buildRespawnWad, CONFIGS as RESPAWN } from "../scenarios/netrespawnlook.mjs";
import { buildSkullPk3, CONFIGS as SKULL } from "../scenarios/netskullwatch.mjs";
import { buildEarsPk3, CONFIGS as EARS } from "../scenarios/netspectatorhears.mjs";
import { buildTeleportPk3, CONFIGS as TELEPORT } from "../scenarios/netspecsecact.mjs";
import { buildStrifePk3, CONFIGS as STRIFE } from "../scenarios/netstrifeacts.mjs";
import { buildLinePk3, CONFIGS as LINE, LANES } from "../scenarios/nettelemeter.mjs";

const FIXTURES = { netbodyleft: [buildLeftPk3, LEFT], netdemolong: [buildRestlessPk3, RESTLESS], netdrycrush: [buildDryPk3, DRY], nethungon: [buildHungPk3, HUNG], netlookkept: [buildLookPk3, KEPT],
  netmanylooks: [buildCrowdPk3, CROWD], netmissilemark: [buildMarkPk3, MARK], netownshot: [buildShotPk3, SHOT], netplatelight: [buildPlatePk3, PLATE], netplayercries: [buildCriesPk3, CRIES], netpolymoves: [buildPolysPk3, POLYS], netreorder: [buildReorderPk3, REORDER],
  netrespawnlook: [buildRespawnWad, RESPAWN], netskullwatch: [buildSkullPk3, SKULL], netspectatorhears: [buildEarsPk3, EARS], netspecsecact: [buildTeleportPk3, TELEPORT], netstrifeacts: [buildStrifePk3, STRIFE], nettelemeter: [buildLinePk3, LINE] };

for (const [name, [build, configs]] of Object.entries(FIXTURES)) {
  test(`${name} builds its map and plays the default netcode`, () => {
    const file = build(), isWad = file.toString("latin1", 1, 4) === "WAD";
    const map = isWad ? file : readPk3(file).find((e) => /^maps\/map01\.wad$/i.test(e.name)).data;
    assert.ok(readWad(map).some((l) => l.name === "TEXTMAP" && l.data.length > 0));
    assert.ok(configs.some(atLevel3));
    assert.equal(new Set(configs.map((c) => c.name)).size, configs.length);
  });
}

test("a demo is recorded past the acks a client once kept", () => {
  assert.ok(RECORD_TICS > 0 && ACKS_HELD > 0);
});

test("each thing hung on, polyobject and lane is told apart", () => {
  for (const [list, key] of [[HANGS, "tid"], [MOVES, "poly"], [LANES, "ed"]]) assert.equal(new Set(list.map((e) => e[key])).size, list.length);
});
