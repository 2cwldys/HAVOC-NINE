// Fences the body of whole functions of a copied Classic file out of the plugin, keeping Classic's text in place:
//   <first line of the body>  ->  #ifndef MSSCRIPT // msscript: <why>
//   ... Classic's body ...
//   #else  <fallback>  #endif
// so the file still reads line for line against Classic's. Run once per function; a fenced one is skipped.
//   node tools/fence.mjs <file> "<why>" <function> [<function> ...]
// <function> is the name after "Class::" (ScriptCmd_Quest, CMSMonster::Speak also works). <function>=<code> gives the
// fallback's body ("TradeItem=return NULL;"); without it a bool returns true, an msstring "0", a void nothing.
import { readFileSync, writeFileSync } from "node:fs";
const esc = (s) => s.replace(/[.*+?^${}()|[\]\\]/g, "\\$&"); // a name from the command line is matched as plain text
const [file, why, ...names] = process.argv.slice(2);
const L = readFileSync(file, "latin1").split("\n");
for (const spec of names) {
  const [name, given] = spec.split(/=(.*)/s);
  const bare = esc(name.replace(/^\w+::/, "")), cls = name.includes("::") ? esc(name.split("::")[0]) : "\\w+";
  // the first definition by this name whose body is not fenced yet (overloads are fenced one after another)
  const re = new RegExp(`^[\\w<>:\\*&\\s]*\\b${cls}\\s*::\\s*${bare}\\s*\\(`);
  const openOf = (s) => L.findIndex((l, i) => i >= s && /^\{\s*(\/\/.*)?$/.test(l));
  const start = L.findIndex((l, i) => re.test(l) && !/msscript/.test(L[openOf(i) + 1] ?? ""));
  if (start < 0) { console.log(`not found (or all fenced): ${name}`); continue; }
  const open = openOf(start);
  if (open > start + 1) { console.log(`brace not right after the signature: ${name}`); continue; }
  const close = L.findIndex((l, i) => i > open && /^\}\s*$/.test(l));
  if (/msscript/.test(L[open + 1])) { console.log(`already fenced: ${name}`); continue; }
  const sig = L[start];
  const fallback = given !== undefined ? (given ? "\t" + given : "") :/^bool /.test(sig) ? "\treturn true;" : /^msstring /.test(sig) ? '\treturn "0";' : /^void /.test(sig) ? "" : null;
  if (fallback === null) { console.log(`no fallback for: ${sig}`); continue; }
  L.splice(close, 0, "#else", ...(fallback ? [fallback] : []), "#endif");
  L.splice(open + 1, 0, `#ifndef MSSCRIPT // msscript: ${why}`);
  console.log(`fenced ${name} (${close - open - 1} lines)`);
}
writeFileSync(file, L.join("\n"), "latin1");
