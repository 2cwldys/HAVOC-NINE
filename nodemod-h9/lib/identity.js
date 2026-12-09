'use strict';

// A player's H9 identity for NodeMod scripts: the slot's h9_clientid (read here, from userinfo)
// and the slot's PROVEN havoc9.org account (relayed from h9_presence.amxx by h9_nodemod.amxx).
// docs\NODEMOD_H9_IDENTITY.txt is the guide.
//
// THE RELAY. h9_presence owns the server's key and the proof state, and NodeMod cannot call AMX
// Mod X natives, so h9_nodemod.amxx tells this module what h9_presence knows through one server
// command this module registers:
//   h9nm_relay <token> ready <bridge version> <presence 0|1>
//   h9nm_relay <token> acct <slot> <userid> <account> <name hex|-> <roles hex|->
//   h9nm_relay <token> srv <ready 0|1> <server hex|-> <server id hex|-> <api hex|->
// and this module speaks to the bridge with one the bridge registers:
//   h9nm_hello <token>
// The token is 32 random hex characters made here for each map (and each load). The bridge
// answers a hello with ready, srv and an acct line for every human in game, then sends acct
// lines whenever h9p_account_changed fires and srv lines when the server's state changes. A line
// with another token is dropped: a line queued on the map before, or one forged by something
// that can run server commands but cannot read the token. Text fields are hex, so nothing a
// username holds can end the command or start another one.
//
// FAIL CLOSED. An account is reported only while: the bridge has said so for this slot, the
// slot's userid is still the one the bridge named, the slot is not a bot or HLTV, and the slot's
// h9_clientid, _h9idv and _h9lnk are what they were when the bridge said so. Anything else is
// account 0, and a map change clears every slot (h9_presence starts each map knowing nobody).

const crypto = require('node:crypto');
const { EventEmitter } = require('node:events');
const { cidFromValue, infoValue, idInfo } = require('./cid');

const RELAY_CMD = 'h9nm_relay';
const HELLO_CMD = 'h9nm_hello';
const MAX_SLOTS = 128;                 // H9's player limit (docs\PLAYER_LIMIT_128.txt)
const FL_FAKECLIENT = 1 << 13;
const FL_PROXY = 1 << 20;              // HLTV
const ACCOUNT_MAX = 2147483647;        // a Pawn cell
const NAME_MAX = 63;                   // h9_presence's g_uname[64]
const ROLES_MAX = 95;                  // h9_presence's g_roles[96]
const ROLE_WORD_MAX = 31;              // h9p_has_role's word[32]
const HELLO_RETRY_MS = [2000, 10000];  // a hello again when the bridge has not answered
const REHELLO_GAP_MS = 5000;           // at most one hello in this long for lines with another token

const HEX32 = /^[0-9a-f]{32}$/;

function decodeHex(s, maxBytes) {
  if (s === '-') {
    return '';
  }
  if (typeof s !== 'string' || s.length === 0 || s.length % 2 !== 0 || s.length > maxBytes * 2 || !/^[0-9a-f]+$/.test(s)) {
    return null;
  }
  return Buffer.from(s, 'hex').toString('utf8');
}

function parseUint(s, max) {
  if (typeof s !== 'string' || !/^[0-9]{1,10}$/.test(s)) {
    return null;
  }
  const n = Number(s);
  return n <= max ? n : null;
}

/** hex_ok in h9_presence: A-F lowered, anything but 0-9 a-f refused. The lowered text, or null. */
function hexLower(s) {
  if (typeof s !== 'string') {
    return null;
  }
  const out = s.replace(/[A-F]/g, (c) => c.toLowerCase());
  return /^[0-9a-f]*$/.test(out) ? out : null;
}

function sameToken(a, b) {
  if (typeof a !== 'string' || typeof b !== 'string' || a.length !== b.length) {
    return false;
  }
  return crypto.timingSafeEqual(Buffer.from(a), Buffer.from(b));
}

