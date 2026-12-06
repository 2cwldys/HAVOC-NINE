// Fences the body of script commands in a Classic Script_ExecuteCmd (an `else if (Cmd.Name() == "x")` chain) out of
// the plugin, keeping Classic's text in place:
//   else if (Cmd.Name() == "giveitem")
//   {
//   #ifndef MSSCRIPT // msscript: <why>
//   ... Classic's body ...
//   #else
//   	<fallback, if given>
//   #endif
//   }
// The command stays known, so a script using it still loads, and it does nothing.
//   node tools/fence-cmd.mjs <file> "<why>" <command>[=<fallback code>] ...
import { readFileSync, writeFileSync } from "node:fs";
const [file, why, ...specs] = process.argv.slice(2);
const L = readFileSync(file, "latin1").split("\n");
for (const spec of specs) {
  const [name, given] = spec.split(/=(.*)/s);
  const start = L.findIndex((l) => /^\s*(else\s+)?if\s*\(/.test(l) && l.includes(`Cmd.Name() == "${name}"`));
  if (start < 0) { console.log(`not found: ${name}`); continue; }
  const indent = L[start].match(/^\s*/)[0];
  const open = L.findIndex((l, i) => i > start && l.replace(/\r$/, "").replace(/\s*\/\/.*$/, "") === indent + "{");
  if (open < 0 || open > start + 2) { console.log(`brace not right after the condition: ${name}`); continue; }
  const close = L.findIndex((l, i) => i > open && l.replace(/\r$/, "") === indent + "}");
  if (/msscript/.test(L[open + 1])) { console.log(`already fenced: ${name}`); continue; }
  L.splice(close, 0, "#else", ...(given ? [indent + "\t" + given] : []), "#endif");
  L.splice(open + 1, 0, `#ifndef MSSCRIPT // msscript: ${why}`);
  console.log(`fenced ${name} (${close - open - 1} lines)`);
}
writeFileSync(file, L.join("\n"), "latin1");
