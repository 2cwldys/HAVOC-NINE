// The keys of the mods page. Two ways, and config.json decides: with moduleSettings.mods.approvalKey the approval key is on a reviewer's own PC
// and this service only checks what it signed (bin/mods-key.js). Without it an admin makes the keys here once, on the page's Admin tab
// (make()), and approves there with their password: then this service signs, and whoever breaks into the server can too.

import fs from "node:fs";
import path from "node:path";
import crypto from "node:crypto";
import { publicKey, publicOf, readListKey, listKeyText, sign } from "./signed.js";

export function openKeys({ settings, dataDir, log }) {
  const own = path.join(dataDir, "approval-key.pem");
  const listFile = settings.listKeyFile || path.join(dataDir, "list-key.pem"), listText = settings.listKeyText || path.join(dataDir, "list-key.txt");
  const keys = { approval: null, signer: null, list: null, canMake: () => !settings.approvalKey && !fs.existsSync(own) && !fs.existsSync(listFile) && !fs.existsSync(listText), make };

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

  /** Makes both keys, never over older ones: a lost approval key means a new version of the game and every mod approved again. */
  function make() {
    if (!keys.canMake()) throw new Error("there are keys already");
    const approval = crypto.generateKeyPairSync("ed25519").privateKey, list = crypto.generateKeyPairSync("ed25519").privateKey;
    const put = (file, text) => fs.writeFileSync(file, text, { flag: "wx", mode: 0o600 });
    fs.mkdirSync(dataDir, { recursive: true });
    put(listFile, list.export({ format: "pem", type: "pkcs8" }));
    put(listText, sign(listKeyText({ serial: 1, issued: Math.floor(Date.now() / 1000), key: publicOf(list) }), approval));
    put(own, approval.export({ format: "pem", type: "pkcs8" }));
    read();
  }

  read();
  return keys;
}
