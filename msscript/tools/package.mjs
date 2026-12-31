// Puts msscript into a TS game folder: the plugin, its scripts and the files they use.
//   node tools/package.mjs <ts folder> [--plugins-ini]
// <ts folder> is a game's ts/ (a test copy, never HAVOC-NINE-main's own) or an empty folder to zip.
// --plugins-ini adds the plugin to addons/metamod/plugins.ini if it is not there.
// Scripts are taken from paths.mjs's scriptDirs: msscript/scripts (ours: H9's, and Classic's scripts we changed), then
// msscript/scripts-classic (Classic's own that ours include, unchanged), a folder in MSSCRIPT_SCRIPT_DIRS first. Both are
// in this repository by the owner's decision (2026-12-06); Classic's scripts (MSRevive/MSCScripts) carry no licence yet,
// which LICENSE.md states (see scripts-classic/README.txt).
// Files: ours first (msscript/sounds/replacements: our own files in the place of Half-Life's), then Classic's msc folder
// (HL_DIR/msc, MSRevive/assets, GPLv3). Nothing is copied from Half-Life's valve folder: a file HAVOC 9 already has (its
// own valve folder, H9XASH/valve, or ts) is left to the game, and the rest are made by sounds/make_replacements.mjs.
import { readFileSync, writeFileSync, mkdirSync, copyFileSync, existsSync, readdirSync, rmSync, constants } from "node:fs";
import { join, dirname } from "node:path";
import { execFileSync } from "node:child_process";
import { fileURLToPath } from "node:url";

import { paths, scriptDirs } from "../paths.mjs";

const HERE = dirname(fileURLToPath(import.meta.url));
const ROOT = join(HERE, "..");
const HL = paths.HL_DIR;
const [ts, ...flags] = process.argv.slice(2);
if (!ts) { console.log("usage: node tools/package.mjs <ts folder> [--plugins-ini]"); process.exit(2); }

// What stage 1 needs: the global and map scripts, the player script and the level-up's client script
const SCRIPTS = ["global", "world", "h9/player", "player/player_conartist"];
const FILES = ["sound/magic/converted_EnchP01.wav", "sprites/xflare1.spr"];
// Stage 2's monsters (the plugin's default ms_dynamicnpc): each is run in the harness, which reports every script
// it loads and every file the map's start precaches, so the package carries what the engine will be asked for
const MONSTERS = ["monsters/skeleton", "monsters/giantrat", "monsters/spider", "monsters/bat", "monsters/zombie"];
MONSTERS.push("monsters/stealth_mutant", "monsters/stealth_mutant_toxic", "monsters/crawler_mutant", "monsters/crawler_mutant_toxic",
  "monsters/leaper_mutant", "monsters/shambler_mutant", "monsters/burner_mutant", "monsters/revenant_mutant",
  "monsters/brute_mutant", "monsters/brute_mutant_toxic", "monsters/ravager_mutant_acid", "monsters/ravager_mutant_alpha"); // the mutants, in the same default
// the hive's further mutants, each with its toxic, acid and alpha kinds (src/host/world.cpp, MSHOST_MUTANTS)
for (const kind of ["ant", "soldier_ant", "beak", "chumtoad", "demonwing", "big_demonwing", "huge_demonwing", "fire_demonwing", "hunter", "horror",
  "ravenous", "ember_ravenous", "pale_ravenous", "skeleton", "great_shambler", "tube", "huge", "rust_hound", "gatecrusher", "sand_reaper"])
  MONSTERS.push(...["", "_toxic", "_acid", "_alpha"].map((v) => `monsters/${kind}_mutant${v}`));
