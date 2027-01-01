// [Doruk-Aksoy] A netgame client made of raw datagrams, and a relay that stands between a real client and its server: how a scenario sends connection requests no engine would (features/join-admission), from any 127.x.y.z address.
import dgram from "node:dgram";
import fs from "node:fs";
import { fileURLToPath } from "node:url";
import { ENUMS, commandNames } from "./netcap.mjs";

const HUFFMAN = fileURLToPath(new URL("../../../src/zandronum/src/huffman/huffman.cpp", import.meta.url));

// [Doruk-Aksoy] The engine's Huffman tree as nested [left, right] pairs with byte values for leaves, from the table in huffman.cpp.
export function huffmanTree(source = fs.readFileSync(HUFFMAN, "utf8")) {
  const table = /compatible_huffman_tree\[\]\s*=\s*\{([^}]*)\}/.exec(source)[1].match(/\d+/g).map(Number);
  let at = 0;
  const node = () => {
    const leaves = table[at++];
    return [0, 1].map((side) => (leaves & (1 << side) ? table[at++] : node()));
  };
  return node();
}

let tree = null;

// [Doruk-Aksoy] What a datagram says: plain after a 0xff, else Huffman coded behind a byte counting its padding bits.
export function decodeDatagram(data) {
  if (!data.length) return Buffer.alloc(0);
  if (data[0] === 0xff) return Buffer.from(data.subarray(1));
  tree ??= huffmanTree();
  const out = [], bits = (data.length - 1) * 8 - data[0];
  let node = tree;
  for (let i = 0; i < bits; i++) {
    node = node[(data[1 + (i >> 3)] >> (i & 7)) & 1];
    if (typeof node === "number") { out.push(node); node = tree; }
  }
  return Buffer.from(out);
}

export const encodeDatagram = (data) => Buffer.concat([Buffer.from([0xff]), data]);

// [Doruk-Aksoy] The bytes a server's answers are told by, as network_enums.h has them; -1 for one a tree does not have.
const names = commandNames(fs.readFileSync(ENUMS, "utf8"));
const idOf = (table, name) => Number(Object.keys(names[table]).find((id) => names[table][id] === name) ?? -1);
export const WIRE = { header: idOf("SVC", "SVC_HEADER"), unreliable: idOf("SVC", "SVC_UNRELIABLEPACKET"), extended: idOf("SVC", "SVC_EXTENDEDCOMMAND"),
  cookie: idOf("SVC2", "SVC2_FUACONNECTCOOKIE"), authenticate: idOf("ServerConnectionCommand", "SVCC_AUTHENTICATE"), error: idOf("ServerConnectionCommand", "SVCC_ERROR") };
const errorName = (code) => (names.NetworkErrorCode[code] ?? `${code}`).replace("NETWORK_ERRORCODE_", "");

export const COOKIE_BYTES = 16;
const NONCE_BYTES = 16, KEY_BYTES = 32;

// [Doruk-Aksoy] A CLCC_ATTEMPTCONNECTION taken apart, or null when the bytes are none.
export function parseRequest(data) {
  if (!data.length || data[0] !== 0) return null;
  let at = 1;
  const string = () => { const end = data.indexOf(0, at), s = data.toString("latin1", at, end); at = end + 1; return s; };
  const bytes = (n) => { const b = Buffer.from(data.subarray(at, at + n)); at += n; return b; };
  const version = string(), password = string(), flags = bytes(1)[0], revision = bytes(4), checksum = string(), dictionary = bytes(4);
  const cookie = bytes(COOKIE_BYTES), nonce = bytes(NONCE_BYTES), ephemeral = bytes(KEY_BYTES);
  return { version, password, flags, revision, checksum, dictionary, cookie, nonce, ephemeral };
}

export function buildRequest(r) {
  const string = (s) => Buffer.from(`${s}\0`, "latin1");
  return Buffer.concat([Buffer.from([0]), string(r.version), string(r.password), Buffer.from([r.flags]), r.revision, string(r.checksum), r.dictionary, r.cookie ?? Buffer.alloc(COOKIE_BYTES), r.nonce, r.ephemeral]);
}

