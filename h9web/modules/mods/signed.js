// The signed texts of docs/MODS_BRIDGE.txt, section 5: AUTHOR (whose key signs this mod's releases) and LISTKEY, signed with the
// approval key on the reviewer's PC, and REMOVED, signed here with the list key. h9web has the approval key's public half only
// (moduleSettings.mods.approvalKey), and refuses an approval that it did not sign.

import crypto from "node:crypto";

const SPKI = Buffer.from("302a300506032b6570032100", "hex");
const whole = (n) => Number.isSafeInteger(n) && n >= 0;

/** A public key as it is written: base64 of its 32 bytes. Returns { key, raw, id, text } or null. */
export function publicKey(base64) {
  if (typeof base64 !== "string" || !/^[A-Za-z0-9+/]{43}=$/.test(base64)) return null;
  const raw = Buffer.from(base64, "base64");
  if (raw.length !== 32 || raw.toString("base64") !== base64) return null;
  return { key: crypto.createPublicKey({ key: Buffer.concat([SPKI, raw]), format: "der", type: "spki" }), raw, id: keyId(raw), text: base64 };
}
/** The public half of a private key object. */
export const publicOf = (privateKey) => publicKey(crypto.createPublicKey(privateKey).export({ format: "der", type: "spki" }).subarray(-32).toString("base64"));
export const keyId = (raw) => crypto.createHash("sha256").update(raw).digest("hex").slice(0, 16);

export const authorText = ({ mod, serial, name, key }) => ["H9MODS-AUTHOR 1", "mod " + mod, "serial " + serial, "name " + name, "key ed25519:" + key.text, ""].join("\n");
export const listKeyText = ({ serial, issued, key }) => ["H9MODS-LISTKEY 1", "serial " + serial, "issued " + issued, "key " + key.id + " " + key.text, ""].join("\n");
export const removedText = ({ serial, issued, gone }) =>
  ["H9MODS-REMOVED 1", "serial " + serial, "issued " + issued, ...gone.map((g) => "gone " + g.mod + " " + g.at + " " + g.why), ""].join("\n");

/** The text with its last line, "sig <keyid> <base64>". */
export function sign(text, privateKey) {
  if (!text.endsWith("\n")) throw new Error("signed text: it must end with a line end");
  return text + "sig " + publicOf(privateKey).id + " " + crypto.sign(null, Buffer.from(text, "utf8"), privateKey).toString("base64") + "\n";
}

/** Whether signed is exactly this text with a valid signature of this key. */
export function verify(signed, text, pub) {
  if (typeof signed !== "string" || !pub || !signed.startsWith(text)) return false;
  const m = /^sig ([0-9a-f]{16}) ([A-Za-z0-9+/]{86}==)\n$/.exec(signed.slice(text.length));
  return !!m && m[1] === pub.id && crypto.verify(null, Buffer.from(text, "utf8"), pub.key, Buffer.from(m[2], "base64"));
}

/** A LISTKEY text, checked against the approval key: { serial, issued, key } or null. */
export function readListKey(signed, approval) {
  const m = /^H9MODS-LISTKEY 1\nserial (\d{1,10})\nissued (\d{1,12})\nkey ([0-9a-f]{16}) ([A-Za-z0-9+/]{43}=)\n/.exec(String(signed || ""));
  const key = m ? publicKey(m[4]) : null;
  if (!key || key.id !== m[3] || !whole(Number(m[1]))) return null;
  return verify(signed, m[0], approval) ? { serial: Number(m[1]), issued: Number(m[2]), key } : null;
}
