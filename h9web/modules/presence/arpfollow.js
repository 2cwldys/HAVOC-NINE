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
//
// The leader's own game is the game he runs on his own PC (enroll.js's listenOwner) that holds his character. While followers are
// expected it keeps havoc9.org's relay open: the claim of the leader's character there, and each renew of that game, say for how
// many seconds more (follow, follows; ARP_H9Central hands it to ARP_H9Ships). A follower who gets in comes as the character he played
// on the server he left (coming, for the list of characters), and his claim there ends his follow.

const FOLLOW_SECONDS = 300, MAX_FOLLOWERS = 7, SILENT_SECONDS = 25;
const MEMBER = /^c([1-9]\d{0,14})$/;

export function createArpFollow(c) {
  const { db, router, tx, HttpError, now, record, serverCall, slotOf, characterOrThrow, mustHold, leasedBy, accounts, limit, ipKey, peers, listenOwner, banned } = c;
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

  // How that account gets into its leader's game now: the words of the answer.
  function way(account, t) {
    const no = (why) => ["no", why];
    if (banned(account.id)) return no("Your account is banned.");
    const f = q.of.get(account.id, t);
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
    const quiet = peers ? peers.silent(holder) : null;
    if (quiet !== null && quiet > SILENT_SECONDS) return ["wait", 5, leader + "'s game does not answer"];
    const r = peers && peers.carries(holder) ? peers.joinServer(holder, { id: account.id, name: account.username }, account.username) : null;
    if (!r) return ["wait", 5, "Waiting for " + leader + "'s game to let you in"];
    record(account, q.character.get(f.character_id), holder, "follow_join", { leader: f.leader_id });
    const pw = c.relayPassword ? c.relayPassword(holder) : "";
    return ["relay", r.udp, r.flow, r.key, r.server, leader, ...(pw ? [pw] : [])];
  }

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
      const f = q.of.get(account.id, t);
      return f && listenOwner(server) === f.leader_id ? f.character_id : null;
    },
    // for a claim: a follower who is in his leader's game has arrived
    arrive(account, server, t) {
      const f = q.of.get(account.id, t);
      if (f && listenOwner(server) === f.leader_id) q.del.run(account.id);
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
