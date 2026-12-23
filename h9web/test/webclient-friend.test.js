// The web client's page and a friend's own game (havoc9.org/webclient/client.js, Module.friend): the page's own code, cut out of the file
// unchanged, with a made-up browser around it. The engine's part is played by hand.

import { describe, test } from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { fileURLToPath } from "node:url";

const src = fs.readFileSync(path.join(path.dirname(fileURLToPath(import.meta.url)), "..", "..", "havoc9.org", "webclient", "client.js"), "utf8").replace(/\r\n/g, "\n");
const cut = (a, b) => { const i = src.indexOf(a), j = src.indexOf(b, i); assert.ok(i >= 0 && j > i, "client.js has " + a); return src.slice(i, j); };
const CODE = cut("  const FRIEND_WHY = {", "  // The server browser's chain") + cut("  function motdOverlay() {", "  // The engine draws, and with that") + cut("  function wsUrl(", "    return net;\n") + "    return net;\n  }\n";
const AT = [240, 72, 57, 9, 0x6d, 0x38];
const SPLASH = { type: "image", image: "https://pictures.example/who.png", page: "", title: "" };

function page(answer = { ok: true, ticket: "T".repeat(43), name: "Neo's game" }) {
  const p = { pictures: [], sockets: [], posts: [], notes: [] };
  class Img { set src(v) { if (v) p.pictures.push(v); } }
  const el = () => ({ style: {}, className: "", setAttribute() {}, appendChild() {}, append() {}, addEventListener() {}, remove() {}, contains: () => false, querySelector: () => null, focus() {} });
  class WS { static OPEN = 1; static CONNECTING = 0; constructor(url) { this.url = url; this.readyState = 1; this.bufferedAmount = 0; this.out = []; p.sockets.push(this); } send(d) { this.out.push(d); } close() { this.readyState = 3; } }
  const make = new Function("location", "document", "window", "Image", "WebSocket", "fetch", "note", "command", "settings", "$", "status", "mod", "stopped", CODE + "\nreturn { friend, motd: motdOverlay(), net: relayNet('relay') };");
  Object.assign(p, make(new URL("https://havoc9.org/webclient/index.html"), { createElement: el, activeElement: null }, { addEventListener() {} }, Img, WS,
    async (url, o) => { p.posts.push([new URL(url).pathname, o.body]); return { status: 200, ok: true, json: async () => answer }; }, (t) => p.notes.push(t), () => {}, { relay: "relay" }, el, () => {}, {}, false));
  const heap = new Uint8Array(65536);
  p.net.heap = () => heap;
  p.fd = p.net.socket(2, 2);
  p.enter = async () => {
    const ws = p.sockets.at(-1);
    ws.onopen();
    ws.onmessage({ data: new Uint8Array(AT).buffer });
    p.friend.taken();
    heap.set([2, 0, AT[4], AT[5], ...AT.slice(0, 4)], 100);
    p.net.sendto(p.fd, 200, 4, 0, 100); // the engine's first packet: from now on its socket is the friend's game's
    return ws;
  };
  p.hostSends = (ws) => ws.onmessage({ data: new Uint8Array([...AT, 77]).buffer });
  p.engineReads = () => { let n = 0; while (p.net.recvfrom(p.fd, 1000, 2000, 0, 0, 0) >= 0) n++; return n; };
  return p;
}

describe("a friend's own game in the page", () => {
  test("no picture of the host's choice is fetched: in the game, after it closed, and until the engine is connected elsewhere", async () => {
    const p = page();
    await p.friend.invite("CODE");
    const ws = await p.enter();
    p.hostSends(ws);
    assert.equal(p.engineReads(), 1);
    assert.equal(p.motd.show(SPLASH), false);
    // sent just before the way closes, and not read yet: thrown away
    p.hostSends(ws);
    ws.onclose({ code: 4442 });
    assert.equal(p.engineReads(), 0);
    assert.equal(p.motd.show(SPLASH), false);
    p.friend.leave(); // the library has read "over"
    assert.equal(p.motd.show(SPLASH), false, "read before, shown after");
    assert.deepEqual(p.pictures, []);
    p.friend.elsewhere();
    p.motd.show(SPLASH);
    assert.deepEqual(p.pictures, [SPLASH.image], "another server's picture is shown again");
  });

  test("the ticket goes out once, as the first message, and is in no address and no note", async () => {
    const p = page();
    await p.friend.invite("CODE");
    const ws = await p.enter();
    assert.equal(ws.out[0], "T".repeat(43));
    assert.doesNotMatch(ws.url + p.notes.join(" ") + p.friend.state(), /TTTT/);
  });

  test("the library's command counts once for each invite of this page, and not for a server that sends it", async () => {
    const p = page();
    assert.equal(p.friend.asked(), false);
    await p.friend.invite("CODE");
    assert.equal(p.friend.asked(), true);
    assert.equal(p.friend.asked(), false);
  });

  test("the way back: after a lost line, not after a kick, not while in the game", async () => {
    const p = page();
    assert.equal(p.friend.back(), false);
    await p.friend.invite("CODE");
    let ws = await p.enter();
    assert.equal(p.friend.back(), false);
    ws.onclose({ code: 1006 });
    assert.equal(p.friend.state(), "over|The connection to this game was lost|1");
    p.friend.leave();
    assert.equal(p.friend.back(), true);
    await new Promise((r) => setTimeout(r, 5));
    assert.deepEqual(p.posts.at(-1), ["/api/p2p/web/invite", '{"code":"CODE"}']);
    ws = await p.enter();
    ws.onclose({ code: 4442 });
    assert.equal(p.friend.state(), "over|The host has removed you|");
    p.friend.leave();
    assert.equal(p.friend.back(), false);
  });
});
