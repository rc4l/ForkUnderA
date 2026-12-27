// [Doruk-Aksoy] Monsters shot dead on a ledge from far below, half of them +NOFORWARDFALL: exit 0 when none falls toward the shooter by default, and with sv_fua_forwardfall on some of the others do, Doom's rule, but no flagged one, UZDoom's.
//
// usage:  node scenarios/forwardfall.mjs [port] [--uzdoom]   (--uzdoom prints what UZDoom's do)
import fs from "node:fs";
import path from "node:path";
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { compareEachLaunch, isMain, runScenarioIfMain } from "../src/template.mjs";
import { runUzdoom } from "../src/uzdoom.mjs";
import { tempDir } from "../src/tempdir.mjs";
import * as cap from "../src/capture.mjs";

// [Doruk-Aksoy] The rule throws one in two, so 24 of each leave no room for luck.
export const EACH = 24;
const PLAIN = 20001, FLAGGED = 20002, SHOOTER = 20003;
const SECTOR = { heightceiling: 1024, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };
const WALL = { texturemiddle: "STARTAN2" }, STEP = { texturetop: "STARTAN2", texturebottom: "STARTAN2" };

// [Doruk-Aksoy] A shot under 40 that kills, from more than 64 below, each victim saying which way it was sent as it dies; the shooter waits in its second frame, since a placed thing's first lasts a random time.
export const DECORATE = `
actor FuaFaller ${PLAIN}
{
	Health 10
	Radius 20
	Height 56
	Mass 100
	+SHOOTABLE
	+SOLID
	States
	{
	Spawn:
		POSS A -1
		Stop
	Death:
		POSS H 0 A_JumpIf(velx < -1, "Forward")
		POSS H 0 A_Log("forwardfall plain back")
		POSS L -1
		Stop
	Forward:
		POSS H 0 A_Log("forwardfall plain forward")
		POSS L -1
		Stop
	}
}
actor FuaFallerKept : FuaFaller ${FLAGGED}
{
	+NOFORWARDFALL
	States
	{
	Death:
		POSS H 0 A_JumpIf(velx < -1, "Forward")
		POSS H 0 A_Log("forwardfall flagged back")
		POSS L -1
		Stop
	Forward:
		POSS H 0 A_Log("forwardfall flagged forward")
		POSS L -1
		Stop
	}
}
actor FuaShooter ${SHOOTER}
{
	Radius 20
	Height 56
	States
	{
	Spawn:
		PLAY A 1
		PLAY A 70
		PLAY A 5 A_CustomBulletAttack(0, 0, 1, 20, "BulletPuff", 0, CBAF_AIMFACING | CBAF_NORANDOM)
		PLAY A -1
		Stop
	}
}
`;

export function buildForwardFallWad() {
  const m = new UdmfMap();
  for (let i = 0; i < 2 * EACH; i++) {
    const y0 = i * 192, y1 = y0 + 160, y = y0 + 80, low = m.sector({ ...SECTOR, heightfloor: 0 }), high = m.sector({ ...SECTOR, heightfloor: 128 });
    m.wall(0, y0, 0, y1, low, WALL);
    m.wall(0, y1, 512, y1, low, WALL);
    m.wall(512, y0, 0, y0, low, WALL);
    m.wall(512, y1, 900, y1, high, WALL);
    m.wall(900, y1, 900, y0, high, WALL);
    m.wall(900, y0, 512, y0, high, WALL);
    m.opening(512, y1, 512, y0, low, high, STEP, STEP);
    m.thing({ x: 540, y, angle: 180, type: i % 2 ? FLAGGED : PLAIN });
    m.thing({ x: 100, y, angle: 0, type: SHOOTER });
  }
  m.room(-1000, 0, -700, 300, { ...SECTOR, heightfloor: 0 }, () => ({ side: WALL }));
  m.thing({ x: -850, y: 150, angle: 0, type: 1 });
  return wad([{ name: "DECORATE", data: DECORATE }, ...mapLumps("MAP01", m)]);
}

// [Doruk-Aksoy] `rule` is whether plain victims should fall forward: sv_fua_forwardfall, and always so in UZDoom.
export function judge(label, log, rule) {
  const n = (what) => String(log).split(`forwardfall ${what}`).length - 1;
  const plain = [n("plain back"), n("plain forward")], flagged = [n("flagged back"), n("flagged forward")];
  const faults = [];
  if (plain[0] + plain[1] !== EACH || flagged[0] + flagged[1] !== EACH) faults.push(`${plain[0] + plain[1]} plain and ${flagged[0] + flagged[1]} flagged of ${EACH} each died`);
  if (rule && !plain[1]) faults.push("no plain victim fell toward the shooter, Doom's rule");
  if (!rule && plain[1]) faults.push(`${plain[1]} plain victims fell toward the shooter with the rule off`);
  if (flagged[1]) faults.push(`${flagged[1]} victims with NOFORWARDFALL fell toward the shooter`);
  return { line: `${faults.length ? "FAIL" : "PASS"} ${label}: ${faults.join("; ") || `${plain[1]} of ${EACH} plain victims fell toward the shooter and no flagged one did`}`, failed: faults.length ? 1 : 0 };
}

export async function judgeLaunch(c, inst, label) {
  // [Doruk-Aksoy] The map again, since a side's cvars come once its level runs, when the first shots may be fired already.
  const said = () => fs.readFileSync(inst.log, "latin1");
  await cap.exec(c, "map MAP01", cap.SLOW_COMMAND);
  await cap.waitInLevel(c);
  const before = said().length;
  await cap.waitTics(c, 105);
  return judge(label, said().slice(before), label.endsWith("rule"));
}

if (process.argv.includes("--uzdoom") && isMain(import.meta.url)) {
  const dir = tempDir("forwardfall-uz-"), file = path.join(dir, "forwardfall.wad");
  fs.writeFileSync(file, buildForwardFallWad());
  console.log(judge("uzdoom", runUzdoom({ pk3: file, map: "MAP01", chain: "wait 130;quit", dir: path.join(dir, "run"), backend: "gl" }), true).line);
} else {
  runScenarioIfMain(import.meta.url, () => ({ name: "forwardfall", wad: buildForwardFallWad(), maps: ["MAP01"], sides: [{ name: "vk" }, { name: "vkrule", cvars: { sv_fua_forwardfall: 1 } }], judgeLaunch }), compareEachLaunch);
}
