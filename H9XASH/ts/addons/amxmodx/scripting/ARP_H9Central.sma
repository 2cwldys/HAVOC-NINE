/*
 * ARP_H9Central -- Apollo RP on HAVOC 9's central database (h9web modules/presence/arp.js, docs\ARP_CENTRAL.txt).
 *
 * arp_h9_central 1 (the default): a server havoc9.org authenticates keeps its players' characters in the central
 * database, so a character is the same on every HAVOC 9 server. arp_h9_central 0: the server is Apollo RP as it was, on
 * its own local database and its own admins. A server havoc9.org does not authenticate (modified, not enrolled, or
 * h9_authenticated 0) is told so by the first call and plays local for the rest of the map. So is one whose map is not on the central lists
 * (h9web modules/presence/arpmaps.js): every call names the map, when it started and the SHA-256 of its file. When the map is taken off its
 * list while it is played, everybody in play is saved for arp_h9_central_grace seconds more, and goes on with a local character then.
 *
 * With central on:
 *   - Once ARP has loaded a player (its Player_Ready event), he is held (frozen, the ARP menus and item use closed) at the
 *     character screen: his characters, each with its money and where it was last played, and the empty slots. He picks
 *     one, or makes one (its name typed in the chat line), and the server claims it: the central database leases it to
 *     this server alone, and its money, bank, job, hunger, access and items replace what ARP had loaded.
 *   - ARP's own saves (its timer, a map end, a disconnect: the Player_Save event) send the character to the central
 *     database too; a disconnect sends the last save and ends the lease, so the next server loads exactly that.
 *   - That release says how he left (clean): the clean way is the logout countdown (ARP_H9Logout calls H9Central_CleanExit
 *     before it lets him go), the character screen, or an ordinary disconnect where there is no countdown for him; a game
 *     that went silent (a crash, a lost connection) or a quit that skipped the countdown is not. A kick says nothing. The
 *     database marks the character, and the next claim says so: with arp_h9_central_unsafe_notice 1 he is told, once, by a
 *     banner after the one that says he is connected, and a line in the chat.
 *   - The ships (ARP_H9Ships) are central as well. A trade with a ship sends the ship and whoever took part together, in
 *     one commit, a tenth of a second later.
 *   - So are the factions that players make (ARP_H9Factions). What a player changes about one goes in his save (op), the
 *     database decides, and its answer is handed on.
 *   - After a map change the character he had in play is loaded again without asking.
 *   - Another of his characters can be taken while one is in play: that one is saved and let go first.
 *   - What this map does not know is left as it is in the database: items it has no such item for, a job it does not
 *     offer, the uniform, the faction or the guns when the plugin that keeps them does not run here.
 *   - The leases of this server's players are renewed every renewSeconds (the database says how often); a server that
 *     stops lets them run out.
 *   - Admin rights are the central table's: the letters arp_admin_access names are taken off every player and given back
 *     only to an account the central table names (H9's site admins have them all). Local admins have no ARP admin rights,
 *     and every 2 seconds each player's admin letters are set back to exactly what the central table gave, so no local
 *     way of granting them (ARP's config menu, a command, a job's access) lasts.
 *   - Accounts that H9's site admins bar from the Republic or the Insurrection (h9web modules/presence/arpbars.js) cannot serve there with any character.
 *     The bars come with each load and each renewal. A barred member leaves the faction then and is told why; the recruiters ask H9Central_FactionBar.
 *   - A player whose game cannot prove his havoc9.org account is held at the screen and told to link his game.
 *   - Permanent death, when the central database has it on (its setting ck; arp_h9_central_ck shows it here): a character that dies, for any reason and on
 *     any map, is sent with what its body did not take, and buried there. Its player is at the character screen again. Its homes on this server go back on
 *     sale; those of characters that died elsewhere when this server next asks (Graves). Its ship is its crew's to claim (ARP_H9Ships).
 *     Cloning Insurance (arp_h9_cloning; ARP_Items makes the item, a doctor sells it, ARP_NPCs): a character that holds one is not buried. The death uses it up,
 *     and he comes back as from any death; arp_h9_cloning_spot names a place on a map where he comes back instead (empty: TS's own spawn).
 *
 * Where a character left a map (arp_h9_logoff_spot, ARP_H9Gate) is kept in its data as "spot:<map>": "<SHA-256 of the map's file> x y z yaw time", read from
 * ARP_H9Gate at each save (H9Gate_Spot; taken out when it has no place there, left as it is when ARP_H9Gate does not keep places) and handed to it as the
 * character comes into play (H9Gate_Loaded), only when the map's file is the same. Places on other maps older than SPOT_DAYS go at the next save.
 *
 * The uniform a character wears (ARP_Uniforms, docs\ARP_UNIFORMS.txt) is kept in its data as "uniform" and "uniform_model": read from
 * ARP_Uniforms.amxx at each save and handed to it at each load (callfunc: without that plugin neither field is written, and a load hands nothing).
 * The air of the character's space suit is kept the same way as "oxygen" (tenths of a percent, as text), and the character's "gender" is handed to
 * ARP_Uniforms at each load with it (H9Central_SpaceLoad; it picks a uniform's models by gender). This plugin never writes "gender".
 *
 * The adventure. One character is the same person on roleplay and on adventure maps. With msscript on the server its character screen is the one the player
 * sees (its commands and files: msscript/src/plugin/central.cpp and src/character/character.h), and the character's adventure part, msscript's own character
 * file in base64 with a summary, goes to the database with every save and comes back with every claim. Without msscript the text menu here is the screen, and
 * the adventure part stays in the database untouched. msscript asks for what the player chose with
 *   arp_h9_central_pick <player> <slot>, arp_h9_central_new <player> <slot> <gender 0|1> "<name>" [<base 0|1>], arp_h9_central_del <player> <slot>
 * The base look (the plain model chosen with the gender as the character was made: male proletarian_healthy 0 or proletarian 1, female prole_fem 0 or
 * prole_bfem 1) is msscript's: it keeps it with the character in the adventure part and gives it as the model of the character in play, which Apollo RP
 * then takes as the player's own (ARP_ForceModel: kept while his faction's list has it, given back after a uniform). Each save with an adventure part
 * writes it into the data as "base" (msscript's "base " line), and a claim hands that back to msscript; a character with none has 0.
 *   arp_h9_central_leave <player>   the character in play is saved and let go, and its player is at the screen again (msscript_central_out says when)
 *
 * Needs h9_presence (its key signs every call), the AmxxEasyHttp module and Apollo RP's core. ASCII only.
 */

#include <amxmodx>
#include <amxmisc>
#include <fakemeta>
#include <hamsandwich>
#include <easy_http>
#include <h9_clientid>
#include <h9_community>
#include <h9_presence>
#include <h9_vgui>
#include <ApolloRP>
#include <ApolloRP_H9Cfg>
#include <ApolloRP_Chat>
#include <ApolloRP_H9Cover>
#include <ApolloRP_H9Web>
#include <h9_uinfo> // h9_look_on: his game has h9_customvgui on

#pragma dynamic 65536

#define VERSION "0.3"
#define MAXPL 129
#define SLOTS 8
#define MAX_BODY 49152       // h9web takes 65536 bytes a call
#define MAX_ITEMS 2048
#define ADV_MAX 16384        // the adventure file's longest, as h9web's adventureMax
#define MAX_SAVES 48         // in one commit, as h9web's
#define MAX_SHIPS 16
#define LOST_TRIES 10        // how often the last save of somebody who left is sent again
#define TASK_COMMIT 9001
#define AGAIN_SECONDS 180    // a character put away this long before the map started is loaded again without asking
#define SPOT_DAYS 7          // a place a character left a map at counts this long (ARP_H9Gate's)
#define SPOT_OLD 8           // places on other maps that have run out, taken out at a save

enum { ST_NONE = 0, ST_SCREEN, ST_CLAIM, ST_LOADED, ST_LEAVE }   // ST_LEAVE: saved and let go, for another of his

new p_central, p_debug, p_grace, p_ck
new bool:g_dead[MAXPL]             // his character is dead for good: it is being buried
new g_ckHow[MAXPL][96]             // and what it died of, for the notice (arp_h9_ck_notice)
new g_ckBy[MAXPL][48]              // what another plugin hurts him with (H9Central_DeathBy),
new Float:g_ckByAt[MAXPL]          // and when it said so
new const CK_SOUND[] = "h9/ck/toll.wav"
new bool:g_ckSound
new p_ckNote
new p_ckReuse                      // h9_ck_reusename: a dead character's name may be used again
new p_clone, p_cloneSpot           // arp_h9_cloning, arp_h9_cloning_spot
new bool:g_cloned[MAXPL]           // Cloning Insurance has just saved him: his next spawn is the clone's
new Float:g_clonedAt[MAXPL]        // when it did
new const CLONE_ITEM[] = "Cloning Insurance"
#define CLONE_TASK 48600
new p_door                         // arp_h9_opendoor: arp_opendoor works
new bool:g_use            // this map uses the central database (arp_h9_central)
new bool:g_useSaid
new bool:g_off            // havoc9.org does not authenticate this server: local for the rest of the map
new g_renewSeconds = 60
new g_noAuth             // since when havoc9.org has refused this server, 0: it does not
new g_map[64], g_mapAt, g_mapSum[65]   // what every call says of the map: its name, when it started, the SHA-256 of its file
new bool:g_offList       // local for the rest of the map because the map is not on the central list
new g_closeAt            // the map was taken off the list while it is played: when those in play go on with their local characters
new bool:g_closing       // that time has come: the last saves are on their way
new bool:g_rekey[MAXPL]  // ARP loads him under the key of his central character: then it is claimed again
new const KEY[] = "H9:"  // in front of a central character's key in this server's database: what it has here (its home) is never a local character's

new g_state[MAXPL], g_slot[MAXPL], g_rev[MAXPL], g_inv[MAXPL], g_invRev[MAXPL]
new g_bank[MAXPL], g_bankRev[MAXPL]   // the container of the kind bank (ARP_H9Vault), 0: he has none
new g_cid[MAXPL][40], g_adminBits[MAXPL], g_tries[MAXPL]
new g_own[MAXPL]            // the havoc9.org account whose characters he was shown: the one his own game has proved here (h9p_account); 0: none yet
new g_listOf[MAXPL][40]     // the player id the last list was asked for
new g_names[MAXPL][SLOTS][33], g_money[MAXPL][SLOTS], g_bankm[MAXPL][SLOTS], g_where[MAXPL][SLOTS][48], g_slots[MAXPL]
new bool:g_naming[MAXPL], g_newSlot[MAXPL]

new g_body[MAX_BODY], g_len, bool:g_full
new g_guns[2560]
#define WAIT_TASK 48200
new p_leave
new g_waitKey[MAXPL], g_waitLeft[MAXPL], Float:g_waitAt[MAXPL][3]   // who is about to leave by the plugin's own menu: the line picked, the seconds left, where he stood
new bool:g_ms[MAXPL]               // msscript shows his characters and has the adventure part of the one in play
new bool:g_advKeep[MAXPL]          // that part goes back at a save
new g_token[MAXPL][20]             // the load msscript's file must name
new g_next[MAXPL]                  // the slot to go on with once the one in play is let go
new bool:g_quiet[MAXPL]            // the list asked for is not to open the screen
new bool:g_asked[MAXPL]            // he has had the list once since he joined
new g_gender[MAXPL], g_newName[MAXPL][33]
new g_job[MAXPL][33], g_jobHere[MAXPL]   // a central job this map does not offer, and the one he has here instead
new Array:g_keep[MAXPL]            // the items this map does not have
new g_bar[MAXPL][3][144]           // why the Republic (1) and the Insurrection (2) do not take the character in play, "": they do
new Trie:g_last                    // player id -> the slot he had in play as the last map ended
new g_spotHere[MAXPL][64]          // where the character in play left this map: "x y z yaw time", "" none, "elsewhere": on another map since (out of the gate)
new g_spotOld[MAXPL][SPOT_OLD][48] // the keys of its places on other maps that have run out
new g_lastFile[128]
new g_adv[ADV_MAX + 8], g_advLevel, g_advGold, g_advTitle[41], g_advMap[33], g_advWorn[65], g_advHeld[160]
new g_advLook[32]                  // the player model the character wore in the world (msscript's "look " line), "" when not known
new g_advBase = -1                 // its base look (msscript's "base " line), -1 when not said
new const HEX[] = "0123456789abcdef"

// what of a player goes with the next commit: the character, its adventure part too, and the ships he traded with
enum { W_SAVE = 1, W_ADV = 2, W_PLAN = 4 }
new g_want[MAXPL]
new g_sent[MAXPL]                  // the commit he was last sent with, until it is answered
new bool:g_plan[MAXPL]             // a trade with a ship is in that one
new g_advSent[MAXPL]               // the commit his adventure part was last sent with
new g_again[MAXPL]                 // he was in a commit refused because of this ship
new Float:g_skip[MAXPL]            // the database refused his save: not sent before then
new g_member[MAXPL][24], g_account[MAXPL][24], g_charName[MAXPL][33]   // the character in play: c<character>, a<account>, its name
new g_op[MAXPL][192]               // what he changes about a faction, a crafting bench or a market stall, until it is answered
new g_opN[MAXPL], g_opSeen[MAXPL]  // its number, and the last one whose answer is in his money
new g_aboard[MAXPL], g_place[MAXPL][6], g_aboardCid[MAXPL][40]   // the ship he came here with, until his character is loaded
new g_course[MAXPL], g_courseTo[MAXPL][32], g_courseName[MAXPL][48]   // and the course his ship flies on in open space (arptravel.js)
new bool:g_renewNow
new g_commit, g_busy, Float:g_busyAt, Float:g_notBefore   // the last commit's number, the one on its way
new g_solo                         // so many commits have one player each
new g_leaving                      // while a last save is written: 1 the player disconnects, 2 he takes another character
new g_seqSec, g_seqNum, g_seqAhead
new bool:g_ending

// what the banner at the top of his screen said last
enum { SAID_NONE = 0, SAID_WAIT, SAID_LOCAL, SAID_MAP, SAID_CENTRAL, SAID_REFUSED, SAID_LINK }
#define WAIT_KEY 60   // seconds it says "connecting" while h9_presence has no key yet
// The link to havoc9.org (h9_presence's key, key_look). A map that uses the central database waits this long from its start for h9_presence to
// reach havoc9.org before it plays on this server's own database: the players who come meanwhile are held at "connecting", and never handed a
// local character as if it were their central one. A server h9_presence is not reaching at all (not enrolled, no account) goes local as before.
#define CONNECT_WAIT 150
#define LINK_LOST 10  // seconds without the key (or with h9_presence's reports refused and no call of this plugin taken for 90 s) before those in play are told
new p_local                        // arp_h9_central_local: 1 a map that cannot use the central database plays on this server's own characters, 0 it waits
new bool:g_localSaid               // that it waits was logged
new g_noLink                       // since when h9_presence says that no link is coming, 0: it does not
#define NO_LINK_WAIT 8             // seconds it must say so from the map's start before a map that may goes local
new bool:g_arpReady[MAXPL]         // Apollo RP has loaded him (Player_Ready)
new bool:g_locked[MAXPL]           // shut out of the world until a character is his (lock)
new g_lockSolid[MAXPL], Float:g_lockHurt[MAXPL], bool:g_lockHid[MAXPL]   // and what he was before
enum { WHY_NONE = 0, WHY_LINK, WHY_CHECK, WHY_BUSY }
new g_why[MAXPL]                   // why he has no characters yet, as he was last told (why_tell)
new g_fails[MAXPL]                 // lists in a row that havoc9.org did not answer
#define BURY_TASK 48800
#define BURY_WAIT 8.0              // seconds a dead character's player waits at most for its body to lie there
new Float:g_deadAt[MAXPL]          // when it died
new bool:g_buried[MAXPL]           // the database has buried it: he goes to the character screen once the body lies there
new bool:g_keyWait[MAXPL]          // held at "connecting" while h9_presence reaches havoc9.org: his central characters come once it has
new g_linkBad                      // since when the link has been down while the map is central, 0: it is up
new g_keyLost                      // since when those in play were told that it is down, 0: they were not
new g_lastOk                       // when a call of this plugin was last answered 200
new bool:g_localAsked              // H9Central_Local was put off because the link is still being reached (logged once)
new bool:g_noKey                   // the map went local because havoc9.org could not be reached in CONNECT_WAIT
new p_notice, g_said[MAXPL], g_waitFrom[MAXPL], p_webnote, bool:g_webSaid[MAXPL]
new bool:g_ownKick[MAXPL]   // put out by this plugin itself, for no doing of theirs
new g_webOpen = -1   // what the relay of this own game was told of h9_p2p_web, -1 nothing yet
new Float:g_saidAt[MAXPL]          // when it said that
#define CENTRAL_HOLD 8.0           // seconds the banner "CONNECTED TO THE CENTRAL DATABASE" stays

// how he leaves the server, for his release's clean (h9web arp.js, the lease)
enum { EXIT_UNSAID = 0, EXIT_CLEAN, EXIT_UNSAFE }
#define CLEAN_SECONDS 20.0         // a clean leave another plugin announced (H9Central_CleanExit) counts this long
#define SILENT_SECONDS 10.0        // a leave this long after his game's last move is a timeout: it crashed or lost the connection
#define COUNT_TASK 48400
new Float:g_cleanAt[MAXPL]         // when another plugin said he leaves the clean way now, 0.0: it did not
new Float:g_moveAt[MAXPL]          // when his game last sent a move (FM_CmdStart)
new bool:g_noCountdown[MAXPL]      // his game has no logout countdown (no cvar _h9_logout_wait): a disconnect is all it has
new g_exit[MAXPL]                  // how he left, read as he disconnects
new bool:g_reload[MAXPL]           // his claim now is the reload after a map change (havoc9.org: a local host's mark stays unread)
new p_unsafe                       // arp_h9_central_unsafe_notice
new p_names                        // arp_h9_central_names
new bool:g_starter[MAXPL]             // his first items were given as this character came into play: the mark that they are due goes with each save
new g_realName[MAXPL][33]          // his own name while his character's is his name on the server (arp_h9_central_names); "" for none
new bool:g_keepName                // a claim's answer unloads the last character before the next: the name is not given back between them
new bool:g_hostHeld                // the host of this local game: the mark havoc9.org holds on his character (host_mark)
new g_whyNot[176]                  // what havoc9.org said when it refused this server
new bool:g_unsafe[MAXPL], Float:g_unsafeAt[MAXPL]   // the claim said his character's last session ended unsafely: he is to be told, then
new g_hereAt, g_hereTries          // the list of this server's ships was asked for
new bool:g_checking                // because a commit was refused for a ship
new g_shipGuns[12289]
enum _:LOST { L_CID[40], L_SLOT, L_COMMIT, L_TRIES, L_PLAN, L_AGAIN, L_TEXT }   // L_COMMIT 0: waits to be sent again
new Array:g_lost

// the call a request was for, kept in its user data
enum { CALL_LIST = 1, CALL_CREATE, CALL_CLAIM, CALL_COMMIT, CALL_ADMIN, CALL_RENEW, CALL_DELETE, CALL_HERE, CALL_NUMBERS, CALL_SHIPS, CALL_SHIP, CALL_FIND, CALL_PORT, CALL_PORTS, CALL_DEPART, CALL_GRAVES,
	CALL_OPEN, CALL_RELAY, CALL_INVITE, CALL_UNINVITE, CALL_DOWN, CALL_CREWOFF, CALL_FACTIONS, CALL_SERVERS, CALL_ADVENTURES, CALL_SQUAD, CALL_FOLLOW, CALL_BENCHES, CALL_BENCHSET,
	CALL_STALLS, CALL_STALLSET, CALL_WEBGONE }

public plugin_precache()
{
	h9vgui_precache()
	if (h9_cfg_num("arp_h9_ck_notice", 0) && file_exists("sound/h9/ck/toll.wav", true))
	{
		precache_sound(CK_SOUND)
		g_ckSound = true
	}
}

public plugin_init()
{
	register_plugin("ARP_H9Central", VERSION, "HAVOC 9")
	p_central = register_cvar("arp_h9_central", "1")
	p_local = register_cvar("arp_h9_central_local", "1")
	g_use = h9_cfg_num("arp_h9_central", 1) != 0
	map_read()
	p_debug = register_cvar("arp_h9_central_debug", "0")
	p_notice = register_cvar("arp_h9_central_notice", "0")
	p_webnote = register_cvar("arp_h9_webnote", "0")
	h9vgui_init("arpcentral")
	p_grace = register_cvar("arp_h9_central_grace", "300")   // seconds havoc9.org may refuse this server before those in play get their local characters
	p_ck = register_cvar("arp_h9_central_ck", "0", FCVAR_SPONLY)
	p_ckNote = register_cvar("arp_h9_ck_notice", "0")
	p_ckReuse = register_cvar("h9_ck_reusename", "0")   // 1: a new character may have the name of one that died for good. havoc9.org takes it from a dedicated server or a site admin's own game
	set_pcvar_num(p_ck, 0)
	register_event("DeathMsg", "EventDeath", "a")
	p_clone = register_cvar("arp_h9_cloning", "0")
	p_cloneSpot = register_cvar("arp_h9_cloning_spot", "")
	register_event("ResetHUD", "EventSpawn", "be")
	set_task(40.0, "Graves")
	set_task(1800.0, "Graves", 0, _, _, "b")
	register_menucmd(register_menuid("ARP_H9Central_Screen"), 1023, "ScreenPick")
	register_clcmd("arp_h9_charname", "CmdName")
	p_leave = register_cvar("arp_h9_central_leavetime", "30")
	p_unsafe = register_cvar("arp_h9_central_unsafe_notice", "0")
	// 1: while a central character is in play its name is the player's name on the server (what admin commands, the scoreboard and the console
	// find him by); his own comes back when he leaves it. 0 (the plugin's own default): his own name stays
	p_names = register_cvar("arp_h9_central_names", "0")
	if (g_use)
	{
		register_forward(FM_CmdStart, "FwCmdStart")
		RegisterHam(Ham_Spawn, "player", "PlayerSpawned", 1)
	}
	ARP_RegisterChat("/characters", "CmdScreen", "- your central characters")
	register_srvcmd("arp_h9_central_status", "CmdStatus")
	register_srvcmd("arp_h9_central_pick", "SrvPick")
	register_srvcmd("arp_h9_central_new", "SrvNew")
	register_srvcmd("arp_h9_central_del", "SrvDel")
	register_srvcmd("arp_h9_central_leave", "SrvLeave")
	register_clcmd("arp_central_model", "CmdModel", -1, "<player> <model|off> - a central admin gives a player a model, with or without a uniform")
	p_door = register_cvar("arp_h9_opendoor", "0")
	register_clcmd("arp_opendoor", "CmdDoor", -1, "- a central admin opens or shuts the door he looks at, locked or not")
	register_clcmd("arp_central_skill", "CmdSkill", -1, "<player> <skill|all> <0-100> - a central admin sets a skill of a player")
	g_lost = ArrayCreate(LOST, 8)
	set_task(10.0, "Renew", 0, _, _, "b")
	set_task(2.0, "Enforce", 0, _, _, "b")
	last_read()
}

public plugin_cfg()
	ms_tell_mode()

// arp_h9_central as configs/arp/arp.cfg had it when the map started, where ARP_H9Ships reads it too. What is typed later does not count on
// this map: the characters in play and the ships would be left half saved
bool:central_set()
	return g_use

use_look()
{
	if ((get_pcvar_num(p_central) != 0) == g_use)
	{
		g_useSaid = false
		return
	}
	if (g_useSaid)
		return
	g_useSaid = true
	server_print("[arp_h9_central] The central database stays %s until this map ends.", g_use ? "ON" : "OFF")
	server_print("[arp_h9_central] To turn it %s, put arp_h9_central ^"%d^" in configs/arp/arp.cfg and change the map.", g_use ? "off" : "on", g_use ? 0 : 1)
	log_amx("[arp_h9_central] arp_h9_central was changed while the map runs: only the line in configs/arp/arp.cfg counts, from the next map on")
}

bool:central_on()
	return central_set() && !g_off && h9p_ready()

map_read()
{
	new path[80]
	get_mapname(g_map, charsmax(g_map))
	g_mapAt = get_systime()
	formatex(path, charsmax(path), "maps/%s.bsp", g_map)
	if (g_use && file_size(path) > 0)   // hash_file raises an error for a file that is not there
		hash_file(path, Hash_Sha256, g_mapSum, charsmax(g_mapSum))
}

dbg(const text[], any:...)
{
	if (!get_pcvar_num(p_debug))
		return
	new line[256]
	vformat(line, charsmax(line), text, 2)
	server_print("[arp_h9_central] %s", line)
}

// ---- ARP's events --------------------------------------------------------------------------------------------------

public ARP_Event(name[], data[], len)
{
	new id = len > 0 ? data[0] : 0
	if (equal(name, "Player_Ready"))
	{
		if (id < 1 || id >= MAXPL || is_user_bot(id))
			return PLUGIN_CONTINUE
		new bool:rekey = g_rekey[id]
		g_rekey[id] = false
		g_arpReady[id] = true
		if (!central_on())
		{
			// A map that is to be central gives nobody a local character while it is not known whether it will be: he waits, whatever
			// h9_presence says of its link. Local begins in key_give_up and go_local alone, for everybody
			if (central_waits())
				key_wait(id)
			else
			{
				if (central_set())
					log_amx("[arp_h9_central] #%d plays a local character: this map is local (%s)", get_user_userid(id), g_offList ? "not on the central list" : g_noKey ? "havoc9.org was not reached" : "havoc9.org does not authenticate this server")
				char_local(id)
			}
		}
		else
		{
			if (rekey)
			{
				claim(id, g_slot[id])
				return PLUGIN_CONTINUE
			}
			// ARP loaded him again from its local database while his central character was in play: what it loaded
			// is thrown away and the central copy claimed again (the lease is this server's), before anything saves
			if (g_state[id] == ST_LOADED)
			{
				hold(id, true)
				log_amx("[arp_h9_central] ARP reloaded %s from its local database: the central character is loaded again", g_cid[id])
				unload(id)
				claim(id, g_slot[id])
			}
			else
				screen_start(id)
		}
		return PLUGIN_CONTINUE
	}
	if (equal(name, "Player_Save"))
	{
		if (id >= 1 && id < MAXPL && g_state[id] == ST_LOADED)
		{
			if (len > 1 && data[1] != 0)
			{
				g_exit[id] = exit_kind(id)   // before the commit, which runs the server's commands
				commit(id, true)
			}
			else
				want(id, g_ms[id] && g_advKeep[id] ? W_SAVE | W_ADV : W_SAVE)
		}
		return PLUGIN_CONTINUE
	}
	// the M menu offers the character screen, as /characters does
	if (equal(name, "Menu_Display") && id >= 1 && id < MAXPL && g_state[id] == ST_LOADED && central_on() && !is_user_bot(id))
		ARP_AddMenuItem(id, "Character select", "CmdScreen")
	// a player not yet loaded from the central database uses nothing of what ARP loaded locally
	if (id >= 1 && id < MAXPL && ((g_state[id] != ST_NONE && g_state[id] != ST_LOADED) || shut_out(id)))
	{
		if (equal(name, "Item_", 5) || equal(name, "Property_", 9) || equal(name, "NPC_Use") || equal(name, "Player_Use") || equal(name, "Menu_Display"))
			return PLUGIN_HANDLED
	}
	return PLUGIN_CONTINUE
}

public client_disconnected(id)
{
	web_out(id)
	if (id >= 1 && id < MAXPL)
	{
		g_keyWait[id] = false
		g_arpReady[id] = false
		g_locked[id] = false
		g_buried[id] = false
		remove_task(id + BURY_TASK)
		g_realName[id][0] = 0
		g_cloned[id] = false
		g_clonedAt[id] = 0.0
		remove_task(id + CLONE_TASK)
	}
	// the last save and the release go out from Player_Save (ARP saves on disconnect); what is left is forgotten here
	if (id < MAXPL && g_state[id] != ST_LOADED)
		g_state[id] = ST_NONE
	g_naming[id] = false
	remove_task(id)
	if (id < MAXPL)
	{
		remove_task(id + COUNT_TASK)
		g_cleanAt[id] = 0.0
		g_unsafe[id] = false
		g_reload[id] = false
	}
}

// ---- how he leaves -------------------------------------------------------------------------------------------------

// Another plugin disconnects him the clean way now (ARP_H9Logout, once its countdown is over): his release says so (callfunc)
public H9Central_CleanExit(id)
{
	if (id >= 1 && id < MAXPL)
		g_cleanAt[id] = get_gametime()
}

// The game itself sends him off this server (a gate, a ship, the last moments of the logout countdown): a leave within that many
// seconds is a clean one. 0: he stays after all (callfunc)
public H9Central_Leaving(id, seconds)
{
	if (id < 1 || id >= MAXPL)
		return
	g_cleanAt[id] = seconds > 0 ? get_gametime() + float(seconds) - CLEAN_SECONDS : 0.0
	host_mark()
}

bool:sent_off(id)
	return g_cleanAt[id] > 0.0 && get_gametime() - g_cleanAt[id] <= CLEAN_SECONDS

// The host of a local game takes his last save down with him when he leaves, so havoc9.org holds a mark on his character meanwhile (claim,
// "host"). It hears at once when leaving becomes safe (aboard a ship, on his way through a gate) and when it is not any more ("hold")
host_mark()
{
	if (is_dedicated_server() || !is_user_connected(1) || g_state[1] != ST_LOADED)
		return
	if ((sent_off(1) || aboard_ship(1)) == g_hostHeld)
		want(1, W_SAVE)
}

public FwCmdStart(id)
{
	if (id >= 1 && id < MAXPL)
		g_moveAt[id] = get_gametime()
	return FMRES_IGNORED
}

// How he leaves the server, read as he disconnects: EXIT_CLEAN by the logout countdown (H9Central_CleanExit), or by an ordinary
// disconnect where there is no countdown for him; EXIT_UNSAFE when his game went silent (a crash, a lost connection: the timeout)
// or he left without the countdown (quit, disconnect typed, another server joined); EXIT_UNSAID for a kick (an admin's, h9_presence's),
// which is not his doing, and for a leave the server makes for its own reasons. Aboard a ship he may board (ARP_H9Ships: its owner,
// crew and guests, and everybody in open space) every leave is EXIT_CLEAN: a ship is a safe place to log off. On Xash3D AMX Mod X gets no reason for a leave
// (client_disconnected's drop is false and its message empty for every one), so the command the engine runs as it drops him says
// it: "disconnect" (the H9 game's own) or "dropclient" from his game, "kick", "banid" or "addip" from the server.
exit_kind(id)
{
	new Float:now = get_gametime()
	if (sent_off(id))
		return EXIT_CLEAN
	if (aboard_ship(id))
		return EXIT_CLEAN
	// the host of a local game closed it without the countdown (the H9 engine sets _h9_quitting as it quits)
	if (host_quitting(id))
		return EXIT_UNSAFE
	if (g_moveAt[id] > 0.0 && now - g_moveAt[id] >= SILENT_SECONDS)
		return EXIT_UNSAFE
	new cmd[16]
	read_argv(0, cmd, charsmax(cmd))
	if (equali(cmd, "disconnect") || equali(cmd, "dropclient"))
		return countdown(id) ? EXIT_UNSAFE : EXIT_CLEAN
	return EXIT_UNSAID
}

// The host of this local game (player 1 of a listen server) is closing it: the H9 engine sets _h9_quitting as the game quits
// (engine-h9-logout.patch). A map change looks the same to this plugin (every player leaves and comes back) but sets nothing
bool:host_quitting(id)
	return id == 1 && !is_dedicated_server() && get_cvar_num("_h9_quitting") > 0

// Whether he is aboard a ship he may board, or anywhere in open space (ARP_H9Ships)
bool:aboard_ship(id)
{
	if (callfunc_begin("H9Ships_OnShip", "ARP_H9Ships.amxx") != 1)
		return false
	callfunc_push_int(id)
	return callfunc_end() == 1
}

