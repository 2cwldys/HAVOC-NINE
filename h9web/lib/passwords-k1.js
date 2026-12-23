// The first step of the older password hashes ($scrypt$...,k=1$, made until build 1.75): HMAC-SHA256 with the server's pepper, whose
// result then went through scrypt (passwords.js). Only for checking such a hash at its owner's sign-in, which rewrites it as k=2; no new
// hash is made this way. The code scan leaves this one file out (.github/codeql/codeql-config.yml): it takes this step for the whole
// hash. Remove the file, and k=1 in passwords.js, once no account has a k=1 hash left.

import crypto from "node:crypto";

export const pepperFirst = (bytes, pepper) => crypto.createHmac("sha256", pepper).update(bytes).digest();
