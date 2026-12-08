// arpfactions.js -- the factions that players make, in HAVOC 9's central roleplay store (arp.js): the same name, ranks,
// members and bank on every central server. docs\ARP_CENTRAL.txt is the guide.
//
// A ship is held by one server, because everything about it happens where it is. A faction's members are on many servers at
// once, so no server holds one: the books are here alone, and a game server asks for each change.
//
// The change (op). It travels in the save of the player who makes it (arpships.js, the commit):
//   { ..., seen: 4, op: { n: 5, do: "take", amount: 500 } }
// and is done in the same step as that save. Its answer stands beside the save's:
//   { ..., op: { n: 5, ok: true, delta: 500, faction: 100001 } }     or ok: false with error and message
// and the factions it changed are in the commit's answer, "factions", as they are now.
//   found   { name, amount }            amount: the fee
//   invite  { member }                  somebody in play on the same server, for five minutes
//   join    { faction }                 with such an invitation
//   leave   {}
//   dismiss { member }
//   rank    { member, was, to }
//   leader  { member }
//   right   { rank, was, rights }       was: the rank's name as the server knows it
//   rname   { rank, was, name }
//   rnew    { name }
//   rdel    { rank, was }
//   rpay    { rank, was, pay }          what the rank gets on a payday, the leader's own too
//   pay     { amount }                  into the faction's bank
//   take    { amount }                  out of it
//   wage    {}                          a payday of who sends it: out of the bank, as much as the rank's pay is here
//   plaque  { hidden }                  the leader: 1, nobody but the members sees the faction on a member's plaque; 0, it is shown
//   self    { hidden }                  any member: the same for the own plaque, for as long as that membership lasts
//   end     { name }                    the faction is no more, its bank goes to the leader
// and one that is about no faction, for a player who pays somebody who is not in the game (ARP_Core, a property that is sold):
//   owe     { to, amount }              to: "c" and the character's number. It is in that bank account when the character is loaded next
//
// The money. What an op costs (found, pay, owe: amount) is gone from the player already, in the save it travels in. delta is what
// the player gets: taken out of the bank, or given back because the op was refused. It is in the character's bank account
// here at once; the game server adds it when the answer comes, and says so with seen, the number of the last op whose answer it
// has. A save with a lower seen was written without the delta, so it is added to it. So an answer that is lost, a server
// that dies or a player who leaves at that moment neither loses nor doubles the money. An op that is sent again (the same n)
// is not done again: its answer is given again. A claim loads the character with everything in it, and answers n.
//
// A payday. The server says only that it is one. Who is a member, the rank, its pay and the bank are read here, the bank has the
// whole pay or nothing is paid, and nobody is paid twice within PAYDAY_SECONDS, on whatever server. Whether the member's job is
// one of the Republic's or the Insurrection's, which are not paid by a faction, only the game server knows.
//
// What a server knows. The claim answers the character's faction. A renew names the factions the server knows with the rev it
// has of each, { factions: [[100001, 7]] }, and is answered with those that changed, or { id, gone: true }.
//
// The list of all factions, for the page that names them. Read only, a page at a time; next is 0 on the last one:
//   POST /api/presence/arp/factions { from: 0 } -> { all: 3, next: 0, factions: [[100001, "Rust & Co.", 5, "the leader's name"]] }
//
// The numbers begin at 100001: the factions of a server's own database (ARP_H9Factions) have the low ones, so that a town or a
// ship never takes one for the other.

const NAME = /^[A-Za-z0-9'.&-]+(?: [A-Za-z0-9'.&-]+)*$/;
const RANKS = 6, MEMBERS = 100, BANK = 2000000000, INVITE_SECONDS = 300, RENEW_MOST = 12, RENEW_KNOWN = 250;
const PAY = 30000; // the most a rank is paid on a payday
const PAYDAY_SECONDS = 3300; // a payday comes every 60 minutes (arp_h9_payday); 5 of them are for a save that comes sooner than the one before. A server with shorter paydays pays at the first one after it
const LIST_PAGE = 64, LIST_MOST = 256; // of the list of all factions: in one answer, and in all
const INVITE = 1, PEOPLE = 2, MONEY = 4, SHIPS = 8, ALL = 31; // ApolloRP_H9Teams.inc, FACTION_*
const FIRST = [{ name: "Leader", rights: ALL }, { name: "Officer", rights: INVITE | PEOPLE | SHIPS }, { name: "Member", rights: SHIPS }]; // the ranks of a new faction
// the titles of the built-in sides
const TAKEN = ["middle sea republic", "insurrection", "proletarian", "proletarians", "factions", "insurgency", "civilian", "administration", "ministry of defense", "medical division",
  "labor protection", "consolidated labor protection", "insurgent headquarters"];