// Whether he could have left by the logout countdown here: ARP_H9Logout runs with arp_h9_logout_wait above 0, and his game has the countdown
bool:countdown(id)
{
	if (g_noCountdown[id] || !runs("ARP_H9Logout.amxx"))
		return false
	new p = get_cvar_pointer("arp_h9_logout_wait")
	return p != 0 && get_pcvar_num(p) > 0
}

public AskCountdown(task)
{
	new id = task - COUNT_TASK
	if (is_user_connected(id) && !is_user_bot(id))
		query_client_cvar(id, "_h9_logout_wait", "GotCountdown")
}

public GotCountdown(id, const cvar[], const value[])
{
	if (id >= 1 && id < MAXPL)
		g_noCountdown[id] = equal(value, "Bad CVAR request") != 0
}

// ---- the character's key in this server's own database ----------------------------------------------------------------

// ARP_Core loads the character under this key in place of the one it has (H9_CharKey): 1 it is on its way
char_key(id, const key[])
{
	if (callfunc_begin("H9_CharKey", "ARP_Core.amxx") != 1)
		return 0
	callfunc_push_int(id)
	callfunc_push_str(key, false)
	return callfunc_end()
}

// Whether ARP has him under the key of this central character; if not, it is asked to load it
bool:char_central(id, const member[])
{
	new key[36], have[36]
	formatex(key, charsmax(key), "%s%s", KEY, member)
	ARP_GetUserKey(id, have, charsmax(have))
	if (!member[0] || equal(key, have))
		return true
	g_rekey[id] = true
	if (char_key(id, key))
		return false
	g_rekey[id] = false
	return true
}

char_local(id)
{
	new have[36]
	ARP_GetUserKey(id, have, charsmax(have))
	if (!g_rekey[id] && equal(have, KEY, charsmax(KEY)))
		char_key(id, "")
}

public client_putinserver(id)
{
	if (id < MAXPL)
	{
		g_rekey[id] = false
		g_state[id] = ST_NONE
		g_said[id] = SAID_NONE
		g_keyWait[id] = false
		g_arpReady[id] = false
		g_locked[id] = false
		g_buried[id] = false
		g_why[id] = WHY_NONE
		g_fails[id] = 0
		remove_task(id + BURY_TASK)
		g_webSaid[id] = false
		g_waitFrom[id] = 0
		g_dead[id] = false
		unload(id)
		g_tries[id] = 0
		g_ms[id] = false
		g_advKeep[id] = false
		g_quiet[id] = false
		g_asked[id] = false
		g_slots[id] = 0
		remove_task(id)
		g_cleanAt[id] = 0.0
		g_moveAt[id] = get_gametime()
		g_noCountdown[id] = false
		g_unsafe[id] = false
		g_unsafeAt[id] = 0.0
		remove_task(id + COUNT_TASK)
		if (g_use && !is_user_bot(id))
			set_task(5.0, "AskCountdown", id + COUNT_TASK)
		lock_look(id)
	}
}

// ---- no character, no play -------------------------------------------------------------------------------------------
// On a map that uses the central database a person is in the world with a character of his havoc9.org account and never without one. From the
// moment he comes in until a character is his he is locked: he cannot move or shoot, nothing hurts him, nobody sees him or runs into him. A
// spawn undoes all of that, so it is done again in the same frame (PlayerSpawned).

// The map is to be central and has not become local
bool:central_waits()
	return central_set() && !g_off

bool:shut_out(id)
	return central_waits() && g_state[id] != ST_LOADED && g_state[id] != ST_LEAVE && is_user_connected(id) && !is_user_bot(id) && !is_user_hltv(id)

lock_look(id)
	lock(id, shut_out(id))

lock(id, bool:on)
{
	if (!on)
	{
		if (!g_locked[id])
			return
		g_locked[id] = false
		if (!is_user_connected(id))
			return
		hold(id, false)
		if (is_user_alive(id) && !pev(id, pev_iuser1))
		{
			set_pev(id, pev_solid, g_lockSolid[id])
			set_pev(id, pev_takedamage, g_lockHurt[id])
			if (!g_lockHid[id])
				set_pev(id, pev_effects, pev(id, pev_effects) & ~EF_NODRAW)
		}
		return
	}
	hold(id, true)
	if (!is_user_alive(id) || pev(id, pev_iuser1))
	{
		g_locked[id] = true   // a spectator: there is nothing of him in the world
		g_lockSolid[id] = SOLID_SLIDEBOX
		g_lockHurt[id] = DAMAGE_AIM
		g_lockHid[id] = false
		return
	}
	if (!g_locked[id])
	{
		g_locked[id] = true
		g_lockSolid[id] = pev(id, pev_solid)
		pev(id, pev_takedamage, g_lockHurt[id])
		g_lockHid[id] = (pev(id, pev_effects) & EF_NODRAW) != 0
	}
	set_pev(id, pev_solid, SOLID_NOT)
	set_pev(id, pev_takedamage, DAMAGE_NO)
	set_pev(id, pev_effects, pev(id, pev_effects) | EF_NODRAW)
	set_pev(id, pev_velocity, Float:{0.0, 0.0, 0.0})
}

public PlayerSpawned(id)
{
	if (id < 1 || id >= MAXPL || !is_user_alive(id))
		return
	g_locked[id] = false   // the spawn has made him as he is without the lock
	lock_look(id)
}

// Why he has no characters yet: a line in the chat when that changes, and a banner that stays as long as it is so (it is sent again with every try)
why_tell(id, why)
{
	new bool:first = g_why[id] != why
	g_why[id] = why
	switch (why)
	{
		case WHY_LINK:
		{
			if (first)
				tell(id, "You need a havoc9.org account to play here: type .link in the chat. Your characters come by themselves once it is linked.")
			notice(id, "NO HAVOC9.ORG ACCOUNT LINKED^nType .link to play here", 18.0, 255, 170, 90)
		}
		case WHY_CHECK:
		{
			if (first)
				tell(id, "Checking your havoc9.org account.")
			notice(id, "CHECKING YOUR HAVOC9.ORG ACCOUNT", 18.0, 225, 225, 255)
		}
		case WHY_BUSY:
		{
			if (first)
				tell(id, "HAVOC 9 is busy right now. It is tried again by itself: you need not reconnect.")
			notice(id, "HAVOC 9 IS BUSY^nTrying again", 18.0, 255, 200, 120)
		}
		default:
			if (!first)
				return
			else
				notice(id, " ", 0.1, 0, 0, 0)
	}
}

// h9_presence's word on his account changed: he linked it just now, or his game has proved it. At the screen his characters are asked for at once
public h9p_account_changed(id, account)
{
	if (id < 1 || id >= MAXPL || !central_on() || !is_user_connected(id) || g_state[id] != ST_SCREEN)
		return
	g_tries[id] = 0
	if (account > 0)
		list_in(id, 0.3)
}

// ---- the character screen ------------------------------------------------------------------------------------------

screen_start(id)
{
	g_state[id] = ST_SCREEN
	g_adminBits[id] = 0
	hold(id, true)
	g_own[id] = 0
	g_cid[id][0] = 0
	h9_cid_get(id, g_cid[id], charsmax(g_cid[]))
	list_in(id, 2.0)
}

// One call on its way later for a player at the screen, never two
list_in(id, Float:seconds)
{
	remove_task(id)
	set_task(seconds, "AskList", id)
}

// A line for the player, in the chat and in msscript's character screen
tell(id, const text[], any:...)
{
	new line[192]
	vformat(line, charsmax(line), text, 3)
	client_print(id, print_chat, "[HAVOC 9] %s", line)
	if (g_ms[id])
	{
		clean(line)
		server_cmd("msscript_central_note %d ^"%s^"", id, line)
	}
}

// A player model's name (models/player/<name>/<name>.mdl), as msscript's character screen takes it: 1 to 31 letters, digits, - and _.
// Anything else is no model: emptied
look_clean(text[])
{
	new len = strlen(text)
	if (len > 31)
		len = 0
	for (new i = 0; i < len; i++)
		if (!isalnum(text[i]) && text[i] != '-' && text[i] != '_')
			len = 0
	text[len] = 0
}

// A text safe inside a server command's quotes
clean(text[])
{
	for (new i = 0; text[i]; i++)
		if (text[i] == '^"')
			text[i] = '^''
		else if (text[i] < 32 || text[i] > 126 || text[i] == ';' || text[i] == 92 || text[i] == '%')
			text[i] = ' '
}

hold(id, bool:on)
{
	if (!is_user_connected(id))
		return
	new flags = pev(id, pev_flags)
	set_pev(id, pev_flags, on ? (flags | FL_FROZEN) : (flags & ~FL_FROZEN))
}

public CmdScreen(id)
{
	// not while an admin holds him (ARP_H9Admin)
	if (runs("ARP_H9Admin.amxx") && callfunc_begin("H9Admin_Held", "ARP_H9Admin.amxx") == 1)
	{
		callfunc_push_int(id)
		if (callfunc_end())
			return PLUGIN_HANDLED
	}
	if (central_on() && (g_state[id] == ST_SCREEN || g_state[id] == ST_LOADED))
	{
		g_quiet[id] = false
		AskList(id)
	}
	return PLUGIN_HANDLED
}

// The player id a client names is his word alone. His characters are the account's his own game has proved in this very slot (h9_presence):
// the list's answer names the account of the id, and nothing is loaded, made or deleted before the two are the same.
bool:own(id)
	return g_own[id] > 0 && h9p_account(id) == g_own[id]

bool:own_list(id, const account[])
{
	new name[64]
	g_own[id] = 0
	if (equal(g_listOf[id], g_cid[id]) && h9p_account_name(id, name, charsmax(name)) && equali(name, account))
		g_own[id] = h9p_account(id)
	else if (name[0] && !equali(name, account) && g_tries[id] % 6 == 0)
		log_amx("[arp_h9_central] #%d says the player id of %s, and his game proved the account %s: nothing is loaded", get_user_userid(id), account, name)
	return g_own[id] > 0
}

own_wait(id)
{
	if (++g_tries[id] >= 3)
		why_tell(id, WHY_CHECK)
	if (g_state[id] == ST_SCREEN)
		list_in(id, g_tries[id] > 20 ? 5.0 : 2.0)
}

public AskList(id)
{
	if (!is_user_connected(id) || (g_state[id] != ST_SCREEN && g_state[id] != ST_LOADED))
		return
	// at the screen the id is read again each time: linking the game (.link) gives it another one, and the old one is no account's
	if (!g_cid[id][0] || g_state[id] == ST_SCREEN)
		h9_cid_get(id, g_cid[id], charsmax(g_cid[]))
	copy(g_listOf[id], charsmax(g_listOf[]), g_cid[id])
	body_begin()
	app_id(id)
	app_raw("}")
	if (!post_call(id, CALL_LIST, "/arp/characters") && g_state[id] == ST_SCREEN)
	{
		if (++g_fails[id] >= 2)
			why_tell(id, WHY_BUSY)
		list_in(id, g_fails[id] < 2 ? 5.0 : 15.0)
	}
}

show_screen(id)
{
	new menu[1024], n = 0, keys = 0
	n += formatex(menu[n], charsmax(menu) - n, "\yYour characters^n\wHAVOC 9's central database: the same on every server^n^n")
	for (new s = 0; s < g_slots[id] && s < SLOTS; s++)
	{
		if (g_names[id][s][0])
		{
			if (g_where[id][s][0])
				n += formatex(menu[n], charsmax(menu) - n, "\r%d.\w %s  \y%d / bank %d  \rin play on %s^n", s + 1, g_names[id][s], g_money[id][s], g_bankm[id][s], g_where[id][s])
			else
				n += formatex(menu[n], charsmax(menu) - n, "\r%d.\w %s  \y%d / bank %d^n", s + 1, g_names[id][s], g_money[id][s], g_bankm[id][s])
		}
		else
			n += formatex(menu[n], charsmax(menu) - n, "\r%d.\d empty: make a character^n", s + 1)
		keys |= (1 << s)
	}
	show_menu(id, keys, menu, -1, "ARP_H9Central_Screen")
}

pick(id, key)
{
	if (!g_names[id][key][0])
	{
		g_newSlot[id] = key + 1
		g_naming[id] = true
		client_print(id, print_chat, "[HAVOC 9] Type your new character's name in the line that opens, then press Enter.")
		client_cmd(id, "messagemode arp_h9_charname")
		return
	}
	choose(id, key + 1)
}

public ScreenPick(id, key)
{
	if ((g_state[id] != ST_SCREEN && g_state[id] != ST_LOADED) || key < 0 || key >= g_slots[id])
		return PLUGIN_HANDLED
	if (g_state[id] == ST_LOADED && key + 1 == g_slot[id])
		return PLUGIN_HANDLED
	if (g_state[id] == ST_LOADED && is_user_alive(id) && get_pcvar_num(p_leave) > 0)
	{
		wait_begin(id, key)
		return PLUGIN_HANDLED
	}
	pick(id, key)
	return PLUGIN_HANDLED
}

// ---- the wait before the character in play is left by this menu ------------------------------------------------------
// arp_h9_central_leavetime seconds in the same place, with the transporter's light (ARP_H9Beam), as msscript's character screen has it (msscript_leavetime)

wait_begin(id, key)
{
	g_waitKey[id] = key
	g_waitLeft[id] = get_pcvar_num(p_leave)
	pev(id, pev_origin, g_waitAt[id])
	beam(id, g_waitLeft[id])
	if (h9vgui_supported(id) && h9_look_on(id)) // the banner says it: the console keeps the line
	{
		h9vgui_center(id,"arpcentral.leave",200,160,255,1.2,"Leaving the world in %d. Move to stay", g_waitLeft[id])
		client_print(id, print_console, "[HAVOC 9] You leave the world in %d seconds. Move to stay.", g_waitLeft[id])
	}
	else
		client_print(id, print_chat, "[HAVOC 9] You leave the world in %d seconds. Move to stay.", g_waitLeft[id])
	remove_task(id + WAIT_TASK)
	set_task(1.0, "WaitTick", id + WAIT_TASK, _, _, "b")
}

public WaitTick(task)
{
	new id = task - WAIT_TASK, Float:at[3]
	if (!is_user_alive(id) || g_state[id] != ST_LOADED)
	{
		remove_task(task)
		beam(id, 0)
		return
	}
	pev(id, pev_origin, at)
	at[2] = g_waitAt[id][2]
	if (get_distance_f(at, g_waitAt[id]) > 24.0)
	{
		remove_task(task)
		beam(id, 0)
		h9vgui_center(id,"arpcentral.leave",150,220,150,2.0,"You stay in the world")
		return
	}
	if (--g_waitLeft[id] > 0)
	{
		h9vgui_center(id,"arpcentral.leave",200,160,255,1.2,"Leaving the world in %d. Move to stay", g_waitLeft[id])
		return
	}
	remove_task(task)
	if (callfunc_begin("H9Beam_Flash", "ARP_H9Beam.amxx") == 1)
	{
		callfunc_push_int(id)
		callfunc_end()
	}
	pick(id, g_waitKey[id])
}

beam(id, seconds)
{
	if (callfunc_begin("H9Beam_Hold", "ARP_H9Beam.amxx") != 1)
		return
	callfunc_push_int(id)
	callfunc_push_int(seconds)
	callfunc_end()
}

// He takes the character of that slot: at once, or once the one in play is saved and let go
// What he has earned since the last payday is in the bank before the last save
pay_out(id)
{
	if (callfunc_begin("H9_PayOut", "ARP_Core.amxx") != 1)
		return
	callfunc_push_int(id)
	callfunc_end()
}

choose(id, slot)
{
	if (g_state[id] == ST_SCREEN)
		claim(id, slot)
	else if (g_state[id] == ST_LOADED && slot != g_slot[id])
	{
		g_next[id] = slot
		pay_out(id)
		commit(id, false)
	}
}

public SrvPick()
{
	new id = srv_player(), slot = srv_num(2)
	if (id && slot >= 1 && slot <= SLOTS && g_names[id][slot - 1][0])
		choose(id, slot)
	return PLUGIN_HANDLED
}

public SrvLeave()
{
	new id = srv_player()
	if (id && g_state[id] == ST_LOADED)
	{
		g_next[id] = 0
		pay_out(id)
		commit(id, false)
	}
	return PLUGIN_HANDLED
}

public SrvNew()
{
	new id = srv_player(), slot = srv_num(2), name[33]
	read_argv(4, name, charsmax(name))
	trim(name)
	if (id && slot >= 1 && slot <= SLOTS && name[0])
	{
		g_gender[id] = srv_num(3) == 1 ? 1 : 0
		create(id, slot, name)
	}
	return PLUGIN_HANDLED
}

public SrvDel()
{
	new id = srv_player(), slot = srv_num(2)
	if (!id || slot < 1 || slot > SLOTS || !g_names[id][slot - 1][0])
		return PLUGIN_HANDLED
	if (g_state[id] == ST_LOADED && slot == g_slot[id])
	{
		tell(id, "That character is in play: take another one first.")
		return PLUGIN_HANDLED
	}
	if (!own(id))
	{
		own_wait(id)
		return PLUGIN_HANDLED
	}
	body_begin()
	app_id(id)
	app_raw(",^"slot^":")
	app_num(slot)
	app_raw(",^"name^":")
	app_str(g_names[id][slot - 1])
	app_raw("}")
	post_call(id, CALL_DELETE, "/arp/delete")
	return PLUGIN_HANDLED
}

srv_num(arg)
{
	new text[16]
	read_argv(arg, text, charsmax(text))
	return str_to_num(text)
}

// The player one of msscript's commands names, while he may choose
srv_player()
{
	new id = srv_num(1)
	return id >= 1 && id < MAXPL && is_user_connected(id) && central_on() && (g_state[id] == ST_SCREEN || g_state[id] == ST_LOADED) ? id : 0
}

create(id, slot, const name[])
{
	if (!own(id))
	{
		own_wait(id)
		return
	}
	g_newSlot[id] = slot
	copy(g_newName[id], charsmax(g_newName[]), name)
	body_begin()
	app_id(id)
	app_raw(",^"slot^":")
	app_num(slot)
	app_raw(",^"gender^":")
	app_str(g_gender[id] ? "female" : "male")
	app_raw(",^"name^":")
	app_str(name)
	if (get_pcvar_num(p_ckReuse) == 1)
		app_raw(",^"reuse^":true")
	app_raw("}")
	if (!post_call(id, CALL_CREATE, "/arp/create"))
		tell(id, "The central database cannot be reached from this server now.")
}

public CmdName(id)
{
	if (!g_naming[id] || (g_state[id] != ST_SCREEN && g_state[id] != ST_LOADED))
		return PLUGIN_HANDLED
	g_naming[id] = false
	new name[64]
	read_args(name, charsmax(name))
	remove_quotes(name)
	trim(name)
	if (!name[0] || strlen(name) > 32)
	{
		client_print(id, print_chat, "[HAVOC 9] A name is 1 to 32 characters.")
		show_screen(id)
		return PLUGIN_HANDLED
	}
	g_gender[id] = 0
	create(id, g_newSlot[id], name)
	return PLUGIN_HANDLED
}

// The character he left the world with is saved and free: msscript takes it out of play, and goes on with the one chosen meanwhile, or the characters are listed
left(id)
{
	g_state[id] = ST_SCREEN
	g_adminBits[id] = 0
	set_cvar_num("msscript_central_got", 0)
	server_cmd("msscript_central_out %d", id)
	server_exec()
	if (get_cvar_num("msscript_central_got") != 1)
		AskList(id)
}

// ---- permanent death -------------------------------------------------------------------------------------------------

ck_of(EzJSON:root)
{
	if (ezjson_object_has_value(root, "ck", EzJSONNumber))
		set_pcvar_num(p_ck, ezjson_object_get_number(root, "ck") == 1 ? 1 : 0)
	piece_cap_of(root)
}

// The most a character earns by work in a payday's time (ARP_H9PiecePay's arp_h9_piecepay_cap), the setting piecepayCap of havoc9.org: the claim and every
// renew say it, so that one change there is the cap of every central server
piece_cap_of(EzJSON:root)
{
	new cap = get_cvar_pointer("arp_h9_piecepay_cap")
	if (cap && ezjson_object_has_value(root, "piecepayCap", EzJSONNumber))
		set_pcvar_num(cap, clamp(ezjson_object_get_number(root, "piecepayCap"), 0, 100000))
}

// ARP_Core and ARP_Inventory put what he carried into the body first
public EventDeath()
{
	new id = read_data(2)
	if (id < 1 || id >= MAXPL || !get_pcvar_num(p_ck) || g_state[id] != ST_LOADED || g_dead[id] || !central_on())
		return
	if (g_adminBits[id])
	{
		tell(id, "You are a central admin: your character does not die for good.")
		return
	}
	if (clone_use(id))
		return
	g_dead[id] = true
	g_deadAt[id] = get_gametime()
	ck_how(id, read_data(1), g_ckHow[id], charsmax(g_ckHow[]))
	log_amx("[arp_h9_central] %s (%s) is dead for good: %s", g_charName[id], g_member[id], g_ckHow[id])
	tell(id, "%s is dead. This world knows no second life: your character is buried.", g_charName[id])
	set_task(0.5, "Bury", id)
}

// Another plugin (callfunc) is about to hurt him with something that has no name of its own: "Starved to death"
public H9Central_DeathBy(id, const text[])
{
	if (id < 1 || id >= MAXPL)
		return
	copy(g_ckBy[id], charsmax(g_ckBy[]), text)
	g_ckByAt[id] = get_gametime()
}

// What he died of, from the death message (killer, victim, the weapon's or the monster's name, 1 for a monster) and from what hurt him last
ck_how(id, killer, out[], len)
{
	new with[40], name[33], cls[32]
	read_data(3, with, charsmax(with))
	if (killer >= 1 && killer < MAXPL && killer != id && is_user_connected(killer))
	{
		if (!h9_cover(killer, name, charsmax(name)))
			get_user_name(killer, name, charsmax(name))
		if (with[0] && !equal(with, "world") && !equal(with, "player"))
			formatex(out, len, "Killed by %s (%s)", name, with)
		else
			formatex(out, len, "Killed by %s", name)
		return
	}
	if (read_datanum() > 3 && read_data(4) == 1)
	{
		formatex(out, len, "Killed by %s", with)
		return
	}
	if (g_ckBy[id][0] && get_gametime() - g_ckByAt[id] < 0.5 && get_gametime() >= g_ckByAt[id])
	{
		copy(out, len, g_ckBy[id])
		return
	}
	new by = pev(id, pev_dmg_inflictor), Float:fall
	if (by > 0 && by != id && pev_valid(by))
		pev(by, pev_classname, cls, charsmax(cls))
	pev(id, pev_flFallVelocity, fall)
	if (pev(id, pev_waterlevel) >= 3 && !cls[0])
		copy(out, len, "Drowned")
	else if (!cls[0] && fall > 350.0)
		copy(out, len, "Fell to their death")
	else if (contain(cls, "door") != -1)
		copy(out, len, "Crushed by a door")
	else if (contain(cls, "plat") != -1 || contain(cls, "train") != -1)
		copy(out, len, "Crushed by a lift")
	else if (contain(cls, "rotating") != -1 || contain(cls, "pushable") != -1 || contain(cls, "pendulum") != -1)
		copy(out, len, "Crushed by a machine")
	else if (contain(cls, "laser") != -1 || contain(cls, "beam") != -1)
		copy(out, len, "Burned by a laser")
	else if (contain(cls, "explosion") != -1 || contain(cls, "grenade") != -1 || contain(cls, "breakable") != -1)
		copy(out, len, "Killed by an explosion")
	else if (equal(cls, "trigger_hurt") || contain(cls, "func_") != -1)
		copy(out, len, "Killed by a hazard of this place")
	else
		copy(out, len, killer == id ? "By their own hand" : "Nobody knows how")
}

// To everybody in the server, in red at the top of the screen, with a short sound
ck_tell(id)
{
	if (!get_pcvar_num(p_ckNote))
		return
	new text[160]
	formatex(text, charsmax(text), "%s IS DEAD FOR GOOD^n%s", g_charName[id], g_ckHow[id])
	set_hudmessage(255, 40, 40, -1.0, 0.1, 0, 0.0, 6.0, 0.1, 1.5, -1)
	h9vgui_alert(0, "ck", H9V_NOTICE_BANNER, text, 255, 40, 40, 0.1, 6.0, 1.5)
	if (g_ckSound)
		client_cmd(0, "spk ^"%s^"", CK_SOUND)
}

public Bury(id)
{
	if (!g_dead[id] || !is_user_connected(id) || g_state[id] != ST_LOADED)
		return
	g_next[id] = 0
	commit(id, false)
}

// ARP_Core: whether permanent death passes this player by (a central admin, or Cloning Insurance). The database decides it again for itself
public H9Central_Spared(id)
	return id >= 1 && id < MAXPL && g_state[id] == ST_LOADED && (g_adminBits[id] || clone_covered(id)) ? 1 : 0

// ---- cloning insurance (arp_h9_cloning) ------------------------------------------------------------------------------------

// The item, while arp_h9_cloning is on and this map has it; 0: none
clone_item()
{
	if (!get_pcvar_num(p_clone))
		return 0
	new found[1], name[sizeof CLONE_ITEM]
	copy(name, charsmax(name), CLONE_ITEM)
	return ARP_FindItemId(name, found, 1) > 0 ? found[0] : 0
}

// He holds a policy, or one has saved him in this very death (a plugin that asks H9Central_Spared may hear of the death after this one)
bool:clone_covered(id)
{
	if (g_clonedAt[id] > 0.0 && g_clonedAt[id] == get_gametime())
		return true
	new item = clone_item()
	return item && ARP_GetUserItemNum(id, item) > 0
}

// In EventDeath: a policy he holds is used up, and his character lives on. false: he has none
bool:clone_use(id)
{
	new item = clone_item()
	new have = item ? ARP_GetUserItemNum(id, item) : 0
	if (have < 1)
		return false
	ARP_SetUserItemNum(id, item, have - 1)
	g_cloned[id] = true
	g_clonedAt[id] = get_gametime()
	new how[96]
	ck_how(id, read_data(1), how, charsmax(how))
	log_amx("[arp_h9_central] %s (%s) died (%s): Cloning Insurance used up, not buried", g_charName[id], g_member[id], how)
	tell(id, "%s is dead, but the Cloning Insurance pays out: you come back. The policy is used up.", g_charName[id])
	return true
}

// The spawn after a death the policy covered: arp_h9_cloning_spot "<map> <x> <y> <z> [<yaw>]" puts him there on that map. Empty, or another map: where TS put him
public EventSpawn(id)
{
	if (id < 1 || id >= MAXPL || !g_cloned[id])
		return
	g_cloned[id] = false
	set_task(0.1, "CloneSpot", id + CLONE_TASK)
}

public CloneSpot(task)
{
	new id = task - CLONE_TASK
	if (!is_user_alive(id))
		return
	new spot[96], map[64], at[4][16]
	get_pcvar_string(p_cloneSpot, spot, charsmax(spot))
	parse(spot, map, charsmax(map), at[0], 15, at[1], 15, at[2], 15, at[3], 15)
	if (!map[0] || !at[2][0] || !equali(map, g_map))
		return
	new Float:o[3], Float:a[3]
	for (new i = 0; i < 3; i++)
		o[i] = str_to_float(at[i])
	set_pev(id, pev_velocity, Float:{0.0, 0.0, 0.0})
	engfunc(EngFunc_SetOrigin, id, o)
	if (at[3][0])
	{
		a[1] = str_to_float(at[3])
		set_pev(id, pev_angles, a)
		set_pev(id, pev_v_angle, a)
		set_pev(id, pev_fixangle, 1)
	}
}

// The database has buried the character of this player
buried(id)
{
	if (g_buried[id])
		return
	g_buried[id] = true
	ck_tell(id)
	homes_free(g_member[id])
	mechs_abandon(g_member[id])
	g_renewNow = true   // its ships are to be claimed now
	BuryLook(id + BURY_TASK)
}

// He leaves for the character screen once his body lies there: the game makes it at the end of the death's view (reTS PlayerDeathThink), with the
// look he has then, and he watches from there on. Whoever is not dead any more, or waits too long, goes at once
public BuryLook(task)
{
	new id = task - BURY_TASK
	if (!is_user_connected(id) || !g_buried[id])
		return
	new Float:since = get_gametime() - g_deadAt[id]
	if (!is_user_alive(id) && !pev(id, pev_iuser1) && since >= 0.0 && since < BURY_WAIT)
	{
		set_task(0.1, "BuryLook", task)
		return
	}
	g_buried[id] = false
	g_dead[id] = false
	tell(id, "Your character is gone for good. Make a new one, or go on with another of yours.")
	unload(id)
	left(id)
}

// The mechs of a character that is dead are abandoned: no owner, no side, anybody's to climb in and to claim by packing it (ARP_H9Mech)
mechs_abandon(const member[])
{
	if (callfunc_begin("H9Mech_OwnerGone", "ARP_H9Mech.amxx") != 1)
		return
	new key[36]
	formatex(key, charsmax(key), "%s%s", KEY, member)
	callfunc_push_str(key, false)
	callfunc_end()
}

// The homes of a character that is dead go back on sale. What is in their containers stays there
homes_free(const member[])
{
	new owner[36]
	for (new p = 1; ARP_ValidProperty(p); p++)
	{
		ARP_PropertyGetOwnerAuth(p, owner, charsmax(owner))
		if (!equal(owner, KEY, charsmax(KEY)) || !equal(owner[charsmax(KEY)], member))
			continue
		if (callfunc_begin("H9Tax_Vacate", "ARP_PropertyTax.amxx") == 1)
		{
			callfunc_push_int(p)
			callfunc_end()
			continue
		}
		ARP_PropertySetOwnerName(p, "")
		ARP_PropertySetOwnerAuth(p, "")
		ARP_PropertyClearAccess(p)
	}
}

// Which of the central characters that own something here have died elsewhere
public Graves()
{
	if (!central_on())
		return
	new owner[36], Trie:seen = TrieCreate(), n
	body_begin()
	app_raw(",^"members^":[")
	for (new p = 1; ARP_ValidProperty(p) && n < 500; p++)
	{
		ARP_PropertyGetOwnerAuth(p, owner, charsmax(owner))
		if (!equal(owner, KEY, charsmax(KEY)) || owner[charsmax(KEY)] != 'c' || str_to_num(owner[charsmax(KEY) + 1]) < 1 || TrieKeyExists(seen, owner))
			continue
		TrieSetCell(seen, owner, 1)
		if (n++)
			app_raw(",")
		app_str(owner[charsmax(KEY)])
	}
	app_raw("]}")
	TrieDestroy(seen)
	if (n)
		post_call(0, CALL_GRAVES, "/arp/graves")
}

graves_answer(EzJSON:root)
{
	new EzJSON:list = ezjson_object_get_value(root, "dead"), member[24]
	new count = ezjson_array_get_count(list)
	for (new i = 0; i < count; i++)
	{
		ezjson_array_get_string(list, i, member, charsmax(member))
		if (member[0] == 'c')
			homes_free(member)
	}
	ezjson_free(list)
}

claims_answer(EzJSON:root)
{
	if (!ezjson_object_has_value(root, "claims", EzJSONArray) || !ships_begin("H9Ships_ClaimsBegin"))
		return
	callfunc_end()
	new EzJSON:list = ezjson_object_get_value(root, "claims"), owner[24]
	new count = ezjson_array_get_count(list)
	for (new i = 0; i < count; i++)
	{
		new EzJSON:c = ezjson_array_get_value(list, i)
		ezjson_array_get_string(c, 2, owner, charsmax(owner))
		if (ships_begin("H9Ships_Claim"))
		{
			callfunc_push_int(ezjson_array_get_number(c, 0))
			callfunc_push_int(ezjson_array_get_number(c, 1))
			callfunc_push_str(owner, false)
			callfunc_end()
		}
		ezjson_free(c)
	}
	ezjson_free(list)
	ships_do("H9Ships_ClaimsEnd")
}

