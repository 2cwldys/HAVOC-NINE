'use strict';

// The proven account as include\h9_presence.inc gives it, relayed by h9_nodemod.amxx, with a
// mocked NodeMod API and a stand-in for the bridge's lines.

const test = require('node:test');
const assert = require('node:assert/strict');
const { H9Identity, createH9Identity } = require('..');
const { makeNodemod, makeTimers, hex, quietLogger, FL_FAKECLIENT, FL_PROXY } = require('./mock-nodemod');

const ID_A = '0123456789abcdef0123456789abcdef';
const ID_B = 'fedcba9876543210fedcba9876543210';

function setup(opts = {}) {
  const t = makeNodemod();
  const timers = makeTimers();
  const logger = quietLogger();
  if (opts.mapname) {
    t.nodemod.mapname = opts.mapname;
  }
  if (opts.before) {
    opts.before(t);
  }
  const h9 = new H9Identity({ nodemod: t.nodemod, timers, logger, now: timers.now });
  h9.start();
  if (!opts.mapname) {
    t.activate();
  }
  const s = {
    t,
    timers,
    logger,
    h9,
    events: [],
    get token() {
      return t.lastToken();
    },
    relay(rest, token) {
      return t.command('h9nm_relay ' + (token || t.lastToken()) + ' ' + rest);
    },
    ready(presence = 1) {
      return s.relay('ready 1.0 ' + presence);
    },
    acct(slot, account, name = '', roles = '', userid) {
      const u = userid === undefined ? t.userid(slot) : userid;
      return s.relay('acct ' + slot + ' ' + u + ' ' + account + ' ' + hex(name) + ' ' + hex(roles));
    },
  };
  h9.onAccountChanged((slot, account) => s.events.push([slot, account]));
  return s;
}

const human = (cid = ID_A) => ({ h9_clientid: cid, _h9idv: '1' });

// ---- the hello ------------------------------------------------------------------------------

test('a map start registers the relay command and says hello with a fresh 32-hex token', () => {
  const s = setup();
  assert.match(s.token, /^[0-9a-f]{32}$/);
  assert.equal(s.t.hellos(), 1);
  const first = s.token;
  s.t.deactivate();
  s.t.activate();
  assert.notEqual(s.token, first);
});

test('hello again at 2 s and 10 s while the bridge is silent, then one log line, then nothing', () => {
  const s = setup();
  s.timers.advance(2000);
  assert.equal(s.t.hellos(), 2);
  s.timers.advance(8000);
  assert.equal(s.t.hellos(), 3);
  s.timers.advance(5000);
  assert.equal(s.t.hellos(), 3);
  assert.equal(s.logger.lines.filter((l) => l.includes('did not answer')).length, 1);
});

test('no more hellos once the bridge answers', () => {
  const s = setup();
  s.ready();
  s.timers.advance(20000);
  assert.equal(s.t.hellos(), 1);
  assert.equal(s.h9.bridgeUp(), true);
  assert.equal(s.h9.bridgeVersion(), '1.0');
  assert.equal(s.h9.presenceLoaded(), true);
});

test('loaded while a map runs: takes the players there and says hello at once', () => {
  const s = setup({
    mapname: 'ts_bikini',
    before: (t) => {
      t.connect(3, human());
    },
  });
  assert.equal(s.t.hellos(), 1);
  s.ready();
  s.acct(3, 42, 'alice');
  assert.equal(s.h9.account(3), 42);
  // slot 3 counts as in game: it can be challenged
  assert.equal(s.h9.challenge(3, ID_A), true);
});

// ---- h9p_account, h9p_account_name, h9p_roles ---------------------------------------------------

test('nothing before the bridge: account 0, name and roles empty; the clientid is readable', () => {
  const s = setup();
  s.t.connect(1, human());
  assert.equal(s.h9.clientId(1), ID_A);
  assert.equal(s.h9.account(1), 0);
  assert.equal(s.h9.isProven(1), false);
  assert.equal(s.h9.accountName(1), '');
  assert.equal(s.h9.roles(1), '');
  assert.equal(s.h9.hasRole(1, 'member'), false);
  assert.equal(s.h9.identity(1), null);
});

