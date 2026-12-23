// The site's own stamps for the mods page: one on every mod an admin approved, one on the list of mods taken down. The service makes them itself
// the first time it starts; nobody sets anything up, and the game needs none of it: it takes havoc9.org's word over https. (With
// moduleSettings.mods.approvalKey approving is done on a PC elsewhere, with bin/mods-key.js, and nothing is made here. Not used on havoc9.org.)

import fs from "node:fs";
import path from "node:path";
import crypto from "node:crypto";
import { publicKey, publicOf, readListKey, listKeyText, sign } from "./signed.js";

export function openKeys({ settings, dataDir, log }) {
  const own = path.join(dataDir, "approval-key.pem");
  const listFile = settings.listKeyFile || path.join(dataDir, "list-key.pem"), listText = settings.listKeyText || path.join(dataDir, "list-key.txt");
  const keys = { approval: null, signer: null, list: null };

  function read() {
    keys.approval = publicKey(settings.approvalKey);
    if (settings.approvalKey && !keys.approval) log.error("mods.approval_key", { error: "moduleSettings.mods.approvalKey is not a public key" });
    if (!settings.approvalKey && fs.existsSync(own)) {
      try {
        keys.signer = crypto.createPrivateKey(fs.readFileSync(own));
        keys.approval = publicOf(keys.signer);
      } catch (e) {
        keys.signer = null;
        log.error("mods.approval_key", { error: e.message });
      }
    }
    if (!keys.approval || !fs.existsSync(listFile) || !fs.existsSync(listText)) return;
    try {
      const key = crypto.createPrivateKey(fs.readFileSync(listFile));
      const signed = fs.readFileSync(listText, "utf8").replace(/\r\n/g, "\n");
      const said = readListKey(signed, keys.approval);
      if (!said) throw new Error("its LISTKEY text is not one the approval key signed");
      if (said.key.id !== publicOf(key).id) throw new Error("its LISTKEY text names another key");
      keys.list = { key, signed, id: said.key.id };
    } catch (e) {
      log.error("mods.list_key", { error: e.message });
    }
  }

  // The serial is the time, so that new stamps count as newer in every game than the ones before them.
  function make() {
    const approval = crypto.generateKeyPairSync("ed25519").privateKey, list = crypto.generateKeyPairSync("ed25519").privateKey, issued = Math.floor(Date.now() / 1000);
    const put = (file, text) => fs.writeFileSync(file, text, { mode: 0o600 });
    fs.mkdirSync(dataDir, { recursive: true });
    put(listFile, list.export({ format: "pem", type: "pkcs8" }));
    put(listText, sign(listKeyText({ serial: issued, issued, key: publicOf(list) }), approval));
    put(own, approval.export({ format: "pem", type: "pkcs8" }));
    log.info("mods.keys", { made: true });
  }

  if (!settings.approvalKey && !(fs.existsSync(own) && fs.existsSync(listFile) && fs.existsSync(listText))) {
    try { make(); } catch (e) { log.error("mods.keys", { error: e.message }); }
  }
  read();
  return keys;
}
