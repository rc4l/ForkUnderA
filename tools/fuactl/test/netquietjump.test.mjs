// [Kaori-Chani] netquietjump's own rules, with no engine: what its logs count, and what is a fault.
import { test } from "node:test";
import assert from "node:assert/strict";
import { askedIn, ASKS, buildQuietPk3, DECORATE, LACKS, MUTE, quietFaults }
  from "../scenarios/netquietjump.mjs";

test("both actors jump to a state neither has", () => {
  assert.ok(buildQuietPk3().length > 0);
  assert.equal(DECORATE.split(`"${LACKS}"`).length - 1, 2);
  assert.ok(!DECORATE.includes(`${LACKS}:`));
});

test("a log's messages are counted by class", () => {
  const line = (cls) => `Jump target '${LACKS}' not found in ${cls}\n`;
  assert.deepEqual(askedIn(line(MUTE) + "x\n" + line(ASKS) + line(MUTE)), { [MUTE]: 2, [ASKS]: 1 });
  assert.deepEqual(askedIn(""), {});
});

test("a client's look ahead, a jump the server took, and a silent server are faults", () => {
  const said = (n) => [{ name: "a client", said: n }];
  assert.deepEqual(quietFaults({ [ASKS]: 9 }, said({ [ASKS]: 9 })), []);
  assert.equal(quietFaults({ [ASKS]: 9 }, said({ [MUTE]: 1 })).length, 1);
  assert.equal(quietFaults({ [ASKS]: 9, [MUTE]: 1 }, said({})).length, 1);
  assert.equal(quietFaults({}, said({})).length, 1);
});
