// [MGOOOOOO] The game's datagrams read and written from outside the engine.
import test from "node:test";
import assert from "node:assert/strict";
import { treeBytes, buildTree, unpackDatagram, Message, Reader } from "../src/zanpacket.mjs";

test("the tree is taken from the engine's source, and a source without one is refused", () => {
  assert.deepEqual(treeBytes("static unsigned char const compatible_huffman_tree[] = {\n 0, 3,65,66,\n 2, 67 };"), [0, 3, 65, 66, 2, 67]);
  assert.throws(() => treeBytes("nothing here"), /no compatible_huffman_tree/);
});

test("a branch holds its two children in turn, each a leaf's value or a branch", () => {
  assert.deepEqual(buildTree([3, 65, 66]), [65, 66]);
  // [MGOOOOOO] The left child a branch of two leaves, the right a leaf.
  assert.deepEqual(buildTree([2, 3, 65, 66, 67]), [[65, 66], 67]);
});

test("a packed datagram is read bit by bit from each byte's low end, without its padding", () => {
  const root = [[65, 66], 67];
  // [MGOOOOOO] A = 00, B = 01, C = 1: "CAB" is 1 00 01, five bits, so three are padding.
  assert.equal(unpackDatagram(Buffer.from([3, 0b10001]), root).toString(), "CAB");
  assert.equal(unpackDatagram(Buffer.alloc(0), root).length, 0);
});

test("the engine's own tree has every byte value once", () => {
  const seen = [];
  const walk = (n) => { if (typeof n === "number") seen.push(n); else n.forEach(walk); };
  // [MGOOOOOO] A lone unpacked byte makes the module read the engine's tree on its default path.
  assert.deepEqual([...unpackDatagram(Buffer.from([0xff, 7]))], [7]);
  walk(buildTree(treeBytes(engineSource())));
  assert.equal(new Set(seen).size, 256);
  assert.equal(seen.length, 256);
});

test("a written message reads back, and a read past its end says so", () => {
  const sent = new Message().long(0x80000001).short(-2).byte(200).string("hé").sent();
  assert.equal(sent[0], 0xff);
  const r = new Reader(unpackDatagram(sent));
  assert.equal(r.long(), 0x80000001 | 0);
  assert.equal(r.short(), -2);
  assert.equal(r.byte(), 200);
  assert.equal(r.string(), "hé");
  assert.equal(r.byte(), -1);
  assert.equal(r.string(), "");
  assert.equal(new Reader(Buffer.from("ab")).string(), "ab");
});

import fs from "node:fs";
import path from "node:path";
import { fileURLToPath } from "node:url";
function engineSource() {
  return fs.readFileSync(path.resolve(path.dirname(fileURLToPath(import.meta.url)), "../../../src/zandronum/src/huffman/huffman.cpp"), "utf8");
}