test('an acct line gives the account, name and roles, and one accountChanged', () => {
  const s = setup();
  s.t.connect(1, human());
  s.ready();
  s.acct(1, 1234, 'Alice', 'h9_moderator,staff,member');
  assert.equal(s.h9.account(1), 1234);
  assert.equal(s.h9.isProven(1), true);
  assert.equal(s.h9.accountName(1), 'Alice');
  assert.equal(s.h9.roles(1), 'h9_moderator,staff,member');
  assert.deepEqual(s.h9.roleList(1), ['h9_moderator', 'staff', 'member']);
  assert.equal(s.h9.hasRole(1, 'staff'), true);
  assert.equal(s.h9.hasRole(1, 'owner'), false);
  assert.equal(s.h9.hasRole(1, 'staf'), false);
  assert.deepEqual(s.h9.identity(1), { slot: 1, account: 1234, name: 'Alice', roles: 'h9_moderator,staff,member' });
  assert.deepEqual(s.events, [[1, 1234]]);
  // the same again changes nothing
  s.acct(1, 1234, 'Alice', 'h9_moderator,staff,member');
  assert.equal(s.events.length, 1);
});

test('a rename or another role on the site: accountChanged with the same account', () => {
  const s = setup();
  s.t.connect(1, human());
  s.ready();
  s.acct(1, 7, 'old', 'member');
  s.acct(1, 7, 'new', 'member');
  s.acct(1, 7, 'new', 'member,staff');
  assert.deepEqual(s.events, [[1, 7], [1, 7], [1, 7]]);
  assert.equal(s.h9.accountName(1), 'new');
});

test('an account with no roles: roles "" and roleList []', () => {
  const s = setup();
  s.t.connect(1, human());
  s.ready();
  s.acct(1, 9, 'bob', '');
  assert.equal(s.h9.roles(1), '');
  assert.deepEqual(s.h9.roleList(1), []);
  assert.equal(s.h9.hasRole(1, 'member'), false);
});

test('account 0 from the bridge (h9_unlink, REVOKE, leaving): name and roles go too', () => {
  const s = setup();
  s.t.connect(1, human());
  s.ready();
  s.acct(1, 5, 'x', 'member');
  s.acct(1, 0, 'ignored', 'ignored');
  assert.equal(s.h9.account(1), 0);
  assert.equal(s.h9.accountName(1), '');
  assert.deepEqual(s.events, [[1, 5], [1, 0]]);
});

test('names with any character arrive intact (hex on the wire)', () => {
  const s = setup();
  s.t.connect(1, human());
  s.ready();
  const name = 'a"b;c\\d \u00e9\u4e2d';
  s.acct(1, 3, name, 'member');
  assert.equal(s.h9.accountName(1), name);
});

// ---- a copied h9_clientid is not an account ------------------------------------------------------

test('two slots announcing one h9_clientid: only the slot the bridge names has the account', () => {
  const s = setup();
  s.t.connect(1, human(ID_A));
  s.t.connect(2, human(ID_A));   // copied
  s.ready();
  s.acct(1, 77, 'real', 'member');
  s.acct(2, 0);
  assert.equal(s.h9.clientId(1), s.h9.clientId(2));
  assert.equal(s.h9.account(1), 77);
  assert.equal(s.h9.account(2), 0);
  assert.equal(s.h9.hasRole(2, 'member'), false);
});

// ---- bots never ------------------------------------------------------------------------------

