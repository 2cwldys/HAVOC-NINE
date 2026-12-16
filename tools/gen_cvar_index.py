#!/usr/bin/env python3
"""
gen_cvar_index.py -- writes CVARS.md at the repository root: every cvar HAVOC 9 adds, in four parts.

    1. The engine   the cvars the H9 engine patches register (xash3d-h9-patches/patches/*.patch), each with the
                    description its own code gives it.
    2. The module   the cvars H9 adds to the mod's own libraries, reTS: the server library (reTS/dlls) and the
                    client library (reTS/cl_dll).
    3. The plugins  the cvars of the AMX Mod X plugins: the game modes and everything H9 wrote around them
                    (src/*.sma) and the Apollo RP roleplay scripts (H9ApolloRP/).
    4. msscript     the cvars of the Metamod plugin that runs the adventure (msscript/src), Master Sword Classic's own
                    ms_* ones that it registers included.

Where a cvar's description comes from: the engine's is the string its code gives it. For the others the first found
wins: OVERRIDES below, a row of the form "name  default  what it does" in docs/*.txt, the shipped config file's
comment above it, its own code (a comment that names it), an entry "name ... (cvar, default ...)" of
docs/COMMANDS.txt. A cvar none of them describes is listed with its default and the file that registers it. A
registration that is commented out is none. TS's and Half-Life's own cvars are not listed: this is what H9 adds.

    python tools/gen_cvar_index.py            write CVARS.md
    python tools/gen_cvar_index.py --check    exit 1 when CVARS.md is not what the sources give (for CI)
"""
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
OUT = ROOT / "CVARS.md"

ASCII_FIX = {chr(0x2014): "--", chr(0x2013): "-", chr(0x2018): "'", chr(0x2019): "'", chr(0x201c): '"', chr(0x201d): '"', chr(0x2026): "...", chr(0xa0): " "}


def text_of(path):
    return path.read_text(encoding="utf-8", errors="replace").replace("\r\n", "\n")


def plain(text):
    for bad, good in ASCII_FIX.items():
        text = text.replace(bad, good)
    return text.encode("ascii", "replace").decode("ascii")


def brief(text, limit=230):
    """One short plain sentence for a table cell."""
    text = " ".join(plain(text).split())
    text = text.replace("e.g.", "e_g_").replace("i.e.", "i_e_")
    found = re.search(r'(?<=[A-Za-z0-9\)"\'`])\.\s', text)
    if found and found.start() < limit:
        text = text[:found.start() + 1]
    text = text.replace("e_g_", "e.g.").replace("i_e_", "i.e.")
    if len(text) > limit:
        text = text[:limit].rsplit(" ", 1)[0].rstrip(",;:") + " ..."
    return text.replace("|", "/").strip()


def cell(text):
    return text.replace("|", "/").replace("<", "&lt;").replace(">", "&gt;")