class H9Identity extends EventEmitter {
  /**
   * @param {object} [opts]
   * @param {object} [opts.nodemod]      the NodeMod API (default: the global nodemod)
   * @param {object} [opts.logger]       console-like (default: console)
   * @param {object} [opts.timers]       { setTimeout, clearTimeout } (default: the global ones)
   * @param {function} [opts.randomBytes] crypto.randomBytes (tests give their own)
   * @param {function} [opts.now]         milliseconds (default: Date.now)
   */
  constructor(opts = {}) {
    super();
    this._nm = opts.nodemod || globalThis.nodemod;
    if (!this._nm || !this._nm.eng) {
      throw new Error('nodemod-h9: no NodeMod API (run under NodeMod, or pass { nodemod })');
    }
    this._eng = this._nm.eng;
    this._log = opts.logger || console;
    this._timers = opts.timers || { setTimeout, clearTimeout };
    this._random = opts.randomBytes || crypto.randomBytes;
    this._now = opts.now || Date.now;

    this._slots = new Map();      // slot -> { account, name, roles, userid, idinfo }
    this._in = new Set();         // humans put in the server (h9_presence's g_in)
    this._token = null;
    this._bridge = { up: false, version: '', presence: false };
    this._srv = { ready: false, server: '', serverId: '', api: '' };
    this._retry = [];
    this._lastHello = 0;
    this._said = new Set();       // log lines said once a map
    this._handlers = [];
    this._started = false;
    this._disposed = false;
  }

  // ---- what a script reads ------------------------------------------------------------------

  /**
   * h9_cid_get: the slot's h9_clientid, lowercased, or '' when it has none or what it announces
   * is not one. maxLen is the len a Pawn caller would pass (default 32, charsmax of H9_CID_MAX).
   * The id says who a player CLAIMS to be: anyone on the server can read it and copy it.
   */
  clientId(slot, maxLen) {
    const ent = this._player(slot);
    if (!ent) {
      return '';
    }
    return cidFromValue(infoValue(this._buffer(ent), 'h9_clientid'), maxLen);
  }

  /** h9p_account: the slot's proven havoc9.org account (accounts.id), 0 for none. */
  account(slot) {
    const rec = this._live(slot);
    return rec ? rec.account : 0;
  }

  /** Whether the slot has a proven havoc9.org account (h9p_account > 0). */
  isProven(slot) {
    return this.account(slot) > 0;
  }

  /** h9p_account_name: the account's username on havoc9.org, '' for no account. */
  accountName(slot) {
    const rec = this._live(slot);
    return rec ? rec.name : '';
  }

  /** h9p_roles: the account's roles, comma-separated ('' for none, and for no account). */
  roles(slot) {
    const rec = this._live(slot);
    return rec ? rec.roles : '';
  }

  /** The roles as an array of words ([] for none). */
  roleList(slot) {
    const r = this.roles(slot);
    return r === '' ? [] : r.split(',');
  }

  /** h9p_has_role: whether the slot's roles hold role. False for no account. */
  hasRole(slot, role) {
    const rec = this._live(slot);
    if (!rec || typeof role !== 'string') {
      return false;
    }
    return rec.roles.split(',').some((w) => w.slice(0, ROLE_WORD_MAX) === role);
  }

  /** The slot's account, name and roles at once, or null for no account. */
  identity(slot) {
    const rec = this._live(slot);
    return rec ? { slot, account: rec.account, name: rec.name, roles: rec.roles } : null;
  }

  /** h9p_ready: whether this server has a live havoc9.org key (false until the bridge says so). */
  ready() {
    return this._bridge.up && this._srv.ready;
  }

  /** h9p_server: this server's address as h9web knows it (ip:port), '' while it has none. */
  server() {
    return this._bridge.up ? this._srv.server : '';
  }

  /** h9p_server_id: this server's public id on havoc9.org, '' while it has none. */
  serverId() {
    return this._bridge.up ? this._srv.serverId : '';
  }

  /** h9p_api: h9web's presence API (h9_presence_url without /report), '' until the bridge speaks. */
  api() {
    return this._bridge.up ? this._srv.api : '';
  }

  /** h9p_nonce: 16 random hex characters. */
  nonce() {
    return this._random(8).toString('hex');
  }

  /**
   * h9p_challenge: sends the player's game h9_idchallenge <nonce>. nonce must be 32 lowercase hex.
   * The answer comes in the 'proof' event. False for a bad nonce or a slot with no player.
   */
  challenge(slot, nonce) {
    if (typeof nonce !== 'string' || !HEX32.test(nonce) || !this._in.has(slot)) {
      return false;
    }
    const ent = this._player(slot);
    if (!ent) {
      return false;
    }
    this._eng.clientCommand(ent, 'h9_idchallenge ' + nonce + '\n');
    return true;
  }

