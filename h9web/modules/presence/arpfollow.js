// arpfollow.js -- players tagged to a leader follow him into his own game. docs\ARP_TAGS.txt and docs\ARP_GATE.txt are the guides.
//
// A leader who goes through a city's gate into an adventure of his OWN game (a map he picked, or Join random with nothing open)
// takes along those tagged to him (ARP_H9Tags). The server he leaves says who they are, and his own game lets them in through the
// relay, the way a ship's crew comes into the pilot's own game (arpspace.js):
//
//   POST /api/presence/arp/follow     { id, slot, followers: ["c<character>", ...] }
//       The leaving server's call, signed as all of arp.js's. The leader is the player of id and slot; each follower is a character
//       that this server holds, of another account. For FOLLOW_SECONDS each of them may come into the leader's own game.
//       Answers { ok, followers: <how many>, leader: "a<account>" }.
//   POST /api/presence/arp/my/follow  {}
//       A follower's own game asks with its link token (lib\link.js) as a Bearer. It answers 200 and plain text, a line of quoted
//       words, those of my/join (arpspace.js), which the engine reads the same way (cl_h9ships.c):
//       "H9JOIN" "1" "relay" "<relay>" "<flow>" "<key>" "<address>" "<whose game>" ["<password>"]   the leader's game is up: in through the relay,
//       with the password of that game when it runs a ship (arpspace.js)
//       "H9JOIN" "1" "wait" "<seconds>" "<why>"                                      not yet: ask again then
//       "H9JOIN" "1" "no" "<why>"
//     or "H9LINK" "1" "no": the token is nobody's.
//   POST /api/presence/arp/my/follow-web  {}
//       The same question from the page of a browser player, with the site's login (cookie and same-origin guard). The rules are my/follow's;
//       a game that takes no browser players, or that runs a ship, says no. Answers { state: "in", ticket, seconds, name }: the ticket is
//       lib/friendgames.js's; { state: "wait", seconds, why }; or { state: "no", why }.
//   POST /api/presence/arp/web/gone  { member: "c<character>" } or { id }, and { why: "left" | "kick" | "ban", minutes }
//       The leader's own game: that player is no longer in it. A browser player's way in ends with it. Who left (also when nothing is
//       said) or lost the line may come back for five minutes, on the follow that let them in. Who was kicked stays out for five
//       minutes, or until the leader takes them along again; who was banned for the ban's minutes, 0 without an end.
//
// The leader's own game is the game he runs on his own PC (enroll.js's listenOwner) that holds his character. While followers are
// expected it keeps havoc9.org's relay open: the claim of the leader's character there, and each renew of that game, say for how
// many seconds more (follow, follows; ARP_H9Central hands it to ARP_H9Ships). A follower who gets in comes as the character he played
// on the server he left (coming, for the list of characters), and his claim there ends his follow.

const FOLLOW_SECONDS = 300, MAX_FOLLOWERS = 7, SILENT_SECONDS = 25;
const MEMBER = /^c([1-9]\d{0,14})$/;
const CLIENT_ID = /^(?:[0-9a-f]{32}|[0-9a-z]{7})$/;