# Descriptions written by hand where the docs and the code only give a fragment (a row shared by several cvars, a wrapped list).
OVERRIDES = {
    "arp_h9_homes_raid": "1: whoever gets into the building (an open door, a lockpick) opens its container and takes from it as a key holder does, 0: only the owner and key holders; arp.cfg ships 1",
    "arp_h9_siege_writ": "1: the Writ of Cassus Belli is sold, an item with which a member of a faction starts the siege of a town; 0: only administrators start sieges",
    "arp_h9_siege_writ_minutes": "the minutes the siege of a writ lasts when nobody claims the town",
    "cl_h9_tts_voice_man": "which of the voices in cl_h9_tts_voices a man's voice is; 0 leaves it to the game",
    "cl_h9_tts_voice_woman": "which of the voices in cl_h9_tts_voices a woman's voice is; 0 leaves it to the game",
    "cl_h9_tts_voice_mech": "which of the voices in cl_h9_tts_voices a Mech's voice is; 0 leaves it to the game",
    "cl_h9_tts_voice_bot": "which of the voices in cl_h9_tts_voices a bot's voice is; 0 leaves it to the game",
    "cl_h9_tts_voice_set": "1 once this player has a voice of their own, chosen or given at random the first time",
    "cl_h9_tts_maxvoices": "the most voices that speak at once",
    "cl_h9_tts_volume": "how loud the voices are, up to the ceiling the game sets",
    "cl_h9_vgui_r": "the red part (0 to 255) of the colour of H9's panels; 138 66 196 is the default purple",
    "cl_h9_vgui_g": "the green part (0 to 255) of the colour of H9's panels",
    "cl_h9_vgui_b": "the blue part (0 to 255) of the colour of H9's panels",
    "cl_h9_arphud_icon": "the picture of an item lying on the floor, above the notice that names it; 0 leaves the notice as text alone",
    "_h9race": "the userinfo key through which the server learns whether this game draws the race HUD (set from cl_h9_racehud)",
    "_h9arpvgui": "the userinfo key through which the server learns whether this game draws Apollo RP's menus as panels (set from cl_h9_arpvgui)",
    # the game library
    "mp_racelaps": "laps of a race; 0: what the map says (its race_rules entity)",
    "mp_teamchange_spectate": "1: a team change puts a living player in spectate for 5 seconds, as in TS 3.0; 0: they stay in play",
    "mp_teammodels_force": "0: the server leaves player models alone; 1: it gives each player a model of their team, as TS 3.0 does; 2: a model of the player's own team list is kept, any other is put back",
    # h9_shovemod, ts_floatchat
    "shove_allow_inuse": "1: the use key shoves the player in front of you, where Apollo RP's menu of the use key (arp_h9_ctxmenu) is off; 0: it does not",
    "shove_cooldown": "seconds before a player can shove again",
    "shove_force": "how hard a shove is: the distance between the two players times this is the speed the other one gets",
    "fc_red": "the red part (0 to 255) of the colour of the words over a head, for a game that does not draw them itself",
    "fc_green": "the green part (0 to 255) of the colour of the words over a head, for a game that does not draw them itself",
    "fc_blue": "the blue part (0 to 255) of the colour of the words over a head, for a game that does not draw them itself",
    "fc_scale": "the size of the bubble over a head",
    # ts_matchmode
    "h9_fog_r": "the red part of the fog the engine draws; set by the plugin from tsm_sudden_fog_r, not by hand",
    "h9_fog_g": "the green part of the fog the engine draws; set by the plugin from tsm_sudden_fog_g, not by hand",
    "h9_fog_b": "the blue part of the fog the engine draws; set by the plugin from tsm_sudden_fog_b, not by hand",
    "h9_fog_density": "how thick the fog the engine draws is (0 to 255), 0 no fog; set by the plugin from tsm_sudden_fog_density, not by hand",
    "tsm_bot_name2": "side 2's bot name prefix; empty leaves that side's names alone",
    "tsm_loadoutrework": "1: every class but the Mech and the Heavy buys its loadout with TS's equipment menu and keeps it for the match; 0: each class is handed its kit",
    "tsm_mech_rocket_boom": "the explosion sprite where the Mech's rocket ends: 0 off, 1 as made, more or less to scale it",
    "tsm_pres_siege": "for the Discord card, set by the plugin: the objectives taken on a siege map, as 2/5; empty elsewhere",
    "tsm_pres_attack": "for the Discord card, set by the plugin: the side that attacks on a siege map (1 or 2); empty elsewhere",
    "tsm_pres_side1": "for the Discord card, set by the plugin: how many play on side 1",
    "tsm_pres_side2": "for the Discord card, set by the plugin: how many play on side 2",
    "tsm_pres_alive1": "for the Discord card, set by the plugin: how many of side 1 are alive",
    "tsm_pres_alive2": "for the Discord card, set by the plugin: how many of side 2 are alive",
    "tsm_rp_hands": "1: on a roleplay map the first-person hands follow the model a player wears; 0: the default hands only (a change takes a map change)",
    "tsm_squad_steer": "1: bots that follow an Officer (.follow) are steered to him when they fall behind; 0: they are not",
    "tsm_stim": "1: everyone but the Mech has one stimpack a round; 0: no stimpacks",
    "tsm_stim_max": "most health a stimpack gives; never above the class's own health",
    "tsm_team1_name_h9": "side 1's team name on H9XASH, 31 characters at most; it must match mp_teamlist in ts\\game.cfg",
    # tsrp_roambots
    "tsrp_roambots_halt": "the chance in percent, in each second, that a bot of the Republic near you stops and searches you; 0: no searches",
    "tsrp_roambots_halt_range": "how near a bot of the Republic is when it stops a player for a search, in units",
    "tsrp_roambots_halt_time": "seconds a player stands still for a search, after 2 to come to a stand; who walks away is attacked",
    "tsrp_roambots_halt_again": "seconds before the same player is stopped for a search again",
    "tsrp_roambots_seize_range": "how far off a bot of the Republic sees an unlicensed weapon in a Proletarian's hands, in units",
    "tsrp_roambots_ins_name": "the name of the Insurrection's bots, numbered (Insurgent 1); empty: names of the citizens' lists",
    "tsrp_roambots_next_name": "set by the plugin for RCBot, not by hand: the name of the bot that joins next",
    "tsrp_roambots_next_face": "set by the plugin for RCBot, not by hand: the player model of the bot that joins next",
    "tsrp_roambots_next_team": "set by the plugin for RCBot, not by hand: the team of the bot that joins next",
    "tsrp_roambots_targets": "set by the plugin for RCBot, not by hand: which bot is set on which player, as bot:player",
    "tsrp_roambots_walkup": "set by the plugin for RCBot, not by hand: which bot is on its way to which player, as bot:player",
    # Apollo RP
    "arp_gamename": "the text of the server browser's Game column; empty leaves the game's own",
    "arp_goddoors": "1: doors cannot be broken; 0: they can, where the map lets them",
    "arp_h9_adventure_on": "set by the plugin, not by hand: 1 while Apollo RP runs on an adventure map",
    "arp_h9_itemglow_time": "seconds a dropped pack glows (0 to 600); 0 gives none",
    "arp_h9_itemglow_radius": "how far the light of a dropped pack reaches, in units (40 to 600)",
    "arp_h9_itemglow_color": "the colour of the light of a dropped pack: red green blue, 0 to 255 each",
    "arp_h9_plaque": "1: what a player looks at (a property door, an NPC, a player) says what it is and whose side it is on; 0: stock Apollo RP's text",
    "arp_h9_toast": "Apollo RP's [ARP] chat lines as popups over the crosshair, for games that draw H9's panels: 0 chat only, 1 the popup in place of the chat line, 2 both",
    "arp_hover_message": "1: looking at a player shows who he is; 0: it does not",
    "arp_hud_panel": "1: Apollo RP's HUD goes as panels to the games that draw them; 0: everyone gets the text HUD",
    "arp_hud_refresh": "seconds before a HUD panel that has not changed is sent again (5 to 60)",
    "arp_items_per_page": "how many lines the console lists (arp_help and the admins' lists) show at a time",
    "arp_teamplay_on": "set by the plugin, not by hand: 1 while TS runs Apollo RP's teams on this map",
    "arp_respawn_time": "seconds a dead player waits before he can come back (ARP_CS: before he is brought back)",
    "arp_h9_central_ck": "set by the plugin, not by hand: 1 while HAVOC 9's central database has permanent death on",
    "arp_h9_char_got": "the answer to arp_h9_char for msscript, not a setting: 1 the character's record is loaded, 0 not yet",
    "arp_h9_char_why": "the answer to arp_h9_char_del for msscript, not a setting: why a character cannot be deleted",
    "arp_h9_wanted_for": "set by the plugin for RCBot, not by hand: the players whom the bots of the Republic or the Insurrection attack on sight",
    "arp_h9_guard_foes": "set by ARP_H9Guards for msscript, not by hand: for each side, the players and bots its guards and hunters shoot at",
    "arp_h9_wanted_spare": "set by the plugin for RCBot, not by hand: the players no bot attacks, because they are cuffed or in jail",
    "arp_h9_additem_got": "the answer to arp_h9_additem for other plugins, not a setting: how many of the items were given",
    "arp_h9_inv_persist": "1: the places a player gave his items in the inventory are kept between his visits; 0: they are packed anew at every join",
    "arp_h9_search_money": "1: who searches a handcuffed player can take money from his wallet too, never from the bank; 0: items only",
    "arp_jailmod_table": "the table of the database that keeps who is in jail",
    "arp_chat_color": "registered by Apollo RP and read by nothing: it has no effect",
    # Apollo RP's extras
    "arp_kevlar_penetration": "the part of the damage to head, chest and stomach that gets through an Assault Suit (0.5 is half)",
    "arp_power_penetration": "the part of all damage that gets through Power Armor (0.1 is a tenth)",
    "arp_blueprint_copy_factor": "how long copying a blueprint takes: the item's own time to make, times this",
    "arp_blueprint_invent_factor": "how long inventing a blueprint takes: the item's own time to make, times this",
    "arp_regen_time": "seconds in which a living player below 100 health gets one point back; under 0.1 stops it until the next map",
    "arp_dm_bantime": "what happens at a warn level of 100: -1 a kick, 0 a ban for good, more a ban of that many minutes",
    "arp_dm_increase": "how much the warn level of a killer goes up when his victim says it was deathmatching; at 100 he is thrown out",
    "arp_dm_lower": "how much every warn level falls each arp_dm_lower_interval",
    "arp_dm_lower_interval": "seconds between two falls of the warn levels",
    "arp_hawkslist_keep": "seconds an advertisement stays on Hawk's List (172800 is two days)",
    "arp_hover_flymode": "1: the hover boots fly; 0: they do nothing",
    "arp_hover_flyspeed": "how fast the hover boots fly, units a second",
    "arp_hover_flytrails": "1: a white trail behind who flies with the hover boots; 0: none",
    "arp_hover_flytrailbrightness": "how bright the trail of the hover boots is (0 to 255)",
    "arp_hover_grav": "the gravity of who flies with the hover boots, as a part of the normal one",
    "arp_model_punish": "what a player with a model known to crash games gets: -1 a kick, 0 a ban for good, more a ban of that many minutes",
    "arp_stock_updatetime": "seconds between two updates of the stock prices",
    "arp_casino_npc_origin": "where the casino's NPC stands, x y z; an x of 0 places none",
    "arp_casino_npc_angle": "which way the casino's NPC faces, in degrees",
    "arp_casino_npc_model": "the model file of the casino's NPC",
    "arp_application_interval": "seconds between two chat lines that tell players without a job of /apply",
    "arp_medical_bleeddamage": "a hit of at least this much damage makes a player bleed",
    "arp_medical_bleedout": "1: bleeding and pain can kill; 0: bleeding stops at 1 health",
    "arp_medical_breakdamage": "a hit of more than this much damage breaks or cripples what it hits",
    "arp_medical_hitspeed": "the running speed of a player with hurt legs or under 10 health",
    "arp_medical_maxpain": "the most pain a player can be in; beyond it he dies, with arp_medical_bleedout 1",
    "arp_medical_painheal": "how much pain a dose of morphine takes away",
    "arp_character_enforcename": "1: a player's name in the game must be his character's; 0: any name",
    "arp_character_max": "the most characters a player can have; 0: no limit",
    "arp_murder_deathmsg": "1: the kill messages at the top of the screen are hidden; 0: they show",
    "arp_murder_showattacker": "1: looking at a body names the killer as well as the victim; 0: the victim only",
    "arp_murder_time": "seconds a body lies there",
    "arp_radio_channels": "how many channels the radio has",
    # the game library and the client
    "cl_h9_bank_place": "where the player put the bank window; the game writes it",
    "cl_h9_rank_place": "where the player put the rank window; the game writes it",
    "h9_gore_blade": "percent for a limb to come off by a killing blow of a blade, at the damage of h9_gore_blade_damage; a harder blow has more",
    "h9_gore_blade_damage": "the damage at which h9_gore_blade holds",
    "h9_gore_heavy": "percent for a limb to come off by a killing shot of a heavy calibre, at the damage of h9_gore_heavy_damage; more damage has more",
    "h9_gore_heavy_damage": "the damage at which h9_gore_heavy holds",
    "h9_gore_shotgun_damage": "the damage at which h9_gore_shotgun holds",
    "h9_gore_blast_damage": "the damage at which h9_gore_blast holds",
    "h9_gore_other": "percent for a limb to come off by a killing shot of any other gun, up to the damage of h9_gore_other_damage; more above it",
    "h9_gore_other_damage": "the damage at which h9_gore_other holds",
    "h9_gore_head_damage": "the damage at which h9_gore_head holds",
    "h9_shielding_lib": "says that this game library has combat shielding, for ARP_H9Shielding: do not change it",
    "arp_h9_story_got": "the answer of arp_h9_story_ask, for the stories' scripts: nothing to set",
    # msscript
    "ms_version": "the version Classic's scripts check themselves against: do not change it",
    "ms_central_enabled": "Classic's central server, which msscript has none of: leave it at 0",
    "ms_dev_mode": "Classic's, for its scripts; msscript's own code does not read it",
    "ms_pklevel": "Classic's, for its scripts; msscript's own code does not read it",
    "ms_fxlimit": "Classic's, for its scripts; msscript's own code does not read it",
    "ms_serverchar": "Classic's, for its scripts; msscript's own code does not read it",
    "ms_hp_limit": "Classic's, for its scripts; msscript's own code does not read it",
    "ms_devlog": "Classic's, for its scripts; msscript's own code does not read it",
    "ms_allowdev": "Classic's, for its scripts; msscript's own code does not read it",
    "ms_dynamicnpc": "the monster scripts loaded as a map starts, ; between them; empty: the adventure's five and the mutants",
    "ms_fake_hp": "a test tool: above 0, the players' total health that Classic's scripts scale by is this number",
    "ms_fake_players": "a test tool: above 0, the count of players that Classic's scripts scale by is this number",
    "ms_debug_mem": "a test tool: above 0, the memory manager prints its count of allocations every that many seconds",
    "msscript_botfight": "1: RCBot's bots fight the monsters that fight players; 0: they leave them alone",
    "msscript_bodytime": "seconds the body of a dead monster lies there while something is left on it to take, at least 20",
    "msscript_central": "set by Apollo RP's plugin, not by hand: 1 while the characters are HAVOC 9's central ones",
    "msscript_central_got": "the answer to the msscript_central commands for Apollo RP's plugin, not a setting",
    "msscript_classes": "1: a character of the adventure has a class (Heavy, Recon or Engineer); 0: plain characters only",
    "msscript_difficulty": "how hard the adventure is: it multiplies the monsters' damage, health and number (0.1 to 5)",
    "msscript_found_wear": "how worn a gun picked up on a roleplay map is, from and to: 0 as new, 15 broken",
    "msscript_fuel": "how often a killed monster has ship fuel on its body, in percent of the usual chance; 0: never",
    "msscript_gear": "1: one inventory and one wallet with Apollo RP, where arp_h9_gear is 1 too; 0: the adventure keeps its own",
    "msscript_gear_got": "the answer to the msscript_gear commands for Apollo RP's plugin, not a setting",
    "msscript_cloak_unseen": "1: a cloaked player is no target of monsters, mutants, faction soldiers, hunters or citizens; 0: they see him as anybody else",
    "msscript_grenades": "how often a killed monster has M61 Grenades on its body, in percent of the usual chance; 0: never",
    "msscript_hostiles": "set by msscript, not by hand: how many monsters that fight players are alive",
    "msscript_knockaway": "the chance in percent that a mutant's blow knocks the weapon out of a player's hands; 0: never",
    "msscript_knockaway_gap": "seconds in which a mutant's blow takes a player's weapon once at most",
    "msscript_leavetime": "seconds a player stands still before his character is saved and leaves the world; 0: at once",
    "msscript_martial": "1: on adventure maps a character's Martial Arts level unlocks the moves of the bare hands; 0: every move from the start",
    "msscript_mode": "which of msscript's modes a map plays: auto (by the map's name), adventure, rp, survival or off",
    "msscript_mutants": "how many mutants may be alive at once on roleplay maps and in the match modes (0 to 16); 0: none",
    "msscript_mutants_all": "1: mutants in every game mode; 0: on roleplay maps only (read as a map starts)",
    "msscript_mutants_every": "seconds between two mutants, on average",
    "msscript_mutants_spot": "how many of the mutants alive may have come at the same spot; 0: no limit",
    "msscript_noclip_hide": "1: nobody sees or hits a living player in noclip, and monsters and bots leave him alone; 0: he is seen as ever",
    "msscript_probe_bots": "a test tool: 1, bots count as the adventure's players (leave it at 0 in play)",
    "msscript_skill_got": "the answer to msscript_skill for Apollo RP's plugin, not a setting",
    "msscript_slowmonsters": "1: a player's slow motion slows the monsters he sees too; 0: they keep their speed",
    "msscript_soundlog": "a test tool: 1, every sound a script starts or stops is said on the console",
    "msscript_soundreach": "how far monsters are heard, times the normal reach; 0: as their scripts have it",
    "msscript_wear": "how many full clips a gun fires from new to broken; 0: nothing wears (only with the inventory shared with Apollo RP)",
    # the client library
    "cl_h9_shiptravel": "your game goes along when the ship you are aboard flies to another server or to open space (1); 0: it stays on this server",
    # entries that need their surroundings
    "h9_ship_devtrip": "a development tool: 1, the local ship trip works (h9_ship_undock, h9_ship_dock, h9_ship_board, h9_ship_leave); never on a dedicated server",
    "arp_h9_siege": "the towns in siege now, by their keys (pc, or al xe), or all; 0 names none. Needs arp_teamplay 1 (docs\\ARP_SIEGE.txt)",
}


