'use strict';

// h9_clientid and userinfo, as include\h9_clientid.inc reads them.
//
// h9_clientid has two shapes, and a server accepts both because the engine that sends the short
// one is deployed apart from the plugins that read it:
//   32 lowercase hex      every H9XASH built so far
//   7  lowercase base36   once engine-h9-clientid7 is built (0-9 a-z)
// A 32-character id must be hex; a 7-character id may use the whole base36 alphabet. Upper case
// is lowered first, as h9_cid_ok lowers it in place.

const H9_CID_HEX_LEN = 32;
const H9_CID_B36_LEN = 7;
const H9_CID_MAX = 33;

/**
 * h9_cid_ok: the id lowercased when s is an h9_clientid of either shape, else null.
 * (The Pawn stock returns a bool and lowers s in place; a JS string cannot be changed in place.)
 */
function cidNormalize(s) {
  if (typeof s !== 'string') {
    return null;
  }
  let out = '';
  for (let i = 0; i < s.length; i++) {
    let c = s.charCodeAt(i);
    if (c >= 65 && c <= 90) {
      c += 32;
    }
    if (!((c >= 48 && c <= 57) || (c >= 97 && c <= 122))) {
      return null;
    }
    out += String.fromCharCode(c);
  }
  if (out.length === H9_CID_B36_LEN) {
    return out;
  }
  if (out.length !== H9_CID_HEX_LEN) {
    return null;
  }
  for (let i = 0; i < out.length; i++) {
    if (out.charCodeAt(i) > 102) {
      return null;
    }
  }
  return out;
}

/** h9_cid_ok: whether s is an h9_clientid of either shape. */
function cidOk(s) {
  return cidNormalize(s) !== null;
}

/**
 * h9_cid_get on a value already read from userinfo: the id lowercased, or '' when it is none.
 *
 * maxLen is the len a Pawn caller passes (charsmax of its buffer): get_user_info cuts the value
 * there before h9_cid_ok sees it. The usual caller has new cid[H9_CID_MAX] and passes 32, so the
 * default is 32, exactly as such a caller behaves.
 */
function cidFromValue(value, maxLen) {
  const len = maxLen === undefined ? H9_CID_MAX - 1 : maxLen;
  if (typeof value !== 'string' || len <= 0) {
    return '';
  }
  const cut = value.length > len ? value.slice(0, len) : value;
  return cidNormalize(cut) || '';
}

/**
 * Info_ValueForKey: the value of key in a userinfo string (\key\value\key\value), or '' when the
 * key is not there. Keys are compared exactly, as the engine compares them.
 */
function infoValue(infobuffer, key) {
  if (typeof infobuffer !== 'string' || typeof key !== 'string' || key === '') {
    return '';
  }
  const parts = infobuffer.split('\\');
  // a buffer starts with a backslash: parts[0] is '' and the pairs follow
  let i = parts.length > 0 && parts[0] === '' ? 1 : 0;
  for (; i + 1 < parts.length; i += 2) {
    if (parts[i] === key) {
      return parts[i + 1];
    }
  }
  return '';
}

/**
 * h9_clientid, _h9idv and _h9lnk as one string, as h9_presence's id_info compares them: when it
 * changes, the slot's proof (and so its account) is no longer the slot's. Each value is cut where
 * id_info's buffers cut it (39, 7 and 7 characters), so both sides see the same changes.
 */
function idInfo(infobuffer) {
  return infoValue(infobuffer, 'h9_clientid').slice(0, 39) + '|' + infoValue(infobuffer, '_h9idv').slice(0, 7) + '|' + infoValue(infobuffer, '_h9lnk').slice(0, 7);
}

module.exports = {
  H9_CID_HEX_LEN,
  H9_CID_B36_LEN,
  H9_CID_MAX,
  cidNormalize,
  cidOk,
  cidFromValue,
  infoValue,
  idInfo,
};