export function createArpFollow(c) {
  const { db, router, tx, HttpError, now, record, serverCall, slotOf, characterOrThrow, mustHold, leasedBy, accounts, limit, ipKey, peers, listenOwner, banned, friends, requireSession } = c;
  const q = {
    put: db.prepare(`INSERT INTO arp_follows (account_id, character_id, leader_id, leader_character, from_server, until) VALUES (?, ?, ?, ?, ?, ?)
      ON CONFLICT (account_id) DO UPDATE SET character_id = excluded.character_id, leader_id = excluded.leader_id,
      leader_character = excluded.leader_character, from_server = excluded.from_server, until = excluded.until`),
    of: db.prepare("SELECT * FROM arp_follows WHERE account_id = ? AND until >= ?"),
    expected: db.prepare("SELECT MAX(until) AS until FROM arp_follows WHERE leader_id = ? AND until >= ?"),
    character: db.prepare("SELECT * FROM arp_characters WHERE id = ?"),
    del: db.prepare("DELETE FROM arp_follows WHERE account_id = ?"),
    prune: db.prepare("DELETE FROM arp_follows WHERE until < ?"),
  };

  // A browser player who arrived: the follow that let them in, for the way back when they lose the line (friends.back)
  const arrived = new Map(); // account id -> { row, server }
  function followOf(accountId, t, browser) {
    const f = q.of.get(accountId, t);
    if (f || !browser) return f;
    const a = arrived.get(accountId);
    return a && (friends.back(a.server, accountId) || friends.has(a.server, accountId)) ? a.row : undefined;
  }

  const accountName = (id) => (accounts.getById(id) || {}).username || "your leader";

  // ---- the leaving server's call ----------------------------------------------------------------------------------------

  router.post("/api/presence/arp/follow", async (req, res, rc) => {
    const { server, body, account } = await serverCall(req, rc, { write: true });
    const list = Array.isArray(body.followers) ? body.followers : null;
    if (!list || !list.length || list.length > MAX_FOLLOWERS || list.some((m) => typeof m !== "string" || !MEMBER.test(m)))
      throw new HttpError(400, "bad_request", "followers: 1 to " + MAX_FOLLOWERS + " members, each \"c\" and a character's number.");
    const t = now();
    let n = 0;
    tx(() => {
      const lead = characterOrThrow(account, slotOf(body));
      mustHold(lead, server);
      for (const m of new Set(list)) {
        const ch = q.character.get(Number(MEMBER.exec(m)[1]));
        // somebody this server has in play, of another account
        if (!ch || ch.account_id === account.id || ch.lease_server !== server || banned(ch.account_id)) continue;
        q.put.run(ch.account_id, ch.id, account.id, lead.id, server, t + FOLLOW_SECONDS);
        if (friends) friends.pardon(account.id, ch.account_id); // kicked before, and taken along again
        n++;
      }
      if (n) record(account, lead, server, "follow", { followers: n });
    });
    rc.json(200, { ok: true, followers: n, leader: "a" + account.id });
  }, { csrf: false });

  // ---- a follower's own game --------------------------------------------------------------------------------------------

  const word = (v) => '"' + String(v === null || v === undefined ? "" : v).replace(/"/g, "'").replace(/[^\x20-\x7e]/g, "?").slice(0, 200) + '"';
  const line = (...words) => words.map(word).join(" ") + "\n";
  const answer = (rc, text) => rc.send(200, text, "text/plain; charset=utf-8", { "Cache-Control": "no-store" });

  // The account whose game asks, or null.
  async function player(req, rc) {
    limit("gameCallsPerIp", ipKey(rc.ip));
    const m = /^Bearer ([A-Za-z0-9_-]{43})$/.exec(String(req.headers.authorization || ""));
    const account = m && typeof accounts.byLinkToken === "function" ? accounts.byLinkToken(m[1]) : null;
    if (!account || (typeof accounts.isBanned === "function" && accounts.isBanned(account))) return null;
    limit("gameCallsPerAccount", String(account.id));
    return account;
  }

  // How that account gets into its leader's game now: the words of the answer. browser: the page of a browser player asks, and gets a
  // ticket in place of the relay's words
  function way(account, t, browser = null) {
    const no = (why) => ["no", why];
    if (banned(account.id)) return no("Your account is banned.");
    const f = followOf(account.id, t, browser);
    if (!f) return no("Your leader's game is not open to you now.");
    const leader = accountName(f.leader_id);
    const lead = q.character.get(f.leader_character);
    if (!lead) {
      q.del.run(account.id);
      return no(leader + "'s character is gone.");
    }
    // his own game holds his character once it is up
    const holder = leasedBy(lead, t);
    if (!holder || holder === f.from_server || listenOwner(holder) !== f.leader_id) return ["wait", 5, "Waiting for " + leader + "'s game"];
    // kicked or banned there (service.js bar): the relay lets them in by no way
    const out = friends ? friends.barred(holder, account.id) : "";
    if (out) return no(out === "banned" ? leader + " has banned you from their games." : leader + " has removed you. You can come again when they take you along again.");
    const quiet = peers ? peers.silent(holder) : null;
    if (quiet !== null && quiet > SILENT_SECONDS) return ["wait", 5, leader + "'s game does not answer"];
    if (browser) return webWay(account, f, holder, leader, browser);
    const r = peers && peers.carries(holder) ? peers.joinServer(holder, { id: account.id, name: account.username }, account.username) : null;
    if (!r) return ["wait", 5, "Waiting for " + leader + "'s game to let you in"];
    record(account, q.character.get(f.character_id), holder, "follow_join", { leader: f.leader_id });
    const pw = c.relayPassword ? c.relayPassword(holder) : "";
    return ["relay", r.udp, r.flow, r.key, r.server, leader, ...(pw ? [pw] : [])];
  }

  function webWay(account, f, holder, leader, browser) {
    const g = friends.gameOf(holder, account.id);
    if (!g.ok && g.error === "no-browsers") return ["no", leader + "'s game takes no browser players."];
    if (!g.ok && g.error === "full") return ["no", leader + "'s game has no room for another browser player."];
    if (!g.ok && g.error === "day-cap") return ["no", leader + "'s game has no traffic left for browser players today."];
    if (!g.ok) return ["wait", 5, "Waiting for " + leader + "'s game to let you in"];
    if (c.relayPassword && c.relayPassword(holder)) return ["no", leader + " flies a ship. Ships need the downloaded game: havoc9.org/downloads"];
    if (friends.tooMany(account.id)) return ["wait", 10, "Too many tries. Waiting a moment"];
    const m = friends.mint({ account, tokenHash: browser.tokenHash, pass: g.pass, label: account.username });
    if (!m) return ["wait", 5, "Waiting for " + leader + "'s game to let you in"];
    record(account, q.character.get(f.character_id), holder, "follow_join", { leader: f.leader_id, web: 1 });
    return ["in", m.ticket, m.seconds, leader];
  }

  if (friends && requireSession) router.post("/api/presence/arp/my/follow-web", requireSession(async (req, res, rc) => {
    limit("gameCallsPerIp", ipKey(rc.ip));
    limit("gameCallsPerAccount", String(rc.account.id));
    const send = (o) => rc.json(200, o, { "Cache-Control": "no-store" });
    if (!friends.isOpen()) return send({ state: "no", why: "Browser players cannot follow into a player's own game now." });
    if (friends.staff(rc.account)) return send({ state: "no", why: "Moderators and admins cannot follow into a player's own game in the browser. The downloaded game can: havoc9.org/downloads" });
    let out;
    tx(() => { out = way(rc.account, now(), { tokenHash: rc.session.token_hash }); });
    if (out[0] === "in") return send({ state: "in", ticket: out[1], seconds: out[2], name: out[3] });
    send(out[0] === "wait" ? { state: "wait", seconds: out[1], why: out[2] } : { state: "no", why: out[1] });
  }));

  // A game ends only the ways into itself, and only of who is or was in it by one (service.js webGone). It can name any number, so the
  // answer is the same whether somebody has it or not
  if (friends) router.post("/api/presence/arp/web/gone", async (req, res, rc) => {
    const { server, body } = await serverCall(req, rc, { write: true, player: false });
    let id = null;
    if (typeof body.member === "string" && MEMBER.test(body.member)) {
      const ch = q.character.get(Number(MEMBER.exec(body.member)[1]));
      id = ch ? ch.account_id : null;
    } else if (typeof body.id === "string" && CLIENT_ID.test(body.id.toLowerCase()) && accounts.clientIdIndex) {
      // by the id alone: who was kicked is not in game there any more
      id = accounts.clientIdIndex(server).get(body.id.toLowerCase()) ?? null;
    } else throw new HttpError(400, "bad_request", "member or id.");
    const why = body.why === undefined ? "left" : body.why, minutes = body.minutes === undefined ? 0 : body.minutes;
    if (!["left", "kick", "ban"].includes(why) || !Number.isInteger(minutes) || minutes < 0) throw new HttpError(400, "bad_request", "why: left, kick or ban; minutes: a whole number.");
    const done = () => rc.json(200, { ok: true });
    if (id === null) return done();
    if (why !== "left") {
      const f = q.of.get(id, now());
      if (f && f.leader_id === listenOwner(server)) q.del.run(id);
      const a = arrived.get(id);
      if (a && a.server === server) arrived.delete(id);
    }
    friends.gone(server, { id, name: accountName(id) }, { why, minutes });
    done();
  }, { csrf: false });

  router.post("/api/presence/arp/my/follow", async (req, res, rc) => {
    const account = await player(req, rc);
    if (!account) return answer(rc, line("H9LINK", 1, "no"));
    let out;
    tx(() => { out = way(account, now()); });
    answer(rc, line("H9JOIN", 1, ...out));
  }, { csrf: false });

  // ---- what arp.js asks -------------------------------------------------------------------------------------------------

  return {
    // for the list of characters: the one he played on the server he left, when this game is his leader's own
    coming(account, server, t) {
      const f = followOf(account.id, t, friends && friends.has(server, account.id));
      return f && listenOwner(server) === f.leader_id ? f.character_id : null;
    },
    // for a claim: this player is in that game through a browser's way in (lib/friendgames.js), which no player can claim or hide
    web: (account, server) => !!friends && friends.has(server, account.id),
    // for a claim: a follower who is in his leader's game has arrived
    arrive(account, server, t) {
      const f = q.of.get(account.id, t);
      if (!f || listenOwner(server) !== f.leader_id) return;
      if (friends && friends.has(server, account.id)) arrived.set(account.id, { row: f, server });
      q.del.run(account.id);
    },
    // for the claim of the leader's character and the renews of his own game: the seconds that followers are still expected, 0 none
    expected(server, t) {
      const owner = listenOwner(server);
      const r = owner ? q.expected.get(owner, t) : null;
      return r && r.until ? Math.max(1, r.until - t) : 0;
    },
    sweep(t) {
      q.prune.run(t);
    },
  };
}