def good(text):
    """Whether a harvested description reads as a whole thought: not a heading, not a fragment."""
    text = brief(text)
    if text.startswith("(cvar"):  # the heading of an entry (doc_entries), read as a row
        return False
    letters = [c for c in text if c.isalpha()]
    if len(text) < 18 or not letters:
        return False
    if sum(c.isupper() for c in letters) > 0.6 * len(letters):
        return False
    if text.count("(") != text.count(")"):
        return False
    if re.search(r"(of|the|a|an|and|or|to|in|is|are|with|by|for|from|that)\s*(\.\.\.)?$", text):
        return False
    if re.match(r"^[a-z]*['\u2019]s|^_[a-z]", text):
        return False
    return True


def tracked(*patterns):
    out = []
    for pattern in patterns:
        out += sorted(ROOT.glob(pattern))
    return out


# ---- descriptions from docs\*.txt: "  name   default   what it does" ------------------------------------------
def doc_rows(names):
    """name -> text, from rows of the docs whose first word is a cvar this tool knows."""
    found = {}
    files = [ROOT / "docs" / "COMMANDS.txt"] + [p for p in sorted((ROOT / "docs").glob("*.txt")) if p.name != "COMMANDS.txt"]
    row = re.compile(r"^(\s{1,14})([a-z][a-z0-9_]{3,})\s+(\"[^\"]*\"|\S+)\s{2,}(\S.*)$")
    for path in files:
        lines = text_of(path).split("\n")
        for i, line in enumerate(lines):
            m = row.match(line)
            if not m or m.group(2) not in names or m.group(2) in found:
                continue
            body = m.group(4)
            indent = len(m.group(1))
            for follow in lines[i + 1:i + 4]:
                lead = len(follow) - len(follow.lstrip())
                if not follow.strip() or lead <= indent + 6 or row.match(follow):
                    break
                body += " " + follow.strip()
            found[m.group(2)] = body
    return found


