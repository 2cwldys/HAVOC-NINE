// Fences out whole functions (or anything from a line to the next "}" alone at a line's start), for code TS has
// no place for at all: #ifndef MSSCRIPT // msscript: <why> ... #endif around it.
//   node tools/fence-whole.mjs <file> "<why>" <start text> ...     (<start text>: the start of the function's first line)
import { readFileSync, writeFileSync } from "node:fs";
const [file, why, ...starts] = process.argv.slice(2);
const crlf = readFileSync(file, "latin1").includes("\r\n");
const L = readFileSync(file, "latin1").replace(/\r\n/g, "\n").split("\n");
for (const start of starts) {
  const s = L.findIndex((l) => l.startsWith(start));
  if (s < 0) { console.log(`not found: ${start}`); continue; }
  if (/^#ifndef MSSCRIPT/.test(L[s - 1] ?? "")) { console.log(`already fenced: ${start}`); continue; }
  const e = L.findIndex((l, i) => i > s && /^\}\s*;?\s*$/.test(l));
  L.splice(e + 1, 0, "#endif");
  L.splice(s, 0, `#ifndef MSSCRIPT // msscript: ${why}`);
  console.log(`fenced ${start} (${e - s + 1} lines)`);
}
writeFileSync(file, L.join(crlf ? "\r\n" : "\n"), "latin1");
