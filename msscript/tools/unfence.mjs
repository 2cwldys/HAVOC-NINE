// Takes a whole-function fence made by fence.mjs back out, once the plugin can run Classic's body:
//   {                                        {
//   #ifndef MSSCRIPT // msscript: <why>  ->  ... Classic's body ...
//   ... Classic's body ...                   }
//   #else <fallback> #endif
//   }
//   node tools/unfence.mjs <file> <function> ...      (the name after "Class::", as fence.mjs takes it)
import { readFileSync, writeFileSync } from "node:fs";
const esc = (s) => s.replace(/[.*+?^${}()|[\]\\]/g, "\\$&"); // a name from the command line is matched as plain text
const [file, ...names] = process.argv.slice(2);
const L = readFileSync(file, "latin1").split("\n");
for (const name of names) {
  const bare = esc(name.replace(/^\w+::/, "")), cls = name.includes("::") ? esc(name.split("::")[0]) : "\\w+";
  const re = new RegExp(`^[\\w<>:\\*&\\s]*\\b${cls}\\s*::\\s*${bare}\\s*\\(`);
  const start = L.findIndex((l) => re.test(l));
  if (start < 0) { console.log(`not found: ${name}`); continue; }
  const open = L.findIndex((l, i) => i >= start && /^\{\s*(\/\/.*)?\r?$/.test(l));
  if (!/^#ifndef MSSCRIPT \/\/ msscript:/.test(L[open + 1])) { console.log(`not fenced whole: ${name}`); continue; }
  const close = L.findIndex((l, i) => i > open && /^\}\s*\r?$/.test(l));
  const endif = close - 1, els = L.slice(0, endif).map((l, i) => [l, i]).reverse().find(([l]) => /^#else/.test(l))?.[1];
  if (!/^#endif/.test(L[endif]) || els === undefined || els <= open) { console.log(`fence end not found: ${name}`); continue; }
  L.splice(els, endif - els + 1);
  L.splice(open + 1, 1);
  console.log(`unfenced ${name}`);
}
writeFileSync(file, L.join("\n"), "latin1");