def doc_entries(names):
    """name -> text, from the entries of docs/COMMANDS.txt: "name <values>   (cvar, default x)" with the text indented below it.
    An entry that several cvars share describes none of them by itself and is left out."""
    found = {}
    lines = text_of(ROOT / "docs" / "COMMANDS.txt").split("\n")
    head = re.compile(r"^( {1,3})([a-z_][a-z0-9_]{3,})\s.*\(cvar\b")  # _name: a value the game or a plugin sets
    for i, line in enumerate(lines):
        m = head.match(line)
        if not m or m.group(2) not in names or m.group(2) in found or head.match(lines[i - 1]):
            continue
        body = []
        for follow in lines[i + 1:i + 12]:
            if not follow.strip() or len(follow) - len(follow.lstrip()) <= len(m.group(1)):
                break
            body.append(follow.strip())
        text = re.sub(r"\s*\(msscript\\[^)]*\)", "", " ".join(body))
        found[m.group(2)] = re.sub(r"^Server cvar[:,]\s*", "", text)
    return found


# ---- descriptions from the shipped configs -------------------------------------------------------------------
def cfg_rows(path):
    """name -> (default, comment above or beside it) from a .cfg: the comment block directly over a line wins."""
    rows = {}
    block, previous = [], None
    for raw in text_of(path).split("\n"):
        s = raw.strip()
        if not s:
            block, previous = [], None
            continue
        if s.startswith("//"):
            body = s.lstrip("/").strip()
            if not body or re.match(r"^[-=_*#\s]{3,}", body):
                if re.match(r"^-{3,}", body):
                    block = []
                continue
            block.append(body)
            previous = None
            continue
        m = re.match(r"^([A-Za-z][A-Za-z0-9_]*)\s*(.*)$", s)
        if not m:
            continue
        name, rest = m.group(1), m.group(2)
        value, _, trailing = rest.partition("//")
        value = value.strip().strip('"')
        desc = " ".join(block) if block else (trailing.strip() or (previous or ""))
        if name not in rows:
            rows[name] = (value, desc)
        previous = desc if desc else previous
        block = []
    return rows