for (const kind of ["heavy_mutant", "heavy_mutant_crusher", "heavy_mutant_ripper"]) MONSTERS.push(...["", "_toxic", "_acid", "_alpha"].map((v) => `monsters/${kind}${v}`)); // the heavy mutants (src/plugin/heavies.cpp)
MONSTERS.push("monsters/heavy_mutant_hive");
MONSTERS.push("monsters/boss_mech"); // the Mars strike's boss (BO task): its rocket, effects and leash scripts come with it
MONSTERS.push("monsters/boss_cyclopus", "monsters/boss_insanecancer", "monsters/boss_tubequeen"); // bosses for an adventure map's info_ms_boss
MONSTERS.push("monsters/skeleton_mutant_crystal", "monsters/brute_mutant_crystal", "monsters/crawler_mutant_crystal"); // the Crystal kinds (adv_space_asteroid's mine places them)
MONSTERS.push("monsters/lobber_mutant", "monsters/lobber_mutant_crystal"); // the rock thrower (Classic's troll lobber) and its Crystal kind, whose chunk is ARP_H9Mining's models/h9/w_crystal.mdl (Apollo RP ships it)
MONSTERS.push("h9/soldier"); // Apollo RP's soldiers, guards and hunters (src/plugin/guards.cpp)
MONSTERS.push("h9/faction_soldier"); // and the faction soldiers with no post (guards.cpp, FACTION AI)
MONSTERS.push("h9/doctor"); // the field doctors who install implants (src/plugin/doctor.cpp, info_ms_doctor)
// Chests (src/plugin/chests.cpp), run the same way: their model and sounds; the loot they roll is among ITEMS below
const CHESTS = ["chests/h9_testchest"];
// The inventory's items (msscript_give, the window, adv_test's spots): their scripts are read, not run, for a name,
// a description, a stack, what kind of item it is and how it lies on the ground (src/character/inventory.cpp)
const ITEMS = ["health_apple", "health_lpotion", "health_mpotion", "health_spotion", "drink_ale", "drink_mead", "mana_faura",
  "item_lockpick", "swords_shortsword", "smallarms_knife", "blunt_club",
  "armor_leather", "gun_beretta", "gun_ak47", "gun_m3", "gun_laserrifle", "gun_m60", "ammo_special",
  "ammo_heavy"];
ITEMS.push("ship_fuel", "m61_grenade"); // items of Apollo RP's that monsters carry (src/plugin/pickups.cpp)
ITEMS.push("crystal_quartz", "crystal_azurite", "crystal_verdite", "crystal_aurite", "crystal_pyrope", "crystal_voidstone", "spice", "abyss_ichor"); // Apollo RP's crystals, Spice and the bosses' Abyss Ichor (ARP_H9Mining): Crystal mutants, the strike's carry and chest items (adv_space_asteroid)
ITEMS.push("food_water", "food_soda", "food_fries", "food_hotdog", "food_hamburger"); // and Apollo RP's food, in bodies and chests
ITEMS.push("ammo_primary"); // the ammo economy (src/plugin/ammo.cpp): a gun naming it is fed from it; its pickups are TS's own models
ITEMS.push("gun_glock18", "gun_uzi", "gun_m4", "gun_mp5k", "gun_berettas", "gun_mk23", "gun_usas", "gun_deagle", "gun_fiveseven", "gun_aug", "gun_skorpion", "gun_mp7", "gun_spas12", "gun_colts", "gun_glock20", "gun_mossberg", "gun_m16", "gun_ruger", "gun_bull", "gun_sawedoff", "gun_contender", "gun_ppsh41", "gun_mg42", "gun_smartpistol", "gun_smartsmg", "gun_mininglaser", "blade_combatknife", "blade_katana", "blade_sealknife"); // Apollo RP's weapons (src/plugin/gearshare.cpp)
ITEMS.push("gun_mp5sd", "gun_m82", "gun_ump45", "gun_mechrocket"); // the class kits' guns (src/character/classes.cpp)
ITEMS.push("implant_sandevistan", "implant_scanner", "implant_plating", "implant_kerenzikov", "implant_reflextuner", "implant_smartlink"); // the implants (src/plugin/implants.cpp); the chest above can roll them
SCRIPTS.push(...ITEMS.map((i) => "items/" + i));
// Items on the ground: the models their scripts name (MODEL_WORLD), and the bag any other item lies as
FILES.push("models/misc/p_misc.mdl", "models/weapons/p_weapons1.mdl", "models/weapons/p_weapons2.mdl");
// Rolled gear (src/character/rolls.cpp's tier table): each tier's pickup sound and the high tiers' beam on the ground.
// Worn, Sound and Fine are names of Half-Life's (valve) that HAVOC 9's own valve folder has its own files for; Prized and
// Singular Classic's (msc); the game's own copies are kept
FILES.push("sound/items/9mmclip1.wav", "sound/items/gunpickup2.wav", "sound/items/suitchargeok1.wav", "sound/magic/energy1.wav",
  "sound/magic/temple.wav", "sprites/laserbeam.spr");
const fileDirs = [join(ROOT, "sounds/replacements"), join(HL, "msc")];
// What HAVOC 9 has already: the repository's shipped game folder (H9XASH: ts, and valve, H9's own files in the place of
// Half-Life's, which the engine reads after ts), and the target's own valve beside it
const gameDirs = [join(ROOT, "../H9XASH/ts"), join(ROOT, "../H9XASH/valve"), join(ts, "../valve")];

const put = (from, to) => { mkdirSync(dirname(to), { recursive: true }); copyFileSync(from, to); };
const find = (dirs, rel) => dirs.map((d) => join(d, rel)).find((p) => existsSync(p));

