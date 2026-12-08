'use strict';

// The bridge's lines, as h9_nodemod.sma writes them, against what lib\identity.js reads: the same
// command names, the same verbs, the same number of fields. A change on one side fails here.

const test = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const { RELAY_CMD, HELLO_CMD } = require('..');

const sma = fs.readFileSync(path.join(__dirname, '..', 'amxx', 'h9_nodemod.sma'), 'latin1');

// what identity.js's _onRelay needs after "<cmd> <token> <verb>"
const FIELDS = { ready: 2, acct: 5, srv: 4 };

test('the bridge registers the hello nodemod-h9 sends', () => {
  assert.ok(sma.includes('register_srvcmd("' + HELLO_CMD + '"'));
});

test('every relay line the bridge writes has the verb and field count nodemod-h9 reads', () => {
  const re = new RegExp('"' + RELAY_CMD + ' %s (\\w+)((?: %[sd])*)"', 'g');
  const seen = {};
  let m;
  while ((m = re.exec(sma)) !== null) {
    const verb = m[1];
    const n = (m[2].match(/%[sd]/g) || []).length;
    assert.ok(verb in FIELDS, 'unknown verb ' + verb);
    assert.equal(n, FIELDS[verb], verb + ' fields');
    seen[verb] = true;
  }
  assert.deepEqual(Object.keys(seen).sort(), Object.keys(FIELDS).sort());
});

test('the bridge never signs: no h9p_sign call in it', () => {
  assert.equal(/h9p_sign\s*\(/.test(sma), false);
});

test('the bridge sends nothing before a hello (every server_cmd needs g_token)', () => {
  // send_acct and send_srv are reached only from cmd_hello, or behind a g_token[0] check
  assert.match(sma, /public h9p_account_changed\(id, account\)\s*\{\s*if \(!g_token\[0\]/);
  assert.match(sma, /public task_srv\(\)\s*\{\s*if \(g_token\[0\]/);
});

test('the sources are ASCII only', () => {
  const files = ['index.js', 'index.d.ts', 'lib/cid.js', 'lib/identity.js', 'amxx/h9_nodemod.sma', 'README.txt', 'package.json',
    'test/cid.test.js', 'test/identity.test.js', 'test/mock-nodemod.js', 'test/protocol.test.js', '../docs/NODEMOD_H9_IDENTITY.txt'];
  for (const f of files) {
    const p = path.join(__dirname, '..', f);
    if (!fs.existsSync(p)) {
      continue;
    }
    const buf = fs.readFileSync(p);
    const bad = buf.findIndex((b) => b > 126 || (b < 32 && b !== 9 && b !== 10 && b !== 13));
    assert.equal(bad, -1, f + ' has a non-ASCII byte at ' + bad);
  }
});
