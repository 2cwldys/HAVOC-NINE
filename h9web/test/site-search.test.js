// What search engines are given (docs\SEARCH_ENGINES.txt): robots.txt, sitemap.xml and the pages' heads in havoc9.org\.
import test from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { fileURLToPath } from "node:url";

const SITE = path.resolve(path.dirname(fileURLToPath(import.meta.url)), "..", "..", "havoc9.org");
const ORIGIN = "https://havoc9.org";
const read = (rel) => fs.readFileSync(path.join(SITE, rel), "utf8");
const listed = [...read("sitemap.xml").matchAll(/<loc>([^<]*)<\/loc>/g)].map((m) => m[1]);
const file = (p) => (p.endsWith("/") ? p + "index.html" : p).slice(1);

// robots.txt as Google reads it: the longest rule that matches wins, "*" is any run and "$" the end
const rules = [...read("robots.txt").matchAll(/^(Allow|Disallow):[ \t]*(\S+)/gm)].map(([, kind, rule]) => ({
  allow: kind === "Allow", length: rule.length,
  re: new RegExp("^" + rule.replace(/[.+?^{}()|[\]\\]/g, "\\$&").replace(/\*/g, ".*")),
}));
function allowed(p) {
  const hit = rules.filter((r) => r.re.test(p)).sort((a, b) => b.length - a.length || b.allow - a.allow)[0];
  return !hit || hit.allow;
}

test("robots.txt opens the public pages and their reads, and keeps the rest out", () => {
  assert.match(read("robots.txt"), /^Sitemap: https:\/\/havoc9\.org\/sitemap\.xml\r?$/m);
  for (const p of ["/", "/servers/", "/assets/presence.js", "/api/servers", "/api/forum/patchnotes", "/api/site"]) assert.ok(allowed(p), p);
  for (const p of ["/admin/", "/account/login/", "/api/me", "/api/login", "/serverlist/x", "/files/manifest.json",
    "/downloads/files/", "/downloads/H9XASH.zip", "/webclient/game/x", "/webclient/relay"]) assert.ok(!allowed(p), p);
});

test("the sitemap lists only public pages that exist, each with a title and a description of its own", () => {
  assert.ok(listed.length > 10);
  assert.equal(new Set(listed).size, listed.length);
  const titles = new Set(), descriptions = new Set();
  for (const url of listed) {
    assert.ok(url.startsWith(ORIGIN + "/"), url);
    const p = url.slice(ORIGIN.length);
    assert.ok(allowed(p), url + " is disallowed by robots.txt");
    const html = read(file(p));
    assert.doesNotMatch(html, /<meta name="robots"[^>]*noindex/i, url);
    const title = /<title>([^<]+)<\/title>/.exec(html), description = /<meta name="description" content="([^"]+)"/.exec(html);
    assert.ok(title && description, url);
    titles.add(title[1]);
    descriptions.add(description[1]);
    const canonical = /<link rel="canonical" href="([^"]+)"/.exec(html);
    if (canonical) assert.equal(canonical[1], url);
  }
  assert.equal(titles.size, listed.length);
  assert.equal(descriptions.size, listed.length);
});

test("the home page names itself and The Specialists, and its structured data parses", () => {
  const html = read("index.html");
  assert.match(/<title>([^<]+)</.exec(html)[1], /HAVOC 9.*The Specialists/);
  const data = JSON.parse(/<script type="application\/ld\+json">([\s\S]*?)<\/script>/.exec(html)[1]);
  const game = data["@graph"].find((n) => n["@type"] === "VideoGame");
  assert.equal(game.name, "HAVOC 9");
  assert.equal(game.isBasedOn.name, "The Specialists");
  assert.equal(game.description, /<meta name="description" content="([^"]+)"/.exec(html)[1]);
  assert.ok(data["@graph"].some((n) => n["@type"] === "WebSite" && n.alternateName.includes("havoc9.org")));
});