for (const monster of [...MONSTERS, ...CHESTS]) {
  let out = "";
  try {
    out = execFileSync(join(ROOT, "build/msharness.exe"), [monster, "--time", "30", "-v", "--models", join(HL, "msc"),
      ...scriptDirs.flatMap((d) => ["--dir", d])], { encoding: "latin1", maxBuffer: 64 << 20 });
  } catch (e) { out = e.stdout ?? ""; console.log(`harness failed on ${monster}: exit ${e.status}`); }
  for (const [, kind, name] of out.matchAll(/^HARNESS (script|precache) (\S+)\r?$/gm)) {
    if (kind === "script") SCRIPTS.push(name.replace(/\.script$/i, ""));
    else {
      const rel = /^(models|sprites)\//.test(name) ? name : "sound/" + name; // the engine's precache names
      if (rel.startsWith("models/msscript/")) continue; // ours: laid in below from models/*/built, not Classic's
      FILES.push(rel);
      if (rel.endsWith(".mdl")) for (const extra of ["t.mdl", "01.mdl", "02.mdl"]) // textures and sequence groups, when the model has them
        if (find(fileDirs, rel.replace(/\.mdl$/, extra))) FILES.push(rel.replace(/\.mdl$/, extra));
    }
  }
}


put(join(ROOT, "build/msscript_mm.dll"), join(ts, "addons/msscript/msscript_mm.dll"));
// Licence texts beside every copy (CLAUDE.md): the plugin's GPLv3 beside it, and each folder that gets a third-party file
// below; written at the end. [folder in ts, file name there, source]
const licences = [["addons/msscript", "LICENSE-GPLV3.txt", join(ROOT, "LICENSE-GPLV3.txt")]];
const MSREVIVE = ["LICENSE-MSRevive-assets-GPLv3.txt", join(ROOT, "models/monsters/LICENSE-MSRevive-assets-GPLv3.txt")];

