// nodemod-h9: a player's H9 identity for NodeMod scripts. docs\NODEMOD_H9_IDENTITY.txt is the guide.

import { EventEmitter } from 'node:events';

export const H9_CID_HEX_LEN: 32;
export const H9_CID_B36_LEN: 7;
export const H9_CID_MAX: 33;
export const RELAY_CMD: 'h9nm_relay';
export const HELLO_CMD: 'h9nm_hello';

/** h9_cid_ok: whether s is an h9_clientid (32 hex or 7 base36, either case). */
export function cidOk(s: string): boolean;
/** h9_cid_ok's lowercased result, or null when s is not an h9_clientid. */
export function cidNormalize(s: string): string | null;
/** h9_cid_get on a value already read: the id lowercased, '' when none. maxLen defaults to 32. */
export function cidFromValue(value: string, maxLen?: number): string;
/** The value of key in a userinfo string, '' when it is not there. */
export function infoValue(infobuffer: string, key: string): string;

export interface H9IdentityOptions {
  /** The NodeMod API; default: the global nodemod. */
  nodemod?: any;
  logger?: { log(...a: any[]): void; error(...a: any[]): void };
  timers?: { setTimeout(fn: () => void, ms: number): any; clearTimeout(t: any): void };
  randomBytes?: (n: number) => Buffer;
  now?: () => number;
}

export interface H9SlotIdentity {
  slot: number;
  account: number;
  name: string;
  roles: string;
}

export declare class H9Identity extends EventEmitter {
  constructor(opts?: H9IdentityOptions);
  /** h9_cid_get: the slot's h9_clientid lowercased, '' for none. A claim, not proof. */
  clientId(slot: number, maxLen?: number): string;
  /** h9p_account: the proven havoc9.org account (accounts.id), 0 for none. */
  account(slot: number): number;
  /** h9p_account(slot) > 0. */
  isProven(slot: number): boolean;
  /** h9p_account_name: '' for no account. */
  accountName(slot: number): string;
  /** h9p_roles: comma-separated, '' for none. */
  roles(slot: number): string;
  roleList(slot: number): string[];
  /** h9p_has_role. */
  hasRole(slot: number, role: 'h9_admin' | 'h9_moderator' | 'owner' | 'staff' | 'member' | string): boolean;
  identity(slot: number): H9SlotIdentity | null;
  /** h9p_ready. */
  ready(): boolean;
  /** h9p_server: ip:port, '' for none. */
  server(): string;
  /** h9p_server_id: '' for none. */
  serverId(): string;
  /** h9p_api: '' until the bridge speaks. */
  api(): string;
  /** h9p_nonce: 16 random hex characters. */
  nonce(): string;
  /** h9p_challenge: nonce is 32 lowercase hex. */
  challenge(slot: number, nonce: string): boolean;
  bridgeUp(): boolean;
  presenceLoaded(): boolean;
  bridgeVersion(): string;
  /** h9p_account_changed. Returns a function that removes the listener. */
  onAccountChanged(fn: (slot: number, account: number) => void): () => void;
  /** h9p_proof. Returns a function that removes the listener. */
  onProof(fn: (slot: number, nonce: string, devmask: string, proof: string) => void): () => void;
  refresh(): void;
  start(): this;
  dispose(): void;

  on(event: 'accountChanged', fn: (slot: number, account: number) => void): this;
  on(event: 'proof', fn: (slot: number, nonce: string, devmask: string, proof: string) => void): this;
  on(event: 'bridge', fn: (up: boolean) => void): this;
}

/** A started H9Identity. */
export function createH9Identity(opts?: H9IdentityOptions): H9Identity;
