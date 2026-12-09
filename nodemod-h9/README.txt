nodemod-h9 -- a player's H9 identity for NodeMod scripts
=========================================================

The full guide is docs\NODEMOD_H9_IDENTITY.txt. This is the short form.

What it gives a NodeMod script, per slot
  clientId(slot)      the h9_clientid, checked as h9_clientid.inc checks it
                      (a claim: anyone on the server can copy it)
  account(slot)       the PROVEN havoc9.org account, 0 for none (h9p_account)
  accountName(slot)   h9p_account_name     roles(slot)  h9p_roles
  hasRole(slot, r)    h9p_has_role         isProven(slot)  account > 0
  onAccountChanged(fn)                     the h9p_account_changed forward
and ready(), server(), serverId(), api(), nonce(), challenge(), onProof() for
h9_community.inc's h9p_ natives. Not given: h9p_sign (the key stays in
h9_presence; the guide, section 7, says why), h9p_report_soon, h9p_muted.

How
  h9_presence.amxx owns the key and the proof. amxx\h9_nodemod.sma (the
  bridge) relays its answers to this package through a server command the
  package registers (h9nm_relay), after the package says hello with a fresh
  random token each map (h9nm_hello). Lines without the token, about a player
  who has left, from a bot or HLTV, or for an id that changed in game are
  dropped: every doubt reads as account 0.

Install
  1. NodeMod (Metamod plugin) on the server; this folder (index.js,
     index.d.ts, package.json, lib\) as node_modules\nodemod-h9 under
     addons\nodemod\plugins. No npm dependencies.
  2. h9_nodemod.amxx in AMX Mod X's plugins.ini, below h9_presence.amxx.
     Cvar h9_nodemod_bridge 1 (0 turns it off).
  3. In the script:
       const h9 = require('nodemod-h9').createH9Identity();
       h9.onAccountChanged((slot, account) => { ... });
  NodeMod and h9_nodemod.amxx are not in H9's official preset: a server that
  adds them reads as modified until the allowlist has them.

Tests
  npm test   (Node.js 18 or later; a stand-in for the NodeMod API, no game)
