'use strict';

// h9_clientid as include\h9_clientid.inc reads it (h9_cid_ok, h9_cid_get).

const test = require('node:test');
const assert = require('node:assert/strict');
const crypto = require('node:crypto');
const { cidOk, cidNormalize, cidFromValue, infoValue } = require('..');
const { idInfo } = require('../lib/cid');

const HEX32 = '0123456789abcdef0123456789abcdef';

test('32 lowercase hex is an id', () => {
  assert.equal(cidOk(HEX32), true);
  assert.equal(cidNormalize(HEX32), HEX32);
});

test('upper case is lowered, as h9_cid_ok lowers it in place', () => {
  assert.equal(cidNormalize('0123456789ABCDEF0123456789ABCDEF'), HEX32);
  assert.equal(cidNormalize('A1B2C3Z'), 'a1b2c3z');
});

test('32 characters must be hex: base36 at that length is refused', () => {
  assert.equal(cidOk('0123456789abcdef0123456789abcdeg'), false);
  assert.equal(cidOk('zzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzz'), false);
});

test('7 characters may use the whole base36 alphabet', () => {
  assert.equal(cidOk('0000000'), true);
  assert.equal(cidOk('zzzzzzz'), true);
  assert.equal(cidOk('h9clnt7'), true);
});

test('every other length is refused', () => {
  for (const n of [0, 1, 6, 8, 16, 31, 33, 64]) {
    assert.equal(cidOk('a'.repeat(n)), false, 'length ' + n);
  }
});

test('anything but 0-9 a-z A-Z is refused', () => {
  for (const s of ['abc-def', 'abc def', 'abcdef_', 'abcdef\u00e9', '0123456789abcdef0123456789abcde.', 'STEAM_0']) {
    assert.equal(cidOk(s), false, JSON.stringify(s));
  }
  assert.equal(cidOk(undefined), false);
  assert.equal(cidOk(null), false);
  assert.equal(cidOk(12345678), false);
});

test('h9_cid_get: empty for none, cut at the caller buffer as get_user_info cuts it', () => {
  assert.equal(cidFromValue(''), '');
  assert.equal(cidFromValue('guest'), '');
  assert.equal(cidFromValue(HEX32.toUpperCase()), HEX32);
  // the usual Pawn caller (new cid[H9_CID_MAX]; charsmax = 32) sees only 32 characters of a longer value
  assert.equal(cidFromValue(HEX32 + 'ab'), HEX32);
  // with room for the whole value, a 34-character value is no id
  assert.equal(cidFromValue(HEX32 + 'ab', 40), '');
  // a 7-character id in a long buffer
  assert.equal(cidFromValue('ABCDEFG', 40), 'abcdefg');
});

test('docs\\H9_PRESENCE.txt section 8 test vector: h9_clientid = MD5(player id + 4 IP bytes)', () => {
  const p = Buffer.from('0123456789abcdef0123456789abcdef', 'ascii');
  const ip = Buffer.from([203, 0, 113, 10]);
  const id = crypto.createHash('md5').update(Buffer.concat([p, ip])).digest('hex');
  assert.equal(id, '6f25203910203f1f3c7e4f98e15fe7ae');
  assert.equal(cidOk(id), true);
});

test('infoValue reads a userinfo string as the engine does', () => {
  const buf = '\\name\\Bob\\h9_clientid\\' + HEX32 + '\\_h9idv\\1\\model\\gordon';
  assert.equal(infoValue(buf, 'name'), 'Bob');
  assert.equal(infoValue(buf, 'h9_clientid'), HEX32);
  assert.equal(infoValue(buf, '_h9idv'), '1');
  assert.equal(infoValue(buf, '_h9lnk'), '');
  assert.equal(infoValue(buf, 'NAME'), '');
  assert.equal(infoValue('', 'name'), '');
  assert.equal(infoValue(buf, ''), '');
});

test('idInfo is h9_clientid|_h9idv|_h9lnk, cut where h9_presence cuts them', () => {
  assert.equal(idInfo('\\h9_clientid\\abc\\_h9idv\\1\\_h9lnk\\1'), 'abc|1|1');
  assert.equal(idInfo('\\name\\x'), '||');
  const long = 'a'.repeat(50);
  assert.equal(idInfo('\\h9_clientid\\' + long), 'a'.repeat(39) + '||');
});