  /** Whether h9_nodemod.amxx has answered on this map. */
  bridgeUp() {
    return this._bridge.up;
  }

  /** Whether the bridge found h9_presence loaded (with no h9_presence nobody has an account). */
  presenceLoaded() {
    return this._bridge.up && this._bridge.presence;
  }

  /** The bridge's version, '' while it has not answered. */
  bridgeVersion() {
    return this._bridge.up ? this._bridge.version : '';
  }

  /** h9p_account_changed: fn(slot, account). Returns a function that removes it. */
  onAccountChanged(fn) {
    this.on('accountChanged', fn);
    return () => this.off('accountChanged', fn);
  }

  /** h9p_proof: fn(slot, nonce, devmask, proof) for every well-formed answer. Returns a remover. */
  onProof(fn) {
    this.on('proof', fn);
    return () => this.off('proof', fn);
  }

  /** Asks the bridge for everything again (it answers with ready, srv and every slot). */
  refresh() {
    if (this._token) {
      this._hello();
    }
  }

  // ---- life -----------------------------------------------------------------------------------

  start() {
    if (this._started || this._disposed) {
      return this;
    }
    this._started = true;
    this._eng.addServerCommand(RELAY_CMD, () => this._onRelay());
    this._hook('dllServerActivate', (edicts, count, clientMax) => this._onActivate(clientMax));
    this._hook('dllServerDeactivate', () => this._onDeactivate());
    this._hook('dllClientPutInServer', (ent) => this._onPutIn(ent));
    this._hook('dllClientDisconnect', (ent) => this._onDisconnect(ent));
    this._hook('dllClientUserInfoChanged', (ent, buffer) => this._onInfoChanged(ent, buffer));
    this._hook('dllClientCommand', (ent) => this._onClientCommand(ent));
    // loaded while a map runs (a reload): take the players there now and ask the bridge
    const map = this._nm.mapname;
    if (typeof map === 'string' && map !== '') {
      const players = this._nm.players || [];
      for (const ent of players) {
        const slot = ent && ent.id;
        if (slot >= 1 && slot <= MAX_SLOTS && this._human(ent)) {
          this._in.add(slot);
        }
      }
      this._newMap();
    }
    return this;
  }

  /** Stops listening; every account reads 0 afterwards. The server command stays registered and idle. */
  dispose() {
    if (this._disposed) {
      return;
    }
    this._disposed = true;
    this._cancelRetries();
    for (const [name, fn] of this._handlers) {
      if (typeof this._nm.removeListener === 'function') {
        this._nm.removeListener(name, fn);
      }
    }
    this._handlers = [];
    this._slots.clear();
    this._in.clear();
    this._token = null;
    this._bridge = { up: false, version: '', presence: false };
    this.removeAllListeners();
  }

  // ---- inside ---------------------------------------------------------------------------------

  _hook(name, fn) {
    const wrapped = (...args) => {
      if (this._disposed) {
        return;
      }
      try {
        fn(...args);
      } catch (e) {
        this._log.error('[nodemod-h9] ' + name + ': ' + (e && e.stack ? e.stack : e));
      }
    };
    this._nm.on(name, wrapped);
    this._handlers.push([name, wrapped]);
  }

  _emit(name, ...args) {
    for (const fn of this.listeners(name)) {
      try {
        fn(...args);
      } catch (e) {
        this._log.error('[nodemod-h9] a ' + name + ' listener threw: ' + (e && e.stack ? e.stack : e));
      }
    }
  }

  _sayOnce(key, text) {
    if (!this._said.has(key)) {
      this._said.add(key);
      this._log.log('[nodemod-h9] ' + text);
    }
  }

  _player(slot) {
    if (!Number.isInteger(slot) || slot < 1 || slot > MAX_SLOTS) {
      return null;
    }
    const ent = this._eng.pEntityOfEntIndex(slot);
    if (!ent || this._eng.getPlayerUserId(ent) <= 0) {
      return null;
    }
    return ent;
  }

  _buffer(ent) {
    const b = this._eng.getInfoKeyBuffer(ent);
    return typeof b === 'string' ? b : '';
  }

