/*
 * tsrp_roambots.sma -- roaming citizens for H9's roleplay maps, and the factions' patrols.
 *
 * RCBots that walk a roleplay city's public streets, halls and walkways at a walk, stop now
 * and then, talk when they meet, and fight only whoever attacks them, so that the city looks
 * lived in; and, while Apollo RP's team play runs, a few armed bots of the Middle Sea Republic and
 * of the Insurrection among them, which keep to the towns their faction holds (FACTIONS, below). They keep out of homes, shops and MSR space because the map's waypoints do: a
 * roleplay map gives RCBot
 * roam waypoints laid only in its public spaces (for h9_tsrp_newbyzantium,
 * export-map\h9_tsrp_newbyzantium\roamwaypoints.mjs writes them with every build of the map).
 *
 * WHERE IT RUNS. On a roleplay map, by the same test as ts_matchmode's (roleplay_map() below),
 * and only when that map's mapconfig asks for citizens with tsrp_roambots 1. On every other map
 * it registers its cvars and its status command and does nothing else at all: no forwards, no
 * tasks, no bots. It also stands down when ts_matchmode plays its match on the map
 * (tsm_enabled 1), which adds and balances bots of its own.
 *
 * HOW THE BOTS BEHAVE. The patched RCBot does that (rcbot-patch CHANGE 8, rcbot-ts-roam.patch):
 * while this plugin holds tsrp_roambots_active at 1, every bot is a roamer -- it walks between
 * random waypoints at the speed of a player's walk key, pauses now and then, never jumps or
 * ducks, buys nothing, and is armed only when tsrp_roambots_weapons says so. It takes nobody for
 * an enemy but whoever hurt it in this life, and, in an insurgency, the players the insurgents are
 * set against. This plugin owns the rest: how many there are, their names and models, where they
 * appear, pickups, talking, the insurgency, and the slots real players need.
 *
 * WHAT IT PROVES IT RELIES ON. A bot is a fake client: it sends no client commands and is sent no
 * messages, AMXX's connect forwards do not fire for RCBot's bots, and in TS neither Ham_Spawn nor
 * Ham_TakeDamage fires at all. So everything here runs from a one-second task (bots are found by
 * polling the slots), FM_PlayerPostThink (measured firing for bots and players alike), and
 * engclient_cmd. The one other hook, FM_Touch for pickups, is counted, and amx_roambots shows
 * every counter, so whether each path runs is read off the server rather than assumed. The chat
 * commands come from real players' say; RCBot asks for a stuck citizen to be moved with a server
 * command, tsrp_roambots_unstick.
 *
 * SPAWNS. The map's generator also writes configs\tsrp_roamspots_<map>.cfg: places on the
 * public floor, each with its district. A citizen who has just (re)spawned is moved to one of them
 * in a district other than the one it stands in, the district with the fewest citizens, away from
 * real players where it can be. No file: TS's own spawn points.
 *
 * HURT AND KILLED. Players can hurt and kill citizens (tsrp_roambots_god 1 makes them unhurtable).
 * A citizen someone hurts fights that one back, with its hands, until he dies or leaves, or has
 * not hurt it for tsrp_roambots_defend_time seconds (RCBot, with tsrp_roambots_defend 1). A dying
 * citizen is left to TS: its body stays where it fell, TS respawns it on its own schedule, and the
 * moment it is back on its feet it is moved far off to another district with a new face from the
 * model list, so nobody sees the same citizen stand up again.
 *
 * HOSTILITY ENDS WITH THE LIFE. A citizen RCBot sees hurt by a player (the player behind pev
 * dmg_inflictor when its health falls: TS fires no damage hook) holds him for its attacker, and
 * lets him go when he dies, leaves, or has not hurt it for tsrp_roambots_defend_time seconds. All
 * of that is RCBot's, and needs an rcbot_mm.dll built from the rcbot-patch source of CHANGE 8 with
 * the defend_time rule (no tsrp_roambots_defend_time string in the DLL: an older build, which holds
 * the attacker for the rest of the citizen's life, so the citizens go for him again at his next
 * life). This plugin keeps a record of the same thing, one row per citizen and player
 * (amx_roamhostile prints it, inferred from the same health fall and inflictor, so it can differ
 * from RCBot's own), and ends a row when the player is back on his feet after a death, leaves, or
 * (where something writes pev team or pev playerclass, which the roleplay maps as shipped do not)
 * changes team or class. tsrp_rb_forgive_seconds above 0 sets tsrp_roambots_defend_time to that:
 * seconds after his last blow, RCBot lets him go. tsrp_rb_forget_cmd adds an action when a row
 * ends: 1 sends "rcbot roamforget <player>" (a build that has the command; any other prints that
 * the command does not exist), 2 sends away each citizen that was hostile to him once no player
 * can see it go, and keep_count brings in a fresh one (for an RCBot build that holds the attacker
 * for the whole life: a kick is the one thing that makes such a citizen forget).
 *
 * GETTING STUCK. RCBot judges a citizen by how far it gets, not how fast it moves: after about 5
 * seconds without getting anywhere it gives its goal up for another, and after about 12 it asks
 * this plugin to move it (the server command tsrp_roambots_unstick). The plugin then does what it
 * does after a death, without the death: a place in another district and a new face -- once no
 * real player near the citizen can see it go; RCBot asks again every 2 seconds until then.
 *
 * TALKING. Two citizens who meet -- within tsrp_roambots_talk_range of each other, level, in sight
 * of each other, both on the ground and unhurt in this life -- stop to talk with the chance
 * tsrp_roambots_talk. The plugin holds them with FL_FROZEN (the patched RCBot then stands still and
 * leaves its view alone), turns them to face each other, and has them murmur in turns for 3 to 6
 * seconds (sound\h9\murmur\murmur1-6.wav, each one precached only when it is installed); then
 * they walk on. A pair is asked once as they pass: after a talk, or a chance not taken, neither
 * stops again for a while. A hurt talker, or an insurgency, ends the talk at once.
 *
 * A WORD TO A PLAYER. A real player who presses +use (E) on a citizen within RB_HEED_REACH gets a
 * murmur from it, played from the citizen itself, and the citizen turns to face him and stays so
 * for RB_HEED_TIME (the same hold as a talk). tsrp_roambots_use 0 turns it off; after one, that
 * citizen and that player each wait tsrp_roambots_use_cooldown seconds before the next. A citizen
 * that is talking, hurt in this life, or an insurgent has nothing to say.
 *
 * INSURGENCY. An admin (tsrp_roambots_admin_flag) types .insurgency in chat: every citizen takes
 * the insurgent version of its face (tsrp_roambots_insurgent_models, "civilian:insurgent" pairs)
 * and the weapons of tsrp_roambots_insurgent_weapons, and RCBot sets the citizens on the players
 * (tsrp_roambots_insurgency): every player who is not a bot, or, with tsrp_roambots_insurgent_team
 * set, only the players of that team; with team play running (TEAMS, below) every player and every
 * bot that is not on the Insurrection team (a bot of the Middle Sea Republic is one, FACTIONS below), and
 * never one of the Insurrection team, whatever that says.
 * They take up arms one at a time, tsrp_roambots_pace seconds apart (1 by default), as ts_matchmode arms its players, and the
 * first weapon listed is given last and held: RCBot fights with the weapon in hand. A citizen
 * killed in the insurgency comes back an insurgent. TS throws a dying player's whole arsenal to
 * the ground; of an insurgent's, the gun in its hands is left (tsrp_roambots_insurgent_drop 0:
 * nothing). .civilians puts the insurgents down the same way, one at a time, leaving nothing on
 * the ground, and they come back as citizens. A mapconfig can start its map in an insurgency
 * (tsrp_roambots_insurgency 1) or switch both commands off (tsrp_roambots_commands 0).
 * The same switch is thrown, without an admin to test, by the server command tsrp_roambots_insurgency_set
 * <1|0> [who] (rcon, or a plugin's server_cmd): Apollo RP's siege calls it while a siege lasts, and leaves a
 * hand-typed .civilians the last word.
 *
 * SIEGES. tsrp_roambots_insurgency_set 2 (Apollo RP's siege sends it; the cvar then reads 2) raises the citizens for the two sides of
 * the towns in siege in place of the Insurrection: the side that attacks (ARP_Siege's ARP_H9_SiegeAttacker) and the one that holds the
 * town. With a siege in more than one town each citizen has a side of one of them. They are dealt out evenly (siege_deal), again when a
 * siege begins or ends. A side is 1 the Middle Sea Republic, 2 the Insurrection, 3 the Proletarians, or 100 and the number of a
 * player-made faction, which are all on team 4: the core and the game library are told of which one the bot is (faction_tell).
 * A citizen raised so is on its side's team. It wears, for the Republic, a face of tsrp_roambots_msr_models; for a player-made faction
 * the model that faction has chosen (ARP_H9Factions' H9Factions_Model), or without one the insurgent version of its own; for the
 * Insurrection the insurgent version; for the Proletarians its own (while Apollo RP forces the factions' models, model_now has the last
 * word for the first three teams). The Republic's carry tsrp_roambots_msr_weapons, all others tsrp_roambots_insurgent_weapons. It fights
 * the other side of a siege its side is in, and nobody else but who hurts it (HOSTILITY OF THE FACTIONS). The rest is the insurgency's:
 * the pace, the deaths, .civilians, and how they are put down. Without team play, or with no town in siege, 2 is 1.
 *
 * TEAMS. With Apollo RP's team play running -- arp_teamplay 1 and TS running its list of three teams, the server
 * cvar arp_teamplay_on, which ARP_TS sets -- a citizen is on the Proletarians' team (team 3) and, while an
 * insurgency lasts, on the Insurrection team (2), in its team field (what RCBot compares) and in TS. A bot joins
 * onto the team with the fewest players (TS's rule for a join, mp_defaultteam 0), so this plugin moves each
 * citizen to its team as soon as it sees it, before it has spawned; TS then keeps it there through every respawn.
 * The look-at plaque of Apollo RP reads Civilian and Insurgency from that team field, and an insurgent
 * citizen takes every player and every bot that is not on the Insurrection team for an enemy and never one of it
 * (rcbot-patch CHANGE 14). .insurgency puts every citizen's team field on 2 at once, and moves each citizen to
 * team 2 in TS as it takes up arms; .civilians moves them back to team 3 as it puts them down. TS takes a bot
 * that changes team out of play for its respawn time (5 seconds in server.cfg) and RCBot respawns it, so it
 * comes back as after a death: in another district, with the new team's face and arms, and with nothing of its
 * old arms on the ground. The plugin holds no team's name: the numbers are the places of the teams in TS's list
 * (the TeamNames message), which Apollo RP writes. Without team play none of this runs, and the citizens are as
 * they were.
 *
 * FACTIONS. Every bot this plugin runs has a faction, g_faction[]: a citizen (the roaming civilians above), a bot of the
 * Middle Sea Republic (team 1) or a bot of the Insurrection (team 2). While team play runs, tsrp_roambots_msr_count bots of
 * the Republic and tsrp_roambots_ins_count of the Insurrection are always out besides the citizens (stock 0 and 0: none), in
 * the slots the citizens use: kinds_wanted() gives the two factions their slots first, a slot each in turn, and the citizens
 * what is left, so when real players need the slots the citizens leave first. new_faction() is the one place that says which
 * kind a new bot is (a faction that has fewer than it wants, else a citizen), rb_team_of() the one place that says which team
 * each kind is on. A faction's bot wears a face of its faction's list (tsrp_roambots_msr_models, tsrp_roambots_ins_models;
 * while Apollo RP forces the factions' models, a face that arp_h9_models_msr or arp_h9_models_ins has not is changed for one
 * of that list, model_now), its faction's name with a number ("Enforcer 1": tsrp_roambots_msr_name, tsrp_roambots_ins_name;
 * empty: a name from the lists below for that face's gender), and at every life its faction's weapons, the first one listed in hand, as
 * an insurgent is armed: tsrp_roambots_msr_weapons for the Republic's, tsrp_roambots_insurgent_weapons for the Insurrection's.
 * It picks up weapons and ammunition, is never made unhurtable (tsrp_roambots_god is the citizens'), does not stop to talk or
 * answer +use, and of what it throws down as it dies only the gun in its hands stays (tsrp_roambots_insurgent_drop 0: nothing).
 * The insurgency (its pace, its faces, its arms, .insurgency and .civilians) acts on citizens only. Without team play there
 * are no faction's bots: those out leave one a second.
 *
 * HOSTILITY OF THE FACTIONS. RCBot knows each faction's bot from tsrp_roambots_factions, which this plugin sets once a second
 * (rcbot-patch CHANGE 15): its slot, the teams it is hostile to and the towns it keeps to. A bot of the Middle Sea Republic is
 * always hostile to the Insurrection (team 2: its players, its bots and the citizens raised as insurgents), and friendly to
 * the Proletarians, players and citizens, unless one of them hurts it: he is then its enemy for that life, as a citizen's
 * attacker is (HOSTILITY ENDS WITH THE LIFE). A bot of the Insurrection is always hostile to the Republic (team 1) and, the
 * same way, friendly to the Proletarians unless attacked. While a town is in siege the two sides of that siege (SIEGES, above) are
 * hostile to each other as well, whoever they are, unless they are friends (ARP_H9Factions' relations); a side that is in no siege
 * is drawn into none. Player-made factions share team 4, so RCBot is told the side of everybody on it (tsrp_roambots_sides,
 * rcbot-patch CHANGE 22). A faction's bot never fights one of its own
 * team, not even one who hurt it, unless it is set on him (SET ON A PLAYER) or its faction wants him (Apollo RP's ARP_H9Wanted,
 * arp_h9_wanted_for). The citizens keep their own rules (TEAMS, INSURGENCY).
 *
 * PATROL. A faction's bot keeps to the towns its faction holds (ARP_Siege's ARP_H9_TownHolder: the Republic holds every town
 * until a siege is won; the Insurrection holds none until it takes one, and until then its bots roam the whole city). The towns
 * are the [town] sections of the map's siege.ini, each the box of its zone in zones.ini (configs\arp\maps\<map>\, ARP_Siege's and
 * ARP_Zones' own files). This plugin gives RCBot the boxes in tsrp_roambots_town_boxes and each bot's towns in
 * tsrp_roambots_factions, and RCBot sends the bot only to waypoints inside them (anywhere when they have none it may use), so
 * one that stands outside walks back. RCBot cannot hold a bot inside a box: its path may cross another town, and a portal or a
 * fight may take it out; its next goal brings it back. Each time it is back on its feet, and when it is stuck, it is put in the
 * held town with the fewest of its faction (any town while its faction holds none), at one of RCBot's own waypoints there
 * (rcbot\waypoints\ts\<map>.rcw beside the game folder), out of every real player's sight where it can be. tsrp_roambots_patrol 0: they
 * go anywhere and are placed as the citizens are. Without siege.ini there are no towns and they go anywhere; without ARP_Siege the Republic holds every town and
 * no town is ever in siege.
 *
 * THE PLACES OF A SIEGE. While Apollo RP's arp_h9_siege_places is 1 the bots of both sides of a siege are in the town in siege, at the places of the map's siege_spots.ini, unless every
 * town of the map is in siege (the comment over places_on() has the rules).
 *
 * FOOTING AND SPREAD (Apollo RP's arp_h9_npc_footing and arp_h9_npc_spread, read here; 0 or missing: neither). With arp_h9_npc_footing 1 no
 * bot is put at a place in water over its knees (spot_clear), and one that has stood in water up to its waist for RB_WET_SECS seconds is
 * put elsewhere as a stuck one is, once no player sees it (spread_tick). With arp_h9_npc_spread 1 the districts make towns (a district's
 * name before its last _<number>: al_3 is in al), a citizen is placed in the town with the fewest citizens and, in it, the district with the
 * fewest; and every RB_SPREAD_EVERY seconds, while no insurgency and no siege fight run, when the fullest town has two citizens or more
 * over the emptiest, one of it that nobody sees and that is busy with nobody is put in the emptiest (RCBot's goals are any waypoints, so
 * they drift to the towns with the most of them).
 *
 * BY TOWNS. While tsrp_roambots_by_towns is 1 (the default) and the map has towns, the two counts above follow who holds them: when
 * the Republic holds a town and the Insurrection none, the Insurrection's bots are not out, and the other way round; when each holds at
 * least one, both are out and fight. A town held by the Proletarians or a player-made faction counts for neither. While any town is in
 * siege both are out. A faction's HUNTERS come for their player all the same. The bots of a faction that has no place left walk off where
 * nobody sees them (one a second, as when team play ends) and come back when it takes a town. tsrp_roambots_by_towns 0: always out.
 *
 * HUNTERS. A player at five stars with a faction is hunted by bots of it until he is dead (Apollo RP's arp_h9_hunters, 0 for none; the
 * comment over hunt_count() has the rules).
 *
 * NAMES MATCH FACES. Each model in tsrp_roambots_models carries its gender, ":f" or ":m" after the
 * name ("prole_fem:f"); a model without one is neither. A citizen's name is drawn from the list for
 * its model's gender -- tsrp_roambots_names_f, tsrp_roambots_names_m, or tsrp_roambots_names for a
 * model with none; empty, the plugin's own lists -- one no other citizen has had on this map while
 * the list lasts, and a new face after a death is a model of the same gender, so the name still
 * fits. Names are given as citizens join, one every RB_JOIN_GAP seconds, so never in a burst.
 *
 * SLOTS. tsrp_roambots_reserve slots are always left free for real players: when people join, a
 * citizen leaves (a dead one, or the one farthest from any player; the citizens before the factions'
 * bots, FACTIONS above), and they come back as people leave. RCBot's own fill is switched off (min_bots -1, max_bots -1) while citizens run, so this
 * plugin is the only thing that adds or removes them, one at a time.
 *
 * CVARS (registration defaults; plugin_cfg puts them back at every map, then runs
 * configs\tsrp_roambots.cfg, then the map's own ts\mapconfigs\<map>.cfg lines for them):
 *   tsrp_roambots          0|1   citizens on this map (a roleplay map's mapconfig turns it on)
 *   tsrp_roambots_count    12    how many, at most (fewer when real players need the slots)
 *   tsrp_roambots_reserve  2     slots always kept free for real players (at least 1)
 *   tsrp_roambots_weapons  0|1   0: unarmed, and nothing on the ground is picked up
 *   tsrp_roambots_models   "proletarian_healthy:m;proletarian:m;prole_fem:f;prole_bfem:f"
 *   tsrp_roambots_names_f  ""    women's names, ";" between them; empty: the list in this file
 *   tsrp_roambots_names_m  ""    men's names; empty: the list in this file
 *   tsrp_roambots_names    ""    names for a model with no gender; empty: the list in this file
 *   tsrp_roambots_speed    120   the walk, units a second (read by RCBot)
 *   tsrp_roambots_pause    40    percent chance of a pause before each walk (read by RCBot)
 *   tsrp_roambots_god      0|1   1: citizens cannot be hurt
 *   tsrp_roambots_debug    0|1   1: log every placement, pickup refused and weapon dropped
 *   tsrp_roambots_defend   0|1   1: a citizen someone hurts fights that one back (read by RCBot)
 *   tsrp_roambots_defend_time 30  seconds it goes on without being hurt again before it lets him
 *                                be (read by RCBot)
 *   tsrp_rb_forgive_seconds 0    0: tsrp_roambots_defend_time is left as it is; N: it is set to N
 *   tsrp_rb_forget_cmd     0|1|2 0: nothing more than RCBot's own rules; 1: "rcbot roamforget <player>"
 *                                when a hostility ends (needs a build that has it); 2: the citizens
 *                                that were hostile to him are sent away and replaced
 *   tsrp_roambots_talk     40    percent chance that two citizens who meet stop to talk
 *   tsrp_roambots_talk_range 150 how close two citizens are when they stop to talk
 *   tsrp_roambots_insurgency 0|1|2 1: the citizens are insurgents (.insurgency and .civilians set it;
 *                                read by RCBot); 2: they fight for the two sides of a siege (SIEGES)
 *   tsrp_roambots_insurgent_models  "proletarian_healthy:ins_prole_helm;proletarian:ins_proletarian;
 *                                prole_fem:ins_prole_fem;prole_bfem:ins_prole_bfem" (one line)
 *   tsrp_roambots_insurgent_weapons "13:3,22:2"   TS weapon id:spare magazines, as the class lines
 *   tsrp_roambots_insurgent_team 0  0: insurgents are set on every player who is not a bot; with team play
 *                                on every player and every bot that is not on their own team; a team
 *                                number: only on that team's players (and bots), 1 the Middle Sea
 *                                Republic's (read by RCBot)
 *   tsrp_roambots_insurgent_drop 1  1: a dying insurgent leaves the gun in its hands; 0: nothing
 *   tsrp_roambots_pace   1.0     seconds between one citizen's rising (or standing down) and the next's, at least 0.1;
 *                                0.25 was the fixed step before this cvar. Read when the pace starts.
 *   tsrp_roambots_admin_flag "h" the admin flags .insurgency and .civilians need; empty: anyone
 *   tsrp_roambots_commands 0|1   0: .insurgency and .civilians do nothing on this map
 *   tsrp_roambots_use      0|1   1: a player's +use on a citizen gets him a murmur
 *   tsrp_roambots_use_cooldown 8  seconds before that citizen, or that player, does it again
 *   tsrp_roambots_msr_count 0    bots of the Middle Sea Republic always out while team play runs (FACTIONS)
 *   tsrp_roambots_ins_count 0    bots of the Insurrection always out while team play runs
 *   tsrp_roambots_by_towns 1     1: those two counts follow who holds the towns (BY TOWNS); 0: always out
 *   tsrp_roambots_msr_models "RepuTengu:m;reputengu_dust:m;reputengu_soot:m;reputengu_mud:m;repuheavy_pack:m;RepuHeavyM:m;
 *                                repuheavy_fem:f;repuheavy_fem_pack:f" (one line)  the Republic's bots' faces, as tsrp_roambots_models
 *   tsrp_roambots_ins_models "XCCPRurik:m;XCCPRurik_scuffed:m;XCCPsgts:m;XCCPsgts_helmet_off:m;XCCPSoldier-wartorn:m;
 *                                ins_proletarian:m;ins_prole_helm:m;ins_prole_fem:f;ins_prole_bfem:f" (one line)  the Insurrection's
 *   tsrp_roambots_msr_weapons "5:3,22:2"  the Republic's bots' weapons, as tsrp_roambots_insurgent_weapons, which the
 *                                Insurrection's bots carry
 *   tsrp_roambots_reload   5     seconds between two reloads an armed bot is made to start; 0: never (A BOT'S AMMUNITION)
 *   tsrp_roambots_resupply 20    seconds between two refills of an armed bot's spare magazines; 0: never
 *   tsrp_roambots_patrol   0|1   1: a faction's bot keeps to the towns its faction holds (PATROL); 0: anywhere
 *   tsrp_roambots_msr_name "" the name of the Republic's bots, numbered ("Enforcer": Enforcer 1, Enforcer 2); empty: a citizen's name
 *   tsrp_roambots_ins_name "" the same for the Insurrection's ("Insurgent")
 *   tsrp_roambots_shove    0|1   1: a bot that is shoved (h9_shovemod) by somebody of another side, or a Proletarian by a Proletarian, attacks him
 *                                until one of the two dies (SET ON A PLAYER); one shoved by its own faction is only pushed. 0: none attacks
 *   tsrp_roambots_halt     0     percent chance in each second that a bot of the Republic stops and searches a player near it (STOP AND SEARCH)
 *   tsrp_roambots_halt_range 220 how near he is
 *   tsrp_roambots_halt_time 5    seconds he has to stand still
 *   tsrp_roambots_halt_again 300 seconds before the same player is stopped again
 *   tsrp_roambots_seize    0|1   1: a bot of the Republic takes a weapon a Proletarian holds without a licence for it (STOP AND SEARCH)
 *   tsrp_roambots_seize_range 700 how far it sees one
 *   tsrp_roambots_wanted   0|1   1: a bot of the Republic or the Insurrection attacks a player its faction wants on sight, whatever his team (WANTED ON SIGHT)
 *   tsrp_roambots_targets, tsrp_roambots_walkup, tsrp_roambots_follow, tsrp_roambots_next_name, _next_face, _next_team  (set by this plugin, read by RCBot)
 *   tsrp_roambots_active   (set by this plugin, read by RCBot: 1 while citizens run)
 *   tsrp_roambots_factions, tsrp_roambots_sides, tsrp_roambots_town_boxes  (set by this plugin, read by RCBot: HOSTILITY OF THE FACTIONS, PATROL)
 *
 * amx_roambots (server console or an admin with ADMIN_CFG): what it is doing and every counter, the factions and the towns.
 * amx_roamhostile (the same): which citizen is hostile to which player, and when it ends.
 * .insurgency and .civilians (chat, an admin with tsrp_roambots_admin_flag): INSURGENCY, above.
 * .follow, .unfollow and .unstick (chat, roleplay and adventure maps; Apollo RP's arp_h9_follow 1): FOLLOW, over follow_side().
 * tsrp_roambots_unstick <entity index> (server command, sent by RCBot): GETTING STUCK, above.
 * tsrp_roambots_insurgency_set <2|1|0> [who] (server command): INSURGENCY and SIEGES, above.
 *
 * ASCII only, braces on every block, no backslash escapes in strings.
 */

#include <amxmodx>
#include <amxmisc>
#include <fakemeta>
#include <tsfun>
#include <h9_vgui>

// H9: pev() with two arguments gives a float field cut to a whole number (fakemeta pev.cpp: return (cell)rets.f), which Float: then reads
// as a tiny float (300 health became 4e-43): a float field is read by reference here
stock Float:pev_f(ent, field)
{
	new Float:v;
	pev(ent, field, v);
	return v;
}

// The model and name lists are parsed in buffers of a few hundred cells each.
#pragma dynamic 16384

#define PLUGIN  "TSRP Roaming Citizens"
#define VERSION "1.9"
#define AUTHOR  "h9"

// Player-slot arrays are indexed 1..MAX_PLAYERS (AMX Mod X's own limit); the server's real slot count,
// as far as AMX Mod X goes, is g_maxplayers.
#define RB_SLOTS (MAX_PLAYERS + 1)

#define RB_TASK_TICK 73100
#define RB_TASK_PACE 73101
#define RB_TASK_JOIN 73102

// tsrp_roambots_defend_time when it is not above 0: RCBot's own default.
#define RB_DEFEND_TIME_DEFAULT 30.0

// The first citizen joins this long after the map starts: ts_matchmode zeroes RCBot's quota and
// sends every bot away on its first tick (a second in) on a map it does not play, so ours come after.
#define RB_WARMUP 6.0
// One citizen joins every RB_JOIN_GAP seconds, one leaves per tick: never a burst in one frame.
#define RB_JOIN_GAP 2.0
// A citizen is moved this long after it is back on its feet, so TS has finished spawning it.
#define RB_PLACE_DELAY 0.2

// Two citizens who stop to talk do so for RB_TALK_LEAST to RB_TALK_MOST seconds, each murmuring
// every 2 x RB_TALK_TURN; then neither stops again for RB_TALK_AGAIN, nor, when the chance was not
// taken, for RB_TALK_RETRY. They are no farther apart up or down than RB_TALK_RISE.
#define RB_TALK_LEAST 3.0
#define RB_TALK_MOST 6.0
#define RB_TALK_TURN 2.4
#define RB_TALK_AGAIN 40.0
#define RB_TALK_RETRY 15.0
#define RB_TALK_RISE 48.0
#define RB_MURMURS 6
#define RB_MURMUR_LEN 40

// The insurgent face pairs, and the highest TS weapon id (tsconst.inc, TSW_TKNIFE).
#define RB_INS_MAX 16
#define RB_TSW_LAST TSW_TKNIFE
// The most weapons of tsrp_roambots_insurgent_weapons an insurgent is given.
#define RB_INS_WEAPONS 8
// One citizen takes up arms, or is put down, every tsrp_roambots_pace seconds -- after ts_matchmode's arm
// stagger (ARM_STAGGER) -- so a whole city's team moves, faces, respawns and gives never land in one frame: each move is
// a userinfo change every client is told of, and a respawn that the bot's own placement and arming follow. At least RB_PACE_LEAST.
#define RB_PACE_DEFAULT "1.0"
#define RB_PACE_LEAST 0.1

// The citizens' changes that every client is told of -- a new bot's name, its face (the model key) and its team (a jointeam, which
// respawns it) -- go one at a time, tsrp_roambots_join_pace seconds apart, for all the bots together (task_join): a new bot's name when its
// turn comes, its face a step later, its team a step after that (still before its first spawn: TS holds a joining bot back for its
// respawn time), and the next bot's after it, as ts_matchmode's bot flow places its bots. A bot's connection is one too, and the
// insurgency's moves (tsrp_roambots_pace) wait a beat when a change of this plugin has taken the frame, so no two land in one frame.
// 0 takes a new bot on at once, face, name and team together, and writes every face and team at the once-a-second tick.
#define RB_JOIN_PACE_DEFAULT "0.5"

// A player's +use reaches a citizen this far from his eyes; the citizen faces him for RB_HEED_TIME.
#define RB_HEED_REACH 96
#define RB_HEED_TIME 2.5

#define RB_SPOTS_MAX 4096
// FOOTING AND SPREAD (above): the seconds a bot stands in deep water before it is put elsewhere, and between two looks at the towns' citizens
#define RB_WET_SECS 5
#define RB_SPREAD_EVERY 10.0
#define RB_DISTRICTS_MAX 32
#define RB_NAMES_MAX 64
#define RB_MODELS_MAX 16
#define RB_NAME_LEN 32
#define RB_LIST_LEN 1024

// A spot is clear when nobody alive stands within RB_SPOT_ROOM of it, and, on the first pass,
// no real player within RB_UNSEEN (so a citizen does not appear in front of someone).
#define RB_SPOT_ROOM 72.0
#define RB_UNSEEN 768.0
#define RB_PLACE_TRIES 24

// A model's path, "models/p_ak47.mdl".
#define RB_MODEL_LEN 64

#define RB_DAMAGE_NO 0.0
#define RB_DAMAGE_AIM 2.0
#define RB_FL_KILLME (1<<30)
#define RB_HULL_HUMAN 1
#define RB_DONT_IGNORE_MONSTERS 0
#define RB_IGNORE_MONSTERS 1
#define RB_IGNORE_GLASS 0x100
#define RB_FL_ONGROUND (1<<9)
#define RB_FL_FROZEN (1<<12)
#define RB_IN_USE (1<<5)

// Team play (TEAMS, above): the numbers of include\ApolloRP_H9Teams.inc, which this plugin does not include (it is built before Apollo RP's includes are in place). They are the
// places of the teams in TS's list (Middle Sea Republic;Insurrection;Proletarians), which Apollo RP writes and TS's TeamNames message says it runs: the plugin holds no team's
// name, it reads the list. A move that did not take is asked again after RB_TEAM_RETRY seconds, RB_TEAM_TRIES times.
#define RB_TEAM_MSR 1
#define RB_TEAM_INSURRECTION 2
#define RB_TEAM_PROLETARIAN 3
#define RB_TEAM_FACTIONS 4
#define RB_TEAM_RETRY 2.0
#define RB_TEAM_TRIES 3
#define RB_TEAMS 8
#define RB_TEAM_NAME_LEN 40

// The kinds of bot (FACTIONS, above), each counted in an array of RB_KINDS
#define RB_FACTION_NONE 0
#define RB_FACTION_CITIZEN 1
#define RB_FACTION_MSR 2
#define RB_FACTION_INS 3
#define RB_KINDS 4

// The towns of the map (PATROL, above): at most RB_TOWNS from siege.ini, a key and a zone name this long. RCBot's waypoints, read from its
// file for the placement of a faction's bot (RB_WPTS_MAX, RCBot's own MAX_WAYPOINTS): a waypoint lies on the floor, and a bot is placed
// RB_WPT_RISE over it (a standing player's origin is 36 over his feet). RB_WPT_NOT are the waypoints RCBot never sends a roamer to (RoamGoal's
// flags: deleted, crouch, ladder, lift, aiming, wait for lift, jump, teleport, fly, opens later, human tower, unreachable), never a placement.
#define RB_TOWNS 8
#define RB_TOWN_KEY 16
#define RB_ZONE_NAME 40
#define RB_WPTS_MAX 4096
#define RB_WPT_RISE 36.0
// The paths between them that a roamer can walk, at most this many are read
#define RB_WAYS_MAX 16384
// HUNTERS: the stars a hunt starts at; how far from a player his nearest waypoint may be; the places tried for a hunter at one time; the seconds
// after which one that has not seen him is put near him again, and the least between two such moves
#define RB_HUNT_STARS 5
#define RB_HUNT_AT 400.0
#define RB_HUNT_TRIES 40
#define RB_HUNT_LOST 30.0
#define RB_HUNT_AGAIN 5.0
#define RB_HUNT_REACH 1200.0 // no waypoint in a straight line from him: the nearest within this
#define RB_HUNT_MISSED 10.0 // seconds until a wave none of whom was killed is tried again
#define RB_HUNT_HAND 20.0 // seconds a wave's bots may fail to come before msscript's soldiers are asked for in their place
#define RB_HUNT_EARLY 20.0 // seconds before a wave its bots are asked for
#define RB_WANTED_SEE 1500.0   // how far a bot sees a player its faction wants on sight (WANTED ON SIGHT)
// FOLLOW, the numbers ts_matchmode has in its code: the steps of a second; the seconds out of formation after which a bot is put beside its player, and how far from
// him; within how many units of him it is pushed away, how fast and for how long; the reach of .unstick and the seconds between two
#define RB_TASK_FOLLOW 73425
#define RB_FOLLOW_STEP 0.1
#define RB_FOLLOW_LEASH 5.0
#define RB_FOLLOW_RING 40.0
#define RB_FOLLOW_TIGHT 40.0
#define RB_FOLLOW_PUSH 260.0
#define RB_FOLLOW_PUSH_SECS 0.7
#define RB_FOLLOW_OFF 56.0
#define RB_FOLLOW_OFF_AGAIN 3.0
// The least seconds between two times a bot is put beside its player
#define RB_FOLLOW_AGAIN 1.0
// WHERE THEY DO NOT COME: half the width and height of a jail cell round its place in jailmod.ini; the steps in which the room round a player is walked through, the
// way from him that is out in the open, and the most steps
#define RB_CELLS 20
#define RB_CELL_WIDE 128.0
#define RB_CELL_HIGH 100.0
#define RB_ROOM_STEP 32.0
#define RB_ROOM_FAR 800.0
#define RB_ROOM_MOST 1200
#define RB_ROOM_HALF 28
#define RB_WPT_NOT ((1<<31)|(1<<28)|(1<<27)|(1<<26)|(1<<23)|(1<<21)|(1<<19)|(1<<17)|(1<<14)|(1<<5)|(1<<4)|(1<<3))
// tsrp_roambots_factions: "<slot>:<hostile>:<towns>" for each faction bot, a space between
#define RB_FACTIONS_LEN 1600
// THE PLACES OF A SIEGE: the most places of a side and the most gates in a town, how near a gate a bot stands that opens it, and RCBot's mark of a bot in a siege among its town bits
#define RB_SIEGE_SPOTS 32
#define RB_GATES 8
#define RB_GATE_REACH 160.0
#define RB_SIEGE_BIT (1 << RB_TOWNS)
#define RB_IN_ATTACK (1<<0)
// The lists of pairs for RCBot, "<slot>:<number>" with a space between
#define RB_PAIRS_LEN 1200

new const RB_DEFAULT_MODELS[] = "proletarian_healthy:m;proletarian:m;prole_fem:f;prole_bfem:f";
new const RB_DEFAULT_INS_MODELS[] = "proletarian_healthy:ins_prole_helm;proletarian:ins_proletarian;prole_fem:ins_prole_fem;prole_bfem:ins_prole_bfem";
new const RB_DEFAULT_INS_WEAPONS[] = "13:3,22:2";
// The factions' bots (FACTIONS, above): their faces while Apollo RP does not force the factions' models, and the Republic's weapons
// (the match mode's Assault for the MSR: the M4A1 and the Glock 20); the Insurrection's bots carry tsrp_roambots_insurgent_weapons.
new const RB_DEFAULT_MSR_MODELS[] = "RepuTengu:m;reputengu_dust:m;reputengu_soot:m;reputengu_mud:m;repuheavy_pack:m;RepuHeavyM:m;repuheavy_fem:f;repuheavy_fem_pack:f";
new const RB_DEFAULT_INSBOT_MODELS[] = "XCCPRurik:m;XCCPRurik_scuffed:m;XCCPsgts:m;XCCPsgts_helmet_off:m;XCCPSoldier-wartorn:m;ins_proletarian:m;ins_prole_helm:m;ins_prole_fem:f;ins_prole_bfem:f";
new const RB_DEFAULT_MSR_WEAPONS[] = "5:3,22:2";

// Apollo RP's sieges (include\ApolloRP_H9Siege.inc, which this plugin does not include: it is built before Apollo RP's includes are in place). Without
// ARP_Siege they are left unbound (native_filter) and never called: no town is ever in siege, and the Middle Sea Republic holds every town.
native ARP_H9_SiegeAny();
native ARP_H9_TownHolder(const town[]);
// The sides of the sieges and of the player-made factions (SIEGES, above): ARP_Siege's and the core's. One that is missing: no siege has sides (g_no_sides).
native ARP_H9_SiegeOn(const town[]);
native ARP_H9_SiegeAttacker(const town[]);
native ARP_H9_FactionOf(id);
native ARP_H9_FactionSet(id, num, rights);
native ARP_H9_FactionRank(id, const rank[], pay);
native ARP_H9_FactionTitle(num, title[], len);
native ARP_H9_Relation(a, b);
// Where a bot that follows may not be put (FOLLOW): the core's doors and letters (g_no_props without them) and ARP_H9Ships' rights (g_no_ships)
native ARP_PropertyMatch(targetname[] = "", entid = 0, internalname[] = "");
native ARP_PropertyGetLocked(property);
native ARP_PropertyGetAccess(property);
native ARP_GetUserAccess(id);
native ARP_H9_PropertyKey(property, id);
native ARP_ShipRight(id, ship);

// A player-made faction's side is this and its number (ApolloRP_H9Teams.inc: ARP_H9_SIDE_BASE); two sides that are friends (H9_REL_FRIENDS)
#define RB_SIDE_BASE 100
#define RB_REL_FRIENDS 1
// RCBot's numbers of the sides: 1 to 3 the teams, RB_SIDE_FIRST and up the player-made factions that are in the game, as many as a cell has bits for; RB_SIDE_NOBODY is
// nobody's enemy. 4, the team those share, is who RCBot has not been told of yet: no bot is hostile to it.
#define RB_SIDE_FIRST 5
#define RB_SIDE_FACS 26
#define RB_SIDE_NOBODY 31
// What the plaque calls a bot that fights for a player-made faction, before the faction's title
#define RB_SIEGE_RANK "Soldier"

// A model's gender, and the name list it draws from (NAMES MATCH FACES).
#define RB_NEUTRAL 0
#define RB_FEMALE  1
#define RB_MALE    2
#define RB_GENDERS 3

// Citizens' names when their cvars are empty: ordinary people of an ordinary city, by gender.
new const RB_NAMES_F[][] =
{
	"Ada Varga", "Ilse Brandt", "Nadia Petrov", "Mira Castell", "Eva Sorensen", "Hana Okafor",
	"Rosa Albescu", "Yara Haddad", "Lena Vogt", "Clara Juarez", "Sofia Rinaldi", "Ines Moreau",
	"Talia Mercer", "Noor Rahman", "Irina Sokol", "Greta Falk", "Zofia Krol", "Amara Nwosu",
	"Vera Lasko", "Selma Aydin", "Dana Kovac", "Maren Quist", "Petra Hollis", "Alma Ruiz",
	"Agnes Moller", "Beatrix Lam", "Celine Doucet", "Dora Halvorsen", "Elif Demir", "Frida Nyberg",
	"Gemma Riordan", "Helga Strom", "Iva Maric", "Julia Brandao", "Katya Morozova", "Lucia Ferrante",
	"Magda Wojcik", "Nina Albrecht", "Olga Sandor", "Paula Ibarra"
};
new const RB_NAMES_M[][] =
{
	"Marek Holm", "Tomas Reyes", "Oskar Lind", "Jonah Weller", "Luka Novak", "Pavel Dvorak",
	"Felix Marlowe", "Bruno Keller", "Dmitri Orlov", "Anton Weiss", "Viktor Hale", "Karl Brenner",
	"Emil Strand", "Gustav Lorne", "Mateo Cruz", "Samuel Ottley", "Henrik Dahl", "Leon Fischer",
	"Otto Graves", "Ruben Vidal", "Igor Ventris", "Jules Arden", "Nico Barros", "Stefan Moll",
	"Aldo Ferri", "Boris Kral", "Cyril Vance", "Dario Conti", "Erik Halden", "Farid Nasser",
	"Gregor Pahl", "Hugo Lessard", "Ivan Petric", "Jakob Renner", "Kasimir Baran", "Lorenzo Bassi",
	"Milan Horak", "Nils Ekberg", "Omar Saleh", "Piotr Zielinski"
};
new const RB_NAMES_N[][] =
{
	"Alex Moreno", "Sam Okoro", "Robin Hale", "Jordan Price", "Casey Lund", "Riley Shaw",
	"Morgan Vale", "Quinn Adler", "Avery Stone", "Jesse Marin", "Kai Brandt", "Noel Ferris",
	"Sasha Lemaire", "Toni Marsh", "Rene Castor", "Charlie Webb"
};

new g_maxplayers;
new g_mapname[64];
new bool:g_rp_map;

new g_cv_on, g_cv_count, g_cv_reserve, g_cv_weapons, g_cv_models, g_cv_names, g_cv_speed,
	g_cv_pause, g_cv_god, g_cv_debug, g_cv_active;
new g_cv_names_g[RB_GENDERS];   // the name list cvar of each gender (g_cv_names is the neutral one)
new g_cv_tsm_enabled;
// The factions' bots (FACTIONS, PATROL, above): their cvars, the two this plugin sets for RCBot, what tsrp_roambots_factions was last set to,
// whether ARP_Siege's natives are missing, the faces of each faction's list (index 0 the Republic's, 1 the Insurrection's) as last parsed,
// and whether this life of a faction's bot has been armed.
new g_cv_by_towns; // tsrp_roambots_by_towns: a faction that holds no town while the other holds one has no bots out (BY TOWNS)
new g_cv_msr_count, g_cv_ins_count, g_cv_msr_models, g_cv_insbot_models, g_cv_msr_weapons, g_cv_patrol, g_cv_factions, g_cv_town_boxes;
new g_factions_now[RB_FACTIONS_LEN];

// SIEGES: the two sides of each town in siege (0 for a town that is in none); what each citizen is dealt, town * 2 + 1 for the attacker and + 2 for the
// holder, 0 for nothing, and the side that is; the player-made faction the core and the game library have it in. Slot 0 is the bot about to be asked for.
new bool:g_no_sides;
new g_cv_sides, g_sides_now[RB_PAIRS_LEN];
new g_siege_att[RB_TOWNS], g_siege_def[RB_TOWNS], g_sieges;
new g_siege_place[RB_SLOTS], g_siege_side[RB_SLOTS], g_fac_told[RB_SLOTS];
new g_side_fac[RB_SIDE_FACS];
// THE PLACES OF A SIEGE. Of each town: its front and its gates; of each side of it (town * 2, and 1 more for the holder's) its places
new bool:g_front_on[RB_TOWNS], Float:g_front_min[RB_TOWNS][3], Float:g_front_max[RB_TOWNS][3], g_gate[RB_TOWNS * RB_GATES][RB_NAME_LEN + 1], g_gates[RB_TOWNS];
new Float:g_siege_spot[RB_TOWNS * 2 * RB_SIEGE_SPOTS][3], Float:g_siege_yaw[RB_TOWNS * 2 * RB_SIEGE_SPOTS], g_siege_spots[RB_TOWNS * 2];
// of each bot: its town in siege (+ 1), whether it was put in one, when it fired last
new g_siege_town[RB_SLOTS], bool:g_siege_in[RB_SLOTS], Float:g_fired_at[RB_SLOTS];
new bool:g_siege_quiet;		// the siege itself ended the insurgency: nobody sees them stand down
new bool:g_hidden_only;		// spot_clear takes only a spot no player sees
new g_boxes_now[RB_TOWNS * 72];
new g_n_siege_put, g_n_siege_wpt, g_n_siege_none, g_n_siege_moved, g_n_siege_home, g_n_gates;
new bool:g_no_siege;
new g_fmodels[2][RB_MODELS_MAX][RB_NAME_LEN];
new g_fmodel_gender[2][RB_MODELS_MAX];
new g_fmodel_count[2];
new g_fmodels_from[2][RB_LIST_LEN];
new bool:g_fmodels_parsed[2];
new bool:g_armed[RB_SLOTS];
// What an armed bot was given (arm_with) and how its ammunition is kept (A BOT'S AMMUNITION): its guns, the first one its primary, and each
// one's spare rounds at the start; when it last was made to reload, was looked at and was refilled; empty reads of the gun in hand in a row,
// and the guns changed since the last refill.
new g_gun[RB_SLOTS][RB_INS_WEAPONS], g_gun_mags[RB_SLOTS][RB_INS_WEAPONS], g_gun_spare[RB_SLOTS][RB_INS_WEAPONS], g_guns[RB_SLOTS];
new Float:g_reload_at[RB_SLOTS], Float:g_dry_at[RB_SLOTS], Float:g_refill_at[RB_SLOTS];
new g_dry_gun[RB_SLOTS], g_dry_reads[RB_SLOTS], g_dry_changes[RB_SLOTS];
new g_cv_reload, g_cv_resupply;
// A bot joins finished (JOINING FINISHED): the three cvars RCBot takes its name, face and team from, the name of the bot asked for last and
// whether it is still to come (its kind, face and gender wait in slot 0 of g_faction, g_model_pick and g_gender), whether a bot still wears the
// face it joined with, the faces loaded with the map, and the factions' names (tsrp_roambots_msr_name, _ins_name).
new g_cv_next_name, g_cv_next_face, g_cv_next_team, g_cv_msr_name, g_cv_ins_name;
new g_next_name[RB_NAME_LEN];
new bool:g_next_wait;
new bool:g_fresh[RB_SLOTS];
new Trie:g_loaded;
new g_n_finished;
// One bot and one player (SET ON A PLAYER, STOP AND SEARCH): the player a bot is set on, what a bot of the Republic does with which player, since
// when, where he stood, the weapon it is after, its health then, whether it cuffed him; by player, which bot has him and when he may be stopped
// or have his weapon taken again; when a bot was last hurt; the two lists RCBot reads, and whether ARP_H9Wanted runs.
#define RB_LAW_NONE 0
#define RB_LAW_HALT 1
#define RB_LAW_GO 2
#define RB_LAW_CUFF 3
new g_cv_shoves, Float:g_pushed_at[RB_SLOTS], g_pushed_by[RB_SLOTS]; // tsrp_roambots_shoves: who pushed it last, and when
new g_cv_targets, g_cv_follow, g_cv_walkup, g_cv_shove, g_cv_halt, g_cv_halt_range, g_cv_halt_time, g_cv_halt_again, g_cv_seize, g_cv_seize_range;
new g_target[RB_SLOTS];
new bool:g_for_shove[RB_SLOTS]; // ... because he shoved it, and had not hurt it before (tsrp_roambots_fights)
new bool:g_by_wanted[RB_SLOTS];   // set on its target by WANTED ON SIGHT: let off him when he is wanted no more
new g_cv_wanted;
new g_target_side[RB_SLOTS];		// the side of the player a bot is set on, a disguise aside, at the last look
new g_law[RB_SLOTS], g_law_with[RB_SLOTS], g_law_gun[RB_SLOTS];
new Float:g_law_since[RB_SLOTS], Float:g_law_at[RB_SLOTS][3], Float:g_law_health[RB_SLOTS];
new bool:g_law_cuffed[RB_SLOTS], bool:g_law_took[RB_SLOTS];
new g_law_by[RB_SLOTS], Float:g_halt_ready[RB_SLOTS], Float:g_seize_ready[RB_SLOTS];
new Float:g_hurt_at[RB_SLOTS];
// HUNTERS: the player a bot hunts and when it saw him last (or was put near him); for each player and faction (0 the Republic, 1 the
// Insurrection) whether he is hunted, has been told, and when the next hunters may come; the hunters wanted of each kind of bot
new g_hunts[RB_SLOTS], Float:g_hunt_seen[RB_SLOTS];
new Float:g_body_since[RB_SLOTS]; // since when a dead bot is waited for (body_to_come)
new bool:g_hunt_on[RB_SLOTS][2], bool:g_hunt_told[RB_SLOTS][2], Float:g_hunt_next[RB_SLOTS][2];
// the hunters of the wave that are still to come for each player and faction; -1: no wave now, the next one comes at g_hunt_next
new g_hunt_wave[RB_SLOTS][2];
// whether the wave now has msscript's soldiers in it (ARP_H9Guards, arp_h9_hunters_kind)
new bool:g_hunt_ms[RB_SLOTS][2];
// when a bot of the wave last came (or the wave began), its bots killed, and when the log last said that none could come
new Float:g_hunt_came[RB_SLOTS][2], g_hunt_dead[RB_SLOTS][2], Float:g_hunt_logged[RB_SLOTS];
new g_hunt_want[RB_KINDS], bool:g_hunt_any;
// FOLLOW: the player a bot goes with and when it saw him last, and what RCBot has been told
new g_follow[RB_SLOTS], g_follow_now[RB_PAIRS_LEN];
new g_n_follows, g_n_follow_put, g_n_follow_kept;
// when it was first seen out of formation, when it may be put beside him again, until when it is pushed away from him and where to, its team field before (an adventure map)
new Float:g_follow_lag[RB_SLOTS], Float:g_follow_next[RB_SLOTS], Float:g_push_until[RB_SLOTS], Float:g_push_dir[RB_SLOTS][2], g_follow_was[RB_SLOTS];
new Float:g_unstick_next[RB_SLOTS];
// where a player was asked about last (follow_kept_out), when, and the answer
new Float:g_kept_at[RB_SLOTS][3], Float:g_kept_when[RB_SLOTS], g_kept_why[RB_SLOTS];
new bool:g_adv_map, bool:g_no_props, bool:g_no_ships, g_fw_door = -1;
new Float:g_cell_at[RB_CELLS][3], g_cells;
new g_n_hunts, g_n_hunters, g_n_hunt_placed, g_n_hunt_no_place, g_n_hunt_killed;
new g_targets_now[RB_PAIRS_LEN], g_walkup_now[RB_PAIRS_LEN];
new bool:g_law_runs;
new g_n_targets, g_n_halts, g_n_searched, g_n_refused, g_n_seizes, g_n_seized;
// The towns (siege.ini's [town] sections, in its order): key, zone name, and the box of that zone in zones.ini. RCBot's waypoints that lie
// in a town and that a bot may be placed at, grouped by town as the spots are by district.
new g_town_count;
new g_way_count;
new g_town_key[RB_TOWNS][RB_TOWN_KEY];
new g_town_zone[RB_TOWNS][RB_ZONE_NAME];
new bool:g_town_boxed[RB_TOWNS];
new Float:g_town_min[RB_TOWNS][3];
new Float:g_town_max[RB_TOWNS][3];
new Float:g_wpt[RB_WPTS_MAX][3];
new g_wpt_town[RB_WPTS_MAX];
new g_wpt_count;
new g_wpt_by_town[RB_WPTS_MAX];
new g_wpt_first[RB_TOWNS];
new g_wpt_in[RB_TOWNS];
// The paths backwards: those that lead to waypoint s come from g_way[g_way_first[s]] to g_way[g_way_first[s + 1] - 1]; g_way_len is hunt_ways' answer
new g_way_first[RB_WPTS_MAX + 1], g_way[RB_WAYS_MAX];
new Float:g_way_len[RB_WPTS_MAX];
new g_n_fplaced, g_n_fplace_failed, g_n_farmed;
new g_cv_defend, g_cv_talk, g_cv_talk_range, g_cv_insurgency, g_cv_ins_models, g_cv_ins_weapons,
	g_cv_ins_team, g_cv_admin_flag, g_cv_commands, g_cv_use, g_cv_use_cooldown, g_cv_defend_time,
	g_cv_ins_drop, g_cv_pace, g_cv_join_pace;
// A bot waiting its turn to be taken on as a citizen (tsrp_roambots_join_pace, task_join).
new bool:g_join_wait[RB_SLOTS];
// The game time of the last name, face or team change this plugin made: one a frame (change_taken).
new Float:g_change_at = -1.0;
// Apollo RP's forced models (model_now): arp_h9_forcemodel and its three lists, each list as last parsed.
#define RB_FORCE_TEAMS 3
#define RB_FORCE_MODELS 64
#define RB_FORCE_LEN 1024
new g_cv_force;
new g_cv_force_list[RB_FORCE_TEAMS + 1];
new g_force_from[RB_FORCE_TEAMS + 1][RB_FORCE_LEN];
new g_force_models[RB_FORCE_TEAMS + 1][RB_FORCE_MODELS][RB_NAME_LEN];
new g_force_count[RB_FORCE_TEAMS + 1];

// Hostility (HOSTILITY ENDS WITH THE LIFE, above): when a player last hurt a citizen in this life of
// both (0.0: he has not), a citizen's health at its last frame (0.0: not alive), what is known of
// each real player (seen, alive, team, class), and tsrp_roambots_defend_time as it was before
// tsrp_rb_forgive_seconds took it over.
new Float:g_host_hurt[RB_SLOTS][RB_SLOTS];
new Float:g_c_health[RB_SLOTS];
new bool:g_p_seen[RB_SLOTS];
new bool:g_p_alive[RB_SLOTS];
new g_p_team[RB_SLOTS];
new g_p_class[RB_SLOTS];
new bool:g_replace_due[RB_SLOTS];
new bool:g_df_set;
new Float:g_df_saved;
new g_cv_forgive, g_cv_forget_cmd;
new g_n_host_set, g_n_host_ended, g_n_forget_cmds, g_n_replaced;

new bool:g_active;
new Float:g_next_join;
new bool:g_said_standdown;

// Citizens, by slot: g_citizen is a bot this plugin runs, g_faction which kind of bot it is (FACTIONS, above).
new bool:g_citizen[RB_SLOTS];
new g_faction[RB_SLOTS];

// Team play: arp_teamplay_on (Apollo RP's), TS's list of teams as its TeamNames message gave it, the team TS reports for each player (TeamInfo: its name, and its place in the
// list, 1 to 3, 0 none yet), when a move for a bot may be asked again and how many did not take, and whether this plugin wrote the bot's team field (it is taken back when
// team play ends or the bot goes).
new g_cv_teams_on;
new g_msg_teamnames;
new g_team_count;
new g_team_names[RB_TEAMS][RB_TEAM_NAME_LEN];
new g_ts_name[RB_SLOTS][RB_TEAM_NAME_LEN];
new g_ts_team[RB_SLOTS];
new Float:g_team_try_at[RB_SLOTS];
new g_team_tries[RB_SLOTS];
new bool:g_team_wrote[RB_SLOTS];
new g_n_team_moved, g_n_team_failed;
new bool:g_was_alive[RB_SLOTS];
new Float:g_place_at[RB_SLOTS];
new bool:g_godded[RB_SLOTS];
new g_model_pick[RB_SLOTS][RB_NAME_LEN];
new g_gender[RB_SLOTS];         // the gender of the citizen's face and name
new Float:g_life_health[RB_SLOTS]; // its health when placed in this life: below it, it is hurt

// Talking (TALKING, above): with whom (0: nobody), until when, when it next murmurs, its health
// when the talk began, and when it may stop to talk again.
new g_talk_with[RB_SLOTS];
new Float:g_talk_until[RB_SLOTS];
new Float:g_talk_next_say[RB_SLOTS];
new Float:g_talk_health[RB_SLOTS];
new Float:g_talk_ready[RB_SLOTS];

// A word to a player (A WORD TO A PLAYER, above): the player a citizen faces (0: none), until when,
// its health when it turned to him, and when that citizen, or that player, may have the next.
new g_heed_with[RB_SLOTS];
new Float:g_heed_until[RB_SLOTS];
new Float:g_heed_health[RB_SLOTS];
new Float:g_heed_ready[RB_SLOTS];
new Float:g_heed_player_ready[RB_SLOTS];
new bool:g_use_down[RB_SLOTS];   // +use held at the last frame, so only a press counts

// The murmurs installed, precached on a roleplay map.
new g_murmur[RB_MURMURS][RB_MURMUR_LEN];
new g_murmur_count;

// The insurgency: whether this life of a citizen is dressed and armed as an insurgent, whether
// .civilians has put it down (its death not seen yet), the player model of the gun in its hands
// at its last frame alive, and the insurgent faces, parsed from their cvar when it changes.
new bool:g_insurgent[RB_SLOTS];
new bool:g_dismissed[RB_SLOTS];
new g_held[RB_SLOTS][RB_MODEL_LEN];
new g_ins_from[RB_INS_MAX][RB_NAME_LEN];
new g_ins_to[RB_INS_MAX][RB_NAME_LEN];
new g_ins_count;
new g_ins_models_from[RB_LIST_LEN];
new bool:g_ins_parsed;

// The models and names in use, parsed from their cvars when those change.
new g_models[RB_MODELS_MAX][RB_NAME_LEN];
new g_model_gender[RB_MODELS_MAX];
new g_model_count;
new g_models_from[RB_LIST_LEN];
new g_names[RB_GENDERS][RB_NAMES_MAX][RB_NAME_LEN];
new g_name_count[RB_GENDERS];
new g_names_from[RB_GENDERS][RB_LIST_LEN];
new bool:g_name_used[RB_GENDERS][RB_NAMES_MAX];   // given on this map already

// The map's spots, grouped by district: g_by_district holds spot numbers, district d's run of
// them starts at g_district_first[d] and is g_district_spots[d] long.
new Float:g_spot[RB_SPOTS_MAX][3];
new g_spot_district[RB_SPOTS_MAX];
new g_spot_count;
new g_district[RB_DISTRICTS_MAX][RB_NAME_LEN];
new g_district_count;
new g_by_district[RB_SPOTS_MAX];
new g_district_first[RB_DISTRICTS_MAX];
new g_district_spots[RB_DISTRICTS_MAX];
// SPREAD: each district's town, the towns' names, and when the next look at them is due; FOOTING: the seconds each bot has stood in deep water
new g_district_town[RB_DISTRICTS_MAX];
new g_spread_town[RB_DISTRICTS_MAX][RB_NAME_LEN];
new g_spread_towns;
new Float:g_spread_next;
new g_wet_for[RB_SLOTS];
new g_n_dried, g_n_spread;

// Counters, for amx_roambots: what has run and how often.
new g_n_ticks, g_n_postthink, g_n_joins_asked, g_n_adopted, g_n_sent_away, g_n_spawns,
	g_n_placed, g_n_place_failed, g_n_touch_refused, g_n_dropped, g_n_swept, g_n_model_writes,
	g_n_unstick_asked, g_n_unstick_seen, g_n_unstuck, g_n_talks, g_n_murmurs, g_n_armed, g_n_disarmed,
	g_n_heeds, g_n_left_slowed;

/*
 * A roleplay map by its name: rp_ or tsrp_ at the start, or _rp_ or _tsrp_ anywhere in it.
 *
 * THE TWIN of ts_matchmode.sma's roleplay_map() (search "bool:roleplay_map" there), which turns
 * the match mode off on the same maps. Keep the two the same: a map one calls roleplay and the
 * other does not would have both or neither running.
 */
bool:roleplay_map(const name[])
{
	return equali(name, "rp_", 3) || equali(name, "tsrp_", 5) || containi(name, "_rp_") != -1 || containi(name, "_tsrp_") != -1;
}

/*
 * The murmurs two talking citizens make, on a roleplay map only. Each is precached only when it is
 * installed (sound\h9\murmur\murmurN.wav), so a missing one is left out rather than sent to every
 * client to fail on; with none, citizens still stop and face each other, silently.
 */
public plugin_precache()
{
	h9vgui_precache(); // the hunt and law notices (rb_banner)
	new map[64];
	get_mapname(map, charsmax(map));
	if (!roleplay_map(map))
	{
		return;
	}
	new path[64];
	g_murmur_count = 0;
	for (new i = 1; i <= RB_MURMURS; i++)
	{
		formatex(path, charsmax(path), "sound/h9/murmur/murmur%d.wav", i);
		if (!file_exists(path))
		{
			continue;
		}
		formatex(g_murmur[g_murmur_count], charsmax(g_murmur[]), "h9/murmur/murmur%d.wav", i);
		precache_sound(g_murmur[g_murmur_count]);
		g_murmur_count++;
	}
	precache_faces(map);
}

/*
 * The citizens', the insurgents' and the factions' faces, loaded with the map. A player model that is not is read from the disk by
 * every player's game, skin and all, in the frame a bot who wears it is first seen: a freeze for each face as the bots join, and
 * again when an insurgency or a patrol changes theirs. The configs are read as files, since their cvars are not set yet; the built-in
 * lists are used where no file has the line. A list the map changes later still works, as it did.
 */
precache_faces(const map[])
{
	new const cvars[][] = { "tsrp_roambots_models", "tsrp_roambots_insurgent_models", "tsrp_roambots_msr_models", "tsrp_roambots_ins_models" };
	new list[RB_LIST_LEN], dir[64], path[128];
	get_configsdir(dir, charsmax(dir));
	for (new i = 0; i < sizeof(cvars); i++)
	{
		switch (i)
		{
			case 0: copy(list, charsmax(list), RB_DEFAULT_MODELS);
			case 1: copy(list, charsmax(list), RB_DEFAULT_INS_MODELS);
			case 2: copy(list, charsmax(list), RB_DEFAULT_MSR_MODELS);
			case 3: copy(list, charsmax(list), RB_DEFAULT_INSBOT_MODELS);
		}
		formatex(path, charsmax(path), "%s/tsrp_roambots.cfg", dir);
		list_of(path, cvars[i], list, charsmax(list));
		formatex(path, charsmax(path), "mapconfigs/%s.cfg", map);
		list_of(path, cvars[i], list, charsmax(list));

		// "face:f", "face:m", or "face:the face he wears as an insurgent"
		new piece[RB_NAME_LEN * 2], face[RB_NAME_LEN], other[RB_NAME_LEN], rest[RB_LIST_LEN];
		while (list[0])
		{
			strtok(list, piece, charsmax(piece), rest, charsmax(rest), ';', 1);
			copy(list, charsmax(list), rest);
			strtok(piece, face, charsmax(face), other, charsmax(other), ':', 1);
			precache_face(face);
			precache_face(other);
		}
	}
}

/// The value a config file gives a cvar, if it has a line for it.
list_of(const file[], const cvar[], value[], len)
{
	new f = fopen(file, "rt");
	if (!f)
	{
		return;
	}
	new line[RB_LIST_LEN + 64], name[48], arg[RB_LIST_LEN];
	while (fgets(f, line, charsmax(line)))
	{
		trim(line);
		if (parse(line, name, charsmax(name), arg, charsmax(arg)) > 1 && equali(name, cvar))
		{
			copy(value, len, arg);
		}
	}
	fclose(f);
}

/// A player model, if it is installed. TS builds the path in 64 bytes of its own.
precache_face(const name[])
{
	new path[96];
	if (strlen(name) < 2 || formatex(path, charsmax(path), "models/player/%s/%s.mdl", name, name) > 63 || !file_exists(path))
	{
		return;
	}
	precache_model(path);
	if (!g_loaded)
	{
		g_loaded = TrieCreate();
	}
	new low[RB_NAME_LEN];
	copy(low, charsmax(low), name);
	strtolower(low);
	TrieSetCell(g_loaded, low, 1);
}

/// Whether a face was loaded with the map (precache_faces).
bool:face_loaded(const name[])
{
	if (!g_loaded)
	{
		return false;
	}
	new low[RB_NAME_LEN];
	copy(low, charsmax(low), name);
	strtolower(low);
	return TrieKeyExists(g_loaded, low);
}

public plugin_init()
{
	register_plugin(PLUGIN, VERSION, AUTHOR);
	h9vgui_init("rb");

	g_maxplayers = get_maxplayers();
	if (g_maxplayers > RB_SLOTS - 1)
	{
		g_maxplayers = RB_SLOTS - 1;
	}
	get_mapname(g_mapname, charsmax(g_mapname));
	g_rp_map = roleplay_map(g_mapname);
	g_adv_map = !g_rp_map && equali(g_mapname, "adv_", 4);

	// Registered on every map, so a mapconfig line naming one is never an unknown command.
	g_cv_on      = register_cvar("tsrp_roambots",         "0");
	g_cv_count   = register_cvar("tsrp_roambots_count",   "12");
	g_cv_reserve = register_cvar("tsrp_roambots_reserve", "2");
	g_cv_weapons = register_cvar("tsrp_roambots_weapons", "0");
	g_cv_models  = register_cvar("tsrp_roambots_models",  RB_DEFAULT_MODELS);
	g_cv_names   = register_cvar("tsrp_roambots_names",   "");
	g_cv_names_g[RB_NEUTRAL] = g_cv_names;
	g_cv_names_g[RB_FEMALE] = register_cvar("tsrp_roambots_names_f", "");
	g_cv_names_g[RB_MALE]   = register_cvar("tsrp_roambots_names_m", "");
	g_cv_speed   = register_cvar("tsrp_roambots_speed",   "120");
	g_cv_pause   = register_cvar("tsrp_roambots_pause",   "40");
	g_cv_god     = register_cvar("tsrp_roambots_god",     "0");
	g_cv_debug   = register_cvar("tsrp_roambots_debug",   "0");
	g_cv_defend      = register_cvar("tsrp_roambots_defend",      "1");
	g_cv_defend_time = register_cvar("tsrp_roambots_defend_time", "30");
	g_cv_talk        = register_cvar("tsrp_roambots_talk",        "40");
	g_cv_talk_range  = register_cvar("tsrp_roambots_talk_range",  "150");
	g_cv_insurgency  = register_cvar("tsrp_roambots_insurgency",  "0");
	g_cv_ins_models  = register_cvar("tsrp_roambots_insurgent_models",  RB_DEFAULT_INS_MODELS);
	g_cv_ins_weapons = register_cvar("tsrp_roambots_insurgent_weapons", RB_DEFAULT_INS_WEAPONS);
	g_cv_ins_team    = register_cvar("tsrp_roambots_insurgent_team",    "0");
	g_cv_ins_drop    = register_cvar("tsrp_roambots_insurgent_drop",    "1");
	g_cv_pace        = register_cvar("tsrp_roambots_pace",              RB_PACE_DEFAULT);
	g_cv_join_pace   = register_cvar("tsrp_roambots_join_pace",         RB_JOIN_PACE_DEFAULT);
	g_cv_admin_flag  = register_cvar("tsrp_roambots_admin_flag",  "h");
	g_cv_commands    = register_cvar("tsrp_roambots_commands",    "1");
	g_cv_use         = register_cvar("tsrp_roambots_use",         "1");
	g_cv_use_cooldown = register_cvar("tsrp_roambots_use_cooldown", "8");
	g_cv_forgive     = register_cvar("tsrp_rb_forgive_seconds",   "0");
	g_cv_forget_cmd  = register_cvar("tsrp_rb_forget_cmd",        "0");
	g_cv_msr_count    = register_cvar("tsrp_roambots_msr_count",   "0");
	g_cv_ins_count    = register_cvar("tsrp_roambots_ins_count",   "0");
	g_cv_by_towns     = register_cvar("tsrp_roambots_by_towns",    "1");
	g_cv_msr_models   = register_cvar("tsrp_roambots_msr_models",  RB_DEFAULT_MSR_MODELS);
	g_cv_insbot_models = register_cvar("tsrp_roambots_ins_models", RB_DEFAULT_INSBOT_MODELS);
	g_cv_msr_weapons  = register_cvar("tsrp_roambots_msr_weapons", RB_DEFAULT_MSR_WEAPONS);
	g_cv_reload       = register_cvar("tsrp_roambots_reload",      "5");
	g_cv_resupply     = register_cvar("tsrp_roambots_resupply",    "20");
	g_cv_patrol       = register_cvar("tsrp_roambots_patrol",      "1");
	g_cv_msr_name     = register_cvar("tsrp_roambots_msr_name",    "");
	g_cv_ins_name     = register_cvar("tsrp_roambots_ins_name",    "");
	g_cv_shove        = register_cvar("tsrp_roambots_shove",       "0");
	g_cv_shoves = register_cvar("tsrp_roambots_shoves", "2"); // shoves of the same player within a minute until it attacks him; 1: the first
	g_cv_halt         = register_cvar("tsrp_roambots_halt",        "0");
	g_cv_halt_range   = register_cvar("tsrp_roambots_halt_range",  "220");
	g_cv_halt_time    = register_cvar("tsrp_roambots_halt_time",   "5");
	g_cv_halt_again   = register_cvar("tsrp_roambots_halt_again",  "300");
	g_cv_seize        = register_cvar("tsrp_roambots_seize",       "0");
	g_cv_seize_range  = register_cvar("tsrp_roambots_seize_range", "700");
	g_cv_wanted       = register_cvar("tsrp_roambots_wanted",      "0");
	// Ours to set, RCBot's to read. FCVAR_SPONLY: no client changes it.
	g_cv_active  = register_cvar("tsrp_roambots_active",  "0", FCVAR_SPONLY);
	g_cv_factions   = register_cvar("tsrp_roambots_factions",   "", FCVAR_SPONLY);
	g_cv_sides      = register_cvar("tsrp_roambots_sides",      "", FCVAR_SPONLY);
	g_cv_town_boxes = register_cvar("tsrp_roambots_town_boxes", "", FCVAR_SPONLY);
	g_cv_next_name  = register_cvar("tsrp_roambots_next_name",  "", FCVAR_SPONLY);
	g_cv_next_face  = register_cvar("tsrp_roambots_next_face",  "", FCVAR_SPONLY);
	g_cv_next_team  = register_cvar("tsrp_roambots_next_team",  "", FCVAR_SPONLY);
	g_cv_targets    = register_cvar("tsrp_roambots_targets",    "", FCVAR_SPONLY);
	g_cv_follow     = register_cvar("tsrp_roambots_follow",     "", FCVAR_SPONLY);
	g_cv_walkup     = register_cvar("tsrp_roambots_walkup",     "", FCVAR_SPONLY);

	// They survive a map change; RCBot must not see them on a map that runs no citizens.
	set_pcvar_num(g_cv_active, 0);
	factions_clear();

	// Apollo RP's word that its team play runs (ARP_Core registers it in its precache; none on a server without Apollo RP).
	g_cv_teams_on = get_cvar_pointer("arp_teamplay_on");

	register_concmd("amx_roambots", "cmd_status", ADMIN_CFG, "- roaming citizens: what they are doing, and every counter");
	register_concmd("amx_roamhostile", "cmd_hostile", ADMIN_CFG, "- roaming citizens: which is hostile to which player");
	// RCBot's, for a citizen that has got nowhere (rcbot-patch CHANGE 8): GETTING STUCK, above.
	register_srvcmd("tsrp_roambots_unstick", "cmd_unstick");
	// Apollo RP's siege, or rcon: the insurgency on or off without an admin (INSURGENCY, above).
	register_srvcmd("tsrp_roambots_insurgency_set", "cmd_insurgency_set");

	if (g_adv_map)
	{
		// FOLLOW is all this plugin does on an adventure map
		register_forward(FM_ClientDisconnect, "fw_client_gone");
		register_clcmd("say", "hook_say");
		register_clcmd("say_team", "hook_say");
	}
	if (!g_rp_map)
	{
		return;
	}

	// Only on a roleplay map: what a citizen needs, every frame and every second, and the
	// admins' .insurgency and .civilians.
	register_forward(FM_PlayerPreThink, "fw_prethink");
	register_forward(FM_PlayerPostThink, "fw_postthink_post", 1);
	register_forward(FM_Touch, "fw_touch");
	register_forward(FM_ClientDisconnect, "fw_client_disconnect");
	new msg_team = get_user_msgid("TeamInfo");
	if (msg_team)
	{
		register_message(msg_team, "msg_teaminfo");
	}
	hook_teamnames();
	register_clcmd("say", "hook_say");
	register_clcmd("say_team", "hook_say");
	set_task(1.0, "task_tick", RB_TASK_TICK, "", 0, "b");
}

public plugin_cfg()
{
	if (!g_rp_map)
	{
		return;
	}

	// Every map starts from the defaults: a value one map's mapconfig set must not carry on to the
	// next roleplay map, which may not want citizens at all.
	set_pcvar_num(g_cv_on, 0);
	set_pcvar_num(g_cv_count, 12);
	set_pcvar_num(g_cv_reserve, 2);
	set_pcvar_num(g_cv_weapons, 0);
	set_pcvar_string(g_cv_models, RB_DEFAULT_MODELS);
	set_pcvar_string(g_cv_names, "");
	set_pcvar_string(g_cv_names_g[RB_FEMALE], "");
	set_pcvar_string(g_cv_names_g[RB_MALE], "");
	set_pcvar_num(g_cv_speed, 120);
	set_pcvar_num(g_cv_pause, 40);
	set_pcvar_num(g_cv_god, 0);
	set_pcvar_num(g_cv_defend, 1);
	set_pcvar_num(g_cv_defend_time, 30);
	set_pcvar_num(g_cv_talk, 40);
	set_pcvar_num(g_cv_talk_range, 150);
	set_pcvar_num(g_cv_insurgency, 0);
	set_pcvar_string(g_cv_ins_models, RB_DEFAULT_INS_MODELS);
	set_pcvar_string(g_cv_ins_weapons, RB_DEFAULT_INS_WEAPONS);
	set_pcvar_num(g_cv_ins_team, 0);
	set_pcvar_num(g_cv_ins_drop, 1);
	set_pcvar_string(g_cv_admin_flag, "h");
	set_pcvar_num(g_cv_commands, 1);
	set_pcvar_num(g_cv_use, 1);
	set_pcvar_num(g_cv_use_cooldown, 8);
	set_pcvar_num(g_cv_forgive, 0);
	set_pcvar_num(g_cv_forget_cmd, 0);
	set_pcvar_num(g_cv_msr_count, 0);
	set_pcvar_num(g_cv_ins_count, 0);
	set_pcvar_string(g_cv_msr_models, RB_DEFAULT_MSR_MODELS);
	set_pcvar_string(g_cv_insbot_models, RB_DEFAULT_INSBOT_MODELS);
	set_pcvar_string(g_cv_msr_weapons, RB_DEFAULT_MSR_WEAPONS);
	set_pcvar_num(g_cv_reload, 5);
	set_pcvar_num(g_cv_resupply, 20);
	set_pcvar_num(g_cv_patrol, 1);
	set_pcvar_string(g_cv_msr_name, "");
	set_pcvar_string(g_cv_ins_name, "");
	set_pcvar_num(g_cv_shove, 0);
	set_pcvar_num(g_cv_halt, 0);
	set_pcvar_num(g_cv_halt_range, 220);
	set_pcvar_num(g_cv_halt_time, 5);
	set_pcvar_num(g_cv_halt_again, 300);
	set_pcvar_num(g_cv_seize, 0);
	set_pcvar_num(g_cv_seize_range, 700);
	set_pcvar_num(g_cv_wanted, 0);
	g_df_set = false;
	hostile_reset();

	// The server's own defaults, if it has any.
	new cfgdir[64], path[128];
	get_configsdir(cfgdir, charsmax(cfgdir));
	formatex(path, charsmax(path), "%s/tsrp_roambots.cfg", cfgdir);
	if (file_exists(path))
	{
		server_cmd("exec %s", path);
		server_exec();
	}

	// Then the map's own lines for these cvars, read here as well as run by the engine
	// (h9_autoconfig): the map's values are in force whichever comes first, and on a server
	// that does not run mapconfigs at all.
	formatex(path, charsmax(path), "mapconfigs/%s.cfg", g_mapname);
	apply_cfg_lines(path);

	g_cv_tsm_enabled = get_cvar_pointer("tsm_enabled");

	load_spots();
	load_towns();
	load_waypoints();
	load_siege_spots();

	log_amx("[ROAMBOTS] %s is a roleplay map: citizens %s by its config (tsrp_roambots %d), %d spots in %d districts, %d towns, %d waypoints in them.",
		g_mapname, get_pcvar_num(g_cv_on) ? "asked for" : "not asked for", get_pcvar_num(g_cv_on),
		g_spot_count, g_district_count, g_town_count, waypoints_in_towns());
}

public plugin_end()
{
	// The cvars outlive the map; nothing of ours does, and defend_time is put back.
	forgive_restore();
	set_pcvar_num(g_cv_active, 0);
	factions_clear();
}

/*
 * ARP_Siege's natives may be missing (no Apollo RP, or a server without its sieges): the plugin loads, never calls them, and takes the Middle Sea
 * Republic for the holder of every town, with no siege. Set here, not in plugin_init: AMXX links natives before any plugin_init runs.
 */
public plugin_natives()
{
	set_native_filter("native_filter");
}

public native_filter(const name[], index, trap)
{
	#pragma unused index
	if (equal(name, "ARP_ShipRight"))
	{
		g_no_ships = true;
		return PLUGIN_HANDLED;
	}
	if (equal(name, "ARP_Property", 12) || equal(name, "ARP_GetUserAccess") || equal(name, "ARP_H9_PropertyKey"))
	{
		g_no_props = true;
		return PLUGIN_HANDLED;
	}
	if (equal(name, "ARP_H9_", 7))
	{
		g_no_sides = true;
		if (equal(name, "ARP_H9_SiegeAny") || equal(name, "ARP_H9_TownHolder"))
		{
			g_no_siege = true;
		}
		return PLUGIN_HANDLED;
	}
	return trap ? PLUGIN_CONTINUE : PLUGIN_HANDLED;
}

/// Sets this plugin's cvars from the lines that name them in a config file (others are left alone).
apply_cfg_lines(const path[])
{
	new f = fopen(path, "rt", true);
	if (!f)
	{
		return;
	}
	new line[RB_LIST_LEN + 64], key[48], value[RB_LIST_LEN];
	while (!feof(f))
	{
		fgets(f, line, charsmax(line));
		trim(line);
		if (!line[0] || (line[0] == '/' && line[1] == '/'))
		{
			continue;
		}
		key[0] = 0;
		value[0] = 0;
		parse(line, key, charsmax(key), value, charsmax(value));
		if ((!equali(key, "tsrp_roambots", 13) && !equali(key, "tsrp_rb_", 8)) || equali(key, "tsrp_roambots_active")
			|| equali(key, "tsrp_roambots_factions") || equali(key, "tsrp_roambots_town_boxes") || equali(key, "tsrp_roambots_next_", 19)
			|| equali(key, "tsrp_roambots_targets") || equali(key, "tsrp_roambots_walkup"))
		{
			continue;
		}
		new pcv = get_cvar_pointer(key);
		if (pcv)
		{
			set_pcvar_string(pcv, value);
		}
	}
	fclose(f);
}

/*
 * The map's spots: configs/tsrp_roamspots_<map>.cfg, one per line,
 *     roamspot <district> <x> <y> <z>
 * where x y z is a player's origin standing there (the feet 36 under it). The generator writes it
 * with the map's waypoints; lines starting // are notes.
 */
load_spots()
{
	g_spot_count = 0;
	g_district_count = 0;
	g_spread_towns = 0;

	new cfgdir[64], path[160];
	get_configsdir(cfgdir, charsmax(cfgdir));
	formatex(path, charsmax(path), "%s/tsrp_roamspots_%s.cfg", cfgdir, g_mapname);
	new f = fopen(path, "rt");
	if (!f)
	{
		log_amx("[ROAMBOTS] no %s: citizens appear at TS's own spawn points.", path);
		return;
	}

	new line[160], word[16], name[RB_NAME_LEN], sx[16], sy[16], sz[16];
	while (!feof(f) && g_spot_count < RB_SPOTS_MAX)
	{
		fgets(f, line, charsmax(line));
		trim(line);
		if (!line[0] || line[0] == '/')
		{
			continue;
		}
		word[0] = 0;
		name[0] = 0;
		sx[0] = 0;
		sy[0] = 0;
		sz[0] = 0;
		parse(line, word, charsmax(word), name, charsmax(name), sx, charsmax(sx), sy, charsmax(sy), sz, charsmax(sz));
		if (!equali(word, "roamspot") || !name[0] || !sz[0])
		{
			continue;
		}
		new d = district_number(name);
		if (d < 0)
		{
			continue;
		}
		g_spot[g_spot_count][0] = str_to_float(sx);
		g_spot[g_spot_count][1] = str_to_float(sy);
		g_spot[g_spot_count][2] = str_to_float(sz);
		g_spot_district[g_spot_count] = d;
		g_spot_count++;
	}
	fclose(f);

	// Grouped by district, for a random spot in a chosen one.
	new at = 0;
	for (new d = 0; d < g_district_count; d++)
	{
		g_district_first[d] = at;
		g_district_spots[d] = 0;
		for (new s = 0; s < g_spot_count; s++)
		{
			if (g_spot_district[s] == d)
			{
				g_by_district[at++] = s;
				g_district_spots[d]++;
			}
		}
	}
}

/// A district's number, added when it is new; -1 when the table is full.
district_number(const name[])
{
	for (new d = 0; d < g_district_count; d++)
	{
		if (equali(g_district[d], name))
		{
			return d;
		}
	}
	if (g_district_count >= RB_DISTRICTS_MAX)
	{
		return -1;
	}
	copy(g_district[g_district_count], charsmax(g_district[]), name);
	g_district_town[g_district_count] = spread_town_number(name);
	return g_district_count++;
}

/// SPREAD: the number of a district's town, its name before the last _<number> ("al_3": al), else the whole name; added when it is new.
spread_town_number(const district[])
{
	new name[RB_NAME_LEN], cut = -1;
	copy(name, charsmax(name), district);
	for (new i = 0; name[i]; i++)
	{
		if (name[i] == '_')
		{
			cut = i;
		}
	}
	if (cut > 0 && name[cut + 1])
	{
		new bool:digits = true;
		for (new i = cut + 1; name[i]; i++)
		{
			if (name[i] < '0' || name[i] > '9')
			{
				digits = false;
			}
		}
		if (digits)
		{
			name[cut] = 0;
		}
	}
	for (new t = 0; t < g_spread_towns; t++)
	{
		if (equali(g_spread_town[t], name))
		{
			return t;
		}
	}
	if (g_spread_towns >= RB_DISTRICTS_MAX)
	{
		return 0;
	}
	copy(g_spread_town[g_spread_towns], RB_NAME_LEN - 1, name);
	return g_spread_towns++;
}

/// SPREAD: whether a town has a district with spots.
bool:spread_town_has_spots(t)
{
	for (new d = 0; d < g_district_count; d++)
	{
		if (g_district_town[d] == t && g_district_spots[d] > 0)
		{
			return true;
		}
	}
	return false;
}

bool:footing_on()
{
	return get_cvar_num("arp_h9_npc_footing") > 0;
}

bool:spread_on()
{
	return get_cvar_num("arp_h9_npc_spread") > 0 && g_spread_towns > 0;
}

/// FOOTING: a body standing there (a standing player's origin) would be in water, slime or lava over its knees.
bool:spot_wet(const Float:spot[3])
{
	new Float:knee[3];
	knee[0] = spot[0];
	knee[1] = spot[1];
	knee[2] = spot[2] - 12.0;
	new contents = engfunc(EngFunc_PointContents, knee);
	return contents == CONTENTS_WATER || contents == CONTENTS_SLIME || contents == CONTENTS_LAVA;
}

/// Citizens wanted on this map now: asked for, and the match mode is not playing it.
bool:want_citizens()
{
	if (get_pcvar_num(g_cv_on) <= 0)
	{
		return false;
	}
	if (g_cv_tsm_enabled && get_pcvar_num(g_cv_tsm_enabled) > 0)
	{
		if (!g_said_standdown)
		{
			g_said_standdown = true;
			log_amx("[ROAMBOTS] tsm_enabled is 1 on %s: ts_matchmode plays its match here and runs its own bots, so no citizens.", g_mapname);
		}
		return false;
	}
	g_said_standdown = false;
	return true;
}

/*
 * Once a second, on a roleplay map only: start or stop, find the bots, keep the count, look
 * after each citizen.
 */
public task_tick()
{
	g_n_ticks++;
	hook_teamnames();

	new bool:want = want_citizens();
	if (want && !g_active && get_gametime() >= RB_WARMUP)
	{
		start_citizens();
	}
	else if (!want && g_active)
	{
		stop_citizens();
	}

	find_citizens();

	if (g_active)
	{
		refresh_lists();
		sieges_tick();
		keep_count();
		look_after();
		pair_talkers();
		forgive_sync();
		hostile_expire();
		replace_flush();
		factions_publish();
		siege_move();
		siege_gates();
		law_tick();
		hunt_tick();
		follow_tick();
		spread_tick();
	}
	else
	{
		// Stopped: they leave one a second, as they came.
		send_one_away(true);
	}
}

start_citizens()
{
	g_active = true;
	set_pcvar_num(g_cv_active, 1);

	/*
	 * RCBot's own fill off, both ways (rcbot_commands.txt: -1 disables auto-bot adding/removing).
	 * With min_bots 0, which ts_matchmode leaves on a map it does not play, RCBot kicks a bot every
	 * time a real player connects; with -1 this plugin alone adds and removes citizens.
	 */
	server_cmd("rcbot config min_bots -1");
	server_cmd("rcbot config max_bots -1");

	g_next_join = get_gametime();
	towns_publish();
	log_amx("[ROAMBOTS] citizens on: up to %d on %s, %d slots kept free, %s; up to %d of the Middle Sea Republic and %d of the Insurrection while team play runs.",
		get_pcvar_num(g_cv_count), g_mapname, reserve_slots(),
		get_pcvar_num(g_cv_weapons) ? "armed" : "unarmed", get_pcvar_num(g_cv_msr_count), get_pcvar_num(g_cv_ins_count));
}

stop_citizens()
{
	g_active = false;
	set_pcvar_num(g_cv_active, 0);
	remove_task(RB_TASK_PACE);
	forgive_restore();
	hostile_reset();

	for (new id = 1; id <= g_maxplayers; id++)
	{
		if (g_talk_with[id])
		{
			end_talk(id);
		}
		if (g_heed_with[id])
		{
			end_heed(id);
		}
		law_end(id);
		g_target[id] = 0;
		follow_free(id);
	}

	factions_clear();

	// Back to the quota ts_matchmode gives a map it does not play.
	server_cmd("rcbot config min_bots 0");
	server_cmd("rcbot config max_bots 0");

	log_amx("[ROAMBOTS] citizens off on %s: they leave one a second.", g_mapname);
}

reserve_slots()
{
	new r = get_pcvar_num(g_cv_reserve);
	return r < 1 ? 1 : r;
}

/*
 * Who is a citizen. RCBot makes its bots past Metamod, so no connect forward tells us of one:
 * the slots are read every second instead. While citizens run, every bot on the map is one --
 * ts_matchmode sends every other bot away on a roleplay map it does not play.
 */
find_citizens()
{
	for (new id = 1; id <= g_maxplayers; id++)
	{
		new bool:bot = is_user_connected(id) && is_user_bot(id);
		if (!bot)
		{
			g_join_wait[id] = false;
		}
		if (g_citizen[id] && !bot)
		{
			forget(id);
		}
		else if (bot && !g_citizen[id] && g_active)
		{
			if (is_next(id))
			{
				// it joined finished: nothing about it is changed, so it waits for no turn
				adopt(id);
			}
			else
			{
				join_later(id);
			}
		}
	}
}

/// tsrp_roambots_join_pace: the seconds between one new citizen's userinfo changes and the next, 0 for all at once.
Float:join_step()
{
	new Float:step = get_pcvar_float(g_cv_join_pace);
	return step > 0.0 ? step : 0.0;
}

/// A new bot is taken on now with tsrp_roambots_join_pace 0, else when its turn comes (task_join), one bot a step.
join_later(id)
{
	new Float:step = join_step();
	if (step <= 0.0)
	{
		adopt(id);
		return;
	}
	if (g_join_wait[id])
	{
		return;
	}
	g_join_wait[id] = true;
	flow_start();
}

/// The flow of changes (task_join) armed, when it is not running and tsrp_roambots_join_pace is above 0.
flow_start()
{
	new Float:step = join_step();
	if (step > 0.0 && !task_exists(RB_TASK_JOIN))
	{
		set_task(step, "task_join", RB_TASK_JOIN, "", 0, "b");
	}
}

/// Whether a name, face or team change of this plugin has been made in this frame already.
bool:change_taken()
{
	return g_change_at == get_gametime();
}

/// A name, face or team change made now: the frame is taken.
change_made()
{
	g_change_at = get_gametime();
}

/// One change a step, for every bot together: a waiting bot taken on (its name), else a citizen's face, else a citizen's team. The task ends
/// when none is due; the once-a-second tick arms it again when one is (look_after). A bot that left, or citizens that stopped, waits no more.
public task_join()
{
	if (change_taken())
	{
		// the insurgency's pace took this frame: the next step
		return;
	}
	for (new id = 1; id <= g_maxplayers; id++)
	{
		if (!g_join_wait[id])
		{
			continue;
		}
		g_join_wait[id] = false;
		if (g_active && !g_citizen[id] && is_user_connected(id) && is_user_bot(id))
		{
			adopt(id);
			return;
		}
	}
	if (g_active)
	{
		for (new id = 1; id <= g_maxplayers; id++)
		{
			if (g_citizen[id] && is_user_connected(id) && model_due(id))
			{
				write_model(id);
				return;
			}
		}
		for (new id = 1; id <= g_maxplayers; id++)
		{
			if (g_citizen[id] && is_user_connected(id) && team_upkeep(id, true))
			{
				return;
			}
		}
	}
	remove_task(RB_TASK_JOIN);
}

forget(id)
{
	if (g_talk_with[id])
	{
		end_talk(id);
	}
	if (g_heed_with[id])
	{
		end_heed(id);
	}
	law_end(id);
	g_target[id] = 0;
	g_hunts[id] = 0;
	g_body_since[id] = 0.0;
	follow_free(id);
	g_fresh[id] = false;
	g_insurgent[id] = false;
	g_talk_ready[id] = 0.0;
	g_citizen[id] = false;
	g_faction[id] = RB_FACTION_NONE;
	g_team_tries[id] = 0;
	g_team_try_at[id] = 0.0;
	if (g_team_wrote[id] && is_user_connected(id))
	{
		// the slot may be a player's next: it carries nothing of a citizen's team
		set_pev(id, pev_team, 0);
	}
	g_team_wrote[id] = false;
	g_was_alive[id] = false;
	g_place_at[id] = 0.0;
	g_godded[id] = false;
	g_model_pick[id][0] = 0;
	g_gender[id] = RB_NEUTRAL;
	g_dismissed[id] = false;
	g_held[id][0] = 0;
	g_armed[id] = false;
	g_siege_place[id] = 0;
	g_siege_side[id] = 0;
	g_siege_town[id] = 0;
	g_siege_in[id] = false;
	g_fired_at[id] = 0.0;
	hostile_citizen_gone(id);
	if (g_active)
	{
		factions_publish();
	}
}

/*
 * JOINING FINISHED. Every change of a player's name, model or team is told to every client, and each of them works on it. So a bot is settled
 * before it is there: its kind, its face, its gender and its name are picked (slot 0 holds them) and written to tsrp_roambots_next_name,
 * _next_face and _next_team, and RCBot (rcbot-patch CHANGE 20) makes the bot with them and empties the three. The bot is known by that name
 * when it arrives (is_next) and taken on as it is (adopt). With an RCBot that does not read them it joins as RCBot makes it, and is changed
 * step by step (task_join). Called just before the bot is asked for.
 */
next_bot()
{
	refresh_lists();
	g_next_wait = false;
	g_faction[0] = new_faction(0);
	g_model_pick[0][0] = 0;
	g_gender[0] = RB_NEUTRAL;
	if (g_faction[0] == RB_FACTION_CITIZEN)
	{
		pick_model(0, false, false);
		g_siege_place[0] = g_siege_side[0] = 0;
		if (siege_fight() && g_sieges)
		{
			new count[RB_TOWNS * 2];
			siege_counts(count);
			siege_give(0, count);
		}
		if (insurgency())
		{
			insurgent_pair(0);
		}
	}
	else
	{
		pick_faction_model(0, false, false);
	}

	new face[RB_NAME_LEN], team[RB_TEAM_NAME_LEN];
	if (!model_now(0, face, charsmax(face)) || !pick_name(0, g_next_name, charsmax(g_next_name)))
	{
		set_pcvar_string(g_cv_next_name, "");
		set_pcvar_string(g_cv_next_face, "");
		set_pcvar_string(g_cv_next_team, "");
		return;
	}
	// what it arrives with is its own pick
	copy(g_model_pick[0], RB_NAME_LEN - 1, face);
	team_title(rb_team_of(0), team, charsmax(team));
	set_pcvar_string(g_cv_next_name, g_next_name);
	set_pcvar_string(g_cv_next_face, face);
	set_pcvar_string(g_cv_next_team, team);
	g_next_wait = true;
}

/// Whether this bot is the one next_bot settled: it has the name that was given out.
bool:is_next(id)
{
	if (!g_next_wait)
	{
		return false;
	}
	new have[RB_NAME_LEN], buf = engfunc(EngFunc_GetInfoKeyBuffer, id);
	have[0] = 0;
	engfunc(EngFunc_InfoKeyValue, buf, "name", have, charsmax(have));
	return equal(have, g_next_name) != 0;
}

/// A team's name as TS has it: from its own list once that is known, else from mp_teamlist while Apollo RP has asked for team play (TS sends its
/// list only when somebody joins, so the first bot comes before it). Empty for none.
team_title(team, out[], len)
{
	out[0] = 0;
	if (team < 1)
	{
		return;
	}
	if (g_team_count)
	{
		if (team <= g_team_count)
		{
			copy(out, len, g_team_names[team - 1]);
		}
		return;
	}
	if (get_cvar_num("mp_teamplay") <= 0 || !g_cv_teams_on || !cvar_exists("arp_teamplay") || get_cvar_num("arp_teamplay") <= 0)
	{
		return;
	}
	new rest[256], carry[256];
	get_cvar_string("mp_teamlist", rest, charsmax(rest));
	for (new i = 1; rest[0]; i++)
	{
		strtok(rest, out, len, carry, charsmax(carry), ';');
		if (i == team)
		{
			trim(out);
			return;
		}
		copy(rest, charsmax(rest), carry);
	}
	out[0] = 0;
}

adopt(id)
{
	new bool:finished = is_next(id);
	g_citizen[id] = true;
	g_faction[id] = finished ? g_faction[0] : new_faction(id);
	g_fresh[id] = finished;
	g_siege_place[id] = finished ? g_siege_place[0] : 0;
	g_siege_side[id] = finished ? g_siege_side[0] : 0;
	if (siege_fight() && g_sieges)
	{
		siege_deal(false);
	}
	g_team_tries[id] = 0;
	// its team move a step after its face and name (tsrp_roambots_join_pace): two userinfo changes never in one frame
	g_team_try_at[id] = get_gametime() + join_step();
	g_was_alive[id] = false;
	g_place_at[id] = 0.0;
	g_godded[id] = false;
	g_dismissed[id] = false;
	g_held[id][0] = 0;
	g_armed[id] = false;
	g_n_adopted++;

	if (finished)
	{
		g_next_wait = false;
		g_gender[id] = g_gender[0];
		copy(g_model_pick[id], RB_NAME_LEN - 1, g_model_pick[0]);
		g_n_finished++;
		return;
	}

	refresh_lists();
	if (is_faction_bot(id))
	{
		pick_faction_model(id, false);
	}
	else
	{
		pick_model(id, false);
	}
	give_name(id);
}

/// The model and name lists, parsed again only when their cvars change.
refresh_lists()
{
	new now[RB_LIST_LEN];

	get_pcvar_string(g_cv_models, now, charsmax(now));
	if (!equal(now, g_models_from) || !g_model_count)
	{
		copy(g_models_from, charsmax(g_models_from), now);
		g_model_count = 0;
		new piece[RB_NAME_LEN], rest[RB_LIST_LEN], carry[RB_LIST_LEN], path[96];
		copy(rest, charsmax(rest), now);
		while (rest[0] && g_model_count < RB_MODELS_MAX)
		{
			strtok(rest, piece, charsmax(piece), carry, charsmax(carry), ';', 1);
			copy(rest, charsmax(rest), carry);
			trim(piece);
			if (!piece[0])
			{
				continue;
			}
			// "name:f" a woman's face, "name:m" a man's, the name alone neither
			new gender = RB_NEUTRAL, colon = contain(piece, ":");
			if (colon >= 0)
			{
				new tag = tolower(piece[colon + 1]);
				gender = (tag == 'f') ? RB_FEMALE : ((tag == 'm') ? RB_MALE : RB_NEUTRAL);
				piece[colon] = 0;
			}
			formatex(path, charsmax(path), "models/player/%s/%s.mdl", piece, piece);
			if (!file_exists(path))
			{
				log_amx("[ROAMBOTS] model %s is not installed (%s): left out.", piece, path);
				continue;
			}
			g_model_gender[g_model_count] = gender;
			copy(g_models[g_model_count++], RB_NAME_LEN - 1, piece);
		}
	}

	for (new g = 0; g < RB_GENDERS; g++)
	{
		get_pcvar_string(g_cv_names_g[g], now, charsmax(now));
		if (equal(now, g_names_from[g]) && g_name_count[g])
		{
			continue;
		}
		copy(g_names_from[g], charsmax(g_names_from[]), now);
		g_name_count[g] = 0;
		arrayset(g_name_used[g], false, RB_NAMES_MAX);
		if (now[0])
		{
			new piece[RB_NAME_LEN], rest[RB_LIST_LEN], carry[RB_LIST_LEN];
			copy(rest, charsmax(rest), now);
			while (rest[0] && g_name_count[g] < RB_NAMES_MAX)
			{
				strtok(rest, piece, charsmax(piece), carry, charsmax(carry), ';');
				copy(rest, charsmax(rest), carry);
				trim(piece);
				if (piece[0])
				{
					copy(g_names[g][g_name_count[g]++], RB_NAME_LEN - 1, piece);
				}
			}
		}
		if (!g_name_count[g])
		{
			builtin_names(g);
		}
	}
}

/// The plugin's own names for one gender, when its cvar is empty.
builtin_names(g)
{
	if (g == RB_FEMALE)
	{
		for (new i = 0; i < sizeof(RB_NAMES_F) && g_name_count[g] < RB_NAMES_MAX; i++)
		{
			copy(g_names[g][g_name_count[g]++], RB_NAME_LEN - 1, RB_NAMES_F[i]);
		}
	}
	else if (g == RB_MALE)
	{
		for (new i = 0; i < sizeof(RB_NAMES_M) && g_name_count[g] < RB_NAMES_MAX; i++)
		{
			copy(g_names[g][g_name_count[g]++], RB_NAME_LEN - 1, RB_NAMES_M[i]);
		}
	}
	else
	{
		for (new i = 0; i < sizeof(RB_NAMES_N) && g_name_count[g] < RB_NAMES_MAX; i++)
		{
			copy(g_names[g][g_name_count[g]++], RB_NAME_LEN - 1, RB_NAMES_N[i]);
		}
	}
}

/*
 * A face from the model list, written to the bot's "model" key (what every client draws). With
 * same_gender, a face of the citizen's own gender (a new face after a death, so its name still
 * fits); without, any face, and the citizen takes that face's gender.
 */
pick_model(id, bool:same_gender, bool:store = true)
{
	if (!g_model_count)
	{
		g_model_pick[id][0] = 0;
		g_gender[id] = RB_NEUTRAL;
		return;
	}
	new pool[RB_MODELS_MAX], n = 0;
	for (new i = 0; i < g_model_count; i++)
	{
		if (!same_gender || g_model_gender[i] == g_gender[id])
		{
			pool[n++] = i;
		}
	}
	if (!n)
	{
		if (store)
		{
			write_model(id);   // no other face of its gender: it keeps the one it has
		}
		return;
	}
	new pick = pool[random_num(0, n - 1)];
	copy(g_model_pick[id], RB_NAME_LEN - 1, g_models[pick]);
	g_gender[id] = g_model_gender[pick];
	if (store)
	{
		write_model(id);
	}
}

/*
 * On a map TS plays as deathmatch (every roleplay map without team play) TS keeps a model key it is given unless
 * mp_defaultteam is 1 or the name is a stock Half-Life one (CHalfLifeMultiplay::
 * ClientUserInfoChanged); with Apollo RP's team play it never writes a model key, mp_teammodels_force being 0.
 * Written only when it differs, and checked once a second.
 */
write_model(id)
{
	if (!model_due(id))
	{
		return;
	}
	new now[RB_NAME_LEN];
	model_now(id, now, charsmax(now));
	new buf = engfunc(EngFunc_GetInfoKeyBuffer, id);
	engfunc(EngFunc_SetClientKeyValue, id, buf, "model", now);
	change_made();
	g_n_model_writes++;
}

/// Whether a bot's model key differs from the model it should wear now (model_now).
bool:model_due(id)
{
	new now[RB_NAME_LEN];
	if (!model_now(id, now, charsmax(now)))
	{
		return false;
	}
	new buf = engfunc(EngFunc_GetInfoKeyBuffer, id);
	new live[RB_NAME_LEN];
	live[0] = 0;
	engfunc(EngFunc_InfoKeyValue, buf, "model", live, charsmax(live));
	return !equali(live, now);
}

/*
 * The model a citizen wears now: its own pick, or, while Apollo RP forces the factions' models (arp_h9_forcemodel, ARP_ForceModel) and team play runs, one of the
 * list of the team it is on: its own pick when the list holds it, else one of the list that was loaded with the map, the same one each time for a slot (a woman's face
 * takes a model whose name holds "fem" and a man's one without, when there is such). A model that was not loaded is never put on a bot: every client would read it from
 * the disk when the bot is first seen; with none of the list loaded it keeps its own pick. Slot 0 is the bot about to be asked for (next_bot). Returns the length written,
 * 0 for none.
 */
model_now(id, out[], len)
{
	out[0] = 0;
	if (!g_model_pick[id][0])
	{
		return 0;
	}
	copy(out, len, g_model_pick[id]);
	if (!teams_on())
	{
		return strlen(out);
	}
	if (!g_cv_force)
	{
		g_cv_force = get_cvar_pointer("arp_h9_forcemodel");
	}
	if (!g_cv_force || get_pcvar_num(g_cv_force) <= 0)
	{
		return strlen(out);
	}
	new team = rb_team_of(id);
	new n = force_list(team);
	if (n <= 0)
	{
		return strlen(out);
	}
	for (new i = 0; i < n; i++)
	{
		if (equali(g_force_models[team][i], g_model_pick[id]))
		{
			return strlen(out);
		}
	}
	// the list's loaded models that fit the face, or all its loaded ones when none does
	new fits[RB_FORCE_MODELS], f = 0, loaded[RB_FORCE_MODELS], l = 0;
	for (new i = 0; i < n; i++)
	{
		if (!face_loaded(g_force_models[team][i]))
		{
			continue;
		}
		loaded[l++] = i;
		new fem = containi(g_force_models[team][i], "fem") != -1;
		if ((g_gender[id] == RB_FEMALE && fem) || (g_gender[id] == RB_MALE && !fem) || g_gender[id] == RB_NEUTRAL)
		{
			fits[f++] = i;
		}
	}
	if (!l)
	{
		return strlen(out);
	}
	new turn = id ? id * 7 + team : random_num(0, 1000);
	copy(out, len, g_force_models[team][f > 0 ? fits[turn % f] : loaded[turn % l]]);
	return strlen(out);
}

/// A team's list of forced models (arp_h9_models_msr, _ins, _pro: ARP_ForceModel's), parsed again only when its cvar changed; the number of installed models in it.
force_list(team)
{
	if (team < 1 || team > RB_FORCE_TEAMS)
	{
		return 0;
	}
	if (!g_cv_force_list[team])
	{
		g_cv_force_list[team] = get_cvar_pointer(team == RB_TEAM_MSR ? "arp_h9_models_msr" : (team == RB_TEAM_INSURRECTION ? "arp_h9_models_ins" : "arp_h9_models_pro"));
		if (!g_cv_force_list[team])
		{
			return 0;
		}
	}
	new now[RB_FORCE_LEN];
	get_pcvar_string(g_cv_force_list[team], now, charsmax(now));
	if (equal(now, g_force_from[team]))
	{
		return g_force_count[team];
	}
	copy(g_force_from[team], charsmax(g_force_from[]), now);
	g_force_count[team] = 0;
	new piece[RB_NAME_LEN], rest[RB_FORCE_LEN], carry[RB_FORCE_LEN], path[96];
	copy(rest, charsmax(rest), now);
	while (rest[0] && g_force_count[team] < RB_FORCE_MODELS)
	{
		strtok(rest, piece, charsmax(piece), carry, charsmax(carry), ';', 1);
		copy(rest, charsmax(rest), carry);
		trim(piece);
		if (!piece[0])
		{
			continue;
		}
		formatex(path, charsmax(path), "models/player/%s/%s.mdl", piece, piece);
		if (!file_exists(path))
		{
			continue;
		}
		copy(g_force_models[team][g_force_count[team]++], RB_NAME_LEN - 1, piece);
	}
	return g_force_count[team];
}

/// A new bot's name (pick_name), written straight into its userinfo: a fake client runs no "name" command.
give_name(id)
{
	new name[RB_NAME_LEN];
	if (pick_name(id, name, charsmax(name)))
	{
		new buf = engfunc(EngFunc_GetInfoKeyBuffer, id);
		engfunc(EngFunc_SetClientKeyValue, id, buf, "name", name);
		change_made();
	}
}

/*
 * A name for a bot, that nobody on the server has: for a bot of the Middle Sea Republic or of the Insurrection its faction's name with the lowest
 * free number, "Enforcer 1", as the match mode names its bots (tsrp_roambots_msr_name, tsrp_roambots_ins_name; empty: a name of the lists as
 * everybody); for everybody else one of the list of its gender. False when it has such a name already, or when there is none. Slot 0 is
 * the bot about to be asked for.
 */
bool:pick_name(id, out[], len)
{
	new have[RB_NAME_LEN];
	have[0] = 0;
	if (id)
	{
		get_user_name(id, have, charsmax(have));
	}
	if (g_faction[id] == RB_FACTION_MSR || g_faction[id] == RB_FACTION_INS)
	{
		new side[RB_NAME_LEN - 4];
		get_pcvar_string(g_faction[id] == RB_FACTION_MSR ? g_cv_msr_name : g_cv_ins_name, side, charsmax(side));
		trim(side);
		new size = strlen(side);
		if (size)
		{
			if (equal(have, side, size) && have[size] == ' ' && is_str_num(have[size + 1]))
			{
				return false;
			}
			for (new n = 1; n <= RB_SLOTS; n++)
			{
				formatex(out, len, "%s %d", side, n);
				if (!name_taken(out))
				{
					return true;
				}
			}
			return false;
		}
	}
	new g = g_gender[id];
	if (g < 0 || g >= RB_GENDERS || !g_name_count[g])
	{
		return false;
	}
	for (new i = 0; i < g_name_count[g]; i++)
	{
		if (equal(have, g_names[g][i]))
		{
			g_name_used[g][i] = true;
			return false;   // a name of its gender already
		}
	}

	// A name nobody has had on this map while the list lasts, then one nobody has now.
	new start = random_num(0, g_name_count[g] - 1);
	for (new pass = 0; pass < 2; pass++)
	{
		for (new k = 0; k < g_name_count[g]; k++)
		{
			new i = (start + k) % g_name_count[g];
			if ((pass == 0 && g_name_used[g][i]) || name_taken(g_names[g][i]))
			{
				continue;
			}
			g_name_used[g][i] = true;
			copy(out, len, g_names[g][i]);
			return true;
		}
	}
	return false;
}

bool:name_taken(const name[])
{
	new other[RB_NAME_LEN];
	for (new id = 1; id <= g_maxplayers; id++)
	{
		if (!is_user_connected(id))
		{
			continue;
		}
		get_user_name(id, other, charsmax(other));
		if (equal(other, name))
		{
			return true;
		}
	}
	return false;
}

/*
 * The bots of each kind this plugin runs (have[RB_FACTION_...]), and how many bots are on the server that it has not taken on yet; returns
 * how many slots it may fill: the server's, less the real players' (get_playersnum(1) counts players still connecting: their slot is taken
 * already) and tsrp_roambots_reserve. skip is a slot left out of the counts (0: none).
 */
count_bots(have[RB_KINDS], &pending, skip = 0)
{
	arrayset(have, 0, RB_KINDS);
	pending = 0;
	new bots = 0;
	for (new id = 1; id <= g_maxplayers; id++)
	{
		if (!is_user_connected(id) || !is_user_bot(id))
		{
			continue;
		}
		bots++;
		if (id == skip)
		{
			continue;
		}
		if (g_citizen[id] && g_faction[id] > RB_FACTION_NONE && g_faction[id] < RB_KINDS)
		{
			have[g_faction[id]]++;
		}
		else if (!g_citizen[id])
		{
			pending++;
		}
	}
	new people = get_playersnum(1) - bots;
	if (people < 0)
	{
		people = 0;
	}
	new room = g_maxplayers - people - reserve_slots();
	return room < 0 ? 0 : room;
}

/*
 * BY TOWNS (above): a faction that holds no town while the other holds one is not out, unless a town is in siege. The towns held by
 * anybody else count for neither. A map with no towns, or tsrp_roambots_by_towns 0, keeps both counts.
 */
towns_rule(&msrOut, &insOut)
{
	if (!get_pcvar_num(g_cv_by_towns) || g_town_count <= 0 || siege_any())
	{
		return;
	}
	new msrHeld, insHeld;
	for (new t = 0; t < g_town_count; t++)
	{
		new holder = town_holder(t);
		if (holder == RB_TEAM_MSR)
		{
			msrHeld++;
		}
		else if (holder == RB_TEAM_INSURRECTION)
		{
			insHeld++;
		}
	}
	if (msrHeld > 0 && insHeld == 0)
	{
		insOut = 0;
	}
	else if (insHeld > 0 && msrHeld == 0)
	{
		msrOut = 0;
	}
}

/*
 * How many of each kind are wanted in room slots: the factions' first with their HUNTERS (FACTIONS, above: only while team play runs), the Republic's and the
 * Insurrection's taking a slot each in turn, then the citizens in what is left.
 */
kinds_wanted(room, want[RB_KINDS])
{
	arrayset(want, 0, RB_KINDS);
	new msrOut = max(get_pcvar_num(g_cv_msr_count), 0), insOut = max(get_pcvar_num(g_cv_ins_count), 0);
	towns_rule(msrOut, insOut);
	new msr = teams_on() ? msrOut + g_hunt_want[RB_FACTION_MSR] : 0;
	new ins = teams_on() ? insOut + g_hunt_want[RB_FACTION_INS] : 0;
	new left = room;
	while (left > 0 && (want[RB_FACTION_MSR] < msr || want[RB_FACTION_INS] < ins))
	{
		if (want[RB_FACTION_MSR] < msr)
		{
			want[RB_FACTION_MSR]++;
			left--;
		}
		if (left > 0 && want[RB_FACTION_INS] < ins)
		{
			want[RB_FACTION_INS]++;
			left--;
		}
	}
	new citizens = get_pcvar_num(g_cv_count);
	want[RB_FACTION_CITIZEN] = citizens < 0 ? 0 : (citizens > left ? left : citizens);
}

/*
 * As many bots of each kind as asked for, less the slots real players need (kinds_wanted: the citizens give way first). One joins every
 * RB_JOIN_GAP seconds while there are too few (new_faction says what it becomes); one leaves each second while a kind has too many. Once a map
 * has had HUNTERS, a faction's bot that is one too many leaves when nobody sees it, and at once only when its slot is needed.
 */
keep_count()
{
	new have[RB_KINDS], want[RB_KINDS], pending;
	new room = count_bots(have, pending);
	kinds_wanted(room, want);

	new total = have[RB_FACTION_CITIZEN] + have[RB_FACTION_MSR] + have[RB_FACTION_INS] + pending;
	for (new k = RB_FACTION_MSR; k <= RB_FACTION_INS; k++)
	{
		if (have[k] > want[k] && send_one_away(false, k, g_hunt_any && teams_on() && total <= room))
		{
			return;
		}
	}
	if (have[RB_FACTION_CITIZEN] > want[RB_FACTION_CITIZEN])
	{
		send_one_away(false, RB_FACTION_CITIZEN);
		return;
	}
	if (total < want[RB_FACTION_CITIZEN] + want[RB_FACTION_MSR] + want[RB_FACTION_INS] && get_gametime() >= g_next_join)
	{
		g_next_join = get_gametime() + RB_JOIN_GAP;
		g_n_joins_asked++;
		next_bot();
		// said again with each: ts_matchmode sets 0 and 0 some seconds into the map, and RCBot then takes a citizen away as a player joins
		server_cmd("rcbot config min_bots -1");
		server_cmd("rcbot config max_bots -1");
		server_cmd("rcbot addbot");
	}
}

/*
 * One bot of this plugin leaves (of the kind given, any kind for RB_FACTION_NONE): a dead one if there is one, else the one farthest from
 * every real player; a hunter or one that goes with a player only when there is no other. With unseen none that a player sees, and none of those. Kicked by userid -- a citizen's
 * name has a space in it. False when nobody left.
 */
/// Dead, and his body does not lie there yet (TS makes it when his death camera ends, 3 s): he stays that long, so that he is seen to fall and his body is left
/// in his own look. Five seconds at most.
bool:body_to_come(id)
{
	if (is_user_alive(id) || pev(id, pev_deadflag) == DEAD_NO || pev(id, pev_iuser1))
	{
		g_body_since[id] = 0.0;
		return false;
	}
	new Float:now = get_gametime();
	if (g_body_since[id] <= 0.0 || g_body_since[id] > now)
	{
		g_body_since[id] = now;
	}
	return now - g_body_since[id] < 5.0;
}

bool:send_one_away(bool:any, kind = RB_FACTION_NONE, bool:unseen = false)
{
	new pick = 0, Float:best = -1.0;
	for (new id = 1; id <= g_maxplayers; id++)
	{
		if (!g_citizen[id] || !is_user_connected(id) || (kind != RB_FACTION_NONE && g_faction[id] != kind))
		{
			continue;
		}
		if (body_to_come(id))
		{
			continue;
		}
		if (unseen && (g_hunts[id] || g_follow[id] || (is_user_alive(id) && !hunt_unseen(id))))
		{
			continue;
		}
		new Float:far = g_hunts[id] || g_follow[id] ? 0.0 : (is_user_alive(id) ? nearest_person(id) : 999999.0);
		if (far > best)
		{
			best = far;
			pick = id;
		}
		if (any)
		{
			break;
		}
	}
	if (!pick)
	{
		return false;
	}
	g_n_sent_away++;
	server_cmd("kick #%d", get_user_userid(pick));
	forget(pick);
	return true;
}

/// How far the nearest living real player is from a citizen.
Float:nearest_person(id)
{
	new Float:at[3], Float:other[3], Float:best = 999999.0;
	pev(id, pev_origin, at);
	for (new p = 1; p <= g_maxplayers; p++)
	{
		if (p == id || !is_user_alive(p) || is_user_bot(p))
		{
			continue;
		}
		pev(p, pev_origin, other);
		new Float:d = get_distance_f(at, other);
		if (d < best)
		{
			best = d;
		}
	}
	return best;
}

/*
 * Each citizen, once a second: its face kept, and -- unarmed citizens -- anything it holds
 * dropped and taken away. Pickups are refused in fw_touch; this catches a weapon however it
 * arrived (an RCBot build without CHANGE 8 hands its bots weapons at spawn). The insurgency is
 * kept as well, at its pace (task_pace): every citizen an insurgent while it is on, and none once
 * it is off.
 */
look_after()
{
	pace_insurgency();

	new bool:unarmed = get_pcvar_num(g_cv_weapons) <= 0 && !insurgency();
	for (new id = 1; id <= g_maxplayers; id++)
	{
		if (!g_citizen[id] || !is_user_connected(id))
		{
			continue;
		}
		if (join_step() > 0.0)
		{
			// the flow writes faces and moves teams, one a step: only the team field here (no client is told of it)
			if (model_due(id) || team_upkeep(id, false))
			{
				flow_start();
			}
		}
		else
		{
			write_model(id);
			team_upkeep(id, true);
		}

		if (!unarmed || !is_user_alive(id) || g_insurgent[id] || !is_citizen(id))
		{
			continue;
		}
		new clip, ammo, mode, extra;
		new weapon = ts_getuserwpn(id, clip, ammo, mode, extra);
		// anything in hand but its fists (TSW_KUNG_FU, 0 in H9's TSX)
		if (weapon != TSW_KUNG_FU && weapon > 0)
		{
			// TS throws it there and then (DropWeapon), so it is taken in the same frame
			engclient_cmd(id, "drop");
			take_thrown(id, "");
			g_n_dropped++;
			if (get_pcvar_num(g_cv_debug))
			{
				log_amx("[ROAMBOTS] citizen %d held weapon %d: dropped.", id, weapon);
			}
		}
	}
}

/*
 * What a citizen has just thrown to the ground: the weapon an unarmed one dropped, or an
 * insurgent's whole arsenal as it died. TS throws each as a "WorldGun" whose owner is the thrower
 * until it lands, so they are taken in the frame they were thrown -- all but one gun whose world
 * model is keep (empty: none is kept). A gun TS has slowed (pev fuser1 under 1, in someone's
 * bullet time) is left on the ground: TS holds a pointer to it until that ends, and takes it
 * away itself. Returns how many were taken.
 */
take_thrown(id, const keep[])
{
	new ent = -1, n = 0, model[RB_MODEL_LEN];
	new bool:kept = keep[0] == 0;
	for (new guard = 0; guard < 512; guard++)
	{
		ent = engfunc(EngFunc_FindEntityByString, ent, "classname", "WorldGun");
		if (ent <= 0)
		{
			break;
		}
		if (!pev_valid(ent) || pev(ent, pev_owner) != id)
		{
			continue;
		}
		if (!kept)
		{
			model[0] = 0;
			pev(ent, pev_model, model, charsmax(model));
			if (equali(model, keep))
			{
				kept = true;
				continue;
			}
		}
		if (pev_f(ent, pev_fuser1) < 1.0)
		{
			g_n_left_slowed++;
			continue;
		}
		set_pev(ent, pev_flags, pev(ent, pev_flags) | RB_FL_KILLME);
		n++;
	}
	g_n_swept += n;
	return n;
}

/*
 * A BOT'S AMMUNITION. RCBot never saw the guns arm_with gave, so it neither reloads them nor leaves an empty one: the bot would stand there
 * and click. An armed bot (a faction's, an insurgent) is kept as ts_matchmode keeps its own bots:
 *   every tsrp_roambots_reload seconds the reload button is pressed for it; a full gun ignores it
 *   a gun read empty three seconds in a row, clip and spare, is changed for the next one; with every gun empty it fights with its fists
 *   every tsrp_roambots_resupply seconds its guns have their spare rounds of the start again, and it takes its primary back if it had left it
 * The button is set before the game reads it, so this is the hook before the player's frame.
 */
public fw_prethink(id)
{
	if (id < 1 || id > g_maxplayers || !g_citizen[id] || !(g_armed[id] || g_insurgent[id]) || !g_guns[id] || !is_user_alive(id))
	{
		return FMRES_IGNORED;
	}
	new Float:now = get_gametime();

	new Float:every = get_pcvar_float(g_cv_reload);
	if (every > 0.0 && now - g_reload_at[id] >= every)
	{
		g_reload_at[id] = now;
		set_pev(id, pev_button, pev(id, pev_button) | IN_RELOAD);
	}

	every = get_pcvar_float(g_cv_resupply);
	if (every > 0.0 && now - g_refill_at[id] >= every)
	{
		g_refill_at[id] = now;
		for (new i = 0; i < g_guns[id]; i++)
		{
			if (g_gun_spare[id][i] > 0)
			{
				ts_setuserammo(id, g_gun[id][i], g_gun_spare[id][i]);
			}
		}
		if (g_dry_changes[id])
		{
			g_dry_changes[id] = 0;
			take_gun(id, g_gun[id][0]);
		}
	}

	if (now - g_dry_at[id] < 1.0)
	{
		return FMRES_IGNORED;
	}
	g_dry_at[id] = now;
	// its fists: nothing to read
	new gun = get_user_weapon(id);
	if (gun <= 0 || !is_gun(gun))
	{
		g_dry_reads[id] = 0;
		return FMRES_IGNORED;
	}
	new clip, spare, mode, extra;
	ts_getuserwpn(id, clip, spare, mode, extra);
	if (clip > 0)
	{
		// the first time this gun is in hand: its clip is full, so its magazines can be counted out in rounds
		for (new i = 0; i < g_guns[id]; i++)
		{
			if (g_gun[id][i] == gun && !g_gun_spare[id][i] && g_gun_mags[id][i] > 0)
			{
				g_gun_spare[id][i] = g_gun_mags[id][i] * clip;
				ts_setuserammo(id, gun, g_gun_spare[id][i]);
				if (get_pcvar_num(g_cv_debug))
				{
					log_amx("[ROAMBOTS] bot %d: gun %d has %d spare rounds.", id, gun, g_gun_spare[id][i]);
				}
			}
		}
	}
	if (clip > 0 || spare > 0)
	{
		g_dry_reads[id] = 0;
		return FMRES_IGNORED;
	}
	// one empty read may fall into the raising of a gun
	g_dry_reads[id] = gun == g_dry_gun[id] ? g_dry_reads[id] + 1 : 1;
	g_dry_gun[id] = gun;
	if (g_dry_reads[id] < 3)
	{
		return FMRES_IGNORED;
	}
	g_dry_reads[id] = 0;
	g_dry_changes[id]++;
	if (g_dry_changes[id] < g_guns[id])
	{
		take_gun(id, g_gun[id][g_dry_changes[id]]);
	}
	else
	{
		// the bare hands
		take_gun(id, TSW_KUNG_FU);
	}
	if (get_pcvar_num(g_cv_debug))
	{
		log_amx("[ROAMBOTS] bot %d: gun %d is empty, change %d of %d.", id, gun, g_dry_changes[id], g_guns[id]);
	}
	return FMRES_IGNORED;
}

/// TS's own select of a weapon the player carries.
take_gun(id, gun)
{
	new cmd[16];
	formatex(cmd, charsmax(cmd), "weapon_%d", gun);
	engclient_cmd(id, cmd);
}

/*
 * Every frame, for every player: returns at once unless this is a citizen. Notes a citizen back
 * on its feet (from its first spawn or from TS's respawn) and moves it a moment later, keeps a
 * talk going or ends it, and keeps tsrp_roambots_god on it (never on an insurgent). A dying
 * citizen is left to TS: TS makes its body and respawns it on its own schedule; a talk it was in
 * ends, and the other talker is let go; of what a dying insurgent throws to the ground, only the
 * gun in its hands stays (insurgent_down).
 */
public fw_postthink_post(id)
{
	if (id < 1 || id > g_maxplayers)
	{
		return FMRES_IGNORED;
	}
	if (!g_citizen[id])
	{
		// a real player: his +use on a citizen (A WORD TO A PLAYER), and his lives for the
		// citizens that hold him an enemy (HOSTILITY ENDS WITH THE LIFE)
		if (g_active)
		{
			hostile_player_frame(id);
			use_check(id);
			if (!is_user_alive(id))
			{
				// the bots set on him are so for that life only
				targets_off(id);
			}
		}
		return FMRES_IGNORED;
	}
	g_n_postthink++;

	new bool:alive = is_user_alive(id) != 0;
	if (alive && !g_was_alive[id])
	{
		g_n_spawns++;
		g_place_at[id] = get_gametime() + RB_PLACE_DELAY;
		// a new life starts as a citizen, unarmed; the insurgency, while it lasts, dresses it again, and a faction's bot is armed again
		g_insurgent[id] = false;
		g_dismissed[id] = false;
		g_armed[id] = false;
		if (!siege_fight())
		{
			g_siege_side[id] = 0;
		}
		hostile_new_life(id);
	}
	else if (!alive && g_was_alive[id] && (g_insurgent[id] || g_armed[id]))
	{
		insurgent_down(id);
	}
	g_was_alive[id] = alive;
	if (g_talk_with[id])
	{
		talk_upkeep(id, alive);
	}
	if (g_heed_with[id])
	{
		heed_upkeep(id, alive);
	}
	if (g_law[id])
	{
		law_upkeep(id, alive);
	}
	if (!alive)
	{
		if (g_hunts[id])
		{
			hunt_down(id);
		}
		if (g_follow[id])
		{
			follow_free(id);
			pairs_publish();
		}
		if (g_target[id])
		{
			g_target[id] = 0;
			pairs_publish();
		}
		g_c_health[id] = 0.0;
		return FMRES_IGNORED;
	}

	hostile_citizen_frame(id);

	if (g_insurgent[id] || g_armed[id])
	{
		// the gun in its hands, for the death that leaves only that (insurgent_down)
		pev(id, pev_weaponmodel, g_held[id], charsmax(g_held[]));
		if (pev(id, pev_button) & RB_IN_ATTACK)
		{
			g_fired_at[id] = get_gametime();
		}
	}

	if (g_place_at[id] > 0.0 && get_gametime() >= g_place_at[id])
	{
		g_place_at[id] = 0.0;
		g_life_health[id] = pev_f(id, pev_health);
		// a new face for whoever it is now, of the gender its name is (an insurgent's while the
		// insurgency lasts, a faction's for a faction's bot); then somewhere else: a bot of a siege in that town, a faction's bot in a town its faction holds
		dress(id);
		if (!place_siege(id) && !place_faction(id))
		{
			place_citizen(id);
		}
	}

	if (get_pcvar_num(g_cv_god) > 0 && !g_insurgent[id] && is_citizen(id))
	{
		if (pev_f(id, pev_takedamage) != RB_DAMAGE_NO)
		{
			set_pev(id, pev_takedamage, RB_DAMAGE_NO);
		}
		g_godded[id] = true;
	}
	else if (g_godded[id])
	{
		set_pev(id, pev_takedamage, RB_DAMAGE_AIM);
		g_godded[id] = false;
	}
	return FMRES_IGNORED;
}

/*
 * A citizen picks nothing up: no powerup ever, and with tsrp_roambots_weapons 0 no weapon or
 * ammunition -- but an insurgent may. Touch is called by the server itself, for bots as for
 * players; fw_touch counts what it refuses (amx_roambots), and look_after() catches a weapon
 * however it arrived.
 */
public fw_touch(touched, toucher)
{
	new who = 0, thing = 0;
	if (toucher >= 1 && toucher <= g_maxplayers && g_citizen[toucher])
	{
		who = toucher;
		thing = touched;
	}
	else if (touched >= 1 && touched <= g_maxplayers && g_citizen[touched])
	{
		who = touched;
		thing = toucher;
	}
	if (!who || thing <= g_maxplayers || !pev_valid(thing))
	{
		return FMRES_IGNORED;
	}

	new cls[32];
	cls[0] = 0;
	pev(thing, pev_classname, cls, charsmax(cls));
	new bool:refuse = equal(cls, "ts_powerup")
		|| (get_pcvar_num(g_cv_weapons) <= 0 && is_citizen(who) && !g_insurgent[who] && (equal(cls, "ts_groundweapon") || equal(cls, "ts_groundammo")));
	if (!refuse)
	{
		return FMRES_IGNORED;
	}
	g_n_touch_refused++;
	if (get_pcvar_num(g_cv_debug) && g_n_touch_refused < 50)
	{
		log_amx("[ROAMBOTS] citizen %d refused a %s.", who, cls);
	}
	return FMRES_SUPERCEDE;
}

/// The district of the spot nearest a point; -1 when the map has no spots.
district_at(const Float:at[3])
{
	new best = -1, Float:bestd = 0.0;
	for (new s = 0; s < g_spot_count; s++)
	{
		new Float:d = get_distance_f(at, g_spot[s]);
		if (best < 0 || d < bestd)
		{
			best = s;
			bestd = d;
		}
	}
	return best < 0 ? -1 : g_spot_district[best];
}

/*
 * Moves a citizen who has just spawned to a spot in another district: the district with the
 * fewest citizens in it, not the one it stands in, so they spread through the whole city. A spot
 * is clear when nobody alive is within RB_SPOT_ROOM and a standing body fits there; the first
 * tries also keep it out of every real player's way (RB_UNSEEN). True when it was moved.
 */
bool:place_citizen(id)
{
	if (g_spot_count < 1 || g_district_count < 1)
	{
		return false;
	}

	new Float:at[3];
	pev(id, pev_origin, at);
	new here = district_at(at);

	new counts[RB_DISTRICTS_MAX], tcounts[RB_DISTRICTS_MAX], bool:spread = spread_on();
	for (new c = 1; c <= g_maxplayers; c++)
	{
		if (c == id || !g_citizen[c] || !is_user_alive(c))
		{
			continue;
		}
		new Float:o[3];
		pev(c, pev_origin, o);
		new d = district_at(o);
		if (d >= 0)
		{
			counts[d]++;
			if (is_citizen(c))
			{
				tcounts[g_district_town[d]]++;
			}
		}
	}

	// SPREAD: the town with the fewest citizens first, ties broken at random
	new town = -1, others = g_district_count;
	if (spread)
	{
		new first = random_num(0, g_spread_towns - 1);
		for (new k = 0; k < g_spread_towns; k++)
		{
			new t = (first + k) % g_spread_towns;
			if (spread_town_has_spots(t) && (town < 0 || tcounts[t] < tcounts[town]))
			{
				town = t;
			}
		}
		others = 0;
		for (new d = 0; d < g_district_count; d++)
		{
			if (g_district_town[d] == town && g_district_spots[d] > 0)
			{
				others++;
			}
		}
	}

	// the emptiest district that is not this one (of that town), ties broken at random
	new target = -1;
	new start = random_num(0, g_district_count - 1);
	for (new k = 0; k < g_district_count; k++)
	{
		new d = (start + k) % g_district_count;
		if ((d == here && others > 1) || g_district_spots[d] < 1 || (town >= 0 && g_district_town[d] != town))
		{
			continue;
		}
		if (target < 0 || counts[d] < counts[target])
		{
			target = d;
		}
	}
	if (target < 0)
	{
		return false;
	}

	for (new pass = 0; pass < 2; pass++)
	{
		for (new t = 0; t < RB_PLACE_TRIES; t++)
		{
			new s = g_by_district[g_district_first[target] + random_num(0, g_district_spots[target] - 1)];
			if (!spot_clear(g_spot[s], id, pass == 0))
			{
				continue;
			}
			move_to(id, g_spot[s]);
			g_n_placed++;
			if (get_pcvar_num(g_cv_debug))
			{
				log_amx("[ROAMBOTS] citizen %d placed in %s (%d %d %d), from %s.", id, g_district[target],
					floatround(g_spot[s][0]), floatround(g_spot[s][1]), floatround(g_spot[s][2]),
					here >= 0 ? g_district[here] : "nowhere");
			}
			return true;
		}
	}
	g_n_place_failed++;
	return false;
}

/// A clear TS spawn point for a citizen, out of every real player's way where one is: for a map
/// with no spots file. True when it was moved.
bool:place_at_spawn(id)
{
	new spawns[64], n = 0, ent = -1;
	while (n < sizeof(spawns))
	{
		ent = engfunc(EngFunc_FindEntityByString, ent, "classname", "info_player_deathmatch");
		if (ent <= 0)
		{
			break;
		}
		spawns[n++] = ent;
	}
	if (n < 1)
	{
		return false;
	}
	new Float:at[3];
	for (new pass = 0; pass < 2; pass++)
	{
		for (new t = 0; t < RB_PLACE_TRIES; t++)
		{
			pev(spawns[random_num(0, n - 1)], pev_origin, at);
			if (spot_clear(at, id, pass == 0))
			{
				move_to(id, at);
				g_n_placed++;
				return true;
			}
		}
	}
	g_n_place_failed++;
	return false;
}

bool:spot_clear(const Float:spot[3], skip, bool:unseen)
{
	if (footing_on() && spot_wet(spot))
	{
		return false;
	}
	new Float:o[3];
	for (new p = 1; p <= g_maxplayers; p++)
	{
		if (p == skip || !is_user_alive(p))
		{
			continue;
		}
		pev(p, pev_origin, o);
		new Float:d = get_distance_f(spot, o);
		if (d < RB_SPOT_ROOM)
		{
			return false;
		}
		if (unseen && d < RB_UNSEEN && !is_user_bot(p))
		{
			return false;
		}
	}
	// a standing body fits there
	engfunc(EngFunc_TraceHull, spot, spot, RB_DONT_IGNORE_MONSTERS, RB_HULL_HUMAN, skip, 0);
	if (get_tr2(0, TR_StartSolid) || get_tr2(0, TR_AllSolid))
	{
		return false;
	}
	return !g_hidden_only || hunt_hidden(spot, skip);
}

move_to(id, const Float:spot[3])
{
	new Float:to[3], Float:still[3], Float:face[3];
	to[0] = spot[0];
	to[1] = spot[1];
	to[2] = spot[2];
	face[1] = random_float(-180.0, 180.0);
	engfunc(EngFunc_SetOrigin, id, to);
	set_pev(id, pev_velocity, still);
	set_pev(id, pev_angles, face);
	set_pev(id, pev_v_angle, face);
	set_pev(id, pev_fixangle, 1);
}

/// A face for this life: one of its gender from the model list -- the insurgent version, with
/// the insurgent's weapons, while the insurgency lasts; a faction's bot one of its faction's list, with its faction's weapons.
dress(id)
{
	// the face it joined with is its first life's
	new bool:fresh = g_fresh[id];
	g_fresh[id] = false;
	if (is_faction_bot(id))
	{
		if (!fresh)
		{
			pick_faction_model(id, true);
		}
		arm_faction(id);
		return;
	}
	// an insurgent's face is written once, by insurgent_face: a second userinfo change in the same respawn is told to every client again
	new bool:arm = insurgency() && is_citizen(id);
	if (!fresh)
	{
		pick_model(id, true, !arm);
	}
	if (arm)
	{
		make_insurgent(id);
	}
}

/*
 * FOOTING AND SPREAD (above), once a second while citizens run: a bot of ours in water up to its waist for RB_WET_SECS seconds, out of
 * every player's sight, is put elsewhere as a stuck one is; every RB_SPREAD_EVERY seconds one citizen of the fullest town goes to the
 * emptiest when the two are two or more apart.
 */
spread_tick()
{
	if (footing_on())
	{
		for (new id = 1; id <= g_maxplayers; id++)
		{
			if (!g_citizen[id] || !is_user_alive(id) || g_follow[id] || g_hunts[id] || g_place_at[id] > 0.0 || pev(id, pev_waterlevel) < 2)
			{
				g_wet_for[id] = 0;
				continue;
			}
			if (++g_wet_for[id] < RB_WET_SECS || seen_by_person(id))
			{
				continue;
			}
			g_wet_for[id] = 0;
			if (place_siege(id) || place_faction(id) || place_citizen(id) || place_at_spawn(id))
			{
				g_n_dried++;
				if (get_pcvar_num(g_cv_debug))
				{
					log_amx("[ROAMBOTS] bot %d stood in deep water: moved elsewhere.", id);
				}
			}
		}
	}
	if (!spread_on() || g_spread_towns < 2 || get_gametime() < g_spread_next || insurgency() || siege_fight())
	{
		return;
	}
	g_spread_next = get_gametime() + RB_SPREAD_EVERY;
	new counts[RB_DISTRICTS_MAX], Float:o[3];
	for (new c = 1; c <= g_maxplayers; c++)
	{
		if (!is_citizen(c) || !is_user_alive(c))
		{
			continue;
		}
		pev(c, pev_origin, o);
		new d = district_at(o);
		if (d >= 0)
		{
			counts[g_district_town[d]]++;
		}
	}
	new most = -1, least = -1;
	for (new t = 0; t < g_spread_towns; t++)
	{
		if (!spread_town_has_spots(t))
		{
			continue;
		}
		if (most < 0 || counts[t] > counts[most])
		{
			most = t;
		}
		if (least < 0 || counts[t] < counts[least])
		{
			least = t;
		}
	}
	if (most < 0 || counts[most] - counts[least] < 2)
	{
		return;
	}
	for (new id = 1; id <= g_maxplayers; id++)
	{
		if (!is_citizen(id) || !is_user_alive(id) || g_talk_with[id] || g_heed_with[id] || g_target[id] || g_follow[id] || g_hunts[id] || g_place_at[id] > 0.0)
		{
			continue;
		}
		pev(id, pev_origin, o);
		new d = district_at(o);
		if (d < 0 || g_district_town[d] != most || seen_by_person(id))
		{
			continue;
		}
		if (place_citizen(id))
		{
			g_n_spread++;
			if (get_pcvar_num(g_cv_debug))
			{
				log_amx("[ROAMBOTS] citizen %d moved from %s to spread the citizens over the towns.", id, g_spread_town[most]);
			}
		}
		return;
	}
}

/*
 * RCBot's ask (rcbot-patch CHANGE 8): citizen <entity index> has got nowhere for about 12 seconds.
 * It is moved as after a death, without one: to another district, with a new face -- once no real
 * player near it can see it go. Until then it stays, and RCBot asks again every 2 seconds. A hunter is put near its player again (HUNTERS), and
 * one that goes with a player is put beside him at once (FOLLOW).
 */
public cmd_unstick()
{
	new arg[12];
	read_argv(1, arg, charsmax(arg));
	new id = str_to_num(arg);
	if (g_adv_map && id >= 1 && id <= g_maxplayers && g_follow[id] && is_user_alive(id))
	{
		follow_put(id, g_follow[id], RB_FOLLOW_RING);
		return PLUGIN_HANDLED;
	}
	if (!g_rp_map || !g_active)
	{
		return PLUGIN_HANDLED;
	}
	if (id < 1 || id > g_maxplayers || !g_citizen[id] || !is_user_alive(id) || g_place_at[id] > 0.0 || g_talk_with[id] || g_heed_with[id])
	{
		return PLUGIN_HANDLED;
	}
	g_n_unstick_asked++;
	if (g_follow[id])
	{
		if (follow_put(id, g_follow[id], RB_FOLLOW_RING))
		{
			g_n_unstuck++;
		}
		return PLUGIN_HANDLED;
	}
	if (seen_by_person(id))
	{
		g_n_unstick_seen++;
		return PLUGIN_HANDLED;
	}
	if (g_hunts[id])
	{
		if (hunt_unseen(id) && hunt_place(id, g_hunts[id]))
		{
			g_n_unstuck++;
		}
		return PLUGIN_HANDLED;
	}
	if (place_siege(id) || place_faction(id) || place_citizen(id) || place_at_spawn(id))
	{
		dress(id);
		g_n_unstuck++;
		if (get_pcvar_num(g_cv_debug))
		{
			log_amx("[ROAMBOTS] citizen %d got nowhere: moved elsewhere.", id);
		}
	}
	return PLUGIN_HANDLED;
}

/// Whether a real player within RB_UNSEEN has a clear line from his eyes to a citizen.
bool:seen_by_person(id)
{
	new Float:at[3], Float:eye[3], Float:ofs[3], Float:frac;
	pev(id, pev_origin, at);
	for (new p = 1; p <= g_maxplayers; p++)
	{
		if (p == id || !is_user_alive(p) || is_user_bot(p))
		{
			continue;
		}
		pev(p, pev_origin, eye);
		if (get_distance_f(at, eye) > RB_UNSEEN)
		{
			continue;
		}
		pev(p, pev_view_ofs, ofs);
		eye[0] += ofs[0];
		eye[1] += ofs[1];
		eye[2] += ofs[2];
		engfunc(EngFunc_TraceLine, eye, at, RB_IGNORE_MONSTERS, p, 0);
		get_tr2(0, TR_flFraction, frac);
		if (frac >= 1.0)
		{
			return true;
		}
	}
	return false;
}

/// Whether a citizen may stop to talk now: alive and placed, not talking or just done, not hurt
/// in this life, and on the ground.
bool:may_talk(id, Float:now)
{
	if (!is_citizen(id) || !is_user_alive(id) || g_talk_with[id] || g_heed_with[id] || g_place_at[id] > 0.0 || now < g_talk_ready[id])
	{
		return false;
	}
	if (pev_f(id, pev_health) < g_life_health[id])
	{
		return false;
	}
	return (pev(id, pev_flags) & RB_FL_ONGROUND) != 0;
}

/*
 * Once a second: two citizens who meet may stop to talk (TALKING, above). Each pair close enough,
 * level and in sight of each other is asked once; a citizen is in one talk at a time.
 */
pair_talkers()
{
	if (insurgency())
	{
		return;
	}
	new chance = get_pcvar_num(g_cv_talk);
	if (chance <= 0)
	{
		return;
	}
	new Float:range = get_pcvar_float(g_cv_talk_range);
	new Float:now = get_gametime();
	new Float:a_at[3], Float:b_at[3], Float:frac;
	for (new a = 1; a <= g_maxplayers; a++)
	{
		if (!may_talk(a, now))
		{
			continue;
		}
		pev(a, pev_origin, a_at);
		for (new b = a + 1; b <= g_maxplayers; b++)
		{
			if (!may_talk(b, now))
			{
				continue;
			}
			pev(b, pev_origin, b_at);
			if (floatabs(a_at[2] - b_at[2]) > RB_TALK_RISE || get_distance_f(a_at, b_at) > range)
			{
				continue;
			}
			engfunc(EngFunc_TraceLine, a_at, b_at, RB_IGNORE_MONSTERS, a, 0);
			get_tr2(0, TR_flFraction, frac);
			if (frac < 1.0)
			{
				continue;
			}
			if (random_num(1, 100) <= chance)
			{
				start_talk(a, b, now);
			}
			else
			{
				g_talk_ready[a] = now + RB_TALK_RETRY;
				g_talk_ready[b] = now + RB_TALK_RETRY;
			}
			break;
		}
	}
}

/// Two citizens stop, face each other, and take turns murmuring for a few seconds.
start_talk(a, b, Float:now)
{
	new Float:until = now + random_float(RB_TALK_LEAST, RB_TALK_MOST);
	hold_talker(a, b, until);
	hold_talker(b, a, until);
	new first = random_num(0, 1) ? a : b;
	g_talk_next_say[first] = now + 0.3;
	g_talk_next_say[first == a ? b : a] = now + 0.3 + RB_TALK_TURN;
	g_n_talks++;
	if (get_pcvar_num(g_cv_debug))
	{
		log_amx("[ROAMBOTS] citizens %d and %d stop to talk.", a, b);
	}
}

/// Holds a citizen in a talk with another.
hold_talker(id, other, Float:until)
{
	g_talk_with[id] = other;
	g_talk_until[id] = until;
	g_talk_health[id] = pev_f(id, pev_health);
	hold_facing(id, other);
}

/// Holds a citizen where it stands (FL_FROZEN: the patched RCBot stands and leaves its view alone),
/// turned to face another player.
hold_facing(id, other)
{
	set_pev(id, pev_flags, pev(id, pev_flags) | RB_FL_FROZEN);

	new Float:vel[3];
	pev(id, pev_velocity, vel);
	vel[0] = 0.0;
	vel[1] = 0.0;
	set_pev(id, pev_velocity, vel);
	face_toward(id, other);
}

/// Turns a citizen, view and body, to face another player.
face_toward(id, other)
{
	new Float:at[3], Float:to[3], Float:dir[3], Float:face[3];
	pev(id, pev_origin, at);
	pev(other, pev_origin, to);
	dir[0] = to[0] - at[0];
	dir[1] = to[1] - at[1];
	dir[2] = 0.0;
	engfunc(EngFunc_VecToAngles, dir, face);
	face[0] = 0.0;
	face[2] = 0.0;
	set_pev(id, pev_angles, face);
	set_pev(id, pev_v_angle, face);
}

/*
 * Every frame, for a citizen who is talking: the talk ends when its time is up, when either talker
 * is hurt or dies, when the other is gone, or when an insurgency starts. Until then the citizen is
 * kept held and murmurs when its turn comes.
 */
talk_upkeep(id, bool:alive)
{
	new other = g_talk_with[id];
	new Float:now = get_gametime();
	if (!alive || !g_active || insurgency() || now >= g_talk_until[id]
		|| other < 1 || other > g_maxplayers || g_talk_with[other] != id || !is_user_alive(other)
		|| pev_f(id, pev_health) < g_talk_health[id])
	{
		end_talk(id);
		return;
	}
	// held again, and turned back to the other, whenever anything else has cleared its FL_FROZEN:
	// RCBot may have moved or turned it in the frame it was free
	if (!(pev(id, pev_flags) & RB_FL_FROZEN))
	{
		hold_facing(id, other);
	}
	if (now >= g_talk_next_say[id])
	{
		g_talk_next_say[id] = now + 2.0 * RB_TALK_TURN;
		murmur(id);
	}
}

/// Ends a talk for both talkers: both are let go, and neither stops to talk again for RB_TALK_AGAIN.
end_talk(id)
{
	new other = g_talk_with[id];
	release_talker(id);
	if (other >= 1 && other <= g_maxplayers && g_talk_with[other] == id)
	{
		release_talker(other);
	}
}

release_talker(id)
{
	g_talk_with[id] = 0;
	g_talk_ready[id] = get_gametime() + RB_TALK_AGAIN;
	if (is_user_connected(id))
	{
		set_pev(id, pev_flags, pev(id, pev_flags) & ~RB_FL_FROZEN);
	}
}

/// One murmur from a talking citizen: one of those installed, at a pitch for its voice.
murmur(id)
{
	if (g_murmur_count < 1)
	{
		return;
	}
	new pitch;
	switch (g_gender[id])
	{
		case RB_FEMALE:
		{
			pitch = random_num(104, 114);
		}
		case RB_MALE:
		{
			pitch = random_num(88, 98);
		}
		default:
		{
			pitch = random_num(95, 105);
		}
	}
	emit_sound(id, CHAN_VOICE, g_murmur[random_num(0, g_murmur_count - 1)], 0.8, ATTN_STATIC, 0, pitch);
	g_n_murmurs++;
}

/*
 * A real player's +use, every frame: pressed (not held), alive, looking at a citizen within
 * RB_HEED_REACH that is alive, placed, unhurt in this life and not talking or facing anyone,
 * neither of them in their cooldown, and no insurgency: the citizen murmurs to him and faces him.
 */
use_check(id)
{
	new bool:down = (pev(id, pev_button) & RB_IN_USE) != 0;
	new bool:pressed = down && !g_use_down[id];
	g_use_down[id] = down;
	if (!pressed || get_pcvar_num(g_cv_use) <= 0 || insurgency() || !is_user_alive(id) || is_user_bot(id))
	{
		return;
	}
	new bot, body;
	get_user_aiming(id, bot, body, RB_HEED_REACH);
	if (bot < 1 || bot > g_maxplayers || !is_citizen(bot) || !is_user_alive(bot) || g_talk_with[bot] || g_heed_with[bot]
		|| g_place_at[bot] > 0.0 || pev_f(bot, pev_health) < g_life_health[bot])
	{
		return;
	}
	new Float:now = get_gametime();
	if (now < g_heed_ready[bot] || now < g_heed_player_ready[id])
	{
		return;
	}
	new Float:cooldown = get_pcvar_float(g_cv_use_cooldown);
	g_heed_ready[bot] = now + cooldown;
	g_heed_player_ready[id] = now + cooldown;
	g_heed_with[bot] = id;
	g_heed_until[bot] = now + RB_HEED_TIME;
	g_heed_health[bot] = pev_f(bot, pev_health);
	hold_facing(bot, id);
	murmur(bot);
	g_n_heeds++;
	if (get_pcvar_num(g_cv_debug))
	{
		log_amx("[ROAMBOTS] citizen %d murmurs to player %d.", bot, id);
	}
}

/*
 * Every frame, for a citizen facing a player: it keeps facing him until RB_HEED_TIME is up, he is
 * gone or dead, it is hurt or dies, or an insurgency starts; then it is let go.
 */
heed_upkeep(id, bool:alive)
{
	new player = g_heed_with[id];
	if (!alive || !g_active || insurgency() || get_gametime() >= g_heed_until[id]
		|| !is_user_alive(player) || pev_f(id, pev_health) < g_heed_health[id])
	{
		end_heed(id);
		return;
	}
	// held again whenever anything else has cleared its FL_FROZEN, and kept turned to him
	if (!(pev(id, pev_flags) & RB_FL_FROZEN))
	{
		hold_facing(id, player);
	}
	else
	{
		face_toward(id, player);
	}
}

/// Lets a citizen that faced a player go.
end_heed(id)
{
	g_heed_with[id] = 0;
	if (is_user_connected(id))
	{
		set_pev(id, pev_flags, pev(id, pev_flags) & ~RB_FL_FROZEN);
	}
}

bool:insurgency()
{
	return get_pcvar_num(g_cv_insurgency) > 0;
}

/// Whether the insurgency is a siege's: the citizens fight for its two sides (SIEGES, above).
bool:siege_fight()
{
	return get_pcvar_num(g_cv_insurgency) == 2 && !g_no_siege && !g_no_sides && teams_on();
}

/// The side a raised citizen fights for: the one it was dealt in a siege, else the Insurrection.
fights_for(id)
{
	return siege_fight() && g_siege_side[id] ? g_siege_side[id] : RB_TEAM_INSURRECTION;
}

/// The team of a side: the player-made factions share one.
side_team(side)
{
	return side > RB_SIDE_BASE ? RB_TEAM_FACTIONS : side;
}

/// The side somebody is on: his team, or his player-made faction's own on the team those share (0 for none).
side_of(id)
{
	new team = pev(id, pev_team);
	if (team != RB_TEAM_FACTIONS || g_no_sides)
	{
		return team;
	}
	new num = ARP_H9_FactionOf(id);
	return num > 0 ? RB_SIDE_BASE + num : 0;
}

/// The side of a place of siege_deal (town * 2, and 1 more for the holder's): 0 while that town is not in siege.
siege_place_side(place)
{
	return place & 1 ? g_siege_def[place / 2] : g_siege_att[place / 2];
}

/// The sieges as ARP_Siege has them now: true when a town, or a side of one, is not what it was.
bool:sieges_read()
{
	new bool:changed = false;
	g_sieges = 0;
	for (new t = 0; t < RB_TOWNS; t++)
	{
		new att = 0, def = 0;
		if (t < g_town_count && !g_no_siege && !g_no_sides && ARP_H9_SiegeOn(g_town_key[t]))
		{
			att = ARP_H9_SiegeAttacker(g_town_key[t]);
			def = town_holder(t);
			// no such team on this map: that town's siege has no sides
			if (att < 1 || def < 1 || att == def || (g_team_count && max(side_team(att), side_team(def)) > g_team_count))
			{
				att = def = 0;
			}
		}
		if (att != g_siege_att[t] || def != g_siege_def[t])
		{
			g_siege_att[t] = att;
			g_siege_def[t] = def;
			changed = true;
		}
		if (att)
		{
			g_sieges++;
		}
	}
	return changed;
}

/// Once a second, and as a siege raises the citizens: the sieges read, each citizen given its side, and the core and the game library told of it. Between
/// the end of the last siege and the order to stand down they keep what they have.
sieges_tick()
{
	new bool:changed = sieges_read();
	if (siege_fight() && g_sieges)
	{
		siege_deal(changed);
	}
	else if (!siege_fight())
	{
		arrayset(g_siege_place, 0, sizeof(g_siege_place));
	}
	for (new id = 1; id <= g_maxplayers; id++)
	{
		if (g_citizen[id] && is_user_connected(id))
		{
			faction_tell(id);
		}
	}
	siege_towns();
}

/// How many citizens have each place.
siege_counts(count[RB_TOWNS * 2])
{
	for (new id = 1; id <= g_maxplayers; id++)
	{
		if (is_citizen(id) && g_siege_place[id])
		{
			count[g_siege_place[id] - 1]++;
		}
	}
}

/// A citizen gets the place that has the fewest: of two with as many, one of the side it is on already.
siege_give(id, count[RB_TOWNS * 2])
{
	new best = -1;
	for (new p = 0; p < RB_TOWNS * 2; p++)
	{
		new side = siege_place_side(p);
		if (side && (best < 0 || count[p] < count[best] || (count[p] == count[best] && side == g_siege_side[id] && siege_place_side(best) != side)))
		{
			best = p;
		}
	}
	if (best >= 0)
	{
		count[best]++;
		g_siege_place[id] = best + 1;
		siege_side_set(id, siege_place_side(best));
	}
}

/// The citizens dealt out to the sides of the sieges. A citizen keeps its place while that town is in siege; with all (a siege began or ended) only as many
/// keep one as an even share is, and the rest are dealt again.
siege_deal(bool:all)
{
	new count[RB_TOWNS * 2], kept[RB_TOWNS * 2], citizens = 0;
	for (new id = 1; id <= g_maxplayers; id++)
	{
		if (is_citizen(id))
		{
			citizens++;
		}
	}
	new share = (citizens + g_sieges * 2 - 1) / (g_sieges * 2);
	for (new id = 1; id <= g_maxplayers; id++)
	{
		if (!is_citizen(id) || !g_siege_place[id])
		{
			continue;
		}
		new p = g_siege_place[id] - 1, side = siege_place_side(p);
		if (!side || (all && kept[p] >= share))
		{
			g_siege_place[id] = 0;
			continue;
		}
		kept[p]++;
		siege_side_set(id, side);
	}
	siege_counts(count);
	for (new id = 1; id <= g_maxplayers; id++)
	{
		if (is_citizen(id) && !g_siege_place[id])
		{
			siege_give(id, count);
		}
	}
}

/// The side of a citizen. Another team it goes to at the insurgency's pace (may_rise). From one player-made faction to another it stays on the team those share,
/// so a raised one is dressed for the new one here.
siege_side_set(id, side)
{
	new was = g_siege_side[id];
	if (was == side)
	{
		return;
	}
	g_siege_side[id] = side;
	if (!id)
	{
		return;
	}
	faction_tell(id);
	if (was > RB_SIDE_BASE && side > RB_SIDE_BASE && g_insurgent[id] && is_user_alive(id))
	{
		pick_model(id, true, false);
		insurgent_face(id);
	}
}

/// The core (its side, its plaque, the mark over its head) and the game library (who is its teammate on the team the player-made factions share) told of which of
/// them a citizen is, when that changed.
faction_tell(id)
{
	new side = siege_fight() && is_citizen(id) ? g_siege_side[id] : 0;
	new num = side > RB_SIDE_BASE ? side - RB_SIDE_BASE : 0;
	if (num == g_fac_told[id])
	{
		return;
	}
	new title[33];
	title[0] = 0;
	if (num)
	{
		ARP_H9_FactionTitle(num, title, charsmax(title));
	}
	g_fac_told[id] = num;
	ARP_H9_FactionSet(id, num, 0);
	if (num)
	{
		ARP_H9_FactionRank(id, RB_SIEGE_RANK, 0);
	}
	if (cvar_exists("h9_factions"))
	{
		server_cmd("h9_faction %d %d ^"%s^"", id, num, title);
	}
}

/// The model a player-made faction has chosen, one that was loaded with the map (ARP_H9Factions' H9Factions_Model): its length, 0 for none, and out is as it was.
faction_model(num, out[], len)
{
	if (!plugin_runs("ARP_H9Factions.amxx") || callfunc_begin("H9Factions_Model", "ARP_H9Factions.amxx") != 1)
	{
		return 0;
	}
	new name[RB_NAME_LEN];
	name[0] = 0;
	callfunc_push_int(num);
	callfunc_push_array(name, sizeof(name));
	callfunc_push_int(charsmax(name));
	if (callfunc_end() < 1)
	{
		return 0;
	}
	return copy(out, len, name);
}

/// Whether two sides fight each other wherever they meet: the Republic and the Insurrection always, and the two sides of a siege unless they are friends.
bool:sides_fight(a, b)
{
	if (a < 1 || b < 1 || a == b)
	{
		return false;
	}
	if (a + b == RB_TEAM_MSR + RB_TEAM_INSURRECTION)
	{
		return true;
	}
	for (new t = 0; t < g_town_count; t++)
	{
		if (g_siege_att[t] && ((g_siege_att[t] == a && g_siege_def[t] == b) || (g_siege_att[t] == b && g_siege_def[t] == a)))
		{
			return ARP_H9_Relation(a, b) != RB_REL_FRIENDS;
		}
	}
	return false;
}

/// RCBot's number of a side: the first three are their own; a player-made faction has the one it got when it came into the game, RB_SIDE_NOBODY when there is none left.
side_number(side)
{
	if (side <= RB_SIDE_BASE)
	{
		return side > 0 ? side : RB_SIDE_NOBODY;
	}
	new free = -1;
	for (new i = RB_SIDE_FACS - 1; i >= 0; i--)
	{
		if (g_side_fac[i] == side)
		{
			return RB_SIDE_FIRST + i;
		}
		if (!g_side_fac[i])
		{
			free = i;
		}
	}
	if (free < 0)
	{
		return RB_SIDE_NOBODY;
	}
	g_side_fac[free] = side;
	return RB_SIDE_FIRST + free;
}

/// tsrp_roambots_sides for RCBot: "<slot>:<number>" for everybody on the team the player-made factions share, a space between. Written when it changes.
sides_publish()
{
	new out[RB_PAIRS_LEN], len = 0, side[RB_SLOTS];
	out[0] = 0;
	if (teams_on() && !g_no_sides)
	{
		new bool:here[RB_SIDE_FACS];
		for (new id = 1; id <= g_maxplayers; id++)
		{
			side[id] = is_user_connected(id) && pev(id, pev_team) == RB_TEAM_FACTIONS ? side_of(id) : -1;
		}
		for (new i = 0; i < RB_SIDE_FACS; i++)
		{
			for (new id = 1; id <= g_maxplayers && g_side_fac[i] && !here[i]; id++)
			{
				here[i] = side[id] == g_side_fac[i];
			}
			for (new t = 0; t < RB_TOWNS && g_side_fac[i] && !here[i]; t++)
			{
				here[i] = g_siege_att[t] == g_side_fac[i] || g_siege_def[t] == g_side_fac[i];
			}
			if (!here[i])
			{
				g_side_fac[i] = 0;
			}
		}
		for (new id = 1; id <= g_maxplayers; id++)
		{
			if (side[id] >= 0)
			{
				len += formatex(out[len], charsmax(out) - len, "%s%d:%d", len ? " " : "", id, side_number(side[id]));
			}
		}
	}
	if (!equal(out, g_sides_now))
	{
		copy(g_sides_now, charsmax(g_sides_now), out);
		set_pcvar_string(g_cv_sides, out);
	}
}

/// The sides a bot of this side is hostile to, for tsrp_roambots_factions: bit (RCBot's number - 1).
side_bits(side)
{
	new bits = 0;
	for (new s = RB_TEAM_MSR; s <= RB_TEAM_PROLETARIAN; s++)
	{
		if (sides_fight(side, s))
		{
			bits |= team_bit(s);
		}
	}
	for (new t = 0; t < RB_TOWNS; t++)
	{
		for (new k = 0; k < 2; k++)
		{
			new s = k ? g_siege_def[t] : g_siege_att[t];
			if (s > RB_SIDE_BASE && sides_fight(side, s) && side_number(s) != RB_SIDE_NOBODY)
			{
				bits |= team_bit(side_number(s));
			}
		}
	}
	return bits;
}

/// A citizen: a bot of this plugin whose faction is the roaming civilians, the one kind the insurgency changes (FACTIONS, above).
/// A line on a player's screen: a banner in a game that draws H9 VGUI, the stock hud message in any other (h9_vgui.inc)
rb_banner(id, const text[], r, g, b)
{
	h9vgui_notice(id, "rbnote", H9V_NOTICE_BANNER, text, 6.0, 1.0, r, g, b, -1.0, 0.30);
}

bool:is_citizen(id)
{
	return g_citizen[id] && g_faction[id] == RB_FACTION_CITIZEN;
}

/// A bot of the Middle Sea Republic or of the Insurrection (FACTIONS, above).
bool:is_faction_bot(id)
{
	return g_citizen[id] && (g_faction[id] == RB_FACTION_MSR || g_faction[id] == RB_FACTION_INS);
}

/// A living, placed citizen that is not an insurgent yet: one to arm while the insurgency is on. With team play, one that TS does not
/// have on the team it fights for yet (and that has not refused its move RB_TEAM_TRIES times), or, in a siege the Proletarians are in, one that fights for them
/// and has no arms yet.
bool:may_rise(id)
{
	if (!is_citizen(id) || !is_user_alive(id) || g_place_at[id] > 0.0)
	{
		return false;
	}
	if (teams_on())
	{
		new team = rb_team_of(id);
		if (g_ts_team[id] == team)
		{
			return siege_fight() && team == RB_TEAM_PROLETARIAN && !g_insurgent[id];
		}
		return g_ts_team[id] && move_due(id);
	}
	return !g_insurgent[id];
}

/// A living insurgent .civilians has not put down yet: one to put down once the insurgency is off. With team play, a citizen that TS
/// does not have on the Proletarians' team yet, or one that fought for them in a siege.
bool:may_stand_down(id)
{
	if (!is_citizen(id) || !is_user_alive(id))
	{
		return false;
	}
	if (teams_on())
	{
		if (fought_for_pro(id))
		{
			return g_was_alive[id] && g_place_at[id] <= 0.0 && !g_dismissed[id];
		}
		return g_ts_team[id] && g_ts_team[id] != RB_TEAM_PROLETARIAN && move_due(id);
	}
	return g_insurgent[id] && !g_dismissed[id];
}

/// A citizen with arms that fights, or fought, for the Proletarians in a siege: it is on their team already, so no change of team takes its arms.
bool:fought_for_pro(id)
{
	return g_insurgent[id] && g_siege_side[id] == RB_TEAM_PROLETARIAN && g_ts_team[id] == RB_TEAM_PROLETARIAN;
}

/// How many citizens the insurgency still has to change: to arm while it is on, to put down once it is off.
insurgency_due()
{
	new bool:rise = insurgency(), n = 0;
	for (new id = 1; id <= g_maxplayers; id++)
	{
		if (rise ? may_rise(id) : may_stand_down(id))
		{
			n++;
		}
	}
	return n;
}

/// The insurgency's pace (task_pace) set going when it has citizens to change and is not going yet.
/// The seconds between two citizens of the insurgency: tsrp_roambots_pace, at least RB_PACE_LEAST.
Float:pace_step()
{
	new Float:step = get_pcvar_float(g_cv_pace);
	return step < RB_PACE_LEAST ? RB_PACE_LEAST : step;
}

pace_insurgency()
{
	if (g_active && !task_exists(RB_TASK_PACE) && insurgency_due() > 0)
	{
		set_task(pace_step(), "task_pace", RB_TASK_PACE, "", 0, "b");
	}
}

/*
 * The insurgency's pace, every tsrp_roambots_pace seconds while it has work: the next citizen, in slot
 * order, takes up arms (the insurgency on) or is put down (off). It stops once none is left; a
 * citizen back on its feet later is dressed and armed as it is placed (dress).
 */
public task_pace()
{
	if (change_taken())
	{
		// the flow of new bots took this frame: the next beat
		return;
	}
	new bool:rise = insurgency();
	for (new id = 1; g_active && id <= g_maxplayers; id++)
	{
		if (rise && may_rise(id) && siege_out_of_sight(id, true))
		{
			rise_up(id);
			return;
		}
		if (!rise && may_stand_down(id) && siege_out_of_sight(id, false))
		{
			stand_down(id);
			return;
		}
	}
	remove_task(RB_TASK_PACE);
}

/// A citizen takes up arms: out of any talk, then dressed and armed as an insurgent.
rise_up(id)
{
	if (g_talk_with[id])
	{
		end_talk(id);
	}
	if (g_heed_with[id])
	{
		end_heed(id);
	}
	if (teams_on() && g_ts_team[id] != rb_team_of(id))
	{
		// it changes sides first: TS takes it out of play, and it comes back armed, as its new side's (dress)
		move_bot(id, rb_team_of(id));
		return;
	}
	make_insurgent(id);
}

/*
 * An insurgent put down by .civilians: TS's own suicide, which TS carries out a second later, and
 * a death that leaves nothing on the ground (insurgent_down). It comes back a citizen. With team play it
 * changes sides instead: TS takes it out of play with its arms taken from it (nothing is thrown down),
 * and it comes back a citizen of the Proletarians' team; one that is on it already (fought_for_pro) is put down as without team play.
 */
stand_down(id)
{
	if (teams_on() && !fought_for_pro(id))
	{
		if (move_bot(id, RB_TEAM_PROLETARIAN))
		{
			g_dismissed[id] = true;
			g_n_disarmed++;
		}
		return;
	}
	g_dismissed[id] = true;
	user_kill(id, 1);
	g_n_disarmed++;
}

/*
 * TEAM PLAY (TEAMS, above). Whether it runs: arp_teamplay_on, which ARP_TS sets once TS reports Apollo RP's three teams.
 */
bool:teams_on()
{
	return g_cv_teams_on && get_pcvar_num(g_cv_teams_on) > 0;
}

/// The kind of bot a new bot is (FACTIONS, above): a bot of the Middle Sea Republic or of the Insurrection while that faction has fewer than
/// it wants (kinds_wanted; only while team play runs), else a citizen.
new_faction(id)
{
	new have[RB_KINDS], want[RB_KINDS], pending;
	kinds_wanted(count_bots(have, pending, id), want);
	if (have[RB_FACTION_MSR] < want[RB_FACTION_MSR])
	{
		return RB_FACTION_MSR;
	}
	if (have[RB_FACTION_INS] < want[RB_FACTION_INS])
	{
		return RB_FACTION_INS;
	}
	return RB_FACTION_CITIZEN;
}

/// The team a bot of this faction is on at this moment, while team play runs: a citizen is a Proletarian, and of the Insurrection while an insurgency
/// lasts, or in a siege of the side it fights for; a bot of the Middle Sea Republic is on its team, a bot of the Insurrection on its. 0 for a bot that is none of ours.
rb_team_of(id)
{
	switch (g_faction[id])
	{
		case RB_FACTION_CITIZEN:
		{
			return insurgency() ? side_team(fights_for(id)) : RB_TEAM_PROLETARIAN;
		}
		case RB_FACTION_MSR:
		{
			return RB_TEAM_MSR;
		}
		case RB_FACTION_INS:
		{
			return RB_TEAM_INSURRECTION;
		}
	}
	return 0;
}

/// The TeamNames message of TS (its list of teams, sent to a joining player and to everybody after every team change), hooked once the game has registered it.
hook_teamnames()
{
	if (!g_msg_teamnames)
	{
		g_msg_teamnames = get_user_msgid("TeamNames");
		if (g_msg_teamnames)
		{
			register_message(g_msg_teamnames, "msg_teamnames");
		}
	}
}

/// The number of a team from its name in TS's list: its place there (1 the first), 0 for a name that is not in it, an empty one, or while the list is not known.
team_by_name(const name[])
{
	if (!name[0])
	{
		return 0;
	}
	for (new i = 0; i < g_team_count; i++)
	{
		if (equali(name, g_team_names[i]))
		{
			return i + 1;
		}
	}
	return 0;
}

/// TS's list of teams as the status line shows it: the names in the order of the numbers, or that it is not known yet.
teams_text(out[], len)
{
	out[0] = 0;
	for (new i = 0; i < g_team_count; i++)
	{
		if (i)
		{
			add(out, len, ";");
		}
		add(out, len, g_team_names[i]);
	}
	if (!out[0])
	{
		copy(out, len, "not known yet");
	}
}

/// TS's list of teams, in the order of their numbers: the teams the slots are in are read against it again.
public msg_teamnames(msgid, dest, ent)
{
	new count = get_msg_arg_int(1);
	if (count > RB_TEAMS)
	{
		count = RB_TEAMS;
	}
	g_team_count = count;
	for (new i = 0; i < count; i++)
	{
		get_msg_arg_string(2 + i, g_team_names[i], RB_TEAM_NAME_LEN - 1);
	}
	for (new id = 1; id <= g_maxplayers; id++)
	{
		g_ts_team[id] = team_by_name(g_ts_name[id]);
	}
	return PLUGIN_CONTINUE;
}

/// What TS says of a player's team (TeamInfo, sent at a join and at every change): the place of the team's name in TS's list, 0 for a name that is not in it.
public msg_teaminfo(msgid, dest, ent)
{
	new who = get_msg_arg_int(1);
	if (who < 1 || who > g_maxplayers)
	{
		return PLUGIN_CONTINUE;
	}
	get_msg_arg_string(2, g_ts_name[who], RB_TEAM_NAME_LEN - 1);
	g_ts_team[who] = team_by_name(g_ts_name[who]);
	return PLUGIN_CONTINUE;
}

/// A bot's team field (what RCBot compares) set to the team of its faction: the team, or 0 for a bot that is none of ours. A citizen that waits to rise (siege_waits) is a Proletarian.
team_field(id)
{
	new want = siege_waits(id) ? RB_TEAM_PROLETARIAN : rb_team_of(id);
	if (want && pev(id, pev_team) != want)
	{
		set_pev(id, pev_team, want);
		g_team_wrote[id] = true;
	}
	return want;
}

/// A bot's team: its team field kept on the team of its faction and, with move, its team in TS moved to that team. A bot that has just
/// joined is out of play (TS holds it in spectate until its respawn time is up) on whatever team TS gave it by the count of players, and is
/// moved at no cost. A living citizen that is on the team of the citizens or of the insurgents, or that a siege has raised, is moved by the insurgency's pace (rise_up,
/// stand_down); a living bot on any other team spawned before it was seen, and is moved now at the cost of its respawn. With team play
/// off, a team field this plugin wrote is taken back. True when a move is due now (and, with move, was asked).
bool:team_upkeep(id, bool:move)
{
	if (!teams_on())
	{
		if (g_team_wrote[id])
		{
			set_pev(id, pev_team, 0);
			g_team_wrote[id] = false;
		}
		return false;
	}
	new want = team_field(id);
	if (!want || !g_ts_team[id] || g_ts_team[id] == want)
	{
		return false;
	}
	if (is_user_alive(id))
	{
		// a Proletarian one on the Insurrection's team in peace (a name in the wrong colour) is the exception: it is moved to its own
		new bool:stray = want == RB_TEAM_PROLETARIAN && g_ts_team[id] == RB_TEAM_INSURRECTION && !g_insurgent[id] && !siege_fight();
		if (!stray && is_citizen(id) && (g_ts_team[id] == RB_TEAM_INSURRECTION || g_ts_team[id] == RB_TEAM_PROLETARIAN || g_insurgent[id] || siege_fight()))
		{
			return false;
		}
	}
	else if (pev(id, pev_iuser1) == 0)
	{
		// a body TS still holds
		return false;
	}
	if (!move_due(id))
	{
		return false;
	}
	if (move)
	{
		move_bot(id, want);
	}
	return true;
}

/// Every citizen's team field set at once (.insurgency, .civilians): RCBot reads it at every look at a player, so no citizen is ever set on
/// a player of the team it is now on, however long the pace takes to move them all.
teams_sync_now()
{
	if (!teams_on())
	{
		return;
	}
	for (new id = 1; id <= g_maxplayers; id++)
	{
		if (g_citizen[id] && is_user_connected(id))
		{
			team_field(id);
		}
	}
}

/// Whether a move for this bot may be asked now: not within RB_TEAM_RETRY of the last, and not after RB_TEAM_TRIES that did not take.
bool:move_due(id)
{
	return g_team_tries[id] < RB_TEAM_TRIES && get_gametime() >= g_team_try_at[id];
}

/*
 * jointeam for a bot, as TS's own client sends it. It runs in the game at once and TS's TeamInfo comes back before it returns. TS takes
 * the bot out of play for its respawn time and RCBot respawns it; it comes back as the new team's (dress). True when TS has it on the
 * team; a move that did not take is asked again (move_due).
 */
bool:move_bot(id, team)
{
	if (!move_due(id))
	{
		return false;
	}
	g_team_try_at[id] = get_gametime() + RB_TEAM_RETRY;
	new idx[4];
	num_to_str(team, idx, charsmax(idx));
	engclient_cmd(id, "jointeam", idx);
	change_made();
	if (g_ts_team[id] != team)
	{
		g_n_team_failed++;
		if (++g_team_tries[id] == RB_TEAM_TRIES)
		{
			log_amx("[ROAMBOTS] jointeam %d did not take for citizen %d (TS says team %d): it stays there.", team, id, g_ts_team[id]);
		}
		return false;
	}
	g_team_tries[id] = 0;
	g_n_team_moved++;
	return true;
}

/*
 * An insurgent, or an armed bot of a faction, has just died, and TS has thrown its whole arsenal to the ground
 * (TSDropWeaponsOnDeath). What is left of it is the gun in its hands -- whose world model is its
 * player model's, "models/w_" for "models/p_" -- or, with tsrp_roambots_insurgent_drop 0 or after
 * .civilians, nothing.
 */
insurgent_down(id)
{
	new keep[RB_MODEL_LEN];
	keep[0] = 0;
	if (!g_dismissed[id] && get_pcvar_num(g_cv_ins_drop) > 0)
	{
		copy(keep, charsmax(keep), g_held[id]);
		new at = containi(keep, "/p_");
		if (at == -1)
		{
			keep[0] = 0;
		}
		else
		{
			keep[at + 1] = 'w';
		}
	}
	g_dismissed[id] = false;
	new n = take_thrown(id, keep);
	if (get_pcvar_num(g_cv_debug))
	{
		log_amx("[ROAMBOTS] %s %d died: %d of its weapons taken off the ground (the one to leave: %s).",
			is_faction_bot(id) ? (g_faction[id] == RB_FACTION_MSR ? "Middle Sea Republic bot" : "Insurrection bot") : "insurgent", id, n, keep[0] ? keep : "none");
	}
}

/// An insurgent: the insurgent version of its face, and -- once in each life -- the insurgents' weapons; in a siege the face and the weapons of the side it fights for.
make_insurgent(id)
{
	insurgent_face(id);
	if (!g_insurgent[id])
	{
		g_insurgent[id] = true;
		arm_with(id, fights_for(id) == RB_TEAM_MSR ? g_cv_msr_weapons : g_cv_ins_weapons);
		g_n_armed++;
	}
}

/// A faction's bot, once in each life: the Republic's weapons (tsrp_roambots_msr_weapons) or the Insurrection's (tsrp_roambots_insurgent_weapons).
arm_faction(id)
{
	if (g_armed[id])
	{
		return;
	}
	g_armed[id] = true;
	arm_with(id, g_faction[id] == RB_FACTION_MSR ? g_cv_msr_weapons : g_cv_ins_weapons);
	g_n_farmed++;
}

/// The insurgent version of a citizen's face, from the pairs; a face with none is kept.
insurgent_face(id)
{
	insurgent_pair(id);
	// written also for a face with no pair, which keeps its own: dress did not write it
	write_model(id);
}

/// A citizen's pick changed for its insurgent version; one with no pair stays. In a siege for a face of the side it fights for (SIEGES, above).
insurgent_pair(id)
{
	new side = fights_for(id);
	if (side == RB_TEAM_PROLETARIAN)
	{
		return;
	}
	if (side == RB_TEAM_MSR)
	{
		// one it joined with stays
		refresh_faction_models(0);
		for (new i = 0; i < g_fmodel_count[0]; i++)
		{
			if (equali(g_model_pick[id], g_fmodels[0][i]))
			{
				return;
			}
		}
		for (new i = force_list(RB_TEAM_MSR) - 1; i >= 0; i--)
		{
			if (equali(g_model_pick[id], g_force_models[RB_TEAM_MSR][i]))
			{
				return;
			}
		}
		pick_faction_model(id, true, false, 0);
		return;
	}
	if (side > RB_SIDE_BASE && faction_model(side - RB_SIDE_BASE, g_model_pick[id], RB_NAME_LEN - 1))
	{
		return;
	}
	refresh_insurgent_models();
	for (new i = 0; i < g_ins_count; i++)
	{
		if (equali(g_model_pick[id], g_ins_from[i]))
		{
			copy(g_model_pick[id], RB_NAME_LEN - 1, g_ins_to[i]);
			return;
		}
	}
}

/// The insurgent face pairs ("civilian:insurgent", ";" between), parsed again only when their cvar changes.
refresh_insurgent_models()
{
	new now[RB_LIST_LEN];
	get_pcvar_string(g_cv_ins_models, now, charsmax(now));
	if (g_ins_parsed && equal(now, g_ins_models_from))
	{
		return;
	}
	g_ins_parsed = true;
	copy(g_ins_models_from, charsmax(g_ins_models_from), now);
	g_ins_count = 0;
	new piece[2 * RB_NAME_LEN], rest[RB_LIST_LEN], carry[RB_LIST_LEN], from[RB_NAME_LEN], to[RB_NAME_LEN], path[96];
	copy(rest, charsmax(rest), now);
	while (rest[0] && g_ins_count < RB_INS_MAX)
	{
		strtok(rest, piece, charsmax(piece), carry, charsmax(carry), ';', 1);
		copy(rest, charsmax(rest), carry);
		trim(piece);
		if (!piece[0])
		{
			continue;
		}
		strtok(piece, from, charsmax(from), to, charsmax(to), ':', 1);
		trim(from);
		trim(to);
		if (!from[0] || !to[0])
		{
			continue;
		}
		formatex(path, charsmax(path), "models/player/%s/%s.mdl", to, to);
		if (!file_exists(path))
		{
			log_amx("[ROAMBOTS] insurgent model %s is not installed (%s): %s keeps its own face.", to, path, from);
			continue;
		}
		copy(g_ins_from[g_ins_count], RB_NAME_LEN - 1, from);
		copy(g_ins_to[g_ins_count++], RB_NAME_LEN - 1, to);
	}
}

/*
 * A list of weapons (tsrp_roambots_insurgent_weapons, tsrp_roambots_msr_weapons): "id:magazines" pairs, "," between, as
 * the match mode's class lines (TS weapon ids, tsconst.inc), given as ts_matchmode arms a player
 * (give_class_weapons): back to front, so the first one listed -- the primary -- is given last and
 * TS leaves it in hand, with room for each set before it is given, and the primary given once
 * more if TS refused it. RCBot fights with the weapon in hand, so the primary is then selected
 * ("weapon_<id>", TS's own select) if it is not held already. ts_giveweapon takes its figure as
 * single rounds, so a gun's spare is set again in magazines once it is in hand (fw_prethink: TS
 * tells a gun's clip only then, some frames after this); a grenade's or a
 * knife's figure is how many it carries.
 */
arm_with(id, pcv)
{
	new list[RB_LIST_LEN], rest[RB_LIST_LEN], carry[RB_LIST_LEN], piece[16], sid[8], sclips[8];
	new wpns[RB_INS_WEAPONS], mags[RB_INS_WEAPONS], count = 0;
	get_pcvar_string(pcv, list, charsmax(list));
	copy(rest, charsmax(rest), list);
	while (rest[0] && count < RB_INS_WEAPONS)
	{
		strtok(rest, piece, charsmax(piece), carry, charsmax(carry), ',', 1);
		copy(rest, charsmax(rest), carry);
		trim(piece);
		if (!piece[0])
		{
			continue;
		}
		strtok(piece, sid, charsmax(sid), sclips, charsmax(sclips), ':', 1);
		new wpn = str_to_num(sid), clips = str_to_num(sclips);
		if (wpn < 1 || wpn > RB_TSW_LAST || clips < 0)
		{
			continue;
		}
		wpns[count] = wpn;
		mags[count++] = clips;
	}

	new clip, ammo, mode, extra;
	new bool:given[RB_INS_WEAPONS];
	for (new i = count - 1; i >= 0; i--)
	{
		// TS refuses a weapon its carried-weight count has no room for; raised before each give,
		// as the match mode does
		ts_setuserslots(id, 999);
		new gave = ts_giveweapon(id, wpns[i], mags[i], 0);
		if (!gave && i == 0)
		{
			// the primary, given last and so the one TS is likeliest to refuse: once more
			ts_setuserslots(id, 999);
			gave = ts_giveweapon(id, wpns[i], mags[i], 0);
		}
		if (!gave)
		{
			continue;
		}
		given[i] = true;
	}

	// A BOT'S AMMUNITION starts with these
	g_guns[id] = 0;
	for (new i = 0; i < count; i++)
	{
		if (given[i] && is_gun(wpns[i]))
		{
			g_gun[id][g_guns[id]] = wpns[i];
			g_gun_mags[id][g_guns[id]] = mags[i];
			g_gun_spare[id][g_guns[id]++] = 0;
		}
	}
	g_reload_at[id] = g_dry_at[id] = g_refill_at[id] = get_gametime();
	g_dry_reads[id] = g_dry_changes[id] = 0;

	if (count > 0 && ts_getuserwpn(id, clip, ammo, mode, extra) != wpns[0])
	{
		take_gun(id, wpns[0]);
	}
}

/// Whether a TS weapon id is a gun, whose spare comes in magazines (not a grenade, knife, katana or the briefcase).
bool:is_gun(wpn)
{
	switch (wpn)
	{
		case TSW_M61GRENADE, TSW_CKNIFE, TSW_C4, TSW_KATANA, TSW_SKNIFE, TSW_TKNIFE:
		{
			return false;
		}
	}
	return true;
}

/*
 * .insurgency and .civilians in chat (INSURGENCY, above), for a player with the admin flags of
 * tsrp_roambots_admin_flag (empty: anyone), on a roleplay map whose citizens are out and whose
 * mapconfig leaves tsrp_roambots_commands on.
 */
public hook_say(id)
{
	new args[32];
	read_args(args, charsmax(args));
	remove_quotes(args);
	trim(args);

	if ((g_active || g_adv_map) && get_cvar_num("arp_h9_follow") > 0)
	{
		if (equali(args, ".unstick"))
		{
			cmd_follow_off(id);
			return PLUGIN_HANDLED;
		}
		if (equali(args, ".follow") || equali(args, ".squad"))
		{
			cmd_follow(id);
			return PLUGIN_HANDLED;
		}
		if (equali(args, ".unfollow") || equali(args, ".dismiss"))
		{
			cmd_unfollow(id);
			return PLUGIN_HANDLED;
		}
	}

	new bool:rise = equali(args, ".insurgency") != 0;
	if (g_adv_map || (!rise && !equali(args, ".civilians")))
	{
		return PLUGIN_CONTINUE;
	}
	cmd_insurgency(id, rise);
	return PLUGIN_HANDLED;
}

cmd_insurgency(id, bool:rise)
{
	if (!is_user_connected(id))
	{
		return;
	}
	new flag[8];
	get_pcvar_string(g_cv_admin_flag, flag, charsmax(flag));
	trim(flag);
	if (flag[0] && !(get_user_flags(id) & read_flags(flag)))
	{
		client_print(id, print_chat, "[CITY] Only an admin can %s.", rise ? "start an insurgency" : "end the insurgency");
		return;
	}
	if (get_pcvar_num(g_cv_commands) <= 0)
	{
		client_print(id, print_chat, "[CITY] .insurgency and .civilians are switched off on this map.");
		return;
	}
	if (!g_active)
	{
		client_print(id, print_chat, "[CITY] There are no citizens on this map.");
		return;
	}
	new name[32];
	get_user_name(id, name, charsmax(name));
	if (insurgency_set(rise, name))
	{
		return;
	}
	if (rise)
	{
		client_print(id, print_chat, "[CITY] The citizens are insurgents already. .civilians ends it.");
	}
	else
	{
		client_print(id, print_chat, "[CITY] The citizens are civilians already.");
	}
}

/// The insurgency on (rise) or off, by whom the log names: every citizen's team field at once, then the pace; the log line and the
/// line to every player. siege: on for the sides of the sieges (SIEGES, above). False, and nothing changed, when it is on, or off, already.
bool:insurgency_set(bool:rise, const by[], bool:siege = false)
{
	if (rise == insurgency())
	{
		return false;
	}
	new bool:was_siege = siege_fight();
	g_siege_quiet = was_siege && equal(by, "siege") != 0;
	if (rise && siege)
	{
		set_pcvar_num(g_cv_insurgency, 2);
		sieges_tick();
		teams_sync_now();
		// RCBot reads the switch and the lists together: they are right in the same frame
		factions_publish();
		new n = insurgency_due();
		pace_insurgency();
		log_amx("[ROAMBOTS] %s raised the citizens of %s for the sides of %d siege%s: %d take up arms, one every %.2f seconds.",
			by, g_mapname, g_sieges, g_sieges == 1 ? "" : "s", n, pace_step());
		client_print(0, print_chat, "[CITY] The citizens are taking up arms, for both sides of the siege.");
	}
	else if (rise)
	{
		set_pcvar_num(g_cv_insurgency, 1);
		teams_sync_now();
		new n = insurgency_due();
		pace_insurgency();
		log_amx("[ROAMBOTS] %s started an insurgency on %s: %d citizens take up arms, one every %.2f seconds.",
			by, g_mapname, n, pace_step());
		client_print(0, print_chat, "[CITY] Insurgency! The citizens are taking up arms.");
	}
	else
	{
		set_pcvar_num(g_cv_insurgency, 0);
		sieges_tick();
		teams_sync_now();
		factions_publish();
		new n = insurgency_due();
		pace_insurgency();
		log_amx("[ROAMBOTS] %s ended the insurgency on %s: %d insurgents put down, one every %.2f seconds, to come back as citizens.",
			by, g_mapname, n, pace_step());
		client_print(0, print_chat, was_siege ? "[CITY] The citizens lay down their arms." : "[CITY] The insurgency is over: the citizens lay down their arms.");
	}
	return true;
}

/*
 * tsrp_roambots_insurgency_set <2|1|0> [who] (server command): the insurgency on (a number above 0) or off, as .insurgency and
 * .civilians switch it, without their admin flag and tsrp_roambots_commands; who is the name the log gives ("the server" when
 * none). 2: for the sides of the sieges (SIEGES, above), the same as 1 without team play or with no town in siege. Apollo RP's siege sends
 * it with "siege".
 */
public cmd_insurgency_set()
{
	if (!g_rp_map || !g_active)
	{
		server_print("[ROAMBOTS] no citizens run on this map: the insurgency is not changed.");
		return PLUGIN_HANDLED;
	}
	new arg[8], by[32];
	read_argv(1, arg, charsmax(arg));
	read_argv(2, by, charsmax(by));
	if (!by[0])
	{
		copy(by, charsmax(by), "the server");
	}
	new bool:rise = str_to_num(arg) > 0, bool:siege = false;
	if (str_to_num(arg) == 2 && teams_on())
	{
		sieges_read();
		siege = g_sieges > 0;
	}
	if (!insurgency_set(rise, by, siege))
	{
		if (rise)
		{
			server_print("[ROAMBOTS] the citizens are insurgents already.");
		}
		else
		{
			server_print("[ROAMBOTS] the citizens are civilians already.");
		}
	}
	return PLUGIN_HANDLED;
}

/*
 * HOSTILITY (HOSTILITY ENDS WITH THE LIFE, above). g_host_hurt[citizen][player] is when that player
 * last hurt that citizen, 0.0 when he has not in this life of both. It mirrors what RCBot holds for
 * the citizens, which is the player behind pev dmg_inflictor when a citizen's health falls.
 */
hostile_reset()
{
	for (new c = 0; c < RB_SLOTS; c++)
	{
		for (new p = 0; p < RB_SLOTS; p++)
		{
			g_host_hurt[c][p] = 0.0;
		}
		g_c_health[c] = 0.0;
		g_replace_due[c] = false;
		g_p_seen[c] = false;
		g_p_alive[c] = false;
		g_p_team[c] = 0;
		g_p_class[c] = 0;
	}
}

/// The real player behind what hurt a citizen -- the entity itself, or whoever owns it (a grenade, a
/// thrown blade) -- or 0: the world, a bot, nobody alive.
hostile_attacker(ent)
{
	if (ent < 1 || !pev_valid(ent))
	{
		return 0;
	}
	new who = ent;
	if (who > g_maxplayers)
	{
		who = pev(ent, pev_owner);
	}
	if (who < 1 || who > g_maxplayers || !is_user_connected(who) || is_user_bot(who) || !is_user_alive(who))
	{
		return 0;
	}
	return who;
}

/// A living citizen, every frame: a fall in its health is the last damage's player (when there is one) hurting it.
hostile_citizen_frame(id)
{
	new Float:hp = pev_f(id, pev_health);
	new Float:was = g_c_health[id];
	g_c_health[id] = hp;
	if (was > 0.0 && hp < was)
	{
		g_hurt_at[id] = get_gametime();
	}
	if (was <= 0.0 || hp >= was || get_pcvar_num(g_cv_defend) <= 0)
	{
		return;
	}
	new who = hostile_attacker(pev(id, pev_dmg_inflictor));
	if (!who)
	{
		return;
	}
	if ((is_faction_bot(id) || siege_fight()) && teams_on() && side_of(who) == side_of(id))
	{
		// a faction's bot, and a citizen in a siege, takes no one of its own side for an attacker (RCBot's rule, HOSTILITY OF THE FACTIONS)
		return;
	}
	if (g_host_hurt[id][who] <= 0.0)
	{
		g_n_host_set++;
		if (get_pcvar_num(g_cv_debug))
		{
			new cname[RB_NAME_LEN], pname[RB_NAME_LEN];
			get_user_name(id, cname, charsmax(cname));
			get_user_name(who, pname, charsmax(pname));
			log_amx("[ROAMBOTS] citizen %d (%s) is hostile to player %d (%s): he hurt it.", id, cname, who, pname);
		}
	}
	g_host_hurt[id][who] = get_gametime();
}

/// A citizen back on its feet: nobody has hurt this life.
hostile_new_life(id)
{
	for (new p = 1; p <= g_maxplayers; p++)
	{
		if (g_host_hurt[id][p] > 0.0)
		{
			g_host_hurt[id][p] = 0.0;
			g_n_host_ended++;
		}
	}
	g_replace_due[id] = false;
	g_c_health[id] = pev_f(id, pev_health);
}

/// A citizen that is no longer one (kicked, or a real player now).
hostile_citizen_gone(id)
{
	for (new p = 1; p <= g_maxplayers; p++)
	{
		g_host_hurt[id][p] = 0.0;
	}
	g_replace_due[id] = false;
	g_c_health[id] = 0.0;
}

/// A real player, every frame: a new life, a new team or a new class ends the hostility of the citizens against him
/// (pev team and pev playerclass change only where something writes them).
hostile_player_frame(id)
{
	new bool:alive = is_user_alive(id) != 0;
	new team = pev(id, pev_team);
	new pclass = pev(id, pev_playerclass);
	if (!g_p_seen[id])
	{
		g_p_seen[id] = true;
		g_p_alive[id] = alive;
		g_p_team[id] = team;
		g_p_class[id] = pclass;
		return;
	}
	if (team != g_p_team[id] || pclass != g_p_class[id])
	{
		g_p_team[id] = team;
		g_p_class[id] = pclass;
		hostile_end(id, "changed team or class", true);
	}
	if (alive && !g_p_alive[id])
	{
		hostile_end(id, "is back on his feet", true);
	}
	g_p_alive[id] = alive;
}

/// A slot is being emptied (FM_ClientDisconnect: AMXX's own disconnect forward does not run on every engine).
public fw_client_disconnect(id)
{
	if (id < 1 || id > g_maxplayers)
	{
		return FMRES_IGNORED;
	}
	hostile_end(id, "left the server", false);
	hostile_citizen_gone(id);
	targets_off(id);
	if (g_fac_told[id])
	{
		// the slot may be a player's next; the game library forgets it by itself
		g_fac_told[id] = 0;
		ARP_H9_FactionSet(id, 0, 0);
	}
	if (g_law_by[id])
	{
		law_end(g_law_by[id]);
	}
	law_end(id);
	hunt_over(id, RB_FACTION_NONE);
	follow_over(id);
	for (new side = 0; side < 2; side++)
	{
		g_hunt_on[id][side] = false;
		g_hunt_wave[id][side] = -1;
	}
	g_halt_ready[id] = 0.0;
	g_seize_ready[id] = 0.0;
	g_p_seen[id] = false;
	g_p_alive[id] = false;
	g_ts_team[id] = 0;
	g_ts_name[id][0] = 0;
	return FMRES_IGNORED;
}

/*
 * Ends every citizen's hostility toward a player and, with act and tsrp_rb_forget_cmd, tells RCBot
 * (1) or replaces each citizen that was hostile to him (2). Returns how many citizens were hostile.
 */
hostile_end(player, const why[], bool:act)
{
	new n = 0;
	new bool:replace = act && g_active && get_pcvar_num(g_cv_forget_cmd) == 2;
	for (new c = 1; c <= g_maxplayers; c++)
	{
		if (g_host_hurt[c][player] > 0.0)
		{
			g_host_hurt[c][player] = 0.0;
			n++;
			if (replace && g_citizen[c] && is_user_connected(c))
			{
				replace_citizen(c);
			}
		}
	}
	if (!n)
	{
		return 0;
	}
	g_n_host_ended += n;
	if (get_pcvar_num(g_cv_debug))
	{
		new pname[RB_NAME_LEN];
		get_user_name(player, pname, charsmax(pname));
		log_amx("[ROAMBOTS] player %d (%s) %s: %d citizen(s) hostile to him in the record ended%s.", player, pname, why, n,
			act ? "" : " (nothing to tell RCBot)");
	}
	if (act)
	{
		forget_player(player);
	}
	return n;
}

/// Once a second: a record row older than tsrp_roambots_defend_time since the last blow is over (RCBot has let him go by then).
hostile_expire()
{
	new Float:limit = get_pcvar_float(g_cv_defend_time);
	if (limit <= 0.0)
	{
		limit = RB_DEFEND_TIME_DEFAULT;
	}
	new bool:forgive = get_pcvar_num(g_cv_forgive) > 0;
	new bool:replace = forgive && get_pcvar_num(g_cv_forget_cmd) == 2;
	new Float:now = get_gametime();
	for (new p = 1; p <= g_maxplayers; p++)
	{
		new bool:ended = false;
		for (new c = 1; c <= g_maxplayers; c++)
		{
			if (g_host_hurt[c][p] > 0.0 && now - g_host_hurt[c][p] > limit)
			{
				g_host_hurt[c][p] = 0.0;
				g_n_host_ended++;
				ended = true;
				if (replace && g_citizen[c] && is_user_connected(c))
				{
					replace_citizen(c);
				}
			}
		}
		if (ended)
		{
			if (get_pcvar_num(g_cv_debug))
			{
				log_amx("[ROAMBOTS] player %d: a citizen was not hurt by him for %.0f seconds, so its record of him ended.", p, limit);
			}
			if (forgive)
			{
				forget_player(p);
			}
		}
	}
}

/// "rcbot roamforget <player>" (tsrp_rb_forget_cmd 1): every citizen that holds him for its attacker drops him. An RCBot
/// build without the command prints that it does not exist.
forget_player(player)
{
	if (!g_active || get_pcvar_num(g_cv_forget_cmd) != 1)
	{
		return;
	}
	server_cmd("rcbot roamforget %d", player);
	g_n_forget_cmds++;
}

/// tsrp_rb_forget_cmd 2: a citizen that was hostile to a player is to leave (replace_flush sends it away).
replace_citizen(c)
{
	g_replace_due[c] = true;
}

/// Once a second: each citizen due to leave goes when no real player has it in sight (as cmd_unstick waits); keep_count brings in another.
replace_flush()
{
	for (new c = 1; c <= g_maxplayers; c++)
	{
		if (!g_replace_due[c])
		{
			continue;
		}
		if (!g_citizen[c] || !is_user_connected(c))
		{
			g_replace_due[c] = false;
			continue;
		}
		if (is_user_alive(c) && seen_by_person(c))
		{
			continue;
		}
		g_replace_due[c] = false;
		g_n_replaced++;
		if (get_pcvar_num(g_cv_debug))
		{
			log_amx("[ROAMBOTS] citizen %d is sent away and replaced.", c);
		}
		server_cmd("kick #%d", get_user_userid(c));
		forget(c);
	}
}

/// tsrp_rb_forgive_seconds above 0 is tsrp_roambots_defend_time (RCBot reads it once a second); at 0 the setting is what it was.
forgive_sync()
{
	new secs = get_pcvar_num(g_cv_forgive);
	if (secs <= 0)
	{
		forgive_restore();
		return;
	}
	if (!g_df_set)
	{
		g_df_set = true;
		g_df_saved = get_pcvar_float(g_cv_defend_time);
	}
	if (get_pcvar_float(g_cv_defend_time) != float(secs))
	{
		set_pcvar_float(g_cv_defend_time, float(secs));
	}
}

/// tsrp_roambots_defend_time as it was before tsrp_rb_forgive_seconds.
forgive_restore()
{
	if (!g_df_set)
	{
		return;
	}
	g_df_set = false;
	set_pcvar_float(g_cv_defend_time, g_df_saved);
}

/// amx_roamhostile: the plugin's record of which citizen is hostile to which player, and when it ends.
public cmd_hostile(id, level, cid)
{
	if (!cmd_access(id, level, cid, 1))
	{
		return PLUGIN_HANDLED;
	}

	console_print(id, "[ROAMBOTS] %s %s: hostility on %s.", PLUGIN, VERSION, g_mapname);
	if (!g_rp_map)
	{
		console_print(id, "  not a roleplay map (the plugin does nothing here)");
		return PLUGIN_HANDLED;
	}

	new Float:limit = get_pcvar_float(g_cv_defend_time);
	if (limit <= 0.0)
	{
		limit = RB_DEFEND_TIME_DEFAULT;
	}
	new how[40];
	switch (get_pcvar_num(g_cv_forget_cmd))
	{
		case 1: copy(how, charsmax(how), "rcbot roamforget");
		case 2: copy(how, charsmax(how), "the citizen is replaced");
		default: copy(how, charsmax(how), "nothing beyond RCBot's own rules");
	}
	console_print(id, "  the plugin's record, inferred from a citizen's health and the inflictor of its last damage; RCBot's own is not readable from here");
	console_print(id, "  RCBot ends it itself at the player's death and after defend_time only in an rcbot_mm.dll built from the CHANGE 8 source with tsrp_roambots_defend_time");
	console_print(id, "  defend %d  defend_time %.0f s  forgive %d s  insurgency %d (team %d: while it lasts every such player is hostile to every citizen)  at a new life: %s",
		get_pcvar_num(g_cv_defend), limit, get_pcvar_num(g_cv_forgive), get_pcvar_num(g_cv_insurgency),
		get_pcvar_num(g_cv_ins_team), how);

	new cname[RB_NAME_LEN], pname[RB_NAME_LEN], rows = 0;
	new Float:now = get_gametime();
	for (new c = 1; c <= g_maxplayers; c++)
	{
		if (!g_citizen[c] || !is_user_connected(c))
		{
			continue;
		}
		for (new p = 1; p <= g_maxplayers; p++)
		{
			if (g_host_hurt[c][p] <= 0.0 || !is_user_connected(p))
			{
				continue;
			}
			get_user_name(c, cname, charsmax(cname));
			get_user_name(p, pname, charsmax(pname));
			new Float:ago = now - g_host_hurt[c][p];
			new Float:remain = limit - ago;
			console_print(id, "  citizen #%2d %-20s -> player #%2d %-20s  last hurt %.1f s ago, %s  ends at his next life, or in %.0f s",
				c, cname, p, pname, ago, is_user_alive(p) ? "alive" : "dead", remain < 0.0 ? 0.0 : remain);
			rows++;
		}
	}
	if (!rows)
	{
		console_print(id, "  no citizen is hostile to any player.");
	}
	return PLUGIN_HANDLED;
}

/// amx_roambots: what the plugin is doing on this map, and how often each part has run.
public cmd_status(id, level, cid)
{
	if (!cmd_access(id, level, cid, 1))
	{
		return PLUGIN_HANDLED;
	}

	console_print(id, "[ROAMBOTS] %s %s: map %s, %s.", PLUGIN, VERSION, g_mapname,
		g_rp_map ? "a roleplay map" : "not a roleplay map (the plugin does nothing here)");
	if (!g_rp_map)
	{
		return PLUGIN_HANDLED;
	}

	new models[RB_LIST_LEN];
	get_pcvar_string(g_cv_models, models, charsmax(models));
	console_print(id, "  tsrp_roambots %d  active %d  count %d  reserve %d  weapons %d  god %d  speed %d  pause %d",
		get_pcvar_num(g_cv_on), get_pcvar_num(g_cv_active), get_pcvar_num(g_cv_count), reserve_slots(),
		get_pcvar_num(g_cv_weapons), get_pcvar_num(g_cv_god), get_pcvar_num(g_cv_speed), get_pcvar_num(g_cv_pause));
	console_print(id, "  models %s (%d installed), names %d women / %d men / %d either, %d spots in %d districts, maxplayers %d",
		models, g_model_count, g_name_count[RB_FEMALE], g_name_count[RB_MALE], g_name_count[RB_NEUTRAL],
		g_spot_count, g_district_count, g_maxplayers);
	console_print(id, "  ticks %d  postthink %d  joins asked %d  adopted %d  sent away %d",
		g_n_ticks, g_n_postthink, g_n_joins_asked, g_n_adopted, g_n_sent_away);
	console_print(id, "  spawns %d  placed %d  place failed %d  pickups refused %d  dropped %d  swept %d  model writes %d",
		g_n_spawns, g_n_placed, g_n_place_failed, g_n_touch_refused, g_n_dropped, g_n_swept, g_n_model_writes);
	new flag[8];
	get_pcvar_string(g_cv_admin_flag, flag, charsmax(flag));
	console_print(id, "  defend %d (%d s)  talk %d pct within %d  murmurs %d installed  insurgency %d (team %d, drop %d)  commands %d (flag %s)",
		get_pcvar_num(g_cv_defend), get_pcvar_num(g_cv_defend_time), get_pcvar_num(g_cv_talk),
		get_pcvar_num(g_cv_talk_range), g_murmur_count, get_pcvar_num(g_cv_insurgency), get_pcvar_num(g_cv_ins_team),
		get_pcvar_num(g_cv_ins_drop), get_pcvar_num(g_cv_commands), flag[0] ? flag : "none");
	console_print(id, "  unstick asked %d  seen, so waited %d  moved %d  talks %d  murmurs %d  armed %d  put down %d%s",
		g_n_unstick_asked, g_n_unstick_seen, g_n_unstuck, g_n_talks, g_n_murmurs, g_n_armed, g_n_disarmed,
		task_exists(RB_TASK_PACE) ? "  (the insurgency's pace is running)" : "");
	console_print(id, "  thrown guns left on the ground because TS had slowed them %d", g_n_left_slowed);
	console_print(id, "  footing (arp_h9_npc_footing) %s, moved out of deep water %d; spread (arp_h9_npc_spread) %s over %d towns, moved %d",
		footing_on() ? "on" : "off", g_n_dried, spread_on() ? "on" : "off", g_spread_towns, g_n_spread);
	new tlist[256];
	teams_text(tlist, charsmax(tlist));
	console_print(id, "  team play: %s (arp_teamplay_on %d), TS's teams %s, citizens moved between teams %d, moves that did not take %d",
		teams_on() ? "on" : "off", g_cv_teams_on ? get_pcvar_num(g_cv_teams_on) : 0, tlist, g_n_team_moved, g_n_team_failed);
	console_print(id, "  +use: %s, cooldown %d s, murmured to players %d",
		get_pcvar_num(g_cv_use) > 0 ? "on" : "off", get_pcvar_num(g_cv_use_cooldown), g_n_heeds);
	console_print(id, "  hostility: marked %d  ended %d  roamforget sent %d  citizens replaced %d  (amx_roamhostile)",
		g_n_host_set, g_n_host_ended, g_n_forget_cmds, g_n_replaced);
	factions_status(id);
	console_print(id, "  joined finished %d  set on a player %d  halts %d  searched %d  refused %d  seizures %d  weapons taken %d  (ARP_H9Wanted %s)",
		g_n_finished, g_n_targets, g_n_halts, g_n_searched, g_n_refused, g_n_seizes, g_n_seized, g_law_runs ? "runs" : "does not run");
	console_print(id, "  tsrp_roambots_targets: %s  tsrp_roambots_walkup: %s", g_targets_now[0] ? g_targets_now : "(empty)", g_walkup_now[0] ? g_walkup_now : "(empty)");

	new name[RB_NAME_LEN], Float:at[3], live[RB_NAME_LEN];
	for (new c = 1; c <= g_maxplayers; c++)
	{
		if (!g_citizen[c] || !is_user_connected(c))
		{
			continue;
		}
		get_user_name(c, name, charsmax(name));
		pev(c, pev_origin, at);
		new d = district_at(at);
		new buf = engfunc(EngFunc_GetInfoKeyBuffer, c);
		live[0] = 0;
		engfunc(EngFunc_InfoKeyValue, buf, "model", live, charsmax(live));
		console_print(id, "  #%2d %-20s %-20s %-6s %-12s %5d %5d %5d  speed %d  faction %d team %d (TS %d)%s%s", c, name, live,
			is_user_alive(c) ? "alive" : "dead", d >= 0 ? g_district[d] : "-",
			floatround(at[0]), floatround(at[1]), floatround(at[2]), floatround(vector_speed(c)),
			g_faction[c], pev(c, pev_team), g_ts_team[c],
			g_insurgent[c] ? "  insurgent" : "", g_talk_with[c] ? "  talking" : (g_heed_with[c] ? "  facing a player" : ""));
	}
	return PLUGIN_HANDLED;
}

Float:vector_speed(id)
{
	new Float:v[3];
	pev(id, pev_velocity, v);
	return floatsqroot(v[0] * v[0] + v[1] * v[1]);
}

/*
 * FACTIONS (above): the faces of a faction's list (l 0 the Middle Sea Republic's, tsrp_roambots_msr_models; 1 the Insurrection's,
 * tsrp_roambots_ins_models), parsed again only when its cvar changes, each with its gender as the citizens' list has it.
 */
refresh_faction_models(l)
{
	new now[RB_LIST_LEN];
	get_pcvar_string(l == 0 ? g_cv_msr_models : g_cv_insbot_models, now, charsmax(now));
	if (g_fmodels_parsed[l] && equal(now, g_fmodels_from[l]))
	{
		return;
	}
	g_fmodels_parsed[l] = true;
	copy(g_fmodels_from[l], charsmax(g_fmodels_from[]), now);
	g_fmodel_count[l] = 0;
	new piece[RB_NAME_LEN], rest[RB_LIST_LEN], carry[RB_LIST_LEN], path[96];
	copy(rest, charsmax(rest), now);
	while (rest[0] && g_fmodel_count[l] < RB_MODELS_MAX)
	{
		strtok(rest, piece, charsmax(piece), carry, charsmax(carry), ';', 1);
		copy(rest, charsmax(rest), carry);
		trim(piece);
		if (!piece[0])
		{
			continue;
		}
		new gender = RB_NEUTRAL, colon = contain(piece, ":");
		if (colon >= 0)
		{
			new tag = tolower(piece[colon + 1]);
			gender = (tag == 'f') ? RB_FEMALE : ((tag == 'm') ? RB_MALE : RB_NEUTRAL);
			piece[colon] = 0;
		}
		formatex(path, charsmax(path), "models/player/%s/%s.mdl", piece, piece);
		if (!file_exists(path))
		{
			log_amx("[ROAMBOTS] model %s of the %s's bots is not installed (%s): left out.", piece,
				l == 0 ? "Middle Sea Republic" : "Insurrection", path);
			continue;
		}
		g_fmodel_gender[l][g_fmodel_count[l]] = gender;
		copy(g_fmodels[l][g_fmodel_count[l]++], RB_NAME_LEN - 1, piece);
	}
}

/*
 * A face for a faction's bot from its faction's list, written to its "model" key as pick_model writes a citizen's: with same_gender one of
 * its own gender (a new life, so its name still fits), else any, and it takes that face's gender. A faction whose list has no installed
 * model wears the citizens' faces. While Apollo RP forces the factions' models, model_now gives it one of that list instead. list: 0 the Republic's, 1 the
 * Insurrection's, -1 its own faction's.
 */
pick_faction_model(id, bool:same_gender, bool:store = true, list = -1)
{
	new l = list >= 0 ? list : (g_faction[id] == RB_FACTION_MSR ? 0 : 1);
	refresh_faction_models(l);
	if (!g_fmodel_count[l])
	{
		pick_model(id, same_gender, store);
		return;
	}
	new pool[RB_MODELS_MAX], n = 0;
	for (new i = 0; i < g_fmodel_count[l]; i++)
	{
		if (!same_gender || g_fmodel_gender[l][i] == g_gender[id])
		{
			pool[n++] = i;
		}
	}
	if (!n)
	{
		if (store)
		{
			write_model(id);   // no other face of its gender: it keeps the one it has
		}
		return;
	}
	new pick = pool[random_num(0, n - 1)];
	copy(g_model_pick[id], RB_NAME_LEN - 1, g_fmodels[l][pick]);
	g_gender[id] = g_fmodel_gender[l][pick];
	if (store)
	{
		write_model(id);
	}
}

/// An Apollo RP config file of this map: configs/arp/maps/<map>/<name>, else configs/arp/<name> (where ARP_FileOpen looks). False for none.
bool:arp_map_file(const name[], out[], len)
{
	new cfgdir[64];
	get_configsdir(cfgdir, charsmax(cfgdir));
	formatex(out, len, "%s/arp/maps/%s/%s", cfgdir, g_mapname, name);
	if (file_exists(out))
	{
		return true;
	}
	formatex(out, len, "%s/arp/%s", cfgdir, name);
	return file_exists(out) != 0;
}

/*
 * PATROL (above): the towns, the [town <key>] sections of the map's siege.ini (ARP_Siege's), in its order, with the zone each names (its zone
 * line, else its name), then each zone's box from the map's zones.ini (ARP_Zones'). No siege.ini: no towns, and the factions' bots go anywhere.
 */
load_towns()
{
	g_town_count = 0;
	new path[160];
	if (!arp_map_file("siege.ini", path, charsmax(path)))
	{
		return;
	}
	new f = fopen(path, "rt");
	if (!f)
	{
		return;
	}
	new line[256], word[32], value[RB_ZONE_NAME], inner[64], t = -1;
	new bool:zoned[RB_TOWNS];
	while (!feof(f))
	{
		fgets(f, line, charsmax(line));
		trim(line);
		if (!line[0] || line[0] == ';')
		{
			continue;
		}
		word[0] = 0;
		value[0] = 0;
		if (line[0] == '[')
		{
			t = -1;
			copy(inner, charsmax(inner), line[1]);
			new close = contain(inner, "]");
			if (close >= 0)
			{
				inner[close] = 0;
			}
			parse(inner, word, charsmax(word), value, charsmax(value));
			if (equali(word, "town") && value[0] && g_town_count < RB_TOWNS)
			{
				t = g_town_count++;
				copy(g_town_key[t], RB_TOWN_KEY - 1, value);
				g_town_zone[t][0] = 0;
				g_town_boxed[t] = false;
				zoned[t] = false;
			}
			continue;
		}
		if (t < 0)
		{
			continue;
		}
		parse(line, word, charsmax(word), value, charsmax(value));
		if (equali(word, "zone") && value[0])
		{
			copy(g_town_zone[t], RB_ZONE_NAME - 1, value);
			zoned[t] = true;
		}
		else if (equali(word, "name") && value[0] && !zoned[t])
		{
			copy(g_town_zone[t], RB_ZONE_NAME - 1, value);
		}
	}
	fclose(f);
	if (g_town_count)
	{
		load_zone_boxes();
	}
}

/*
 * The boxes of the towns' zones: zones.ini, a zone's name on a line, then a block in braces with its two corners, "boundaries1" and
 * "boundaries2", each "x y z". A town whose zone has no box has no place in the patrol.
 */
load_zone_boxes()
{
	new path[160];
	if (!arp_map_file("zones.ini", path, charsmax(path)))
	{
		log_amx("[ROAMBOTS] no zones.ini for %s: the towns have no boxes, and the factions' bots go anywhere.", g_mapname);
		return;
	}
	new f = fopen(path, "rt");
	if (!f)
	{
		return;
	}
	new line[160], a[48], b[64], name[RB_ZONE_NAME], sx[16], sy[16], sz[16];
	new Float:b1[3], Float:b2[3], bool:inside, bool:have1, bool:have2;
	name[0] = 0;
	while (!feof(f))
	{
		fgets(f, line, charsmax(line));
		trim(line);
		if (!line[0] || line[0] == ';' || (line[0] == '/' && line[1] == '/'))
		{
			continue;
		}
		if (line[0] == '{')
		{
			inside = true;
			have1 = false;
			have2 = false;
			continue;
		}
		if (line[0] == '}')
		{
			if (inside && have1 && have2)
			{
				zone_box(name, b1, b2);
			}
			inside = false;
			continue;
		}
		a[0] = 0;
		b[0] = 0;
		parse(line, a, charsmax(a), b, charsmax(b));
		if (!inside)
		{
			copy(name, charsmax(name), a);
			continue;
		}
		new bool:first = equali(a, "boundaries1") != 0;
		if (!first && !equali(a, "boundaries2"))
		{
			continue;
		}
		sx[0] = 0;
		sy[0] = 0;
		sz[0] = 0;
		parse(b, sx, charsmax(sx), sy, charsmax(sy), sz, charsmax(sz));
		if (!sz[0])
		{
			continue;
		}
		if (first)
		{
			b1[0] = str_to_float(sx);
			b1[1] = str_to_float(sy);
			b1[2] = str_to_float(sz);
			have1 = true;
		}
		else
		{
			b2[0] = str_to_float(sx);
			b2[1] = str_to_float(sy);
			b2[2] = str_to_float(sz);
			have2 = true;
		}
	}
	fclose(f);
}

/// A zone's box given to every town that names that zone.
zone_box(const name[], const Float:b1[3], const Float:b2[3])
{
	for (new t = 0; t < g_town_count; t++)
	{
		if (!equali(g_town_zone[t], name))
		{
			continue;
		}
		for (new k = 0; k < 3; k++)
		{
			g_town_min[t][k] = floatmin(b1[k], b2[k]);
			g_town_max[t][k] = floatmax(b1[k], b2[k]);
		}
		g_town_boxed[t] = true;
	}
}

/// The town whose box holds a point (the first, in siege.ini's order); -1 for none.
town_at(const Float:at[3])
{
	for (new t = 0; t < g_town_count; t++)
	{
		if (g_town_boxed[t] && at[0] >= g_town_min[t][0] && at[0] <= g_town_max[t][0] && at[1] >= g_town_min[t][1] && at[1] <= g_town_max[t][1]
			&& at[2] >= g_town_min[t][2] && at[2] <= g_town_max[t][2])
		{
			return t;
		}
	}
	return -1;
}

/*
 * The places a faction's bot may be put in a town (PATROL, above): RCBot's own waypoints of the map (rcbot\waypoints\ts\<map>.rcw beside the
 * game folder: a header of 52 bytes, the count at byte 16, then 16 bytes a waypoint, its flags and x y z), those that RCBot would send a roamer
 * to (RB_WPT_NOT), RB_WPT_RISE over the waypoint. Grouped by town; those outside every town (town -1) and the paths are the HUNTERS'.
 */
load_waypoints()
{
	g_wpt_count = 0;
	arrayset(g_wpt_in, 0, RB_TOWNS);
	new path[128];
	formatex(path, charsmax(path), "../rcbot/waypoints/ts/%s.rcw", g_mapname);
	new f = fopen(path, "rb");
	if (!f)
	{
		log_amx("[ROAMBOTS] no %s: the factions' bots are placed as the citizens are.", path);
		return;
	}
	new version, count;
	fseek(f, 8, SEEK_SET);
	fread(f, version, BLOCK_INT);
	fseek(f, 16, SEEK_SET);
	fread(f, count, BLOCK_INT);
	if (version != 4 || count < 0 || count > RB_WPTS_MAX)
	{
		log_amx("[ROAMBOTS] %s is not an RCBot waypoint file of version 4 with at most %d waypoints (version %d, %d waypoints): not read.",
			path, RB_WPTS_MAX, version, count);
		fclose(f);
		return;
	}
	fseek(f, 52, SEEK_SET);
	new flags, x, y, z, Float:at[3];
	static place[RB_WPTS_MAX];   // where each waypoint of the file is in g_wpt, -1 for nowhere
	arrayset(place, -1, RB_WPTS_MAX);
	for (new i = 0; i < count; i++)
	{
		if (!fread(f, flags, BLOCK_INT) || !fread(f, x, BLOCK_INT) || !fread(f, y, BLOCK_INT) || !fread(f, z, BLOCK_INT))
		{
			break;
		}
		if (flags & RB_WPT_NOT)
		{
			continue;
		}
		at[0] = Float:x;
		at[1] = Float:y;
		at[2] = Float:z + RB_WPT_RISE;
		g_wpt[g_wpt_count][0] = at[0];
		g_wpt[g_wpt_count][1] = at[1];
		g_wpt[g_wpt_count][2] = at[2];
		g_wpt_town[g_wpt_count] = town_at(at);
		place[i] = g_wpt_count++;
	}
	load_ways(f, count, place);
	fclose(f);

	new run = 0;
	for (new t = 0; t < g_town_count; t++)
	{
		g_wpt_first[t] = run;
		g_wpt_in[t] = 0;
		for (new s = 0; s < g_wpt_count; s++)
		{
			if (g_wpt_town[s] == t)
			{
				g_wpt_by_town[run++] = s;
				g_wpt_in[t]++;
			}
		}
	}
}

/// The paths of RCBot's file, after its waypoints: for each waypoint the number of paths from it and the waypoints they lead to, 2 bytes each. Those
/// between two waypoints of g_wpt are kept, backwards.
load_ways(f, count, const place[])
{
	static from[RB_WAYS_MAX], to[RB_WAYS_MAX];
	new n = 0, paths, end, bool:ok = true;
	for (new i = 0; i < count && ok; i++)
	{
		ok = fread(f, paths, BLOCK_SHORT) > 0;
		for (new k = 0; k < paths && ok; k++)
		{
			ok = fread(f, end, BLOCK_SHORT) > 0;
			if (ok && n < RB_WAYS_MAX && end >= 0 && end < count && place[i] >= 0 && place[end] >= 0)
			{
				from[n] = place[i];
				to[n++] = place[end];
			}
		}
	}

	arrayset(g_way_first, 0, sizeof g_way_first);
	for (new w = 0; w < n; w++)
	{
		g_way_first[to[w] + 1]++;
	}
	for (new s = 0; s < RB_WPTS_MAX; s++)
	{
		g_way_first[s + 1] += g_way_first[s];
	}
	// each path goes to the end of its group, whose start comes down to its place so
	for (new w = 0; w < n; w++)
	{
		g_way[--g_way_first[to[w] + 1]] = from[w];
	}
	for (new s = 0; s < RB_WPTS_MAX; s++)
	{
		g_way_first[s] = g_way_first[s + 1];
	}
	g_way_first[RB_WPTS_MAX] = n;
	g_way_count = n;
}

/// How many of the waypoints lie in a town.
waypoints_in_towns()
{
	new n = 0;
	for (new t = 0; t < g_town_count; t++)
	{
		n += g_wpt_in[t];
	}
	return n;
}

/// The faction (team) that holds a town: ARP_Siege's word, the Middle Sea Republic's without ARP_Siege.
town_holder(t)
{
	return g_no_siege ? RB_TEAM_MSR : ARP_H9_TownHolder(g_town_key[t]);
}

/// The towns a faction (team) holds, those with a box: bit t for town t.
held_towns(team)
{
	new mask = 0;
	for (new t = 0; t < g_town_count; t++)
	{
		if (g_town_boxed[t] && town_holder(t) == team)
		{
			mask |= (1 << t);
		}
	}
	return mask;
}

/// Whether any town is in siege (ARP_Siege; never without it).
bool:siege_any()
{
	return !g_no_siege && ARP_H9_SiegeAny() > 0;
}

/// A side's bit in tsrp_roambots_factions, by RCBot's number of it (side_number): 1 the Middle Sea Republic, 2 the Insurrection, 4 the Proletarians.
team_bit(team)
{
	return 1 << (team - 1);
}

/*
 * A faction's bot just back on its feet (or stuck) is put in a town its faction holds (PATROL, above), the one with the fewest of its
 * faction's bots, at one of RCBot's waypoints there that is clear (spot_clear: out of every real player's way on the first tries); a faction
 * that holds no town has the whole city, and its bot is put in whichever town has the fewest of them. False, and it is placed as a citizen
 * is, for a citizen, with tsrp_roambots_patrol 0, when no town has such waypoints, or when no clear one is found.
 */
bool:place_faction(id)
{
	if (!is_faction_bot(id) || get_pcvar_num(g_cv_patrol) <= 0 || !g_wpt_count)
	{
		return false;
	}
	new mask = held_towns(rb_team_of(id));
	if (!mask)
	{
		// every town, also one a player-made faction holds
		mask = (1 << g_town_count) - 1;
	}
	new counts[RB_TOWNS], Float:o[3];
	for (new c = 1; c <= g_maxplayers; c++)
	{
		if (c == id || !g_citizen[c] || g_faction[c] != g_faction[id] || !is_user_alive(c))
		{
			continue;
		}
		pev(c, pev_origin, o);
		new t = town_at(o);
		if (t >= 0)
		{
			counts[t]++;
		}
	}
	new target = -1, start = random_num(0, g_town_count - 1);
	for (new k = 0; k < g_town_count; k++)
	{
		new t = (start + k) % g_town_count;
		if (!(mask & (1 << t)) || g_wpt_in[t] < 1)
		{
			continue;
		}
		if (target < 0 || counts[t] < counts[target])
		{
			target = t;
		}
	}
	if (target < 0)
	{
		return false;
	}
	for (new pass = 0; pass < 2; pass++)
	{
		for (new tries = 0; tries < RB_PLACE_TRIES; tries++)
		{
			new s = g_wpt_by_town[g_wpt_first[target] + random_num(0, g_wpt_in[target] - 1)];
			if (!spot_clear(g_wpt[s], id, pass == 0))
			{
				continue;
			}
			move_to(id, g_wpt[s]);
			g_n_fplaced++;
			if (get_pcvar_num(g_cv_debug))
			{
				log_amx("[ROAMBOTS] %s bot %d placed in %s (%d %d %d).", g_faction[id] == RB_FACTION_MSR ? "Middle Sea Republic" : "Insurrection",
					id, g_town_zone[target], floatround(g_wpt[s][0]), floatround(g_wpt[s][1]), floatround(g_wpt[s][2]));
			}
			return true;
		}
	}
	g_n_fplace_failed++;
	return false;
}

/// tsrp_roambots_town_boxes for RCBot: each town's box, "x1 y1 z1 x2 y2 z2", ";" between, in siege.ini's order (a town with no box: all 0). A town in siege with a front is its front
/// (THE PLACES OF A SIEGE): it is nobody's but the two sides' then. Written when it changes.
towns_publish()
{
	new out[RB_TOWNS * 72], len = 0, Float:lo[3], Float:hi[3];
	new bool:fronts = g_sieges > 0 && places_on() && !siege_all();
	for (new t = 0; t < g_town_count; t++)
	{
		lo = g_town_min[t];
		hi = g_town_max[t];
		if (fronts && g_siege_att[t] && g_front_on[t])
		{
			lo = g_front_min[t];
			hi = g_front_max[t];
		}
		len += formatex(out[len], charsmax(out) - len, "%s%d %d %d %d %d %d", t ? ";" : "",
			floatround(lo[0]), floatround(lo[1]), floatround(lo[2]), floatround(hi[0]), floatround(hi[1]), floatround(hi[2]));
	}
	if (!equal(out, g_boxes_now))
	{
		copy(g_boxes_now, charsmax(g_boxes_now), out);
		set_pcvar_string(g_cv_town_boxes, out);
	}
}

/*
 * tsrp_roambots_factions for RCBot, once a second and when a bot of ours goes: "<slot>:<hostile>:<towns>" for each faction's bot, a space
 * between (HOSTILITY OF THE FACTIONS, PATROL, above), and for each citizen while they fight for the sides of a siege. hostile is the sides it is hostile
 * to (side_bits): the Republic's bot the Insurrection, the Insurrection's bot the Republic, and who is on the other side of a siege. towns is the towns its faction holds (bit t),
 * 0 with tsrp_roambots_patrol 0 and for a citizen, and for a bot in a siege that town (siege_bits). tsrp_roambots_sides goes first (sides_publish). A hunter is hostile to no team and keeps to no town (HUNTERS). Written only when it changes; empty without team play.
 */
factions_publish()
{
	sides_publish();
	towns_publish();
	new out[RB_FACTIONS_LEN], len = 0;
	if (teams_on())
	{
		new bool:fight = siege_fight();
		new bits_msr = side_bits(RB_TEAM_MSR), bits_ins = side_bits(RB_TEAM_INSURRECTION);
		new bool:patrol = get_pcvar_num(g_cv_patrol) > 0;
		new towns_msr = patrol ? held_towns(RB_TEAM_MSR) : 0;
		new towns_ins = patrol ? held_towns(RB_TEAM_INSURRECTION) : 0;
		for (new id = 1; id <= g_maxplayers; id++)
		{
			if (fight && is_citizen(id) && is_user_connected(id))
			{
				len += formatex(out[len], charsmax(out) - len, "%s%d:%d:%d", len ? " " : "", id, siege_waits(id) ? 0 : side_bits(fights_for(id)), siege_bits(id));
				continue;
			}
			if (!is_faction_bot(id) || !is_user_connected(id))
			{
				continue;
			}
			if (g_hunts[id])
			{
				len += formatex(out[len], charsmax(out) - len, "%s%d:0:0", len ? " " : "", id);
				continue;
			}
			new bool:msr = g_faction[id] == RB_FACTION_MSR;
			len += formatex(out[len], charsmax(out) - len, "%s%d:%d:%d", len ? " " : "", id,
				msr ? bits_msr : bits_ins, siege_town(id) >= 0 ? siege_bits(id) : (msr ? towns_msr : towns_ins));
		}
	}
	if (!equal(out, g_factions_now))
	{
		copy(g_factions_now, charsmax(g_factions_now), out);
		set_pcvar_string(g_cv_factions, out);
	}
}

/// The cvars RCBot reads for the factions emptied: no bot of a faction, no towns.
factions_clear()
{
	g_factions_now[0] = 0;
	set_pcvar_string(g_cv_factions, "");
	g_sides_now[0] = 0;
	set_pcvar_string(g_cv_sides, "");
	g_boxes_now[0] = 0;
	set_pcvar_string(g_cv_town_boxes, "");
	g_targets_now[0] = 0;
	set_pcvar_string(g_cv_targets, "");
	g_walkup_now[0] = 0;
	set_pcvar_string(g_cv_walkup, "");
	g_follow_now[0] = 0;
	set_pcvar_string(g_cv_follow, "");
	g_next_wait = false;
	set_pcvar_string(g_cv_next_name, "");
	set_pcvar_string(g_cv_next_face, "");
	set_pcvar_string(g_cv_next_team, "");
}

/*
 * SET ON A PLAYER. A bot fights one player, whatever team either is on, until one of the two dies or leaves: RCBot reads the pairs in
 * tsrp_roambots_targets (rcbot-patch CHANGE 20). So does a bot somebody shoved (h9_shovemod, tsrp_roambots_shove), and a bot of the Republic
 * whose order a player walked away from (STOP AND SEARCH). A citizen fights with its hands, a faction's bot with its weapons.
 * A shove by somebody of the bot's own side is none to fight over, except among Proletarians, who are no faction (shove_is_attack).
 * A bot is let off a player who joins its own faction; putting on a disguise ends no fight (targets_check).
 */
target_set(bot, player)
{
	if (g_talk_with[bot])
	{
		end_talk(bot);
	}
	if (g_heed_with[bot])
	{
		end_heed(bot);
	}
	law_end(bot);
	if (g_target[bot] != player)
	{
		g_target[bot] = player;
		g_for_shove[bot] = false;
		g_target_side[bot] = side_real(player);
		g_n_targets++;
		if (get_pcvar_num(g_cv_debug))
		{
			log_amx("[ROAMBOTS] bot %d is set on player %d.", bot, player);
		}
	}
	pairs_publish();
}

/// Every bot that was set on a player is let off him.
targets_off(player)
{
	new bool:any = false;
	for (new id = 1; id <= g_maxplayers; id++)
	{
		if (g_target[id] == player)
		{
			g_target[id] = 0;
			any = true;
		}
	}
	if (any)
	{
		pairs_publish();
	}
}

/// The side somebody is taken for, as the patrols judge him (ARP_H9Wanted's H9Law_Side): 1 the Republic, 2 the Insurrection, 3 the Proletarians, above
/// 100 a player-made faction, and for who is disguised the side he passes for. Without that plugin his team. 0 without team play.
side_seen(id)
{
	if (!teams_on())
	{
		return 0;
	}
	return g_law_runs ? law_ask("H9Law_Side", id) : pev(id, pev_team);
}

/// The side somebody is on, whatever he passes for.
side_real(id)
{
	if (!teams_on())
	{
		return 0;
	}
	return g_law_runs ? law_ask("H9Law_Side", id, 1) : pev(id, pev_team);
}

/// Once a second: a bot set on a player who has changed to the bot's own faction since is let off him; a hunter goes by his stars alone.
targets_check()
{
	new bool:any = false;
	for (new id = 1; id <= g_maxplayers; id++)
	{
		if (!g_target[id] || g_hunts[id])
		{
			continue;
		}
		new side = side_real(g_target[id]);
		if (side == g_target_side[id])
		{
			continue;
		}
		g_target_side[id] = side;
		if (side && side != RB_TEAM_PROLETARIAN && side == side_real(id) && !(g_by_wanted[id] && law_ask("H9Law_OnSight", g_target[id], rb_team_of(id))))
		{
			if (get_pcvar_num(g_cv_debug))
			{
				log_amx("[ROAMBOTS] bot %d is let off player %d: he is of its side now.", id, g_target[id]);
			}
			g_target[id] = 0;
			any = true;
		}
	}
	if (any)
	{
		pairs_publish();
	}
}

/// Whether a bot takes this player's shove for an attack: not from its own faction. Proletarians are no faction, and without team play there are no sides.
bool:shove_is_attack(bot, player)
{
	new side = side_seen(bot);
	return !side || side == RB_TEAM_PROLETARIAN || side != side_seen(player);
}

/// h9_shovemod's word that a player has just shoved somebody. With tsrp_roambots_shove a bot of this plugin takes it for an attack, a hunter never; 1 when it does.
public tsrp_roambots_shoved(bot, player)
{
	if (!g_active || get_pcvar_num(g_cv_shove) <= 0 || bot < 1 || bot > g_maxplayers || player < 1 || player > g_maxplayers || !g_citizen[bot] || g_hunts[bot]
		|| g_citizen[player] || !is_user_alive(bot) || !is_user_alive(player) || is_user_bot(player) || !shove_is_attack(bot, player))
	{
		return 0;
	}
	new bool:already = g_target[bot] == player;
	// one shove is only a push (tsrp_roambots_shoves 2): the same player's next one within a minute is an attack
	new Float:now = get_gametime();
	if (!already && get_pcvar_num(g_cv_shoves) > 1 && (g_pushed_by[bot] != get_user_userid(player) || now - g_pushed_at[bot] > 60.0))
	{
		g_pushed_by[bot] = get_user_userid(player);
		g_pushed_at[bot] = now;
		return 0;
	}
	g_pushed_by[bot] = 0;
	target_set(bot, player);
	if (!already)
	{
		g_for_shove[bot] = g_host_hurt[bot][player] <= 0.0;
	}
	return 1;
}

/// ARP_H9Wanted asks as a player strikes a bot (arp_h9_accident): whether it fights him already.
public tsrp_roambots_onhim(bot, player)
{
	return g_active && bot >= 1 && bot <= g_maxplayers && player >= 1 && player <= g_maxplayers && (g_target[bot] == player || g_host_hurt[bot][player] > 0.0);
}

/// ARP_H9Wanted asks as a bot dies: whether it fought this player because he had shoved it, who had not hurt it before (arp_h9_selfdefence).
public tsrp_roambots_fights(bot, player)
{
	return g_active && bot >= 1 && bot <= g_maxplayers && player >= 1 && g_citizen[bot] && g_target[bot] == player && g_for_shove[bot];
}

/// The three lists RCBot reads, "<bot>:<player>" with a space between: whom each bot is set on, to whom one is on its way, and with whom it goes. Written when
/// they change.
pairs_publish()
{
	new set[RB_PAIRS_LEN], walk[RB_PAIRS_LEN], with[RB_PAIRS_LEN], a = 0, b = 0, c = 0;
	for (new id = 1; id <= g_maxplayers; id++)
	{
		if (g_follow[id])
		{
			c += formatex(with[c], charsmax(with) - c, "%s%d:%d", c ? " " : "", id, g_follow[id]);
		}
		if (g_target[id] && is_user_connected(g_target[id]) && cloaked(g_target[id]))
		{
			continue;   // it goes after him again when he is seen
		}
		if (g_target[id])
		{
			a += formatex(set[a], charsmax(set) - a, "%s%d:%d", a ? " " : "", id, g_target[id]);
		}
		else if (g_law[id] == RB_LAW_GO)
		{
			b += formatex(walk[b], charsmax(walk) - b, "%s%d:%d", b ? " " : "", id, g_law_with[id]);
		}
	}
	if (!equal(set, g_targets_now))
	{
		copy(g_targets_now, charsmax(g_targets_now), set);
		set_pcvar_string(g_cv_targets, set);
	}
	if (!equal(walk, g_walkup_now))
	{
		copy(g_walkup_now, charsmax(g_walkup_now), walk);
		set_pcvar_string(g_cv_walkup, walk);
	}
	if (!equal(with, g_follow_now))
	{
		copy(g_follow_now, charsmax(g_follow_now), with);
		set_pcvar_string(g_cv_follow, with);
	}
}

/*
 * STOP AND SEARCH, while team play runs, with no insurgency and no siege, and with Apollo RP's ARP_H9Wanted, which knows the law (who may be
 * stopped, licences, contraband, fines, cuffs); this plugin has the bots do it.
 *
 * The soldiers of a town are its law: with arp_h9_town_law 1 (H9Law_Town) a player in a town the Insurrection holds is stopped by bots of the Insurrection
 * and not by the Republic's, and nobody's stop him where a player-made faction holds it. Everywhere else it is the Republic's.
 *
 * A bot of the law stops a player within tsrp_roambots_halt_range of it who is of neither the Republic nor the Insurrection,
 * with a chance of tsrp_roambots_halt percent in each second, and the same player not again for tsrp_roambots_halt_again seconds. It says so and
 * faces him. He has RB_LAW_GRACE seconds to come to a stand; who then stays within RB_LAW_STEP of where he stood for tsrp_roambots_halt_time
 * seconds is searched, fined for what he may not carry (with ARP_H9Wanted's arp_h9_law_take 1 it is taken from him too), and free to go. Who
 * walks away is attacked (SET ON A PLAYER).
 *
 * With tsrp_roambots_seize 1 a bot of the law that sees a Proletarian within tsrp_roambots_seize_range hold a weapon that no licence of
 * his covers orders him to stand, walks up to him, cuffs him, takes that weapon, fines him and takes the cuffs off. With arp_h9_law_take 1 it
 * searches him instead, whether he still holds the weapon or has put it away, and he is not stopped for a search for tsrp_roambots_halt_again
 * seconds either. Who runs (RB_LAW_FLEE from where he stood) is attacked; one it does not reach in RB_LAW_GIVE_UP seconds is let be.
 *
 * What it says is in the chat at once. Aloud (law_say) a line waits for the one before it, and is dropped when it has waited RB_LAW_STALE
 * seconds or when the matter has ended otherwise meanwhile (law_hush).
 *
 * A player whom its faction attacks on sight (ARP_H9Wanted's H9Law_OnSight) is not stopped, searched or cuffed. When his bounty gets that high
 * while a bot sees to him, that is over at once, the cuffs come off, and it opens fire.
 *
 * The bot is hurt, dies or leaves, or he does: it is over at once, and cuffs it put on him come off.
 */
#define RB_LAW_GRACE 2.0
#define RB_LAW_STEP 100.0
#define RB_LAW_FLEE 450.0
#define RB_LAW_GIVE_UP 25.0
#define RB_LAW_REACH 100.0
#define RB_LAW_TAKE_AFTER 2.5
#define RB_LAW_FREE_AFTER 5.0
#define RB_LAW_CALM 8.0
#define RB_LAW_SEIZE_AGAIN 30.0
#define RB_LAW_HEARD 700.0
#define RB_LAW_STALE 6

/// Whether a plugin is in the list and runs: a call into one that did not load would end the caller.
bool:plugin_runs(const file[])
{
	new plugin = is_plugin_loaded(file, true);
	if (plugin < 0)
	{
		return false;
	}
	new t[2], status[16];
	get_plugin(plugin, t, 1, t, 1, t, 1, t, 1, status, charsmax(status));
	return equal(status, "running") || equal(status, "debug");
}

/// A public function of ARP_H9Wanted about a player; 0 when the plugin does not run.
law_ask(const func[], player, arg = 0)
{
	if (!g_law_runs || callfunc_begin(func, "ARP_H9Wanted.amxx") != 1)
	{
		return 0;
	}
	callfunc_push_int(player);
	callfunc_push_int(arg);
	return callfunc_end();
}

/// What a bot says: in the chat of everybody near, and aloud where the game's own speech runs (h9_tts). With a player it is for him, however far he is.
law_say(bot, const text[], player = 0)
{
	new Float:reach = RB_LAW_HEARD;
	new name[RB_NAME_LEN], Float:at[3], Float:to[3];
	get_user_name(bot, name, charsmax(name));
	pev(bot, pev_origin, at);
	for (new p = 1; p <= g_maxplayers; p++)
	{
		if (!is_user_connected(p) || is_user_bot(p))
		{
			continue;
		}
		pev(p, pev_origin, to);
		new Float:d = get_distance_f(at, to);
		if (p == player)
		{
			// three times as far: through a wall it carries half the way, and it is not at its faintest there
			reach = floatmax(d * 3.0, reach);
		}
		if (p == player || d <= RB_LAW_HEARD)
		{
			client_print(p, print_chat, "%s says, ^"%s^"", name, text);
		}
	}
	if (get_pcvar_num(g_cv_debug))
	{
		log_amx("[ROAMBOTS] bot %d says: %s", bot, text);
	}
	if (plugin_runs("h9_tts.amxx") && callfunc_begin("H9Tts_Order", "h9_tts.amxx") == 1)
	{
		callfunc_push_int(bot);
		if (g_faction[bot] == RB_FACTION_MSR)
		{
			callfunc_push_str(g_gender[bot] == RB_FEMALE ? "msr_woman" : "msr_man");
		}
		else
		{
			callfunc_push_str(g_gender[bot] == RB_FEMALE ? "woman" : "man");
		}
		callfunc_push_str(text);
		callfunc_push_int(floatround(reach));
		callfunc_push_int(RB_LAW_STALE);
		callfunc_end();
	}
}

/// What a bot has not said aloud yet is out of date.
law_hush(bot)
{
	if (plugin_runs("h9_tts.amxx") && callfunc_begin("H9Tts_Hush", "h9_tts.amxx") == 1)
	{
		callfunc_push_int(bot);
		callfunc_end();
	}
}

/// What a bot says after a search: fine is the answer of H9Law_Search or H9Law_Seize. False when it found nothing.
bool:law_verdict(fine, text[], len)
{
	new bool:take = get_cvar_num("arp_h9_law_take") > 0;
	if (fine > 0)
	{
		formatex(text, len, take ? "That is seized, and you are fined %d credits." : "That is a fine of %d credits.", fine);
	}
	else
	{
		copy(text, len, fine < 0 ? "That is seized." : "");
	}
	return fine != 0;
}

/// A bot of the Republic with nothing on its hands: alive, placed, set on nobody, not hurt lately, on the ground.
bool:law_free(id, Float:now)
{
	return bot_free(id, RB_FACTION_MSR, now);
}

/// The same for a bot of any kind.
bool:bot_free(id, kind, Float:now)
{
	return g_citizen[id] && g_faction[id] == kind && is_user_alive(id) && !g_law[id] && !g_target[id] && !g_hunts[id] && !g_follow[id] && g_place_at[id] <= 0.0
		&& (g_hurt_at[id] <= 0.0 || now < g_hurt_at[id] || now - g_hurt_at[id] > RB_LAW_CALM) && (pev(id, pev_flags) & RB_FL_ONGROUND) != 0;
}

/// Whether a player is under Apollo RP's cloaking device (ARP_H9Cloak): its look is the sign, as in ApolloRP_H9Cloak.inc. No bot takes notice of him.
bool:cloaked(player)
{
	if (pev(player, pev_rendermode) != 2)
	{
		return false;
	}
	new Float:colour[3];
	pev(player, pev_rendercolor, colour);
	return colour[0] == 40.0 && colour[1] == 120.0 && colour[2] == 255.0;
}

/// Whether nothing solid is between a bot's eyes and a player; with ahead, only when he is before it, not behind its back.
bool:law_sees(bot, player, bool:ahead)
{
	new Float:eye[3], Float:ofs[3], Float:to[3], Float:frac;
	pev(bot, pev_origin, eye);
	pev(bot, pev_view_ofs, ofs);
	pev(player, pev_origin, to);
	if (ahead)
	{
		new Float:angles[3], Float:fwd[3];
		pev(bot, pev_v_angle, angles);
		angles[0] = 0.0;
		angle_vector(angles, ANGLEVECTOR_FORWARD, fwd);
		new Float:dx = to[0] - eye[0], Float:dy = to[1] - eye[1];
		if (fwd[0] * dx + fwd[1] * dy < 0.3 * floatsqroot(dx * dx + dy * dy))
		{
			return false;
		}
	}
	eye[0] += ofs[0];
	eye[1] += ofs[1];
	eye[2] += ofs[2];
	engfunc(EngFunc_TraceLine, eye, to, RB_IGNORE_MONSTERS, bot, 0);
	get_tr2(0, TR_flFraction, frac);
	return frac >= 1.0;
}

/// The kind of bots that are the law where a player stands (STOP AND SEARCH, above), RB_FACTION_NONE for none.
law_kind(player)
{
	new side = law_ask("H9Law_Town", player, 0);
	return !side || side == RB_TEAM_MSR ? RB_FACTION_MSR : (side == RB_TEAM_INSURRECTION ? RB_FACTION_INS : RB_FACTION_NONE);
}

/// Once a second: the bots set on somebody who is cuffed or in jail are let off him, and the free bots of the law look around.
law_tick()
{
	g_law_runs = plugin_runs("ARP_H9Wanted.amxx");
	if (g_law_runs)
	{
		for (new id = 1; id <= g_maxplayers; id++)
		{
			if (g_target[id] && law_ask("H9Law_Restrained", g_target[id]))
			{
				targets_off(g_target[id]);
			}
		}
	}

	targets_check();
	wanted_tick();
	pairs_publish();   // somebody they are set on may have cloaked himself, or be seen again

	new halt = get_pcvar_num(g_cv_halt);
	new bool:seize = get_pcvar_num(g_cv_seize) > 0;
	if (!g_law_runs || (halt <= 0 && !seize) || !teams_on() || insurgency() || siege_any())
	{
		return;
	}
	new Float:now = get_gametime(), Float:near = get_pcvar_float(g_cv_halt_range), Float:far = get_pcvar_float(g_cv_seize_range);
	new Float:at[3], Float:to[3];
	for (new p = 1; p <= g_maxplayers; p++)
	{
		if (!is_user_alive(p) || is_user_bot(p) || g_citizen[p] || g_law_by[p] || cloaked(p))
		{
			continue;
		}
		pev(p, pev_origin, to);
		new subject = -1, gun = -1;   // asked once, when a bot is near enough
		new kind = law_kind(p), law = kind == RB_FACTION_INS ? RB_TEAM_INSURRECTION : RB_TEAM_MSR;
		for (new id = 1; id <= g_maxplayers && !g_law_by[p]; id++)
		{
			if (!bot_free(id, kind, now))
			{
				continue;
			}
			pev(id, pev_origin, at);
			new Float:d = get_distance_f(at, to);
			if (seize && d <= far && now >= g_seize_ready[p])
			{
				if (gun < 0)
				{
					gun = law_ask("H9Law_Drawn", p, law);
				}
				if (gun > 0 && law_sees(id, p, true))
				{
					law_start(id, p, RB_LAW_GO, gun);
					continue;
				}
			}
			if (halt > 0 && d <= near && now >= g_halt_ready[p])
			{
				if (subject < 0)
				{
					subject = law_ask("H9Law_Subject", p, law);
				}
				if (subject > 0 && random_num(1, 100) <= halt && law_sees(id, p, false))
				{
					law_start(id, p, RB_LAW_HALT, 0);
				}
			}
		}
	}
}

/*
 * WANTED ON SIGHT, WHATEVER HIS TEAM (tsrp_roambots_wanted 1, with Apollo RP's ARP_H9Wanted and team play). RCBot keeps a bot from fighting one of its own team, and the
 * patrols stop only Proletarians, so a player of the Republic or the Insurrection that his own faction wants could walk past its bots. Once a second every free bot of the
 * Republic or the Insurrection that sees, before it and within RB_WANTED_SEE units, a player its faction attacks on sight (H9Law_OnSight: the stars of the WANTED panel, as
 * arp_h9_wanted_attack sets; nobody cuffed, jailed or disguised) is set on him (SET ON A PLAYER), whatever team either is on. It is let off him once he is wanted on sight
 * no more (paid, cuffed, jailed, disguised), and stays on him when he changes team while wanted.
 */
wanted_tick()
{
	new bool:any = false;
	new bool:on = g_law_runs && teams_on() && get_pcvar_num(g_cv_wanted) > 0;
	for (new id = 1; id <= g_maxplayers; id++)
	{
		if (!g_by_wanted[id])
		{
			continue;
		}
		if (!g_target[id] || !on || !is_user_connected(g_target[id]) || !law_ask("H9Law_OnSight", g_target[id], rb_team_of(id)))
		{
			if (g_target[id])
			{
				g_target[id] = 0;
				any = true;
			}
			g_by_wanted[id] = false;
		}
	}
	if (any)
	{
		pairs_publish();
	}
	if (!on)
	{
		return;
	}

	new Float:now = get_gametime(), Float:at[3], Float:to[3];
	for (new p = 1; p <= g_maxplayers; p++)
	{
		if (!is_user_alive(p) || is_user_bot(p) || g_citizen[p] || cloaked(p))
		{
			continue;
		}
		pev(p, pev_origin, to);
		new sight[2] = {-1, -1};   // asked once for each faction, when a bot of it is free
		for (new id = 1; id <= g_maxplayers; id++)
		{
			new kind = g_faction[id];
			if ((kind != RB_FACTION_MSR && kind != RB_FACTION_INS) || !bot_free(id, kind, now))
			{
				continue;
			}
			new s = kind == RB_FACTION_INS ? 1 : 0;
			if (sight[s] < 0)
			{
				sight[s] = law_ask("H9Law_OnSight", p, s ? RB_TEAM_INSURRECTION : RB_TEAM_MSR);
			}
			if (sight[s] <= 0)
			{
				continue;
			}
			pev(id, pev_origin, at);
			if (get_distance_f(at, to) <= RB_WANTED_SEE && law_sees(id, p, true))
			{
				target_set(id, p);
				g_by_wanted[id] = true;
				if (get_pcvar_num(g_cv_debug))
				{
					log_amx("[ROAMBOTS] bot %d sees player %d, whom its faction wants on sight.", id, p);
				}
			}
		}
	}
}

/// A bot of the law takes a player up: it stops him, or goes for the weapon in his hand.
law_start(id, player, what, gun)
{
	new Float:now = get_gametime();
	g_law[id] = what;
	g_law_with[id] = player;
	g_law_by[player] = id;
	g_law_gun[id] = gun;
	g_law_since[id] = now;
	pev(id, pev_health, g_law_health[id]);
	g_law_cuffed[id] = false;
	g_law_took[id] = false;
	pev(player, pev_origin, g_law_at[id]);
	hold_facing(id, player);
	if (what == RB_LAW_HALT)
	{
		g_n_halts++;
		g_halt_ready[player] = now + get_pcvar_float(g_cv_halt_again);
		law_say(id, "Halt! Stand still and be searched.");
		rb_banner(player, "Stand still: you are being searched. Walking away is taken for resistance.", 255, 200, 60);
	}
	else
	{
		g_n_seizes++;
		g_seize_ready[player] = now + RB_LAW_GIVE_UP + RB_LAW_SEIZE_AGAIN;
		// it has said its order and goes
		set_pev(id, pev_flags, pev(id, pev_flags) & ~RB_FL_FROZEN);
		law_say(id, "You there! That weapon is not licensed. Stand still!");
		rb_banner(player, "Stand still: your weapon is being seized. Running is taken for resistance.", 255, 200, 60);
		pairs_publish();
	}
}

/// How far a player has moved from where he stood when he was told to stand.
Float:law_moved(id)
{
	new Float:to[3];
	pev(g_law_with[id], pev_origin, to);
	to[2] = g_law_at[id][2];
	return get_distance_f(to, g_law_at[id]);
}

/// Every frame, for a bot of the law that has a player to see to (STOP AND SEARCH, above).
law_upkeep(id, bool:alive)
{
	new player = g_law_with[id];
	new Float:now = get_gametime(), Float:passed = now - g_law_since[id], Float:health;
	pev(id, pev_health, health);
	if (!alive || !g_active || !is_user_alive(player) || health < g_law_health[id] || g_target[id] || passed < 0.0 || cloaked(player))
	{
		law_end(id);
		return;
	}
	if (law_ask("H9Law_OnSight", player, rb_team_of(id)))
	{
		law_end(id);
		law_say(id, "Open fire!");
		return;
	}
	if (g_law[id] != RB_LAW_GO)
	{
		// held again whenever anything else has cleared its FL_FROZEN, and kept turned to him
		if (!(pev(id, pev_flags) & RB_FL_FROZEN))
		{
			hold_facing(id, player);
		}
		else
		{
			face_toward(id, player);
		}
	}
	if (g_law[id] != RB_LAW_CUFF && passed < RB_LAW_GRACE)
	{
		pev(player, pev_origin, g_law_at[id]);
		return;
	}

	switch (g_law[id])
	{
		case RB_LAW_HALT:
		{
			if (law_moved(id) > RB_LAW_STEP)
			{
				law_refused(id, player);
				return;
			}
			if (passed < RB_LAW_GRACE + get_pcvar_float(g_cv_halt_time))
			{
				return;
			}
			new fine = law_ask("H9Law_Search", player);
			g_n_searched++;
			new text[128];
			if (law_verdict(fine, text, charsmax(text)))
			{
				add(text, charsmax(text), " ");
			}
			add(text, charsmax(text), "You're free to go.");
			law_end(id, false);
			law_say(id, text);
		}
		case RB_LAW_GO:
		{
			if (law_moved(id) > RB_LAW_FLEE)
			{
				law_refused(id, player);
				return;
			}
			new Float:at[3], Float:to[3];
			pev(id, pev_origin, at);
			pev(player, pev_origin, to);
			if (get_distance_f(at, to) > RB_LAW_REACH)
			{
				if (passed > RB_LAW_GIVE_UP)
				{
					law_end(id);
				}
				return;
			}
			if (!law_ask("H9Law_Cuff", player, 1))
			{
				law_end(id);
				return;
			}
			g_law_cuffed[id] = true;
			g_law[id] = RB_LAW_CUFF;
			g_law_since[id] = now;
			pairs_publish();
			hold_facing(id, player);
			law_say(id, "Hands behind your back. I am taking this weapon.");
		}
		case RB_LAW_CUFF:
		{
			if (!g_law_took[id] && passed >= RB_LAW_TAKE_AFTER)
			{
				g_law_took[id] = true;
				new fine = law_ask("H9Law_Seize", player, g_law_gun[id]);
				new text[128];
				if (fine && get_cvar_num("arp_h9_law_take") <= 0)
				{
					formatex(text, charsmax(text), "The weapon is seized, and you are fined %d credits.", max(fine, 0));
				}
				else
				{
					law_verdict(fine, text, charsmax(text));
					g_halt_ready[player] = now + get_pcvar_float(g_cv_halt_again);
				}
				if (fine)
				{
					g_n_seized++;
					law_say(id, text);
				}
			}
			else if (passed >= RB_LAW_FREE_AFTER)
			{
				law_end(id, false);
				law_say(id, "You're free to go.");
			}
		}
	}
}

/// A player walked away from a bot's order: it is set on him.
law_refused(id, player)
{
	g_n_refused++;
	target_set(id, player);
	law_say(id, "You were told to stand still! Open fire!");
}

/// A bot is done with its player, however it ended: it is let go, and the cuffs it put on him come off. With hush what it was still to say aloud is dropped.
law_end(id, bool:hush = true)
{
	if (!g_law[id])
	{
		return;
	}
	if (hush)
	{
		law_hush(id);
	}
	new player = g_law_with[id], bool:way = g_law[id] == RB_LAW_GO;
	g_law[id] = RB_LAW_NONE;
	g_law_with[id] = 0;
	g_law_by[player] = 0;
	if (g_law_cuffed[id])
	{
		g_law_cuffed[id] = false;
		g_seize_ready[player] = get_gametime() + RB_LAW_SEIZE_AGAIN;
		if (is_user_connected(player))
		{
			law_ask("H9Law_Cuff", player, 0);
		}
	}
	if (is_user_connected(id))
	{
		set_pev(id, pev_flags, pev(id, pev_flags) & ~RB_FL_FROZEN);
	}
	if (way)
	{
		pairs_publish();
	}
}

/*
 * HUNTERS. A player at five stars (ARP_H9Wanted's H9Law_Stars, the stars of the WANTED panel) with the Republic or the Insurrection is hunted by
 * bots of that faction: arp_h9_hunters of them at once for one player (0: no hunters), arp_h9_hunters_all on the whole server. kinds_wanted
 * asks for that many more bots of the faction, in the slots the citizens use.
 *
 * Once a second at most one free bot of the faction that no player sees is made a hunter: it is put at a waypoint from which the way to him is
 * arp_h9_hunters_near to arp_h9_hunters_far units long over RCBot's own paths (hunt_ways), where no living player sees it (hunt_hidden), and
 * set on him (SET ON A PLAYER). factions_publish makes it hostile to no team, which is RCBot's sign of a hunter (rcbot-patch CHANGE 21): it runs
 * to him, and fights him and whoever attacks it. One that has not seen him for RB_HUNT_LOST seconds, is left far behind or is stuck is put near
 * him again, unseen. He is told once, by the first one.
 *
 * They come in WAVES of arp_h9_hunters. Killed, a hunter comes back as any bot of its faction and nobody takes his place. When he has killed
 * the whole wave (one of it at least by a kill: a wave that could not come or gave up is tried again after RB_HUNT_MISSED seconds) he is told, the bots that came for it are no longer wanted and leave when nobody sees them (keep_count), and the next wave
 * comes arp_h9_hunters_again seconds later, while he still has five stars. The hunt ends when he dies, is cuffed or jailed, puts on a disguise,
 * leaves, or has fewer stars: its hunters are ordinary bots of their faction again, and those beyond its count leave the same way. Back at
 * five stars or on his feet he has arp_h9_hunters_wait seconds before the next hunt.
 *
 * MSSCRIPT'S SOLDIERS (Apollo RP's arp_h9_hunters_kind: 1 the bots alone, 2 msscript's soldiers alone, 3 both, arp_h9_hunters_ms_share percent of a
 * wave to msscript). As a wave begins its share goes to ARP_H9Guards (H9Guards_Hunt), whose soldiers come from out of his sight; the bots are the
 * rest. On a map without waypoints for RCBot the whole wave is msscript's unless the kind is 1. The wave is beaten when its bots and its soldiers
 * are all gone (H9Guards_HuntLeft), and the hunt's end sends the soldiers away (H9Guards_HuntEnd). Without ARP_H9Guards, or with arp_h9_guards 0,
 * the bots hunt alone.
 */

/// How many hunters of a faction are after a player.
hunt_count(player, kind)
{
	new n = 0;
	for (new id = 1; id <= g_maxplayers; id++)
	{
		n += g_hunts[id] == player && g_faction[id] == kind ? 1 : 0;
	}
	return n;
}

/// How many of a wave of this size go to msscript's soldiers (MSSCRIPT'S SOLDIERS, above).
hunt_ms_share(size)
{
	new kind = get_cvar_num("arp_h9_hunters_kind");
	if (kind <= 1 || size <= 0)
	{
		return 0;
	}
	if (kind == 2 || !g_wpt_count)
	{
		return size;
	}
	return (size * clamp(get_cvar_num("arp_h9_hunters_ms_share"), 0, 100) + 50) / 100;
}

/// A public of ARP_H9Guards about a player and a side (H9Guards_Hunt with a count, H9Guards_HuntEnd, H9Guards_HuntLeft); 0 when it does not run.
guards_call(const func[], player, side, count = -1)
{
	if (!plugin_runs("ARP_H9Guards.amxx") || callfunc_begin(func, "ARP_H9Guards.amxx") != 1)
	{
		return 0;
	}
	callfunc_push_int(player);
	callfunc_push_int(side);
	if (count >= 0)
	{
		callfunc_push_int(count);
	}
	return callfunc_end();
}

/// The wave of a faction for a player is over: beaten when he or somebody killed one of it, and then he is told and the next comes after
/// arp_h9_hunters_again seconds. When none of it could come, or all gave up, it is tried again after RB_HUNT_MISSED seconds.
hunt_beaten(player, side)
{
	new dead = g_hunt_dead[player][side] + (g_hunt_ms[player][side] ? guards_call("H9Guards_HuntKilled", player, side ? RB_TEAM_INSURRECTION : RB_TEAM_MSR) : 0);
	g_hunt_dead[player][side] = 0;
	if (!dead)
	{
		g_hunt_wave[player][side] = -1;
		g_hunt_ms[player][side] = false;
		g_hunt_next[player][side] = get_gametime() + RB_HUNT_MISSED;
		hunt_log(player, "none of the wave reached him; the next try is in a moment");
		return;
	}
	g_hunt_wave[player][side] = -1;
	g_hunt_ms[player][side] = false;
	g_hunt_next[player][side] = get_gametime() + get_cvar_float("arp_h9_hunters_again");
	if (is_user_connected(player))
	{
		rb_banner(player, side == 0 ? "You have beaten the Republic's hunters. They will come for you again." : "You have beaten the Insurrection's hunters. They will come for you again.", 120, 255, 120);
	}
}

/// Whether no living player has a line from his eyes to somebody who stands at a point: to his chest, his head and his feet, through glass too.
bool:hunt_hidden(const Float:at[3], skip)
{
	new Float:eye[3], Float:ofs[3], Float:to[3], Float:frac;
	to[0] = at[0];
	to[1] = at[1];
	for (new p = 1; p <= g_maxplayers; p++)
	{
		if (p == skip || !is_user_alive(p) || is_user_bot(p))
		{
			continue;
		}
		pev(p, pev_origin, eye);
		pev(p, pev_view_ofs, ofs);
		eye[0] += ofs[0];
		eye[1] += ofs[1];
		eye[2] += ofs[2];
		for (new i = -1; i <= 1; i++)
		{
			to[2] = at[2] + 28.0 * i;
			engfunc(EngFunc_TraceLine, eye, to, RB_IGNORE_MONSTERS | RB_IGNORE_GLASS, p, 0);
			get_tr2(0, TR_flFraction, frac);
			if (frac >= 1.0)
			{
				return false;
			}
		}
	}
	return true;
}

/// A line in the server's log about a hunt, for one player at most once in 60 seconds.
hunt_log(player, const text[])
{
	new Float:now = get_gametime();
	if (g_hunt_logged[player] > 0.0 && now >= g_hunt_logged[player] && now - g_hunt_logged[player] < 60.0)
	{
		return;
	}
	g_hunt_logged[player] = now;
	new name[RB_NAME_LEN], Float:at[3];
	get_user_name(player, name, charsmax(name));
	pev(player, pev_origin, at);
	log_amx("[ROAMBOTS] hunt for ^"%s^" at %d %d %d: %s.", name, floatround(at[0]), floatround(at[1]), floatround(at[2]), text);
}

/// hunt_hidden for where a bot stands.
bool:hunt_unseen(id)
{
	new Float:at[3];
	pev(id, pev_origin, at);
	return hunt_hidden(at, id);
}

/// The length of the way to a player from each waypoint, along RCBot's paths over waypoints a roamer can walk, in g_way_len: -1 for those from
/// which it is longer than far or there is none. False when no waypoint is at him.
bool:hunt_ways(player, Float:far)
{
	new Float:at[3], Float:frac, Float:best = RB_HUNT_AT, start = -1;
	pev(player, pev_origin, at);
	for (new s = 0; s < g_wpt_count; s++)
	{
		g_way_len[s] = -1.0;
		new Float:d = get_distance_f(at, g_wpt[s]);
		if (d >= best)
		{
			continue;
		}
		engfunc(EngFunc_TraceLine, at, g_wpt[s], RB_IGNORE_MONSTERS, player, 0);
		get_tr2(0, TR_flFraction, frac);
		if (frac >= 1.0)
		{
			best = d;
			start = s;
		}
	}
	if (start < 0)
	{
		// none in a straight line (behind a door, on a gallery, a ladder): the nearest
		best = RB_HUNT_REACH;
		for (new s = 0; s < g_wpt_count; s++)
		{
			new Float:d = get_distance_f(at, g_wpt[s]);
			if (d < best)
			{
				best = d;
				start = s;
			}
		}
	}
	if (start < 0)
	{
		return false;
	}

	static line[RB_WPTS_MAX], bool:waits[RB_WPTS_MAX];
	new head = 0, count = 1;
	line[0] = start;
	waits[start] = true;
	g_way_len[start] = best;
	while (count > 0)
	{
		new s = line[head];
		head = (head + 1) % RB_WPTS_MAX;
		count--;
		waits[s] = false;
		for (new w = g_way_first[s]; w < g_way_first[s + 1]; w++)
		{
			new from = g_way[w];
			new Float:len = g_way_len[s] + get_distance_f(g_wpt[s], g_wpt[from]);
			if (len > far || (g_way_len[from] >= 0.0 && g_way_len[from] <= len))
			{
				continue;
			}
			g_way_len[from] = len;
			if (!waits[from])
			{
				waits[from] = true;
				line[(head + count) % RB_WPTS_MAX] = from;
				count++;
			}
		}
	}
	return true;
}

/// A bot is put at a waypoint from which the way to a player is near to far units long, its face to him; with unseen where no player sees it. False when
/// there is no such place now.
bool:place_near(id, player, Float:near, Float:far, bool:unseen)
{
	if (!hunt_ways(player, far))
	{
		return false;
	}
	static list[RB_WPTS_MAX];
	new n = 0, Float:to[3];
	pev(player, pev_origin, to);
	for (new s = 0; s < g_wpt_count; s++)
	{
		if (g_way_len[s] >= near && get_distance_f(to, g_wpt[s]) >= near * 0.5)
		{
			list[n++] = s;
		}
	}
	for (new tries = 0; tries < RB_HUNT_TRIES && n > 0; tries++)
	{
		new i = random_num(0, n - 1), s = list[i];
		list[i] = list[--n];
		if (!spot_clear(g_wpt[s], id, false) || (unseen && !hunt_hidden(g_wpt[s], id)))
		{
			continue;
		}
		move_to(id, g_wpt[s]);
		new Float:face[3];
		face[1] = floatatan2(to[1] - g_wpt[s][1], to[0] - g_wpt[s][0], degrees);
		set_pev(id, pev_angles, face);
		set_pev(id, pev_v_angle, face);
		if (get_pcvar_num(g_cv_debug))
		{
			log_amx("[ROAMBOTS] bot %d put near player %d: %d units away, a way of %d (%d %d %d)%s.", id, player, floatround(get_distance_f(to, g_wpt[s])),
				floatround(g_way_len[s]), floatround(g_wpt[s][0]), floatround(g_wpt[s][1]), floatround(g_wpt[s][2]), unseen ? "" : ", in sight");
		}
		return true;
	}
	return false;
}

/// A hunter is put near its player (HUNTERS, above).
bool:hunt_place(id, player)
{
	// where every place at that distance is in somebody's sight: one a little nearer or farther
	new Float:near = get_cvar_float("arp_h9_hunters_near"), Float:far = get_cvar_float("arp_h9_hunters_far");
	if (!place_near(id, player, near, far, true) && !place_near(id, player, near * 0.5, far * 2.0, true))
	{
		g_n_hunt_no_place++;
		return false;
	}
	g_hunt_seen[id] = get_gametime();
	g_n_hunt_placed++;
	return true;
}

/// One more hunter of a faction for a player, the free bot farthest from him that no player sees. False when there is none, or no place for it.
bool:hunt_start(player, kind)
{
	new Float:now = get_gametime(), Float:at[3], Float:to[3], Float:best = -1.0, pick = 0;
	pev(player, pev_origin, to);
	for (new id = 1; id <= g_maxplayers; id++)
	{
		if (!bot_free(id, kind, now))
		{
			continue;
		}
		pev(id, pev_origin, at);
		new Float:d = get_distance_f(at, to);
		if (d > best && hunt_hidden(at, id))
		{
			best = d;
			pick = id;
		}
	}
	if (!pick || !hunt_place(pick, player))
	{
		return false;
	}
	g_hunts[pick] = player;
	g_n_hunters++;
	new w = kind - RB_FACTION_MSR;
	g_hunt_came[player][w] = now;
	if (g_hunt_wave[player][w] > 0)
	{
		g_hunt_wave[player][w]--;
	}
	target_set(pick, player);
	factions_publish();

	new side = kind - RB_FACTION_MSR;
	if (!g_hunt_told[player][side])
	{
		g_hunt_told[player][side] = true;
		g_n_hunts++;
		if (kind == RB_FACTION_MSR)
		{
			law_say(pick, "We have found you! The Republic wants you dead!", player);
			rb_banner(player, "The Middle Sea Republic is hunting you. Its Enforcers come until you are dead.", 255, 90, 90);
		}
		else
		{
			law_say(pick, "We have found you! The Insurrection wants you dead!", player);
			rb_banner(player, "The Insurrection is hunting you. Its insurgents come until you are dead.", 255, 90, 90);
		}
	}
	return true;
}

/// The hunters of a faction (RB_FACTION_NONE: of both) that are after a player are let off him.
hunt_over(player, kind)
{
	new bool:any = false;
	for (new id = 1; id <= g_maxplayers; id++)
	{
		if (g_hunts[id] != player || (kind != RB_FACTION_NONE && g_faction[id] != kind))
		{
			continue;
		}
		g_hunts[id] = 0;
		if (g_target[id] == player)
		{
			g_target[id] = 0;
		}
		law_hush(id);
		any = true;
	}
	if (any)
	{
		pairs_publish();
		factions_publish();
	}
	if (player >= 1 && player < RB_SLOTS && (g_hunt_ms[player][0] || g_hunt_ms[player][1]))
	{
		guards_call("H9Guards_HuntEnd", player, 0);
		g_hunt_ms[player][0] = g_hunt_ms[player][1] = false;
	}
}

/// A hunter has died. The last of a wave: the wave is beaten, and the next comes after arp_h9_hunters_again seconds.
hunt_down(id)
{
	new player = g_hunts[id], kind = g_faction[id], side = kind - RB_FACTION_MSR;
	g_hunts[id] = 0;
	g_n_hunt_killed++;
	if (side >= 0 && side < 2 && player >= 1 && player < RB_SLOTS)
	{
		g_hunt_dead[player][side]++;
	}
	if (side >= 0 && side < 2 && player >= 1 && player <= g_maxplayers && g_hunt_wave[player][side] == 0 && !hunt_count(player, kind)
		&& (!g_hunt_ms[player][side] || !guards_call("H9Guards_HuntLeft", player, side ? RB_TEAM_INSURRECTION : RB_TEAM_MSR)))
	{
		hunt_beaten(player, side);
	}
	factions_publish();
}

/// Once a second: who is hunted, the hunters he has and the next one (HUNTERS, above).
hunt_tick()
{
	arrayset(g_hunt_want, 0, RB_KINDS);
	new most = g_law_runs && teams_on() ? get_cvar_num("arp_h9_hunters") : 0;
	if (most <= 0 && !g_hunt_any)
	{
		return;
	}
	new left = get_cvar_num("arp_h9_hunters_all"), bool:moved = false;
	new Float:now = get_gametime(), Float:wait = get_cvar_float("arp_h9_hunters_wait"), Float:behind = get_cvar_float("arp_h9_hunters_far") * 1.5;
	for (new p = 1; p <= g_maxplayers; p++)
	{
		new bool:alive = is_user_alive(p) && !is_user_bot(p) && !g_citizen[p];
		for (new side = 0; side < 2; side++)
		{
			new kind = RB_FACTION_MSR + side;
			new bool:on = most > 0 && alive && law_ask("H9Law_Stars", p, side ? RB_TEAM_INSURRECTION : RB_TEAM_MSR) >= RB_HUNT_STARS;
			if (g_hunt_on[p][side] && !on)
			{
				hunt_over(p, kind);
				g_hunt_next[p][side] = now + wait;
				if (get_pcvar_num(g_cv_debug))
				{
					log_amx("[ROAMBOTS] the hunt for player %d is over.", p);
				}
			}
			if (!alive)
			{
				// not at once when he is back on his feet
				g_hunt_next[p][side] = now + wait;
			}
			if (on != g_hunt_on[p][side])
			{
				g_hunt_wave[p][side] = -1;
				g_hunt_dead[p][side] = 0;
			}
			if (on && !g_hunt_on[p][side])
			{
				g_hunt_told[p][side] = false;
				g_hunt_any = true;
			}
			g_hunt_on[p][side] = on;
			if (!on)
			{
				continue;
			}
			new want = max(min(most, left), 0), have = hunt_count(p, kind);
			left -= want;
			if (g_hunt_wave[p][side] < 0 && now >= g_hunt_next[p][side])
			{
				// a wave begins: msscript's share of it comes at once (MSSCRIPT'S SOLDIERS), the bots are the rest
				new size = max(want - have, 0), ms = hunt_ms_share(size);
				if (ms > 0 && !guards_call("H9Guards_Hunt", p, side ? RB_TEAM_INSURRECTION : RB_TEAM_MSR, ms))
				{
					ms = 0;
				}
				g_hunt_wave[p][side] = size - ms;
				g_hunt_came[p][side] = now;
				g_hunt_dead[p][side] = 0;
				g_hunt_ms[p][side] = ms > 0;
				g_hunt_told[p][side] = false;
				if (ms > 0)
				{
					g_hunt_told[p][side] = true;
					g_n_hunts++;
					rb_banner(p, side ? "The Insurrection is hunting you. Its insurgents come until you are dead." : "The Middle Sea Republic is hunting you. Its Enforcers come until you are dead.", 255, 90, 90);
				}
			}
			else if (g_hunt_wave[p][side] == 0 && !have && (!g_hunt_ms[p][side] || !guards_call("H9Guards_HuntLeft", p, side ? RB_TEAM_INSURRECTION : RB_TEAM_MSR)))
			{
				hunt_beaten(p, side);
			}
			// the bots of a wave, and those of the next one a little before it, so that they have joined by then
			g_hunt_want[kind] += g_hunt_wave[p][side] >= 0 ? g_hunt_wave[p][side] + have : (now >= g_hunt_next[p][side] - RB_HUNT_EARLY ? want - hunt_ms_share(want) : have);
			if (!moved && g_hunt_wave[p][side] > 0 && now >= g_hunt_next[p][side])
			{
				moved = hunt_start(p, kind);
				if (!moved && now - g_hunt_came[p][side] >= RB_HUNT_HAND)
				{
					// no free bot of the faction, or no place for one: msscript's soldiers come in their stead
					g_hunt_came[p][side] = now;
					if (get_cvar_num("arp_h9_hunters_kind") > 1 && guards_call("H9Guards_Hunt", p, side ? RB_TEAM_INSURRECTION : RB_TEAM_MSR, g_hunt_wave[p][side]))
					{
						g_hunt_wave[p][side] = 0;
						g_hunt_ms[p][side] = true;
					}
					else
					{
						hunt_log(p, "no free bot of the faction, or no unseen place for one");
					}
				}
			}
		}
	}

	new Float:at[3], Float:to[3];
	for (new id = 1; id <= g_maxplayers; id++)
	{
		new p = g_hunts[id];
		if (!p || !is_user_alive(id))
		{
			continue;
		}
		if (g_target[id] != p)
		{
			target_set(id, p);
		}
		if (cloaked(p) || law_sees(id, p, false))
		{
			g_hunt_seen[id] = now;
			continue;
		}
		pev(id, pev_origin, at);
		pev(p, pev_origin, to);
		if (!moved && (now - g_hunt_seen[id] > RB_HUNT_LOST || (get_distance_f(at, to) > behind && now - g_hunt_seen[id] > RB_HUNT_AGAIN)) && hunt_hidden(at, id))
		{
			moved = true;
			if (!hunt_place(id, p))
			{
				g_hunt_seen[id] = now - RB_HUNT_LOST + RB_HUNT_AGAIN;
			}
		}
	}
}

/*
 * FOLLOW (arp_h9_follow 1). .follow or .squad in the chat, as ts_matchmode's Officer says it: every living bot on the player's side goes with him; .unfollow or
 * .dismiss stands them down, and .unstick moves those that stand on him off him. On a roleplay map his side is the one he is taken for (side_seen: a disguise
 * counts), and its bots are the patrols of the Republic and the Insurrection and, while the citizens fight (INSURGENCY, SIEGES), those that fight for his side. A bot that
 * goes with somebody else is left to him, and so is a hunter to its hunt. Who is wanted by that faction on sight has nobody to command.
 *
 * On an adventure map, where this plugin runs no bots, they are the bots that are there, if their team field is his or they have none. While one follows, RCBot takes
 * every bot there for a roamer (tsrp_roambots_active): they fight the monsters and who hurts them. One that follows has its player's team field, and the Republic's and
 * the Insurrection's fight each other.
 *
 * RCBot takes the bot to its player and keeps it beside him (tsrp_roambots_follow, rcbot-patch CHANGE 21), and it fights as it does on its own. Over that runs
 * ts_matchmode's loop (task_squad), ten times a second, with its cvars: within tsm_squad_dist the bot is RCBot's, and is pushed off when it stands on him; beyond it, it is
 * pulled towards him at tsm_squad_speed (on a roleplay map only with nothing between them: RCBot knows the way round a corner); after RB_FOLLOW_LEASH seconds
 * out there (tsm_squad_leash), and at once beyond tsm_squad_warp, it is put beside him, in sight or not. So it comes with him through a portal and into a docked ship.
 * tsm_squad_steer 0: RCBot alone. A bot of the law that is at a search, or set on somebody, finishes that first.
 *
 * WHERE THEY DO NOT COME (follow_kept_out): into a jail cell, a ship he has no right to board or that is not at rest, a place a ship's countdown is clearing, or a room all of whose
 * ways out are locked doors he may not open. They stay where they are until he is out of it. Beside him is never behind a wall, nor in a portal.
 *
 * The order ends with either one's death, when he leaves, and when the bot is not of his side any more. RCBot then sends it on its round again.
 */

/// A number of ts_matchmode's squad.
squad_num(const cvar[], otherwise)
{
	return cvar_exists(cvar) ? get_cvar_num(cvar) : otherwise;
}

/// The side whose bots a player may command, 0 for none; on an adventure map his team field.
follow_side(player)
{
	if (g_adv_map)
	{
		return pev(player, pev_team);
	}
	new side = side_seen(player);
	if (side == RB_TEAM_FACTIONS)
	{
		side = side_of(player);
	}
	return side > 0 && (side > RB_TEAM_INSURRECTION || !law_ask("H9Law_OnSight", player, side)) ? side : 0;
}

/// Whether a bot is one that a player of this side may command.
bool:follow_fits(bot, side)
{
	if (!is_user_alive(bot))
	{
		return false;
	}
	if (g_adv_map)
	{
		new team = g_follow[bot] ? g_follow_was[bot] : pev(bot, pev_team);
		return is_user_bot(bot) && (team < 1 || side < 1 || team == side);
	}
	if (!g_citizen[bot] || g_hunts[bot] || side < 1)
	{
		return false;
	}
	if (is_faction_bot(bot))
	{
		return rb_team_of(bot) == side;
	}
	return g_insurgent[bot] && insurgency() && teams_on() && fights_for(bot) == side;
}

cmd_follow(id)
{
	if (!is_user_alive(id) || is_user_bot(id))
	{
		return;
	}
	new side = follow_side(id), took = 0, have = 0, owned = 0;
	for (new bot = 1; bot <= g_maxplayers; bot++)
	{
		if (bot == id || !follow_fits(bot, side))
		{
			continue;
		}
		if (g_follow[bot])
		{
			have += g_follow[bot] == id ? 1 : 0;
			owned += g_follow[bot] == id ? 0 : 1;
			continue;
		}
		g_follow[bot] = id;
		g_follow_lag[bot] = 0.0;
		g_follow_next[bot] = 0.0;
		if (g_adv_map)
		{
			g_follow_was[bot] = pev(bot, pev_team);
			set_pev(bot, pev_team, side);
		}
		took++;
	}
	if (!took)
	{
		if (have)
		{
			client_print(id, print_chat, "[CITY] All of them are on you already: %d under command. Type .unfollow to stand them down.", have);
			client_print(id, print_center, "%d under command.", have);
		}
		else if (owned)
		{
			client_print(id, print_chat, "[CITY] %d %s already being commanded by somebody else.", owned, owned == 1 ? "is" : "are");
			client_print(id, print_center, "%d %s commanded by somebody else.", owned, owned == 1 ? "is" : "are");
		}
		else if (!g_adv_map && side != RB_TEAM_MSR && side != RB_TEAM_INSURRECTION)
		{
			client_print(id, print_chat, "[CITY] You have no soldiers to command: they follow members of the Republic and of the Insurrection who are not wanted by them, and in a siege its two sides.");
			client_print(id, print_center, "No soldiers follow you.");
		}
		else
		{
			client_print(id, print_chat, "[CITY] No %s available on your side.", g_adv_map ? "bots" : "soldiers");
			client_print(id, print_center, "No %s on your side to command.", g_adv_map ? "bots" : "soldiers");
		}
		return;
	}
	g_n_follows += took;
	client_print(id, print_chat, "[CITY] %d on you. Squad is now %d under command. Type .unfollow to stand them down.", took, have + took);
	client_print(id, print_center, "%d on you: %d under command.", took, have + took);
	if (owned)
	{
		client_print(id, print_chat, "[CITY] %d more %s already being commanded by somebody else.", owned, owned == 1 ? "is" : "are");
	}
	// his side is told, unless he only passes for one of it
	if (g_adv_map || side_real(id) == side_seen(id))
	{
		new name[32];
		get_user_name(id, name, charsmax(name));
		for (new p = 1; p <= g_maxplayers; p++)
		{
			if (p != id && is_user_connected(p) && !is_user_bot(p) && (g_adv_map ? pev(p, pev_team) : side_of(p)) == side)
			{
				client_print(p, print_chat, "[CITY] %s has taken %d under command.", name, took);
			}
		}
	}
	if (get_pcvar_num(g_cv_debug))
	{
		log_amx("[ROAMBOTS] player %d took %d under command, %d in all, %d are somebody else's.", id, took, have + took, owned);
	}
	follow_publish();
	if (!task_exists(RB_TASK_FOLLOW))
	{
		set_task(RB_FOLLOW_STEP, "task_follow", RB_TASK_FOLLOW, "", 0, "b");
	}
}

cmd_unfollow(id)
{
	new n = follow_over(id);
	if (n)
	{
		client_print(id, print_chat, "[CITY] %d stood down.", n);
		client_print(id, print_center, "%d stood down.", n);
	}
	else
	{
		client_print(id, print_chat, "[CITY] Nobody is following you.");
		client_print(id, print_center, "Nobody is following you.");
	}
}

/// .unstick: the player's own bots that stand on him moved off him.
cmd_follow_off(id)
{
	if (!is_user_alive(id))
	{
		client_print(id, print_chat, "[CITY] You are not in the game.");
		return;
	}
	new Float:now = get_gametime(), Float:at[3], Float:to[3], moved = 0;
	if (g_unstick_next[id] > now && g_unstick_next[id] <= now + RB_FOLLOW_OFF_AGAIN)
	{
		client_print(id, print_chat, "[CITY] Give that a second.");
		client_print(id, print_center, "Give that a second.");
		return;
	}
	g_unstick_next[id] = now + RB_FOLLOW_OFF_AGAIN;
	pev(id, pev_origin, to);
	for (new bot = 1; bot <= g_maxplayers; bot++)
	{
		if (g_follow[bot] != id || !is_user_alive(bot))
		{
			continue;
		}
		pev(bot, pev_origin, at);
		new Float:dx = at[0] - to[0], Float:dy = at[1] - to[1];
		if (dx * dx + dy * dy < RB_FOLLOW_OFF * RB_FOLLOW_OFF && follow_ring(bot, id, floatatan2(dy, dx, degrees), RB_FOLLOW_OFF))
		{
			moved++;
		}
	}
	if (moved)
	{
		client_print(id, print_chat, "[CITY] Moved %d bot%s off you.", moved, moved == 1 ? "" : "s");
		client_print(id, print_center, "Moved %d bot%s off you.", moved, moved == 1 ? "" : "s");
	}
	else
	{
		client_print(id, print_chat, "[CITY] Nothing to move off you.");
		client_print(id, print_center, "Nothing to move off you.");
	}
}

/// A bot goes with nobody any more. RCBot is told by the caller (follow_publish, pairs_publish).
follow_free(bot)
{
	if (g_follow[bot] && g_adv_map && is_user_connected(bot))
	{
		set_pev(bot, pev_team, g_follow_was[bot]);
	}
	g_follow[bot] = 0;
	g_follow_was[bot] = 0;
	g_follow_lag[bot] = 0.0;
	g_push_until[bot] = 0.0;
}

/// The bots that go with a player are let go; how many.
follow_over(player)
{
	new n = 0;
	for (new id = 1; id <= g_maxplayers; id++)
	{
		if (g_follow[id] == player)
		{
			follow_free(id);
			n++;
		}
	}
	if (n)
	{
		if (get_pcvar_num(g_cv_debug))
		{
			log_amx("[ROAMBOTS] %d stand down from player %d.", n, player);
		}
		follow_publish();
	}
	return n;
}

/// RCBot told who follows whom; on an adventure map also that its bots are roamers while one does, and whom those that follow fight.
follow_publish()
{
	pairs_publish();
	if (!g_adv_map)
	{
		return;
	}
	new out[RB_FACTIONS_LEN], len = 0;
	out[0] = 0;
	for (new id = 1; id <= g_maxplayers; id++)
	{
		if (g_follow[id])
		{
			new team = pev(id, pev_team);
			len += formatex(out[len], charsmax(out) - len, "%s%d:%d:0", len ? " " : "", id,
				team == RB_TEAM_MSR ? team_bit(RB_TEAM_INSURRECTION) : (team == RB_TEAM_INSURRECTION ? team_bit(RB_TEAM_MSR) : 0));
		}
	}
	if (!equal(out, g_factions_now))
	{
		copy(g_factions_now, charsmax(g_factions_now), out);
		set_pcvar_string(g_cv_factions, out);
	}
	set_pcvar_num(g_cv_active, len ? 1 : 0);
}

/// Somebody leaves an adventure map.
public fw_client_gone(id)
{
	if (id >= 1 && id <= g_maxplayers)
	{
		new bool:followed = g_follow[id] != 0;
		follow_free(id);
		if (!follow_over(id) && followed)
		{
			follow_publish();
		}
		g_kept_when[id] = 0.0;
		g_unstick_next[id] = 0.0;
	}
	return FMRES_IGNORED;
}

/// Once a second: the orders that have ended (FOLLOW, above).
follow_tick()
{
	new bool:on = get_cvar_num("arp_h9_follow") > 0, bool:any = false;
	new asked[RB_SLOTS] = {-1, ...};   // the side each player commands, asked once
	new bool:told[RB_SLOTS];
	for (new id = 1; id <= g_maxplayers; id++)
	{
		new p = g_follow[id];
		if (!p)
		{
			continue;
		}
		if (asked[p] < 0)
		{
			asked[p] = on && is_user_alive(p) ? max(follow_side(p), 0) : 0;
		}
		if (on && is_user_alive(p) && follow_fits(id, asked[p]))
		{
			if (g_adv_map && pev(id, pev_team) != asked[p])
			{
				set_pev(id, pev_team, asked[p]);
				any = true;
			}
			continue;
		}
		if (is_user_alive(p) && is_user_alive(id) && !told[p])
		{
			told[p] = true;
			client_print(p, print_chat, "[CITY] Your soldiers stand down.");
		}
		follow_free(id);
		any = true;
	}
	if (any)
	{
		follow_publish();
	}
}

/// Ten times a second while a bot follows: ts_matchmode's loop (FOLLOW, above).
public task_follow()
{
	static Float:tick_at;
	new Float:now = get_gametime(), bool:any = false;
	if (g_adv_map && (now >= tick_at || tick_at > now + 1.0))
	{
		tick_at = now + 1.0;
		follow_tick();
	}

	new bool:steer = squad_num("tsm_squad_steer", 1) > 0;
	new Float:want = float(squad_num("tsm_squad_dist", 160)), Float:warp = float(squad_num("tsm_squad_warp", 1200));
	new Float:speed = float(squad_num("tsm_squad_speed", 240)), Float:leash = floatmin(float(squad_num("tsm_squad_leash", 50)), warp);
	for (new id = 1; id <= g_maxplayers; id++)
	{
		new p = g_follow[id];
		if (!p)
		{
			continue;
		}
		any = true;
		if (!is_user_alive(id) || !is_user_alive(p))
		{
			continue;
		}
		new Float:vel[3];
		if (g_push_until[id] > now)
		{
			pev(id, pev_velocity, vel);
			vel[0] = g_push_dir[id][0] * RB_FOLLOW_PUSH;
			vel[1] = g_push_dir[id][1] * RB_FOLLOW_PUSH;
			set_pev(id, pev_velocity, vel);
		}
		if (!steer || g_law[id] || g_target[id] || g_place_at[id] > 0.0)
		{
			g_follow_lag[id] = 0.0;
			continue;
		}

		new Float:at[3], Float:to[3];
		pev(id, pev_origin, at);
		pev(p, pev_origin, to);
		new Float:d = get_distance_f(at, to);
		if (d <= want)
		{
			g_follow_lag[id] = 0.0;
			if (d > 1.0 && d < RB_FOLLOW_TIGHT)
			{
				g_push_dir[id][0] = (at[0] - to[0]) / d;
				g_push_dir[id][1] = (at[1] - to[1]) / d;
				g_push_until[id] = now + RB_FOLLOW_PUSH_SECS;
			}
			continue;
		}

		if (d > warp)
		{
			if (follow_put(id, p, RB_FOLLOW_RING))
			{
				continue;
			}
		}
		else if (d <= leash)
		{
			g_follow_lag[id] = 0.0;
		}
		else if (g_follow_lag[id] <= 0.0 || g_follow_lag[id] > now)
		{
			g_follow_lag[id] = now;
		}
		else if (now - g_follow_lag[id] >= RB_FOLLOW_LEASH)
		{
			g_follow_lag[id] = now;
			if (follow_put(id, p, RB_FOLLOW_RING))
			{
				continue;
			}
		}

		if (g_rp_map && !law_sees(id, p, false))
		{
			continue;
		}
		pev(id, pev_velocity, vel);
		vel[0] = (to[0] - at[0]) / d * speed;
		vel[1] = (to[1] - at[1]) / d * speed;
		set_pev(id, pev_velocity, vel);
	}
	if (!any)
	{
		remove_task(RB_TASK_FOLLOW);
	}
}

/// A bot is put beside the player it follows, behind him first. False where it may not be, or with no room there.
bool:follow_put(id, player, Float:radius)
{
	new Float:now = get_gametime(), Float:angles[3];
	if (g_follow_next[id] > now && g_follow_next[id] <= now + RB_FOLLOW_AGAIN)
	{
		return false;
	}
	g_follow_next[id] = now + RB_FOLLOW_AGAIN;
	new why = follow_kept_out(player);
	if (why)
	{
		g_n_follow_kept++;
		return false;
	}
	pev(player, pev_v_angle, angles);
	if (!follow_ring(id, player, angles[1] + 180.0, radius))
	{
		return false;
	}
	g_follow_lag[id] = 0.0;
	g_n_follow_put++;
	if (get_pcvar_num(g_cv_debug))
	{
		log_amx("[ROAMBOTS] bot %d put beside player %d.", id, player);
	}
	return true;
}

/// A bot on the first clear place of eight round a player, at this yaw first (ts_matchmode's step_bot_to_ring); none that is behind a wall or in a portal.
bool:follow_ring(id, player, Float:yaw, Float:radius)
{
	new const Float:turn[8] = {0.0, 45.0, -45.0, 90.0, -90.0, 135.0, -135.0, 180.0};
	new Float:mid[3], Float:from[3], Float:to[3], Float:frac, Float:o[3];
	pev(player, pev_origin, mid);
	for (new i = 0; i < 8; i++)
	{
		from[0] = mid[0] + floatcos(yaw + turn[i], degrees) * radius;
		from[1] = mid[1] + floatsin(yaw + turn[i], degrees) * radius;
		from[2] = mid[2];
		engfunc(EngFunc_TraceLine, mid, from, RB_IGNORE_MONSTERS, player, 0);
		get_tr2(0, TR_flFraction, frac);
		if (frac < 1.0)
		{
			continue;
		}
		to[0] = from[0];
		to[1] = from[1];
		to[2] = from[2] - 128.0;
		from[2] += 8.0;
		engfunc(EngFunc_TraceHull, from, to, RB_IGNORE_MONSTERS, RB_HULL_HUMAN, id, 0);
		get_tr2(0, TR_flFraction, frac);
		if (get_tr2(0, TR_StartSolid) || frac >= 1.0)
		{
			continue;
		}
		get_tr2(0, TR_vecEndPos, to);
		new bool:taken = in_portal(to);
		for (new p = 1; p <= g_maxplayers && !taken; p++)
		{
			if (p != id && is_user_alive(p))
			{
				pev(p, pev_origin, o);
				taken = (o[0] - to[0]) * (o[0] - to[0]) + (o[1] - to[1]) * (o[1] - to[1]) < 1296.0 && floatabs(o[2] - to[2]) < 200.0;
			}
		}
		if (taken)
		{
			continue;
		}
		new Float:still[3];
		engfunc(EngFunc_SetOrigin, id, to);
		set_pev(id, pev_velocity, still);
		return true;
	}
	return false;
}

/// Whether a standing body at this place touches a portal of the map.
bool:in_portal(const Float:at[3])
{
	new e = -1, Float:lo[3], Float:hi[3];
	while ((e = engfunc(EngFunc_FindEntityByString, e, "classname", "trigger_teleport")) > 0)
	{
		pev(e, pev_absmin, lo);
		pev(e, pev_absmax, hi);
		if (at[0] + 16.0 >= lo[0] && at[0] - 16.0 <= hi[0] && at[1] + 16.0 >= lo[1] && at[1] - 16.0 <= hi[1] && at[2] + 36.0 >= lo[2] && at[2] - 36.0 <= hi[2])
		{
			return true;
		}
	}
	return false;
}

/// Why no bot is put beside a player where he is (WHERE THEY DO NOT COME, above): 0 it may, 1 a cell, 2 a ship, 3 a place that is being cleared, 4 a locked room. The
/// answer holds for a second, and while he stays there for five.
follow_kept_out(player)
{
	new Float:now = get_gametime(), Float:at[3];
	pev(player, pev_origin, at);
	new Float:old = now - g_kept_when[player];
	if (g_kept_when[player] > 0.0 && old >= 0.0 && (old < 1.0 || (old < 5.0 && g_kept_why[player] == 0 && get_distance_f(at, g_kept_at[player]) < 32.0)))
	{
		return g_kept_why[player];
	}
	g_kept_when[player] = now;
	g_kept_at[player] = at;
	new why = 0;
	if (in_cell(at))
	{
		why = 1;
	}
	else if (in_strange_ship(player, at))
	{
		why = 2;
	}
	else if (plugin_runs("ARP_H9Ships.amxx") && callfunc_begin("H9Ships_Clearing", "ARP_H9Ships.amxx") == 1)
	{
		callfunc_push_int(player);
		why = callfunc_end() ? 3 : 0;
	}
	if (!why && shut_in(player, at))
	{
		why = 4;
	}
	if (why != g_kept_why[player] && get_pcvar_num(g_cv_debug))
	{
		log_amx("[ROAMBOTS] player %d: his bots %s (%d).", player, why ? "do not come to where he is" : "come to him again", why);
	}
	g_kept_why[player] = why;
	return why;
}

/// Whether a place is in a cell of the map's jail: round one of the origins of its jailmod.ini, read once.
bool:in_cell(const Float:at[3])
{
	if (!g_cells)
	{
		g_cells = -1;
		new path[160], line[128], key[16], value[64], x[16], y[16], z[16], n = 0;
		new f = arp_map_file("jailmod.ini", path, charsmax(path)) ? fopen(path, "rt") : 0;
		while (f && !feof(f) && n < RB_CELLS)
		{
			fgets(f, line, charsmax(line));
			trim(line);
			if (parse(line, key, charsmax(key), value, charsmax(value)) == 2 && equali(key, "origin") && parse(value, x, charsmax(x), y, charsmax(y), z, charsmax(z)) == 3)
			{
				g_cell_at[n][0] = str_to_float(x);
				g_cell_at[n][1] = str_to_float(y);
				g_cell_at[n][2] = str_to_float(z);
				n++;
			}
		}
		if (f)
		{
			fclose(f);
		}
		if (n)
		{
			g_cells = n;
		}
	}
	for (new i = 0; i < g_cells; i++)
	{
		if (floatabs(at[0] - g_cell_at[i][0]) < RB_CELL_WIDE && floatabs(at[1] - g_cell_at[i][1]) < RB_CELL_WIDE && floatabs(at[2] - g_cell_at[i][2]) < RB_CELL_HIGH)
		{
			return true;
		}
	}
	return false;
}

/// Whether a player is in a ship (reTS' info_h9_subbsp: iuser1 its number, iuser2 0 at rest) that he has no right to board, or that lands or takes off.
bool:in_strange_ship(player, const Float:at[3])
{
	new e = -1, Float:lo[3], Float:hi[3];
	while ((e = engfunc(EngFunc_FindEntityByString, e, "classname", "info_h9_subbsp")) > 0)
	{
		new num = pev(e, pev_iuser1);
		if (num < 1)
		{
			continue;
		}
		pev(e, pev_absmin, lo);
		pev(e, pev_absmax, hi);
		if (at[0] < lo[0] || at[0] > hi[0] || at[1] < lo[1] || at[1] > hi[1] || at[2] < lo[2] || at[2] > hi[2])
		{
			continue;
		}
		if (pev(e, pev_iuser2) || g_no_ships || !(ARP_ShipRight(player, num) & 1))
		{
			return true;
		}
	}
	return false;
}

/*
 * Whether a player is in a room all of whose ways out are locked doors of properties he may not open. Nothing in the map says where a property is, so the room is walked through from him in
 * steps of RB_ROOM_STEP: a shut door he may open is no wall, one he may not is. RB_ROOM_FAR away from him it is out in the open. It goes straight on as long as it
 * can, so in the open that takes some dozen steps.
 */
bool:shut_in(player, const Float:at[3])
{
	if (g_no_props)
	{
		return false;
	}
	static Float:spot[RB_ROOM_MOST][3], cell[RB_ROOM_MOST][2], seen[RB_ROOM_HALF * 2 + 1][RB_ROOM_HALF * 2 + 1], stamp;
	static const way[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
	new n = 1, made = 1, bool:barred = false, Float:to[3], Float:from[3];
	stamp++;
	spot[0] = at;
	cell[0][0] = cell[0][1] = RB_ROOM_HALF;
	seen[RB_ROOM_HALF][RB_ROOM_HALF] = stamp;
	while (n > 0)
	{
		n--;
		new cx = cell[n][0], cy = cell[n][1];
		from = spot[n];
		for (new w = 0; w < 4; w++)
		{
			new x = cx + way[w][0], y = cy + way[w][1];
			if (x < 0 || y < 0 || x > RB_ROOM_HALF * 2 || y > RB_ROOM_HALF * 2)
			{
				return false;
			}
			if (seen[x][y] == stamp)
			{
				continue;
			}
			to[0] = from[0] + way[w][0] * RB_ROOM_STEP;
			to[1] = from[1] + way[w][1] * RB_ROOM_STEP;
			to[2] = from[2];
			if (!room_step(player, from, to, barred))
			{
				continue;
			}
			if (get_distance_f(at, to) > RB_ROOM_FAR || ++made > RB_ROOM_MOST || n >= RB_ROOM_MOST)
			{
				return false;
			}
			seen[x][y] = stamp;
			spot[n] = to;
			cell[n][0] = x;
			cell[n][1] = y;
			n++;
		}
	}
	return barred;
}

/// One step of shut_in: whether a body gets from one place to the next, over a stair too; to comes down to the floor. barred: a door that he may not open was in the way.
bool:room_step(player, const Float:from[3], Float:to[3], &bool:barred)
{
	new Float:a[3], Float:b[3], Float:frac, name[33];
	for (new lift = 0; lift < 2; lift++)
	{
		new skip = player;
		a = from;
		b[0] = to[0];
		b[1] = to[1];
		a[2] = from[2] + 32.0 * lift;
		b[2] = a[2];
		for (new doors = 0; doors < 3; doors++)
		{
			engfunc(EngFunc_TraceLine, a, b, RB_IGNORE_MONSTERS, skip, 0);
			get_tr2(0, TR_flFraction, frac);
			if (frac >= 1.0)
			{
				b[2] = a[2] - 200.0;
				a[0] = to[0];
				a[1] = to[1];
				engfunc(EngFunc_TraceLine, a, b, RB_IGNORE_MONSTERS, player, 0);
				get_tr2(0, TR_flFraction, frac);
				if (frac >= 1.0)
				{
					return false;
				}
				get_tr2(0, TR_vecEndPos, to);
				to[2] += 36.0;
				return true;
			}
			new hit = get_tr2(0, TR_pHit);
			if (hit <= g_maxplayers || !pev_valid(hit))
			{
				break;
			}
			pev(hit, pev_classname, name, charsmax(name));
			if (contain(name, "door") == -1)
			{
				break;
			}
			if (door_barred(player, hit))
			{
				barred = true;
				return false;
			}
			skip = hit;
		}
	}
	return false;
}

/// Whether a door is one of a locked property that a player may not open: the core's own test of the use key (its H9_DoorUse).
bool:door_barred(player, door)
{
	new name[33], none[1];
	none[0] = 0;
	pev(door, pev_targetname, name, charsmax(name));
	new property = ARP_PropertyMatch(name, door, "");
	if (property < 1 || !ARP_PropertyGetLocked(property) || ARP_H9_PropertyKey(property, player))
	{
		return false;
	}
	if (g_fw_door == -1)
	{
		g_fw_door = CreateMultiForward("ARP_H9_DoorAsk", ET_STOP2, FP_CELL, FP_CELL, FP_CELL, FP_CELL, FP_ARRAY, FP_CELL);
	}
	new answer = 0;
	if (g_fw_door > 0 && ExecuteForward(g_fw_door, answer, player, property, door, 1, PrepareArray(none, 1, 0), 1) && answer >= 1 && answer <= 3)
	{
		return answer == 3;
	}
	return !(ARP_PropertyGetAccess(property) & ARP_GetUserAccess(player));
}

/*
 * THE PLACES OF A SIEGE (Apollo RP's arp_h9_siege_places; 0: the bots of a siege go where they went before it). The bots of both sides are in the town in siege: the raised citizens in
 * the town whose side they were dealt (siege_deal), the Republic's and the Insurrection's bots, when their faction is a side of a siege, shared out evenly over the towns where it is
 * one (siege_towns). With every town of the map in siege nothing is bound to a town (siege_all).
 *
 * siege_spots.ini (configs\arp\maps\<map>\, written by export-map\siegespots.mjs from the map, its waypoints, zones.ini and siege.ini; hand edits are welcome) has for each town:
 *     [<town>]                       its key in siege.ini
 *     front "<x y z>" "<x y z>"      the box RCBot's goals for them lie in, round the claim console; without it the town's zone
 *     gate <targetname>              a police gate on the way to the console, at most RB_GATES
 *     attack <x> <y> <z> <yaw>       a place of the side that attacks, a standing player's origin, at most RB_SIEGE_SPOTS
 *     defend <x> <y> <z> <yaw>       a place of the side that holds the town
 * A bot back on its feet, or stuck, is put at a place of its side that is free and that no player sees; with none, or no file, at a waypoint of the town that no player sees; else as
 * outside a siege. Once a second at most one bot that should be in a town in siege and is not, or that was in one and has none any more, is moved the same way (siege_move): only when it
 * has nothing on its hands (siege_free: it fights nobody, follows nobody) and no player sees it. For the same reason the citizens take up arms and lay them down only when no player sees
 * it (siege_out_of_sight); one that still waits to rise is a Proletarian and nobody's enemy (siege_waits). .insurgency and .civilians wait for nobody.
 *
 * A GATE is shut in peace. A bot of the side that attacks opens a shut gate of the town in siege it stands at (siege_gates), while arp_h9_siege_doors is on and ARP_SiegeDoors says that
 * the siege has opened that door to everybody: it says so of the police doors of that town alone, never of a home, a shop, a bank or a door siege.ini keeps shut.
 */

/// arp_h9_siege_places, which ARP_SiegeAlarm registers: 0 without it.
bool:places_on()
{
	return get_cvar_num("arp_h9_siege_places") > 0;
}

/// siege_spots.ini of this map. A town it does not name has no places.
load_siege_spots()
{
	for (new t = 0; t < RB_TOWNS; t++)
	{
		g_front_on[t] = false;
		g_gates[t] = 0;
		g_siege_spots[t * 2] = 0;
		g_siege_spots[t * 2 + 1] = 0;
	}
	new path[160];
	if (!g_town_count || !arp_map_file("siege_spots.ini", path, charsmax(path)))
	{
		return;
	}
	new f = fopen(path, "rt");
	if (!f)
	{
		return;
	}
	new line[160], word[16], a[48], b[48], c[16], d[16], t = -1, n = 0;
	while (!feof(f))
	{
		fgets(f, line, charsmax(line));
		trim(line);
		if (!line[0] || line[0] == ';')
		{
			continue;
		}
		if (line[0] == '[')
		{
			replace(line, charsmax(line), "]", "");
			t = -1;
			for (new k = 0; k < g_town_count; k++)
			{
				if (equali(g_town_key[k], line[1]))
				{
					t = k;
				}
			}
			if (t < 0)
			{
				log_amx("[ROAMBOTS] %s: siege.ini has no town %s.", path, line[1]);
			}
			continue;
		}
		a[0] = b[0] = c[0] = d[0] = 0;
		parse(line, word, charsmax(word), a, charsmax(a), b, charsmax(b), c, charsmax(c), d, charsmax(d));
		if (t < 0 || !a[0])
		{
			continue;
		}
		if (equali(word, "front"))
		{
			new Float:p[3], Float:q[3];
			if (point_of(a, p) && point_of(b, q))
			{
				for (new k = 0; k < 3; k++)
				{
					g_front_min[t][k] = floatmin(p[k], q[k]);
					g_front_max[t][k] = floatmax(p[k], q[k]);
				}
				g_front_on[t] = true;
			}
		}
		else if (equali(word, "gate"))
		{
			if (g_gates[t] < RB_GATES)
			{
				copy(g_gate[t * RB_GATES + g_gates[t]++], RB_NAME_LEN, a);
			}
		}
		else if ((equali(word, "attack") || equali(word, "defend")) && c[0])
		{
			new list = t * 2 + (equali(word, "defend") ? 1 : 0);
			if (g_siege_spots[list] < RB_SIEGE_SPOTS)
			{
				new s = list * RB_SIEGE_SPOTS + g_siege_spots[list]++;
				g_siege_spot[s][0] = str_to_float(a);
				g_siege_spot[s][1] = str_to_float(b);
				g_siege_spot[s][2] = str_to_float(c);
				g_siege_yaw[s] = str_to_float(d);
				n++;
			}
		}
	}
	fclose(f);
	log_amx("[ROAMBOTS] %s: %d places for the bots of a siege.", path, n);
}

/// "x y z" read into a point; false for anything else.
bool:point_of(const text[], Float:at[3])
{
	new x[16], y[16], z[16];
	if (parse(text, x, charsmax(x), y, charsmax(y), z, charsmax(z)) != 3)
	{
		return false;
	}
	at[0] = str_to_float(x);
	at[1] = str_to_float(y);
	at[2] = str_to_float(z);
	return true;
}

/// The side one of our bots is on in a siege: what a citizen fights for, else its faction.
siege_side_of(id)
{
	return is_citizen(id) ? fights_for(id) : rb_team_of(id);
}

/// Whether a bot's side attacks a town.
bool:siege_attacks(id, t)
{
	return g_siege_att[t] && siege_side_of(id) == g_siege_att[t];
}

/// Whether the whole map is in siege: every town that has a box. On a map with one town only when no waypoint lies outside its zone.
bool:siege_all()
{
	new towns = 0;
	for (new t = 0; t < g_town_count; t++)
	{
		if (g_town_boxed[t])
		{
			if (!g_siege_att[t])
			{
				return false;
			}
			towns++;
		}
	}
	if (towns != 1)
	{
		return towns > 1;
	}
	for (new s = 0; s < g_wpt_count; s++)
	{
		if (g_wpt_town[s] < 0)
		{
			return false;
		}
	}
	return true;
}

/// Each of our bots' town in siege (g_siege_town, the town's number + 1, 0 for none), once a second. A faction's bot keeps its town while no more than an even share of its faction's
/// are there; the others go where the fewest are.
siege_towns()
{
	new bool:on = g_active && g_sieges > 0 && places_on() && !siege_all(), bool:fight = siege_fight();
	for (new id = 1; id <= g_maxplayers; id++)
	{
		if (!g_citizen[id] || !is_faction_bot(id) || !on)
		{
			new t = on && fight && is_citizen(id) && g_siege_place[id] ? (g_siege_place[id] - 1) / 2 : -1;
			g_siege_town[id] = t >= 0 && (g_town_boxed[t] || g_front_on[t]) ? t + 1 : 0;
		}
	}
	for (new kind = RB_FACTION_MSR; on && kind <= RB_FACTION_INS; kind++)
	{
		new side = kind == RB_FACTION_MSR ? RB_TEAM_MSR : RB_TEAM_INSURRECTION;
		new kept[RB_TOWNS], bots = 0, towns = 0, mask = 0;
		for (new t = 0; t < g_town_count; t++)
		{
			if (g_siege_att[t] && (g_siege_att[t] == side || g_siege_def[t] == side) && (g_town_boxed[t] || g_front_on[t]))
			{
				mask |= 1 << t;
				towns++;
			}
		}
		for (new id = 1; id <= g_maxplayers; id++)
		{
			bots += g_citizen[id] && g_faction[id] == kind && !g_hunts[id] ? 1 : 0;
		}
		new share = towns ? (bots + towns - 1) / towns : 0;
		for (new pass = 0; pass < 2; pass++)
		{
			for (new id = 1; id <= g_maxplayers; id++)
			{
				if (!g_citizen[id] || g_faction[id] != kind)
				{
					continue;
				}
				new t = g_siege_town[id] - 1;
				if (pass == 0)
				{
					if (t >= 0 && (g_hunts[id] || !(mask & (1 << t)) || kept[t] >= share))
					{
						g_siege_town[id] = t = 0;
						continue;
					}
					if (t >= 0)
					{
						kept[t]++;
					}
				}
				else if (t < 0 && !g_hunts[id])
				{
					for (new k = 0; k < g_town_count; k++)
					{
						if ((mask & (1 << k)) && (t < 0 || kept[k] < kept[t]))
						{
							t = k;
						}
					}
					if (t >= 0)
					{
						g_siege_town[id] = t + 1;
						kept[t]++;
					}
				}
			}
		}
	}
}

/// The town in siege a bot is in now, -1 for none: a citizen has one once it is raised.
siege_town(id)
{
	return g_siege_town[id] && (!is_citizen(id) || g_insurgent[id]) ? g_siege_town[id] - 1 : -1;
}

/// What tsrp_roambots_factions says of a bot in a siege: its town, and RCBot's mark for it, with which the waypoints behind the gates are goals too (rcbot-patch CHANGE 22). 0 for none.
siege_bits(id)
{
	new t = siege_town(id);
	return t >= 0 ? (1 << t) | RB_SIEGE_BIT : 0;
}

/// A citizen that is to fight for another side and has not risen, because somebody may see it: until then it is what it was.
bool:siege_waits(id)
{
	return siege_fight() && is_citizen(id) && is_user_alive(id) && !g_insurgent[id] && g_ts_team[id] == RB_TEAM_PROLETARIAN && places_on();
}

/// Whether a citizen may change now: in a siege, and after one, only where no player sees it.
bool:siege_out_of_sight(id, bool:rise)
{
	return !places_on() || !(rise ? siege_fight() : g_siege_quiet) || hunt_unseen(id);
}

/// Whether a bot is in its town in siege: in the town's zone, or in its front.
bool:siege_there(id, t)
{
	new Float:at[3];
	pev(id, pev_origin, at);
	return (g_town_boxed[t] && point_in(at, g_town_min[t], g_town_max[t])) || (g_front_on[t] && point_in(at, g_front_min[t], g_front_max[t]));
}

bool:point_in(const Float:at[3], const Float:lo[3], const Float:hi[3])
{
	return at[0] >= lo[0] && at[0] <= hi[0] && at[1] >= lo[1] && at[1] <= hi[1] && at[2] >= lo[2] && at[2] <= hi[2];
}

/// A bot that may be moved: nothing on its hands (bot_free), in no talk, and it has not fired for RB_LAW_CALM seconds.
bool:siege_free(id, Float:now)
{
	return bot_free(id, g_faction[id], now) && !g_talk_with[id] && !g_heed_with[id]
		&& (g_fired_at[id] <= 0.0 || now < g_fired_at[id] || now - g_fired_at[id] > RB_LAW_CALM);
}

/// A bot of a siege is put at a place of its side in its town, else at a waypoint of the town, where no player sees it. False, and it is where it was, for any other bot or when there is none.
bool:place_siege(id)
{
	new t = siege_town(id);
	if (t < 0)
	{
		g_siege_in[id] = false;
		return false;
	}
	new bool:att = siege_attacks(id, t), list = t * 2 + (att ? 0 : 1), n = g_siege_spots[list];
	new start = n ? random_num(0, n - 1) : 0;
	for (new k = 0; k < n; k++)
	{
		new s = list * RB_SIEGE_SPOTS + (start + k) % n;
		if (spot_clear(g_siege_spot[s], id, false) && hunt_hidden(g_siege_spot[s], id))
		{
			move_to(id, g_siege_spot[s]);
			new Float:face[3];
			face[1] = g_siege_yaw[s];
			set_pev(id, pev_angles, face);
			set_pev(id, pev_v_angle, face);
			siege_placed(id, t, att, g_siege_spot[s], "its side's place");
			g_n_siege_put++;
			return true;
		}
	}
	for (new tries = 0; tries < RB_HUNT_TRIES && g_wpt_in[t] > 0; tries++)
	{
		new s = g_wpt_by_town[g_wpt_first[t] + random_num(0, g_wpt_in[t] - 1)];
		if (spot_clear(g_wpt[s], id, false) && hunt_hidden(g_wpt[s], id))
		{
			move_to(id, g_wpt[s]);
			siege_placed(id, t, att, g_wpt[s], "a waypoint");
			g_n_siege_wpt++;
			return true;
		}
	}
	g_n_siege_none++;
	return false;
}

siege_placed(id, t, bool:att, const Float:at[3], const what[])
{
	g_siege_in[id] = true;
	if (get_pcvar_num(g_cv_debug))
	{
		log_amx("[ROAMBOTS] siege: bot %d (side %d, %s) put in %s at %s (%d %d %d).", id, siege_side_of(id), att ? "attacks" : "defends", g_town_key[t], what,
			floatround(at[0]), floatround(at[1]), floatround(at[2]));
	}
}

/// Once a second: one bot that belongs in a town in siege and is elsewhere, or that was in one and has none any more, is moved where no player sees it go or come. A citizen whose siege
/// is over comes home as it lays down its arms.
siege_move()
{
	static last;
	new Float:now = get_gametime();
	for (new k = 1; k <= g_maxplayers; k++)
	{
		new id = (last + k - 1) % g_maxplayers + 1;
		if (!g_citizen[id] || !is_user_alive(id))
		{
			continue;
		}
		new t = siege_town(id);
		if (t >= 0)
		{
			if (siege_there(id, t))
			{
				g_siege_in[id] = true;
				continue;
			}
		}
		else if (!g_siege_in[id] || (is_citizen(id) && (!g_sieges || !siege_fight())))
		{
			continue;
		}
		if (!siege_free(id, now) || !hunt_unseen(id))
		{
			continue;
		}
		last = id;
		if (t >= 0)
		{
			if (place_siege(id))
			{
				g_n_siege_moved++;
			}
			return;
		}
		g_hidden_only = true;
		if (place_faction(id) || place_citizen(id) || place_at_spawn(id))
		{
			g_siege_in[id] = false;
			g_n_siege_home++;
			if (get_pcvar_num(g_cv_debug))
			{
				log_amx("[ROAMBOTS] siege: bot %d is home again.", id);
			}
		}
		g_hidden_only = false;
		return;
	}
}

/// Once a second: a shut gate of a town in siege is opened by a bot that attacks the town and stands at it (A GATE, above).
siege_gates()
{
	if (g_no_props || !g_sieges || !places_on() || get_cvar_num("arp_h9_siege_doors") <= 0)
	{
		return;
	}
	for (new t = 0; t < g_town_count; t++)
	{
		for (new g = 0; g_siege_att[t] && g < g_gates[t]; g++)
		{
			new door = -1;
			while ((door = engfunc(EngFunc_FindEntityByString, door, "targetname", g_gate[t * RB_GATES + g])) > 0)
			{
				new by = gate_shut(door) ? gate_attacker(door, t) : 0;
				if (by && gate_open_to_all(door, g_gate[t * RB_GATES + g], by))
				{
					dllfunc(DLLFunc_Use, door, by);
					g_n_gates++;
					if (get_pcvar_num(g_cv_debug))
					{
						log_amx("[ROAMBOTS] siege: bot %d opens the gate %s of %s.", by, g_gate[t * RB_GATES + g], g_town_key[t]);
					}
				}
			}
		}
	}
}

/// Whether an entity is a door at rest where the map has it shut: a brush door's origin is how far it has moved, and a turning one's angles.
bool:gate_shut(door)
{
	new cls[24], Float:v[3];
	pev(door, pev_classname, cls, charsmax(cls));
	if (!equal(cls, "func_door") && !equal(cls, "func_door_rotating"))
	{
		return false;
	}
	pev(door, pev_velocity, v);
	new Float:moves = vector_length(v);
	pev(door, pev_avelocity, v);
	moves += vector_length(v);
	pev(door, pev_origin, v);
	if (equal(cls, "func_door_rotating"))
	{
		pev(door, pev_angles, v);
	}
	return moves <= 0.0 && vector_length(v) <= 1.0;
}

/// A living bot of the side that attacks a town, in that siege, within RB_GATE_REACH of a door; 0 for none.
gate_attacker(door, t)
{
	new Float:lo[3], Float:hi[3], Float:at[3];
	pev(door, pev_absmin, lo);
	pev(door, pev_absmax, hi);
	for (new k = 0; k < 3; k++)
	{
		lo[k] -= k == 2 ? 36.0 : RB_GATE_REACH;
		hi[k] += k == 2 ? 36.0 : RB_GATE_REACH;
	}
	for (new id = 1; id <= g_maxplayers; id++)
	{
		if (g_citizen[id] && is_user_alive(id) && siege_town(id) == t && siege_attacks(id, t))
		{
			pev(id, pev_origin, at);
			if (point_in(at, lo, hi))
			{
				return id;
			}
		}
	}
	return 0;
}

/// Whether ARP_SiegeDoors says that a siege has opened a door to everybody (2, its ARP_H9_DoorAsk). It answers about people it saw come in, so after the bot everybody is asked for.
bool:gate_open_to_all(door, name[], bot)
{
	new property = ARP_PropertyMatch(name, door, "");
	if (property < 1 || !plugin_runs("ARP_SiegeDoors.amxx"))
	{
		return false;
	}
	for (new p = 0; p <= g_maxplayers; p++)
	{
		new who = p ? p : bot;
		if (!is_user_connected(who) || callfunc_begin("ARP_H9_DoorAsk", "ARP_SiegeDoors.amxx") != 1)
		{
			continue;
		}
		callfunc_push_int(who);
		callfunc_push_int(property);
		callfunc_push_int(door);
		callfunc_push_int(1);
		callfunc_push_str("");
		callfunc_push_int(0);
		new answer = callfunc_end();
		if (answer)
		{
			return answer == 2;
		}
	}
	return false;
}

/// amx_roambots: the places of the sieges.
places_status(id)
{
	console_print(id, "  siege places (arp_h9_siege_places %d, arp_h9_siege_doors %d)%s: put at a place %d, at a waypoint %d, none free and unseen %d; brought in %d, home %d, gates opened %d",
		get_cvar_num("arp_h9_siege_places"), get_cvar_num("arp_h9_siege_doors"), g_sieges && siege_all() ? ", the whole map is in siege" : "", g_n_siege_put, g_n_siege_wpt, g_n_siege_none,
		g_n_siege_moved, g_n_siege_home, g_n_gates);
	for (new t = 0; t < g_town_count; t++)
	{
		new att = 0, def = 0, there = 0;
		for (new b = 1; b <= g_maxplayers; b++)
		{
			if (!g_citizen[b] || !is_user_connected(b) || siege_town(b) != t)
			{
				continue;
			}
			if (siege_attacks(b, t))
			{
				att++;
			}
			else
			{
				def++;
			}
			there += is_user_alive(b) && siege_there(b, t) ? 1 : 0;
		}
		console_print(id, "  %s: %d places to attack from, %d to defend, %d gates, %s; %d bots attack, %d defend, %d of them there", g_town_key[t], g_siege_spots[t * 2],
			g_siege_spots[t * 2 + 1], g_gates[t], g_front_on[t] ? "a front" : "no front", att, def, there);
	}
}

/// amx_roambots: the factions' bots, the towns and what RCBot is told.
factions_status(id)
{
	new have[RB_KINDS], want[RB_KINDS], pending;
	kinds_wanted(count_bots(have, pending), want);
	console_print(id, "  factions: Middle Sea Republic %d of %d (tsrp_roambots_msr_count %d), Insurrection %d of %d (tsrp_roambots_ins_count %d), citizens %d of %d, %d not taken on yet",
		have[RB_FACTION_MSR], want[RB_FACTION_MSR], get_pcvar_num(g_cv_msr_count), have[RB_FACTION_INS], want[RB_FACTION_INS],
		get_pcvar_num(g_cv_ins_count), have[RB_FACTION_CITIZEN], want[RB_FACTION_CITIZEN], pending);
	console_print(id, "  patrol %d  siege %s (ARP_Siege %s)  armed %d  placed in a town %d  no place found %d",
		get_pcvar_num(g_cv_patrol), siege_any() ? "on" : "off", g_no_siege ? "missing" : "loaded", g_n_farmed, g_n_fplaced, g_n_fplace_failed);
	new line[256], len = 0;
	line[0] = 0;
	for (new t = 0; t < g_town_count; t++)
	{
		len += formatex(line[len], charsmax(line) - len, "%s%s (%s) %s held by %d, %d waypoints", t ? "; " : "", g_town_key[t], g_town_zone[t],
			g_town_boxed[t] ? "boxed" : "no box", town_holder(t), g_wpt_in[t]);
	}
	console_print(id, "  towns: %s", g_town_count ? line : "none (no siege.ini)");
	console_print(id, "  hunters wanted: %d of the Republic, %d of the Insurrection; hunts %d  hunters %d  put near %d  no place %d  killed %d  (%d waypoints, %d paths)",
		g_hunt_want[RB_FACTION_MSR], g_hunt_want[RB_FACTION_INS], g_n_hunts, g_n_hunters, g_n_hunt_placed, g_n_hunt_no_place, g_n_hunt_killed,
		g_wpt_count, g_way_count);
	console_print(id, "  .follow: %d taken under command, put beside their player %d, kept out where he was %d  tsrp_roambots_follow: %s", g_n_follows, g_n_follow_put, g_n_follow_kept,
		g_follow_now[0] ? g_follow_now : "(empty)");
	console_print(id, "  tsrp_roambots_factions: %s", g_factions_now[0] ? g_factions_now : "(empty)");
	console_print(id, "  tsrp_roambots_sides: %s", g_sides_now[0] ? g_sides_now : "(empty)");
	for (new t = 0; t < g_town_count; t++)
	{
		if (g_siege_att[t])
		{
			new count[RB_TOWNS * 2];
			siege_counts(count);
			console_print(id, "  siege of %s: side %d attacks with %d citizens, side %d holds it with %d", g_town_key[t], g_siege_att[t], count[t * 2], g_siege_def[t], count[t * 2 + 1]);
		}
	}
	places_status(id);
}