def code_comment(source, name):
    """A comment in the source that names the cvar and says what it is: '// name: what it does'."""
    m = re.search(r"//+\s*" + re.escape(name) + r"\b[:,\-]?\s*(\S[^\n]*)", source)
    return m.group(1) if m else ""


# ---- 1. the engine --------------------------------------------------------------------------------------------
def engine_cvars():
    rows = {}
    define = re.compile(r'^\+\s*(?:static\s+)?CVAR_DEFINE_AUTO\(\s*(\w+)\s*,\s*"([^"]*)"\s*,\s*([^,]+?)\s*,\s*"((?:[^"\\]|\\.)*)"')
    define2 = re.compile(r'^\+\s*(?:static\s+)?CVAR_DEFINE\(\s*\w+\s*,\s*"([^"]+)"\s*,\s*"([^"]*)"\s*,\s*([^,]+?)\s*,\s*"((?:[^"\\]|\\.)*)"')
    getter = re.compile(r'^\+\s*Cvar_Get\(\s*"([^"]+)"\s*,\s*"([^"]*)"\s*,\s*([^,]+?)\s*,\s*"((?:[^"\\]|\\.)*)"')
    for path in tracked("xash3d-h9-patches/patches/*.patch"):
        for line in text_of(path).split("\n"):
            m = define.match(line)
            if m:
                name, default, flags, desc = m.group(1), m.group(2), m.group(3), m.group(4)
            else:
                m = define2.match(line) or getter.match(line)
                if not m:
                    continue
                name, default, flags, desc = m.groups()
            rows.setdefault(name, dict(name=name, default=default, flags=flags, desc=desc, patch=path.name))
    return sorted(rows.values(), key=lambda r: r["name"])