claim(id, slot)
{
	g_slot[id] = slot
	if (!own(id))
	{
		g_state[id] = ST_SCREEN
		if (!g_own[id] || h9p_account(id))
			own_wait(id)
		else
		{
			// his proof is asked for again (h9_presence): the same character when it is there
			remove_task(id)
			set_task(2.0, "Retry", id)
		}
		return
	}
	// his last save of a moment ago comes first, and which ships are here: he may carry a deed
	if (lost_has(g_cid[id]) || ships_do("H9Ships_Books") == 1)
	{
		g_state[id] = ST_SCREEN
		remove_task(id)
		set_task(1.0, "Retry", id)
		return
	}
	g_state[id] = ST_CLAIM
	body_begin()
	app_id(id)
	app_raw(",^"slot^":")
	app_num(slot)
	new bool:space = ships_do("H9Ships_InSpace") > 0
	if (space)
		app_raw(",^"space^":true")   // nobody plays here who was not let aboard
	// the host of a local game: havoc9.org marks the character until he leaves the clean way, so that closing the game is an
	// unsafe exit even when the release never goes out; a map change's reload does not read the mark (h9web arp.js, the lease).
	// In open space he is aboard his ship, where every leave is a clean one (exit_kind)
	if (id == 1)
		g_hostHeld = !is_dedicated_server() && !space
	if (id == 1 && g_hostHeld)
		app_raw(",^"host^":true")
	if (g_reload[id])
		app_raw(",^"reload^":true")
	g_reload[id] = false
	app_raw("}")
	if (!post_call(id, CALL_CLAIM, "/arp/claim"))
	{
		g_state[id] = ST_SCREEN
		list_in(id, 15.0)
	}
}

// ---- msscript: the character screen and the adventure part ----------------------------------------------------------

// msscript loads and offers no character of the server's own while the central database is in use
ms_tell_mode()
{
	new bool:on = central_waits()   // while it is not known whether the map will be central, msscript offers none of the server's own either
	if (cvar_exists("msscript_central") && get_cvar_num("msscript_central") != (on ? 1 : 0))
		set_cvar_num("msscript_central", on ? 1 : 0)
}

// The player's characters are msscript's to show: false when it is not on this server or this map has none
bool:ms_begin(id, const account[])
{
	if (!cvar_exists("msscript_central"))
		return false
	ms_tell_mode()
	new text[33]
	copy(text, charsmax(text), account)
	clean(text)
	set_cvar_num("msscript_central_got", 0)
	server_cmd("msscript_central_player %d %d ^"%s^"", id, g_slots[id], text)
	server_exec()
	g_ms[id] = get_cvar_num("msscript_central_got") == 1
	return g_ms[id]
}

// One of them, as the list of characters has it
ms_slot(id, slot, EzJSON:c)
{
	new name[33], title[64], text[48], map[33], worn[65], held[160], gender[8], where[48], look[40], level = 0
	copy(name, charsmax(name), g_names[id][slot - 1])
	copy(where, charsmax(where), g_where[id][slot - 1])
	ezjson_object_get_string(c, "gender", gender, charsmax(gender))
	if (ezjson_object_has_value(c, "adventure", EzJSONObject))
	{
		new EzJSON:a = ezjson_object_get_value(c, "adventure")
		level = ezjson_object_get_number(a, "level")
		ezjson_object_get_string(a, "title", text, charsmax(text))
		ezjson_object_get_string(a, "map", map, charsmax(map))
		ezjson_object_get_string(a, "worn", worn, charsmax(worn))
		ezjson_object_get_string(a, "held", held, charsmax(held))
		if (ezjson_object_has_value(a, "look", EzJSONString))
			ezjson_object_get_string(a, "look", look, charsmax(look))
		ezjson_free(a)
	}
	formatex(title, charsmax(title), "%s%s%d credits", text, text[0] ? ", " : "", g_money[id][slot - 1] + g_bankm[id][slot - 1])
	clean(name)
	clean(title)
	clean(map)
	clean(worn)
	clean(held)
	clean(where)
	look_clean(look)
	server_cmd("msscript_central_slot %d %d %d %d ^"%s^" ^"%s^" ^"%s^" ^"%s^" ^"%s^" ^"%s^" ^"%s^"", id, slot, level, equal(gender, "female") ? 1 : 0, name, title, map, where, worn, held, look)
}

// The character claimed, with its adventure part, to msscript. A part that does not get there whole stays in the database as it is.
ms_load(id, EzJSON:ch, EzJSON:data)
{
	g_advKeep[id] = false
	if (!g_ms[id])
		return
	new path[48], name[33], gold = 0, gender = 0, base = -1, bool:whole = true
	formatex(path, charsmax(path), "msscript/central/p%d.in", id)
	if (file_exists(path))
		delete_file(path)
	ezjson_object_get_string(ch, "name", name, charsmax(name))
	clean(name)
	if (data != EzInvalid_JSON)
	{
		if (ezjson_object_has_value(data, "gender", EzJSONString))
		{
			new text[8]
			ezjson_object_get_string(data, "gender", text, charsmax(text))
			gender = equal(text, "female") ? 1 : 0
		}
		if (ezjson_object_has_value(data, "base", EzJSONNumber))
			base = ezjson_object_get_number(data, "base") == 1 ? 1 : 0
		if (ezjson_object_has_value(data, "adventure", EzJSONObject))
		{
			new EzJSON:a = ezjson_object_get_value(data, "adventure")
			gold = ezjson_object_get_number(a, "gold")
			g_adv[0] = 0
			ezjson_object_get_string(a, "save", g_adv, charsmax(g_adv))
			ezjson_free(a)
			new len = strlen(g_adv), piece[1001]
			mkdir("msscript")
			mkdir("msscript/central")
			new f = len <= ADV_MAX ? fopen(path, "wt") : 0
			whole = f != 0
			if (f)
			{
				for (new i = 0; i < len; i += 1000)
				{
					copy(piece, charsmax(piece), g_adv[i])
					fprintf(f, "%s^n", piece)
				}
				fclose(f)
			}
		}
	}
	h9p_nonce(g_token[id], charsmax(g_token[]))
	set_cvar_num("msscript_central_got", -1)
	if (base >= 0)
		server_cmd("msscript_central_load %d %d %s %d %d ^"%s^" %d", id, g_slot[id], g_token[id], gender, gold, name, base)
	else
		server_cmd("msscript_central_load %d %d %s %d %d ^"%s^"", id, g_slot[id], g_token[id], gender, gold, name)
	server_exec()
	new got = get_cvar_num("msscript_central_got")
	g_advKeep[id] = whole && got > 0
	if (got < 0)
		g_ms[id] = false
	else if (!g_advKeep[id])
	{
		log_amx("[arp_h9_central] %s's adventure part (slot %d) could not be read here: it stays in the database as it is", g_cid[id], g_slot[id])
		tell(id, "Your character's adventure part could not be read on this server. It is safe in the database, and nothing of it is changed here.")
	}
}

// Who a call is about: the player id, which anyone can say, and the slot on this server, which the site compares with the slot that gave
// the proof
app_id(id)
{
	app_raw(",^"id^":")
	app_str(g_cid[id])
	app_raw(",^"at^":")
	app_num(id)
}

// What msscript has of his character now into g_adv and the summary's variables; false: the database keeps what it has.
// Before body_begin: the commands run here may save somebody else first.
bool:adv_read(id)
{
	if (!g_ms[id] || !g_advKeep[id] || !g_token[id][0])
		return false
	server_cmd("msscript_central_save %d", id)   // as he leaves, msscript still has him: AMX Mod X is told first
	server_exec()
	new path[48], line[1100], at = 0, bool:whole = false
	formatex(path, charsmax(path), "msscript/central/p%d.txt", id)
	new f = fopen(path, "rt")
	if (!f)
		return false
	g_adv[0] = 0
	g_advLook[0] = 0
	g_advBase = -1
	for (new n = 0; !feof(f); n++)
	{
		line[0] = 0
		fgets(f, line, charsmax(line))
		trim(line)
		if (n == 0)
		{
			if (!equal(line, g_token[id]))
				break
		}
		else if (n == 1)
		{
			new a[12], b[16], c[4]
			parse(line, a, charsmax(a), b, charsmax(b), c, charsmax(c))
			g_advLevel = clamp(str_to_num(a), 0, 1000)
			g_advGold = max(0, str_to_num(b))
		}
		else if (n == 2)
			copy(g_advTitle, charsmax(g_advTitle) - 1, line)
		else if (n == 3)
			copy(g_advMap, charsmax(g_advMap) - 1, line)
		else if (n == 4)
			copy(g_advWorn, charsmax(g_advWorn) - 1, line)
		else if (n == 5)
			copy(g_advHeld, charsmax(g_advHeld), line)
		else if (equal(line, "end"))
		{
			whole = at > 0
			// after the file: "look " and the player model the character wore
			line[0] = 0
			if (!feof(f))
				fgets(f, line, charsmax(line))
			trim(line)
			if (equal(line, "look ", 5))
			{
				copy(g_advLook, charsmax(g_advLook), line[5])
				look_clean(g_advLook)
			}
			// then "base " and its base look
			line[0] = 0
			if (!feof(f))
				fgets(f, line, charsmax(line))
			trim(line)
			if (equal(line, "base ", 5))
				g_advBase = str_to_num(line[5]) == 1 ? 1 : 0
			break
		}
		else
		{
			if (at + strlen(line) > ADV_MAX)
			{
				log_amx("[arp_h9_central] %s's adventure part is longer than %d characters: not saved", g_cid[id], ADV_MAX)
				break
			}
			at += copy(g_adv[at], charsmax(g_adv) - at, line)
		}
	}
	fclose(f)
	return whole
}