test('bots and HLTV never have an account, whatever a line says', () => {
  const s = setup();
  s.t.connect(1, human(), { flags: FL_FAKECLIENT });
  s.t.connect(2, { ...human(), '*bot': '1' });
  s.t.connect(3, human(), { authid: 'BOT' });
  s.t.connect(4, human(), { flags: FL_PROXY });
  s.t.connect(5, { ...human(), '*hltv': '1' });
  s.ready();
  for (const slot of [1, 2, 3, 4, 5]) {
    s.acct(slot, 100 + slot, 'bot', 'member');
    assert.equal(s.h9.account(slot), 0, 'slot ' + slot);
  }
  assert.deepEqual(s.events, []);
  assert.equal(s.h9.challenge(1, ID_A), false);
});

// ---- fail closed --------------------------------------------------------------------------------

test('another h9_clientid, _h9idv or _h9lnk in game drops the account at once', () => {
  for (const change of [{ h9_clientid: ID_B }, { _h9idv: '0' }, { _h9lnk: '1' }]) {
    const s = setup();
    s.t.connect(1, human());
    s.ready();
    s.acct(1, 11, 'n', 'member');
    s.t.setInfo(1, change);
    assert.equal(s.h9.account(1), 0, JSON.stringify(change));
    assert.deepEqual(s.events, [[1, 11], [1, 0]]);
  }
});

test('another userinfo key (a name change) keeps the account', () => {
  const s = setup();
  s.t.connect(1, human());
  s.ready();
  s.acct(1, 11, 'n', 'member');
  s.t.setInfo(1, { name: 'Somebody' });
  assert.equal(s.h9.account(1), 11);
  assert.equal(s.events.length, 1);
});

test('the id checked when read too: a change no event reported still reads 0', () => {
  const s = setup();
  s.t.connect(1, human());
  s.ready();
  s.acct(1, 11, 'n', 'member');
  s.t.setInfo(1, { h9_clientid: ID_B }, true);
  assert.equal(s.h9.account(1), 0);
  assert.equal(s.h9.accountName(1), '');
});

test('a line for a player who has left the slot is dropped (userid)', () => {
  const s = setup();
  const old = s.t.connect(1, human());
  s.ready();
  s.t.disconnect(1);
  s.t.connect(1, human(ID_B));
  s.acct(1, 55, 'gone', 'member', old);
  assert.equal(s.h9.account(1), 0);
  assert.deepEqual(s.events, []);
});

test('leaving clears the slot and says account 0', () => {
  const s = setup();
  s.t.connect(1, human());
  s.ready();
  s.acct(1, 8, 'n', '');
  s.t.disconnect(1);
  assert.deepEqual(s.events, [[1, 8], [1, 0]]);
  assert.equal(s.h9.account(1), 0);
});

test('a map change clears every account (with events), and the old token is refused after', () => {
  const s = setup();
  s.t.connect(1, human());
  s.t.connect(2, human(ID_B));
  s.ready();
  s.acct(1, 1, 'a', '');
  s.acct(2, 2, 'b', '');
  const old = s.token;
  s.t.deactivate();
  assert.deepEqual(s.events.slice(2), [[1, 0], [2, 0]]);
  s.t.activate();
  assert.equal(s.h9.bridgeUp(), false);
  s.relay('ready 1.0 1', old);
  s.relay('acct 1 ' + s.t.userid(1) + ' 1 ' + hex('a') + ' -', old);
  assert.equal(s.h9.bridgeUp(), false);
  assert.equal(s.h9.account(1), 0);
});

test('h9_presence not loaded (presence 0): nobody has an account', () => {
  const s = setup();
  s.t.connect(1, human());
  s.ready(0);
  s.acct(1, 5, 'x', '');
  assert.equal(s.h9.account(1), 0);
  assert.equal(s.h9.presenceLoaded(), false);
  assert.ok(s.logger.lines.some((l) => l.includes('not loaded')));
});

test('no account read while the bridge is down, even with a record', () => {
  const s = setup();
  s.t.connect(1, human());
  s.ready();
  s.acct(1, 5, 'x', '');
  s.h9._bridge.up = false;
  assert.equal(s.h9.account(1), 0);
});

