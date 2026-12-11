// arpsquads.js -- squads: a leader's character and up to seven others, kept here for every central server, whether they are in
// play or not. On a central server a squad is what ARP_H9Tags' tags are: whoever is tagged to a leader is in his squad, the squad
// goes with him through gates and transporters, and its window lists the members by their characters' names and where they are.
// docs\ARP_TAGS.txt is the guide.
//
// The game servers' calls, signed as all of arp.js's; the character that asks must be held by that server:
//   POST /api/presence/arp/squad           { id, slot }               the squad of that character
//   POST /api/presence/arp/squad/join      { id, slot, leader }       it joins the squad of the leader, a character held by the same
//                                                                     server, which is made when he has none (he said yes in the game)
//   POST /api/presence/arp/squad/leave     { id, slot }               it leaves. A leader who leaves hands the lead to the member who has
//                                                                     been in it longest, and a squad of one is no more
//   POST /api/presence/arp/squad/kick      { id, slot, member }       the leader sends a member away, in play or not
//   POST /api/presence/arp/squad/lead      { id, slot, member }       the leader hands the lead to a member
// Each answers { ok, squad }: null, or { leader, members: [[member, name, where]] } in the order they joined, the leader among them.
// where: "" logged off, "here" held by the server that asks, or the name of the server that holds it. A member is "c" and the
// character's number, as in every central ARP call. Each change is one transaction, with its line in arp_log.
//
// A SHIP OF THE SQUAD. Whoever is in the same squad as a ship's owner is its guest, as with a guest pass (arpspace.js): he may come
// aboard it from the game's menu and play in the game that has it in open space. Its crew are on its deed, as before.

const MAX_SQUAD = 8;
const MEMBER = /^c([1-9]\d{0,14})$/;