// [Doruk-Aksoy] What a server answered a request with: a cookie, a refusal by name, the challenge that comes with a slot, or other game traffic.
export function readAnswer(data, wire = WIRE) {
  if (data[0] === wire.unreliable && data[1] === wire.extended && data[2] === wire.cookie) return { kind: "cookie", cookie: Buffer.from(data.subarray(3, 3 + COOKIE_BYTES)) };
  if (data[0] === wire.header && data[5] === wire.error) return { kind: "error", error: errorName(data[6]), text: data.toString("latin1", 7).split("\0")[0] };
  if (data[0] === wire.header && data[5] === wire.authenticate) return { kind: "slot" };
  return { kind: "other" };
}

const bound = (port, host) => new Promise((resolve, reject) => {
  const s = dgram.createSocket("udp4");
  s.once("error", reject);
  s.bind(port, host, () => { s.on("error", () => {}); resolve(s); });
});

// [Doruk-Aksoy] One sender at an address of its own.
export class RawClient {
  static async open(gamePort, host = "127.0.0.1", port = 0) {
    const raw = new RawClient();
    Object.assign(raw, { gamePort, socket: await bound(port, host), answers: [], waiting: [] });
    raw.socket.on("message", (data) => {
      const answer = { ...readAnswer(decodeDatagram(data)), size: data.length };
      raw.answers.push(answer);
      raw.waiting.splice(0).forEach((r) => r());
    });
    return raw;
  }

  send(data) {
    this.socket.send(encodeDatagram(data), this.gamePort, "127.0.0.1");
  }

  // [Doruk-Aksoy] Sends and gives the next answer that is not game traffic, or null after timeoutMs.
  async ask(data, timeoutMs = 1000) {
    const from = this.answers.length;
    this.send(data);
    return this.next(from, timeoutMs);
  }

  async next(from = this.answers.length, timeoutMs = 1000) {
    const deadline = Date.now() + timeoutMs;
    for (;;) {
      const got = this.answers.slice(from).find((a) => a.kind !== "other");
      if (got) return got;
      const left = deadline - Date.now();
      if (left <= 0) return null;
      await new Promise((resolve) => { const t = setTimeout(resolve, left); this.waiting.push(() => { clearTimeout(t); resolve(); }); });
    }
  }

  // [Doruk-Aksoy] A request as a client makes it: asked once for the cookie and again with it; the answer to the second.
  async connect(request, timeoutMs = 1000) {
    const first = await this.ask(buildRequest({ ...request, cookie: null }), timeoutMs);
    if (first?.kind !== "cookie") return first;
    this.cookie = first.cookie;
    return this.ask(buildRequest({ ...request, cookie: first.cookie }), timeoutMs);
  }

  close() { this.socket.close(); }
}

// [Doruk-Aksoy] A UDP relay a client connects to, which the server sees as host:its own port however often the client restarts.
// [Doruk-Aksoy] toServer and toClient, when set, get each decoded datagram and say how many times it goes on: 0 drops it, a promise holds it.
export class Relay {
  static async open(gamePort, host = "127.0.0.1") {
    const relay = new Relay();
    Object.assign(relay, { gamePort, host, front: await bound(0, "127.0.0.1"), back: await bound(0, host), client: null, request: null, toServer: null, toClient: null });
    relay.front.on("message", async (data, from) => {
      relay.client = from.port;
      const said = decodeDatagram(data);
      const request = parseRequest(said);
      if (request) relay.request = request;
      for (let n = await (relay.toServer?.(said) ?? 1); n > 0; n--) relay.back.send(data, gamePort, "127.0.0.1");
    });
    relay.back.on("message", async (data) => {
      for (let n = await (relay.toClient?.(decodeDatagram(data)) ?? 1); n > 0 && relay.client; n--) relay.front.send(data, relay.client, "127.0.0.1");
    });
    return relay;
  }

  get address() { return `127.0.0.1:${this.front.address().port}`; }

  // [Doruk-Aksoy] Sends the server a datagram as from the client.
  inject(data) { this.back.send(encodeDatagram(data), this.gamePort, "127.0.0.1"); }

  close() { this.front.close(); this.back.close(); }
}
