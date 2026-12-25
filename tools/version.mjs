// version.mjs -- which version this tree is: the patch with its letter (H9XASH/ts/h9_patch.txt), else the build (h9_release.txt).
import fs from "node:fs";
import path from "node:path";

const read = (f) => { try { return fs.readFileSync(f, "utf8"); } catch { return null; } };

/** The version this tree is: 1.75c, or 1.75 without a patch of it. "" when it does not say. */
export function version(root) {
  const word = (f) => (read(path.join(root, "H9XASH", "ts", f)) || "").trim().split(/\s+/)[0];
  const build = word("h9_release.txt"), patch = word("h9_patch.txt");
  return build && patch.startsWith(build) && /^[a-z]?$/.test(patch.slice(build.length)) ? patch : build;
}