# ---- 2. the module --------------------------------------------------------------------------------------------
def module_cvars():
    rows = {}
    # h9_* names, the race mode's mp_* ones, reTS's two team switches and mp_flashlight (Half-Life's name; TS 3.0 has no such cvar,
    # reTS adds it for the F key). TS's own mp_* cvars are not ours and are not listed
    server = re.compile(r'cvar_t\s+\w+\s*=\s*\{\s*"(h9[^"]*|mp_race[^"]*|mp_joinmidrace|mp_teammodels_force|mp_teamchange_spectate|mp_flashlight)"\s*,\s*"([^"]*)"')
    for path in tracked("reTS/dlls/*.cpp", "reTS/dlls/*.h"):
        source = text_of(path)
        for m in server.finditer(source):
            name = m.group(1)
            rows.setdefault(name, dict(name=name, default=m.group(2), where="server library", file=path.relative_to(ROOT).as_posix(),
                                       desc=code_comment(source, name)))
    create = re.compile(r'CVAR_CREATE\(\s*"([^"]+)"\s*,\s*([^,)]+?)\s*,\s*[^)]*\)\s*;?[ \t]*(?://+[ \t]*([^\n]*))?')
    indexed = re.compile(r'CVAR_CREATE\(\s*(\w+)\[\w+\]\s*,\s*"([^"]*)"')
    # a registration that names its cvar by a #define ("CVAR_CREATE(RACE_HUD_INFOKEY, ...)"): the string is looked up in reTS's headers
    macros = {}
    for header in tracked("reTS/dlls/*.h", "reTS/cl_dll/*.h", "reTS/pm_shared/*.h"):
        for m in re.finditer(r'^[ \t]*#define[ \t]+(\w+)[ \t]+"([^"]+)"', text_of(header), re.M):
            macros.setdefault(m.group(1), m.group(2))
    macro_create = re.compile(r'CVAR_CREATE\(\s*([A-Z][A-Z0-9_]*)\s*,([^;]*),[\w| ]+\)\s*;[ \t]*(?://+[ \t]*([^\n]*))?')
    # a registration through a table ("CVAR_CREATE(s_modes[i].cvarName, s_modes[i].defFile, ...)"): the table's rows
    # {"mode", "cvar name", "default", ...} are read, and the cvar name is the row's second string
    member = re.compile(r'CVAR_CREATE\(\s*\w+\[\w+\]\.\w+\s*,')
    for path in tracked("reTS/cl_dll/*.cpp", "reTS/cl_dll/*.h"):
        source = text_of(path)
        rel = path.relative_to(ROOT).as_posix()
        for m in macro_create.finditer(source):
            name = macros.get(m.group(1), "")
            if "h9" in name:
                literal = re.fullmatch(r'"([^"]*)"', m.group(2).strip())  # a default that is a computed value is shown as 0
                rows.setdefault(name, dict(name=name, default=literal.group(1) if literal else "0", where="client library", file=rel,
                                           desc=(m.group(3) or "").strip() or code_comment(source, name)))
        if member.search(source):
            for row in re.finditer(r'\{\s*"[^"]*"\s*,\s*"([^"]*h9[^"]*)"\s*,\s*"([^"]*)"', source):
                rows.setdefault(row.group(1), dict(name=row.group(1), default=row.group(2), where="client library", file=rel,
                                                   desc=code_comment(source, row.group(1))))
        for m in create.finditer(source):
            name, default, trailing = m.group(1), m.group(2).strip().strip('"'), m.group(3) or ""
            if "h9" not in name:
                continue
            rows.setdefault(name, dict(name=name, default=default, where="client library", file=rel,
                                       desc=trailing.strip() or code_comment(source, name)))
        for m in indexed.finditer(source):
            array = re.search(r"\b" + re.escape(m.group(1)) + r"\s*\[\s*\]\s*=\s*\{([^}]*)\}", source)
            for name in re.findall(r'"([^"]+)"', array.group(1)) if array else []:
                if "h9" in name:
                    rows.setdefault(name, dict(name=name, default=m.group(2), where="client library", file=rel,
                                               desc=code_comment(source, name)))
    return sorted(rows.values(), key=lambda r: r["name"])


# ---- 3. the plugins -------------------------------------------------------------------------------------------
# a default in quotes, or the name of a #define of the same file that gives it in quotes (DEFINE_TEXT)
REGISTER = re.compile(r'(?:register_cvar|create_cvar)\s*\(\s*"([^"]+)"\s*,\s*(?:"([^"]*)"|([A-Za-z_]\w*))')
DEFINE_TEXT = re.compile(r'^[ \t]*#define[ \t]+([A-Za-z_]\w*)[ \t]+"([^"]*)"', re.M)
# a default kept in a constant ("new const RB_DEFAULT_MODELS[] = "...""), as tsrp_roambots keeps its long lists
CONST_TEXT = re.compile(r'^[ \t]*new[ \t]+const[ \t]+([A-Za-z_]\w*)\[\][ \t]*=[ \t]*"([^"]*)"', re.M)
STOCK = {"admin", "adminchat", "admincmd", "adminhelp", "adminslots", "adminvote", "antiflood", "cmdmenu", "imessage", "mapchooser", "mapsmenu",
         "menufront", "multilingual", "nextmap", "pausecfg", "plmenu", "pluginmenu", "scrollmsg", "statscfg", "telemenu", "timeleft"}


