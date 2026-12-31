import { test } from "node:test";
import assert from "node:assert/strict";
import { FN, KEV, MOUSE1 } from "../scenarios/keyui.mjs";
import { HALF, MOUSE2, ONE, SPEED_WANT, UI, buildUiPointerPk3, cursorIs, holdFaults, parsePointer, parseState, speedFaults, stateScript, uiScript } from "../scenarios/uipointer.mjs";

const W = 1280, H = 720;
const at = (x, y, held = 0) => ({ held, x, y, w: W, h: H });
const state = (x, y, rest = {}) => ({ cx: Math.floor((x * ONE) / W), cy: Math.floor((y * ONE) / H), y: 0, angle: 16384, clip: 100, ...rest });

const speed = (scale = SPEED_WANT) => Object.fromEntries(Object.entries(scale).map(([name, [dx, dy]]) => [name,
  { from: at(100, 100), to: at(100 + dx, 100 + dy), state: name === "menu" ? null : state(100 + dx, 100 + dy) }]));

const hold = () => ({
  desk: at(30, 40), modeOn: `0 ${UI.pointer} ${HALF} ${HALF}`, withKeys: "3", mouseless: "0 0 0 0",
  before: { state: state(30, 40, { y: 100 }) },
  on: { pointer: at(640, 360, 1), state: state(640, 360, { y: 200 }) },
  moved: { pointer: at(740, 310, 1), state: state(740, 310, { y: 300, clip: 96 }) },
  corner: { pointer: at(W - 1, 0, 1), state: state(W - 1, 0) },
  released: { state: state(0, 0, { clip: 90 }) }, quiet: { state: state(0, 0, { clip: 90 }) }, captured: { state: state(0, 0, { clip: 90 }) },
  buttons: [[KEV.down, MOUSE1], [KEV.down, MOUSE2], [KEV.up, MOUSE1], [KEV.down, MOUSE1], [KEV.up, MOUSE1], [KEV.up, MOUSE2]].map((b) => b.join(" ")),
  menu: { pointer: at(30, 40) }, menuAfter: { pointer: at(W - 1, 0, 1) }, console: { pointer: at(30, 40) }, consoleAfter: { pointer: at(W - 1, 0, 1) },
  off: { pointer: at(30, 40), state: state(W - 1, 0) }, turned: { state: state(W - 1, 0, { angle: 15000 }) }, typing: { state: state(W - 1, 0, { angle: 15000 }) },
  second: { pointer: at(640, 360, 1), state: state(640, 360) },
});

test("the engine's pointer line and the script's state line read as their numbers", () => {
  assert.deepEqual(parsePointer("x\nuipointer 1 -4 20 1280 720 1\n"), { held: 1, x: -4, y: 20, w: 1280, h: 720 });
  assert.equal(parsePointer("Unknown command"), null);
  assert.equal(parsePointer(undefined), null);
  assert.deepEqual(parseState("1 2 3 4 5"), { cx: 1, cy: 2, y: 3, angle: 4, clip: 5 });
  assert.equal(parseState("1 2 x 4 5"), null);
  assert.equal(parseState(undefined), null);
});

test("a cursor fraction is a pixel's to within the render's rounding", () => {
  assert.ok(cursorIs(HALF, 640, 1280));
  assert.ok(cursorIs(HALF - 51, 640, 1280));
  assert.ok(!cursorIs(HALF - 400, 640, 1280));
});

test("the speed passes only when each step goes its own way", () => {
  assert.deepEqual(speedFaults(speed()), []);
  // [Doruk-Aksoy] An engine without the setting takes every step as far as the desktop does.
  const old = speedFaults(speed(Object.fromEntries(Object.keys(SPEED_WANT).map((n) => [n, [40, 20]]))));
  assert.equal(old.length, 2);
  assert.ok(old.every((f) => /step (two|again)/.test(f)));
  const astray = speed();
  astray.two.state = state(100, 100);
  assert.match(speedFaults(astray).join(), /the script's cursor, step two/);
  assert.equal(speedFaults({}).length, Object.keys(SPEED_WANT).length);
});

test("the pointer mode passes only as every reading says", () => {
  assert.deepEqual(holdFaults(hold()), []);
  const breaks = [
    [(r) => { r.modeOn = "0 0 0 0"; }, "the mode turned on"],
    [(r) => { r.on.pointer = at(30, 40, 1); }, "the pointer as the mode starts"],
    [(r) => { r.moved.pointer = at(640, 360, 1); }, "the pointer's way in the mode"],
    [(r) => { r.moved.state.cx = 0; }, "the script's cursor in the mode"],
    [(r) => { r.corner.pointer = at(5000, -90, 1); }, "the pointer past the window's corner"],
    [(r) => { r.moved.state.y = 200; }, "the player's walk"],
    [(r) => { r.moved.state.clip = 100; }, "the player's fire in the mode"],
    [(r) => { r.moved.state.angle = 1; }, "the view's angle"],
    [(r) => { r.quiet.state.clip = 80; }, "the bullets once fire was let go"],
    [(r) => { r.captured.state.clip = 89; }, "the bullets after a captured click"],
    [(r) => { r.buttons.push(r.buttons[5]); }, "the mouse buttons' events"],
    [(r) => { r.menu.pointer = at(W - 1, 0, 1); }, "the pointer under the menu"],
    [(r) => { r.consoleAfter.pointer = at(640, 360, 1); }, "the pointer after the console"],
    [(r) => { r.off.pointer = at(640, 360); }, "the pointer once the mode ended"],
    [(r) => { r.turned.state.angle = 16384; }, "the mouse turned no view"],
    [(r) => { r.typing.state.angle = 14000; }, "the view's angle in a keys only mode"],
    [(r) => { r.second.pointer = at(W - 1, 0, 1); }, "the pointer of a second mode"],
    [(r) => { r.mouseless = "0 8 32768 32768"; }, "the mode with use_mouse 0"],
    [(r) => { r.withKeys = "11"; }, "the mode asked for with the keys"],
  ];
  for (const [spoil, said] of breaks) {
    const r = hold();
    spoil(r);
    assert.ok(holdFaults(r).some((f) => f.startsWith(said)), said);
  }
  assert.ok(holdFaults({ desk: at(0, 0) }).length > 5);
});

test("the scripts call the UI functions and the pk3 holds the map", () => {
  assert.ok(uiScript().includes(FN.setUiMode) && uiScript().includes(FN.uiCursor));
  assert.ok(stateScript().includes(FN.uiCursor));
  assert.ok(buildUiPointerPk3().toString("latin1").includes("maps/MAP01.wad"));
});