  /** Not a bot and not HLTV (h9_presence counts neither: is_user_bot, is_user_hltv). */
  _human(ent) {
    const flags = Number(ent.flags) || 0;
    if (flags & (FL_FAKECLIENT | FL_PROXY)) {
      return false;
    }
    const buf = this._buffer(ent);
    if (infoValue(buf, '*bot') === '1' || infoValue(buf, '*hltv') === '1') {
      return false;
    }
    const auth = this._eng.getPlayerAuthId(ent);
    return !(typeof auth === 'string' && (auth === 'BOT' || auth === 'HLTV'));
  }

  /** The slot's record while every fail-closed condition holds, else null. */
  _live(slot) {
    const rec = this._slots.get(slot);
    if (!rec || rec.account <= 0 || !this._bridge.up) {
      return null;
    }
    const ent = this._player(slot);
    if (!ent || this._eng.getPlayerUserId(ent) !== rec.userid || !this._human(ent) || idInfo(this._buffer(ent)) !== rec.idinfo) {
      return null;
    }
    return rec;
  }

  /** A slot's account, name and roles; 'accountChanged' when any of the three changes. */
  _set(slot, account, name, roles, userid, idinfo) {
    const old = this._slots.get(slot);
    const was = old || { account: 0, name: '', roles: '' };
    if (account > 0) {
      this._slots.set(slot, { account, name, roles, userid, idinfo });
    } else {
      this._slots.delete(slot);
      name = '';
      roles = '';
    }
    if (was.account !== account || was.name !== name || was.roles !== roles) {
      this._emit('accountChanged', slot, account);
    }
  }

  _clear(slot) {
    if (this._slots.has(slot)) {
      this._set(slot, 0, '', '', 0, '');
    }
  }

  _clearAll() {
    for (const slot of [...this._slots.keys()]) {
      this._clear(slot);
    }
  }

  _newMap() {
    this._said.clear();
    this._token = this._random(16).toString('hex');
    this._bridge = { up: false, version: '', presence: false };
    this._srv = { ready: false, server: '', serverId: '', api: '' };
    this._cancelRetries();
    this._hello();
    for (const ms of HELLO_RETRY_MS) {
      this._retry.push(this._timers.setTimeout(() => {
        if (!this._disposed && this._token && !this._bridge.up) {
          this._hello();
        }
      }, ms));
    }
    const last = HELLO_RETRY_MS[HELLO_RETRY_MS.length - 1] + 1000;
    this._retry.push(this._timers.setTimeout(() => {
      if (!this._disposed && this._token && !this._bridge.up) {
        this._sayOnce('nobridge', 'h9_nodemod.amxx did not answer on this map: every account reads 0 (is it in plugins.ini, below h9_presence.amxx?)');
      }
    }, last));
  }

  _cancelRetries() {
    for (const t of this._retry) {
      this._timers.clearTimeout(t);
    }
    this._retry = [];
  }

  _hello() {
    this._lastHello = this._now();
    this._eng.serverCommand(HELLO_CMD + ' ' + this._token + '\n');
  }

  _onActivate(clientMax) {
    this._clearAll();
    this._in.clear();
    this._newMap();
  }

  _onDeactivate() {
    this._clearAll();
    this._in.clear();
    this._cancelRetries();
    this._token = null;
    const wasUp = this._bridge.up;
    this._bridge = { up: false, version: '', presence: false };
    this._srv = { ready: false, server: '', serverId: '', api: '' };
    if (wasUp) {
      this._emit('bridge', false);
    }
  }

  _onPutIn(ent) {
    const slot = ent && ent.id;
    if (!(slot >= 1 && slot <= MAX_SLOTS)) {
      return;
    }
    const rec = this._slots.get(slot);
    if (rec && rec.userid !== this._eng.getPlayerUserId(ent)) {
      this._clear(slot);
    }
    if (this._human(ent)) {
      this._in.add(slot);
    } else {
      this._in.delete(slot);
      this._clear(slot);
    }
  }

  _onDisconnect(ent) {
    const slot = ent && ent.id;
    if (!(slot >= 1 && slot <= MAX_SLOTS)) {
      return;
    }
    this._in.delete(slot);
    this._clear(slot);
  }

  _onInfoChanged(ent, buffer) {
    const slot = ent && ent.id;
    const rec = slot ? this._slots.get(slot) : null;
    if (!rec) {
      return;
    }
    const buf = typeof buffer === 'string' && buffer !== '' ? buffer : this._buffer(ent);
    if (idInfo(buf) !== rec.idinfo) {
      // another id, or another word on proving or linking: h9_presence drops the proof as well
      this._clear(slot);
    }
  }

