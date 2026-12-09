'use strict';

// nodemod-h9: a player's H9 identity for NodeMod scripts, as AMX Mod X plugins have it from
// include\h9_clientid.inc, include\h9_presence.inc and include\h9_community.inc.
// docs\NODEMOD_H9_IDENTITY.txt is the guide.

const cid = require('./lib/cid');
const identity = require('./lib/identity');

module.exports = {
  createH9Identity: identity.createH9Identity,
  H9Identity: identity.H9Identity,
  cidOk: cid.cidOk,
  cidNormalize: cid.cidNormalize,
  cidFromValue: cid.cidFromValue,
  infoValue: cid.infoValue,
  H9_CID_HEX_LEN: cid.H9_CID_HEX_LEN,
  H9_CID_B36_LEN: cid.H9_CID_B36_LEN,
  H9_CID_MAX: cid.H9_CID_MAX,
  RELAY_CMD: identity.RELAY_CMD,
  HELLO_CMD: identity.HELLO_CMD,
};
