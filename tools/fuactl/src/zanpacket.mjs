// [MGOOOOOO] The game's datagrams from outside the engine: packed ones read with the engine's own Huffman tree, which is taken from its source, and written ones sent unpacked behind the 0xff that says so.
import fs from "node:fs";
import path from "node:path";
import { fileURLToPath } from "node:url";

const HUFFMAN_CPP = path.resolve(path.dirname(fileURLToPath(import.meta.url)), "../../../src/zandronum/src/huffman/huffman.cpp");

// [MGOOOOOO] The tree's bytes out of the engine's source text.
export function treeBytes(source) {
  const body = /compatible_huffman_tree\[\]\s*=\s*\{([^}]*)\}/.exec(source);
  if (!body) throw new Error("huffman.cpp holds no compatible_huffman_tree");
  return body[1].split(",").map((s) => Number(s.trim())).filter((n) => Number.isInteger(n));
}

// [MGOOOOOO] A branch is a byte saying which of its two children are leaves, then each child in turn: a leaf's value, or the whole branch.
export function buildTree(bytes) {
  let at = 0;
  const branch = () => {
    const desc = bytes[at++];
    return [0, 1].map((i) => (desc & (1 << i)) ? bytes[at++] : branch());
  };
  return branch();
}

let tree = null;
const engineTree = () => (tree ??= buildTree(treeBytes(fs.readFileSync(HUFFMAN_CPP, "utf8"))));

// [MGOOOOOO] A datagram's bytes as the engine reads them: the first byte says "not packed" or how many bits at the end are padding.
export function unpackDatagram(data, root = engineTree()) {
  if (!data.length) return Buffer.alloc(0);
  if (data[0] === 0xff) return Buffer.from(data.subarray(1));
  const out = [];
  let node = root;
  for (let bit = 0, bits = (data.length - 1) * 8 - data[0]; bit < bits; bit++) {
    node = node[(data[1 + (bit >> 3)] >> (bit & 7)) & 1];
    if (typeof node === "number") { out.push(node); node = root; }
  }
  return Buffer.from(out);
}

// [MGOOOOOO] A message written the way BYTESTREAM_s writes one, and sent() the datagram it makes.
export class Message {
  #parts = [];
  byte(v) { this.#parts.push(Buffer.from([v & 0xff])); return this; }
  short(v) { const b = Buffer.alloc(2); b.writeUInt16LE(v & 0xffff); this.#parts.push(b); return this; }
  long(v) { const b = Buffer.alloc(4); b.writeUInt32LE(v >>> 0); this.#parts.push(b); return this; }
  string(s) { this.#parts.push(Buffer.from(s, "latin1"), Buffer.from([0])); return this; }
  bytes() { return Buffer.concat(this.#parts); }
  sent() { return Buffer.concat([Buffer.from([0xff]), this.bytes()]); }
}

// [MGOOOOOO] And read the way it reads one, a value past the end being -1 or an empty string.
export class Reader {
  constructor(data) { this.data = data; this.at = 0; }
  #take(n, read) { const at = this.at; this.at += n; return this.at <= this.data.length ? read(at) : -1; }
  byte() { return this.#take(1, (at) => this.data.readUInt8(at)); }
  short() { return this.#take(2, (at) => this.data.readInt16LE(at)); }
  long() { return this.#take(4, (at) => this.data.readInt32LE(at)); }
  string() {
    const end = this.data.indexOf(0, this.at);
    const s = this.data.toString("latin1", this.at, end < 0 ? this.data.length : end);
    this.at = end < 0 ? this.data.length + 1 : end + 1;
    return s;
  }
}
