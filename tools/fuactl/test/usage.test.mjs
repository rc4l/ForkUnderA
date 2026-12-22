import { test } from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import { fileURLToPath } from "node:url";
import { unknownFlags, usageFor } from "../src/usage.mjs";

const USAGE = "fuactl <command>\n  play [--map M]   a hands-on instance\n  ls   list instances\n  playback F   replay";

// [rc4l] `play --help` launched an unlocked engine on a free port instead of saying what play takes.
test("a command's help is its own usage lines, and an unknown or missing command gets the whole text", () => {
  assert.equal(usageFor(USAGE, "play"), "  play [--map M]   a hands-on instance");
  assert.equal(usageFor(USAGE, "fuactl"), USAGE);   // [rc4l] the title line is not a command
  assert.equal(usageFor(USAGE, "nope"), USAGE);
  assert.equal(usageFor(USAGE, undefined), USAGE);
});

// [Doruk-Aksoy] `fuactl scenarios --config level3-lan` ran every config, a flag the command never read dropped without a word.
test("a command's unknown flags are those its own usage lines never name", () => {
  const usage = "fuactl <command>\n  scenarios [name ...] [--port P] [--no-uzdoom]   runs, --quick in prose counting too\n  play [--map M]   plays";
  assert.deepEqual(unknownFlags(usage, "scenarios", { port: "7800", "no-uzdoom": true, quick: true, help: true }), []);
  assert.deepEqual(unknownFlags(usage, "scenarios", { config: "lan", map: "MAP01", port: "1" }), ["config", "map"], "--map is play's, not scenarios'");
  assert.deepEqual(unknownFlags(usage, "nope", { port: "1" }), ["port"], "a command with no usage line knows no flag");
});

// [Doruk-Aksoy] The refusal turns any flag the scenarios command reads but its usage line leaves out into an error, so every one it reads is named there.
test("every flag the scenarios command reads is on its usage line", () => {
  const cli = fs.readFileSync(fileURLToPath(new URL("../src/cli.mjs", import.meta.url)), "utf8");
  const usage = cli.slice(cli.indexOf("const USAGE = `"), cli.indexOf("`;", cli.indexOf("const USAGE = `")));
  const start = cli.indexOf('case "scenarios": {');
  const body = cli.slice(start, cli.indexOf("\n    case \"", start + 1));
  const read = [...new Set([...body.matchAll(/flags(?:\.([a-z0-9]+)|\["([a-z0-9-]+)"\])/g)].map((m) => m[1] || m[2]))];
  assert.ok(read.includes("config") && read.includes("no-uzdoom"), `the case's flags were found: ${read.join(", ")}`);
  assert.deepEqual(unknownFlags(usage, "scenarios", Object.fromEntries(read.map((k) => [k, true]))), []);
});