// ---- the token and malformed lines ------------------------------------------------------------

test('a line with another token is dropped; a hello puts ours back, at most every 5 s', () => {
  const s = setup();
  s.t.connect(1, human());
  s.ready();
  const forged = 'ab'.repeat(16);
  s.timers.advance(6000);
  s.relay('acct 1 ' + s.t.userid(1) + ' 999 ' + hex('evil') + ' ' + hex('h9_admin'), forged);
  assert.equal(s.h9.account(1), 0);
  assert.equal(s.t.hellos(), 2);
  s.relay('acct 1 ' + s.t.userid(1) + ' 999 - -', forged);
  assert.equal(s.t.hellos(), 2);
  s.timers.advance(5000);
  s.relay('acct 1 ' + s.t.userid(1) + ' 999 - -', forged);
  assert.equal(s.t.hellos(), 3);
  assert.equal(s.events.length, 0);
});

test('a line without a token, or a short one, is dropped', () => {
  const s = setup();
  s.t.connect(1, human());
  s.t.command('h9nm_relay');
  s.t.command('h9nm_relay ready 1.0 1');
  s.t.command('h9nm_relay ' + s.token.slice(0, 31) + ' ready 1.0 1');
  assert.equal(s.h9.bridgeUp(), false);
});

test('malformed acct lines are dropped', () => {
  const s = setup();
  s.t.connect(1, human());
  s.ready();
  const u = s.t.userid(1);
  const bad = [
    'acct 0 ' + u + ' 5 - -',
    'acct 129 ' + u + ' 5 - -',
    'acct -1 ' + u + ' 5 - -',
    'acct 1 ' + u + ' -5 - -',
    'acct 1 ' + u + ' 5x - -',
    'acct 1 ' + u + ' 2147483648 - -',
    'acct 1 ' + u + ' 5 abc -',
    'acct 1 ' + u + ' 5 ZZ -',
    'acct 1 ' + u + ' 5 ' + 'aa'.repeat(64) + ' -',
    'acct 1 ' + u + ' 5 - ' + 'aa'.repeat(96),
    'acct 1 ' + u + ' 5 -',
    'acct 1 x 5 - -',
    'what 1 2 3',
  ];
  for (const line of bad) {
    s.relay(line);
    assert.equal(s.h9.account(1), 0, line);
  }
  assert.deepEqual(s.events, []);
  // the longest legal name and roles pass
  s.relay('acct 1 ' + u + ' 5 ' + '61'.repeat(63) + ' ' + '61'.repeat(95));
  assert.equal(s.h9.accountName(1), 'a'.repeat(63));
});

// ---- h9_community.inc: server, ready, nonce, challenge, proof --------------------------------------

test('srv line: h9p_ready, h9p_server, h9p_server_id, h9p_api', () => {
  const s = setup();
  assert.equal(s.h9.ready(), false);
  s.ready();
  s.relay('srv 1 ' + hex('203.0.113.10:27015') + ' ' + hex('abcDEF1234') + ' ' + hex('https://havoc9.org/api/presence'));
  assert.equal(s.h9.ready(), true);
  assert.equal(s.h9.server(), '203.0.113.10:27015');
  assert.equal(s.h9.serverId(), 'abcDEF1234');
  assert.equal(s.h9.api(), 'https://havoc9.org/api/presence');
  s.relay('srv 0 - - ' + hex('https://havoc9.org/api/presence'));
  assert.equal(s.h9.ready(), false);
  assert.equal(s.h9.server(), '');
  s.t.deactivate();
  assert.equal(s.h9.api(), '');
});

test('nonce: 16 random hex characters', () => {
  const s = setup();
  const a = s.h9.nonce();
  assert.match(a, /^[0-9a-f]{16}$/);
  assert.notEqual(a, s.h9.nonce());
});