def live(source):
    """The source without its comments; what is in quotes stays."""
    return re.sub(r'"(?:\^.|[^"\n])*"|/\*.*?\*/|//[^\n]*', lambda m: m.group(0) if m.group(0)[0] == '"' else " ", source, flags=re.S)


def plugin_sources():
    """(group, plugin name, path): the H9 plugins in src/, then Apollo RP's base scripts and each extra's."""
    out = [("H9 plugins", p.stem, p) for p in tracked("src/*.sma") if p.stem not in STOCK]
    out += [("Apollo RP", p.stem, p) for p in tracked("H9ApolloRP/base/addons/amxmodx/scripting/*.sma")]
    for p in tracked("H9ApolloRP/extra/*/addons/amxmodx/scripting/*.sma", "H9ApolloRP/extra/*/scripting/*.sma"):
        out.append(("Apollo RP extras", p.stem, p))
    return out


def plugin_cvars():
    config_files = tracked("H9XASH/ts/addons/amxmodx/configs/*.cfg", "H9ApolloRP/base/addons/amxmodx/configs/arp/*.cfg",
                           "H9ApolloRP/extra/*/addons/amxmodx/configs/*.cfg", "H9ApolloRP/extra/*/addons/amxmodx/configs/arp/*.cfg")
    configs = {}
    for path in config_files:
        for name, (value, desc) in cfg_rows(path).items():
            configs.setdefault(name, (path.name, value, desc))
    plugins = []
    for group, plugin, path in plugin_sources():
        source = text_of(path)
        title = re.search(r'#define\s+PLUGIN\s+"([^"]+)"', source)
        found = {}
        defines = dict(CONST_TEXT.findall(source))
        defines.update(DEFINE_TEXT.findall(source))
        for m in REGISTER.finditer(live(source)):
            if m.group(2) is not None:
                found.setdefault(m.group(1), m.group(2))
            elif m.group(3) in defines:
                found.setdefault(m.group(1), defines[m.group(3)])
        if not found:
            continue
        rows = []
        for name, default in sorted(found.items()):
            cfg = configs.get(name)
            rows.append(dict(name=name, default=default, cfg=cfg[0] if cfg else "", cfgdesc=cfg[2] if cfg else "",
                             codedesc=code_comment(source, name)))
        plugins.append(dict(group=group, plugin=plugin, title=title.group(1) if title else plugin, file=path.relative_to(ROOT).as_posix(), rows=rows))
    return plugins


# ---- 4. msscript ----------------------------------------------------------------------------------------------
# "static cvar_t s_Name = {"name", "default", flags};" and the rows of "static cvar_t s_Cvars[] = { {...}, ... };"
MS_ONE = re.compile(r'^static\s+cvar_t\s+\w+\s*=\s*(\{[^\n]*)', re.M)
MS_TABLE = re.compile(r'^static\s+cvar_t\s+\w+\[\]\s*=\s*\{\n(.*?)^\};', re.M | re.S)
MS_ROW = re.compile(r'\{\s*"([^"]+)"\s*,\s*(?:"([^"]*)"|([A-Za-z_]\w*))[^}\n]*\}[;,]?[ \t]*(?://+[ \t]*([^\n]*))?')


def msscript_cvars():
    rows = {}
    macros = {}
    for header in tracked("msscript/src/compat/*.h"):
        for m in re.finditer(r'^[ \t]*#define[ \t]+(\w+)[ \t]+"([^"]*)"', text_of(header), re.M):
            macros.setdefault(m.group(1), m.group(2))
    for path in tracked("msscript/src/host/*.cpp", "msscript/src/plugin/*.cpp", "msscript/src/character/*.cpp", "msscript/src/monsters/*.cpp"):
        source = text_of(path)
        for text in MS_ONE.findall(source) + MS_TABLE.findall(source):
            for m in MS_ROW.finditer(text):
                name = m.group(1)
                default = m.group(2) if m.group(2) is not None else macros.get(m.group(3), "")
                rows.setdefault(name, dict(name=name, default=default, file=path.relative_to(ROOT).as_posix(),
                                           desc=(m.group(4) or "").strip() or code_comment(source, name)))
    return sorted(rows.values(), key=lambda r: r["name"])


# ---- the page -------------------------------------------------------------------------------------------------
def md_table(head, rows):
    lines = ["| " + " | ".join(head) + " |", "|" + "|".join("---" for _ in head) + "|"]
    lines += ["| " + " | ".join(r) + " |" for r in rows]
    return lines