export function createArpSquads({ db, router, tx, HttpError, now, record, serverCall, slotOf, characterOrThrow, mustHold, leasedBy, serverName }) {
  const q = {
    of: db.prepare("SELECT squad_id FROM arp_squad_members WHERE character_id = ?"),
    squad: db.prepare("SELECT * FROM arp_squads WHERE id = ?"),
    members: db.prepare(`SELECT m.character_id, c.name, c.lease_server, c.lease_until FROM arp_squad_members m JOIN arp_characters c
      ON c.id = m.character_id WHERE m.squad_id = ? ORDER BY m.at, m.character_id`),
    count: db.prepare("SELECT COUNT(*) AS n FROM arp_squad_members WHERE squad_id = ?"),
    make: db.prepare("INSERT INTO arp_squads (leader_id, at) VALUES (?, ?)"),
    add: db.prepare("INSERT INTO arp_squad_members (character_id, squad_id, at) VALUES (?, ?, ?)"),
    del: db.prepare("DELETE FROM arp_squad_members WHERE character_id = ?"),
    lead: db.prepare("UPDATE arp_squads SET leader_id = ? WHERE id = ?"),
    drop: db.prepare("DELETE FROM arp_squads WHERE id = ?"),
    character: db.prepare("SELECT * FROM arp_characters WHERE id = ?"),
    accountIn: db.prepare(`SELECT 1 FROM arp_squad_members m JOIN arp_characters c ON c.id = m.character_id WHERE c.account_id = ? AND m.squad_id = ?
      LIMIT 1`),
    // the ships whose owners are in a squad with a character of this account, not his own
    shipsOf: db.prepare(`SELECT s.* FROM arp_ships s WHERE s.state < 8 AND s.owner IN (SELECT 'c' || o.character_id FROM arp_squad_members m
      JOIN arp_characters c ON c.id = m.character_id JOIN arp_squad_members o ON o.squad_id = m.squad_id WHERE c.account_id = ?)
      AND s.owner NOT IN (SELECT 'c' || id FROM arp_characters WHERE account_id = ?) ORDER BY s.id`),
  };

  const squadOf = (ch) => {
    const r = q.of.get(ch.id);
    return r ? r.squad_id : 0;
  };

  function view(id, server, t) {
    const sq = id ? q.squad.get(id) : null;
    if (!sq) return null;
    const members = q.members.all(id).map((m) => {
      const at = leasedBy({ lease_server: m.lease_server, lease_until: m.lease_until }, t);
      return ["c" + m.character_id, m.name, !at ? "" : at === server ? "here" : serverName(at)];
    });
    return { leader: "c" + sq.leader_id, members };
  }

  // the character that asks, held by this server
  function asking(server, account, body) {
    const ch = characterOrThrow(account, slotOf(body));
    mustHold(ch, server);
    return ch;
  }

  function memberOf(text) {
    const m = MEMBER.exec(String(text === undefined || text === null ? "" : text));
    const ch = m ? q.character.get(Number(m[1])) : null;
    if (!ch) throw new HttpError(404, "no_member", "No such character.");
    return ch;
  }

  function leaderOrThrow(ch) {
    const id = squadOf(ch);
    const sq = id ? q.squad.get(id) : null;
    if (!sq || sq.leader_id !== ch.id) throw new HttpError(403, "not_leader", "Only the squad's leader does that.");
    return id;
  }

  // It leaves: the lead goes on to the member of longest standing, and a squad of one is no more
  function leave(ch, id) {
    const sq = q.squad.get(id);
    q.del.run(ch.id);
    const rest = q.members.all(id);
    if (rest.length < 2) q.drop.run(id);
    else if (sq.leader_id === ch.id) q.lead.run(rest[0].character_id, id);
  }

  router.post("/api/presence/arp/squad", async (req, res, rc) => {
    const { server, body, account } = await serverCall(req, rc, { write: false });
    const t = now();
    const ch = asking(server, account, body);
    rc.json(200, { ok: true, squad: view(squadOf(ch), server, t) });
  }, { csrf: false });

  router.post("/api/presence/arp/squad/join", async (req, res, rc) => {
    const { server, body, account } = await serverCall(req, rc, { write: true });
    const t = now();
    let out;
    tx(() => {
      const ch = asking(server, account, body);
      const lead = memberOf(body.leader);
      if (lead.id === ch.id) throw new HttpError(409, "self", "A character does not join itself.");
      if (leasedBy(lead, t) !== server) throw new HttpError(409, "not_here", "That leader is not in play on this server.");
      let id = squadOf(lead);
      if (id && q.squad.get(id).leader_id !== lead.id) throw new HttpError(409, "not_leader", "That character is in a squad it does not lead.");
      const mine = squadOf(ch);
      if (mine && mine === id) {
        out = view(id, server, t);
        return;
      }
      if (mine) throw new HttpError(409, "in_squad", "Leave your squad first.");
      if (id && q.count.get(id).n >= MAX_SQUAD) throw new HttpError(409, "full", "That squad is full: " + MAX_SQUAD + " with its leader.");
      if (!id) {
        id = Number(q.make.run(lead.id, t).lastInsertRowid);
        q.add.run(lead.id, id, t);
      }
      q.add.run(ch.id, id, t);
      record(account, ch, server, "squad_join", { squad: id, leader: lead.id });
      out = view(id, server, t);
    });
    rc.json(200, { ok: true, squad: out });
  }, { csrf: false });

  router.post("/api/presence/arp/squad/leave", async (req, res, rc) => {
    const { server, body, account } = await serverCall(req, rc, { write: true });
    tx(() => {
      const ch = asking(server, account, body);
      const id = squadOf(ch);
      if (!id) return;
      leave(ch, id);
      record(account, ch, server, "squad_leave", { squad: id });
    });
    rc.json(200, { ok: true, squad: null });
  }, { csrf: false });

  router.post("/api/presence/arp/squad/kick", async (req, res, rc) => {
    const { server, body, account } = await serverCall(req, rc, { write: true });
    const t = now();
    let out;
    tx(() => {
      const ch = asking(server, account, body);
      const id = leaderOrThrow(ch);
      const who = memberOf(body.member);
      if (who.id === ch.id || squadOf(who) !== id) throw new HttpError(404, "not_member", "That character is not in your squad.");
      leave(who, id);
      record(account, ch, server, "squad_kick", { squad: id, member: who.id });
      out = view(squadOf(ch), server, t);
    });
    rc.json(200, { ok: true, squad: out });
  }, { csrf: false });

  router.post("/api/presence/arp/squad/lead", async (req, res, rc) => {
    const { server, body, account } = await serverCall(req, rc, { write: true });
    const t = now();
    let out;
    tx(() => {
      const ch = asking(server, account, body);
      const id = leaderOrThrow(ch);
      const who = memberOf(body.member);
      if (who.id === ch.id || squadOf(who) !== id) throw new HttpError(404, "not_member", "That character is not in your squad.");
      q.lead.run(who.id, id);
      record(account, ch, server, "squad_lead", { squad: id, member: who.id });
      out = view(id, server, t);
    });
    rc.json(200, { ok: true, squad: out });
  }, { csrf: false });

  // Whether a character of this account is in the same squad as that member (a ship's owner)
  function sharesSquad(accountId, member) {
    const m = MEMBER.exec(String(member || ""));
    const r = m ? q.of.get(Number(m[1])) : null;
    return !!(r && q.accountIn.get(accountId, r.squad_id));
  }

  return { squadOf, view, sharesSquad, shipsOf: (accountId) => q.shipsOf.all(accountId, accountId) };
}