app_adventure()
{
	app_raw(",^"adventure^":{^"save^":^"")
	app_raw(g_adv)
	app_raw("^",^"level^":")
	app_num(g_advLevel)
	app_raw(",^"gold^":")
	app_num(g_advGold)
	app_raw(",^"title^":")
	app_str(g_advTitle)
	app_raw(",^"map^":")
	app_str(g_advMap)
	app_raw(",^"worn^":")
	app_str(g_advWorn)
	app_raw(",^"held^":")
	app_str(g_advHeld)
	app_raw(",^"look^":")
	app_str(g_advLook)
	app_raw("}")
}

// ---- the character in play as the last map ended ---------------------------------------------------------------------

// Written as each character is put away: "time slot player-id", read and emptied by the next map
last_read()
{
	g_last = TrieCreate()
	get_datadir(g_lastFile, charsmax(g_lastFile))
	add(g_lastFile, charsmax(g_lastFile), "/arp_h9_central_last.txt")
	new f = fopen(g_lastFile, "rt")
	if (!f)
		return
	new line[96], a[16], b[8], c[48], now = get_systime()
	while (!feof(f))
	{
		line[0] = 0
		fgets(f, line, charsmax(line))
		trim(line)
		if (parse(line, a, charsmax(a), b, charsmax(b), c, charsmax(c)) == 3 && now - str_to_num(a) >= 0 && now - str_to_num(a) <= AGAIN_SECONDS)
			TrieSetCell(g_last, c, str_to_num(b))
	}
	fclose(f)
	delete_file(g_lastFile)
}

last_write(id)
{
	new f = fopen(g_lastFile, "at")
	if (!f)
		return
	fprintf(f, "%d %d %s^n", get_systime(), g_slot[id], g_cid[id])
	fclose(f)
}

// ---- loading what the database answers ------------------------------------------------------------------------------

apply_character(id, EzJSON:ch)
{
	g_rev[id] = ezjson_object_get_number(ch, "rev")
	ARP_SetUserWallet(id, ezjson_object_get_number(ch, "money"))
	ARP_SetUserBank(id, ezjson_object_get_number(ch, "bank"))

	new uniform[64], uniformModel[64], staffModel[64], factionModel[64], faction, air = -1, female = -1
	factionModel[0] = 0
	uniform[0] = 0
	uniformModel[0] = 0
	staffModel[0] = 0
	g_guns[0] = 0
	new EzJSON:data = ezjson_object_get_value(ch, "data")
	if (data != EzInvalid_JSON)
	{
		new text[64]
		if (ezjson_object_has_value(data, "faction", EzJSONNumber))
			faction = ezjson_object_get_number(data, "faction")
		if (ezjson_object_has_value(data, "faction_model", EzJSONString))
			ezjson_object_get_string(data, "faction_model", factionModel, charsmax(factionModel))
		if (ezjson_object_has_value(data, "uniform", EzJSONString))
			ezjson_object_get_string(data, "uniform", uniform, charsmax(uniform))
		if (ezjson_object_has_value(data, "uniform_model", EzJSONString))
			ezjson_object_get_string(data, "uniform_model", uniformModel, charsmax(uniformModel))
		if (ezjson_object_has_value(data, "oxygen", EzJSONString))
		{
			ezjson_object_get_string(data, "oxygen", text, charsmax(text))
			air = text[0] ? clamp(str_to_num(text), 0, 1000) : -1
		}
		if (ezjson_object_has_value(data, "gender", EzJSONString))
		{
			ezjson_object_get_string(data, "gender", text, charsmax(text))
			female = equal(text, "female") ? 1 : equal(text, "male") ? 0 : -1
		}
		if (ezjson_object_has_value(data, "staff_model", EzJSONString))
			ezjson_object_get_string(data, "staff_model", staffModel, charsmax(staffModel))
		if (ezjson_object_has_value(data, "guns", EzJSONString))
			ezjson_object_get_string(data, "guns", g_guns, charsmax(g_guns))
		// a job this map does not offer is left in the database, and he is Unemployed here
		text[0] = 0
		if (ezjson_object_has_value(data, "job", EzJSONString))
			ezjson_object_get_string(data, "job", text, charsmax(text))
		new job = text[0] ? job_by_name(text) : 0
		copy(g_job[id], charsmax(g_job[]), job ? "" : text)
		if (!job)
			job = job_by_name("Unemployed")
		if (job)
			ARP_SetUserJobId(id, job)
		g_jobHere[id] = job
		if (ezjson_object_has_value(data, "hunger", EzJSONNumber))
			ARP_SetUserHunger(id, ezjson_object_get_number(data, "hunger"))
		new access = 0
		if (ezjson_object_has_value(data, "access", EzJSONString))
		{
			ezjson_object_get_string(data, "access", text, charsmax(text))
			access = ARP_AccessToInt(text)
		}
		// admin letters never come from a save: the central table gives them (Admin)
		ARP_SetUserAccess(id, access & ~admin_mask())
	}

	// the items: ARP's own emptied, then the inventory's put in by name
	for (new item = 1; item < MAX_ITEMS && ARP_ValidItemId(item); item++)
		if (ARP_GetUserItemNum(id, item))
			ARP_SetUserItemNum(id, item, 0)
	if (g_keep[id] == Invalid_Array)
		g_keep[id] = ArrayCreate(64, 8)
	ArrayClear(g_keep[id])
	g_bank[id] = 0
	new EzJSON:list = ezjson_object_get_value(ch, "containers")
	if (list != EzInvalid_JSON)
	{
		new count = ezjson_array_get_count(list), kind[16]
		for (new i = 0; i < count; i++)
		{
			new EzJSON:k = ezjson_array_get_value(list, i)
			ezjson_object_get_string(k, "kind", kind, charsmax(kind))
			if (equal(kind, "inventory"))
			{
				g_inv[id] = ezjson_object_get_number(k, "id")
				g_invRev[id] = ezjson_object_get_number(k, "rev")
				new EzJSON:items = ezjson_object_get_value(k, "items")
				if (items != EzInvalid_JSON)
				{
					new n = ezjson_object_get_count(items), name[64]
					for (new j = 0; j < n; j++)
					{
						ezjson_object_get_name(items, j, name, charsmax(name))
						new item = item_by_name(name)
						if (item > 0)
							ARP_SetUserItemNum(id, item, ezjson_object_get_number(items, name))
						else
						{
							ArrayPushString(g_keep[id], name)
							dbg("%s has %d of item %s, which this map does not have: kept in the database", g_cid[id], ezjson_object_get_number(items, name), name)
						}
					}
					ezjson_free(items)
				}
			}
			else if (equal(kind, "bank"))
				vault_load(id, k)
			ezjson_free(k)
		}
		ezjson_free(list)
	}

	// the model a central admin gave this character (none: the one left from another character of his is taken back)
	model_set(id, staffModel)

	faction_load(id, faction, factionModel)
	// the uniform, once the items are in (it is put on only while he has the item)
	uniform_load(id, uniform, uniformModel)
	space_load(id, female, air)

	guns_load(id, g_guns)

	// a new character's first items (arp_h9_starter_items, ARP_Core), once: havoc9.org marked it as it was made, and the save that has the
	// items takes the mark out. On a map without them the mark stays for the next one
	g_starter[id] = false
	if (data != EzInvalid_JSON && ezjson_object_has_value(data, "starter", EzJSONNumber) && ezjson_object_get_number(data, "starter") > 0
		&& callfunc_begin("H9_StarterGive", "ARP_Core.amxx") == 1)
	{
		callfunc_push_int(id)
		if (callfunc_end() > 0)
		{
			g_starter[id] = true
			g_want[id] |= W_SAVE
			soon(1.0)
		}
	}

	g_guns[0] = 0
	if (data != EzInvalid_JSON && ezjson_object_has_value(data, "vault_guns", EzJSONString))
		ezjson_object_get_string(data, "vault_guns", g_guns, charsmax(g_guns))
	vault_guns_load(id, g_guns)

	new wanted[160]
	if (data != EzInvalid_JSON && ezjson_object_has_value(data, "wanted", EzJSONString))
		ezjson_object_get_string(data, "wanted", wanted, charsmax(wanted))
	wanted_load(id, wanted)

	new given[16]
	if (data != EzInvalid_JSON && ezjson_object_has_value(data, "enlist", EzJSONString))
		ezjson_object_get_string(data, "enlist", given, charsmax(given))
	enlist_load(id, given)

	new service[224]
	if (data != EzInvalid_JSON && ezjson_object_has_value(data, "ranks", EzJSONString))
		ezjson_object_get_string(data, "ranks", service, charsmax(service))
	rank_load(id, service)

	new addict[24]
	if (data != EzInvalid_JSON && ezjson_object_has_value(data, "addiction", EzJSONString))
		ezjson_object_get_string(data, "addiction", addict, charsmax(addict))
	addict_load(id, addict)

	new piece[32]
	if (data != EzInvalid_JSON && ezjson_object_has_value(data, "piecepay", EzJSONString))
		ezjson_object_get_string(data, "piecepay", piece, charsmax(piece))
	piece_load(id, piece)

	g_guns[0] = 0
	if (data != EzInvalid_JSON && ezjson_object_has_value(data, "known", EzJSONString))
		ezjson_object_get_string(data, "known", g_guns, charsmax(g_guns))
	greet_load(id, g_guns)

	new radio[24]
	if (data != EzInvalid_JSON && ezjson_object_has_value(data, "radio", EzJSONString))
		ezjson_object_get_string(data, "radio", radio, charsmax(radio))
	radio_load(id, radio)

	new fled[16]
	if (data != EzInvalid_JSON && ezjson_object_has_value(data, "fled", EzJSONString))
		ezjson_object_get_string(data, "fled", fled, charsmax(fled))
	if (fled_load(id, fled))
	{
		g_want[id] |= W_SAVE
		soon(1.0)
	}

	spot_read(id, data)
	ms_load(id, ch, data)
	if (data != EzInvalid_JSON)
		ezjson_free(data)
}

// The character's place on this map, when the map's file is the one it was on; and the keys of its places elsewhere that have run out
spot_read(id, EzJSON:data)
{
	g_spotHere[id][0] = 0
	for (new i = 0; i < SPOT_OLD; i++)
		g_spotOld[id][i][0] = 0
	if (!g_mapSum[0])
		return
	// a new character, with nothing kept yet: it comes out of the adventure gate too
	if (data == EzInvalid_JSON)
	{
		copy(g_spotHere[id], charsmax(g_spotHere[]), "elsewhere")
		return
	}
	new here[72], key[72], text[160], sum[68], x[16], y[16], z[16], yaw[16], when[16], n = 0, old = get_systime() - SPOT_DAYS * 86400
	new hereWhen = 0, elseWhen = 0 // when it last left this map, and any other
	formatex(here, charsmax(here), "spot:%s", g_map)
	new count = ezjson_object_get_count(data)
	for (new i = 0; i < count; i++)
	{
		ezjson_object_get_name(data, i, key, charsmax(key))
		if (!equal(key, "spot:", 5) || !ezjson_object_has_value(data, key, EzJSONString))
			continue
		ezjson_object_get_string(data, key, text, charsmax(text))
		if (parse(text, sum, charsmax(sum), x, charsmax(x), y, charsmax(y), z, charsmax(z), yaw, charsmax(yaw), when, charsmax(when)) != 6)
			continue
		if (equal(key, here))
		{
			hereWhen = str_to_num(when)
			if (equali(sum, g_mapSum))
				formatex(g_spotHere[id], charsmax(g_spotHere[]), "%s %s %s %s %s", x, y, z, yaw, when)
		}
		else if (str_to_num(when) > elseWhen)
			elseWhen = str_to_num(when)
		if (!equal(key, here) && n < SPOT_OLD && str_to_num(when) < old && strlen(key) < charsmax(g_spotOld[][]))
			copy(g_spotOld[id][n++], charsmax(g_spotOld[][]), key)
	}
	// it has been on another map (this server's or another's) since it left this one, or it has no place here at all (a new character,
	// or it left this map dead or aboard): it comes in from elsewhere, and ARP_H9Gate brings it out of the adventure gate rather than
	// where it stood here long ago (a ship still brings it aboard)
	if (elseWhen > hereWhen || !g_spotHere[id][0])
		copy(g_spotHere[id], charsmax(g_spotHere[]), "elsewhere")
}

// Its place on this map now, from ARP_H9Gate, into a save's data; and the places elsewhere that have run out, taken out
app_spot(id)
{
	if (!g_mapSum[0] || is_plugin_loaded("ARP_H9Gate.amxx", true) < 0 || callfunc_begin("H9Gate_Spot", "ARP_H9Gate.amxx") != 1)
		return
	new at[4], key[72], text[160]
	callfunc_push_int(id)
	callfunc_push_array(at, 4, true)
	new has = callfunc_end()
	if (has < 0)
		return
	formatex(key, charsmax(key), "spot:%s", g_map)
	app_raw(",")
	app_str(key)
	app_raw(":")
	if (has > 0)
	{
		formatex(text, charsmax(text), "%s %d %d %d %d %d", g_mapSum, floatround(Float:at[0]), floatround(Float:at[1]), floatround(Float:at[2]), floatround(Float:at[3]), get_systime())
		app_str(text)
	}
	else
		app_raw("null")
	for (new i = 0; i < SPOT_OLD && g_spotOld[id][i][0]; i++)
	{
		app_raw(",")
		app_str(g_spotOld[id][i])
		app_raw(":null")
	}
}

// The character is in play: ARP_H9Gate puts him where it left this map, and brings him into play (arp_h9_autospawn)
gate_loaded(id)
{
	if (is_plugin_loaded("ARP_H9Gate.amxx", true) < 0 || callfunc_begin("H9Gate_Loaded", "ARP_H9Gate.amxx") != 1)
		return
	callfunc_push_int(id)
	callfunc_push_str(g_spotHere[id], false)
	callfunc_end()
}

// A job the map's .sql renamed (ARP_Core's g_JobRenamed): a character saved with the old name has the new one
new const g_jobRenamed[][][] = {{"Raid Captain","Colonel"},{"Insurgent Captain","Marshal"},{"Warlord","Tribune"},{"Free Marshal","Strategist"},{"Rebel General","Hetman"}}

job_by_name(const name[])
{
	new results[64], have[33], want[33]
	copy(want, charsmax(want), name)
	for (new r = 0; r < sizeof(g_jobRenamed); r++)
		if (equali(want, g_jobRenamed[r][1]))
			copy(want, charsmax(want), g_jobRenamed[r][0])
	new n = ARP_FindJobId(want, results, sizeof(results))   // every job whose name has it in it
	for (new i = 0; i < n && i < sizeof(results); i++)
	{
		ARP_GetJobName(results[i], have, charsmax(have))
		if (equali(have, want))
			return results[i]
	}
	return 0
}

// Whether a plugin that keeps a part of the character runs on this map: else that part is neither read nor written here
bool:runs(const file[])
{
	new plugin = is_plugin_loaded(file, true), t[2], status[16]
	if (plugin < 0)
		return false
	get_plugin(plugin, t, 1, t, 1, t, 1, t, 1, status, charsmax(status))
	return equal(status, "running") || equal(status, "debug")
}

// ARP_H9Guns: the weapons carried and the state of the stored ones (callfunc)
public H9Central_Keeps()
	return central_on() ? 1 : 0

guns_load(id, const guns[])
{
	if (!runs("ARP_H9Guns.amxx") || callfunc_begin("H9Central_GunsLoad", "ARP_H9Guns.amxx") != 1)
		return
	callfunc_push_int(id)
	callfunc_push_str(guns, false)
	callfunc_end()
}

// the getters: 1 he has one, 0 none, -1 not known here
guns_get(id, guns[], len)
{
	guns[0] = 0
	if (!runs("ARP_H9Guns.amxx") || callfunc_begin("H9Central_GunsGet", "ARP_H9Guns.amxx") != 1)
		return -1
	callfunc_push_int(id)
	callfunc_push_array(guns, len + 1, true)
	callfunc_push_int(len)
	return callfunc_end()
}

// ARP_H9Wanted: the bounties the factions have on him, "side:bounty side:bounty" (callfunc)
wanted_load(id, const text[])
{
	if (!runs("ARP_H9Wanted.amxx") || callfunc_begin("H9Central_WantedLoad", "ARP_H9Wanted.amxx") != 1)
		return
	callfunc_push_int(id)
	callfunc_push_str(text, false)
	callfunc_end()
}

wanted_get(id, text[], len)
{
	text[0] = 0
	if (!runs("ARP_H9Wanted.amxx") || callfunc_begin("H9Central_WantedGet", "ARP_H9Wanted.amxx") != 1)
		return -1
	callfunc_push_int(id)
	callfunc_push_array(text, len + 1, true)
	callfunc_push_int(len)
	callfunc_end()
	return text[0] ? 1 : 0
}

// ARP_H9Ranks: the character's reputation with the two sides (callfunc)
rank_load(id, const text[])
{
	if (!runs("ARP_H9Ranks.amxx") || callfunc_begin("H9Central_RankLoad", "ARP_H9Ranks.amxx") != 1)
		return
	callfunc_push_int(id)
	callfunc_push_str(text, false)
	callfunc_end()
}

rank_get(id, text[], len)
{
	text[0] = 0
	if (!runs("ARP_H9Ranks.amxx") || callfunc_begin("H9Central_RankGet", "ARP_H9Ranks.amxx") != 1)
		return -1
	callfunc_push_int(id)
	callfunc_push_array(text, len + 1, true)
	callfunc_push_int(len)
	return callfunc_end() == 1 ? (text[0] ? 1 : 0) : -1
}

// ARP_H9CombatLog: what a leave in the middle of a fight costs this character (callfunc). 1: the bank paid, and that is to be saved
fled_load(id, const text[])
{
	if (!runs("ARP_H9CombatLog.amxx") || callfunc_begin("H9Central_FledLoad", "ARP_H9CombatLog.amxx") != 1)
		return 0
	callfunc_push_int(id)
	callfunc_push_str(text, false)
	return callfunc_end()
}

fled_get(id, text[], len)
{
	text[0] = 0
	if (!runs("ARP_H9CombatLog.amxx") || callfunc_begin("H9Central_FledGet", "ARP_H9CombatLog.amxx") != 1)
		return -1
	callfunc_push_int(id)
	callfunc_push_int(g_leaving)
	callfunc_push_array(text, len + 1, true)
	callfunc_push_int(len)
	return callfunc_end()
}

// ARP_H9Mining: the character's addiction to Spice, "<addiction> <craving>" (callfunc). The key is left as it is where the plugin does not run or has no addiction
addict_load(id, const text[])
{
	if (!runs("ARP_H9Mining.amxx") || callfunc_begin("H9Central_AddictLoad", "ARP_H9Mining.amxx") != 1)
		return
	callfunc_push_int(id)
	callfunc_push_str(text, false)
	callfunc_end()
}

addict_get(id, text[], len)
{
	text[0] = 0
	if (!runs("ARP_H9Mining.amxx") || callfunc_begin("H9Central_AddictGet", "ARP_H9Mining.amxx") != 1)
		return -1
	callfunc_push_int(id)
	callfunc_push_array(text, len + 1, true)
	callfunc_push_int(len)
	return callfunc_end()
}

// ... the central character is no longer in play: the local one's is read
addict_drop(id)
{
	if (!runs("ARP_H9Mining.amxx") || callfunc_begin("H9Central_AddictDrop", "ARP_H9Mining.amxx") != 1)
		return
	callfunc_push_int(id)
	callfunc_end()
}

// ARP_H9PiecePay: what the character earned by work in this payday's time, on every server together, "<period> <dollars>" (callfunc), so that the cap of
// a payday (arp_h9_piecepay_cap) is not given again by another server or a leave. The key is left as it is where the plugin does not run or does not count it
piece_load(id, const text[])
{
	if (!runs("ARP_H9PiecePay.amxx") || callfunc_begin("H9Central_PieceLoad", "ARP_H9PiecePay.amxx") != 1)
		return
	callfunc_push_int(id)
	callfunc_push_str(text, false)
	callfunc_end()
}

piece_get(id, text[], len)
{
	text[0] = 0
	if (!runs("ARP_H9PiecePay.amxx") || callfunc_begin("H9Central_PieceGet", "ARP_H9PiecePay.amxx") != 1)
		return -1
	callfunc_push_int(id)
	callfunc_push_array(text, len + 1, true)
	callfunc_push_int(len)
	return callfunc_end()
}

// ... the central character is no longer in play: the local one's is read
piece_drop(id)
{
	if (!runs("ARP_H9PiecePay.amxx") || callfunc_begin("H9Central_PieceDrop", "ARP_H9PiecePay.amxx") != 1)
		return
	callfunc_push_int(id)
	callfunc_end()
}

// ARP_H9Greet: whom the character has greeted, by their characters' numbers (callfunc)
greet_load(id, const text[])
{
	if (!runs("ARP_H9Greet.amxx") || callfunc_begin("H9Greet_Load", "ARP_H9Greet.amxx") != 1)
		return
	callfunc_push_int(id)
	callfunc_push_str(g_member[id], false)
	callfunc_push_str(text, false)
	callfunc_end()
}

greet_get(id, text[], len)
{
	text[0] = 0
	if (!runs("ARP_H9Greet.amxx") || callfunc_begin("H9Greet_Get", "ARP_H9Greet.amxx") != 1)
		return -1
	callfunc_push_int(id)
	callfunc_push_array(text, len + 1, true)
	callfunc_push_int(len)
	return callfunc_end()
}

// ... the central character is no longer in play: the local one's is read
greet_drop(id)
{
	if (!runs("ARP_H9Greet.amxx") || callfunc_begin("H9Greet_Drop", "ARP_H9Greet.amxx") != 1)
		return
	callfunc_push_int(id)
	callfunc_end()
}

// ARP_H9Radio: the channel of the character's radio, and whether it is on (callfunc)
radio_load(id, const text[])
{
	if (!runs("ARP_H9Radio.amxx") || callfunc_begin("H9Radio_Load", "ARP_H9Radio.amxx") != 1)
		return
	callfunc_push_int(id)
	callfunc_push_str(text, false)
	callfunc_end()
}

radio_get(id, text[], len)
{
	text[0] = 0
	if (!runs("ARP_H9Radio.amxx") || callfunc_begin("H9Radio_Get", "ARP_H9Radio.amxx") != 1)
		return -1
	callfunc_push_int(id)
	callfunc_push_array(text, len + 1, true)
	callfunc_push_int(len)
	return callfunc_end()
}

// ... the central character is no longer in play: the local one's is read
radio_drop(id)
{
	if (!runs("ARP_H9Radio.amxx") || callfunc_begin("H9Radio_Drop", "ARP_H9Radio.amxx") != 1)
		return
	callfunc_push_int(id)
	callfunc_end()
}

// ARP_H9Vault: the character's storage at the banks, a container of its own (callfunc). What this map does not have is kept there by its name
bool:vault_begin(const func[])
	return runs("ARP_H9Vault.amxx") && callfunc_begin(func, "ARP_H9Vault.amxx") == 1

vault_off(id)
{
	if (!vault_begin("H9Vault_Off"))
		return
	callfunc_push_int(id)
	callfunc_end()
}

vault_load(id, EzJSON:k)
{
	g_bank[id] = ezjson_object_get_number(k, "id")
	g_bankRev[id] = ezjson_object_get_number(k, "rev")
	vault_off(id)
	new EzJSON:items = ezjson_object_get_value(k, "items")
	if (items != EzInvalid_JSON)
	{
		new n = ezjson_object_get_count(items), name[64]
		for (new j = 0; j < n; j++)
		{
			ezjson_object_get_name(items, j, name, charsmax(name))
			new num = ezjson_object_get_number(items, name)
			if (!vault_begin("H9Vault_Put"))
				continue
			callfunc_push_int(id)
			callfunc_push_str(name, false)
			callfunc_push_int(num)
			callfunc_end()
		}
		ezjson_free(items)
	}
	// where its stacks lie (arp_h9_vault_cells): [[cell, item, count], ...]
	if (ezjson_object_has_value(k, "cells", EzJSONArray))
	{
		new EzJSON:cells = ezjson_object_get_value(k, "cells"), name[64]
		new n = ezjson_array_get_count(cells)
		for (new j = 0; j < n; j++)
		{
			new EzJSON:c = ezjson_array_get_value(cells, j)
			ezjson_array_get_string(c, 1, name, charsmax(name))
			if (vault_begin("H9Vault_Cell"))
			{
				callfunc_push_int(id)
				callfunc_push_int(ezjson_array_get_number(c, 0))
				callfunc_push_str(name, false)
				callfunc_push_int(ezjson_array_get_number(c, 2))
				callfunc_end()
			}
			ezjson_free(c)
		}
		ezjson_free(cells)
	}
	if (!vault_begin("H9Vault_On"))
		return
	callfunc_push_int(id)
	callfunc_end()
}

// How many kinds are in it; -1: not known here
vault_count(id)
{
	if (!g_bank[id] || !vault_begin("H9Vault_Count"))
		return -1
	callfunc_push_int(id)
	return callfunc_end()
}

app_vault(id)
{
	new count = vault_count(id), name[64], first = 1
	if (count < 0)
		return
	app_raw(",{^"id^":")
	app_num(g_bank[id])
	app_raw(",^"rev^":")
	app_num(g_bankRev[id])
	app_raw(",^"items^":{")
	for (new r = 0; r < count; r++)
	{
		if (!vault_begin("H9Vault_At"))
			continue
		callfunc_push_int(id)
		callfunc_push_int(r)
		callfunc_push_array(name, sizeof(name), true)
		callfunc_push_int(charsmax(name))
		new num = callfunc_end()
		if (num < 1)
			continue
		if (!first)
			app_raw(",")
		first = 0
		app_str(name)
		app_raw(":")
		app_num(num)
	}
	app_raw("}")
	app_vault_cells(id)
	app_raw("}")
}

// Where its stacks lie (ARP_H9Vault, arp_h9_vault_cells): [[cell, item, count], ...]; nothing when they are not kept here, and the central database keeps its own then
app_vault_cells(id)
{
	if (!vault_begin("H9Vault_Cells"))
		return
	callfunc_push_int(id)
	new count = callfunc_end(), name[64], at, first = 1
	if (count < 0)
		return
	app_raw(",^"cells^":[")
	for (new c = 0; c < count; c++)
	{
		if (!vault_begin("H9Vault_CellAt"))
			continue
		callfunc_push_int(id)
		callfunc_push_int(c)
		callfunc_push_intrf(at)
		callfunc_push_array(name, sizeof(name), true)
		callfunc_push_int(charsmax(name))
		new num = callfunc_end()
		if (num < 1)
			continue
		if (!first)
			app_raw(",")
		first = 0
		app_raw("[")
		app_num(at)
		app_raw(",")
		app_str(name)
		app_raw(",")
		app_num(num)
		app_raw("]")
	}
	app_raw("]")
}

// ARP_H9Guns keeps the states of the weapons in it as those of a ship with the number -id
vault_guns_load(id, const guns[])
{
	if (!runs("ARP_H9Guns.amxx") || callfunc_begin("H9Guns_ShipLoad", "ARP_H9Guns.amxx") != 1)
		return
	callfunc_push_int(-id)
	callfunc_push_str(guns, false)
	callfunc_end()
}

vault_guns_get(id, guns[], len)
{
	guns[0] = 0
	if (vault_count(id) < 0 || !runs("ARP_H9Guns.amxx") || callfunc_begin("H9Guns_ShipText", "ARP_H9Guns.amxx") != 1)
		return -1
	callfunc_push_int(-id)
	callfunc_push_array(guns, len + 1, true)
	callfunc_push_int(len)
	return callfunc_end() > 0 ? 1 : 0
}

// ARP_H9Gate: the slot of the character in play, 0 when there is none
public H9Central_Slot(id)
	return id >= 1 && id < MAXPL && g_state[id] == ST_LOADED && !g_dead[id] ? g_slot[id] : 0

// ARP_H9Vault: this character is loaded, and may be changed
// ARP_H9Ranks (callfunc): whether he is a central admin, his character in play here: 1, else 0
public H9Central_IsAdmin(id)
	return id >= 1 && id < MAXPL && g_state[id] == ST_LOADED && g_adminBits[id] ? 1 : 0

public H9Central_InPlay(id)
	return id >= 1 && id < MAXPL && g_state[id] == ST_LOADED && !g_dead[id] ? 1 : 0

// ARP_NPCs: when a recruiting office last gave this character its equipment (callfunc)
enlist_load(id, const text[])
{
	if (!runs("ARP_NPCs.amxx") || callfunc_begin("H9Central_EnlistLoad", "ARP_NPCs.amxx") != 1)
		return
	callfunc_push_int(id)
	callfunc_push_str(text, false)
	callfunc_end()
}

enlist_get(id, text[], len)
{
	text[0] = 0
	if (!runs("ARP_NPCs.amxx") || callfunc_begin("H9Central_EnlistGet", "ARP_NPCs.amxx") != 1)
		return -1
	callfunc_push_int(id)
	callfunc_push_array(text, len + 1, true)
	callfunc_push_int(len)
	callfunc_end()
	return text[0] ? 1 : 0
}

// ARP_Uniforms' side of the character's data (callfunc: nothing when that plugin is not loaded)
uniform_load(id, const uniform[], const model[])
{
	if (!runs("ARP_Uniforms.amxx") || callfunc_begin("H9Central_UniformLoad", "ARP_Uniforms.amxx") != 1)
		return
	callfunc_push_int(id)
	callfunc_push_str(uniform, false)
	callfunc_push_str(model, false)
	callfunc_end()
}

uniform_get(id, uniform[], ulen, model[], mlen)
{
	uniform[0] = 0
	model[0] = 0
	if (!runs("ARP_Uniforms.amxx") || callfunc_begin("H9Central_UniformGet", "ARP_Uniforms.amxx") != 1)
		return -1
	callfunc_push_int(id)
	callfunc_push_array(uniform, ulen + 1, true)
	callfunc_push_int(ulen)
	callfunc_push_array(model, mlen + 1, true)
	callfunc_push_int(mlen)
	return callfunc_end()
}

// ARP_Uniforms' space suit: the character's gender (-1 not known, 0, 1) and the suit's air in tenths (-1: none kept)
space_load(id, female, air)
{
	if (!runs("ARP_Uniforms.amxx") || callfunc_begin("H9Central_SpaceLoad", "ARP_Uniforms.amxx") != 1)
		return
	callfunc_push_int(id)
	callfunc_push_int(female)
	callfunc_push_int(air)
	callfunc_end()
}

// the air for the save as text: -1 without the plugin, 0 while none is known, 1 with it
space_get(id, out[], len)
{
	out[0] = 0
	if (!runs("ARP_Uniforms.amxx") || callfunc_begin("H9Central_SpaceGet", "ARP_Uniforms.amxx") != 1)
		return -1
	callfunc_push_int(id)
	new air = callfunc_end()
	if (air < 0)
		return 0
	formatex(out, len, "%d", air)
	return 1
}

// ARP_ForceModel's side of the character's faction, which goes along to adventure maps (callfunc, as the uniform)
faction_load(id, faction, const model[])
{
	if (!runs("ARP_ForceModel.amxx") || callfunc_begin("H9Central_FactionLoad", "ARP_ForceModel.amxx") != 1)
		return
	callfunc_push_int(id)
	callfunc_push_int(faction)
	callfunc_push_str(model, false)
	callfunc_end()
}

faction_get(id, model[], mlen)
{
	model[0] = 0
	if (!runs("ARP_ForceModel.amxx") || callfunc_begin("H9Central_FactionGet", "ARP_ForceModel.amxx") != 1)
		return -1
	callfunc_push_int(id)
	callfunc_push_array(model, mlen + 1, true)
	callfunc_push_int(mlen)
	return callfunc_end()
}

// ARP_ForceModel's side of a model a central admin gives (callfunc): 1 done, 0 not a player to dress, -1 not installed, -2 without that plugin
model_set(id, const model[])
{
	if (!runs("ARP_ForceModel.amxx") || callfunc_begin("H9Central_ModelSet", "ARP_ForceModel.amxx") != 1)
		return -2
	callfunc_push_int(id)
	callfunc_push_str(model, false)
	return callfunc_end()
}

model_get(id, model[], mlen)
{
	model[0] = 0
	if (!runs("ARP_ForceModel.amxx") || callfunc_begin("H9Central_ModelGet", "ARP_ForceModel.amxx") != 1)
		return -1
	callfunc_push_int(id)
	callfunc_push_array(model, mlen + 1, true)
	callfunc_push_int(mlen)
	return callfunc_end()
}

// arp_central_model <player> <model|off>: for those the central table names, proven by their linked havoc9.org account and with their own character loaded;
// a local admin has no part in it. Kept with the player's central character until it is taken back.
public CmdModel(id)
{
	if (!is_user_connected(id))
		return PLUGIN_HANDLED
	if (!central_on())
	{
		console_print(id, "[HAVOC 9] arp_central_model needs HAVOC 9's central database, which this server does not use now.")
		return PLUGIN_HANDLED
	}
	if (g_state[id] != ST_LOADED || !g_adminBits[id])
	{
		console_print(id, "[HAVOC 9] arp_central_model is for central admins: your linked account must be one, and your character loaded.")
		return PLUGIN_HANDLED
	}
	new who[33], model[64]
	read_argv(1, who, charsmax(who))
	read_argv(2, model, charsmax(model))
	trim(model)
	if (!who[0] || !model[0])
	{
		console_print(id, "Usage: arp_central_model <name or #userid> <model or off>   (model: a folder of models/player)")
		return PLUGIN_HANDLED
	}
	new target = cmd_target(id, who, CMDTARGET_ALLOW_SELF | CMDTARGET_NO_BOTS)
	if (!target)
		return PLUGIN_HANDLED
	if (g_state[target] != ST_LOADED)
	{
		console_print(id, "[HAVOC 9] That player has no character in play yet.")
		return PLUGIN_HANDLED
	}
	new bool:off = bool:equali(model, "off"), name[33], admin[33]
	if (off)
		model[0] = 0
	get_user_name(target, name, charsmax(name))
	get_user_name(id, admin, charsmax(admin))
	switch (model_set(target, model))
	{
		case 1:
		{
			log_amx("[arp_h9_central] central admin %s (%s) set the model of %s (%s): %s", admin, g_cid[id], name, g_cid[target], off ? "taken back" : model)
			if (off)
			{
				console_print(id, "[HAVOC 9] %s wears their own model again.", name)
				client_print(target, print_chat, "[HAVOC 9] A central admin gave you your own model back.")
			}
			else
			{
				console_print(id, "[HAVOC 9] %s now wears %s. To take it back: arp_central_model #%d off", name, model, get_user_userid(target))
				client_print(target, print_chat, "[HAVOC 9] A central admin set your model.")
			}
			want(target, W_SAVE)
		}
		case -1: console_print(id, "[HAVOC 9] There is no player model of that name on this server (a folder of models/player).")
		case -2: console_print(id, "[HAVOC 9] This server does not run ARP_ForceModel, which puts models on players.")
		default: console_print(id, "[HAVOC 9] That player's model cannot be set.")
	}
	return PLUGIN_HANDLED
}

// What a door keeps in its private data: where it stands (0 open, 1 shut, 2 opening, 3 shutting) and its master, the name of its lock
#define PD_DOOR_STATE  28
#define PD_DOOR_MASTER 59
#define SF_DOOR_STAYS  32

bool:is_door(ent)
{
	new cls[24]
	if (ent < 1 || !pev_valid(ent))
		return false
	pev(ent, pev_classname, cls, charsmax(cls))
	return equal(cls, "func_door") || equal(cls, "func_door_rotating")
}

// One door is opened, or shut. Its lock is taken off for the one use and is back after it: the door's own time, and its lock, go on as always
door_work(id, ent, bool:shut)
{
	new at = get_pdata_int(ent, PD_DOOR_STATE)
	if (at != (shut ? 0 : 1))
		return 0
	if (shut && !(pev(ent, pev_spawnflags) & SF_DOOR_STAYS))
	{
		new Float:now
		pev(ent, pev_ltime, now)
		set_pev(ent, pev_nextthink, now + 0.05)
		return 1
	}
	new master = get_pdata_int(ent, PD_DOOR_MASTER)
	set_pdata_int(ent, PD_DOOR_MASTER, 0)
	if (shut)
		dllfunc(DLLFunc_Use, ent, 0, 0, 2, 0.0)
	else
		dllfunc(DLLFunc_Use, ent, id, id, 1, 0.0)
	set_pdata_int(ent, PD_DOOR_MASTER, master)
	return 1
}

// ARP_H9Admin (callfunc) and arp_opendoor: whether he may do what an admin may on this map. With the central database in use its admins, their character in play;
// else the server's own (the letter h, ADMIN_CFG)
public H9Central_AdminMay(id)
	return id >= 1 && id < MAXPL && is_user_connected(id) && (central_set() ? g_state[id] == ST_LOADED && g_adminBits[id] : (get_user_flags(id) & ADMIN_CFG) != 0) ? 1 : 0

// ARP_H9Admin (callfunc): he has no character in play yet, on a map that is played with them
public H9Central_AtScreen(id)
	return id >= 1 && id < MAXPL && ((g_state[id] != ST_NONE && g_state[id] != ST_LOADED) || shut_out(id)) ? 1 : 0

// arp_opendoor: the door he looks at, and those that bear its name (the other half of a double door, a gate in two parts). With the central database in use it
// is for central admins, as arp_central_model is. A server that does not use it has none: there it is for its own admins (the letter h, ADMIN_CFG)
public CmdDoor(id)
{
	if (!is_user_connected(id))
		return PLUGIN_HANDLED
	if (!get_pcvar_num(p_door))
	{
		console_print(id, "[HAVOC 9] arp_opendoor is switched off on this server (arp_h9_opendoor 0).")
		return PLUGIN_HANDLED
	}
	if (!H9Central_AdminMay(id))
	{
		console_print(id, central_set() ? "[HAVOC 9] arp_opendoor is for central admins: your linked account must be one, and your character loaded."
			: "[HAVOC 9] arp_opendoor is for the admins of this server.")
		return PLUGIN_HANDLED
	}

	new Float:from[3], Float:to[3], Float:ofs[3], Float:ang[3], name[33], other[33], admin[33], n
	pev(id, pev_origin, from)
	pev(id, pev_view_ofs, ofs)
	pev(id, pev_v_angle, ang)
	engfunc(EngFunc_MakeVectors, ang)
	global_get(glb_v_forward, to)
	for (new i = 0; i < 3; i++)
	{
		from[i] += ofs[i]
		to[i] = from[i] + to[i] * 4096.0
	}
	engfunc(EngFunc_TraceLine, from, to, 0, id, 0)
	new ent = get_tr2(0, TR_pHit)
	if (!is_door(ent))
	{
		console_print(id, "[HAVOC 9] You are not looking at a door.")
		return PLUGIN_HANDLED
	}
	new at = get_pdata_int(ent, PD_DOOR_STATE)
	if (at != 0 && at != 1)
	{
		console_print(id, "[HAVOC 9] That door is moving: try again when it stands still.")
		return PLUGIN_HANDLED
	}

	pev(ent, pev_targetname, name, charsmax(name))
	n = door_work(id, ent, at == 0)
	for (new e = -1; name[0] && (e = engfunc(EngFunc_FindEntityByString, e, "targetname", name)) > 0;)
		if (e != ent && is_door(e))
		{
			pev(e, pev_targetname, other, charsmax(other))
			if (equal(other, name))
				n += door_work(id, e, at == 0)
		}

	get_user_name(id, admin, charsmax(admin))
	log_amx("[arp_h9_central] admin %s (%s) %s the door %d ^"%s^" (%d in all)", admin, g_cid[id], at == 0 ? "shut" : "opened", ent, name, n)
	console_print(id, "[HAVOC 9] The door is %s.", at == 0 ? "shutting" : "opening")
	return PLUGIN_HANDLED
}

// arp_central_skill <player> <skill|all> <0-100>: for the same admins as arp_central_model. msscript sets it (msscript_skill, skillset.cpp), on an adventure map,
// where a character has its skills; it is saved with the character.
public CmdSkill(id)
{
	if (!is_user_connected(id))
		return PLUGIN_HANDLED
	if (!central_on())
	{
		console_print(id, "[HAVOC 9] arp_central_skill needs HAVOC 9's central database, which this server does not use now.")
		return PLUGIN_HANDLED
	}
	if (g_state[id] != ST_LOADED || !g_adminBits[id])
	{
		console_print(id, "[HAVOC 9] arp_central_skill is for central admins: your linked account must be one, and your character loaded.")
		return PLUGIN_HANDLED
	}
	new who[33], skill[32], level[8]
	read_argv(1, who, charsmax(who))
	read_argv(2, skill, charsmax(skill))
	read_argv(3, level, charsmax(level))
	new bool:plain = skill[0] != 0
	for (new i = 0; skill[i]; i++)
		if (!isalpha(skill[i]) && skill[i] != ' ')
			plain = false
	if (!who[0] || !plain || !level[0] || !is_str_num(level) || str_to_num(level) > 100)
	{
		console_print(id, "Usage: arp_central_skill <name or #userid> <skill or all> <0-100>")
		console_print(id, "Skills: sidearms, primaries, specials, heavy, energy, swordsmanship, smallarms, bluntarms, axehandling, othermelee, martialarts")
		return PLUGIN_HANDLED
	}
	new target = cmd_target(id, who, CMDTARGET_ALLOW_SELF | CMDTARGET_NO_BOTS)
	if (!target)
		return PLUGIN_HANDLED
	if (g_state[target] != ST_LOADED)
	{
		console_print(id, "[HAVOC 9] That player has no character in play yet.")
		return PLUGIN_HANDLED
	}
	if (!cvar_exists("msscript_skill_got"))
	{
		console_print(id, "[HAVOC 9] This server does not run the adventure plugin, which keeps the skills.")
		return PLUGIN_HANDLED
	}
	new name[33], admin[33], num = str_to_num(level)
	get_user_name(target, name, charsmax(name))
	get_user_name(id, admin, charsmax(admin))
	set_cvar_num("msscript_skill_got", -1)
	server_cmd("msscript_skill %d ^"%s^" %d", target, skill, num)
	server_exec()
	switch (get_cvar_num("msscript_skill_got"))
	{
		case 1:
		{
			log_amx("[arp_h9_central] central admin %s (%s) set a skill of %s (%s): %s %d", admin, g_cid[id], name, g_cid[target], skill, num)
			console_print(id, "[HAVOC 9] %s: %s is %d now.", name, skill, num)
			client_print(target, print_chat, "[HAVOC 9] A central admin set your skill: %s %d.", skill, num)
			want(target, W_SAVE)
		}
		case 0: console_print(id, "[HAVOC 9] There is no skill of that name. Give the command alone for the list.")
		case -2: console_print(id, "[HAVOC 9] Skills can be set on an adventure map only.")
		default: console_print(id, "[HAVOC 9] That player has no adventure character in play.")
	}
	return PLUGIN_HANDLED
}

item_by_name(const name[])
	return max(0, ARP_ItemByKey(name))

// The central table's letters for a player: "*" is every admin letter of this server
admin_grant(id, const flags[])
{
	new mask = admin_mask(), letters[32]
	copy(letters, charsmax(letters), flags)
	g_adminBits[id] = equal(letters, "*") ? mask : letters[0] ? ARP_AccessToInt(letters) : 0
	new access = ARP_H9_OwnAccess(id), want = (access & ~mask) | g_adminBits[id]
	if (access != want)
		ARP_SetUserAccess(id, want)
}

// With every renewal: [[member, letters]] of the characters in play here
admins_of(EzJSON:root)
{
	if (!ezjson_object_has_value(root, "admins", EzJSONArray))
		return
	new EzJSON:list = ezjson_object_get_value(root, "admins"), count = ezjson_array_get_count(list), member[24], flags[32]
	for (new i = 0; i < count; i++)
	{
		new EzJSON:k = ezjson_array_get_value(list, i)
		ezjson_array_get_string(k, 0, member, charsmax(member))
		ezjson_array_get_string(k, 1, flags, charsmax(flags))
		ezjson_free(k)
		for (new id = 1; id < MAXPL; id++)
			if (g_state[id] == ST_LOADED && is_user_connected(id) && equal(g_member[id], member))
			{
				new was = g_adminBits[id]
				admin_grant(id, flags)
				if (was != g_adminBits[id])
					log_amx("[arp_h9_central] %s: central admin letters are now ^"%s^"", g_cid[id], flags)
			}
	}
	ezjson_free(list)
}

// ---- who is barred from the Republic or the Insurrection -------------------------------------------------------------

// ARP_NPCs, ARP_H9Ranks (callfunc): 1 when the side, 1 the Republic or 2 the Insurrection, may not take him, else 0
public H9Central_FactionBar(id, side)
	return id >= 1 && id < MAXPL && (side == 1 || side == 2) && g_state[id] == ST_LOADED && g_bar[id][side][0] ? 1 : 0

// the same, with the line that tells him why: its length, 0 when he is not barred
public H9Central_FactionBarText(id, side, out[], len)
{
	out[0] = 0
	return H9Central_FactionBar(id, side) ? formatex(out, len, "The %s bars you: %s", side == 1 ? "Republic" : "Insurrection", g_bar[id][side]) : 0
}

// [[member, side, reason, until]] with a claim (its player) and with every renewal (0: everybody in play here). A site that has no bars says nothing of them
bars_of(EzJSON:root, player)
{
	new bool:has = bool:ezjson_object_has_value(root, "bars", EzJSONArray)
	if (!has && !player)
		return
	for (new id = 1; id < MAXPL; id++)
		if (!player || id == player)
			g_bar[id][1][0] = g_bar[id][2][0] = 0
	if (!has)
		return

	new EzJSON:list = ezjson_object_get_value(root, "bars"), count = ezjson_array_get_count(list), member[24], why[104], until[24]
	for (new i = 0; i < count; i++)
	{
		new EzJSON:k = ezjson_array_get_value(list, i), side = ezjson_array_get_number(k, 1)
		ezjson_array_get_string(k, 0, member, charsmax(member))
		ezjson_array_get_string(k, 2, why, charsmax(why))
		ezjson_array_get_string(k, 3, until, charsmax(until))
		ezjson_free(k)
		if (side != 1 && side != 2)
			continue
		replace_string(why, charsmax(why), "%", "")   // a chat line is a format for the game
		for (new id = 1; id < MAXPL; id++)
			if ((!player || id == player) && g_state[id] == ST_LOADED && equal(g_member[id], member))
				formatex(g_bar[id][side], charsmax(g_bar[][]), until[0] ? "%s (until %s)" : "%s", why[0] ? why : "no reason given", until)
	}
	ezjson_free(list)

	for (new id = 1; id < MAXPL; id++)
		for (new side = 1; side <= 2; side++)
			if ((!player || id == player) && H9Central_FactionBar(id, side) && is_user_connected(id) && serves(id, side))
				bar_dismiss(id, side)
}

// Whether he is a member of that side: by his job, and on an adventure map, which knows no jobs, by the faction he brought
bool:serves(id, side)
{
	if (get_cvar_num("arp_h9_adventure_on") > 0)
	{
		new model[64]
		return faction_get(id, model, charsmax(model)) == side
	}
	new job = ARP_GetUserJobId(id)
	if (job < 1)
		return false
	new access = ARP_GetJobAccess(job)
	if (access & (letters_of(g_PoliceAccessCvar) | letters_of(g_MedicalAccessCvar) | ARP_AccessToInt("g")))
		return side == 1
	return side == 2 && access & letters_of("arp_h9_insurgent_access")
}

letters_of(const cvar[])
{
	new letters[32]
	get_cvar_string(cvar, letters, charsmax(letters))
	return ARP_AccessToInt(letters)
}

// A barred member leaves: he is Unemployed, and a Proletarian
bar_dismiss(id, side)
{
	new job = job_by_name("Unemployed"), line[192]
	if (get_cvar_num("arp_h9_adventure_on") > 0)
	{
		faction_load(id, 3, "")
		copy(g_job[id], charsmax(g_job[]), "Unemployed")   // the job he left on a roleplay map
	}
	else if (!rank_dismiss(id, side))
	{
		if (job < 1)
			return
		ARP_SetUserJobId(id, job)
		ARP_SetUserJobRight(id, 0)
	}
	want(id, W_SAVE)
	H9Central_FactionBarText(id, side, line, charsmax(line))
	client_print(id, print_chat, "[HAVOC 9] You are dismissed. %s", line)
	log_amx("[arp_h9_central] %s is dismissed. %s", g_cid[id], line)
}

// ARP_H9Ranks dismisses him, and his reputation with that side goes too (callfunc); false without that plugin
bool:rank_dismiss(id, side)
{
	if (!runs("ARP_H9Ranks.amxx") || callfunc_begin("H9Rank_Dismiss", "ARP_H9Ranks.amxx") != 1)
		return false
	callfunc_push_int(id)
	callfunc_push_int(side)
	return callfunc_end() == 1
}

admin_mask()
{
	new letters[32]
	get_cvar_string("arp_admin_access", letters, charsmax(letters))
	return ARP_AccessToInt(letters)
}

ask_admin(id)
{
	body_begin()
	app_id(id)
	app_raw("}")
	post_call(id, CALL_ADMIN, "/arp/admin")
}

// ---- a save's fields ------------------------------------------------------------------------------------------------

// A field of the character's data: its text, or null to take it out of the database; nothing when this map does not know (has -1)
app_field(const key[], has, const text[])
{
	if (has < 0)
		return
	app_raw(",^"")
	app_raw(key)
	app_raw("^":")
	if (has > 0 && text[0])
		app_str(text)
	else
		app_raw("null")
}

// The character as a save's fields: rev, money, bank, data, the adventure part and the inventory.
app_save_fields(id, bool:adventure)
{
	app_raw("^"rev^":")
	app_num(g_rev[id])
	app_raw(",^"money^":")
	app_num(max(0, ARP_GetUserWallet(id)))
	app_raw(",^"bank^":")
	app_num(ARP_GetUserBank(id))   // below zero: a debt
	new job[33], access[32]
	ARP_IntToAccess(ARP_H9_OwnAccess(id) & ~admin_mask(), access, charsmax(access))
	app_raw(",^"data^":{^"hunger^":")
	app_num(ARP_GetUserHunger(id))
	app_raw(",^"access^":")
	app_str(access)
	new jobid = ARP_GetUserJobId(id)
	if (jobid > 0 && !(g_job[id][0] && jobid == g_jobHere[id]))
	{
		ARP_GetJobName(jobid, job, charsmax(job))
		app_raw(",^"job^":")
		app_str(job)
	}
	else if (equal(g_job[id], "Unemployed"))   // dismissed on a map without jobs (bar_dismiss)
		app_raw(",^"job^":^"Unemployed^"")
	new text[64], model[64], has = faction_get(id, model, charsmax(model))
	if (has > 0)
	{
		app_raw(",^"faction^":")
		app_num(has)
	}
	else
		app_field("faction", has, "")
	app_field("faction_model", has, model)
	has = uniform_get(id, text, charsmax(text), model, charsmax(model))
	app_field("uniform", has, text)
	app_field("uniform_model", has, model)
	has = space_get(id, text, charsmax(text))
	if (has > 0)
		app_field("oxygen", has, text)
	has = model_get(id, model, charsmax(model))
	app_field("staff_model", has, model)
	has = guns_get(id, g_guns, charsmax(g_guns))
	app_field("guns", has, g_guns)
	has = vault_guns_get(id, g_guns, charsmax(g_guns))
	app_field("vault_guns", has, g_guns)
	new wanted[160]
	has = wanted_get(id, wanted, charsmax(wanted))
	app_field("wanted", has, wanted)
	has = enlist_get(id, text, charsmax(text))
	app_field("enlist", has, text)
	new service[224]
	has = rank_get(id, service, charsmax(service))
	app_field("ranks", has, service)
	has = fled_get(id, text, charsmax(text))
	app_field("fled", has, text)
	has = addict_get(id, text, charsmax(text))
	app_field("addiction", has, text)
	has = piece_get(id, text, charsmax(text))
	app_field("piecepay", has, text)
	has = greet_get(id, g_guns, charsmax(g_guns))
	app_field("known", has, g_guns)
	has = radio_get(id, text, charsmax(text))
	app_field("radio", has, text)
	app_spot(id)
	if (g_starter[id])
		app_raw(",^"starter^":null")
	if (adventure && g_advBase >= 0)
	{
		app_raw(",^"base^":")
		app_num(g_advBase)
	}
	app_raw("}")
	if (adventure)
		app_adventure()
	app_raw(",^"containers^":[{^"id^":")
	app_num(g_inv[id])
	app_raw(",^"rev^":")
	app_num(g_invRev[id])
	app_raw(",^"items^":{")
	new name[64], first = 1
	for (new item = 1; item < MAX_ITEMS && ARP_ValidItemId(item); item++)
	{
		new num = ARP_GetUserItemNum(id, item)
		if (num <= 0)
			continue
		ARP_GetItemKey(item, name, charsmax(name))
		if (!first)
			app_raw(",")
		first = 0
		app_str(name)
		app_raw(":")
		app_num(num)
	}
	app_raw("}")
	if (g_keep[id] != Invalid_Array && ArraySize(g_keep[id]))
	{
		app_raw(",^"keep^":[")
		for (new i = 0; i < ArraySize(g_keep[id]); i++)
		{
			ArrayGetString(g_keep[id], i, name, charsmax(name))
			if (i)
				app_raw(",")
			app_str(name)
		}
		app_raw("]")
	}
	app_raw("}")
	app_vault(id)
	app_raw("]")
}

// ---- saving --------------------------------------------------------------------------------------------------------
//
// Everything that changed goes out in one commit (h9web arpships.js): the players to save, and the ships ARP_H9Ships has marked, whole or not at all, so that an item that went
// from a player into a hold is never in both or in neither. One ordinary commit is on its way at a time. A player who leaves does not wait for it: his last save goes at once,
// with the ships and players of trades that are not answered yet, and lets the character go. It is kept here until the database has it.

// ARP_H9Ships: he traded with a ship; 0: ships are marked
public H9Central_Want(id)
{
	if (id >= 1 && id < MAXPL && g_state[id] == ST_LOADED)
		g_want[id] |= W_SAVE | W_PLAN
	soon(0.1)
}

// What he has was changed together with something in this server's own database (a home's container)
public H9Central_Save(id)
{
	if (id >= 1 && id < MAXPL)
		want(id, W_SAVE)
}

// ARP_H9CombatLog: the same with the adventure part of the character
public H9Central_SaveAll(id)
{
	if (id >= 1 && id < MAXPL)
		want(id, W_SAVE | W_ADV)
}

want(id, what)
{
	if (g_state[id] == ST_LOADED)
		g_want[id] |= what
	soon(0.1)
}

soon(Float:seconds)
{
	if (!task_exists(TASK_COMMIT))
		set_task(seconds, "Commit", TASK_COMMIT)
}

// Something waits to be sent
bool:pending()
{
	new Float:now = get_gametime()
	for (new id = 1; id < MAXPL; id++)
		if (g_state[id] == ST_LOADED && g_want[id] && g_skip[id] <= now)
			return true
	return lost_waiting() || ships_next(-1) >= 0
}

// ARP_H9Travel, before the map changes. 1: the database has everything, or keeps nobody here
public H9Central_Written()
	return !central_set() || (!g_busy && !pending())

public Commit()
{
	new Float:now = get_gametime()
	if (g_busy && now - g_busyAt >= 20.0)
		g_busy = 0
	if (!central_set() || !h9p_ready())
	{
		if (pending())
			set_task(5.0, "Commit", TASK_COMMIT)
	}
	else if (g_busy || now < g_notBefore)
		set_task(g_busy ? 1.0 : g_notBefore - now + 0.1, "Commit", TASK_COMMIT)
	else if (pending())
	{
		commit(0, false)
		if (pending())
			soon(1.0)
	}
}

// leaver: the last save of this character here, and the lease ended with it: he is gone, or takes another of his
commit(leaver, bool:gone)
{
	new adv = leaver, Float:now = get_gametime()
	if (!adv && !g_ending)
		for (new p = 1; p < MAXPL && !adv; p++)
			if (g_state[p] == ST_LOADED && (g_want[p] & W_ADV) && g_skip[p] <= now)
				adv = p
	new bool:whole = adv && !g_ending ? adv_read(adv) : false
	// adv_read runs what waits in the server's command buffer, a kick of this player too: his last save is sent then
	if (adv && g_state[adv] != ST_LOADED)
	{
		if (leaver)
			return
		adv = 0
	}
	if (adv)
		g_want[adv] &= ~W_ADV

	new number = ++g_commit, n = 0, ns = 0, from, piece[4001]
	body_begin()
	app_raw(",^"seq^":")
	app_seq()
	app_raw(",^"saves^":[")
	from = g_len
	if (leaver)
	{
		g_leaving = g_ending ? 0 : gone ? 1 : 2
		new bool:put = put_save(leaver, whole, true, number, n, MAX_BODY - 400) || put_save(leaver, false, true, number, n, MAX_BODY - 400)
		g_leaving = 0
		if (!put)
		{
			log_amx("[arp_h9_central] %s's last save is too long to be sent", g_cid[leaver])
			if (!gone)
			{
				g_next[leaver] = 0
				return
			}
		}
		else if (gone)
			lost_add(leaver, number, from)
	}
	lost_put(number, n)

	// whoever traded with a ship goes with the ships, and whoever else has changed, who may have had it from him
	new bool:ships = ships_next(-1) >= 0, room = 0, limit
	for (new p = 1; p < MAXPL; p++)
		if (p != leaver && g_state[p] == ST_LOADED && ((g_want[p] & W_PLAN) || (g_sent[p] && g_plan[p])))
		{
			put_save(p, whole && p == adv, false, number, n, MAX_BODY - 400)
			ships = true
		}
	if (ships)
		for (new i = ships_next(-1), k = 0; i >= 0 && k < MAX_SHIPS; i = ships_next(i), k++)
			room += ships_num("H9Ships_Json", i) + 1
	limit = max(g_len, MAX_BODY - 400 - room)
	new most = g_solo > 0 && !leaver ? n + 1 : MAX_SAVES
	if (!leaver && adv && g_sent[adv] != number && !put_save(adv, whole, false, number, n, limit))
		g_want[adv] |= W_SAVE | W_ADV
	for (new p = 1; p < MAXPL && n < most; p++)
		if (p != leaver && g_state[p] == ST_LOADED && g_sent[p] != number && g_skip[p] <= now
		&& (((g_want[p] & W_SAVE) && (!leaver || g_ending)) || (ships && ships_num("H9Ships_Changed", p) > 0)))
			put_save(p, false, false, number, n, limit)
	if (g_solo > 0 && !leaver)
		g_solo--

	app_raw("],^"ships^":[")
	for (new i = ships_next(-1); i >= 0 && ns < MAX_SHIPS; i = ships_next(i))
	{
		new len = ships_num("H9Ships_Json", i)
		if (len <= 0 || g_len + len + 8 >= MAX_BODY)
			continue   // it stays marked, for the next one
		if (ns++)
			app_raw(",")
		for (new at = 0; at < len; at += 4000)
		{
			piece[0] = 0
			if (ships_begin("H9Ships_Piece"))
			{
				callfunc_push_int(at)
				callfunc_push_array(piece, sizeof(piece), true)
				callfunc_push_int(4000)
				callfunc_end()
			}
			app_raw(piece)
		}
		if (ships_begin("H9Ships_Taken"))
		{
			callfunc_push_int(i)
			callfunc_push_int(number)
			callfunc_end()
		}
	}
	app_raw("]}")

	if (leaver)
	{
		if (gone)
		{
			if (!host_quitting(leaver))
				last_write(leaver)
			unload(leaver)
			g_state[leaver] = ST_NONE
		}
		else
		{
			g_state[leaver] = ST_LEAVE
			if (!g_dead[leaver])   // the dead go nowhere, and a key ends the death's view as for any death
				hold(leaver, true)
			ships_gone(leaver)
		}
	}
	if (!n && !ns)
		return
	if (!leaver)
	{
		g_busy = number
		g_busyAt = now
	}
	dbg("commit %d: %d saves, %d ships, %d characters", number, n, ns, g_len)
	if (!post_call(0, CALL_COMMIT, "/arp/commit", number, n, ns))
	{
		if (g_busy == number)
			g_busy = 0
		commit_failed(number, 0, "", 0, n, ns)
	}
}

// A player's save into the commit. False: it does not fit any more, and he stays marked.
bool:put_save(id, bool:adventure, bool:release, number, &n, limit)
{
	if (n >= MAX_SAVES || (!release && !is_user_connected(id)))
		return false
	new mark = g_len
	if (n)
		app_raw(",")
	app_raw("{^"id^":")
	app_str(g_cid[id])
	app_raw(",^"slot^":")
	app_num(g_slot[id])
	app_raw(",")
	if (release)
	{
		app_raw("^"release^":true,")
		// how he left: the character screen is the clean way; a map's end says nothing
		new how = g_leaving == 2 ? EXIT_CLEAN : g_leaving == 1 ? g_exit[id] : EXIT_UNSAID
		if (how != EXIT_UNSAID)
			app_raw(how == EXIT_CLEAN ? "^"clean^":true," : "^"clean^":false,")
	}
	else if (id == 1 && !is_dedicated_server())
	{
		g_hostHeld = !(sent_off(id) || aboard_ship(id))
		app_raw(g_hostHeld ? "^"hold^":true," : "^"hold^":false,")
	}
	if (g_dead[id])
	{
		app_raw("^"dead^":")
		app_str(g_member[id])
		app_raw(",")
	}
	app_raw("^"seen^":")
	app_num(g_opSeen[id])
	app_raw(",")
	if (g_op[id][0])
	{
		app_raw("^"op^":{^"n^":")
		app_num(g_opN[id])
		app_raw(",")
		app_raw(g_op[id])
		app_raw("},")
	}
	app_save_fields(id, adventure)
	app_raw("}")
	if (g_full || g_len > limit)
	{
		body_back(mark)
		return false
	}
	n++
	g_plan[id] = (g_want[id] & W_PLAN) || (g_sent[id] && g_plan[id])
	g_want[id] &= adventure ? 0 : W_ADV
	if (adventure)
		g_advSent[id] = number
	g_sent[id] = number
	ships_num("H9Ships_Clean", id)
	return true
}

// What was written since then is taken out again
body_back(mark)
{
	g_len = mark
	g_body[g_len] = 0
	g_full = false
}

// A number that grows with every commit, over map changes and restarts too
app_seq()
{
	new now = get_systime() + g_seqAhead, text[24]
	if (now > g_seqSec)
	{
		g_seqSec = now
		g_seqNum = 0
	}
	else if (++g_seqNum > 999)
	{
		g_seqSec++
		g_seqNum = 0
	}
	formatex(text, charsmax(text), "%d%03d", g_seqSec, g_seqNum)
	app_raw(text)
}

// The database had a higher number from this server although nothing later was sent: the clock was set back
seq_ahead()
{
	g_seqAhead += 600
	log_amx("[arp_h9_central] this server's commits were numbered too low (was its clock set back?): %d seconds are added", g_seqAhead)
}

// ---- the last saves of those who left, until the database has them

lost_add(id, number, from)
{
	new l[LOST], piece[4001]
	copy(l[L_CID], charsmax(l[L_CID]), g_cid[id])
	l[L_SLOT] = g_slot[id]
	l[L_COMMIT] = number
	l[L_PLAN] = g_plan[id] ? 1 : 0
	new Array:text = ArrayCreate(4001, 1)
	for (new at = from; at < g_len; at += 4000)
	{
		copy(piece, charsmax(piece) , g_body[at])
		ArrayPushString(text, piece)
	}
	l[L_TEXT] = _:text
	ArrayPushArray(g_lost, l)
}

lost_free(i)
{
	new Array:text = Array:ArrayGetCell(g_lost, i, L_TEXT)
	ArrayDestroy(text)
	ArrayDeleteItem(g_lost, i)
}

bool:lost_waiting()
{
	for (new i = ArraySize(g_lost) - 1; i >= 0; i--)
		if (!ArrayGetCell(g_lost, i, L_COMMIT))
			return true
	return false
}

bool:lost_has(const cid[])
{
	new l[LOST]
	for (new i = ArraySize(g_lost) - 1; i >= 0; i--)
	{
		ArrayGetArray(g_lost, i, l)
		if (equal(l[L_CID], cid))
			return true
	}
	return false
}

lost_put(number, &n)
{
	new piece[4001]
	for (new i = 0; i < ArraySize(g_lost) && n < MAX_SAVES; i++)
	{
		if (ArrayGetCell(g_lost, i, L_COMMIT))
			continue
		new Array:text = Array:ArrayGetCell(g_lost, i, L_TEXT), mark = g_len
		if (n)
			app_raw(",")
		for (new k = 0; k < ArraySize(text); k++)
		{
			ArrayGetString(text, k, piece, charsmax(piece))
			app_raw(piece)
		}
		if (g_full || g_len > MAX_BODY - 400)
		{
			body_back(mark)
			continue
		}
		n++
		ArraySetCell(g_lost, i, number, L_COMMIT)
	}
}

// ---- the commit's answer

commit_answer(number, code, const err[], EzJSON:root, n, ns)
{
	if (g_busy == number)
		g_busy = 0
	if (code != 200 || root == EzInvalid_JSON)
	{
		new ship = 0
		if (root != EzInvalid_JSON && ezjson_object_has_value(root, "ship", EzJSONNumber))
			ship = ezjson_object_get_number(root, "ship")
		commit_failed(number, code == 200 ? 0 : code, err, ship, n, ns)
		return
	}

	facs_of(root)
	new EzJSON:list = ezjson_object_get_value(root, "saves"), bool:low = false
	new count = ezjson_array_get_count(list), cid[40], why[48]
	for (new i = 0; i < count; i++)
	{
		new EzJSON:a = ezjson_array_get_value(list, i)
		cid[0] = 0
		why[0] = 0
		ezjson_object_get_string(a, "id", cid, charsmax(cid))
		if (ezjson_object_has_value(a, "error", EzJSONString))
			ezjson_object_get_string(a, "error", why, charsmax(why))
		if (save_answer(number, cid, why, ezjson_object_has_value(a, "skipped"), a))
			low = true
		ezjson_free(a)
	}
	ezjson_free(list)

	list = ezjson_object_get_value(root, "ships")
	count = ezjson_array_get_count(list)
	for (new i = 0; i < count; i++)
	{
		new EzJSON:a = ezjson_array_get_value(list, i)
		if (ships_begin("H9Ships_Wrote"))
		{
			callfunc_push_int(ezjson_object_get_number(a, "id"))
			callfunc_push_int(ezjson_object_get_number(a, "rev"))
			callfunc_push_int(number)
			callfunc_push_int(ezjson_object_has_value(a, "skipped") ? 1 : 0)
			if (callfunc_end() == 1)
				low = true
		}
		ezjson_free(a)
	}
	ezjson_free(list)
	if (low)
		seq_ahead()
	for (new p = 1; p < MAXPL; p++)
		if (g_advSent[p] == number)
			g_advSent[p] = 0
	commit_next()
}

// The next one, once this one is answered
commit_next()
{
	if (!pending())
		return
	remove_task(TASK_COMMIT)
	soon(0.1)
}

// One character of a commit that was written. True: the database had a later commit of this server, and there was none.
bool:save_answer(number, const cid[], const why[], bool:skipped, EzJSON:a)
{
	new l[LOST]
	for (new i = ArraySize(g_lost) - 1; i >= 0; i--)
	{
		ArrayGetArray(g_lost, i, l)
		if (l[L_COMMIT] != number || !equal(l[L_CID], cid))
			continue
		if (!skipped && (!why[0] || equal(why, "not_leased") || equal(why, "conflict") || l[L_TRIES] >= LOST_TRIES))
		{
			if (why[0])
				log_amx("[arp_h9_central] the last save of %s (slot %d) was not taken (%s)", cid, l[L_SLOT], why)
			lost_free(i)
			return false
		}
		ArraySetCell(g_lost, i, 0, L_COMMIT)
		ArraySetCell(g_lost, i, l[L_TRIES] + 1, L_TRIES)
		if (!skipped)
			g_notBefore = get_gametime() + 5.0
		return skipped
	}

	new id = 0
	for (new p = 1; p < MAXPL && !id; p++)
		if ((g_state[p] == ST_LOADED || g_state[p] == ST_LEAVE) && equal(g_cid[p], cid))
			id = p
	if (!id)
		return false

	if (!why[0] && !skipped && ezjson_object_get_number(a, "slot") == g_slot[id] && ezjson_object_get_number(a, "rev") > g_rev[id])
	{
		g_rev[id] = ezjson_object_get_number(a, "rev")
		new EzJSON:list = ezjson_object_get_value(a, "containers")
		new count = ezjson_array_get_count(list)
		for (new i = 0; i < count; i++)
		{
			new EzJSON:k = ezjson_array_get_value(list, i)
			if (ezjson_object_get_number(k, "id") == g_inv[id])
				g_invRev[id] = ezjson_object_get_number(k, "rev")
			else if (ezjson_object_get_number(k, "id") == g_bank[id])
				g_bankRev[id] = ezjson_object_get_number(k, "rev")
			ezjson_free(k)
		}
		ezjson_free(list)
	}
	if (!why[0] && ezjson_object_has_value(a, "op", EzJSONObject))
		op_answer(id, a)
	if (g_sent[id] != number)
		return false

	if (!why[0] && !skipped)
	{
		g_sent[id] = 0
		g_plan[id] = false
		if (g_state[id] == ST_LEAVE && g_dead[id] && ezjson_object_has_value(a, "dead"))
			buried(id)
		else if (g_state[id] == ST_LEAVE)
		{
			// permanent death was switched off just now, or he is a central admin: he goes on
			new slot = g_dead[id] ? g_slot[id] : g_next[id]
			g_dead[id] = false
			unload(id)
			if (slot)
				claim(id, slot)
			else
				left(id)
		}
		return false
	}
	// the answer that said so was lost
	if (g_dead[id] && equal(why, "not_found"))
	{
		buried(id)
		return false
	}
	if (why[0] && overruled(id, why))
		return false

	if (why[0])
	{
		g_skip[id] = get_gametime() + (equal(why, "not_here") || equal(why, "unverified") ? 5.0 : 30.0)
		complain("a save for %s was refused (%s)", cid, why)
	}
	unsent(id, number)
	return skipped
}

// If he was in that commit he is not written: he goes with the next one
unsent(id, number)
{
	if (g_advSent[id] == number)
	{
		g_advSent[id] = 0
		g_want[id] |= W_ADV
	}
	if (g_sent[id] != number)
		return
	g_sent[id] = 0
	g_want[id] |= g_plan[id] ? W_SAVE | W_PLAN : W_SAVE
	g_plan[id] = false
	if (g_state[id] == ST_LEAVE && g_dead[id])
	{
		// he stays held until the database answers
		g_state[id] = ST_LOADED
		remove_task(id)
		set_task(5.0, "Bury", id)
	}
	else if (g_state[id] == ST_LEAVE)
	{
		tell(id, "Your character could not be saved, so it stays in play.")
		stays(id)
	}
}

// Nothing of it was written. ship: the one it was refused for
commit_failed(number, code, const err[], ship, n, ns)
{
	new Float:now = get_gametime(), bool:check = false
	if (ships_begin("H9Ships_Unsent"))
	{
		callfunc_push_int(number)
		callfunc_end()
	}
	if (ship && ships_begin("H9Ships_Refused"))
	{
		callfunc_push_int(ship)
		callfunc_push_str(err, false)
		check = callfunc_end() == 0
	}
	if (check)
		log_amx("[arp_h9_central] a commit was refused because of ship %d (%s): which ships this server has is asked again", ship, err)
	else if (!ship)
		complain("a commit was not taken (%d %s): it is sent again", code, err)

	new only = 0
	for (new p = 1; p < MAXPL; p++)
	{
		if (g_sent[p] == number)
		{
			only = p
			if (check)
				g_again[p] = ship
		}
		unsent(p, number)
	}
	for (new i = ArraySize(g_lost) - 1; i >= 0; i--)
	{
		new l[LOST]
		ArrayGetArray(g_lost, i, l)
		if (l[L_COMMIT] != number)
			continue
		if (l[L_TRIES] >= LOST_TRIES)
		{
			log_amx("[arp_h9_central] the last save of %s (slot %d) could not be sent", l[L_CID], l[L_SLOT])
			lost_free(i)
			continue
		}
		l[L_COMMIT] = 0
		l[L_TRIES]++
		l[L_AGAIN] = check ? ship : 0
		ArraySetArray(g_lost, i, l)
	}

	if (check)
	{
		g_checking = true
		g_notBefore = now + 15.0
		ask_here(false)
	}
	else if (ship)
		g_notBefore = now + 0.5
	else if (equal(err, "limit") && n > 1 && !ns)
	{
		// one of them is more than the database takes: each by itself, so that the others are written
		g_solo = n
		g_notBefore = now + 1.0
	}
	else if (equal(err, "limit") && only && !ns)
	{
		g_skip[only] = now + 60.0
		g_notBefore = now + 1.0
	}
	else
		g_notBefore = now + (code == 0 || code >= 500 ? 5.0 : 30.0)
	commit_next()
}

// A line in the log, at most one a minute
complain(const text[], any:...)
{
	static last
	new line[192]
	if (last && get_systime() - last < 60)
		return
	last = get_systime()
	vformat(line, charsmax(line), text, 2)
	log_amx("[arp_h9_central] %s", line)
}

// This server has no character of his in play any more
// ---- the character's name is his name on the server (arp_h9_central_names) -----------------------------------------------

// his character came into play: its name becomes his, his own is kept for when he leaves it
name_take(id)
{
	if (!get_pcvar_num(p_names) || id < 1 || id >= MAXPL || !is_user_connected(id) || is_user_bot(id) || !g_charName[id][0])
		return
	new now[33]
	get_user_name(id, now, charsmax(now))
	if (containi(now, g_charName[id]) != -1)
		return
	if (!g_realName[id][0])
		copy(g_realName[id], charsmax(g_realName[]), now)
	set_user_info(id, "name", g_charName[id])
}

// his character is put away: his own name again
name_back(id)
{
	if (id < 1 || id >= MAXPL || !g_realName[id][0])
		return
	if (is_user_connected(id) && !is_user_bot(id))
		set_user_info(id, "name", g_realName[id])
	g_realName[id][0] = 0
}

// ARP_TalkArea (callfunc): who is behind the character, for out of character chat: his havoc9.org username, proved here, or without one the name
// he came with. False: none that is known
public H9Central_OocName(id, out[], len)
{
	if (id < 1 || id >= MAXPL)
		return 0
	if (!h9p_account_name(id, out, len) || !out[0])
		copy(out, len, g_realName[id])
	return out[0] ? 1 : 0
}

// a name he sets while his character is in play is kept as his own, for later, and the character's stays. A name the engine made
// from it (another player has it: "(1)<name>") is let be
public client_infochanged(id)
{
	if (id < 1 || id >= MAXPL || !get_pcvar_num(p_names) || g_state[id] != ST_LOADED || !g_charName[id][0] || is_user_bot(id) || !is_user_connected(id))
		return PLUGIN_CONTINUE
	new now[33]
	get_user_info(id, "name", now, charsmax(now))
	if (!now[0] || containi(now, g_charName[id]) != -1)
		return PLUGIN_CONTINUE
	copy(g_realName[id], charsmax(g_realName[]), now)
	set_user_info(id, "name", g_charName[id])
	return PLUGIN_CONTINUE
}

unload(id)
{
	if (!g_keepName)
		name_back(id)
	g_cloned[id] = false
	g_starter[id] = false
	g_want[id] = 0
	g_sent[id] = 0
	g_plan[id] = false
	g_advSent[id] = 0
	g_again[id] = 0
	g_next[id] = 0
	g_skip[id] = 0.0
	if (bench_op(id) && craft_begin("H9Craft_Forget"))
	{
		callfunc_push_int(id)
		callfunc_end()
	}
	if (stall_op(id) && stalls_begin("H9Stall_Forget"))
	{
		callfunc_push_int(id)
		callfunc_end()
	}
	g_op[id][0] = 0
	vault_off(id)
	ships_gone(id)
	if (facs_begin("H9Factions_Gone"))
	{
		callfunc_push_int(id)
		callfunc_end()
	}
	if (tags_begin("H9Tags_Gone"))
	{
		callfunc_push_int(id)
		callfunc_end()
	}
}

// ---- the factions (ARP_H9Factions, the last part of that plugin) -----------------------------------------------------

bool:facs_begin(const func[])
	return callfunc_begin(func, "ARP_H9Factions.amxx") == 1

// What a player does about a faction: op's fields for h9web's arpfactions.js, without the braces. What it costs is taken from him already. 1: it is on its way
public H9Central_Op(id, const json[])
{
	if (id < 1 || id >= MAXPL || g_state[id] != ST_LOADED || g_op[id][0] || !json[0] || strlen(json) > charsmax(g_op[]))
		return 0
	copy(g_op[id], charsmax(g_op[]), json)
	g_opN[id] = max(g_opN[id], g_opSeen[id]) + 1
	want(id, W_SAVE)
	return 1
}

// ARP_Core: id pays somebody who is not in this game, a member "c<character>" (the op "owe"). send 0: whether it can be sent now. The sum is taken from id by the caller.
// 1: yes, or the database keeps nobody here
public H9Central_Owe(id, const member[], amount, send)
{
	if (!central_on())
		return 1
	if (id < 1 || id >= MAXPL || g_state[id] != ST_LOADED || g_op[id][0])
		return 0
	if (!send)
		return 1
	new json[96]
	formatex(json, charsmax(json), "^"do^":^"owe^",^"to^":^"%s^",^"amount^":%d", member, amount)
	return H9Central_Op(id, json)
}

op_answer(id, EzJSON:a)
{
	new EzJSON:op = ezjson_object_get_value(a, "op"), message[160]
	new n = ezjson_object_get_number(op, "n"), delta = ezjson_object_get_number(op, "delta")
	new ok = ezjson_object_get_bool(op, "ok") ? 1 : 0, faction = 0, num = 0
	if (ezjson_object_has_value(op, "faction", EzJSONNumber))
		faction = ezjson_object_get_number(op, "faction")
	if (ezjson_object_has_value(op, "bench", EzJSONNumber))
		num = ezjson_object_get_number(op, "bench")
	if (ezjson_object_has_value(op, "stall", EzJSONNumber))
		num = ezjson_object_get_number(op, "stall")
	if (ezjson_object_has_value(op, "message", EzJSONString))
		ezjson_object_get_string(op, "message", message, charsmax(message))
	ezjson_free(op)
	if (n != g_opN[id] || !g_op[id][0])
		return   // answered before: he was in two commits with it
	new bool:bench = bench_op(id), bool:stall = stall_op(id)
	g_op[id][0] = 0
	g_opSeen[id] = n
	if (stall)
	{
		// a purchase that was refused: its price is in his bank account already
		if (delta)
		{
			ARP_SetUserBank(id, ARP_GetUserBank(id) + delta)
			want(id, W_SAVE)
		}
		if (!stalls_begin("H9Stall_Answer"))
			return
		callfunc_push_int(id)
		callfunc_push_int(ok)
		callfunc_push_int(num)
		callfunc_push_int(delta)
		callfunc_push_str(message, false)
		callfunc_end()
		return
	}
	if (bench)
	{
		if (!craft_begin("H9Craft_Answer"))
			return
		callfunc_push_int(id)
		callfunc_push_int(ok)
		callfunc_push_int(num)
		callfunc_push_str(message, false)
		callfunc_end()
		return
	}
	if (delta)
	{
		ARP_SetUserBank(id, ARP_GetUserBank(id) + delta)
		want(id, W_SAVE)
	}
	if (!facs_begin("H9Factions_Answer"))
		return
	callfunc_push_int(id)
	callfunc_push_int(ok)
	callfunc_push_int(faction)
	callfunc_push_int(delta)
	callfunc_push_str(message, false)
	callfunc_end()
}

// His character is in play
facs_ready(id)
{
	if (!facs_begin("H9Factions_Ready"))
		return
	callfunc_push_int(id)
	callfunc_push_str(g_member[id], false)
	callfunc_end()
}

// ARP_H9Tags: which character he plays now, and that he plays none of these any more. Its squad comes from havoc9.org
tags_ready(id)
{
	if (!tags_begin("H9Tags_Ready"))
		return
	callfunc_push_int(id)
	callfunc_push_str(g_member[id], false)
	callfunc_end()
}

// The factions of an answer, as the database has them now
facs_of(EzJSON:root)
{
	if (!ezjson_object_has_value(root, "factions", EzJSONArray))
		return
	new EzJSON:list = ezjson_object_get_value(root, "factions")
	new count = ezjson_array_get_count(list)
	for (new i = 0; i < count; i++)
	{
		new EzJSON:f = ezjson_array_get_value(list, i)
		fac_push(f)
		ezjson_free(f)
	}
	ezjson_free(list)
}

fac_push(EzJSON:f)
{
	new num = ezjson_object_get_number(f, "id"), name[33], key[24], model[32]
	if (ezjson_object_has_value(f, "gone"))
	{
		if (facs_begin("H9Factions_Dead"))
		{
			callfunc_push_int(num)
			callfunc_end()
		}
		return
	}
	ezjson_object_get_string(f, "name", name, charsmax(name))
	new bool:models = ezjson_object_has_value(f, "model", EzJSONString)
	if (models)
		ezjson_object_get_string(f, "model", model, charsmax(model))
	if (!facs_begin("H9Factions_In"))
		return
	callfunc_push_int(num)
	callfunc_push_int(ezjson_object_get_number(f, "rev"))
	callfunc_push_int(ezjson_object_get_number(f, "bank"))
	callfunc_push_str(name, false)
	callfunc_push_int(ezjson_object_has_value(f, "hidden") ? ezjson_object_get_number(f, "hidden") : 0)
	if (models)
		callfunc_push_str(model, false)
	if (callfunc_end() != 1)
		return
	new EzJSON:list = ezjson_object_get_value(f, "ranks")
	new count = ezjson_array_get_count(list)
	for (new i = 0; i < count; i++)
	{
		new EzJSON:k = ezjson_array_get_value(list, i)
		ezjson_array_get_string(k, 0, name, charsmax(name))
		new rights = ezjson_array_get_number(k, 1), pay = ezjson_array_get_count(k) > 2 ? ezjson_array_get_number(k, 2) : 0
		ezjson_free(k)
		if (!facs_begin("H9Factions_InRank"))
			break
		callfunc_push_str(name, false)
		callfunc_push_int(rights)
		callfunc_push_int(pay)
		callfunc_end()
	}
	ezjson_free(list)
	list = ezjson_object_get_value(f, "members")
	count = ezjson_array_get_count(list)
	for (new i = 0; i < count; i++)
	{
		new EzJSON:k = ezjson_array_get_value(list, i)
		ezjson_array_get_string(k, 0, key, charsmax(key))
		ezjson_array_get_string(k, 1, name, charsmax(name))
		new rank = ezjson_array_get_number(k, 2), hidden = ezjson_array_get_count(k) > 3 ? ezjson_array_get_number(k, 3) : 0
		ezjson_free(k)
		if (!facs_begin("H9Factions_InMember"))
			break
		callfunc_push_str(key, false)
		callfunc_push_str(name, false)
		callfunc_push_int(rank)
		callfunc_push_int(hidden)
		callfunc_end()
	}
	ezjson_free(list)
	if (ezjson_object_has_value(f, "relations", EzJSONArray))
	{
		fac_rel(0, 0, 0)
		list = ezjson_object_get_value(f, "relations")
		count = ezjson_array_get_count(list)
		for (new i = 0; i < count; i++)
		{
			new EzJSON:k = ezjson_array_get_value(list, i)
			fac_rel(ezjson_array_get_number(k, 0), ezjson_array_get_number(k, 1), ezjson_array_get_number(k, 2))
			ezjson_free(k)
		}
		ezjson_free(list)
	}
	if (facs_begin("H9Factions_InEnd"))
		callfunc_end()
}

// What the faction is to another side; with 0: it names them from here on
fac_rel(with, stand, asked)
{
	if (!facs_begin("H9Factions_InRel"))
		return
	callfunc_push_int(with)
	callfunc_push_int(stand)
	callfunc_push_int(asked)
	callfunc_end()
}

// ---- the crafting benches (ARP_H9Craft; h9web arpbenches.js) ---------------------------------------------------------

bool:craft_begin(const func[])
	return callfunc_begin(func, "ARP_H9Craft.amxx") == 1

// What he waits for is about a bench (H9Central_Op of ARP_H9Craft)
bool:bench_op(id)
	return bool:equal(g_op[id], "^"do^":^"bench^"", 12)

// The benches of this map: H9Craft_BenchBegin, H9Craft_BenchAdd for each, H9Craft_BenchEnd. 1: they are asked for
public H9Central_Benches()
{
	if (!central_on())
		return 0
	body_begin()
	app_raw(",^"map^":")
	app_str(g_map)
	app_raw("}")
	return post_call(0, CALL_BENCHES, "/arp/benches") ? 1 : 0
}

// An admin of this server: num 0 puts one up that is nobody's, else that one is turned to yaw, or taken away with yaw -1. 1: it is on its way, and the list comes after it
public H9Central_BenchSet(num, const kind[], x, y, z, yaw)
{
	if (!central_on())
		return 0
	new text[96]
	body_begin()
	app_raw(",^"map^":")
	app_str(g_map)
	app_raw(",^"num^":")
	app_num(num)
	if (!num)
	{
		app_raw(",^"kind^":")
		app_str(kind)
		formatex(text, charsmax(text), ",^"at^":[%d,%d,%d,%d]", x, y, z, yaw)
		app_raw(text)
	}
	else if (yaw >= 0)
	{
		app_raw(",^"yaw^":")
		app_num(yaw)
	}
	app_raw("}")
	return post_call(0, CALL_BENCHSET, "/arp/benches/set", num) ? 1 : 0
}

benches_answer(code, EzJSON:root)
{
	if (code != 200 || root == EzInvalid_JSON || !ezjson_object_has_value(root, "benches", EzJSONArray) || !craft_begin("H9Craft_BenchBegin"))
		return
	callfunc_end()
	new EzJSON:list = ezjson_object_get_value(root, "benches"), v[5], kind[16], member[24], owner[36], name[33]
	new count = ezjson_array_get_count(list)
	for (new i = 0; i < count; i++)
	{
		new EzJSON:b = ezjson_array_get_value(list, i)
		for (new j = 0; j < 5; j++)
			v[j] = ezjson_array_get_number(b, j)
		ezjson_array_get_string(b, 5, kind, charsmax(kind))
		ezjson_array_get_string(b, 6, member, charsmax(member))
		ezjson_array_get_string(b, 7, name, charsmax(name))
		ezjson_free(b)
		owner[0] = 0
		if (member[0])
			formatex(owner, charsmax(owner), "%s%s", KEY, member)
		if (!craft_begin("H9Craft_BenchAdd"))
			break
		for (new j = 0; j < 5; j++)
			callfunc_push_int(v[j])
		callfunc_push_str(kind, false)
		callfunc_push_str(owner, false)
		callfunc_push_str(name, false)
		callfunc_end()
	}
	ezjson_free(list)
	if (craft_begin("H9Craft_BenchEnd"))
		callfunc_end()
}

benchset_answer(code, EzJSON:root, num)
{
	new why[160]
	if (code != 200)
	{
		copy(why, charsmax(why), "no answer")
		if (root != EzInvalid_JSON && ezjson_object_has_value(root, "message", EzJSONString))
			ezjson_object_get_string(root, "message", why, charsmax(why))
		log_amx("[arp_h9_central] bench %d: %s", num, why)
	}
	if (craft_begin("H9Craft_SetAnswer"))
	{
		callfunc_push_int(code == 200 ? 1 : 0)
		callfunc_push_int(num)
		callfunc_push_str(why, false)
		callfunc_end()
	}
	H9Central_Benches()
}

// ---- the market stalls (ARP_H9Stalls; h9web arpstalls.js) -----------------------------------------------------------

bool:stalls_begin(const func[])
	return callfunc_begin(func, "ARP_H9Stalls.amxx") == 1

// What he waits for is about a stall (H9Central_Op of ARP_H9Stalls)
bool:stall_op(id)
	return bool:equal(g_op[id], "^"do^":^"stall^"", 12)

// The stalls of this map, with what is in them: H9Stall_Begin, H9Stall_Add for each and H9Stall_Item for each thing in it, H9Stall_End. 1: they are asked for
public H9Central_Stalls()
{
	if (!central_on())
		return 0
	body_begin()
	app_raw(",^"map^":")
	app_str(g_map)
	app_raw("}")
	return post_call(0, CALL_STALLS, "/arp/stalls") ? 1 : 0
}

// An admin of this server destroys a stall, with what is in it. 1: it is on its way, and the list comes after it
public H9Central_StallSet(num)
{
	if (!central_on() || num < 1)
		return 0
	body_begin()
	app_raw(",^"map^":")
	app_str(g_map)
	app_raw(",^"num^":")
	app_num(num)
	app_raw("}")
	return post_call(0, CALL_STALLSET, "/arp/stalls/set", num) ? 1 : 0
}

stalls_answer(code, EzJSON:root)
{
	if (code != 200 || root == EzInvalid_JSON || !ezjson_object_has_value(root, "stalls", EzJSONArray) || !stalls_begin("H9Stall_Begin"))
		return
	callfunc_end()
	new EzJSON:list = ezjson_object_get_value(root, "stalls"), v[5], member[24], owner[36], name[33], title[33], town[12], item[64]
	new count = ezjson_array_get_count(list)
	for (new i = 0; i < count; i++)
	{
		new EzJSON:s = ezjson_array_get_value(list, i)
		for (new j = 0; j < 5; j++)
			v[j] = ezjson_array_get_number(s, j)
		ezjson_array_get_string(s, 5, member, charsmax(member))
		ezjson_array_get_string(s, 6, name, charsmax(name))
		ezjson_array_get_string(s, 7, title, charsmax(title))
		ezjson_array_get_string(s, 8, town, charsmax(town))
		formatex(owner, charsmax(owner), "%s%s", KEY, member)
		if (!stalls_begin("H9Stall_Add"))
		{
			ezjson_free(s)
			break
		}
		for (new j = 0; j < 5; j++)
			callfunc_push_int(v[j])
		callfunc_push_str(owner, false)
		callfunc_push_str(name, false)
		callfunc_push_str(title, false)
		callfunc_push_str(town, false)
		callfunc_push_int(ezjson_array_get_number(s, 9))
		callfunc_end()
		new EzJSON:things = ezjson_array_get_value(s, 10), many = ezjson_array_get_count(things)
		for (new k = 0; k < many; k++)
		{
			new EzJSON:c = ezjson_array_get_value(things, k)
			ezjson_array_get_string(c, 1, item, charsmax(item))
			if (stalls_begin("H9Stall_Item"))
			{
				callfunc_push_int(v[0])
				callfunc_push_int(ezjson_array_get_number(c, 0))
				callfunc_push_str(item, false)
				callfunc_push_int(ezjson_array_get_number(c, 2))
				callfunc_push_int(ezjson_array_get_number(c, 3))
				callfunc_end()
			}
			ezjson_free(c)
		}
		ezjson_free(things)
		ezjson_free(s)
	}
	ezjson_free(list)
	if (stalls_begin("H9Stall_End"))
		callfunc_end()
}

stallset_answer(code, EzJSON:root, num)
{
	new why[160]
	if (code != 200)
	{
		copy(why, charsmax(why), "no answer")
		if (root != EzInvalid_JSON && ezjson_object_has_value(root, "message", EzJSONString))
			ezjson_object_get_string(root, "message", why, charsmax(why))
		log_amx("[arp_h9_central] stall %d: %s", num, why)
	}
	if (stalls_begin("H9Stall_SetAnswer"))
	{
		callfunc_push_int(code == 200 ? 1 : 0)
		callfunc_push_int(num)
		callfunc_push_str(why, false)
		callfunc_end()
	}
	H9Central_Stalls()
}

// The factions changed on other servers are asked for now and not at the next renew
public H9Central_RenewSoon()
	g_renewNow = true

// All factions there are, for the list of ARP_H9Factions: page after page, then H9Factions_ListEnd. 1: it is asked for
public H9Central_Factions()
	return ask_factions(0)

ask_factions(from)
{
	if (!central_on())
		return 0
	new text[32]
	formatex(text, charsmax(text), ",^"from^":%d}", from)
	body_begin()
	app_raw(text)
	return post_call(0, CALL_FACTIONS, "/arp/factions", from) ? 1 : 0
}

factions_answer(code, EzJSON:root, from)
{
	new bool:good = code == 200 && root != EzInvalid_JSON && ezjson_object_has_value(root, "factions", EzJSONArray), next, name[33], leader[33]
	if (good && !from && facs_begin("H9Factions_ListBegin"))
		callfunc_end()
	if (good)
	{
		new EzJSON:list = ezjson_object_get_value(root, "factions")
		new count = ezjson_array_get_count(list)
		for (new i = 0; i < count; i++)
		{
			new EzJSON:f = ezjson_array_get_value(list, i)
			new num = ezjson_array_get_number(f, 0), members = ezjson_array_get_number(f, 2)
			ezjson_array_get_string(f, 1, name, charsmax(name))
			ezjson_array_get_string(f, 3, leader, charsmax(leader))
			ezjson_free(f)
			if (!facs_begin("H9Factions_ListAdd"))
				break
			callfunc_push_int(num)
			callfunc_push_int(members)
			callfunc_push_str(name, false)
			callfunc_push_str(leader, false)
			callfunc_end()
		}
		ezjson_free(list)
		next = ezjson_object_get_number(root, "next")
		if (next > from)
			good = ask_factions(next) == 1
	}
	if ((!good || next <= from) && facs_begin("H9Factions_ListEnd"))
	{
		callfunc_push_int(good ? ezjson_object_get_number(root, "all") : -1)
		callfunc_end()
	}
}

// ---- the ships (ARP_H9Ships, the last part of that plugin) -----------------------------------------------------------

bool:ships_begin(const func[])
	return runs("ARP_H9Ships.amxx") && callfunc_begin(func, "ARP_H9Ships.amxx") == 1

// A function of one number; -1 without that plugin
ships_num(const func[], n)
{
	if (!ships_begin(func))
		return -1
	callfunc_push_int(n)
	return callfunc_end()
}

ships_do(const func[])
	return ships_begin(func) ? callfunc_end() : 0

ships_next(after)
	return ships_num("H9Ships_Next", after)

ships_gone(id)
	ships_num("H9Ships_Gone", id)

// His character is in play, with its items and money
ships_ready(id)
{
	if (!ships_begin("H9Ships_Ready"))
		return
	callfunc_push_int(id)
	callfunc_push_str(g_member[id], false)
	callfunc_push_str(g_account[id], false)
	callfunc_push_str(g_charName[id], false)
	callfunc_end()
}

// 0: the central database is not used on this map, 1: it is, 2: not known yet
public H9Central_State()
	return !central_set() || g_off ? 0 : h9p_ready() ? 1 : 2

// The ships have waited long enough: the whole map plays on this server's own database
public H9Central_Local()
{
	if (g_off || !central_set() || h9p_ready())
		return
	// still being reached, or central characters in play here: the map stays central and waits (key_look ends the wait)
	if (key_waiting() || in_play() || !local_ok())
	{
		if (!g_localAsked)
		{
			g_localAsked = true
			log_amx("[arp_h9_central] h9_presence is still reaching havoc9.org: the map waits for it (up to %d seconds from its start) before it plays on its local database", CONNECT_WAIT)
		}
		return
	}
	key_give_up()
}

// 1: the central database is in use and answers, 0: not used here, or its link is down now (being reconnected)
public H9Central_Online()
	return central_on() && !g_keyLost && !g_noAuth ? 1 : 0

// ---- the link to havoc9.org ------------------------------------------------------------------------------------------

// h9_presence's link (its H9P_Link): 0 none and none coming, 1 connecting, 2 online, 3 trouble (live, its last report refused or lost).
// A plugin from before H9P_Link: what h9p_ready says
link()
{
	new r = callfunc_begin("H9P_Link", "h9_presence.amxx")
	if (r == 1)
		return callfunc_end()
	return h9p_ready() ? 2 : 0
}

// The map is to be central, and havoc9.org is still being reached: the players wait for it
// (from the map's start, or from when the key was lost in the middle of it)
bool:key_waiting()
	return central_set() && !g_off && !h9p_ready() && link() == 1 && get_systime() - (g_linkBad ? g_linkBad : g_mapAt) < CONNECT_WAIT

key_wait(id)
{
	if (g_keyWait[id])
		return
	g_keyWait[id] = true
	g_state[id] = ST_NONE
	lock_look(id)
	tell(id, "Connecting to HAVOC 9's central database: your characters come as soon as it answers.")
}

// arp_h9_central_local 0: this server never gives anybody a local character in place of a central one. Whoever comes waits, whoever is in play stays
bool:local_ok()
{
	if (get_pcvar_num(p_local))
		return true
	if (!g_localSaid)
	{
		g_localSaid = true
		log_amx("[arp_h9_central] the central database cannot be used now: the map waits for it (arp_h9_central_local 0), nobody gets a local character")
	}
	return false
}

// havoc9.org could not be reached: the map plays on this server's own database, and everybody who waited is told it is not his central character
key_give_up()
{
	if (g_off || !central_set() || !local_ok())
		return
	g_off = true
	g_noKey = true
	log_amx("[arp_h9_central] h9_presence did not reach havoc9.org (link %d, %d seconds since the map's start): ARP plays on its local database for this map", link(), get_systime() - g_mapAt)
	copy(g_whyNot, charsmax(g_whyNot), "HAVOC 9's central database could not be reached: this game plays its own characters until the next map.")
	for (new p = 1; p < MAXPL; p++)
	{
		if (!g_keyWait[p])
			continue
		g_keyWait[p] = false
		if (!is_user_connected(p))
			continue
		client_print(p, print_chat, "[HAVOC 9] The central database could not be reached: you play this server's own (local) character, not your central one.")
		client_print(p, print_chat, "[HAVOC 9] Your central character is untouched. It comes back at the next map once the connection is there.")
		lock_look(p)
		hold(p, false)
		if (cvar_exists("msscript_central"))
			server_cmd("msscript_central_end %d", p)
		char_local(p)
	}
	for (new p = 1; p < MAXPL; p++)   // and who is not loaded yet
		if (g_locked[p])
			lock_look(p)
	ms_tell_mode()
}

// Every 2 seconds: who waits gets his characters once the key is here; those in play are told when the link goes down and comes back
key_look()
{
	if (!central_set() || g_off)
		return
	new now = get_systime(), bool:ready = h9p_ready() != 0
	if (ready)
	{
		g_noLink = 0
		for (new p = 1; p < MAXPL; p++)
		{
			// who waited, and anybody else Apollo RP has loaded who has no character of the central database: nobody stays outside of it
			if (!g_keyWait[p] && (!g_arpReady[p] || g_state[p] != ST_NONE || is_user_bot(p)))
				continue
			g_keyWait[p] = false
			if (!is_user_connected(p) || g_state[p] != ST_NONE)
				continue
			tell(p, "Connected to HAVOC 9's central database.")
			screen_start(p)
		}
		ms_tell_mode()
	}
	// down: no key, or h9_presence's reports refused or lost and no call of this plugin taken for longer than a renewal's interval
	new bool:bad = !ready || (link() == 3 && now - g_lastOk > 90)
	if (!bad)
	{
		g_linkBad = 0
		if (g_keyLost)
		{
			log_amx("[arp_h9_central] the link to havoc9.org is back after %d seconds: what was kept is sent now", now - g_keyLost)
			g_keyLost = 0
			tell_play("Reconnected to HAVOC 9's central database: your character is saved again.")
			g_notBefore = 0.0
			remove_task(TASK_COMMIT)
			soon(0.1)
		}
		return
	}
	if (!g_linkBad)
		g_linkBad = now
	for (new p = 1; p < MAXPL; p++)   // a spawn lets him loose
		if (g_keyWait[p] && is_user_connected(p))
			lock_look(p)
	if (!g_keyLost && in_play() && now - g_linkBad >= LINK_LOST)
	{
		g_keyLost = now
		log_amx("[arp_h9_central] the link to havoc9.org is down (%s): those in play keep their central characters, which are sent when it is back", ready ? "h9_presence's reports are refused" : "h9_presence has no key")
		tell_play("The connection to HAVOC 9's central database was lost. It is being reconnected.")
		tell_play("Your character stays in play and is saved as soon as the connection is back.")
	}
	// nobody in play, and havoc9.org is not being reached any more, or not in time: this map plays local, and says so
	// (not in the map's first half minute: a listen server's own player has not come in yet, and h9_presence goes live from its file)
	// A server that has no link to come (not enrolled: a game at home) need not keep its players waiting that long
	if (link())
		g_noLink = 0
	else if (!g_noLink)
		g_noLink = now
	if (!ready && !in_play() && !key_waiting() && (now - g_mapAt >= 30 || (g_noLink && now - max(g_noLink, g_mapAt) >= NO_LINK_WAIT)))
		key_give_up()
}

// The map begins: which ships are here
public H9Central_Here()
	ask_here(true)

ask_here(bool:start)
{
	if (g_hereAt && get_systime() - g_hereAt < 20)
		return
	body_begin()
	if (start)
		app_raw(",^"start^":true")
	app_raw("}")
	if (post_call(0, CALL_HERE, "/arp/ships/here"))
		g_hereAt = get_systime()
}

// The list once more, for a ship that should be here or may be gone
public H9Central_Fresh()
	ask_here(false)

here_answer(code, EzJSON:root)
{
	g_hereAt = 0
	if (code != 200)
		return   // ARP_H9Ships asks again at the map's start, Renew later
	ships_do("H9Ships_HereBegin")
	new EzJSON:list, count
	if (ezjson_object_has_value(root, "trips", EzJSONArray))
	{
		list = ezjson_object_get_value(root, "trips")
		count = ezjson_array_get_count(list)
		for (new i = 0; i < count; i++)
		{
			new EzJSON:trip = ezjson_array_get_value(list, i)
			new EzJSON:riders = ezjson_object_get_value(trip, "riders")
			if (ships_begin("H9Ships_Coming"))
			{
				callfunc_push_int(ezjson_object_get_number(trip, "ship"))
				callfunc_push_int(ezjson_array_get_count(riders))
				callfunc_push_int(ezjson_object_get_number(trip, "seconds"))
				callfunc_end()
			}
			ezjson_free(riders)
			ezjson_free(trip)
		}
		ezjson_free(list)
	}
	list = ezjson_object_get_value(root, "ships")
	count = ezjson_array_get_count(list)
	for (new i = 0; i < count; i++)
	{
		new EzJSON:sh = ezjson_array_get_value(list, i)
		ship_push(sh, true)
		ezjson_free(sh)
	}
	ezjson_free(list)
	ships_do("H9Ships_HereDone")
	if (!g_checking)
		return

	// whoever was in a commit with a ship that is another server's now may have what was in it: loaded again as the database has him
	g_checking = false
	g_notBefore = 0.0
	for (new p = 1; p < MAXPL; p++)
	{
		new ship = g_again[p]
		g_again[p] = 0
		if (!ship || g_state[p] != ST_LOADED || ships_num("H9Ships_Has", ship) > 0)
			continue
		log_amx("[arp_h9_central] ship %d is not this server's any more: %s is loaded again", ship, g_cid[p])
		tell(p, "A ship used here is on another server now: your character is loaded again as it was last saved.")
		hold(p, true)
		unload(p)
		claim(p, g_slot[p])
	}
	for (new i = ArraySize(g_lost) - 1; i >= 0; i--)
	{
		new l[LOST]
		ArrayGetArray(g_lost, i, l)
		if (l[L_AGAIN] && l[L_PLAN] && ships_num("H9Ships_Has", l[L_AGAIN]) <= 0)
		{
			log_amx("[arp_h9_central] the last save of %s (slot %d) is left out: ship %d, which it traded with, is not this server's any more", l[L_CID], l[L_SLOT], l[L_AGAIN])
			lost_free(i)
		}
		else if (l[L_AGAIN])
			ArraySetCell(g_lost, i, 0, L_AGAIN)
	}
	commit_next()
}

// A ship as the database wrote it, to ARP_H9Ships. ours: this server has it
ship_push(EzJSON:sh, bool:ours)
{
	new n[14], kind[33], name[33], owner[24], ownerName[33], map[33], there[48], server[48], at[48]
	n[0] = ezjson_object_get_number(sh, "id")
	n[1] = ezjson_object_get_number(sh, "rev")
	n[2] = ezjson_object_get_number(sh, "deed")
	n[3] = ezjson_object_get_number(sh, "state")
	n[4] = ezjson_object_get_number(sh, "bay")
	n[5] = ezjson_object_get_number(sh, "fuel")
	n[6] = ezjson_object_get_number(sh, "due")
	n[7] = ezjson_object_get_number(sh, "price")
	n[8] = ezjson_object_get_number(sh, "empty")
	n[12] = ezjson_object_has_value(sh, "claim", EzJSONNumber) ? ezjson_object_get_number(sh, "claim") : -1
	n[13] = ezjson_object_has_value(sh, "law", EzJSONNumber) ? ezjson_object_get_number(sh, "law") : 0
	n[11] = ezjson_object_has_value(sh, "kept") && ezjson_object_get_bool(sh, "kept") ? 1 : 0
	ezjson_object_get_string(sh, "kind", kind, charsmax(kind))
	ezjson_object_get_string(sh, "name", name, charsmax(name))
	ezjson_object_get_string(sh, "owner", owner, charsmax(owner))
	ezjson_object_get_string(sh, "ownerName", ownerName, charsmax(ownerName))
	ezjson_object_get_string(sh, "map", map, charsmax(map))
	h9p_server(server, charsmax(server))
	if (ezjson_object_has_value(sh, "server", EzJSONString))
	{
		ezjson_object_get_string(sh, "server", at, charsmax(at))
		if (!equal(at, server))
		{
			n[10] = 1
			ezjson_object_get_string(sh, "serverName", there, charsmax(there))
		}
	}
	if (ezjson_object_has_value(sh, "held", EzJSONObject))
	{
		new EzJSON:held = ezjson_object_get_value(sh, "held")
		ezjson_object_get_string(held, "server", at, charsmax(at))
		if (!equal(at, server))
		{
			n[9] = 1
			ezjson_object_get_string(held, "name", there, charsmax(there))
		}
		ezjson_free(held)
	}
	g_shipGuns[0] = 0
	if (ours)
		ezjson_object_get_string(sh, "guns", g_shipGuns, charsmax(g_shipGuns))

	if (!ships_begin("H9Ships_In"))
		return
	callfunc_push_array(n, sizeof(n), false)
	callfunc_push_str(kind, false)
	callfunc_push_str(name, false)
	callfunc_push_str(owner, false)
	callfunc_push_str(ownerName, false)
	callfunc_push_str(map, false)
	callfunc_push_str(there, false)
	callfunc_push_str(g_shipGuns, false)
	callfunc_push_int(ours ? 1 : 0)
	new bool:more = callfunc_end() == 1
	guests_push(sh, n[0])
	if (!more)
		return
	if (ezjson_object_has_value(sh, "orbit", EzJSONObject))
	{
		new EzJSON:over = ezjson_object_get_value(sh, "orbit")
		ezjson_object_get_string(over, "server", at, charsmax(at))
		ezjson_object_get_string(over, "name", there, charsmax(there))
		ezjson_free(over)
		if (ships_begin("H9Ships_InOrbit"))
		{
			callfunc_push_str(at, false)
			callfunc_push_str(there, false)
			callfunc_push_int(equal(at, server) ? 1 : 0)
			callfunc_end()
		}
	}
	// where a ship in open space waits, or the course it is on (ARP_H9Ships, arp_h9_ships_keep_course)
	if (ours && ezjson_object_has_value(sh, "way", EzJSONObject))
	{
		new EzJSON:way = ezjson_object_get_value(sh, "way"), to[33], wayName[41]
		ezjson_object_get_string(way, "to", to, charsmax(to))
		ezjson_object_get_string(way, "name", wayName, charsmax(wayName))
		new over = ezjson_object_has_value(way, "over", EzJSONNumber) ? ezjson_object_get_number(way, "over") : 0
		new course = ezjson_object_has_value(way, "course", EzJSONNumber) ? ezjson_object_get_number(way, "course") : 0
		new until = ezjson_object_has_value(way, "until", EzJSONNumber) ? ezjson_object_get_number(way, "until") : 0
		new paid = ezjson_object_has_value(way, "paid", EzJSONBoolean) && ezjson_object_get_bool(way, "paid") ? 1 : 0
		ezjson_free(way)
		if (ships_begin("H9Ships_InWay"))
		{
			callfunc_push_int(over)
			callfunc_push_int(course)
			callfunc_push_int(until)
			callfunc_push_int(paid)
			callfunc_push_str(to, false)
			callfunc_push_str(wayName, false)
			callfunc_end()
		}
	}

	new EzJSON:list = ezjson_object_get_value(sh, "crew"), text[64]
	new count = ezjson_array_get_count(list)
	for (new i = 0; i < count; i++)
	{
		new EzJSON:w = ezjson_array_get_value(list, i)
		ezjson_array_get_string(w, 0, owner, charsmax(owner))
		ezjson_array_get_string(w, 1, name, charsmax(name))
		if (ships_begin("H9Ships_InCrew"))
		{
			callfunc_push_str(owner, false)
			callfunc_push_str(name, false)
			callfunc_push_int(ezjson_array_get_number(w, 2))
			callfunc_end()
		}
		ezjson_free(w)
	}
	ezjson_free(list)
	if (ours)
	{
		list = ezjson_object_get_value(sh, "cargo")
		count = ezjson_array_get_count(list)
		for (new i = 0; i < count; i++)
		{
			new EzJSON:k = ezjson_array_get_value(list, i)
			ezjson_array_get_string(k, 2, text, charsmax(text))
			if (ships_begin("H9Ships_InCargo"))
			{
				callfunc_push_int(ezjson_array_get_number(k, 0))
				callfunc_push_int(ezjson_array_get_number(k, 1))
				callfunc_push_str(text, false)
				callfunc_push_int(ezjson_array_get_number(k, 3))
				callfunc_end()
			}
			ezjson_free(k)
		}
		ezjson_free(list)
		// the crafting benches aboard (ARP_H9Craft): [[slot, kind, owner, name, x, y, z, yaw]]; a site without them sends none
		if (ezjson_object_has_value(sh, "benches", EzJSONArray))
		{
			new kind[16]
			list = ezjson_object_get_value(sh, "benches")
			count = ezjson_array_get_count(list)
			for (new i = 0; i < count; i++)
			{
				new EzJSON:b = ezjson_array_get_value(list, i)
				ezjson_array_get_string(b, 1, kind, charsmax(kind))
				ezjson_array_get_string(b, 2, owner, charsmax(owner))
				ezjson_array_get_string(b, 3, name, charsmax(name))
				if (ships_begin("H9Ships_InBench"))
				{
					callfunc_push_int(ezjson_array_get_number(b, 0))
					callfunc_push_str(kind, false)
					callfunc_push_str(owner, false)
					callfunc_push_str(name, false)
					for (new v = 4; v < 8; v++)
						callfunc_push_int(ezjson_array_get_number(b, v))
					callfunc_end()
				}
				ezjson_free(b)
			}
			ezjson_free(list)
		}
	}
	ships_do("H9Ships_InEnd")
}

// Who has a pass to come aboard
guests_push(EzJSON:sh, ship)
{
	if (!ezjson_object_has_value(sh, "guests", EzJSONArray))
		return
	new EzJSON:list = ezjson_object_get_value(sh, "guests")
	guests_list(list, ship)
	ezjson_free(list)
}

// The passes of one ship, all of them: the ones this server knew and that are not among them are gone
guests_list(EzJSON:list, ship)
{
	ships_num("H9Ships_Guests", ship)
	new member[24], name[33]
	new count = ezjson_array_get_count(list)
	for (new i = 0; i < count; i++)
	{
		new EzJSON:g = ezjson_array_get_value(list, i)
		ezjson_array_get_string(g, 0, member, charsmax(member))
		ezjson_array_get_string(g, 1, name, charsmax(name))
		if (ships_begin("H9Ships_InGuest"))
		{
			callfunc_push_int(ship)
			callfunc_push_str(member, false)
			callfunc_push_str(name, false)
			callfunc_push_int(ezjson_array_get_number(g, 2))
			callfunc_end()
		}
		ezjson_free(g)
	}
}

// With the renew: every pass of each ship this server has, [[ship, [[member, name, seconds]]]]. A pass taken back on another server, or all
// of them, is gone here too (h9web arpspace.js, passes)
passes_answer(EzJSON:root)
{
	if (!ezjson_object_has_value(root, "passes", EzJSONArray))
		return
	new EzJSON:all = ezjson_object_get_value(root, "passes")
	new count = ezjson_array_get_count(all)
	for (new i = 0; i < count; i++)
	{
		new EzJSON:p = ezjson_array_get_value(all, i)
		if (ezjson_array_get_count(p) == 2)
		{
			new EzJSON:list = ezjson_array_get_value(p, 1)
			if (ezjson_is_array(list))
				guests_list(list, ezjson_array_get_number(p, 0))
			if (list != EzInvalid_JSON)
				ezjson_free(list)
		}
		ezjson_free(p)
	}
	ezjson_free(all)
}

// The ships in an answer that concern a player
ships_of(EzJSON:root)
{
	if (!ezjson_object_has_value(root, "ships", EzJSONArray))
		return
	new EzJSON:list = ezjson_object_get_value(root, "ships")
	new count = ezjson_array_get_count(list)
	for (new i = 0; i < count; i++)
	{
		new EzJSON:sh = ezjson_array_get_value(list, i)
		ship_push(sh, false)
		ezjson_free(sh)
	}
	ezjson_free(list)
}

public H9Central_Numbers()
{
	body_begin()
	app_raw("}")
	post_call(0, CALL_NUMBERS, "/arp/ships/numbers")
}

numbers_answer(EzJSON:root)
{
	new ships[16], deeds[16], nships, ndeeds
	new EzJSON:list = ezjson_object_get_value(root, "ships")
	nships = min(16, ezjson_array_get_count(list))
	for (new i = 0; i < nships; i++)
		ships[i] = ezjson_array_get_number(list, i)
	ezjson_free(list)
	list = ezjson_object_get_value(root, "deeds")
	ndeeds = min(16, ezjson_array_get_count(list))
	for (new i = 0; i < ndeeds; i++)
		deeds[i] = ezjson_array_get_number(list, i)
	ezjson_free(list)
	if (!ships_begin("H9Ships_Numbers"))
		return
	callfunc_push_array(ships, sizeof(ships), false)
	callfunc_push_int(nships)
	callfunc_push_array(deeds, sizeof(deeds), false)
	callfunc_push_int(ndeeds)
	callfunc_end()
}

// The beginning of a call about the ships of a player in play
bool:ship_call(id)
{
	if (id < 1 || id >= MAXPL || g_state[id] != ST_LOADED || !is_user_connected(id))
		return false
	body_begin()
	app_id(id)
	app_raw(",^"slot^":")
	app_num(g_slot[id])
	return true
}

// He opens the papers of a ship this server does not have. fee: he pays to have it called back from where it is docked.
public H9Central_Claim(id, ship, fee)
{
	if (!ship_call(id))
		return
	app_raw(",^"ship^":")
	app_num(ship)
	app_raw(",^"ask^":")
	if (fee)
		app_raw("true}")
	else
		app_raw("^"stashed^"}")
	if (!post_call(id, CALL_SHIP, "/arp/ships/claim", ship))
		ship_claimed(id, ship, 0)
}

ship_claimed(id, ship, code)
{
	if (!id || !ships_begin("H9Ships_Claimed"))
		return
	callfunc_push_int(id)
	callfunc_push_int(ship)
	callfunc_push_int(code)
	callfunc_end()
}

public H9Central_Ships(id)
{
	if (!ship_call(id))
		return
	app_raw("}")
	post_call(id, CALL_SHIPS, "/arp/ships/list")
}

// what: the ship menu's own word for what the account is wanted for, handed back with the answer
public H9Central_Find(id, what, ship, const text[])
{
	if (!ship_call(id))
		return
	app_raw(",^"text^":")
	app_str(text)
	app_raw("}")
	if (!post_call(id, CALL_FIND, "/arp/ships/find", what, ship))
		found(id, what, ship, 0, "", "")
}

found(id, what, ship, code, const member[], const name[])
{
	if (!id || !ships_begin("H9Ships_Found"))
		return
	callfunc_push_int(id)
	callfunc_push_int(what)
	callfunc_push_int(ship)
	callfunc_push_int(code)
	callfunc_push_str(member, false)
	callfunc_push_str(name, false)
	callfunc_end()
}

// ---- flights to other servers. The text is ARP_H9Ships's: the rest of the call

// This map as a port
public H9Central_Port(const json[])
{
	body_begin()
	app_raw(json)
	app_raw("}")
	if (!post_call(0, CALL_PORT, "/arp/ships/port"))
		ships_do("H9Ships_PortLost")
}

// Where a ship can go from here
public H9Central_Ports(id, ship, const json[])
{
	if (ship_call(id))
	{
		app_raw(json)
		app_raw("}")
		if (post_call(id, CALL_PORTS, "/arp/ships/ports", ship))
			return
	}
	ports_end(id, ship, 0)
}

// The roleplay servers he may go to from here (the servers havoc9.org lists as open ports): the gate's "Return" asks for them (ARP_H9Gate). H9Gate_ServersEnd(id, code) when it has answered.
public H9Central_Servers(id)
{
	if (ship_call(id))
	{
		app_raw("}")
		if (post_call(id, CALL_SERVERS, "/arp/servers"))
			return
	}
	servers_end(id, 0)
}

bool:gate_begin(const func[])
	return runs("ARP_H9Gate.amxx") && callfunc_begin(func, "ARP_H9Gate.amxx") == 1

// The adventure servers that are open now, for Join random: havoc9.org lists those that it authenticates, on an adventure map that
// is not a test map, with room for `room` players; dedicated servers first. `who` is the plugin that asks and hears the answer:
// 0 ARP_H9Gate, 1 ARP_H9Ships. It hears H9Adv_Begin(id), H9Adv_Add(id, address, name, map, n[humans, max, own, web]) for each, and
// H9Adv_End(id, code): 200 the list is complete (it may be empty), -1 no character of his is in play, anything else havoc9.org did not answer.
public H9Central_Adventures(id, room, who)
{
	if (ship_call(id))
	{
		app_raw(",^"room^":")
		app_num(clamp(room, 1, 64))
		app_raw("}")
		if (post_call(id, CALL_ADVENTURES, "/arp/adventures", who))
			return
		adv_end(id, who, 0)
		return
	}
	adv_end(id, who, central_on() ? -1 : 0)
}

// Squads (arpsquads.js), for ARP_H9Tags. what: 0 the squad of the character in play, 1 it joins the squad of member (its leader),
// 2 it leaves, 3 the leader sends member away, 4 the leader hands the lead to member. The answer goes to ARP_H9Tags:
// H9Tags_SquadBegin(id, what, code, err[], leader[]), H9Tags_SquadMember(id, member[], name[], where[]) for each member in the order
// they joined, and H9Tags_SquadEnd(id, what, code). code 200: the squad as it is now (leader "" when he is in none); 0: no answer.
public H9Central_Squad(id, what, const member[])
{
	new const paths[][] = { "/arp/squad", "/arp/squad/join", "/arp/squad/leave", "/arp/squad/kick", "/arp/squad/lead" }
	if (what < 0 || what > 4 || !ship_call(id))
	{
		squad_end(id, what, 0)
		return
	}
	if (what == 1)
	{
		app_raw(",^"leader^":")
		app_str(member)
	}
	else if (what >= 3)
	{
		app_raw(",^"member^":")
		app_str(member)
	}
	app_raw("}")
	if (!post_call(id, CALL_SQUAD, paths[what], what))
		squad_end(id, what, 0)
}

bool:tags_begin(const func[])
	return runs("ARP_H9Tags.amxx") && callfunc_begin(func, "ARP_H9Tags.amxx") == 1

squad_end(id, what, code)
{
	if (!id || !tags_begin("H9Tags_SquadEnd"))
		return
	callfunc_push_int(id)
	callfunc_push_int(what)
	callfunc_push_int(code)
	callfunc_end()
}

squad_answer(id, what, code, const err[], EzJSON:root)
{
	new leader[24], member[24], name[33], where[48]
	new bool:has = code == 200 && root != EzInvalid_JSON && ezjson_object_has_value(root, "squad", EzJSONObject)
	new EzJSON:sq = has ? ezjson_object_get_value(root, "squad") : EzInvalid_JSON
	if (has)
		ezjson_object_get_string(sq, "leader", leader, charsmax(leader))
	if (tags_begin("H9Tags_SquadBegin"))
	{
		callfunc_push_int(id)
		callfunc_push_int(what)
		callfunc_push_int(code)
		callfunc_push_str(err, false)
		callfunc_push_str(leader, false)
		callfunc_end()
	}
	if (has)
	{
		new EzJSON:list = ezjson_object_get_value(sq, "members")
		new count = ezjson_array_get_count(list)
		for (new i = 0; i < count; i++)
		{
			new EzJSON:m = ezjson_array_get_value(list, i)
			ezjson_array_get_string(m, 0, member, charsmax(member))
			ezjson_array_get_string(m, 1, name, charsmax(name))
			ezjson_array_get_string(m, 2, where, charsmax(where))
			ezjson_free(m)
			if (!tags_begin("H9Tags_SquadMember"))
				continue
			callfunc_push_int(id)
			callfunc_push_str(member, false)
			callfunc_push_str(name, false)
			callfunc_push_str(where, false)
			callfunc_end()
		}
		ezjson_free(list)
		ezjson_free(sq)
	}
	squad_end(id, what, code)
}

bool:adv_begin(who, const func[])
{
	new const file[] = "ARP_H9Gate.amxx", ships[] = "ARP_H9Ships.amxx"
	return who == 1 ? (runs(ships) && callfunc_begin(func, ships) == 1) : (runs(file) && callfunc_begin(func, file) == 1)
}

adv_end(id, who, code)
{
	if (!id || !adv_begin(who, "H9Adv_End"))
		return
	callfunc_push_int(id)
	callfunc_push_int(code)
	callfunc_end()
}

adv_answer(id, who, EzJSON:root)
{
	new address[32], name[48], map[33], n[4]
	if (adv_begin(who, "H9Adv_Begin"))
	{
		callfunc_push_int(id)
		callfunc_end()
	}
	new EzJSON:list = ezjson_object_get_value(root, "servers")
	new count = ezjson_array_get_count(list)
	for (new i = 0; i < count; i++)
	{
		new EzJSON:p = ezjson_array_get_value(list, i)
		ezjson_object_get_string(p, "server", address, charsmax(address))
		ezjson_object_get_string(p, "name", name, charsmax(name))
		ezjson_object_get_string(p, "map", map, charsmax(map))
		n[0] = ezjson_object_get_number(p, "humans")
		n[1] = ezjson_object_get_number(p, "max")
		n[2] = ezjson_object_get_number(p, "own")
		n[3] = ezjson_object_get_number(p, "web")
		ezjson_free(p)
		if (!adv_begin(who, "H9Adv_Add"))
			continue
		callfunc_push_int(id)
		callfunc_push_str(address, false)
		callfunc_push_str(name, false)
		callfunc_push_str(map, false)
		callfunc_push_array(n, sizeof(n), false)
		callfunc_end()
	}
	ezjson_free(list)
}

servers_end(id, code)
{
	if (!id || !gate_begin("H9Gate_ServersEnd"))
		return
	callfunc_push_int(id)
	callfunc_push_int(code)
	callfunc_end()
}

servers_answer(id, EzJSON:root)
{
	new address[32], name[48], map[33], n[3]
	if (gate_begin("H9Gate_ServersBegin"))
	{
		callfunc_push_int(id)
		callfunc_end()
	}
	new EzJSON:list = ezjson_object_get_value(root, "servers")
	new count = ezjson_array_get_count(list)
	for (new i = 0; i < count; i++)
	{
		new EzJSON:p = ezjson_array_get_value(list, i)
		ezjson_object_get_string(p, "server", address, charsmax(address))
		ezjson_object_get_string(p, "name", name, charsmax(name))
		ezjson_object_get_string(p, "map", map, charsmax(map))
		n[0] = ezjson_object_get_number(p, "humans")
		n[1] = ezjson_object_get_number(p, "max")
		n[2] = ezjson_object_get_number(p, "web")
		ezjson_free(p)
		if (!gate_begin("H9Gate_ServersAdd"))
			continue
		callfunc_push_int(id)
		callfunc_push_str(address, false)
		callfunc_push_str(name, false)
		callfunc_push_str(map, false)
		callfunc_push_array(n, sizeof(n), false)
		callfunc_end()
	}
	ezjson_free(list)
}

ports_end(id, ship, code)
{
	if (!id || !ships_begin("H9Ships_PortsEnd"))
		return
	callfunc_push_int(id)
	callfunc_push_int(ship)
	callfunc_push_int(code)
	callfunc_end()
}

ports_answer(id, EzJSON:root)
{
	new address[32], name[48], map[33], n[3]
	ships_num("H9Ships_PortsBegin", id)
	new EzJSON:list = ezjson_object_get_value(root, "ports")
	new count = ezjson_array_get_count(list)
	for (new i = 0; i < count; i++)
	{
		new EzJSON:p = ezjson_array_get_value(list, i)
		ezjson_object_get_string(p, "server", address, charsmax(address))
		ezjson_object_get_string(p, "name", name, charsmax(name))
		ezjson_object_get_string(p, "map", map, charsmax(map))
		n[0] = ezjson_object_get_number(p, "humans")
		n[1] = ezjson_object_get_number(p, "max")
		n[2] = ezjson_object_get_number(p, "free")
		ezjson_free(p)
		if (!ships_begin("H9Ships_PortsAdd"))
			continue
		callfunc_push_int(id)
		callfunc_push_str(address, false)
		callfunc_push_str(name, false)
		callfunc_push_str(map, false)
		callfunc_push_array(n, sizeof(n), false)
		callfunc_end()
	}
	ezjson_free(list)
}

// A ship leaves for another server with the people aboard
public H9Central_Depart(id, ship, const json[])
{
	if (ship_call(id))
	{
		app_raw(json)
		app_raw("}")
		if (post_call(id, CALL_DEPART, "/arp/ships/depart", ship))
			return
	}
	departed(ship, 0, "")
}

departed(ship, code, const err[])
{
	if (!ships_begin("H9Ships_Departed"))
		return
	callfunc_push_int(ship)
	callfunc_push_int(code)
	callfunc_push_str(err, false)
	callfunc_end()
}

// ---- open space: a ship in the game of a player on his own PC (h9web\modules\presence\arpspace.js)

// He runs this game, and takes that ship into it
public H9Central_Open(id, ship)
{
	if (ship_call(id))
	{
		app_raw(",^"ship^":")
		app_num(ship)
		app_raw("}")
		if (post_call(id, CALL_OPEN, "/arp/space/open", ship))
			return
	}
	opened(id, ship, 0, "")
}

opened(id, ship, code, const err[])
{
	if (!id || !ships_begin("H9Ships_Opened"))
		return
	callfunc_push_int(id)
	callfunc_push_int(ship)
	callfunc_push_int(code)
	callfunc_push_str(err, false)
	callfunc_end()
}

// The relay through which the others reach this game
public H9Central_Relay(id)
{
	if (ship_call(id))
	{
		g_webOpen = web_allowed()
		app_raw(",^"web^":")
		app_num(g_webOpen)
		// the password of a ship's own game (ARP_H9Ships, arp_h9_ships_password): havoc9.org gives it only to those it lets in, and keeps it no longer than the relay
		new pw[64]
		if (cvar_exists("_h9_shippw"))
			get_cvar_string("_h9_shippw", pw, charsmax(pw))
		// else the one the player gave his game himself, so that who follows him in needs not know it. Their games take up to 32 letters and digits
		if (!pw[0])
		{
			get_cvar_string("sv_password", pw, charsmax(pw))
			if (equali(pw, "none"))
				pw[0] = 0
			new bool:fits = strlen(pw) <= 32
			for (new i = 0; pw[i] && fits; i++)
				fits = isalnum(pw[i]) != 0
			if (!fits)
			{
				static bool:said
				if (!said && is_user_connected(id))
					client_print(id, print_chat, "[HAVOC 9] Your game's password has more than 32 characters, or others than letters and digits: your friends cannot come in by themselves.")
				said = true
				pw[0] = 0
			}
		}
		if (pw[0])
		{
			app_raw(",^"password^":")
			app_str(pw)
		}
		app_raw("}")
		if (post_call(id, CALL_RELAY, "/arp/space/relay"))
			return
	}
	relayed(0, "", "", "")
}

// Browser players in a game on a player's own PC, one tagged to its player (h9web arpfollow.js, lib/friendgames.js). h9_p2p_web 0 (h9_p2p.amxx;
// 1 without it) keeps them out, and puts those out who are in: the relay is told again at once
web_allowed()
{
	new minutes
	if (cvar_exists("h9_p2p_web") && !get_cvar_num("h9_p2p_web"))
		return 0
	if (cvar_exists("_h9sv_outs"))
		return 1
	out_why(0, minutes)   // says it once in the log
	return 0
}

// The player of this own game reads who came in from a browser, and once how to keep browser players out. havoc9.org says who is one, not the
// player's own userinfo
web_in(id, EzJSON:root)
{
	if (id < 2 || is_dedicated_server() || ezjson_object_get_number(root, "web") != 1 || !is_user_connected(1))
		return
	client_print(1, print_chat, "[HAVOC 9] %s plays in the browser.", g_charName[id])
	new told[4]
	get_localinfo("h9_p2p_web_told", told, charsmax(told))
	if (told[0])
		return
	set_localinfo("h9_p2p_web_told", "1")
	client_print(1, print_chat, "[HAVOC 9] Browser players in your group can come into your game. To keep them out: h9_p2p_web 0 in the console.")
}

WebSetting()
{
	if (g_webOpen >= 0 && g_webOpen != web_allowed() && !is_dedicated_server())
		H9Central_Relay(1)
}

// Why the player of that user id is out, as the server itself did it (_h9sv_outs, engine-h9-outs.patch) and not by any text: 0 left or lost the
// line, 1 kicked, 2 banned, with the minutes that are left of it (0: for ever). An engine without the list: always 0, said once in the log
out_why(uid, &minutes)
{
	new list[700], told[4]
	minutes = 0
	if (!cvar_exists("_h9sv_outs"))
	{
		get_localinfo("h9_outs_told", told, charsmax(told))
		if (!told[0])
		{
			set_localinfo("h9_outs_told", "1")
			log_amx("[arp_h9_central] This engine does not say who was kicked or banned, so a browser player who is put out could come straight back: this game takes no browser players. Update the engine (xash.dll).")
		}
		return 0
	}
	get_cvar_string("_h9sv_outs", list, charsmax(list))
	new at = 0, id[12], what[4], ends[16]
	while (list[at])
	{
		new end = at
		while (list[end] && list[end] != ';')
			end++
		new entry[40]
		copy(entry, min(charsmax(entry), end - at), list[at])
		parse(entry, id, charsmax(id), what, charsmax(what), ends, charsmax(ends))
		if (str_to_num(id) == uid)
		{
			if (what[0] != 'b')
				return 1
			new until = str_to_num(ends)
			if (until && until <= get_systime())
				return 0 // it is over
			minutes = until ? (until - get_systime() + 59) / 60 : 0
			return 2
		}
		at = list[end] ? end + 1 : end
	}
	return 0
}

// The way a guest came in through the relay, 8 hex digits: the engine makes his address of the flow's number, 127.100.x.y:port (net_h9p2p.c),
// and the relay knows whose flow it is. False: he came another way.
bool:web_flow(const at[], flow[], len)
{
	new n[6], k = 0
	for (new i = 0; at[i]; i++)
	{
		if (at[i] >= '0' && at[i] <= '9')
			n[k] = n[k] * 10 + at[i] - '0'
		else if ((k < 3 && at[i] == '.') || (k == 3 && at[i] == ':'))
			k++
		else
			return false
	}
	if (k != 4 || n[0] != 127 || n[1] != 100 || n[2] > 255 || n[3] > 255 || !n[4] || n[4] > 65535)
		return false
	formatex(flow, len, "%02x%02x%04x", n[2], n[3], n[4])
	return true
}

// Somebody is out of this own game, kicked, banned or gone, however it was done: their way in through the browser ends too, and havoc9.org hears
// which it was. Looked at half a second later: a ban comes after the kick, and a map change lets everybody go as well, which takes this task
// along. Two looks more for a ban that is given after they are gone: the engine takes one for a minute
web_out(id)
{
	if (id < 2 || id >= MAXPL)
		return
	if (g_webOpen > 0 && !is_dedicated_server() && !is_user_bot(id))
	{
		new data[26], flow[9]
		get_user_ip(id, data[2], charsmax(data) - 2, 0)
		if (web_flow(data[2], flow, charsmax(flow)))
		{
			data[0] = g_ownKick[id] ? 0 : get_user_userid(id)
			set_task(0.5, "WebGone", 0, data, sizeof(data))
		}
	}
	g_ownKick[id] = false
}

public WebGone(const data[])
{
	new at[24], flow[9], minutes, why = data[0] ? out_why(data[0], minutes) : 0, look = data[1]
	copy(at, charsmax(at), data[2])
	if (!web_flow(at, flow, charsmax(flow)))
		return
	if (data[0] && why != 2 && look < 2)
	{
		new more[26]
		more[0] = data[0]
		more[1] = look + 1
		copy(more[2], charsmax(more) - 2, at)
		set_task(look ? 47.0 : 14.0, "WebGone", 0, more, sizeof(more))
	}
	if (look && why != 2)
		return
	// only left, and back already on the same way
	new now[24]
	for (new id = 1; id < MAXPL && !why; id++)
	{
		if (!is_user_connected(id) && !is_user_connecting(id))
			continue
		get_user_ip(id, now, charsmax(now), 0)
		if (equal(now, at))
			return
	}
	body_begin()
	new more[64]
	formatex(more, charsmax(more), ",^"flow^":^"%s^",^"why^":^"%s^",^"minutes^":%d}", flow, why == 2 ? "ban" : why ? "kick" : "left", minutes)
	app_raw(more)
	post_call(0, CALL_WEBGONE, "/arp/web/gone")
}

relayed(code, const udp[], const flow[], const key[])
{
	if (!ships_begin("H9Ships_Relay"))
		return
	callfunc_push_int(code)
	callfunc_push_str(udp, false)
	callfunc_push_str(flow, false)
	callfunc_push_str(key, false)
	callfunc_end()
}

// Those tagged to id go with him into his own game (ARP_H9Gate): players, the indices of those held with him, a space between two. havoc9.org
// lets them into his own game through the relay for five minutes (h9web arpfollow.js). The answer goes to ARP_H9Gate: H9Gate_Followed(userid,
// code, followers), with his userid (he may have left by then) and how many havoc9.org took. 1: the call is on its way; 0: it is not, and no
// answer comes
public H9Central_Follow(id, const players[])
{
	new uid = id >= 1 && id < MAXPL && is_user_connected(id) ? get_user_userid(id) : 0
	if (!uid || !central_on() || !ship_call(id))
		return 0
	app_raw(",^"followers^":[")
	new n, p
	for (new i = 0; i < 160; i++)
	{
		new c = players[i]
		if (c >= '0' && c <= '9')
		{
			p = min(p * 10 + c - '0', 999)
			continue
		}
		if (p >= 1 && p < MAXPL && p != id && g_state[p] == ST_LOADED && g_member[p][0] && n < 7)
		{
			if (n++)
				app_raw(",")
			app_str(g_member[p])
		}
		p = 0
		if (!c)
			break
	}
	app_raw("]}")
	return n && post_call(id, CALL_FOLLOW, "/arp/follow", uid) ? 1 : 0
}

followed(uid, code, followers)
{
	if (!uid || !gate_begin("H9Gate_Followed"))
		return
	callfunc_push_int(uid)
	callfunc_push_int(code)
	callfunc_push_int(followers)
	callfunc_end()
}

// The leader's own game: followers are expected for that many seconds (arpfollow.js), and ARP_H9Ships keeps the relay open for them.
// key: "follow" in the claim of his character, "follows" in a renew
follows_of(EzJSON:root, const key[])
{
	if (root == EzInvalid_JSON || !ezjson_object_has_value(root, key, EzJSONNumber))
		return
	new seconds = ezjson_object_get_number(root, key)
	if (seconds > 0 && ships_begin("H9Ships_Followers"))
	{
		callfunc_push_int(seconds)
		callfunc_end()
	}
}

relay_answer(code, EzJSON:root)
{
	new udp[96], flow[16], key[72]
	if (code == 200)
	{
		ezjson_object_get_string(root, "udp", udp, charsmax(udp))
		ezjson_object_get_string(root, "flow", flow, charsmax(flow))
		ezjson_object_get_string(root, "key", key, charsmax(key))
	}
	relayed(code, udp, flow, key)
}

// A pass to come aboard: for a player here, or (who 0) for an account by its name
public H9Central_Invite(id, ship, who, const text[])
{
	if (!who || (who > 0 && who < MAXPL && g_state[who] == ST_LOADED))
		if (ship_call(id))
		{
			app_raw(",^"ship^":")
			app_num(ship)
			app_raw(who ? ",^"guest^":" : ",^"text^":")
			app_str(who ? g_cid[who] : text)
			if (who)
			{
				app_raw(",^"guestAt^":")
				app_num(who)
			}
			app_raw("}")
			if (post_call(id, CALL_INVITE, "/arp/space/invite", ship))
				return
		}
	invited(id, ship, 0, "", "", "", 0)
}

invited(id, ship, code, const err[], const member[], const name[], seconds)
{
	if (!ships_begin("H9Ships_Invited"))
		return
	callfunc_push_int(id)
	callfunc_push_int(ship)
	callfunc_push_int(code)
	callfunc_push_str(err, false)
	callfunc_push_str(member, false)
	callfunc_push_str(name, false)
	callfunc_push_int(seconds)
	callfunc_end()
}

public H9Central_Uninvite(id, ship, const member[])
{
	if (!ship_call(id))
		return
	app_raw(",^"ship^":")
	app_num(ship)
	app_raw(",^"member^":")
	app_str(member)
	app_raw("}")
	post_call(id, CALL_UNINVITE, "/arp/space/uninvite", ship)
}

// Somebody is taken off the crew of a ship that another server has
public H9Central_CrewOff(id, ship, const member[])
{
	if (ship_call(id))
	{
		app_raw(",^"ship^":")
		app_num(ship)
		app_raw(",^"member^":")
		app_str(member)
		app_raw("}")
		if (post_call(id, CALL_CREWOFF, "/arp/ships/crewoff", ship))
			return
	}
	crew_off(id, ship, 0, "", "", 0)
}

crew_off(id, ship, code, const err[], const member[], ended)
{
	if (!id || !ships_begin("H9Ships_CrewOff"))
		return
	callfunc_push_int(id)
	callfunc_push_int(ship)
	callfunc_push_int(code)
	callfunc_push_str(err, false)
	callfunc_push_str(member, false)
	callfunc_push_int(ended)
	callfunc_end()
}

// Who was taken off the crew of a ship of this server's, on another one
off_answer(EzJSON:root)
{
	if (!ezjson_object_has_value(root, "off", EzJSONArray))
		return
	new EzJSON:list = ezjson_object_get_value(root, "off"), member[24]
	new count = ezjson_array_get_count(list)
	for (new i = 0; i < count; i++)
	{
		new EzJSON:o = ezjson_array_get_value(list, i)
		ezjson_object_get_string(o, "member", member, charsmax(member))
		if (ships_begin("H9Ships_Off"))
		{
			callfunc_push_int(ezjson_object_get_number(o, "ship"))
			callfunc_push_str(member, false)
			callfunc_end()
		}
		ezjson_free(o)
	}
	ezjson_free(list)
}

// He goes down to the server the ship is in orbit of
public H9Central_Down(id, ship)
{
	if (ship_call(id))
	{
		app_raw(",^"ship^":")
		app_num(ship)
		app_raw("}")
		if (post_call(id, CALL_DOWN, "/arp/space/down", ship))
			return
	}
	down(id, ship, 0, "", "", "")
}

down(id, ship, code, const err[], const address[], const name[])
{
	if (!id || !ships_begin("H9Ships_Down"))
		return
	callfunc_push_int(id)
	callfunc_push_int(ship)
	callfunc_push_int(code)
	callfunc_push_str(err, false)
	callfunc_push_str(address, false)
	callfunc_push_str(name, false)
	callfunc_end()
}

// People who play here were invited aboard a ship, from another server or by their account's name
invites_answer(EzJSON:root)
{
	if (!ezjson_object_has_value(root, "invites", EzJSONArray))
		return
	new EzJSON:list = ezjson_object_get_value(root, "invites"), member[24], name[33], by[33]
	new count = ezjson_array_get_count(list)
	for (new i = 0; i < count; i++)
	{
		new EzJSON:v = ezjson_array_get_value(list, i)
		ezjson_object_get_string(v, "member", member, charsmax(member))
		ezjson_object_get_string(v, "name", name, charsmax(name))
		ezjson_object_get_string(v, "by", by, charsmax(by))
		for (new p = 1; p < MAXPL; p++)
			if (g_state[p] == ST_LOADED && equal(g_account[p], member) && ships_begin("H9Ships_Invite"))
			{
				callfunc_push_int(p)
				callfunc_push_int(ezjson_object_get_number(v, "ship"))
				callfunc_push_str(name, false)
				callfunc_push_str(by, false)
				callfunc_end()
			}
		ezjson_free(v)
	}
	ezjson_free(list)
}

// A character that came here aboard a ship, and its place there. havoc9.org says so once, also when the character is claimed twice (char_central)
aboard_read(id, EzJSON:root)
{
	if (!ezjson_object_has_value(root, "aboard", EzJSONObject))
		return
	new EzJSON:a = ezjson_object_get_value(root, "aboard")
	g_aboard[id] = ezjson_object_get_number(a, "ship")
	new EzJSON:list = ezjson_object_get_value(a, "place")
	g_place[id][0] = ezjson_array_get_number(list, 0)
	for (new i = 1; i < 6; i++)
		g_place[id][i] = _:ezjson_array_get_real(list, i)
	ezjson_free(list)
	g_course[id] = 0
	if (ezjson_object_has_value(a, "course", EzJSONObject))
	{
		new EzJSON:c = ezjson_object_get_value(a, "course")
		g_course[id] = ezjson_object_get_number(c, "kind")
		ezjson_object_get_string(c, "to", g_courseTo[id], charsmax(g_courseTo[]))
		ezjson_object_get_string(c, "name", g_courseName[id], charsmax(g_courseName[]))
		ezjson_free(c)
	}
	ezjson_free(a)
	copy(g_aboardCid[id], charsmax(g_aboardCid[]), g_cid[id])
}

// The character just loaded came here aboard a ship
aboard_answer(id, EzJSON:root)
{
	aboard_read(id, root)
	new ship = g_aboard[id]
	g_aboard[id] = 0
	if (!ship || !equal(g_aboardCid[id], g_cid[id]) || !ships_begin("H9Ships_Aboard"))
		return
	callfunc_push_int(id)
	callfunc_push_int(ship)
	callfunc_push_array(g_place[id], 6, false)
	callfunc_end()
	// the course it flies on in open space: ARP_H9Ships takes the first
	if (g_course[id] && ships_begin("H9Ships_Course"))
	{
		callfunc_push_int(id)
		callfunc_push_int(ship)
		callfunc_push_int(g_course[id])
		callfunc_push_str(g_courseTo[id], false)
		callfunc_push_str(g_courseName[id], false)
		callfunc_end()
	}
	g_course[id] = 0
}

// The answer to a call about ships. id: 0 when he left meanwhile
ship_answer(id, what, code, const err[], EzJSON:root, a, b)
{
	if (code == 200 && root == EzInvalid_JSON)
		code = 0
	switch (what)
	{
		case CALL_HERE:
			here_answer(code, root)
		case CALL_NUMBERS:
			if (code == 200)
				numbers_answer(root)
		case CALL_SHIPS:
			if (code == 200)
				ships_of(root)
		case CALL_SHIP:
		{
			if (root != EzInvalid_JSON && (code == 200 || code == 409) && ezjson_object_has_value(root, "ship", EzJSONObject))
			{
				new EzJSON:sh = ezjson_object_get_value(root, "ship")
				ship_push(sh, code == 200)
				ezjson_free(sh)
			}
			ship_claimed(id, a, code >= 500 ? 0 : code)
		}
		case CALL_FIND:
		{
			new member[24], name[33]
			if (code == 200)
			{
				ezjson_object_get_string(root, "member", member, charsmax(member))
				ezjson_object_get_string(root, "name", name, charsmax(name))
			}
			found(id, a, b, code, member, name)
		}
		case CALL_PORT:
			if (code != 200)
				ships_do("H9Ships_PortLost")
		case CALL_PORTS:
		{
			if (id && code == 200)
				ports_answer(id, root)
			ports_end(id, a, code)
		}
		case CALL_SERVERS:
		{
			if (id && code == 200)
				servers_answer(id, root)
			servers_end(id, code)
		}
		case CALL_ADVENTURES:
		{
			if (id && code == 200)
				adv_answer(id, a, root)
			adv_end(id, a, code)
		}
		case CALL_SQUAD:
		{
			if (id)
				squad_answer(id, a, code, err, root)
		}
		case CALL_DEPART:
			departed(a, code, err)
		case CALL_OPEN:
			opened(id, a, code, err)
		case CALL_RELAY:
			relay_answer(code, root)
		case CALL_FOLLOW:
			followed(a, code, code == 200 ? ezjson_object_get_number(root, "followers") : 0)
		case CALL_DOWN:
		{
			new address[48], name[48]
			if (code == 200)
			{
				ezjson_object_get_string(root, "server", address, charsmax(address))
				ezjson_object_get_string(root, "name", name, charsmax(name))
			}
			down(id, a, code, err, address, name)
		}
		case CALL_CREWOFF:
		{
			new member[24], ended
			if (code == 200)
			{
				ezjson_object_get_string(root, "member", member, charsmax(member))
				ended = ezjson_object_get_bool(root, "ended")
			}
			crew_off(id, a, code, err, member, ended)
		}
		case CALL_INVITE:
		{
			new member[24], name[33], seconds
			if (code == 200)
			{
				ezjson_object_get_string(root, "member", member, charsmax(member))
				ezjson_object_get_string(root, "name", name, charsmax(name))
				seconds = ezjson_object_get_number(root, "seconds")
			}
			invited(id, a, code, err, member, name, seconds)
		}
	}
}

// What other servers ask this one for
wanted_answer(EzJSON:root)
{
	if (!ezjson_object_has_value(root, "wanted", EzJSONArray))
		return
	new EzJSON:list = ezjson_object_get_value(root, "wanted"), name[48], who[33]
	new count = ezjson_array_get_count(list)
	for (new i = 0; i < count; i++)
	{
		new EzJSON:w = ezjson_array_get_value(list, i)
		name[0] = 0
		ezjson_object_get_string(w, "name", name, charsmax(name))
		who[0] = 0
		if (ezjson_object_has_value(w, "who", EzJSONString))
			ezjson_object_get_string(w, "who", who, charsmax(who))
		if (ships_begin("H9Ships_Wanted"))
		{
			callfunc_push_int(ezjson_object_get_number(w, "ship"))
			callfunc_push_str(name, false)
			callfunc_push_str(who, false)
			callfunc_end()
		}
		ezjson_free(w)
	}
	ezjson_free(list)
}

public Renew()
{
	static last
	if (pending())
		soon(0.1)
	if (g_checking)
		ask_here(false)
	if (!central_on() || get_systime() - last < (g_renewNow ? min(10, g_renewSeconds) : g_renewSeconds))
		return
	new bool:any = ships_do("H9Ships_Held") > 0
	for (new id = 1; id < MAXPL && !any; id++)
		any = g_state[id] == ST_LOADED
	if (!any)
		return
	last = get_systime()
	g_renewNow = false
	static known[4001]
	known[0] = 0
	if (facs_begin("H9Factions_Known"))
	{
		callfunc_push_array(known, sizeof(known), true)
		callfunc_push_int(charsmax(known))
		callfunc_end()
	}
	body_begin()
	if (known[0])
	{
		app_raw(",^"factions^":[")
		app_raw(known)
		app_raw("]")
	}
	app_raw("}")
	post_call(0, CALL_RENEW, "/arp/renew")
}

// What is marked goes out with the map: the next one reads it from the database
public plugin_end()
{
	g_ending = true
	if (central_set() && h9p_ready() && pending())
		commit(0, false)
}

// ---- the end of central on this map ----------------------------------------------------------------------------------

in_play()
{
	new n
	for (new p = 1; p < MAXPL; p++)
		if (g_state[p] == ST_LOADED || g_state[p] == ST_LEAVE)
			n++
	return n
}

tell_play(const text[], any:...)
{
	new line[192]
	vformat(line, charsmax(line), text, 2)
	for (new p = 1; p < MAXPL; p++)
		if (is_user_connected(p) && (g_state[p] == ST_LOADED || g_state[p] == ST_LEAVE))
			client_print(p, print_chat, "[HAVOC 9] %s", line)
}

// havoc9.org answers, and refuses this server: a site that does not answer says nothing about it
refused_again(const err[])
{
	if (g_off)
		return
	new now = get_systime(), grace = max(0, get_pcvar_num(p_grace))
	if (!g_noAuth)
	{
		g_noAuth = now
		if (in_play())
		{
			log_amx("[arp_h9_central] havoc9.org refuses this server (%s): nothing is saved to the central characters. In %d seconds their players get their local ones", err, grace)
			tell_play("havoc9.org does not accept this server right now: your character is not being saved.")
			if (get_pcvar_num(p_local))
				tell_play("If that lasts %d more seconds, you go on with your local character of this server.", grace)
		}
	}
	if (now - g_noAuth >= grace && in_play())
		go_local()
}

// havoc9.org accepts a server from its first report on, some seconds after the first player has come. A refusal counts when the report is in
// (an account is proven by its answer) or has had REPORT_WAIT seconds, and at once when the server is blocked
#define REPORT_WAIT 45
bool:refused_for_good(const err[])
{
	if (equal(err, "blocked"))
		return true
	new waited = g_noAuth ? get_systime() - g_noAuth : 0
	if (waited >= REPORT_WAIT)
		return true
	if (waited < 12)
		return false
	for (new p = 1; p < MAXPL; p++)
		if (is_user_connected(p) && !is_user_bot(p) && h9p_account(p) > 0)
			return true
	return false
}

taken_again()
{
	if (!g_noAuth)
		return
	g_noAuth = 0
	// what was refused is sent now
	g_notBefore = 0.0
	remove_task(TASK_COMMIT)
	soon(0.1)
	if (!g_off && in_play())
	{
		log_amx("[arp_h9_central] havoc9.org accepts this server again")
		tell_play("havoc9.org accepts this server again: your character is saved.")
	}
}

// The map was taken off the central list while it is played (renew says so), or is on it again
map_closes(bool:off)
{
	if (g_off || g_closing || off == (g_closeAt != 0))
		return
	if (!off)
	{
		g_closeAt = 0
		log_amx("[arp_h9_central] %s is on the central list again", g_map)
		tell_play("This map is on the central list again: you keep your central character.")
		return
	}
	new grace = max(0, get_pcvar_num(p_grace))
	g_closeAt = get_systime() + grace
	log_amx("[arp_h9_central] %s was taken off the central list: who is in play is saved for %d seconds more, then everybody plays on this server's local database", g_map, grace)
	tell_play("This map isn't on the central list any more. Your character is saved.")
	tell_play("In %d seconds you go on with your local character of this server.", grace)
}

// The time is up: everybody is saved once more, and once that is written the map goes on locally. A site that does not answer is waited for
map_close_look()
{
	if (!g_closeAt || g_off || get_systime() < g_closeAt)
		return
	if (!g_closing)
	{
		g_closing = true
		for (new p = 1; p < MAXPL; p++)
			want(p, g_ms[p] && g_advKeep[p] ? W_SAVE | W_ADV : W_SAVE)
		return
	}
	for (new p = 1; p < MAXPL; p++)
		if (g_state[p] == ST_LEAVE || (g_state[p] == ST_LOADED && g_sent[p]))
			return
	if (g_busy || pending())
		return
	g_offList = true
	go_local()
}

// Everybody plays on this server's own database for the rest of the map, with the character it has of them
go_local()
{
	if (!g_offList && !local_ok())   // the central list is havoc9.org's own word: a map that is not on it is local whatever the cvar says
		return
	g_off = true
	if (g_offList)
		log_amx("[arp_h9_central] %s isn't on the central list: ARP plays on its local database for this map", g_map)
	else
	{
		log_amx(g_noKey ? "[arp_h9_central] havoc9.org could not be reached: ARP plays on its local database for this map" : "[arp_h9_central] havoc9.org does not authenticate this server now: ARP plays on its local database for this map")
		if (g_whyNot[0])
			log_amx("[arp_h9_central] havoc9.org: %s", g_whyNot)
	}
	for (new p = 1; p < MAXPL; p++)
	{
		if (g_locked[p])
			lock_look(p)
		new bool:waited = g_keyWait[p]
		g_keyWait[p] = false
		if ((g_state[p] == ST_NONE && !waited) || !is_user_connected(p))
			continue
		if (g_state[p] == ST_LOADED || g_state[p] == ST_LEAVE)
		{
			client_print(p, print_chat, "[HAVOC 9] You go on with your local character of this server. Your central one is as it was last saved.")
			unload(p)
			guns_load(p, "")
			wanted_load(p, "")
			enlist_load(p, "")
			rank_load(p, "")
			fled_load(p, "")
			addict_drop(p)
			piece_drop(p)
			greet_drop(p)
			radio_drop(p)
			uniform_load(p, "", "")
			faction_load(p, 0, "")
			model_set(p, "")
		}
		g_state[p] = ST_NONE
		g_adminBits[p] = 0
		hold(p, false)
		remove_task(p)
		if (g_ms[p])
			server_cmd("msscript_central_end %d", p)
		else
			show_menu(p, 0, "^n", 1)
		g_ms[p] = false
		char_local(p)
	}
	ships_do("H9Ships_CentralEnd")
	set_pcvar_num(p_ck, 0)
	arrayset(g_dead, false, MAXPL)
	arrayset(g_buried, false, MAXPL)
	ms_tell_mode()
}

// ---- answers -------------------------------------------------------------------------------------------------------

public Answer(EzHttpRequest:request)
{
	new ud[6]
	ezhttp_get_user_data(request, ud)
	new id = ud[0], what = ud[1], userid = ud[2]
	if (id && (!is_user_connected(id) || get_user_userid(id) != userid))
		id = 0
	new code = ezhttp_get_error_code(request) == EZH_OK ? ezhttp_get_http_code(request) : 0
	new EzJSON:root = code ? ezhttp_parse_json_response(request) : EzInvalid_JSON
	new err[48]
	err[0] = 0
	if (root != EzInvalid_JSON && ezjson_object_has_value(root, "error", EzJSONString))
		ezjson_object_get_string(root, "error", err, charsmax(err))
	dbg("answer %d to call %d for %d: %s", code, what, id, err)
	// When a connection breaks the HTTP library sends the call once more. havoc9.org took the first one, and its answer is lost.
	if (code == 409 && equal(err, "replay"))
		code = 0

	new bool:refused = code == 403 && (equal(err, "not_authenticated") || equal(err, "blocked")), bool:offList = false
	if (refused && ezjson_object_has_value(root, "reason", EzJSONString))
	{
		new reason[8]
		ezjson_object_get_string(root, "reason", reason, charsmax(reason))
		offList = bool:equal(reason, "map")
	}
	// why, for the log and for the host of a local game (go_local, Notices)
	if (refused && !offList && ezjson_object_has_value(root, "message", EzJSONString))
		ezjson_object_get_string(root, "message", g_whyNot, charsmax(g_whyNot))
	if (refused)
		refused_again(err)
	else if (code == 200)
	{
		g_lastOk = get_systime()
		taken_again()
	}

	if (what == CALL_COMMIT)
		commit_answer(ud[3], code, err, root, ud[4], ud[5])
	else if (offList && g_off)
	{
		// local already: the answer of a call that was still on its way
	}
	else if (offList && !in_play())   // the call named the map: there is nothing to wait for
	{
		new why[160]
		ezjson_object_get_string(root, "message", why, charsmax(why))
		log_amx("[arp_h9_central] %s", why)
		g_offList = true
		go_local()
	}
	// at a map's start the server may not be authenticated yet (refused_for_good): the calls are sent again. With characters in play it has the time of arp_h9_central_grace
	else if (refused && what != CALL_RENEW && what != CALL_PORT && (what == CALL_HERE ? ++g_hereTries >= 12 : refused_for_good(err)) && !g_off && !in_play() && local_ok())
		go_local()
	else if (what == CALL_RENEW)
	{
		if (code == 200 && root != EzInvalid_JSON)
		{
			if (ezjson_object_has_value(root, "renewSeconds", EzJSONNumber))
				g_renewSeconds = max(15, ezjson_object_get_number(root, "renewSeconds"))
			ck_of(root)
			admins_of(root)
			bars_of(root, 0)
			off_answer(root)
			wanted_answer(root)
			claims_answer(root)
			invites_answer(root)
			passes_answer(root)
			follows_of(root, "follows")
			facs_of(root)
			map_closes(bool:ezjson_object_has_value(root, "closing"))
			if (ezjson_object_has_value(root, "arrivals", EzJSONArray))
			{
				new EzJSON:list = ezjson_object_get_value(root, "arrivals")
				if (ezjson_array_get_count(list) && ships_do("H9Ships_Books") == 2)
					ask_here(false)
				ezjson_free(list)
			}
		}
	}
	else if (what == CALL_GRAVES)
	{
		if (code == 200 && root != EzInvalid_JSON)
			graves_answer(root)
	}
	else if (what == CALL_FACTIONS)
		factions_answer(code, root, ud[3])
	else if (what == CALL_BENCHES)
		benches_answer(code, root)
	else if (what == CALL_BENCHSET)
		benchset_answer(code, root, ud[3])
	else if (what == CALL_STALLS)
		stalls_answer(code, root)
	else if (what == CALL_STALLSET)
		stallset_answer(code, root, ud[3])
	else if (what >= CALL_HERE)
		ship_answer(id, what, code, err, root, ud[3], ud[4])
	else if (id)
		answer_for(id, what, code, err, root)

	if (root != EzInvalid_JSON)
		ezjson_free(root)
}

// The character that was to be let go stays in play
stays(id)
{
	g_next[id] = 0
	g_state[id] = ST_LOADED
	hold(id, false)
	ships_ready(id)
	facs_ready(id)
}

// The character in play was changed centrally, or is no longer this server's: what the database has now wins
bool:overruled(id, const err[])
{
	if (equal(err, "conflict"))
	{
		// an admin's edit: the server loads it again rather than failing every save until he rejoins
		log_amx("[arp_h9_central] %s's character was changed centrally: loaded again", g_cid[id])
		tell(id, "Your character was updated by HAVOC 9's staff: loaded again.")
		hold(id, true)
		unload(id)
		claim(id, g_slot[id])
		return true
	}
	if (equal(err, "not_leased"))
	{
		// an admin's force release, or another server has it: back to the screen
		log_amx("[arp_h9_central] %s's lease was ended centrally: back to the character screen", g_cid[id])
		tell(id, "Your character was released by HAVOC 9: pick it again.")
		unload(id)
		screen_start(id)
		return true
	}
	return false
}

answer_for(id, what, code, const err[], EzJSON:root)
{
	// the map was taken off the central list, and others are still in play here: nobody else is loaded
	if (code == 403 && equal(err, "map_closed"))
	{
		map_closes(true)
		if (g_state[id] == ST_CLAIM)
			g_state[id] = ST_SCREEN
		if (g_state[id] == ST_SCREEN)
		{
			tell(id, "This map isn't on the central list any more. In %d seconds you can play here with a local character.", max(5, g_closeAt - get_systime()))
			list_in(id, 15.0)
		}
		return
	}
	if (code == 403 && (equal(err, "unverified") || equal(err, "not_here") || equal(err, "not_an_account")))
	{
		if (g_state[id] == ST_CLAIM)
			g_state[id] = ST_SCREEN
		if (g_state[id] != ST_SCREEN)
		{
			log_amx("[arp_h9_central] a call for %s was refused (%s)", g_cid[id], err)
			return
		}
		// his game has proved an account to h9_presence, and this answer is about the id he had a moment ago
		why_tell(id, h9p_account(id) > 0 || equal(err, "not_here") ? WHY_CHECK : WHY_LINK)
		list_in(id, ++g_tries[id] > 20 ? 15.0 : 5.0)
		return
	}
	switch (what)
	{
		case CALL_LIST:
		{
			if (code != 200)
			{
				if (g_state[id] == ST_SCREEN && code == 403 && equal(err, "not_authenticated"))
					list_in(id, 3.0)
				else if (g_state[id] == ST_SCREEN)
				{
					log_amx("[arp_h9_central] the characters of %s were not answered (%d %s), try %d", g_cid[id], code, err, g_fails[id] + 1)
					if (++g_fails[id] >= 2)
						why_tell(id, WHY_BUSY)
					list_in(id, g_fails[id] < 2 ? 5.0 : 15.0)
				}
				return
			}
			if (g_state[id] != ST_SCREEN && g_state[id] != ST_LOADED)
				return
			new account[33], server[48], there[48]
			ezjson_object_get_string(root, "account", account, charsmax(account))
			if (!own_list(id, account))
			{
				own_wait(id)
				return
			}
			g_fails[id] = 0
			why_tell(id, WHY_NONE)
			g_slots[id] = min(SLOTS, ezjson_object_get_number(root, "slots"))
			if (ezjson_object_has_value(root, "renewSeconds", EzJSONNumber))
				g_renewSeconds = max(15, ezjson_object_get_number(root, "renewSeconds"))
			for (new s = 0; s < SLOTS; s++)
			{
				g_names[id][s][0] = 0
				g_where[id][s][0] = 0
			}
			h9p_server(server, charsmax(server))
			new EzJSON:list = ezjson_object_get_value(root, "characters")
			new count = ezjson_array_get_count(list)
			for (new i = 0; i < count; i++)
			{
				new EzJSON:c = ezjson_array_get_value(list, i)
				new s = ezjson_object_get_number(c, "slot") - 1
				if (s >= 0 && s < SLOTS)
				{
					ezjson_object_get_string(c, "name", g_names[id][s], charsmax(g_names[][]))
					g_money[id][s] = ezjson_object_get_number(c, "money")
					g_bankm[id][s] = ezjson_object_get_number(c, "bank")
					if (ezjson_object_has_value(c, "where", EzJSONObject))
					{
						new EzJSON:w = ezjson_object_get_value(c, "where")
						ezjson_object_get_string(w, "server", there, charsmax(there))
						if (!equal(there, server))   // one in play here is no further than a pick away
							ezjson_object_get_string(w, "name", g_where[id][s], charsmax(g_where[][]))
						ezjson_free(w)
					}
				}
				ezjson_free(c)
			}
			// a lowered slot limit never hides a character: the screen shows up to the highest slot that has one
			for (new s = SLOTS - 1; s >= g_slots[id]; s--)
				if (g_names[id][s][0])
				{
					g_slots[id] = s + 1
					break
				}
			if (ms_begin(id, account))
				for (new i = 0; i < count; i++)
				{
					new EzJSON:c = ezjson_array_get_value(list, i)
					new s = ezjson_object_get_number(c, "slot")
					if (s >= 1 && s <= SLOTS)
						ms_slot(id, s, c)
					ezjson_free(c)
				}
			ezjson_free(list)
			new bool:quiet = g_quiet[id], slot
			g_quiet[id] = false
			// he comes aboard a ship from another server: that character, without asking
			if (!g_asked[id] && g_state[id] == ST_SCREEN && ezjson_object_has_value(root, "aboard", EzJSONNumber))
			{
				g_asked[id] = true
				slot = ezjson_object_get_number(root, "aboard")
				if (slot >= 1 && slot <= SLOTS)
				{
					if (ships_do("H9Ships_Books") == 2)
						ask_here(false)
					claim(id, slot)
					return
				}
			}
			// he came through the gate of a city into his own game: the character that went through it, without asking (the menu leaves its slot in _h9_gate_slot)
			if (!g_asked[id] && g_state[id] == ST_SCREEN && id == 1 && !is_dedicated_server() && cvar_exists("_h9_gate_slot"))
			{
				slot = get_cvar_num("_h9_gate_slot")
				set_cvar_num("_h9_gate_slot", 0)
				if (slot >= 1 && slot <= SLOTS && g_names[id][slot - 1][0])
				{
					g_asked[id] = true
					claim(id, slot)
					return
				}
			}
			// the map changed under him: the one he had in play, without asking
			if (!g_asked[id] && g_state[id] == ST_SCREEN && TrieGetCell(g_last, g_cid[id], slot) && slot >= 1 && slot <= SLOTS && g_names[id][slot - 1][0] && !g_where[id][slot - 1][0])
			{
				g_asked[id] = true
				TrieDeleteKey(g_last, g_cid[id])
				g_reload[id] = true
				claim(id, slot)
				return
			}
			g_asked[id] = true
			if (quiet)
				return
			if (g_ms[id])
				server_cmd("msscript_central_show %d", id)
			else
				show_screen(id)
		}
		case CALL_CREATE:
		{
			if (code == 200)
			{
				if (g_newSlot[id] >= 1 && g_newSlot[id] <= SLOTS)
					copy(g_names[id][g_newSlot[id] - 1], charsmax(g_names[][]), g_newName[id])
				choose(id, g_newSlot[id])
			}
			else
			{
				new why[160]
				if (equal(err, "dead_name") && ezjson_object_has_value(root, "message", EzJSONString))
					ezjson_object_get_string(root, "message", why, charsmax(why))
				if (why[0])
					tell(id, "%s", why)
				else
					tell(id, "That character could not be made (%s).", err[0] ? err : "no answer")
				AskList(id)
			}
		}
		case CALL_DELETE:
		{
			if (code != 200)
				tell(id, "That character could not be deleted (%s).", err[0] ? err : "no answer")
			AskList(id)
		}
		case CALL_CLAIM:
		{
			new member[24]
			if (code == 200)
				ezjson_object_get_string(root, "member", member, charsmax(member))
			// told once, also when this answer is not the one that loads him (char_central claims again)
			if (code == 200 && ezjson_object_has_value(root, "unsafeExit", EzJSONBoolean) && ezjson_object_get_bool(root, "unsafeExit"))
			{
				g_unsafe[id] = true
				g_unsafeAt[id] = 0.0
			}
			if (code == 200 && !char_central(id, member))
			{
				aboard_read(id, root)
				return
			}
			if (code == 200)
			{
				g_keepName = true
				unload(id)
				g_keepName = false
				// the ships first: each makes its deed an item of this map
				ships_of(root)
				new EzJSON:ch = ezjson_object_get_value(root, "character")
				apply_character(id, ch)
				ezjson_object_get_string(ch, "name", g_charName[id], charsmax(g_charName[]))
				ezjson_free(ch)
				ezjson_object_get_string(root, "member", g_member[id], charsmax(g_member[]))
				ezjson_object_get_string(root, "account", g_account[id], charsmax(g_account[]))
				if (ezjson_object_has_value(root, "renewSeconds", EzJSONNumber))
					g_renewSeconds = max(15, ezjson_object_get_number(root, "renewSeconds"))
				ck_of(root)
				g_state[id] = ST_LOADED
				g_tries[id] = 0
				lock_look(id)
				name_take(id)
				g_opN[id] = ezjson_object_has_value(root, "opN", EzJSONNumber) ? ezjson_object_get_number(root, "opN") : 0
				g_opSeen[id] = g_opN[id]
				hold(id, false)
				ships_ready(id)
				aboard_answer(id, root)
				follows_of(root, "follow")
				web_in(id, root)
				if (ezjson_object_has_value(root, "faction", EzJSONObject))
				{
					new EzJSON:f = ezjson_object_get_value(root, "faction")
					fac_push(f)
					ezjson_free(f)
				}
				facs_ready(id)
				tags_ready(id)
				bars_of(root, id)
				ask_admin(id)
				client_print(id, print_chat, "[HAVOC 9] Loaded from HAVOC 9's central database.")
				gate_loaded(id)
				if (g_ms[id])
				{
					g_quiet[id] = true   // the others as they are now, for when he opens the screen
					AskList(id)
				}
				return
			}
			g_state[id] = ST_SCREEN
			if (code == 409 && (equal(err, "elsewhere") || equal(err, "other_in_play")))
			{
				new where[48], secs = ezjson_object_get_number(root, "seconds")
				ezjson_object_get_string(root, "name", where, charsmax(where))
				tell(id, "That character is still in play on %s: waiting for it to be let go (at most %d s).", where, secs)
				if (++g_tries[id] < 60)
				{
					remove_task(id)
					set_task(5.0, "Retry", id)
				}
				return
			}
			if (equal(err, "not_invited"))
			{
				new why[160]
				ezjson_object_get_string(root, "message", why, charsmax(why))
				replace_string(why, charsmax(why), "^"", "'")
				replace_string(why, charsmax(why), ";", ",")
				replace_string(why, charsmax(why), "%", "")
				log_amx("[arp_h9_central] %s is not let aboard the ship in space", g_cid[id])
				g_ownKick[id] = true // no player's doing: they may try again
				server_cmd("kick #%d ^"%s^"", get_user_userid(id), why)
				return
			}
			tell(id, "That character could not be loaded (%s).", err[0] ? err : "no answer")
			list_in(id, 5.0)
		}
		case CALL_ADMIN:
		{
			if (code != 200)
				return
			new flags[32]
			ezjson_object_get_string(root, "flags", flags, charsmax(flags))
			admin_grant(id, flags)
		}
	}
}

public Retry(id)
{
	if (is_user_connected(id) && g_state[id] == ST_SCREEN)
		claim(id, g_slot[id])
}

// The central table's admin letters, and no others, on every player.
// Where the character he plays is kept: nothing while he is at the character screen, or at the welcome page and not in the world yet
kept_where(id)
{
	if (g_said[id] == SAID_NONE && !is_user_alive(id))
		return SAID_NONE
	if (g_state[id] == ST_LOADED)
		return g_noAuth ? SAID_REFUSED : g_keyLost ? SAID_LINK : SAID_CENTRAL
	if (g_keyWait[id])
		return SAID_WAIT
	if (g_state[id] != ST_NONE || !ARP_PlayerReady(id))
		return SAID_NONE
	if (central_waits() && !h9p_ready())
		return SAID_WAIT
	if (g_offList)
		return SAID_MAP
	if (!central_set() || g_off)
		return SAID_LOCAL
	if (h9p_ready())
		return SAID_NONE
	if (!g_waitFrom[id])
		g_waitFrom[id] = get_systime()
	return get_systime() - g_waitFrom[id] < WAIT_KEY ? SAID_WAIT : SAID_LOCAL
}

// The banner at the top centre: once when a character comes into play, and when it changes
Notices()
{
	if (!get_pcvar_num(p_notice))
		return
	for (new id = 1; id < MAXPL; id++)
	{
		if (!is_user_connected(id) || is_user_bot(id))
			continue
		new where = kept_where(id)
		if (where == g_said[id])
			continue
		g_said[id] = where
		g_saidAt[id] = get_gametime()
		switch (where)
		{
			case SAID_WAIT: notice(id, "CONNECTING TO THE CENTRAL DATABASE", float(g_keyWait[id] ? CONNECT_WAIT : WAIT_KEY), 225, 225, 255)
			case SAID_LOCAL:
			{
				notice(id, "NOT CONNECTED TO THE CENTRAL DATABASE^nThis character is kept on this server only", 10.0, 255, 200, 120)
				// his own game: he is the one who can do something about it
				if (id == 1 && !is_dedicated_server() && g_whyNot[0])
				{
					client_print(id, print_chat, "[HAVOC 9] %s", g_whyNot)
					client_print(id, print_chat, "[HAVOC 9] Until then your ship stays in this game: nobody can follow you or come aboard from another server.")
					client_print(id, print_chat, "[HAVOC 9] Permanent death does not count in this game either.")
				}
			}
			case SAID_MAP: notice(id, "NOT CONNECTED TO THE CENTRAL DATABASE^nThis map isn't on the central list: this character is kept on this server only", 10.0, 255, 200, 120)
			case SAID_CENTRAL: notice(id, "CONNECTED TO THE CENTRAL DATABASE^nThis character is the same on every HAVOC 9 server", CENTRAL_HOLD, 130, 235, 160)
			case SAID_REFUSED: notice(id, "CONNECTION TO THE CENTRAL DATABASE LOST^nYour character is not being saved right now", 15.0, 255, 110, 100)
			case SAID_LINK: notice(id, "CENTRAL DATABASE: RECONNECTING^nYour character stays in play and is saved as soon as the connection is back", 15.0, 255, 170, 90)
		}
	}
}

// A player of the browser game (h9_is_web) is told once, when their character has come into play, what needs the desktop client.
// arp_h9_webnote 0 (the plugin's own default): nobody is told.
WebNotices()
{
	if (!get_pcvar_num(p_webnote))
		return
	for (new id = 1; id < MAXPL; id++)
	{
		if (g_webSaid[id] || !is_user_connected(id) || is_user_bot(id))
			continue
		if (!h9_is_web(id))
			continue
		new where = kept_where(id)
		if (where == SAID_NONE || where == SAID_WAIT)
			continue
		g_webSaid[id] = true
		h9vgui_notice(id, "arpweb", H9V_NOTICE_BANNER, "YOU ARE PLAYING IN THE BROWSER^nFlying a ship, the adventure gates and hosting a game need the desktop client: havoc9.org/downloads", 14.0, 0.8, 255, 220, 140, -1.0, 0.14)
		client_print(id, h9vgui_supported(id) && h9_look_on(id) ? print_console : print_chat, "[HAVOC 9] Browser game: ships, adventure gates and hosting need the desktop client: havoc9.org/downloads")
	}
}

notice(id, const text[], Float:hold, r, g, b)
	h9vgui_notice(id, "central", H9V_NOTICE_BANNER, text, hold, 0.8, r, g, b, -1.0, 0.04)

// The claim said that the last session of the character he plays now ended unsafely (h9web arp.js, unsafeExit): once he is in the world,
// a banner after the one that says he is connected (in the same place, once that one's time is up), and a line in the chat (the console,
// for a game that draws the banner).
// arp_h9_central_unsafe_notice 0 (the plugin's own default): nobody is told.
UnsafeNotices()
{
	new Float:now = get_gametime(), bool:on = get_pcvar_num(p_unsafe) != 0, bool:first = get_pcvar_num(p_notice) != 0
	for (new id = 1; id < MAXPL; id++)
	{
		if (!g_unsafe[id])
			continue
		if (!on || !is_user_connected(id))
		{
			g_unsafe[id] = false
			continue
		}
		if (g_state[id] != ST_LOADED || !is_user_alive(id) || (first && g_said[id] != SAID_CENTRAL && g_said[id] != SAID_REFUSED))
			continue
		if (g_unsafeAt[id] == 0.0)
			g_unsafeAt[id] = first ? floatmax(now, g_saidAt[id] + CENTRAL_HOLD) : now
		if (now < g_unsafeAt[id])
			continue
		g_unsafe[id] = false
		g_unsafeAt[id] = 0.0
		notice(id, "YOU LEFT UNSAFELY LAST TIME^nUse Disconnect and wait out the countdown: quitting the game or crashing can lose or bug your character", 12.0, 255, 120, 60)
		client_print(id, h9vgui_supported(id) && h9_look_on(id) ? print_console : print_chat, "[HAVOC 9] You left unsafely last time. Use Disconnect and wait out the countdown: quitting the game or crashing can lose or bug your character.")
	}
}

public Enforce()
{
	if (get_gametime() > 15.0)
		use_look()   // arp.cfg has been run by then
	ms_tell_mode()
	map_close_look()
	host_mark()
	key_look()
	Notices()
	UnsafeNotices()
	WebNotices()
	WebSetting()
	for (new id = 1; id < MAXPL; id++)
		if (g_locked[id] || shut_out(id))
			lock_look(id)
	if (!central_on())
		return
	for (new id = 1; id < MAXPL; id++)   // a spawn lets him loose
		if (g_state[id] == ST_SCREEN || g_state[id] == ST_CLAIM || g_state[id] == ST_LEAVE)
			hold(id, true)
	new mask = admin_mask()
	if (!mask)
		return
	for (new id = 1; id < MAXPL; id++)
	{
		if (!is_user_connected(id) || is_user_bot(id) || g_state[id] == ST_NONE)
			continue
		new access = ARP_H9_OwnAccess(id)
		new want = (access & ~mask) | (g_state[id] == ST_LOADED ? g_adminBits[id] : 0)
		if (access != want)
		{
			ARP_SetUserAccess(id, want)
			if ((access & mask) & ~g_adminBits[id])
				log_amx("[arp_h9_central] admin letters the central table does not give were taken off %s", g_cid[id])
		}
	}
}

public CmdStatus()
{
	new loaded = 0
	for (new id = 1; id < MAXPL; id++)
		if (g_state[id] == ST_LOADED)
			loaded++
	server_print("commits %d, on its way %d, last saves of players who left still to be sent %d, ships here %d", g_commit, g_busy, ArraySize(g_lost), ships_do("H9Ships_Held"))
	server_print("arp_h9_central %d: %s; %d players loaded from it; renew every %d s", central_set() ? 1 : 0,
		!central_set() ? "off, local database" : g_offList ? "this map isn't on the central list: local for this map" : g_closeAt ? "on, but this map was taken off the central list: local soon" : g_off ? "havoc9.org does not authenticate this server: local for this map" : g_noAuth ? "on, but havoc9.org refuses this server now: nothing is saved" : g_keyLost ? "on, but the link to havoc9.org is down: kept, sent when it is back" : h9p_ready() ? "on" : "waiting for h9_presence's key", loaded, g_renewSeconds)
	new const LINKS[][] = { "none (not enrolled, or not trying now)", "connecting", "online", "trouble: its last report was refused or lost, tried again" }
	new l = link()
	server_print("link to havoc9.org (h9_presence): %s", l >= 0 && l < sizeof(LINKS) ? LINKS[l] : "unknown")
	if (central_set())
		server_print("map %s, checksum %s", g_map, g_mapSum[0] ? g_mapSum : "none: maps/<map>.bsp is not in the game's folder")
	return PLUGIN_HANDLED
}

// ---- signed calls (h9_community.sma's way) ---------------------------------------------------------------------------

bool:post_call(id, what, const path[], a = 0, b = 0, c = 0)
{
	if (g_full)
	{
		log_amx("[arp_h9_central] a call (%s) was longer than %d characters: not sent", path, MAX_BODY)
		return false
	}
	new sig[72], server[48], url[224]
	// signed whole: h9p_sign sees only the first 16383 characters of a string, and a longer call (a commit with an adventure part) was refused
	if (!h9p_server(server, charsmax(server)) || !h9p_sign_n(g_body, g_len, sig, charsmax(sig)) || strlen(sig) != 64)
		return false
	h9p_api(url, charsmax(url))
	if (!(equal(url, "https://", 8) || equal(url, "http://127.0.0.1", 16) || equal(url, "http://localhost", 16)))
		return false
	add(url, charsmax(url), path)
	new EzHttpOptions:opt = ezhttp_create_options()
	ezhttp_option_set_header(opt, "Content-Type", "application/json")
	ezhttp_option_set_header(opt, "X-H9-Server", server)
	ezhttp_option_set_header(opt, "X-H9-Signature", sig)
	ezhttp_option_set_user_agent(opt, "arp_h9_central/0.3")
	ezhttp_option_set_timeout(opt, 15000)
	ezhttp_option_set_connect_timeout(opt, 5000)
	new piece[4001]   // a native is handed at most 16383 characters at once
	for (new i = 0; i < g_len; i += 4000)
	{
		copy(piece, charsmax(piece), g_body[i])
		ezhttp_option_append_body(opt, piece)
	}
	if (what == CALL_COMMIT)
		ezhttp_option_set_plugin_end_behaviour(opt, EZH_FORGET_REQUEST)   // a map's last saves go out although the plugin ends
	new ud[6]
	ud[0] = id
	ud[1] = what
	ud[2] = id ? get_user_userid(id) : 0
	ud[3] = a
	ud[4] = b
	ud[5] = c
	ezhttp_option_set_user_data(opt, ud, sizeof(ud))
	ezhttp_post(url, "Answer", opt)
	return true
}

body_begin()
{
	g_len = 0
	g_body[0] = 0
	g_full = false
	new server[48], nonce[20]
	server[0] = 0
	nonce[0] = 0
	h9p_server(server, charsmax(server))
	h9p_nonce(nonce, charsmax(nonce))
	app_raw("{^"v^":1,^"server^":")
	app_str(server)
	app_raw(",^"ts^":")
	app_num(get_systime())
	app_raw(",^"nonce^":")
	app_str(nonce)
	app_raw(",^"onMap^":")
	app_str(g_map)
	app_raw(",^"mapAt^":")
	app_num(g_mapAt)
	app_raw(",^"mapSum^":")
	app_str(g_mapSum)
}

app_byte(b)
{
	if (g_len >= MAX_BODY - 2)
	{
		g_full = true
		return
	}
	g_body[g_len++] = b
	g_body[g_len] = 0
}

app_raw(const s[])
{
	for (new i = 0; s[i]; i++)
		app_byte(s[i])
}

app_num(n)
{
	new t[16]
	num_to_str(n, t, charsmax(t))
	app_raw(t)
}

app_str(const s[])
{
	app_byte(34)
	for (new i = 0; s[i]; i++)
	{
		new c = s[i] & 0xFF
		if (c == 34 || c == 92)
		{
			app_byte(92)
			app_byte(c)
		}
		else if (c < 32 || c == 127)
		{
			app_byte(92)
			app_raw("u00")
			app_byte(HEX[(c >> 4) & 15])
			app_byte(HEX[c & 15])
		}
		else
			app_byte(c)
	}
	app_byte(34)
}