def build():
    engine = engine_cvars()
    module = module_cvars()
    plugins = plugin_cvars()
    msscript = msscript_cvars()
    known = {r["name"] for r in engine + module + msscript} | {r["name"] for p in plugins for r in p["rows"]}
    docs = doc_rows(known)
    entries = doc_entries(known)

    def describe(name, *own):
        for text in (OVERRIDES.get(name, ""), docs.get(name, ""), *own, entries.get(name, "")):
            if text and text.strip() and (name in OVERRIDES and text == OVERRIDES[name] or good(text)):
                return brief(text)
        return "(no description yet)"

    out = ["# Cvar index", "",
           "Every cvar HAVOC 9 adds, in four parts: the **engine**, the **module** (the mod's own game and client libraries), the",
           "**plugins** (the game modes and everything around them, and the Apollo RP roleplay scripts) and **msscript** (the adventure).",
           "TS's and Half-Life's own cvars are not listed. This file is written by [tools/gen_cvar_index.py](tools/gen_cvar_index.py) from",
           "the sources, so it is as current as the last time that was run.", "",
           "> [!IMPORTANT]",
           "> **Normal The Specialists 3.0 stays fully playable.** Everything below has a stock \"off\" or a default that leaves the game as",
           "> TS plays it: for example `h9_customweapons 0` gives TS 3.0's own weapons, `h9_customhands 0` its own hands and `h9_customvgui 0`",
           "> its own colours. The game modes run only on maps named for them, and any other map plays as TS plays it.", "",
           "**Where a cvar is set.** A plugin's cvars have their defaults in the plugin's own config file in `ts\\addons\\amxmodx\\configs\\`",
           "(`ts_matchmode.cfg`, `ts_assault.cfg`, ...), which also explains each one at length. A map can set them for itself in",
           "`ts\\mapconfigs\\<map>.cfg`, which runs after the map has loaded and wins for that map (see the README's presets and map configs).",
           "A preset swaps whole config files. The console and `rcon` set a cvar until the next map. Client cvars (`cl_h9_*`, and",
           "`h9_customvgui`) are the player's own and are kept in their `config.cfg`.", "",
           "- [Part 1: the engine](#part-1-the-engine)",
           "- [Part 2: the module](#part-2-the-module-the-mods-own-libraries)",
           "- [Part 3: the plugins](#part-3-the-plugins)",
           "- [Part 4: msscript](#part-4-msscript)", ""]

    # 1. engine
    own = [r for r in engine if not (r["name"].startswith("_") or "READ_ONLY" in r["flags"])]
    internal = [r for r in engine if r not in own]
    out += ["## Part 1: the engine", "",
            "The Xash3D FWGS engine of H9XASH, with the H9 patch chain in `xash3d-h9-patches/`. Its description is the one its code gives it.", ""]
    out += md_table(["Cvar", "Default", "What it does", "Patch"],
                    [[f"`{r['name']}`", f"`{r['default']}`" if r["default"] != "" else "(empty)", cell(brief(r["desc"])), f"`{r['patch']}`"] for r in own])
    out += ["", "**Set by the engine itself.** These carry state between the engine and the menu or the plugins. Read them, do not set them.", ""]
    out += md_table(["Cvar", "Default", "What it holds", "Patch"],
                    [[f"`{r['name']}`", f"`{r['default']}`" if r["default"] != "" else "(empty)", cell(brief(r["desc"])), f"`{r['patch']}`"] for r in internal])
    out += [""]

    # 2. module
    out += ["## Part 2: the module (the mod's own libraries)", "",
            "reTS is the mod's game library (`mp.dll`) and client library (`client.dll`), rebuilt from the Half-Life SDK. These are the cvars H9 adds to them.", ""]
    out += md_table(["Cvar", "Default", "What it does", "In"],
                    [[f"`{r['name']}`", f"`{r['default']}`" if r["default"] != "" else "(empty)", cell(describe(r["name"], r["desc"])), r["where"]]
                     for r in module])
    out += [""]

    # 3. plugins
    out += ["## Part 3: the plugins", "",
            "AMX Mod X plugins. Each section is one plugin, with the config file that carries its defaults and comments.", ""]
    group = None
    for plugin in plugins:
        if plugin["group"] != group:
            group = plugin["group"]
            out += [f"### {group}", ""]
        cfgs = sorted({r["cfg"] for r in plugin["rows"] if r["cfg"]})
        where = f" Config: {', '.join('`' + c + '`' for c in cfgs)}." if cfgs else ""
        out += [f"#### {plugin['plugin']}", "", f"`{plugin['file']}`.{where} {len(plugin['rows'])} cvars.", ""]
        out += md_table(["Cvar", "Default", "What it does"],
                        [[f"`{r['name']}`", f"`{r['default']}`" if r["default"] != "" else "(empty)",
                          cell(describe(r["name"], r["cfgdesc"], r["codedesc"]))] for r in plugin["rows"]])
        out += [""]

    # 4. msscript
    out += ["## Part 4: msscript", "",
            "The Metamod plugin that runs the adventure: its monsters, items and characters, and the mutants of the other modes. All of these are",
            "server cvars: set them in `server.cfg`. The `ms_` ones are Master Sword Classic's own, which its scripts look for.", ""]
    out += md_table(["Cvar", "Default", "What it does", "In"],
                    [[f"`{r['name']}`", f"`{r['default']}`" if r["default"] != "" else "(empty)", cell(describe(r["name"], r["desc"])), f"`{r['file']}`"]
                     for r in msscript])
    out += [""]
    return plain("\n".join(out)) + "\n", engine, module, plugins, msscript


def main():
    page, engine, module, plugins, msscript = build()
    undescribed = page.count("| (no description yet) |")
    summary = (f"engine {len(engine)}, module {len(module)}, plugins {sum(len(p['rows']) for p in plugins)} in {len(plugins)} files, msscript {len(msscript)}; "
               f"{undescribed} rows without a description")
    if "--check" in sys.argv:
        current = OUT.read_text(encoding="utf-8").replace("\r\n", "\n") if OUT.exists() else ""
        if current != page:
            print("CVARS.md is out of date: run python tools/gen_cvar_index.py")
            return 1
        print("CVARS.md is current (" + summary + ")")
        return 0
    OUT.write_text(page, encoding="utf-8", newline="\n")
    print("CVARS.md written: " + summary)
    return 0


if __name__ == "__main__":
    sys.exit(main())
