// BridgeClient: an RPC/event connection to a running engine's native bridge (loopback NDJSON v2).
import net from "node:net";
import { drainLines, frameRequest, classify } from "./proto.mjs";
import { scaled, slowCvarScale, slowCvarsSet } from "./timeouts.mjs";

// [rc4l] Why a connection got no hello: the engine took it but never greeted it, which an older bridge also did to every client but its first.
export function helloTimeoutMessage(timeoutMs) {
  return `hello timeout: the engine took the connection but sent no hello within ${Math.round(timeoutMs / 100) / 10} s; it is still starting, hung (\`fuactl hang --port P\` says where), or an older build whose bridge serves one client at a time and is busy with another`;
}

// [rc4l] Why an rpc went unanswered: an engine in multi-second frames (a slaughter map catching up tics) answers only between them, and FUACTL_TIMEOUT_SCALE stretches every wait.
export function rpcTimeoutMessage(cmd, timeoutMs) {
  return `rpc timeout: ${cmd} got no answer within ${Math.round(timeoutMs / 100) / 10} s; an engine whose frames run seconds long answers only between them (FUACTL_TIMEOUT_SCALE=N stretches every wait), else \`fuactl hang --port P\` says where it is stuck`;
}

export class BridgeClient {
  constructor() {
    this.sock = null;
    this.buf = "";
    this.nextId = 1;
    this.pending = new Map();      // id -> {resolve, reject}
    this.eventHandlers = [];       // (event, data) => void
    this.hello = null;
    this._helloWaiters = [];
    this.slowCvars = {};
  }

  // [Doruk-Aksoy] Records cvars the engine holds, from its launch or a console line, so waits on it stretch while a slow one is on (SLOW_CVARS).
  noteCvars(cvars) {
    Object.assign(this.slowCvars, cvars);
  }

  // [Doruk-Aksoy] A timeout in milliseconds for this engine: FUACTL_TIMEOUT_SCALE's, stretched again by the slow cvars it holds.
  scaled(ms) {
    return Math.round(scaled(ms) * slowCvarScale(this.slowCvars));
  }

  connect(port, { host = "127.0.0.1", token = null, timeoutMs = scaled(8000) } = {}) {
    return new Promise((resolve, reject) => {
      const to = setTimeout(() => reject(new Error(`connect timeout on ${host}:${port}`)), timeoutMs);
      this.sock = net.createConnection({ host, port }, () => {
        clearTimeout(to);
        if (token) this.sock.write(frameRequest(0, "auth", { token }));
        resolve(this);
      });
      this.sock.on("error", (e) => { clearTimeout(to); reject(e); });
      this.sock.setEncoding("utf8");
      this.sock.on("data", (chunk) => this._onData(chunk));
      this.sock.on("close", () => {
        for (const { reject: rj } of this.pending.values()) rj(new Error("bridge closed"));
        this.pending.clear();
      });
    });
  }

  _onData(chunk) {
    this.buf += chunk;
    const { messages, rest } = drainLines(this.buf);
    this.buf = rest;
    for (const msg of messages) {
      const kind = classify(msg);
      if (kind === "hello") {
        this.hello = msg;
        for (const w of this._helloWaiters) w(msg);
        this._helloWaiters = [];
      } else if (kind === "event") {
        for (const h of this.eventHandlers) h(msg.event, msg.data || {});
      } else if (kind === "response") {
        const p = this.pending.get(msg.id);
        if (p) {
          this.pending.delete(msg.id);
          if (msg.ok) p.resolve(msg.result);
          else p.reject(new Error(msg.error || "rpc error"));
        }
      }
    }
  }

  waitHello(timeoutMs = scaled(8000)) {
    if (this.hello) return Promise.resolve(this.hello);
    return new Promise((resolve, reject) => {
      const to = setTimeout(() => reject(new Error(helloTimeoutMessage(timeoutMs))), timeoutMs);
      this._helloWaiters.push((m) => { clearTimeout(to); resolve(m); });
    });
  }

  onEvent(fn) { this.eventHandlers.push(fn); return () => { const i = this.eventHandlers.indexOf(fn); if (i >= 0) this.eventHandlers.splice(i, 1); }; }

  rpc(cmd, args, timeoutMs = this.scaled(8000)) {
    if (cmd === "console.exec") this.noteCvars(slowCvarsSet(args?.text));
    const id = this.nextId++;
    return new Promise((resolve, reject) => {
      const to = setTimeout(() => { this.pending.delete(id); reject(new Error(rpcTimeoutMessage(cmd, timeoutMs))); }, timeoutMs);
      this.pending.set(id, {
        resolve: (r) => { clearTimeout(to); resolve(r); },
        reject: (e) => { clearTimeout(to); reject(e); },
      });
      this.sock.write(frameRequest(id, cmd, args));
    });
  }

  // Wait for a specific event once.
  waitEvent(name, timeoutMs = scaled(15000)) {
    return new Promise((resolve, reject) => {
      const to = setTimeout(() => reject(new Error(`event timeout: ${name}`)), timeoutMs);
      const h = (event, data) => {
        if (event === name) {
          clearTimeout(to);
          this.eventHandlers = this.eventHandlers.filter((x) => x !== h);
          resolve(data);
        }
      };
      this.eventHandlers.push(h);
    });
  }

  close() { if (this.sock) this.sock.destroy(); }
}
