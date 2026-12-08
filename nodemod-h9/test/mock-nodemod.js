'use strict';

// A stand-in for NodeMod's global nodemod object: only what nodemod-h9 uses, with the same
// shapes as nodemod-goldsrc's bindings (src\auto\engine_functions.cpp, src\auto\dll_events.cpp).

const FL_FAKECLIENT = 1 << 13;
const FL_PROXY = 1 << 20;

function infoString(kv) {
  return Object.entries(kv).map(([k, v]) => '\\' + k + '\\' + v).join('');
}

function makeNodemod() {
  const listeners = new Map();
  const commands = new Map();
  const slots = new Map();        // slot -> { ent, userid, info: {}, authid }
  const sent = [];                // serverCommand text
  const clientCmds = [];          // [slot, text]
  let argv = [];
  let nextUserid = 1;

  const entity = (slot) => {
    const p = slots.get(slot);
    return p ? p.ent : { id: slot, flags: 0 };
  };

  const eng = {
    addServerCommand(name, fn) {
      commands.set(name, fn);
    },
    cmdArgc: () => argv.length,
    cmdArgv: (i) => (i < argv.length ? argv[i] : ''),
    pEntityOfEntIndex: (slot) => entity(slot),
    getPlayerUserId: (ent) => {
      const p = ent && slots.get(ent.id);
      return p ? p.userid : -1;
    },
    getInfoKeyBuffer: (ent) => {
      const p = ent && slots.get(ent.id);
      return p ? infoString(p.info) : '';
    },
    getPlayerAuthId: (ent) => {
      const p = ent && slots.get(ent.id);
      return p ? p.authid : '';
    },
    serverCommand: (text) => {
      sent.push(text);
    },
    clientCommand: (ent, text) => {
      clientCmds.push([ent.id, text]);
    },
  };

  const nodemod = {
    eng,
    mapname: '',
    on(name, fn) {
      if (!listeners.has(name)) {
        listeners.set(name, []);
      }
      listeners.get(name).push(fn);
    },
    removeListener(name, fn) {
      const l = listeners.get(name) || [];
      const i = l.indexOf(fn);
      if (i >= 0) {
        l.splice(i, 1);
      }
    },
    get players() {
      return [...slots.values()].map((p) => p.ent);
    },
  };

  const t = {
    nodemod,
    sent,
    clientCmds,
    listeners,
    fire(name, ...args) {
      for (const fn of [...(listeners.get(name) || [])]) {
        fn(...args);
      }
    },
    /** Runs a server command line the way the engine would: tokenized, then the handler. */
    command(line) {
      argv = line.trim().split(/\s+/);
      const fn = commands.get(argv[0]);
      if (fn) {
        fn();
      }
      argv = [];
      return !!fn;
    },
    /** A client command (as dllClientCommand sees it). */
    clientCommand(slot, line) {
      argv = line.trim().split(/\s+/);
      t.fire('dllClientCommand', entity(slot));
      argv = [];
    },
    connect(slot, info = {}, opts = {}) {
      const ent = { id: slot, flags: opts.flags || 0 };
      slots.set(slot, { ent, userid: nextUserid++, info: { name: 'Player' + slot, ...info }, authid: opts.authid || 'STEAM_ID_LAN' });
      t.fire('dllClientConnect', ent, 'Player' + slot, '127.0.0.1', '');
      t.fire('dllClientPutInServer', ent);
      return slots.get(slot).userid;
    },
    disconnect(slot) {
      const p = slots.get(slot);
      if (p) {
        t.fire('dllClientDisconnect', p.ent);
        slots.delete(slot);
      }
    },
    /** Changes userinfo; fires dllClientUserInfoChanged unless quiet. */
    setInfo(slot, kv, quiet) {
      const p = slots.get(slot);
      Object.assign(p.info, kv);
      for (const k of Object.keys(kv)) {
        if (kv[k] === undefined) {
          delete p.info[k];
        }
      }
      if (!quiet) {
        t.fire('dllClientUserInfoChanged', p.ent, infoString(p.info));
      }
    },
    userid(slot) {
      const p = slots.get(slot);
      return p ? p.userid : -1;
    },
    activate(maxClients = 32) {
      t.fire('dllServerActivate', null, 900, maxClients);
    },
    deactivate() {
      t.fire('dllServerDeactivate');
    },
    /** The token of the last hello sent. */
    lastToken() {
      for (let i = sent.length - 1; i >= 0; i--) {
        const m = /^h9nm_hello ([0-9a-f]{32})\n$/.exec(sent[i]);
        if (m) {
          return m[1];
        }
      }
      return null;
    },
    hellos() {
      return sent.filter((s) => s.startsWith('h9nm_hello ')).length;
    },
  };
  return t;
}

/** Fake timers: run() fires everything due by the given time. */
function makeTimers() {
  let now = 0;
  let seq = 0;
  const due = new Map();
  return {
    setTimeout(fn, ms) {
      const id = ++seq;
      due.set(id, { at: now + ms, fn });
      return id;
    },
    clearTimeout(id) {
      due.delete(id);
    },
    now: () => now,
    advance(ms) {
      now += ms;
      for (const [id, t] of [...due.entries()].sort((a, b) => a[1].at - b[1].at)) {
        if (t.at <= now && due.has(id)) {
          due.delete(id);
          t.fn();
        }
      }
    },
    pending: () => due.size,
  };
}

function hex(s) {
  return s === '' ? '-' : Buffer.from(s, 'utf8').toString('hex');
}

function quietLogger() {
  const lines = [];
  return { lines, log: (s) => lines.push(s), error: (s) => lines.push('ERR ' + s) };
}

module.exports = { makeNodemod, makeTimers, hex, quietLogger, FL_FAKECLIENT, FL_PROXY };
