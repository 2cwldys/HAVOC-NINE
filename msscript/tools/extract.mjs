// Copies whole functions out of Classic's sources into one file of the plugin, each marked with where it came from.
//   node tools/extract.mjs <out.cpp> "<header text>" <classic file>:<line> ...
// <line> is the function's first line; the function ends at the next "}" alone at the start of a line.
import { readFileSync, writeFileSync } from "node:fs";
const [out, header, ...specs] = process.argv.slice(2);
const parts = [header];
for (const spec of specs) {
  const [file, line] = spec.split(/:(?=\d+$)/);
  const L = readFileSync(file, "latin1").replace(/\r\n/g, "\n").split("\n");
  const s = Number(line) - 1;
  const e = L.findIndex((l, i) => i > s && /^\}\s*;?\s*$/.test(l));
  if (e < 0) throw new Error("no end: " + spec);
  parts.push(`// From Classic's ${file.replace(/^.*?msc\/game\//, "")}:${line}`, ...L.slice(s, e + 1), "");
}
writeFileSync(out, parts.join("\n"), "latin1");
console.log(`wrote ${out}: ${specs.length} functions`);
