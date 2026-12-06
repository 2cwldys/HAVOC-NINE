// Replaces text in a file once, keeping its line endings (CRLF or LF) and its latin1 bytes.
//   node tools/patch.mjs <file> <json: [[old, new], ...]>   (old must occur exactly once; \n in both means a line end)
import { readFileSync, writeFileSync } from "node:fs";
const [file, json] = process.argv.slice(2);
let s = readFileSync(file, "latin1");
const crlf = s.includes("\r\n");
if (crlf) s = s.replace(/\r\n/g, "\n");
for (const [a, b] of JSON.parse(json)) {
  const n = s.split(a).length - 1;
  if (n !== 1) { console.log(`${n} matches, nothing written: ${a.slice(0, 60)}`); process.exit(1); }
  s = s.replace(a, () => b);
}
writeFileSync(file, crlf ? s.replace(/\n/g, "\r\n") : s, "latin1");
console.log("patched " + file);