  /** h9_idproof <nonce> <devmask> <proof>: every well-formed answer, as h9_presence's cmd_idproof. */
  _onClientCommand(ent) {
    if (this._eng.cmdArgv(0) !== 'h9_idproof') {
      return;
    }
    const slot = ent && ent.id;
    if (!this._in.has(slot)) {
      return;
    }
    const nonce = hexLower(this._eng.cmdArgv(1));
    const devmask = hexLower(this._eng.cmdArgv(2));
    const proof = hexLower(this._eng.cmdArgv(3));
    if (nonce === null || devmask === null || proof === null || nonce.length !== 32 || devmask.length !== 32 || proof.length !== 64) {
      return;
    }
    this._emit('proof', slot, nonce, devmask, proof);
  }

  _onRelay() {
    if (this._disposed) {
      return;
    }
    const argc = this._eng.cmdArgc();
    const arg = (i) => (i < argc ? String(this._eng.cmdArgv(i)) : '');
    if (!this._token || !sameToken(arg(1), this._token)) {
      // a line from the map before, or not from the bridge: dropped. When the bridge itself is
      // using another token (someone sent it a hello of their own), a hello puts ours back.
      if (this._token && this._now() - this._lastHello >= REHELLO_GAP_MS) {
        this._sayOnce('badtoken', 'dropped an h9nm_relay line with another token');
        this._hello();
      }
      return;
    }
    const verb = arg(2);
    if (verb === 'ready' && argc >= 5) {
      this._onReady(arg(3), arg(4));
    } else if (verb === 'acct' && argc >= 8) {
      this._onAcct(arg(3), arg(4), arg(5), arg(6), arg(7));
    } else if (verb === 'srv' && argc >= 7) {
      this._onSrv(arg(3), arg(4), arg(5), arg(6));
    } else {
      this._sayOnce('badverb', 'dropped an h9nm_relay line it does not know (' + verb.slice(0, 16).replace(/[^a-z]/g, '?') + ')');
    }
  }

  _onReady(version, presence) {
    const wasUp = this._bridge.up;
    this._bridge = {
      up: true,
      version: /^[0-9a-z.]{1,16}$/.test(version) ? version : '?',
      presence: presence === '1',
    };
    this._cancelRetries();
    if (!this._bridge.presence) {
      this._sayOnce('nopresence', 'h9_nodemod.amxx says h9_presence.amxx is not loaded: every account reads 0');
    }
    if (!wasUp) {
      this._emit('bridge', true);
    }
  }

  _onAcct(slotS, useridS, accountS, nameH, rolesH) {
    const slot = parseUint(slotS, MAX_SLOTS);
    const userid = parseUint(useridS, ACCOUNT_MAX);
    let account = parseUint(accountS, ACCOUNT_MAX);
    const name = decodeHex(nameH, NAME_MAX);
    const roles = decodeHex(rolesH, ROLES_MAX);
    if (slot === null || slot < 1 || userid === null || account === null || name === null || roles === null) {
      this._sayOnce('badacct', 'dropped a malformed acct line');
      return;
    }
    const ent = this._player(slot);
    if (!ent || this._eng.getPlayerUserId(ent) !== userid) {
      // the slot is empty now, or someone else's: the line was about the player before
      return;
    }
    if (!this._human(ent) || !this._bridge.presence) {
      account = 0;
    }
    this._set(slot, account, name, roles, userid, idInfo(this._buffer(ent)));
  }

  _onSrv(readyS, serverH, idH, apiH) {
    const server = decodeHex(serverH, 63);
    const serverId = decodeHex(idH, 31);
    const api = decodeHex(apiH, 199);
    if (server === null || serverId === null || api === null) {
      this._sayOnce('badsrv', 'dropped a malformed srv line');
      return;
    }
    this._srv = { ready: readyS === '1', server, serverId, api };
  }
}

/** A started H9Identity (see the class for the options). */
function createH9Identity(opts) {
  return new H9Identity(opts).start();
}

module.exports = {
  H9Identity,
  createH9Identity,
  RELAY_CMD,
  HELLO_CMD,
  MAX_SLOTS,
  _internal: { decodeHex, parseUint, hexLower, sameToken },
};