class Refused extends Error {
  constructor(code, message) {
    super(message);
    this.code = code;
  }
}

export function createArpFactions(c) {
  const { db, router, tx, HttpError, now, whole, iso, record, siteAdmin, audit, serverCall } = c;
  const q = {
    byId: db.prepare("SELECT * FROM arp_factions WHERE id = ?"),
    byName: db.prepare("SELECT id FROM arp_factions WHERE gone = 0 AND name = ? COLLATE NOCASE"),
    add: db.prepare("INSERT INTO arp_factions (name, created_at, updated_at) VALUES (?, ?, ?)"),
    touch: db.prepare("UPDATE arp_factions SET rev = rev + 1, updated_at = ? WHERE id = ?"),
    bank: db.prepare("UPDATE arp_factions SET bank = ? WHERE id = ?"),
    name: db.prepare("UPDATE arp_factions SET name = ? WHERE id = ?"),
    hide: db.prepare("UPDATE arp_factions SET hidden = ? WHERE id = ?"),
    memberHide: db.prepare("UPDATE arp_faction_members SET hidden = ? WHERE character_id = ?"),
    gone: db.prepare("UPDATE arp_factions SET gone = 1, bank = 0 WHERE id = ?"),
    ranks: db.prepare("SELECT pos, name, rights, pay FROM arp_faction_ranks WHERE faction_id = ? ORDER BY pos"),
    ranksClear: db.prepare("DELETE FROM arp_faction_ranks WHERE faction_id = ?"),
    rankAdd: db.prepare("INSERT INTO arp_faction_ranks (faction_id, pos, name, rights, pay) VALUES (?, ?, ?, ?, ?)"),
    member: db.prepare("SELECT m.*, c.name FROM arp_faction_members m JOIN arp_characters c ON c.id = m.character_id WHERE m.character_id = ?"),
    members: db.prepare("SELECT m.*, c.name FROM arp_faction_members m JOIN arp_characters c ON c.id = m.character_id WHERE m.faction_id = ? ORDER BY m.rank, c.name, m.character_id"),
    memberAdd: db.prepare("INSERT INTO arp_faction_members (character_id, faction_id, rank, joined_at) VALUES (?, ?, ?, ?)"),
    memberRank: db.prepare("UPDATE arp_faction_members SET rank = ? WHERE character_id = ?"),
    memberDel: db.prepare("DELETE FROM arp_faction_members WHERE character_id = ?"),
    membersClear: db.prepare("DELETE FROM arp_faction_members WHERE faction_id = ?"),
    ranksDown: db.prepare("UPDATE arp_faction_members SET rank = rank - 1 WHERE faction_id = ? AND (rank > ? OR rank >= ?)"),
    leaderless: db.prepare("SELECT * FROM arp_factions f WHERE gone = 0 AND NOT EXISTS (SELECT 1 FROM arp_faction_members m WHERE m.faction_id = f.id AND m.rank = 0)"),
    nextLeader: db.prepare("SELECT character_id FROM arp_faction_members WHERE faction_id = ? ORDER BY rank, joined_at, character_id LIMIT 1"),
    invite: db.prepare("INSERT INTO arp_faction_invites (faction_id, character_id, until) VALUES (?, ?, ?) ON CONFLICT (faction_id, character_id) DO UPDATE SET until = excluded.until"),
    invited: db.prepare("SELECT 1 FROM arp_faction_invites WHERE faction_id = ? AND character_id = ? AND until >= ?"),
    invitesOff: db.prepare("DELETE FROM arp_faction_invites WHERE character_id = ? OR until < ?"),
    invitesOf: db.prepare("DELETE FROM arp_faction_invites WHERE faction_id = ?"),
    character: db.prepare("SELECT * FROM arp_characters WHERE id = ?"),
    opDone: db.prepare("UPDATE arp_characters SET bank = bank + ?, op_n = ?, op_delta = ?, op_answer = ? WHERE id = ?"),
    waged: db.prepare("UPDATE arp_characters SET wage_at = ? WHERE id = ?"),
    opSeen: db.prepare("UPDATE arp_characters SET op_delta = 0 WHERE id = ?"),
    owe: db.prepare("INSERT INTO arp_owed (member, amount, why, at) VALUES (?, ?, ?, ?)"),
    all: db.prepare("SELECT COUNT(*) AS n FROM arp_factions WHERE gone = 0"),
    list: db.prepare(`SELECT f.id, f.name, (SELECT COUNT(*) FROM arp_faction_members m WHERE m.faction_id = f.id) AS members,
      (SELECT c.name FROM arp_faction_members m JOIN arp_characters c ON c.id = m.character_id WHERE m.faction_id = f.id AND m.rank = 0 LIMIT 1) AS leader
      FROM arp_factions f WHERE f.gone = 0 ORDER BY members DESC, f.id LIMIT ? OFFSET ?`),
    find: db.prepare("SELECT * FROM arp_factions WHERE name LIKE ? ESCAPE '\\' ORDER BY gone, updated_at DESC LIMIT 200"),
  };

  const key = (id) => "c" + id;

  function view(f) {
    if (!f || f.gone === 1) return { id: f ? f.id : 0, gone: true };
    return { id: f.id, rev: f.rev, name: f.name, bank: f.bank, hidden: f.hidden, ranks: q.ranks.all(f.id).map((r) => [r.name, r.rights, r.pay]), members: q.members.all(f.id).map((m) => [key(m.character_id), m.name, m.rank, m.hidden]) };
  }

  const rights = (m) => (m.rank === 0 ? ALL : (q.ranks.all(m.faction_id)[m.rank] || { rights: 0 }).rights & ALL);

  // ---- the ops ------------------------------------------------------------------------------------------------------

  const refuse = (code, message) => {
    throw new Refused(code, message);
  };

  function cleanName(v, least, most) {
    if (typeof v !== "string" || v.length < least || v.length > most || !NAME.test(v)) refuse("bad_name", "A name has " + least + " to " + most + " letters, digits, spaces and - ' . &");
    return v;
  }

  function title(v, except = 0) {
    const name = cleanName(v, 3, 24);
    const other = q.byName.get(name);
    if (TAKEN.includes(name.toLowerCase()) || (other && other.id !== except)) refuse("taken", name + " is taken.");
    return name;
  }

  function putRanks(id, ranks) {
    q.ranksClear.run(id);
    ranks.forEach((r, i) => q.rankAdd.run(id, i, r.name, r.rights, r.pay || 0));
  }

  function finish(f, t) {
    q.membersClear.run(f.id);
    q.ranksClear.run(f.id);
    q.invitesOf.run(f.id);
    q.gone.run(f.id);
    q.touch.run(t, f.id);
  }

  // Who acts, the faction, and what the rank allows, read from the books at every op
  function mine(ch, right = 0) {
    const m = q.member.get(ch.id);
    if (!m) refuse("no_faction", "You are in no faction.");
    const f = q.byId.get(m.faction_id);
    if (right && !(rights(m) & right)) refuse("no_right", "Your rank may not do that.");
    return { m, f, ranks: q.ranks.all(f.id) };
  }

  function leads(ch) {
    const w = mine(ch);
    if (w.m.rank !== 0) refuse("no_right", "Only the leader can do that.");
    return w;
  }

  function target(f, member, above) {
    const o = /^c[1-9]\d{0,14}$/.test(String(member)) ? q.member.get(Number(member.slice(1))) : null;
    if (!o || o.faction_id !== f.id) refuse("no_member", "That person is not in the faction any more.");
    if (o.rank <= above) refuse("no_right", o.name + " stands as high as you, or higher.");
    return o;
  }

  function rankAt(w, op, least = 1) {
    const r = Number.isSafeInteger(op.rank) && op.rank >= least ? w.ranks[op.rank] : null;
    if (!r || r.name !== op.was) refuse("changed", "The ranks have changed in the meantime. Try again.");
    return r;
  }

  const ops = {
    found(ch, op, server, t) {
      if (q.member.get(ch.id)) refuse("in_one", "You are in a faction already.");
      const name = title(op.name);
      const id = Number(q.add.run(name, t, t).lastInsertRowid);
      putRanks(id, FIRST);
      q.memberAdd.run(ch.id, id, 0, t);
      q.invitesOff.run(ch.id, t);
      return { id, log: { name, fee: op.amount } };
    },
    invite(ch, op, server, t) {
      const { f } = mine(ch, INVITE);
      const o = /^c[1-9]\d{0,14}$/.test(String(op.member)) ? q.character.get(Number(op.member.slice(1))) : null;
      if (!o || o.lease_server !== server) refuse("not_here", "That person has left.");
      if (q.member.get(o.id)) refuse("in_one", o.name + " is in a faction already.");
      if (q.members.all(f.id).length >= MEMBERS) refuse("full", "A faction has at most " + MEMBERS + " members.");
      q.invite.run(f.id, o.id, t + INVITE_SECONDS);
      return { id: f.id, same: true, log: { member: op.member } };
    },
    join(ch, op, server, t) {
      const f = Number.isSafeInteger(op.faction) ? q.byId.get(op.faction) : null;
      if (!f || f.gone === 1 || !q.invited.get(f.id, ch.id, t)) refuse("not_invited", "That invitation has run out.");
      if (q.member.get(ch.id)) refuse("in_one", "You are in a faction already.");
      if (q.members.all(f.id).length >= MEMBERS) refuse("full", f.name + " is full.");
      q.memberAdd.run(ch.id, f.id, q.ranks.all(f.id).length - 1, t);
      q.invitesOff.run(ch.id, t);
      return { id: f.id, log: {} };
    },
    leave(ch) {
      const { m, f } = mine(ch);
      if (m.rank === 0) refuse("leader", "The leader cannot leave: make somebody else leader first, or end the faction.");
      q.memberDel.run(ch.id);
      return { id: f.id, log: {} };
    },
    dismiss(ch, op) {
      const { m, f } = mine(ch, PEOPLE);
      const o = target(f, op.member, m.rank);
      q.memberDel.run(o.character_id);
      return { id: f.id, log: { member: op.member } };
    },
    rank(ch, op) {
      const { m, f, ranks } = mine(ch, PEOPLE);
      const o = target(f, op.member, m.rank);
      if (o.rank !== op.was || !Number.isSafeInteger(op.to)) refuse("changed", o.name + "'s rank has changed in the meantime. Try again.");
      if (op.to <= m.rank || op.to >= ranks.length) refuse("no_right", "Your rank may not do that.");
      q.memberRank.run(op.to, o.character_id);
      return { id: f.id, log: { member: op.member, rank: [o.rank, op.to] } };
    },
    leader(ch, op) {
      const { f } = leads(ch);
      const o = target(f, op.member, 0);
      q.memberRank.run(1, ch.id);
      q.memberRank.run(0, o.character_id);
      return { id: f.id, log: { member: op.member } };
    },
    right(ch, op) {
      const w = leads(ch);
      const r = rankAt(w, op);
      if (!whole(op.rights, ALL)) refuse("bad_request", "rights: 0 to " + ALL + ".");
      const was = r.rights;
      r.rights = op.rights;
      putRanks(w.f.id, w.ranks);
      return { id: w.f.id, log: { rank: r.name, rights: [was, op.rights] } };
    },
    rname(ch, op) {
      const w = leads(ch);
      const r = rankAt(w, op);
      r.name = cleanName(op.name, 2, 20);
      putRanks(w.f.id, w.ranks);
      return { id: w.f.id, log: { rank: op.rank, name: [op.was, r.name] } };
    },
    rnew(ch, op) {
      const w = leads(ch);
      if (w.ranks.length >= RANKS) refuse("full", "A faction has at most " + RANKS + " ranks.");
      putRanks(w.f.id, [...w.ranks, { name: cleanName(op.name, 2, 20), rights: 0 }]);
      return { id: w.f.id, log: { name: op.name } };
    },
    // who had the rank gets the one below it, or the one above it when it was the lowest
    rdel(ch, op) {
      const w = leads(ch);
      rankAt(w, op);
      if (w.ranks.length <= 2) refuse("last", "A faction has at least two ranks.");
      w.ranks.splice(op.rank, 1);
      putRanks(w.f.id, w.ranks);
      q.ranksDown.run(w.f.id, op.rank, w.ranks.length);
      return { id: w.f.id, log: { rank: op.was } };
    },
    rpay(ch, op) {
      const w = leads(ch);
      const r = rankAt(w, op, 0);
      if (!whole(op.pay, PAY)) refuse("bad_pay", "A rank's pay is a number from 0 to " + PAY + ".");
      const was = r.pay;
      r.pay = op.pay;
      putRanks(w.f.id, w.ranks);
      return { id: w.f.id, log: { rank: r.name, pay: [was, op.pay] } };
    },
    wage(ch, op, server, t) {
      const { m, f, ranks } = mine(ch);
      const pay = ranks[m.rank] ? ranks[m.rank].pay : 0;
      if (!pay) refuse("no_pay", "Your rank is not paid.");
      if (t - ch.wage_at < PAYDAY_SECONDS) refuse("too_soon", "It is not payday yet.");
      if (pay > f.bank) refuse("not_enough", "The faction's bank has $" + f.bank + ".");
      if (ch.bank + pay > BANK) refuse("full", "Your bank account does not hold that much.");
      q.bank.run(f.bank - pay, f.id);
      q.waged.run(t, ch.id);
      return { id: f.id, delta: pay, log: { rank: ranks[m.rank].name, amount: pay, bank: f.bank - pay } };
    },
    plaque(ch, op) {
      const { f } = leads(ch);
      if (!whole(op.hidden, 1)) refuse("bad_request", "hidden: 0 or 1.");
      q.hide.run(op.hidden, f.id);
      return { id: f.id, log: { hidden: op.hidden } };
    },
    self(ch, op) {
      const { f } = mine(ch);
      if (!whole(op.hidden, 1)) refuse("bad_request", "hidden: 0 or 1.");
      q.memberHide.run(op.hidden, ch.id);
      return { id: f.id, log: { hidden: op.hidden } };
    },
    pay(ch, op) {
      const { f } = mine(ch);
      if (f.bank + op.amount > BANK) refuse("full", "The faction's bank does not hold that much.");
      q.bank.run(f.bank + op.amount, f.id);
      return { id: f.id, log: { amount: op.amount, bank: f.bank + op.amount } };
    },
    take(ch, op) {
      const { f } = mine(ch, MONEY);
      if (op.amount > f.bank) refuse("not_enough", "The faction's bank has $" + f.bank + ".");
      if (ch.bank + op.amount > BANK) refuse("full", "Your bank account does not hold that much.");
      q.bank.run(f.bank - op.amount, f.id);
      return { id: f.id, delta: op.amount, log: { amount: op.amount, bank: f.bank - op.amount } };
    },
    // a character that is no more: the sale stands, and nobody gets the money
    owe(ch, op, server, t) {
      if (typeof op.to !== "string" || !/^c[1-9]\d{0,14}$/.test(op.to) || op.to === key(ch.id)) refuse("bad_to", "That person cannot be paid.");
      const there = !!q.character.get(Number(op.to.slice(1)));
      if (there && op.amount) q.owe.run(op.to, op.amount, "property sold", t);
      return { id: 0, action: "owe", log: { to: op.to, amount: op.amount, ...(there ? {} : { gone: true }) } };
    },
    end(ch, op, server, t) {
      const { f } = leads(ch);
      if (typeof op.name !== "string" || op.name.toLowerCase() !== f.name.toLowerCase()) refuse("confirm", "That is not its name. Nothing has changed.");
      finish(f, t);
      return { id: f.id, delta: Math.max(0, Math.min(f.bank, BANK - ch.bank)), log: { name: f.name, bank: f.bank } };
    },
  };
  const COSTS = ["found", "pay", "owe"];
  const SUMS = ["pay", "take"];

  // What a save of the commit says about ops, checked before anything is written. bank: the character's bank account with
  // what its server does not know of yet. cost: what the op took out of the player's money, which is not money that is gone.
  function check(ch, b) {
    const seen = b.seen === undefined ? ch.op_n : b.seen;
    if (!whole(seen, 2 ** 40)) throw new HttpError(400, "bad_request", "seen: the number of the last op whose answer the server has.");
    const unseen = seen < ch.op_n ? ch.op_delta : 0;
    const op = b.op;
    if (op === undefined || op === null) return { bank: b.bank + unseen, seen, op: null, cost: 0 };
    if (typeof op !== "object" || !Number.isSafeInteger(op.n) || op.n < 1 || !Object.hasOwn(ops, op.do)) throw new HttpError(400, "bad_request", "op: its number n and what to do.");
    if ((COSTS.includes(op.do) || SUMS.includes(op.do)) && (!whole(op.amount, BANK) || (SUMS.includes(op.do) && !op.amount))) throw new HttpError(400, "bad_request", "op.amount: a whole number up to " + BANK + ".");
    return { bank: b.bank + unseen, seen, op, cost: op.n > ch.op_n && COSTS.includes(op.do) ? op.amount : 0 };
  }

  // After the save is written: the op, and the answer to it. changed: the factions it changed, by number.
  function run(account, id, k, server, t, changed) {
    const ch = q.character.get(id);
    if (k.seen >= ch.op_n && ch.op_delta) q.opSeen.run(ch.id);
    const op = k.op;
    if (!op) return null;
    if (op.n <= ch.op_n) {
      const a = op.n === ch.op_n && ch.op_answer ? JSON.parse(ch.op_answer) : { n: op.n, ok: false, error: "old", message: "That was done before.", delta: 0 };
      if (a.faction) changed.add(a.faction);
      return a;
    }
    let a;
    try {
      const r = ops[op.do](ch, op, server, t);
      if (r.id) {
        if (!r.same && op.do !== "end") q.touch.run(t, r.id);
        changed.add(r.id);
      }
      a = { n: op.n, ok: true, delta: r.delta || 0, ...(r.id ? { faction: r.id } : {}) };
      record(account, ch, server, r.action || "faction", r.id ? { do: op.do, faction: r.id, ...r.log } : r.log);
    } catch (e) {
      if (!(e instanceof Refused)) throw e;
      const m = op.do === "owe" ? null : q.member.get(ch.id);
      if (m) changed.add(m.faction_id);
      a = { n: op.n, ok: false, error: e.code, message: e.message, delta: COSTS.includes(op.do) ? op.amount : 0, ...(m ? { faction: m.faction_id } : {}) };
    }
    q.opDone.run(a.delta, op.n, a.delta, JSON.stringify(a), ch.id);
    return a;
  }

  // ---- what arp.js and arpships.js ask ------------------------------------------------------------------------------

  // The character is loaded with everything that is in its bank account
  const arrive = (ch) => q.opSeen.run(ch.id);

  function of(ch) {
    const m = q.member.get(ch.id);
    return { opN: q.character.get(ch.id).op_n, ...(m ? { faction: view(q.byId.get(m.faction_id)) } : {}) };
  }

  const leadsOne = (ch) => (q.member.get(ch.id) || { rank: -1 }).rank === 0;

  // The entry of a ship's crew that is about this character through its faction, when its rank may use the ships
  function crewKey(ch) {
    const m = q.member.get(ch.id);
    return m && rights(m) & SHIPS ? ["fac:" + m.faction_id] : [];
  }

  // Those of the factions a server knows that have changed since
  function news(known) {
    if (known === undefined) return {};
    if (!Array.isArray(known) || known.length > RENEW_KNOWN) throw new HttpError(400, "bad_request", "factions: at most " + RENEW_KNOWN + ", each [number, rev].");
    const out = [];
    for (const k of known) {
      if (!Array.isArray(k) || !Number.isSafeInteger(k[0]) || !Number.isSafeInteger(k[1])) throw new HttpError(400, "bad_request", "factions: [number, rev].");
      const f = q.byId.get(k[0]);
      if (f && f.gone === 0 && f.rev === k[1]) continue;
      out.push(f ? view(f) : { id: k[0], gone: true });
      if (out.length >= RENEW_MOST) break;
    }
    return { factions: out };
  }

  const views = (ids) => [...ids].map((id) => view(q.byId.get(id)));

  // A faction whose leader's character is gone: who stands highest leads it. Without members it ends.
  function heirs() {
    const t = now();
    tx(() => {
      for (const f of q.leaderless.all()) {
        const n = q.nextLeader.get(f.id);
        if (n) q.memberRank.run(0, n.character_id);
        if (n) q.touch.run(t, f.id);
        else finish(f, t);
        record(null, n ? { id: n.character_id } : null, null, "faction", { do: n ? "heir" : "ended", faction: f.id, name: f.name, bank: f.bank });
      }
    });
  }

  // ---- the list of all ------------------------------------------------------------------------------------------------

  router.post("/api/presence/arp/factions", async (req, res, rc) => {
    const { body } = await serverCall(req, rc, { write: false, player: false });
    const from = body.from === undefined ? 0 : body.from;
    if (!whole(from, LIST_MOST - 1)) throw new HttpError(400, "bad_request", "from: 0 to " + (LIST_MOST - 1) + ".");
    const all = q.all.get().n;
    const rows = q.list.all(Math.min(LIST_PAGE, LIST_MOST - from), from);
    const end = from + rows.length;
    rc.json(200, { ok: true, all, next: rows.length && end < Math.min(all, LIST_MOST) ? end : 0, factions: rows.map((f) => [f.id, f.name, f.members, f.leader || ""]) });
  }, { csrf: false });

  // ---- H9's site admins ---------------------------------------------------------------------------------------------

  function factionById(raw) {
    const f = /^\d{1,15}$/.test(String(raw)) ? q.byId.get(Number(raw)) : null;
    if (!f) throw new HttpError(404, "not_found", "No such faction.");
    return f;
  }

  function adminRecord(admin, f, what, detail) {
    record(null, null, null, "admin_edit", { by: admin.username, what: "faction " + what, faction: f.id, ...detail });
    if (audit) audit.record({ actor: admin, action: "arp.faction." + what, target: null, targetName: f.name, subject: "central ARP faction " + f.id, detail: JSON.stringify(detail) });
  }

  router.get("/api/presence/arp/admin/factions", siteAdmin(async (req, res, rc) => {
    const like = "%" + String(rc.query.get("q") || "").trim().slice(0, 64).replace(/[\\%_]/g, (x) => "\\" + x) + "%";
    rc.json(200, { ok: true, factions: q.find.all(like).map((f) => {
      const m = q.members.all(f.id);
      return { id: f.id, name: f.name, gone: f.gone === 1, bank: f.bank, members: m.length, leader: m.length ? m[0].name : null, created: iso(f.created_at), updated: iso(f.updated_at) };
    }) });
  }));

  router.get("/api/presence/arp/admin/factions/:id", siteAdmin(async (req, res, rc) => {
    const f = factionById(rc.params.id);
    rc.json(200, { ok: true, faction: { ...view(f), name: f.name, created: iso(f.created_at), updated: iso(f.updated_at) } });
  }));

  router.post("/api/presence/arp/admin/factions/:id/rename", siteAdmin(async (req, res, rc) => {
    const body = await rc.body();
    let f;
    tx(() => {
      f = factionById(rc.params.id);
      if (f.gone === 1) throw new HttpError(409, "gone", "That faction is no more.");
      let name;
      try {
        name = title(body.name, f.id);
      } catch (e) {
        if (e instanceof Refused) throw new HttpError(400, e.code, e.message);
        throw e;
      }
      q.name.run(name, f.id);
      q.touch.run(now(), f.id);
      adminRecord(rc.account, f, "rename", { before: f.name, after: name });
    });
    rc.json(200, { ok: true, faction: view(q.byId.get(f.id)) });
  }));

  // Its bank goes to the leader, into the bank account when that character is loaded next
  router.post("/api/presence/arp/admin/factions/:id/end", siteAdmin(async (req, res, rc) => {
    const body = await rc.body();
    tx(() => {
      const f = factionById(rc.params.id);
      if (f.gone === 1) throw new HttpError(409, "gone", "That faction is no more.");
      if (String(body.name || "") !== f.name) throw new HttpError(400, "confirm", "Type the faction's name to end it.");
      const t = now();
      const m = q.members.all(f.id);
      if (f.bank > 0 && m.length) q.owe.run(key(m[0].character_id), f.bank, "the bank of " + f.name, t);
      adminRecord(rc.account, f, "end", { bank: f.bank, members: m.map((x) => key(x.character_id)) });
      finish(f, t);
    });
    rc.json(200, { ok: true });
  }));

  return { check, run, arrive, of, leadsOne, crewKey, news, views, heirs, books: { view, title, cleanName, putRanks, Refused, RANKS, MEMBERS, BANK, PAY, ALL, FIRST } }; // books: arpadmin.js
}