// Scripts, with what they #include (a name in $...$ or a variable is the map's, left out)
const done = new Set(), todo = [...SCRIPTS];
while (todo.length) {
  const name = todo.shift();
  if (done.has(name)) continue;
  done.add(name);
  const src = find(scriptDirs, name + ".script");
  if (!src) { console.log(`script not found: ${name}`); continue; }
  put(src, join(ts, "msscript/scripts", name + ".script"));
  for (const m of readFileSync(src, "latin1").matchAll(/^\s*#include\s+(?:\[[^\]]*\]\s*)*(\S+)/gm))
    if (!m[1].startsWith("$")) todo.push(m[1]);
}
// The game's own files are never replaced (TS has its own sprites/blood.spr, say); what this adds is listed in
// msscript/installed.txt, so that it can be taken out again exactly
const manifest = join(ts, "msscript/installed.txt");
// Read straight away (a missing list is an empty one), so nothing can change between a check and the read.
const readList = () => { try { return readFileSync(manifest, "latin1"); } catch (e) { if (e.code === "ENOENT") return ""; throw e; } };
const added = new Set(readList().split(/\r?\n/).filter(Boolean));
let kept = 0;
let byGame = 0;
for (const rel of new Set(FILES)) {
  if (find(gameDirs, rel)) {
    byGame++;
    // an earlier package copied Half-Life's own into ts, where it hides H9's in valve: taken out again
    if (added.has(rel) && find(gameDirs.slice(1), rel) && existsSync(join(ts, rel))) {
      rmSync(join(ts, rel));
      added.delete(rel);
      console.log(`removed ${rel}: HAVOC 9's valve folder has its own`);
    }
    continue;
  }
  const src = find(fileDirs, rel);
  if (!src) { console.log(`file not found: ${rel}`); continue; }
  if (existsSync(join(ts, rel)) && !added.has(rel)) { kept++; continue; }
  put(src, join(ts, rel));
  added.add(rel);
  // Classic's own (MSRevive/assets, GPLv3): its licence beside it
  if (src.startsWith(join(HL, "msc"))) licences.push([dirname(rel), ...MSREVIVE]);
}
// Item models of our own (src/plugin/itemmodels.cpp): msscript/models/ builds them into built/msscript/ (node models/build.mjs)
const ownModels = join(ROOT, "models/built/msscript");
if (existsSync(ownModels))
  for (const f of readdirSync(ownModels).filter((n) => n.endsWith(".mdl"))) {
    put(join(ownModels, f), join(ts, "models/msscript", f)); // ours: a rebuilt model replaces the last one
    added.add("models/msscript/" + f);
  }
else console.log("item models not built: node msscript/models/build.mjs");
// The Mars outpost's monsters (re-skins of Classic's, EN task): msscript/models/monsters/ builds them into
// built/msscript/monsters/ (node models/monsters/build.mjs); the monster scripts name them (msscript/monsters/<name>.mdl)
const monsterModels = join(ROOT, "models/monsters/built/msscript/monsters");
if (existsSync(monsterModels)) {
  for (const f of readdirSync(monsterModels).filter((n) => n.endsWith(".mdl"))) {
    put(join(monsterModels, f), join(ts, "models/msscript/monsters", f));
    added.add("models/msscript/monsters/" + f);
  }
  // re-skins of Classic's models (MSRevive/assets), and the robot grunt on the TS merc model's animations (models/NOTICE.txt)
  licences.push(["models/msscript/monsters", ...MSREVIVE]);
  licences.push(["models/msscript/monsters", "TheSpecialists-merc-model-README.txt", join(ROOT, "models/monsters/merc.txt")]);
  // the Cyclopus and the Insane Cancer, models by Thomas von Winkler
  licences.push(["models/msscript/monsters", "winkler-models-NOTICE.txt", join(ROOT, "models/monsters/winkler.txt")]);
} else console.log("monster models not built: node msscript/models/monsters/build.mjs");
// The strike's boss (BO task): msscript/models/monsters/boss_mech/build.mjs makes boss_mech.mdl beside itself
const bossModel = join(ROOT, "models/monsters/boss_mech/boss_mech.mdl");
if (existsSync(bossModel)) {
  put(bossModel, join(ts, "models/msscript/monsters/boss_mech.mdl"));
  added.add("models/msscript/monsters/boss_mech.mdl");
} else console.log("boss model not built: node msscript/models/monsters/boss_mech/build.mjs");
// The pictures of our items in H9's inventory window (msscript/icons: node msscript/icons/make_icons.mjs makes them again)
for (const f of ["ms_icons.spr", "ms_icons.txt"]) {
  put(join(ROOT, "icons", f), join(ts, "sprites", f));
  added.add("sprites/" + f);
}
// The field doctors of a map whose BSP has none (src/plugin/doctor.cpp reads maps/<map>_doctors.txt): each map's sheet writes its own
for (const d of readdirSync(join(ROOT, "maps"), { withFileTypes: true }).filter((e) => e.isDirectory())) {
  for (const f of readdirSync(join(ROOT, "maps", d.name)).filter((n) => n.endsWith("_doctors.txt"))) {
    put(join(ROOT, "maps", d.name, f), join(ts, "maps", f));
    added.add("maps/" + f);
  }
}
// Our own sounds (msscript/sounds: node msscript/sounds/make_sounds.mjs makes them again): the shield's cues, which H9's
// client plays to the shielded player (reTS/cl_dll/ms/shieldbar.cpp) and the plugin precaches so that a client downloads them
for (const f of readdirSync(join(ROOT, "sounds")).filter((n) => n.endsWith(".wav"))) {
  put(join(ROOT, "sounds", f), join(ts, "sound/msscript", f));
  added.add("sound/msscript/" + f);
}
// Classic's scripts (MSRevive/MSCScripts) carry no licence yet: the note that says so goes beside them
licences.push(["msscript/scripts", "README-scripts-classic.txt", join(ROOT, "scripts-classic/README.txt")]);
for (const [dir, name, from] of licences) {
  const rel = dir.split("\\").join("/") + "/" + name;
  const ours = rel.startsWith("addons/msscript/") || rel.startsWith("msscript/"); // msscript's own folders, not listed
  // The game's own file of that name is left alone. The copy itself refuses to overwrite it, so nothing can change
  // between a check and the copy.
  const to = join(ts, rel);
  mkdirSync(dirname(to), { recursive: true });
  try { copyFileSync(from, to, ours || added.has(rel) ? 0 : constants.COPYFILE_EXCL); }
  catch (e) { if (e.code === "EEXIST") continue; throw e; }
  if (!ours) added.add(rel);
}
writeFileSync(manifest, [...added].sort().join("\n") + "\n", "latin1");
console.log(`msscript into ${ts}: ${done.size} scripts (${[...done].join(", ")}), ${new Set(FILES).size} files (${byGame} HAVOC 9 has, ${kept} the target already had, left as they were)`);
console.log(`added outside addons/msscript and msscript/: listed in ${manifest}`);

if (flags.includes("--plugins-ini")) {
  const ini = join(ts, "addons/metamod/plugins.ini");
  const line = "win32   addons\\msscript\\msscript_mm.dll";
  const text = readFileSync(ini, "latin1");
  if (!text.includes("msscript_mm.dll")) {
    writeFileSync(ini, text.replace(/\s*$/, "\n\n; msscript -- Master Sword Classic's script engine (GPLv3)\n" + line + "\n"), "latin1");
    console.log("added to plugins.ini");
  }
}