test('challenge sends h9_idchallenge to an in-game human, and checks the nonce as h9_presence does', () => {
  const s = setup();
  s.t.connect(1, human());
  assert.equal(s.h9.challenge(1, ID_A), true);
  assert.deepEqual(s.t.clientCmds, [[1, 'h9_idchallenge ' + ID_A + '\n']]);
  assert.equal(s.h9.challenge(1, ID_A.toUpperCase()), false);
  assert.equal(s.h9.challenge(1, ID_A.slice(0, 31)), false);
  assert.equal(s.h9.challenge(1, ID_A + ';quit'), false);
  assert.equal(s.h9.challenge(2, ID_A), false);
  s.t.disconnect(1);
  assert.equal(s.h9.challenge(1, ID_A), false);
});

test('proof: every well-formed h9_idproof, hex lowered, as the h9p_proof forward', () => {
  const s = setup();
  const got = [];
  s.h9.onProof((...a) => got.push(a));
  s.t.connect(1, human());
  const devmask = '3da5e554be8c05d6e3c265025e73fa45';
  const proof = 'cc3fd059d636b90d80456c1692ac059047bd208076deffdf336a3a4bf1db6af4';
  s.t.clientCommand(1, 'h9_idproof ' + ID_A.toUpperCase() + ' ' + devmask + ' ' + proof);
  s.t.clientCommand(1, 'h9_idproof ' + ID_A + ' ' + devmask + ' ' + proof.slice(0, 63));
  s.t.clientCommand(1, 'h9_idproof ' + ID_A + ' ' + devmask);
  s.t.clientCommand(1, 'h9_idproof ' + ID_A + 'g ' + devmask + ' ' + proof);
  s.t.clientCommand(1, 'say ' + ID_A + ' ' + devmask + ' ' + proof);
  s.t.clientCommand(2, 'h9_idproof ' + ID_A + ' ' + devmask + ' ' + proof);
  assert.deepEqual(got, [[1, ID_A, devmask, proof]]);
});

// ---- robustness --------------------------------------------------------------------------------

test('a listener that throws does not stop the others or the relay', () => {
  const s = setup();
  s.h9.onAccountChanged(() => {
    throw new Error('boom');
  });
  s.t.connect(1, human());
  s.ready();
  s.acct(1, 4, 'n', '');
  assert.deepEqual(s.events, [[1, 4]]);
  assert.equal(s.h9.account(1), 4);
  assert.ok(s.logger.lines.some((l) => l.startsWith('ERR') && l.includes('boom')));
});

test('onAccountChanged returns a remover', () => {
  const s = setup();
  const got = [];
  const off = s.h9.onAccountChanged((a, b) => got.push([a, b]));
  s.t.connect(1, human());
  s.ready();
  s.acct(1, 4, 'n', '');
  off();
  s.acct(1, 0);
  assert.deepEqual(got, [[1, 4]]);
});

test('dispose: listeners gone, every account 0, lines ignored', () => {
  const s = setup();
  s.t.connect(1, human());
  s.ready();
  s.acct(1, 4, 'n', '');
  s.h9.dispose();
  assert.equal(s.h9.account(1), 0);
  for (const [, l] of s.t.listeners) {
    assert.equal(l.length, 0);
  }
  s.ready();
  s.acct(1, 4, 'n', '');
  assert.equal(s.h9.account(1), 0);
});

test('refresh says hello again (the bridge answers with everything)', () => {
  const s = setup();
  s.h9.refresh();
  assert.equal(s.t.hellos(), 2);
});

test('createH9Identity uses the global nodemod when none is given', () => {
  const t = makeNodemod();
  globalThis.nodemod = t.nodemod;
  try {
    const h9 = createH9Identity({ logger: quietLogger(), timers: makeTimers() });
    t.activate();
    assert.equal(t.hellos(), 1);
    h9.dispose();
  } finally {
    delete globalThis.nodemod;
  }
  assert.throws(() => new H9Identity({}), /no NodeMod API/);
});
