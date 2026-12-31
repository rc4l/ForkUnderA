// [Doruk-Aksoy] The parts of scenarios/netjoinadmission.mjs and src/rawclient.mjs that need no engine: requests, answers, the Huffman table and the relay.
import { test } from "node:test";
import assert from "node:assert/strict";
import dgram from "node:dgram";
import { CONFIGS, freshRequest, leavesIn, loopback, offPace, slotsTaken, whyRefused } from "../scenarios/netjoinadmission.mjs";
import { RawClient, Relay, WIRE, buildRequest, decodeDatagram, encodeDatagram, huffmanTree, parseRequest, readAnswer } from "../src/rawclient.mjs";

const REQUEST = { version: "1.0", password: "", flags: 1, revision: Buffer.from([1, 2, 3, 4]), checksum: "abc", dictionary: Buffer.alloc(4, 5), cookie: Buffer.alloc(16, 6), nonce: Buffer.alloc(16, 7), ephemeral: Buffer.alloc(32, 8) };
const COOKIE = Buffer.from([WIRE.unreliable, WIRE.extended, WIRE.cookie, ...Buffer.alloc(16, 9)]);

test("a request is written as it is read, with an empty cookie when it has none", () => {
  assert.deepEqual(parseRequest(buildRequest(REQUEST)), REQUEST);
  assert.deepEqual(parseRequest(buildRequest({ ...REQUEST, cookie: null })).cookie, Buffer.alloc(16));
  assert.equal(parseRequest(Buffer.from([1, 0])), null);
  const fresh = freshRequest(REQUEST);
  assert.equal(fresh.cookie, null);
  assert.equal(fresh.version, REQUEST.version);
  assert.notDeepEqual(fresh.nonce, REQUEST.nonce);
});

test("the numbers a client of any version reads its refusal by stay where they are", () => {
  assert.equal(WIRE.header, 3);
  assert.equal(WIRE.error, 2);
  assert.ok(WIRE.cookie > 0);
});

test("an answer is told by its first bytes", () => {
  assert.deepEqual(readAnswer(COOKIE), { kind: "cookie", cookie: Buffer.alloc(16, 9) });
  assert.deepEqual(readAnswer(Buffer.from([3, 0, 0, 0, 0, 2, 1, 0x31, 0x2e, 0x30, 0])), { kind: "error", error: "WRONGVERSION", text: "1.0" });
  assert.equal(readAnswer(Buffer.from([3, 0, 0, 0, 0, 0, 77])).kind, "slot");
  assert.equal(readAnswer(Buffer.from([4, 9])).kind, "other");
});

test("the Huffman table holds every byte once, and a coded datagram is read by it", () => {
  const codes = new Map();
  const walk = (node, bits) => (typeof node === "number" ? codes.set(node, bits) : node.forEach((n, i) => walk(n, [...bits, i])));
  walk(huffmanTree(), []);
  assert.equal(codes.size, 256);
  const text = Buffer.from("a refusal"), bits = [...text].flatMap((b) => codes.get(b));
  const coded = Buffer.alloc(1 + Math.ceil(bits.length / 8));
  coded[0] = (coded.length - 1) * 8 - bits.length;
  bits.forEach((bit, i) => { coded[1 + (i >> 3)] |= bit << (i & 7); });
  assert.deepEqual(decodeDatagram(coded), text);
  assert.deepEqual(decodeDatagram(encodeDatagram(text)), text);
  assert.equal(decodeDatagram(Buffer.alloc(0)).length, 0);
});

test("a raw client asks again with its cookie, and a relay drops, repeats and injects", async (t) => {
  const server = dgram.createSocket("udp4"), got = [], open = [server];
  t.after(() => open.forEach((s) => s.close()));
  await new Promise((r) => server.bind(0, "127.0.0.1", r));
  server.on("message", (data, from) => {
    const request = parseRequest(decodeDatagram(data));
    got.push(request);
    const known = request.cookie.equals(Buffer.alloc(16, 9));
    server.send(encodeDatagram(known ? Buffer.from([3, 0, 0, 0, 0, 0, 77]) : COOKIE), from.port, from.address);
  });
  const port = server.address().port;
  const raw = await RawClient.open(port);
  open.push(raw);
  assert.equal((await raw.connect(REQUEST)).kind, "slot");
  assert.equal(got.length, 2);
  assert.equal(await raw.next(undefined, 20), null);

  const relay = await Relay.open(port);
  open.push(relay);
  const behind = await RawClient.open(Number(relay.address.split(":")[1]));
  open.push(behind);
  relay.toClient = () => 0;
  assert.equal(await behind.ask(buildRequest(REQUEST), 50), null);
  assert.deepEqual(relay.request, REQUEST);
  relay.toClient = null;
  relay.toServer = () => 2;
  const before = got.length;
  assert.equal((await behind.ask(buildRequest({ ...REQUEST, cookie: Buffer.alloc(16, 9) }))).kind, "slot");
  relay.inject(buildRequest(REQUEST));
  await new Promise((r) => setTimeout(r, 50));
  assert.equal(got.length, before + 3);
});

test("the logs say who was taken in, who left and why a client was refused", () => {
  assert.equal(slotsTaken("Connect (v1.0): 127.0.0.2:5\r\nConnecting to 1\nConnect (v1.0-x (a)): 127.0.0.3:6\n"), 2);
  assert.equal(leavesIn("SES leave account=ab saved=1\nSES enter player=0 account=ab saved=1\n"), 1);
  assert.equal(whyRefused("Too many connections from your IP."), "toomany");
  assert.equal(whyRefused("Server is full."), "full");
  assert.equal(whyRefused("Joining on a new one instead."), "spare");
  assert.equal(whyRefused("Connected!"), null);
});

test("a game's pace is judged between a sample's asking and its answer", () => {
  const at = (asked, answered, tic) => ({ asked, answered, tic });
  assert.equal(offPace([at(0, 500, 100), at(1000, 1010, 134), at(2000, 2010, 169)]), 0);
  assert.ok(Math.abs(offPace([at(0, 0, 100), at(1000, 1000, 125)]) - 10) < 0.001);
  assert.ok(Math.abs(offPace([at(0, 0, 100), at(1000, 1000, 145)]) - 10) < 0.001);
});

test("no two senders share an address", () => {
  const all = Array.from({ length: 10000 }, (_, i) => loopback(i));
  assert.equal(new Set(all).size, all.length);
  assert.ok(all.every((a) => /^127\.[1-9]\d*\.\d+\.[1-9]\d*$/.test(a)));
});

test("every config has a case", () => {
  assert.deepEqual(CONFIGS.map((c) => c.name), ["rejoin", "hang", "early", "expire", "loss", "flood", "full", "refuse"]);
});
