#include <amxmodx>
#include <amxmisc>
#include <ApolloRP>
#include <ApolloRP_H9Teams>
#include <ApolloRP_H9Siege>

// ARP_Core registers this native (the number of properties it has loaded) and no include of Apollo RP declares it
native ARP_PropertyNum()

// ARP_Zones registers it; asked only while that plugin runs
native ARP_GetUserZone(id,zone[],len)

// H9: ARP_Siege -- the state of the sieges of a map's towns: which town is in siege, which faction holds it and who claimed it. It draws nothing, plays nothing and touches no door, entity or bot; the
// plugins that do (ARP_SiegeClaim, ARP_SiegeDoors, ARP_SiegeAlarm) ask it through the natives of include\ApolloRP_H9Siege.inc and listen to its two forwards (docs\APOLLO_RP.txt, section 10).
//
// THE TOWNS are the [town <key>] sections of the map's siege.ini (configs\arp\maps\<map>\siege.ini, else configs\arp\siege.ini), read when the map loads: a key of a few letters (al, pc, xe on
// h9_tsrp_hive), its name, the prefix of the internal names of its properties and the properties that belong to it though their names have no such prefix. The [faction msr], [faction ins] and
// [faction pro] sections say what a notice calls each faction. Every other section and key of the file is another plugin's, and is ignored here; a key nobody knows, a key without its value and a
// line with a stray quote are said once in the log, and never stop the file. A map with no siege.ini has no sieges: the plugin idles (every native answers "closed, held by the Middle Sea Republic,
// no claimant"). It idles as well while team play is not running (arp_teamplay_on 0: a siege needs factions to give a town to), and a town named while it idles starts when the idling stops.
//
// THE SWITCH is the string cvar arp_h9_siege, read once a second by the plugin's own task (hook_cvar_change never fires on this server): "0" or nothing names no town, "1", "all" and "*" every town,
// and any other word, split at spaces, commas and semicolons, a town's key. A town named is in siege; a town in siege and no longer named is called off. When a siege ends the town leaves the
// text (the last one leaves "0"), unless an administrator typed a new text since the last look: his word wins. A claim, a hand-over, an administrator's end and a timer all end a siege for good: it is in
// siege again only when it is written into the cvar again. Nothing of a siege is saved: the next map start runs arp.cfg, which says "0".
//
// THE COMMANDS are the server console's and an ARP administrator's (the letter of arp_admin_access). arp_h9_siege_start <town|all> [minutes], arp_h9_siege_end <town|all> and arp_h9_siege_hand
// <town> <msr|ins|pro> [player] need arp_h9_siege_cmd 1 for a player in the game; the server console and rcon always may. arp_h9_siege_status says what is going on. arp_h9_siege_hand works with
// arp_h9_siege "0" (it is an administrator's own act), behind arp_h9_town_hand.
//
// THE WRIT OF CASSUS BELLI (arp_h9_siege_writ 1) is an item with which a player starts a siege himself. A recruiter sells it to the members of his faction (ARP_NPCs calls H9Writ_Price and H9Writ_Buy),
// and a salesman whose block of npcs.ini has it, the Black Market, to the members of the player-made factions (H9Writ_Refused). Its use puts the town the player stands in (his zone, ARP_Zones, is the town's name) in siege as arp_h9_siege_start does, for arp_h9_siege_writ_minutes minutes, and
// uses the writ up; a refusal is one sentence, and he keeps the writ. Each is a row of arp_h9_holderlog: how 'writ', the holder, the side that declared it, and who used it. arp_h9_siege_writ_wait counts
// from that row, so a map change does not end the wait. The item is registered when arp.cfg has the switch on as the map loads; a switch turned off later ends the sale and the use.
//
// THE SIDES of a siege: the town's holder defends it, and the side that declared it with a writ attacks. A siege that nobody declared (the cvar, the command) is the Insurrection's, or the Republic's
// when the Insurrection holds the town. ARP_H9_SiegeAttacker tells the attacker to who asks (tsrp_roambots raises the citizens for both sides). Who claims the town does not depend on it.
//
// THE HOLDER of a town is a faction (1 Middle Sea Republic, 2 Insurrection, 3 Proletarians), the Republic's until a row says otherwise. It lives in the column faction of the table arp_h9_treasury (the
// town treasuries' table of ARP_PropertyTax, whose balance this plugin never touches) and the audit trail in the table arp_h9_holderlog: one row for each change, with how it came about
// ('claim' a player at a console, 'admin' arp_h9_siege_hand, 'event' another plugin's native), who and when. The claimant of a town is the claimant of its newest log row that is no writ's. Both tables
// are made with CREATE TABLE IF NOT EXISTS, and only while one of arp_h9_siege, arp_h9_siege_writ, arp_h9_claim, arp_h9_town_hand, arp_h9_holder_doors, arp_h9_holder_names or arp_h9_holder_hud is on
// (the last four are other plugins' and are read by name): with all seven at 0 this plugin reads and writes nothing. The holders are read once the core's properties are loaded and the database answers, and the read is tried
// again every minute until it works; until it has, every holder is the Republic and every claim is refused.
//
// THE ORDER OF A CHANGE is the database first: the town's row is made if it has none, its faction is set, the log row is written, and only when the database has said that the faction is set does
// memory change: the holder, the claimant, the forward ARP_H9_TownChanged, then the end of the town's siege (ARP_H9_SiegeChanged, why "claim" or "hand") and the notices. A statement that fails leaves
// memory as it was and tells the claimant. The answer of the database never asks whether the town is still in siege: a claim whose bar filled first wins, and the end of the siege that happened in
// between is then no more than a no-op.
//
// The statements wait as ARP_PropertyTax's do (ARP_CleverQuery, the handlers below); the first five are that plugin's own treasury statements, character for character.

#pragma dynamic 16384

#define SG_TOWNS       8        // towns of one siege.ini
#define SG_KEY         8        // a town's key: 7 characters and the end (the width of the town column is 8)
#define SG_NAME        40       // a town's or a faction's name
#define SG_PREFIX      48       // the prefix of the internal names of a town's properties
#define SG_PROPS       8        // property lines of one town
#define SG_PROP        66       // an internal property name
#define SG_LINE        256      // a line of siege.ini is read this many characters at a time
#define SG_WORDS       6        // words of a line that are kept
#define SG_WORD        64
#define SG_TEXT        128      // the text of arp_h9_siege
#define SG_FACTIONS    3
#define SG_SEEN        48       // problems said once
#define SG_MSGS        12       // problems of siege.ini said, before the log says that there are more
#define SG_BEAT        1.0      // seconds between the looks at the cvar
#define SG_TASK_BEAT   7801
#define SG_DB_BACKOFF  60.0     // seconds a failed statement keeps claims away, and between two tries to read the records
#define SG_WRITE_WAIT  120.0    // seconds a change may be on its way to the database before it is given up

// the statements of the town treasuries' table: the tax plugin's own (ARP_PropertyTax.sma, TAX_SQL_TREAS_*), which a check compares character for character, and the one that sets the faction
#define SIEGE_SQL_TREAS_SQLITE     "CREATE TABLE IF NOT EXISTS %s (tbl VARCHAR(66),town VARCHAR(8),faction VARCHAR(8),balance INT(11),UNIQUE (tbl,town))"
#define SIEGE_SQL_TREAS_MYSQL      "CREATE TABLE IF NOT EXISTS %s (tbl VARCHAR(66),town VARCHAR(8),faction VARCHAR(8),balance INT(11),UNIQUE KEY (tbl,town))"
#define SIEGE_SQL_TREAS_ROW_SQLITE "INSERT OR IGNORE INTO %s (tbl,town,faction,balance) VALUES ('%s','%s','msr',0)"
#define SIEGE_SQL_TREAS_ROW_MYSQL  "INSERT IGNORE INTO %s (tbl,town,faction,balance) VALUES ('%s','%s','msr',0)"
#define SIEGE_SQL_TREAS_READ       "SELECT town,faction,balance FROM %s WHERE tbl='%s' ORDER BY town"
#define SIEGE_SQL_TREAS_SET        "UPDATE %s SET faction='%s' WHERE tbl='%s' AND town='%s'"

// the statements of the log of the holders
#define SIEGE_SQL_LOG_SQLITE       "CREATE TABLE IF NOT EXISTS arp_h9_holderlog (seq INTEGER PRIMARY KEY AUTOINCREMENT, tbl VARCHAR(66), town VARCHAR(8), at INT(11), oldfaction VARCHAR(8), faction VARCHAR(8), how VARCHAR(8), claimant VARCHAR(36), claimantname VARCHAR(33))"
#define SIEGE_SQL_LOG_MYSQL        "CREATE TABLE IF NOT EXISTS arp_h9_holderlog (seq INT(11) NOT NULL AUTO_INCREMENT, tbl VARCHAR(66), town VARCHAR(8), at INT(11), oldfaction VARCHAR(8), faction VARCHAR(8), how VARCHAR(8), claimant VARCHAR(36), claimantname VARCHAR(33), PRIMARY KEY (seq))"
#define SIEGE_SQL_LOG_PUT          "INSERT INTO arp_h9_holderlog (tbl,town,at,oldfaction,faction,how,claimant,claimantname) VALUES ('%s','%s',%d,'%s','%s','%s','%s','%s')"
#define SIEGE_SQL_LOG_READ         "SELECT town,faction,claimant,claimantname FROM arp_h9_holderlog WHERE tbl='%s' AND seq IN (SELECT MAX(seq) FROM arp_h9_holderlog WHERE tbl='%s' AND how<>'writ' GROUP BY town)"
#define SIEGE_SQL_LOG_WRIT         "SELECT town,MAX(at) FROM arp_h9_holderlog WHERE tbl='%s' AND how='writ' GROUP BY town"
#define SIEGE_SQL_LOG_COUNT        "SELECT COUNT(*) FROM arp_h9_holderlog WHERE tbl='%s'"

// the kinds of read whose answer SiegeDbRead is given
#define SIEGE_Q_HOLDERS  1
#define SIEGE_Q_CLAIMANT 2
#define SIEGE_Q_COUNT    3
#define SIEGE_Q_WRIT     4

// the cvars: the seven of this plugin; arp_teamplay and arp_teamplay_on are the core's; arp_h9_siege_doors, arp_h9_claim, arp_h9_holder_doors, arp_h9_holder_names and arp_h9_holder_hud are other
// plugins', read by name (a cvar of a plugin that is not loaded reads 0)
new p_Siege                                     // arp_h9_siege: the towns in siege, as text
new p_Cmd                                       // arp_h9_siege_cmd: 1 lets an ARP administrator in the game start, end and hand over sieges
new p_Hand                                      // arp_h9_town_hand: 1 lets an administrator or an event hand a town over
new p_Writ                                      // arp_h9_siege_writ: 1 the writ is sold and works
new p_WritCost                                  // arp_h9_siege_writ_cost
new p_WritMinutes                               // arp_h9_siege_writ_minutes: the time limit of a siege that a writ starts
new p_WritWait                                  // arp_h9_siege_writ_wait: minutes from one writ used on a town to the next
new p_WritWar                                   // arp_h9_siege_writ_war: 1 a faction's town can be besieged by its enemies alone
new p_WritHolders                               // arp_h9_siege_writ_holders: how many players of the holder must be in the town
new p_Teams                                     // arp_teamplay
new p_TeamsOn                                   // arp_teamplay_on: ARP_TS's word that team play runs

// the towns of siege.ini, in its order
new g_Towns
new g_TKey[SG_TOWNS][SG_KEY]
new g_TName[SG_TOWNS][SG_NAME]
new g_TPrefix[SG_TOWNS][SG_PREFIX]
new g_TProp[SG_TOWNS][SG_PROPS][SG_PROP]
new g_TPropNum[SG_TOWNS]
new g_FName[SG_FACTIONS + 1][SG_NAME]           // what "Held by:" calls each faction (siege.ini [faction]), by team number
new g_FFull[SG_FACTIONS + 1][SG_NAME]           // what a notice calls it ("the Insurrection")
new g_FKey[SG_FACTIONS + 1][] = {"","msr","ins","pro"}

// what is going on in each town: memory only (a siege is never saved; the holder and the claimant are the database's)
new bool:g_Open[SG_TOWNS]
new Float:g_OpenAt[SG_TOWNS]
new g_Declared[SG_TOWNS]                         // the side that declared the siege, 0 for nobody
new Float:g_Until[SG_TOWNS]                     // the map time a timed siege runs out, 0.0 for none
new g_Holder[SG_TOWNS]                          // a side: 1 msr, 2 ins, 3 pro, ARP_H9_SIDE_BASE + n for the player-made faction n
new g_CKey[SG_TOWNS][36]                        // the claimant's character key, "" for none
new g_CName[SG_TOWNS][33]
new g_CId[SG_TOWNS]                             // his slot while he is in the game with his character loaded, else 0

new g_Writ                                      // the writ's item number, 0 when it is not registered on this map
new g_WritAt[SG_TOWNS]                          // when a writ was last used on the town (get_systime), 0 for never

// a change of holder on its way to the database (one for each town at a time)
new g_Writing[SG_TOWNS]                         // 0, or the serial of the change that is on its way
new g_WFaction[SG_TOWNS]
new g_WHow[SG_TOWNS][8]
new g_WId[SG_TOWNS]                             // the slot of the claimant it names (a claim, or a hand-over with a player), else 0
new g_WKey[SG_TOWNS][36]
new g_WName[SG_TOWNS][33]
new g_WAdmin[SG_TOWNS]                          // who is told how it went: a slot, 0 the server console, -1 nobody
new Float:g_WAt[SG_TOWNS]
new g_Serial

// the database
new g_TreasTable[] = "arp_h9_treasury"
new g_PropTable[64]
new g_DbMade                                    // the two tables are there
new g_DbOk                                      // the records have been read: holders are known and a change may be written
new g_ReadPend                                  // reads asked for and not answered
new g_ReadFail
new Float:g_DbRetryAt                           // the next try at making the tables and reading the records
new Float:g_DbFailUntil                         // after a statement failed no change is accepted before this map time
new Float:g_DbSaid                              // the last time a failure was said in the log
new g_DbFails
new g_DbWrites
new g_DbReads
new g_LogRows                                   // rows of the log of this map, as read at the map start (and counted since)
new g_RHolder[SG_TOWNS]                         // what the read has found, kept apart until all of it is in
new g_RKey[SG_TOWNS][36]
new g_RName[SG_TOWNS][33]
new g_RWritAt[SG_TOWNS]
new g_RRows

// the rest
new g_Ready                                     // the core's properties are loaded and siege.ini has been checked against them
new g_Idle = -1                                 // why the plugin idled at the last look (siege_idle), -1 before the first
new Float:g_IdleSince
new g_LastText[SG_TEXT]                         // the text of arp_h9_siege at the last look (or as this plugin last wrote it)
new g_FwdSiege
new g_FwdTown
new g_Ret
new g_Seen[SG_SEEN][SG_WORD]                    // problems already said
new g_SeenNum
new g_IniMsgs                                   // problems of siege.ini said so far

// ---------------------------------------------------------------------------------------------------------------------- start

public plugin_natives()
{
	register_native("ARP_H9_SiegeOn","_ARP_H9_SiegeOn")
	register_native("ARP_H9_SiegeAny","_ARP_H9_SiegeAny")
	register_native("ARP_H9_SiegeLeft","_ARP_H9_SiegeLeft")
	register_native("ARP_H9_SiegeNames","_ARP_H9_SiegeNames")
	register_native("ARP_H9_TownCount","_ARP_H9_TownCount")
	register_native("ARP_H9_TownKey","_ARP_H9_TownKey")
	register_native("ARP_H9_TownName","_ARP_H9_TownName")
	register_native("ARP_H9_TownHolder","_ARP_H9_TownHolder")
	register_native("ARP_H9_SiegeAttacker","_ARP_H9_SiegeAttacker")
	register_native("ARP_H9_TownClaimant","_ARP_H9_TownClaimant")
	register_native("ARP_H9_TownClaimantId","_ARP_H9_TownClaimantId")
	register_native("ARP_H9_TownOfProperty","_ARP_H9_TownOfProperty")
	register_native("ARP_H9_SiegeMayClaim","_ARP_H9_SiegeMayClaim")
	register_native("ARP_H9_SiegeClaim","_ARP_H9_SiegeClaim")
	register_native("ARP_H9_TownHand","_ARP_H9_TownHand")

	set_native_filter("siege_NativeFilter")
}

// the plugin loads without ARP_Zones
public siege_NativeFilter(const name[],index,trap)
{
	#pragma unused index,trap

	return equal(name,"ARP_GetUserZone") ? PLUGIN_HANDLED : PLUGIN_CONTINUE
}

public ARP_RegisterItems()
{
	if(h9_cfg_num("arp_h9_siege_writ",0))
		g_Writ = ARP_RegisterItem("Writ of Cassus Belli","_Writ","Use it in a town to besiege it in the name of your faction.",0)
}

public plugin_init()
{
	// arp_h9_siege names the towns that are in siege (text, see the header); arp_h9_siege_cmd 1 lets an ARP administrator in the game start, end and hand over sieges (the server console always may);
	// arp_h9_town_hand 1 lets an administrator or an event hand a town over to a faction
	p_Siege = register_cvar("arp_h9_siege","0")
	p_Cmd = register_cvar("arp_h9_siege_cmd","0")
	p_Hand = register_cvar("arp_h9_town_hand","0")

	// the Writ of Cassus Belli: the switch, its price, the minutes its siege lasts (1 to 1440) and the minutes from one writ used on a town to the next (0: none)
	p_Writ = register_cvar("arp_h9_siege_writ","0")
	p_WritCost = register_cvar("arp_h9_siege_writ_cost","100000")
	p_WritMinutes = register_cvar("arp_h9_siege_writ_minutes","30")
	p_WritWait = register_cvar("arp_h9_siege_writ_wait","180")
	// 1: a writ works on a faction's town only when the two are at war; the players of the side that holds the town who must be alive in it (0: none)
	p_WritWar = register_cvar("arp_h9_siege_writ_war","1")
	p_WritHolders = register_cvar("arp_h9_siege_writ_holders","2")

	ARP_AddCommand("arp_h9_siege_start","(ADMIN) <town|all> [minutes] - puts a town (or every town) in siege now; with the minutes (1 to 1440) it ends by itself, else when it is claimed, ended or the map changes")
	register_concmd("arp_h9_siege_start","CmdStart",_,"<town|all> [minutes] - puts a town (or every town) in siege now")
	ARP_AddCommand("arp_h9_siege_end","(ADMIN) <town|all> - ends the siege of a town (or of every town)")
	register_concmd("arp_h9_siege_end","CmdEnd",_,"<town|all> - ends the siege of a town (or of every town)")
	ARP_AddCommand("arp_h9_siege_status","(ADMIN) Shows each town: its holder, its claimant and whether it is in siege, then the cvar, team play and the database")
	register_concmd("arp_h9_siege_status","CmdStatus",_,"- each town's holder, claimant and siege, the cvar, team play, the database")
	ARP_AddCommand("arp_h9_siege_hand","(ADMIN) <town> <msr|ins|pro|f<number>> [player] - gives a town to a faction, with the player (a name or #userid) as its claimant; needs arp_h9_town_hand 1, works with no siege running")
	register_concmd("arp_h9_siege_hand","CmdHand",_,"<town> <msr|ins|pro|f<number>> [player] - gives a town to a faction")

	g_FwdSiege = CreateMultiForward("ARP_H9_SiegeChanged",ET_IGNORE,FP_STRING,FP_CELL,FP_STRING)
	g_FwdTown = CreateMultiForward("ARP_H9_TownChanged",ET_IGNORE,FP_STRING,FP_CELL,FP_CELL,FP_CELL)
}

public ARP_Init()
{
	ARP_RegisterPlugin("Siege",ARP_VERSION,"H9","Keeps the sieges of a map's towns: which town is in siege, who holds it and who claimed it")

	siege_read_ini()

	set_task(SG_BEAT,"SiegeBeat",SG_TASK_BEAT,_,_,"b")
}

public ARP_Error(const Reason[])
{
	// a paused plugin keeps no task of its own
	remove_task(SG_TASK_BEAT)
	pause("d")
}

// a player leaves: a claimant's slot is nobody's until he is back
public client_disconnected(id)
{
	for(new t;t < g_Towns;t++)
		if(g_CId[t] == id)
			g_CId[t] = 0
}

// the map changes or the server stops: nothing of a siege survives (no forward is executed: the other plugins are ending too)
public plugin_end()
{
	for(new t;t < g_Towns;t++)
		if(g_Open[t])
			log_amx("[SIEGE] %s: the siege ended (map) after %d s.",g_TName[t],floatround(get_gametime() - g_OpenAt[t]))
}

// ---------------------------------------------------------------------------------------------------------------------- text and towns

// a problem is said once: false when the text has been said before
stock bool:siege_once(const id[])
{
	for(new i;i < g_SeenNum;i++)
		if(equal(g_Seen[i],id))
			return false

	if(g_SeenNum < SG_SEEN)
		copy(g_Seen[g_SeenNum++],SG_WORD - 1,id)

	return true
}

// the index of the town with this key (any case), or -1
stock siege_find(const key[])
{
	if(!key[0])
		return -1

	for(new t;t < g_Towns;t++)
		if(equali(g_TKey[t],key))
			return t

	return -1
}

// a faction's number (1 msr, 2 ins, 3 pro) from its text, 0 when it is none of them
stock siege_faction_num(const text[])
{
	for(new f = 1;f <= SG_FACTIONS;f++)
		if(equali(text,g_FKey[f]))
			return f

	return 0
}

// a side from its text: msr, ins, pro, or f<number> for a player-made faction that there is; 0 when it is none of them
stock siege_side_num(const text[])
{
	new title[33]

	if((text[0] == 'f' || text[0] == 'F') && is_str_num(text[1]) && ARP_H9_FactionTitle(str_to_num(text[1]),title,32))
		return ARP_H9_SIDE_BASE + str_to_num(text[1])

	return siege_faction_num(text)
}

// the text of a side, as the database and the log have it
stock siege_word(side)
{
	new out[8]

	if(side > ARP_H9_SIDE_BASE)
		formatex(out,7,"f%d",side - ARP_H9_SIDE_BASE)
	else if(side >= 1 && side <= SG_FACTIONS)
		copy(out,7,g_FKey[side])
	else
		copy(out,7,"none")

	return out
}

// the town a property belongs to, by its internal name: the first town whose prefix the name starts with, else the first town that names the property in a `property` line; -1 for none. This is the
// rule of ARP_PropertyTax's tax_town (the prefix of each town, then h9_jail for Alexandria), which a check compares for every property of the hive.
stock siege_town_of(const name[])
{
	new t,p

	for(t = 0;t < g_Towns;t++)
		if(g_TPrefix[t][0] && equali(name,g_TPrefix[t],strlen(g_TPrefix[t])))
			return t

	for(t = 0;t < g_Towns;t++)
		for(p = 0;p < g_TPropNum[t];p++)
			if(equali(name,g_TProp[t][p]))
				return t

	return -1
}

// a faction's full name for a sentence ("the Insurrection"), its first letter capital when it starts the sentence
stock siege_full(faction,out[],len,bool:capital = false)
{
	if(faction > ARP_H9_SIDE_BASE)
	{
		if(!ARP_H9_FactionTitle(faction - ARP_H9_SIDE_BASE,out,len))
			copy(out,len,"a faction that is gone")

		siege_nopct(out)

		return
	}

	copy(out,len,g_FFull[(faction < 1 || faction > SG_FACTIONS) ? 1 : faction])

	if(capital && out[0] >= 'a' && out[0] <= 'z')
		out[0] -= 32
}

// takes every "%" out of a text that goes to a client: TS's client reads the text of a chat or console line as a printf format
stock siege_nopct(text[])
{
	new i,j

	for(i = 0;text[i];i++)
		if(text[i] != '%')
			text[j++] = text[i]

	text[j] = 0
}

// a notice in the chat of one player: an H9 game shows a line that starts with [ARP] as a popup when the player's switch says so
stock siege_say(id,const text[])
{
	if(id < 1 || id > MAX_PLAYERS || !is_user_connected(id))
		return

	new out[192]

	copy(out,191,text)
	siege_nopct(out)
	client_print(id,print_chat,"[ARP] %s",out)
}

// the same notice for everyone in the game
stock siege_say_all(const text[])
{
	new out[192]

	copy(out,191,text)
	siege_nopct(out)
	client_print(0,print_chat,"[ARP] %s",out)
}

// the bits of the towns in siege, one for each town of siege.ini in its order
stock siege_open_mask()
{
	new mask

	for(new t;t < g_Towns;t++)
		if(g_Open[t])
			mask |= 1 << t

	return mask
}

// 0 the plugin works, 1 it has no towns (the map has no siege.ini), 2 team play is not running (arp_teamplay_on is ARP_TS's word that it is)
stock siege_idle()
{
	if(g_Towns < 1)
		return 1

	if(!p_TeamsOn)
		p_TeamsOn = get_cvar_pointer("arp_teamplay_on")

	if(!p_TeamsOn || !get_pcvar_num(p_TeamsOn))
		return 2

	return 0
}

// what a player is told when a claim cannot be made because the plugin idles
stock siege_idle_text(idle,out[],len)
{
	if(idle == 1)
		copy(out,len,"There are no sieges on this map.")
	else
		copy(out,len,"There are no sieges while team play is off.")
}

// the key of the character a player is, "" while his character is not loaded
stock siege_key(id,key[],len)
{
	key[0] = 0

	if(id < 1 || id > MAX_PLAYERS || !is_user_connected(id) || !ARP_PlayerReady(id))
		return

	ARP_GetUserKey(id,key,len)
}

// the slot of the player whose character has this key, 0 when he is not in the game with his character loaded
stock siege_id_of(const key[])
{
	if(!key[0])
		return 0

	new players[MAX_PLAYERS],num,k[36]

	get_players(players,num)

	for(new i;i < num;i++)
	{
		siege_key(players[i],k,35)

		if(k[0] && equali(k,key))
			return players[i]
	}

	return 0
}

// ---------------------------------------------------------------------------------------------------------------------- siege.ini

// a problem of siege.ini, said in the log (the first SG_MSGS of them, then once that there are more)
stock siege_ini_log(const fmt[],any:...)
{
	static msg[200]

	if(g_IniMsgs > SG_MSGS)
		return

	if(g_IniMsgs == SG_MSGS)
	{
		g_IniMsgs++
		log_amx("[SIEGE] siege.ini: there are more problems than the %d said here",SG_MSGS)

		return
	}

	g_IniMsgs++
	vformat(msg,199,fmt,2)
	log_amx("[SIEGE] siege.ini: %s",msg)
}

// splits a trimmed line into words: a bare word has no blank and no quote in it, a "quoted string" has no quote inside. Returns how many words the line has, or -1 when a quote is in the wrong place
stock siege_words(const line[],words[][],count,len)
{
	new n,i,k

	while(line[i])
	{
		while(line[i] == ' ' || line[i] == '^t')
			i++

		if(!line[i])
			break

		k = 0

		if(line[i] == '"')
		{
			i++

			while(line[i] && line[i] != '"')
			{
				if(n < count && k < len - 1)
					words[n][k++] = line[i]

				i++
			}

			if(line[i] != '"')
				return -1

			i++

			if(line[i] && line[i] != ' ' && line[i] != '^t')
				return -1
		}
		else
		{
			while(line[i] && line[i] != ' ' && line[i] != '^t')
			{
				if(line[i] == '"')
					return -1

				if(n < count && k < len - 1)
					words[n][k++] = line[i]

				i++
			}
		}

		if(n < count)
			words[n][k] = 0

		n++
	}

	return n > count ? count : n
}

// whether the text is a key: a letter, then letters, digits and underscores
stock bool:siege_key_word(const key[])
{
	if(!key[0] || !((key[0] >= 'a' && key[0] <= 'z') || (key[0] >= 'A' && key[0] <= 'Z')))
		return false

	for(new i = 1;key[i];i++)
		if(!((key[i] >= 'a' && key[i] <= 'z') || (key[i] >= 'A' && key[i] <= 'Z') || (key[i] >= '0' && key[i] <= '9') || key[i] == '_'))
			return false

	return true
}

// whether a key is one of the file's grammar in its section (1 town, 2 faction, 3 doors, 4 names): the keys of the other plugins count
stock bool:siege_key_known(sec,const key[])
{
	switch(sec)
	{
		case 1:
			return equali(key,"name") || equali(key,"zone") || equali(key,"prefix") || equali(key,"property") || equali(key,"claim") || equali(key,"terminal") || equali(key,"treasury")
		case 2:
			return equali(key,"name") || equali(key,"full") || equali(key,"affiliation") || equali(key,"who") || equali(key,"headwho") || equali(key,"head")
		case 3:
			return equali(key,"shut") || equali(key,"never")
		case 4:
			return equali(key,"property") || equali(key,"npc")
	}

	return true
}

// a town's section opens: its index, or -1 when the key will not do (said in the log; the section is then ignored)
stock siege_town_add(const key[],lineno)
{
	if(!siege_key_word(key) || strlen(key) >= SG_KEY)
	{
		siege_ini_log("line %d: ^"%s^" is no town key (a letter, then letters, digits and underscores, at most %d characters): the section is ignored",lineno,key,SG_KEY - 1)

		return -1
	}

	if(siege_find(key) >= 0)
	{
		siege_ini_log("line %d: the town %s is listed twice: the second section is ignored",lineno,key)

		return -1
	}

	if(g_Towns >= SG_TOWNS)
	{
		siege_ini_log("line %d: more than %d towns: the town %s is ignored",lineno,SG_TOWNS,key)

		return -1
	}

	new t = g_Towns++

	copy(g_TKey[t],SG_KEY - 1,key)
	strtolower(g_TKey[t])
	g_Holder[t] = ARP_H9_HOLDER_MSR

	return t
}

// a key of a [town] section that this plugin reads: name, prefix, property
stock siege_ini_town_key(t,const words[][],n,lineno)
{
	new id[SG_WORD]

	if(!equali(words[0],"name") && !equali(words[0],"prefix") && !equali(words[0],"property"))
		return

	if(n < 2)
	{
		formatex(id,SG_WORD - 1,"few:%s",words[0])

		if(siege_once(id))
			siege_ini_log("line %d: ^"%s^" needs a value: the line is ignored",lineno,words[0])

		return
	}

	if(equali(words[0],"name"))
	{
		copy(g_TName[t],SG_NAME - 1,words[1])
		siege_nopct(g_TName[t])
	}
	else if(equali(words[0],"prefix"))
		copy(g_TPrefix[t],SG_PREFIX - 1,words[1])
	else if(g_TPropNum[t] < SG_PROPS)
		copy(g_TProp[t][g_TPropNum[t]++],SG_PROP - 1,words[1])
	else if(siege_once("props"))
		siege_ini_log("line %d: more than %d property lines for the town %s: the rest are ignored",lineno,SG_PROPS,g_TKey[t])
}

// a key of a [faction] section that this plugin reads: name, full
stock siege_ini_faction_key(f,const words[][],n,lineno)
{
	new id[SG_WORD]

	if(!equali(words[0],"name") && !equali(words[0],"full"))
		return

	if(n < 2)
	{
		formatex(id,SG_WORD - 1,"few:%s",words[0])

		if(siege_once(id))
			siege_ini_log("line %d: ^"%s^" needs a value: the line is ignored",lineno,words[0])

		return
	}

	if(equali(words[0],"name"))
	{
		copy(g_FName[f],SG_NAME - 1,words[1])
		siege_nopct(g_FName[f])
	}
	else
	{
		copy(g_FFull[f],SG_NAME - 1,words[1])
		siege_nopct(g_FFull[f])
	}
}

// reads siege.ini (the map's own file, else configs\arp\siege.ini; ARP_FileOpen decides). No file, no towns, no sieges.
stock siege_read_ini()
{
	new map[32],File = ARP_FileOpen("siege.ini","r")

	get_mapname(map,31)

	if(!File)
	{
		log_amx("[SIEGE] no siege.ini for %s: no sieges",map)

		return
	}

	new line[SG_LINE],words[SG_WORDS][SG_WORD],kind[16],key[16],id[SG_WORD],lineno,sec,cur = -1,n,len,close

	while(!feof(File))
	{
		line[0] = 0
		fgets(File,line,SG_LINE - 1)
		len = strlen(line)
		lineno++

		// a line longer than that is ignored (fgets keeps the start of a line and drops the rest of it, so the next read is the next line)
		if(len >= SG_LINE - 2 && line[len - 1] != '^n')
		{
			// a comment is ignored whatever its length
			for(n = 0;line[n] == ' ' || line[n] == '^t';)
				n++

			if(line[n] != ';')
				siege_ini_log("line %d is longer than %d characters: ignored",lineno,SG_LINE - 2)

			continue
		}

		trim(line)

		if(!line[0] || line[0] == ';')
			continue

		if(line[0] == '[')
		{
			close = contain(line,"]")

			if(close < 2)
			{
				siege_ini_log("line %d: a section line needs its closing bracket: the lines up to the next section are ignored",lineno)
				sec = 5
				cur = -1

				continue
			}

			line[close] = 0
			kind[0] = 0
			key[0] = 0
			parse(line[1],kind,15,key,15)
			strtolower(kind)
			strtolower(key)
			cur = -1

			if(equal(kind,"town"))
			{
				sec = 1
				cur = siege_town_add(key,lineno)
			}
			else if(equal(kind,"faction"))
			{
				sec = 2
				cur = siege_faction_num(key)

				if(cur < 1)
				{
					siege_ini_log("line %d: ^"%s^" is no faction (msr, ins or pro): the section is ignored",lineno,key)
					cur = -1
				}
			}
			else if(equal(kind,"doors"))
				sec = 3
			else if(equal(kind,"names"))
				sec = 4
			else
			{
				sec = 5
				formatex(id,SG_WORD - 1,"sec:%s",kind)

				if(siege_once(id))
					siege_ini_log("line %d: unknown section [%s]: ignored",lineno,kind)
			}

			continue
		}

		n = siege_words(line,words,SG_WORDS,SG_WORD)

		if(n < 0)
		{
			siege_ini_log("line %d: a quote is in the wrong place: the line is ignored",lineno)

			continue
		}

		// lines before the first section, and the lines of a section nobody reads, are not looked at
		if(sec == 0 || sec == 5)
			continue

		if(line[0] == '"' || !siege_key_word(words[0]))
		{
			siege_ini_log("line %d: a line starts with a key (a letter, then letters, digits and underscores): the line is ignored",lineno)

			continue
		}

		if(!siege_key_known(sec,words[0]))
		{
			formatex(id,SG_WORD - 1,"key:%d:%s",sec,words[0])

			if(siege_once(id))
				siege_ini_log("line %d: unknown key ^"%s^": ignored",lineno,words[0])

			continue
		}

		if(sec == 1 && cur >= 0)
			siege_ini_town_key(cur,words,n,lineno)
		else if(sec == 2 && cur >= 1)
			siege_ini_faction_key(cur,words,n,lineno)
	}

	fclose(File)

	siege_ini_done(map)
}

// what a town or a faction that the file did not name is called, and the start line of the log
stock siege_ini_done(const map[])
{
	new list[96],name[SG_NAME],t,f

	for(t = 0;t < g_Towns;t++)
	{
		if(!g_TName[t][0])
			copy(g_TName[t],SG_NAME - 1,g_TKey[t])

		if(t)
			add(list,95,", ")

		add(list,95,g_TKey[t])
	}

	for(f = 1;f <= SG_FACTIONS;f++)
	{
		ARP_H9_TeamName(f,name,SG_NAME - 1)

		if(!g_FName[f][0])
			copy(g_FName[f],SG_NAME - 1,name)

		if(!g_FFull[f][0])
			copy(g_FFull[f],SG_NAME - 1,name)
	}

	if(g_Towns < 1)
	{
		log_amx("[SIEGE] siege.ini for %s has no [town] section: no sieges",map)

		return
	}

	log_amx("[SIEGE] %d towns (%s) of siege.ini for %s, three factions (msr, ins, pro)",g_Towns,list,map)
}

// siege.ini against the core's properties, once they are loaded: a town whose prefix no property starts with and a property no property of the map is called by are said once in the log
stock siege_ini_verify()
{
	new total = ARP_PropertyNum(),name[SG_PROP],t,p,hits

	for(t = 0;t < g_Towns;t++)
	{
		if(g_TPrefix[t][0])
		{
			hits = 0

			for(p = 1;p <= total && !hits;p++)
			{
				ARP_PropertyGetInternalName(p,name,SG_PROP - 1)

				if(equali(name,g_TPrefix[t],strlen(g_TPrefix[t])))
					hits++
			}

			if(!hits)
				log_amx("[SIEGE] siege.ini: town %s: the prefix ^"%s^" is the beginning of no property of this map",g_TKey[t],g_TPrefix[t])
		}
		else if(!g_TPropNum[t])
			log_amx("[SIEGE] siege.ini: town %s has no prefix and no property: no property belongs to it",g_TKey[t])

		for(p = 0;p < g_TPropNum[t];p++)
			if(!ARP_ValidPropertyName(g_TProp[t][p]))
				log_amx("[SIEGE] siege.ini: town %s: ^"%s^" is no property of this map",g_TKey[t],g_TProp[t][p])
	}
}

// ---------------------------------------------------------------------------------------------------------------------- the switch

// the towns a text of arp_h9_siege names, as the bits of siege.ini's towns: "0" and "none" name none, "1", "all" and "*" every town, any other word a town's key; a word that is no town is said once
stock siege_parse(const text[])
{
	new mask,i,n,c,t,tok[24],id[SG_WORD]

	for(i = 0;;i++)
	{
		c = text[i]

		if(c == ' ' || c == ',' || c == ';' || c == '^t' || c == 0)
		{
			if(n)
			{
				tok[n] = 0
				n = 0

				if(equali(tok,"1") || equali(tok,"all") || equali(tok,"*"))
					mask |= (1 << g_Towns) - 1
				else if(!equali(tok,"0") && !equali(tok,"none"))
				{
					t = siege_find(tok)

					if(t >= 0)
						mask |= 1 << t
					else
					{
						formatex(id,SG_WORD - 1,"tok:%s",tok)

						if(siege_once(id))
							log_amx("[SIEGE] arp_h9_siege: '%s' is no town of this map",tok)
					}
				}
			}

			if(!c)
				break
		}
		else if(n < 23)
			tok[n++] = c
	}

	return mask
}

// whether arp_h9_siege names anything: any text but "0", "none" and nothing
stock bool:siege_cvar_on()
{
	new text[SG_TEXT]

	get_pcvar_string(p_Siege,text,SG_TEXT - 1)
	trim(text)

	return text[0] && !equal(text,"0") && !equali(text,"none")
}

// writes the cvar as the towns of a set (the bits of siege.ini's towns) in siege.ini's order, "0" for none; the next look finds the text it expects
stock siege_cvar_set(mask)
{
	new text[SG_TEXT]

	for(new t;t < g_Towns;t++)
	{
		if(!(mask & (1 << t)))
			continue

		if(text[0])
			add(text,SG_TEXT - 1," ")

		add(text,SG_TEXT - 1,g_TKey[t])
	}

	if(!text[0])
		copy(text,SG_TEXT - 1,"0")

	set_pcvar_string(p_Siege,text)
	copy(g_LastText,SG_TEXT - 1,text)
}

// a siege ended: the cvar says the towns that are still in siege. It is written only when it still reads what the last look found: an administrator who typed a new text since then has the last word,
// and the next look reads it.
stock siege_cvar_after_end()
{
	new text[SG_TEXT]

	get_pcvar_string(p_Siege,text,SG_TEXT - 1)

	if(!equal(text,g_LastText))
		return

	siege_cvar_set(siege_open_mask())
}

// the once-a-second look at the cvar: a town named and not in siege starts, a town in siege and no longer named is called off
stock siege_poll()
{
	new text[SG_TEXT],mask

	get_pcvar_string(p_Siege,text,SG_TEXT - 1)
	copy(g_LastText,SG_TEXT - 1,text)
	mask = siege_parse(text)

	for(new t;t < g_Towns;t++)
	{
		if(mask & (1 << t))
		{
			if(!g_Open[t])
				siege_begin(t,"cvar")
		}
		else if(g_Open[t])
			siege_end(t,"gate")
	}
}

// ---------------------------------------------------------------------------------------------------------------------- begin and end

// the side that attacks a town in siege, never its holder (THE SIDES, above)
stock siege_attacker(t)
{
	new side = g_Declared[t],title[33]

	if(side > ARP_H9_SIDE_BASE && !ARP_H9_FactionTitle(side - ARP_H9_SIDE_BASE,title,32))
		side = 0

	if(!side || side == g_Holder[t])
		side = g_Holder[t] == ARP_H9_HOLDER_INS ? ARP_H9_HOLDER_MSR : ARP_H9_HOLDER_INS

	return side
}

// a town enters siege. how: "cvar", "cmd" or "writ", side the one that declared it (0: nobody did). Idempotent: a town in siege is left alone (false).
stock bool:siege_begin(t,const how[],side = 0)
{
	if(t < 0 || t >= g_Towns || g_Open[t])
		return false

	new text[192],full[SG_NAME],len

	g_Open[t] = true
	g_OpenAt[t] = get_gametime()
	g_Until[t] = 0.0
	g_Declared[t] = side

	if(side)
	{
		siege_full(side,full,SG_NAME - 1,true)
		len = formatex(text,191,"%s has declared the siege of %s.",full,g_TName[t])
	}
	else
		len = formatex(text,191,"The siege of %s has begun.",g_TName[t])

	if(get_cvar_num("arp_h9_siege_doors"))
	{
		siege_full(g_Holder[t],full,SG_NAME - 1)
		formatex(text[len],191 - len," The doors of %s stand open to everyone until the town is claimed.",full)
	}

	siege_say_all(text)

	log_amx("[SIEGE] %s: siege begun (%s), attacker %s, holder %s",g_TName[t],how,siege_word(siege_attacker(t)),siege_word(g_Holder[t]))

	if(g_FwdSiege > 0)
		ExecuteForward(g_FwdSiege,g_Ret,g_TKey[t],1,how)

	return true
}

// puts town t in siege as arp_h9_siege_start does, with a time limit in minutes (0: none); the cvar first, so that the next look finds nothing left to do. False: it was in siege already, and only its
// time limit is new.
stock bool:siege_start(t,minutes,const how[],side = 0)
{
	new text[SG_TEXT],bool:began

	get_pcvar_string(p_Siege,text,SG_TEXT - 1)
	siege_cvar_set(siege_parse(text) | (1 << t))

	began = siege_begin(t,how,side)
	g_Until[t] = minutes ? get_gametime() + float(minutes) * 60.0 : 0.0

	return began
}

// a town leaves siege, why: "claim", "admin", "gate", "timeout" or "hand". Idempotent, in this order: the town is latched shut, the cvar loses it (not for "gate": the cvar already does not name it),
// the forward goes to the plugins that react, the notice of the reason is said, one line goes to the log. t = -1 ends every town. Returns how many towns it ended.
stock siege_end(t,const why[])
{
	if(t < 0)
	{
		new n

		for(new i;i < g_Towns;i++)
			n += siege_end(i,why)

		return n
	}

	if(t >= g_Towns || !g_Open[t])
		return 0

	new text[192],secs = floatround(get_gametime() - g_OpenAt[t])

	g_Open[t] = false
	g_Until[t] = 0.0

	if(!equal(why,"gate"))
		siege_cvar_after_end()

	if(g_FwdSiege > 0)
		ExecuteForward(g_FwdSiege,g_Ret,g_TKey[t],0,why)

	if(equal(why,"gate"))
		formatex(text,191,"The siege of %s has been called off.",g_TName[t])
	else if(equal(why,"admin"))
		formatex(text,191,"The siege of %s has been ended by an administrator.",g_TName[t])
	else if(equal(why,"timeout"))
		formatex(text,191,"The siege of %s has run out of time.",g_TName[t])

	if(text[0])
		siege_say_all(text)

	log_amx("[SIEGE] %s: the siege ended (%s) after %d s.",g_TName[t],why,secs)

	return 1
}

// ---------------------------------------------------------------------------------------------------------------------- the one-second tick

// what the player's character keys say about the claimants: each town's claimant has his slot while he is in the game with his character loaded
stock siege_refresh_ids()
{
	new t,any

	for(t = 0;t < g_Towns;t++)
		if(g_CKey[t][0])
			any = 1

	if(!any)
		return

	new players[MAX_PLAYERS],num,key[36]

	for(t = 0;t < g_Towns;t++)
		g_CId[t] = 0

	get_players(players,num)

	for(new i;i < num;i++)
	{
		siege_key(players[i],key,35)

		if(!key[0])
			continue

		for(t = 0;t < g_Towns;t++)
			if(g_CKey[t][0] && equali(key,g_CKey[t]))
				g_CId[t] = players[i]
	}
}

// the state of the idling is said in the log each time it changes: team play running or not (the first look waits for ARP_TS, which says team play runs a few seconds after the map starts, when
// arp_teamplay is 1)
stock siege_idle_report(idle)
{
	if(idle == g_Idle)
		return

	if(!p_Teams)
		p_Teams = get_cvar_pointer("arp_teamplay")

	if(idle == 2 && g_Idle != 2 && p_Teams && get_pcvar_num(p_Teams) != 0 && get_gametime() < g_IdleSince + 90.0)
		return

	if(idle == 2 && p_Teams && get_pcvar_num(p_Teams) != 0)
		log_amx("[SIEGE] team play is not running (arp_teamplay_on is 0): no sieges, no holders")
	else if(idle == 2)
		log_amx("[SIEGE] arp_teamplay is 0: no sieges, no holders")
	else if(g_Idle == 2)
		log_amx("[SIEGE] team play runs: sieges and holders are live")

	g_Idle = idle
}

public SiegeBeat()
{
	new Float:now = get_gametime(),idle = siege_idle(),t,title[33]

	if(!g_Ready && ARP_PropertyNum() > 0)
	{
		g_Ready = 1
		siege_ini_verify()
	}

	if(!g_IdleSince)
		g_IdleSince = now

	siege_idle_report(idle)

	if(idle)
		siege_end(-1,"gate")
	else
	{
		siege_poll()

		for(t = 0;t < g_Towns;t++)
			if(g_Open[t] && g_Until[t] > 0.0 && now >= g_Until[t])
				siege_end(t,"timeout")
	}

	for(t = 0;t < g_Towns;t++)
	{
		// the player-made faction that held the town was dissolved: the Republic has it back
		if(!idle && !g_Writing[t] && g_Holder[t] > ARP_H9_SIDE_BASE && siege_db_can_write() && !ARP_H9_FactionTitle(g_Holder[t] - ARP_H9_SIDE_BASE,title,32))
			siege_write(t,ARP_H9_HOLDER_MSR,"gone",0,"","",-1)

		if(g_Writing[t] && now - g_WAt[t] > SG_WRITE_WAIT)
		{
			log_amx("[SIEGE] %s: the change to %s has been on its way to the database for %d s: given up",g_TName[t],siege_word(g_WFaction[t]),floatround(SG_WRITE_WAIT))
			g_Writing[t] = 0
		}
	}

	siege_refresh_ids()

	if(g_Ready && !idle && !g_DbOk && !g_ReadPend && now >= g_DbRetryAt && siege_db_wanted())
		siege_db_start()
}

// ---------------------------------------------------------------------------------------------------------------------- the database

// whether a feature that needs the records is on: arp_h9_siege names a town, or one of the other six is 1
stock bool:siege_db_wanted()
{
	if(siege_cvar_on() || get_pcvar_num(p_Hand) != 0 || get_pcvar_num(p_Writ) != 0)
		return true

	return get_cvar_num("arp_h9_claim") != 0 || get_cvar_num("arp_h9_holder_doors") != 0 || get_cvar_num("arp_h9_holder_names") != 0 || get_cvar_num("arp_h9_holder_hud") != 0
}

// whether the records are known and nothing has failed this last minute: a change may be written
stock bool:siege_db_can_write()
	return g_DbOk != 0 && ARP_SqlHandle() != Empty_Handle && get_gametime() >= g_DbFailUntil

// a failed statement: said in the log at most once a minute, and, when blocks is true, no change is accepted for a minute
stock siege_db_fail(const what[],const why[],bool:blocks = true)
{
	g_DbFails++

	if(get_gametime() >= g_DbSaid + SG_DB_BACKOFF)
	{
		g_DbSaid = get_gametime()
		log_amx("[SIEGE] the database failed (%s: %s)",what,why)
	}

	if(blocks)
		g_DbFailUntil = get_gametime() + SG_DB_BACKOFF
}

// runs one statement on a connection that waits: the rows it changed, or -1 with the reason when it fails
stock siege_exec(Handle:db,const query[],why[],len)
{
	new Handle:st = SQL_PrepareQuery(db,"%s",query),rows = -1

	if(SQL_Execute(st))
		rows = SQL_AffectedRows(st)
	else
		SQL_QueryError(st,why,len)

	SQL_FreeHandle(st)

	return rows
}

// the two tables, made once with statements that wait (a few milliseconds, and the statements after them can rely on it)
stock bool:siege_db_tables()
{
	if(g_DbMade)
		return true

	new err,msg[128],query[420],Handle:db = SQL_Connect(ARP_SqlHandle(),err,msg,127),bool:ok

	if(db == Empty_Handle || err)
	{
		siege_db_fail("connect",msg,false)

		return false
	}

	if(ARP_SqlMode() == MYSQL)
		formatex(query,419,SIEGE_SQL_TREAS_MYSQL,g_TreasTable)
	else
		formatex(query,419,SIEGE_SQL_TREAS_SQLITE,g_TreasTable)

	ok = siege_exec(db,query,msg,127) >= 0

	if(ok)
	{
		if(ARP_SqlMode() == MYSQL)
			copy(query,419,SIEGE_SQL_LOG_MYSQL)
		else
			copy(query,419,SIEGE_SQL_LOG_SQLITE)

		ok = siege_exec(db,query,msg,127) >= 0
	}

	SQL_FreeHandle(db)

	if(!ok)
	{
		siege_db_fail("create",msg,false)

		return false
	}

	g_DbMade = 1

	return true
}

// the records are asked for: the faction of each town, the newest log row of each town, the number of log rows and the last writ of each town. Nothing is kept until all four are in (siege_db_read_done).
stock siege_db_start()
{
	g_DbRetryAt = get_gametime() + SG_DB_BACKOFF

	if(ARP_SqlHandle() == Empty_Handle)
	{
		siege_db_fail("connect","no database",false)

		return
	}

	if(!siege_db_tables())
		return

	new tbl[140],query[420],data[1],t

	ARP_GetTable(PROPERTIES,g_PropTable,63)
	copy(tbl,139,g_PropTable)
	ARP_SqlEscape(tbl,139)

	for(t = 0;t < g_Towns;t++)
	{
		g_RHolder[t] = ARP_H9_HOLDER_MSR
		g_RKey[t][0] = 0
		g_RName[t][0] = 0
		g_RWritAt[t] = 0
	}

	g_RRows = 0
	g_ReadPend = 4
	g_ReadFail = 0
	g_DbReads += 4

	data[0] = SIEGE_Q_HOLDERS
	formatex(query,419,SIEGE_SQL_TREAS_READ,g_TreasTable,tbl)
	ARP_CleverQuery(ARP_SqlHandle(),"SiegeDbRead",query,data,1)

	data[0] = SIEGE_Q_CLAIMANT
	formatex(query,419,SIEGE_SQL_LOG_READ,tbl,tbl)
	ARP_CleverQuery(ARP_SqlHandle(),"SiegeDbRead",query,data,1)

	data[0] = SIEGE_Q_COUNT
	formatex(query,419,SIEGE_SQL_LOG_COUNT,tbl)
	ARP_CleverQuery(ARP_SqlHandle(),"SiegeDbRead",query,data,1)

	data[0] = SIEGE_Q_WRIT
	formatex(query,419,SIEGE_SQL_LOG_WRIT,tbl)
	ARP_CleverQuery(ARP_SqlHandle(),"SiegeDbRead",query,data,1)
}

// the answer to one of the four reads
public SiegeDbRead(failstate,Handle:query,error[],errnum,data[],size,Float:queuetime)
{
	#pragma unused size,queuetime

	new key[16],text[36],name[36],t,f,id[SG_WORD]

	g_ReadPend--

	if(failstate != TQUERY_SUCCESS || errnum)
	{
		g_ReadFail = 1
		siege_db_fail("read",error,false)
	}
	else if(data[0] == SIEGE_Q_HOLDERS)
	{
		while(SQL_MoreResults(query))
		{
			SQL_ReadResult(query,0,key,15)
			SQL_ReadResult(query,1,text,35)
			t = siege_find(key)

			if(t >= 0)
			{
				f = siege_side_num(text)

				if(!f)
				{
					formatex(id,SG_WORD - 1,"fac:%s:%s",key,text)

					if(siege_once(id))
						log_amx("[SIEGE] the faction ^"%s^" of the town %s is none of msr, ins, pro and the player-made ones: read as msr",text,key)

					f = ARP_H9_HOLDER_MSR
				}

				g_RHolder[t] = f
			}

			SQL_NextRow(query)
		}
	}
	else if(data[0] == SIEGE_Q_CLAIMANT)
	{
		while(SQL_MoreResults(query))
		{
			SQL_ReadResult(query,0,key,15)
			SQL_ReadResult(query,2,text,35)
			SQL_ReadResult(query,3,name,35)
			t = siege_find(key)

			if(t >= 0 && text[0])
			{
				copy(g_RKey[t],35,text)
				copy(g_RName[t],32,name)
			}

			SQL_NextRow(query)
		}
	}
	else if(data[0] == SIEGE_Q_WRIT)
	{
		while(SQL_MoreResults(query))
		{
			SQL_ReadResult(query,0,key,15)
			t = siege_find(key)

			if(t >= 0)
				g_RWritAt[t] = SQL_ReadResult(query,1)

			SQL_NextRow(query)
		}
	}
	else if(SQL_MoreResults(query))
		g_RRows = SQL_ReadResult(query,0)

	if(g_ReadPend < 1)
		siege_db_read_done()

	return PLUGIN_CONTINUE
}

// all four reads are in: when none failed the records are taken into memory, else the plugin tries again in a minute (until then the holders are the Republic's and every claim is refused)
stock siege_db_read_done()
{
	if(g_ReadFail)
		return

	new list[96],t

	for(t = 0;t < g_Towns;t++)
	{
		g_Holder[t] = g_RHolder[t]
		copy(g_CKey[t],35,g_RKey[t])
		copy(g_CName[t],32,g_RName[t])
		g_CId[t] = 0
		g_WritAt[t] = g_RWritAt[t]

		if(t)
			add(list,95,", ")

		add(list,95,g_TKey[t])
		add(list,95," ")
		add(list,95,siege_word(g_Holder[t]))
	}

	g_LogRows = g_RRows
	g_DbOk = 1

	log_amx("[SIEGE] records read: %s; %d log rows",list,g_LogRows)
}

// ---------------------------------------------------------------------------------------------------------------------- a change of holder

// the town's key and the property table's name, quoted for a statement
stock siege_esc(t,tbl[],tl,tw[],wl)
{
	copy(tbl,tl,g_PropTable)
	ARP_SqlEscape(tbl,tl)
	copy(tw,wl,g_TKey[t])
	ARP_SqlEscape(tw,wl)
}

// starts a change of the holder of town t to faction (1 to 3), in the order of the header: the row of the town, the faction, the log row, then memory. how: "claim", "admin" or "event". The claimant is
// the player id (his key and name as given; id 0 and "" for none). admin is who is told how it went (a slot, 0 the server console, -1 nobody). Returns false when it cannot be started (a change of
// this town is on its way already, or the records cannot be written); true when it is on its way (it may already be finished when the database answers at once: g_Writing[t] is then 0).
stock bool:siege_write(t,faction,const how[],id,const key[],const name[],admin)
{
	if(t < 0 || t >= g_Towns || g_Writing[t] || !siege_db_can_write())
		return false

	new tbl[140],tw[24],query[420],data[2]

	g_Writing[t] = ++g_Serial
	g_WFaction[t] = faction
	copy(g_WHow[t],7,how)
	g_WId[t] = id
	copy(g_WKey[t],35,key)
	copy(g_WName[t],32,name)
	g_WAdmin[t] = admin
	g_WAt[t] = get_gametime()

	siege_esc(t,tbl,139,tw,23)

	if(ARP_SqlMode() == MYSQL)
		formatex(query,419,SIEGE_SQL_TREAS_ROW_MYSQL,g_TreasTable,tbl,tw)
	else
		formatex(query,419,SIEGE_SQL_TREAS_ROW_SQLITE,g_TreasTable,tbl,tw)

	data[0] = t
	data[1] = g_Serial
	g_DbWrites++

	ARP_CleverQuery(ARP_SqlHandle(),"SiegeDbRow",query,data,2)

	return true
}

// a change could not be written: memory stays as it was, the claimant (or the administrator) is told, and for a minute no change is accepted
stock siege_write_fail(t,const what[],const why[])
{
	log_amx("[SIEGE] %s: the change to %s was not written (%s: %s): nothing has changed",g_TName[t],siege_word(g_WFaction[t]),what,why)

	siege_db_fail(what,why)

	if(g_WAdmin[t] >= 0)
	{
		new text[192]

		formatex(text,191,"[SIEGE] %s: the change was not written (%s: %s): nothing has changed.",g_TName[t],what,why)
		siege_nopct(text)
		console_print(g_WAdmin[t],"%s",text)
	}
	else if(g_WId[t] > 0)
		siege_say(g_WId[t],"The records cannot be written now: try again in a minute.")

	g_Writing[t] = 0
}

// the row of the town is there: its faction is set
public SiegeDbRow(failstate,Handle:query,error[],errnum,data[],size,Float:queuetime)
{
	#pragma unused query,size,queuetime

	new t = data[0],tbl[140],tw[24],q[420],d[2]

	if(t < 0 || t >= g_Towns || g_Writing[t] != data[1])
		return PLUGIN_CONTINUE

	if(failstate != TQUERY_SUCCESS || errnum)
	{
		siege_write_fail(t,"the row of the town",error)

		return PLUGIN_CONTINUE
	}

	siege_esc(t,tbl,139,tw,23)
	formatex(q,419,SIEGE_SQL_TREAS_SET,g_TreasTable,siege_word(g_WFaction[t]),tbl,tw)

	d[0] = t
	d[1] = data[1]
	g_DbWrites++

	ARP_CleverQuery(ARP_SqlHandle(),"SiegeDbHolder",q,d,2)

	return PLUGIN_CONTINUE
}

// the faction is set: the log row is written, and memory changes (whatever has happened to the siege since the claim began)
public SiegeDbHolder(failstate,Handle:query,error[],errnum,data[],size,Float:queuetime)
{
	#pragma unused query,size,queuetime

	new t = data[0],tbl[140],tw[24],key[72],name[72],q[640],d[2]

	if(t < 0 || t >= g_Towns || g_Writing[t] != data[1])
		return PLUGIN_CONTINUE

	if(failstate != TQUERY_SUCCESS || errnum)
	{
		siege_write_fail(t,"the faction of the town",error)

		return PLUGIN_CONTINUE
	}

	siege_esc(t,tbl,139,tw,23)
	copy(key,71,g_WKey[t])
	ARP_SqlEscape(key,71)
	copy(name,71,g_WName[t])
	ARP_SqlEscape(name,71)
	formatex(q,639,SIEGE_SQL_LOG_PUT,tbl,tw,get_systime(),siege_word(g_Holder[t]),siege_word(g_WFaction[t]),g_WHow[t],key,name)

	d[0] = t
	d[1] = data[1]
	g_DbWrites++

	ARP_CleverQuery(ARP_SqlHandle(),"SiegeDbLog",q,d,2)

	siege_write_apply(t)

	return PLUGIN_CONTINUE
}

// the log row: a failure leaves a hole in the audit trail and is said; the holder is already the database's
public SiegeDbLog(failstate,Handle:query,error[],errnum,data[],size,Float:queuetime)
{
	#pragma unused query,size,queuetime

	if(failstate != TQUERY_SUCCESS || errnum)
	{
		siege_db_fail("the log row",error,false)

		if(data[0] >= 0 && data[0] < g_Towns)
			log_amx("[SIEGE] %s: the holder was written but its log row was not",g_TName[data[0]])
	}
	else
		g_LogRows++

	return PLUGIN_CONTINUE
}

// the database has said that the faction is set: memory changes, in this order: the holder and the claimant, the forward ARP_H9_TownChanged, the end of the town's siege (a no-op when something else
// ended it in between), then the notices
stock siege_write_apply(t)
{
	new fac = g_WFaction[t],old = g_Holder[t],id = g_WId[t],claimed = equal(g_WHow[t],"claim"),key[36],text[192],full[SG_NAME],name[64]

	// the claimant stays his slot only while he is still the character the change names
	if(id > 0)
	{
		siege_key(id,key,35)

		if(!key[0] || !equali(key,g_WKey[t]))
			id = 0
	}

	g_Holder[t] = fac
	copy(g_CKey[t],35,g_WKey[t])
	copy(g_CName[t],32,g_WName[t])
	g_CId[t] = id

	log_amx("[SIEGE] %s: held by %s now (it was %s's; %s; claimant %s %s)",g_TName[t],siege_word(fac),siege_word(old),g_WHow[t],g_WKey[t][0] ? g_WKey[t] : "-",g_WName[t][0] ? g_WName[t] : "-")

	if(g_FwdTown > 0)
		ExecuteForward(g_FwdTown,g_Ret,g_TKey[t],old,fac,id)

	if(claimed)
		siege_end(t,"claim")
	else
		siege_end(t,"hand")

	siege_full(fac,full,SG_NAME - 1,true)

	if(claimed)
	{
		formatex(text,191,"%s now holds %s, claimed by %s.",full,g_TName[t],g_WName[t])
		siege_say_all(text)

		if(id)
		{
			formatex(text,191,"You hold the keys of %s's doors for as long as you are its claimant.",g_TName[t])
			siege_say(id,text)
		}
	}
	else if(equal(g_WHow[t],"gone"))
	{
		formatex(text,191,"The faction that held %s is no more: %s holds it again.",g_TName[t],g_FFull[fac])
		siege_say_all(text)
	}
	else
	{
		if(g_WName[t][0])
			formatex(name,63,", with %s as its claimant",g_WName[t])

		formatex(text,191,"%s now holds %s, by an administrator's act%s.",full,g_TName[t],name)
		siege_say_all(text)
	}

	if(g_WAdmin[t] >= 0)
		console_print(g_WAdmin[t],"[SIEGE] %s: now held by %s (%s).",g_TName[t],siege_word(fac),g_WHow[t])

	g_Writing[t] = 0
}

// ---------------------------------------------------------------------------------------------------------------------- the claim and the hand-over

// whether a player may begin a hold on town t's console: 1, or 0 with a short sentence for him in why
stock siege_mayclaim(id,t,why[],len)
{
	new idle = siege_idle(),team,key[36]

	why[0] = 0

	if(idle)
	{
		siege_idle_text(idle,why,len)

		return 0
	}

	if(t < 0)
	{
		copy(why,len,"That is no town of this map.")

		return 0
	}

	if(!g_Open[t])
	{
		formatex(why,len,"%s is not under siege.",g_TName[t])

		return 0
	}

	if(id < 1 || id > MAX_PLAYERS || !is_user_connected(id))
	{
		copy(why,len,"You are not in the game.")

		return 0
	}

	if(!is_user_alive(id))
	{
		formatex(why,len,"You must be alive to claim %s.",g_TName[t])

		return 0
	}

	siege_key(id,key,35)

	if(!key[0])
	{
		copy(why,len,"Your character is not loaded yet.")

		return 0
	}

	team = ARP_H9_SideOf(id)

	if(team < ARP_H9_TEAM_FIRST)
	{
		copy(why,len,"You belong to no faction.")

		return 0
	}

	if(team == g_Holder[t])
	{
		formatex(why,len,"Your faction holds %s already.",g_TName[t])

		return 0
	}

	if(!siege_db_can_write())
	{
		copy(why,len,"The records cannot be written now: try again in a minute.")

		return 0
	}

	return 1
}

// a refused claim, in the log: the town, the player, his faction and his character's key
stock siege_claim_log(t,id,const why[])
{
	new name[33],key[36],team = ARP_H9_SideOf(id)

	get_user_name(id,name,32)
	siege_key(id,key,35)
	log_amx("[SIEGE] %s: claim refused (%s, %s, key %s): %s",g_TName[t],name,siege_word(team),key[0] ? key : "-",why)
}

// a player's hold has filled: 1 when the claim is accepted and on its way to the database (the holder changes when the database says so, and the siege ends then), else 0, and the player is told why
stock siege_claim(id,const town[])
{
	new t = siege_find(town),why[96],key[36],name[33]

	if(!siege_mayclaim(id,t,why,95))
	{
		if(t >= 0 && id >= 1 && id <= MAX_PLAYERS && is_user_connected(id))
			siege_claim_log(t,id,why)

		siege_say(id,why)

		return 0
	}

	// the second player whose hold fills while the first one's claim is being written
	if(g_Writing[t])
	{
		if(g_WName[t][0])
			formatex(why,95,"%s has taken it.",g_WName[t])
		else
			copy(why,95,"Somebody has taken it.")

		siege_claim_log(t,id,why)
		siege_say(id,why)

		return 0
	}

	siege_key(id,key,35)
	get_user_name(id,name,32)

	if(!siege_write(t,ARP_H9_SideOf(id),"claim",id,key,name,-1))
	{
		copy(why,95,"The records cannot be written now: try again in a minute.")
		siege_say(id,why)

		return 0
	}

	return 1
}

// the sentence an administrator reads when the plugin idles
stock siege_idle_cmd_text(idle,out[],len)
{
	new map[32]

	if(idle == 1)
	{
		get_mapname(map,31)
		formatex(out,len,"no siege.ini for %s: no sieges",map)
	}
	else
		copy(out,len,"arp_teamplay is 0 or not running: no sieges, no holders")
}

// an administrator or an event gives town t to a faction (1 msr, 2 ins, 3 pro), with the player (a slot, 0 for none) as its claimant. by says who did it; event is true for another plugin's native.
// Returns 1 when the change is on its way to the database, else 0 with the reason in why.
stock siege_hand(t,faction,player,const by[],bool:event,why[],len,admin)
{
	new idle = siege_idle(),key[36],name[33],how[8]

	why[0] = 0

	if(!get_pcvar_num(p_Hand))
	{
		copy(why,len,"hand-over is off")

		return 0
	}

	if(idle)
	{
		siege_idle_cmd_text(idle,why,len)

		return 0
	}

	if(t < 0)
	{
		copy(why,len,"that is no town of this map")

		return 0
	}

	if((faction < 1 || faction > SG_FACTIONS) && (faction <= ARP_H9_SIDE_BASE || !ARP_H9_FactionTitle(faction - ARP_H9_SIDE_BASE,name,32)))
	{
		copy(why,len,"a faction is 1 (msr), 2 (ins), 3 (pro) or a player-made one")

		return 0
	}

	name[0] = 0

	if(g_Writing[t])
	{
		formatex(why,len,"a change of %s is on its way to the database",g_TName[t])

		return 0
	}

	if(!siege_db_can_write())
	{
		copy(why,len,"the records cannot be written now: try again in a minute")

		return 0
	}

	if(player)
	{
		get_user_name(player,name,32)
		siege_key(player,key,35)

		if(!key[0])
		{
			formatex(why,len,"%s's character is not loaded yet",name)

			return 0
		}
	}

	if(faction == g_Holder[t] && !player)
	{
		formatex(why,len,"%s is held by %s already",g_TName[t],siege_word(faction))

		return 0
	}

	if(event)
		copy(how,7,"event")
	else
		copy(how,7,"admin")

	log_amx("[SIEGE] %s: hand-over to %s asked by %s (%s)%s%s",g_TName[t],siege_word(faction),by,how,player ? ", claimant " : "",player ? name : "")

	if(!siege_write(t,faction,how,player,key,name,admin))
	{
		copy(why,len,"the change could not be started")

		return 0
	}

	return 1
}

// ---------------------------------------------------------------------------------------------------------------------- the Writ of Cassus Belli

// whether two sides are allied: friends in the relations of the factions
stock bool:allied(a,b)
	return ARP_H9_Allied(a,b) != 0

// the Republic and the Insurrection always are, whatever the relations are set to
stock bool:at_war(a,b)
	return (a < ARP_H9_TEAM_PROLETARIAN && b < ARP_H9_TEAM_PROLETARIAN) || ARP_H9_Relation(a,b) == H9_REL_WAR

// whom the writ is sold to: the recruiter of a side (office 1 the Republic, 2 the Insurrection) sells it to the members of that side, a black market dealer (office 0) to those of a player-made faction,
// which has no recruiter
stock bool:writ_sold_to(side,office)
	return office ? side == office && side != ARP_H9_TEAM_PROLETARIAN : side > ARP_H9_SIDE_BASE

// whether another plugin is there and runs
stock bool:siege_runs(const file[])
{
	new plugin = is_plugin_loaded(file,true),temp[2],status[16]

	if(plugin < 0)
		return false

	get_plugin(plugin,temp,1,temp,1,temp,1,temp,1,status,15)

	return equal(status,"running") || equal(status,"debug")
}

// whether the player is cuffed or in jail (ARP_JailMod)
stock bool:siege_restrained(id)
{
	if(!siege_runs("ARP_JailMod.amxx") || callfunc_begin("H9_Restrained","ARP_JailMod.amxx") != 1)
		return false

	callfunc_push_int(id)

	return callfunc_end() != 0
}

// the town a player stands in: the one his zone has the name of, -1 for none
stock siege_town_at(id)
{
	new zone[SG_NAME]

	if(!siege_runs("ARP_Zones.amxx"))
		return -1

	ARP_GetUserZone(id,zone,SG_NAME - 1)

	for(new t;t < g_Towns;t++)
		if(zone[0] && equali(zone,g_TName[t]))
			return t

	return -1
}

// the living players of a side who stand in a town; bots are none
stock siege_holders_in(t,side)
{
	new num

	for(new i = 1;i <= MaxClients;i++)
		if(is_user_connected(i) && !is_user_bot(i) && !is_user_hltv(i) && is_user_alive(i) && ARP_H9_SideOf(i) == side && siege_town_at(i) == t)
			num++

	return num
}

// the town that a writ this player uses now would put in siege, or -1 with a short sentence for him in why
stock writ_town(id,why[],len)
{
	new idle = siege_idle(),side,t,left,here,need = max(get_pcvar_num(p_WritHolders),0)

	why[0] = 0

	if(!get_pcvar_num(p_Writ))
		copy(why,len,"The writ has no force on this server now.")
	else if(idle == 1)
		copy(why,len,"There is no town to besiege here.")
	else if(idle)
		siege_idle_text(idle,why,len)
	else if(!is_user_alive(id))
		copy(why,len,"You must be alive to use the writ.")
	else if(siege_restrained(id))
		copy(why,len,"You cannot use the writ while you are cuffed or in jail.")

	if(why[0])
		return -1

	side = ARP_H9_SideOf(id)
	t = siege_town_at(id)

	if(side < ARP_H9_TEAM_FIRST || side == ARP_H9_TEAM_PROLETARIAN)
		copy(why,len,"You belong to no faction that could declare a siege.")
	else if(t < 0)
		copy(why,len,"You must stand in the town you want to besiege.")
	else if(g_Open[t])
		formatex(why,len,"%s is under siege already.",g_TName[t])
	else if(g_Writing[t] || !siege_db_can_write())
		copy(why,len,"The records cannot be written now: try again in a minute.")
	else if(side == g_Holder[t])
		formatex(why,len,"Your own faction holds %s.",g_TName[t])
	else if(allied(side,g_Holder[t]))
		formatex(why,len,"An ally of your faction holds %s.",g_TName[t])
	else if(get_pcvar_num(p_WritWar) && g_Holder[t] != ARP_H9_TEAM_PROLETARIAN && !at_war(side,g_Holder[t]))
		formatex(why,len,"Your faction is not at war with the one that holds %s.",g_TName[t])
	else if(g_WritAt[t] && (left = g_WritAt[t] + max(get_pcvar_num(p_WritWait),0) * 60 - get_systime()) > 0)
		formatex(why,len,"A writ can be used on %s again in %d min.",g_TName[t],(left + 59) / 60)
	else if((here = siege_holders_in(t,g_Holder[t])) < need)
		formatex(why,len,"Only %d of the %d defenders a siege needs are in %s.",here,need,g_TName[t])

	return why[0] ? -1 : t
}

// the writ is used: the siege of the town he stands in begins and the writ is used up, or he is told why not and keeps it
public _Writ(id,item)
{
	if(ARP_GetUserItemNum(id,item) < 1)
		return

	new why[96],t = writ_town(id,why,95),side = ARP_H9_SideOf(id),who[80]

	if(t < 0 || !siege_start(t,clamp(get_pcvar_num(p_WritMinutes),1,1440),"writ",side))
	{
		siege_say(id,why)

		return
	}

	ARP_TakeUserItem(id,item,1)

	siege_who(id,who,79)
	log_amx("[SIEGE] %s: %s used a writ for %s",g_TName[t],who,siege_word(side))

	writ_log(t,id,side)
}

// the writ's row of the log of the holders: the holder stays who he is, the faction is the one that declared the siege
stock writ_log(t,id,side)
{
	new tbl[140],tw[24],key[72],name[72],q[640],data[1]

	g_WritAt[t] = get_systime()

	siege_esc(t,tbl,139,tw,23)
	siege_key(id,key,35)
	ARP_SqlEscape(key,71)
	get_user_name(id,name,32)
	ARP_SqlEscape(name,71)
	formatex(q,639,SIEGE_SQL_LOG_PUT,tbl,tw,g_WritAt[t],siege_word(g_Holder[t]),siege_word(side),"writ",key,name)

	data[0] = t
	g_DbWrites++

	ARP_CleverQuery(ARP_SqlHandle(),"SiegeDbWrit",q,data,1)
}

public SiegeDbWrit(failstate,Handle:query,error[],errnum,data[],size,Float:queuetime)
{
	#pragma unused query,size,queuetime

	if(failstate != TQUERY_SUCCESS || errnum)
	{
		siege_db_fail("the writ's log row",error,false)
		log_amx("[SIEGE] %s: the log row of the writ was not written",g_TName[data[0]])
	}
	else
		g_LogRows++

	return PLUGIN_CONTINUE
}

// ARP_NPCs (callfunc): what a recruiter asks for the writ, -1 while it is not sold
public H9Writ_Price()
	return g_Writ && get_pcvar_num(p_Writ) ? max(get_pcvar_num(p_WritCost),0) : -1

// ARP_NPCs (callfunc): a player asks the recruiter of a side for a writ. He is told how it went; 1 when he has it. It is paid from the wallet, then from the bank.
public H9Writ_Buy(id,office)
{
	new cost = H9Writ_Price(),wallet = ARP_GetUserWallet(id),bank = ARP_GetUserBank(id),have,cash,text[96],who[80]

	if(cost < 0)
	{
		siege_say(id,"The writ is not sold now.")

		return 0
	}

	if(!writ_sold_to(ARP_H9_SideOf(id),office))
	{
		siege_say(id,"The writ is for members. Join first.")

		return 0
	}

	cash = min(cost,max(wallet,0))

	if(cost - cash > max(bank,0))
	{
		formatex(text,95,"You do not have the $%d that the writ costs.",cost)
		siege_say(id,text)

		return 0
	}

	have = ARP_GetUserItemNum(id,g_Writ)

	if(ARP_InvRoom(id,g_Writ,1) < 1)
	{
		siege_say(id,"Your inventory is full.")

		return 0
	}

	ARP_SetUserItemNum(id,g_Writ,have + 1)

	if(cash)
		ARP_SetUserWallet(id,wallet - cash)

	if(cost > cash)
		ARP_SetUserBank(id,bank - (cost - cash))

	siege_say(id,"You have purchased a Writ of Cassus Belli.")

	siege_who(id,who,79)
	log_amx("[SIEGE] %s bought a writ for $%d (%s)",who,cost,siege_word(ARP_H9_SideOf(id)))

	return 1
}

// ARP_NPCs (callfunc): a player wants to buy this item from a salesman's list: 1 when it is the writ and is not sold to him, which he has been told
public H9Writ_Refused(id,item)
{
	if(!g_Writ || item != g_Writ)
		return 0

	if(!get_pcvar_num(p_Writ))
		siege_say(id,"The writ is not sold now.")
	else if(!writ_sold_to(ARP_H9_SideOf(id),0))
		siege_say(id,"The writ is sold here only to members of a faction that has no recruiter.")
	else
		return 0

	return 1
}

// ---------------------------------------------------------------------------------------------------------------------- the natives

// a native called with the wrong number of parameters: the error names the plugin that called it, as the core's natives do
stock siege_native_args(plugin,found,expected)
{
	new name[64],file[64],temp[2]

	get_plugin(plugin,file,63,name,63,temp,1,temp,1,temp,1)
	log_error(AMX_ERR_NATIVE,"[ARP] [PLUGIN: %s - %s] Parameters do not match. Expected: %d, Found: %d",name,file,expected,found)
}

// 1 while the town is in siege, else 0 (an unknown key too)
public _ARP_H9_SiegeLeft(Plugin,Params)
{
	if(Params != 1)
	{
		siege_native_args(Plugin,Params,1)

		return 0
	}

	new town[16],t

	get_string(1,town,15)
	t = siege_find(town)

	if(t < 0 || !g_Open[t] || siege_idle() || g_Until[t] <= 0.0)
		return 0

	return max(0,floatround(g_Until[t] - get_gametime(),floatround_ceil))
}

public _ARP_H9_SiegeOn(Plugin,Params)
{
	if(Params != 1)
	{
		siege_native_args(Plugin,Params,1)

		return 0
	}

	new town[16],t

	get_string(1,town,15)
	t = siege_find(town)

	return t >= 0 && g_Open[t] && !siege_idle() ? 1 : 0
}

// how many towns are in siege now
public _ARP_H9_SiegeAny(Plugin,Params)
{
	if(Params != 0)
	{
		siege_native_args(Plugin,Params,0)

		return 0
	}

	new n

	if(siege_idle())
		return 0

	for(new t;t < g_Towns;t++)
		if(g_Open[t])
			n++

	return n
}

// writes the names of the towns in siege joined with " / " and returns how many towns that is
public _ARP_H9_SiegeNames(Plugin,Params)
{
	if(Params != 2)
	{
		siege_native_args(Plugin,Params,2)

		return 0
	}

	new out[SG_TOWNS * (SG_NAME + 3)],n,len = get_param(2)

	if(!siege_idle())
	{
		for(new t;t < g_Towns;t++)
		{
			if(!g_Open[t])
				continue

			if(n)
				add(out,charsmax(out)," / ")

			add(out,charsmax(out),g_TName[t])
			n++
		}
	}

	if(len > 0)
		set_string(1,out,len)

	return n
}

// the number of towns of siege.ini
public _ARP_H9_TownCount(Plugin,Params)
{
	if(Params != 0)
	{
		siege_native_args(Plugin,Params,0)

		return 0
	}

	return g_Towns
}

// the key of town number index (0-based, siege.ini order); returns the length written, 0 for no such town
public _ARP_H9_TownKey(Plugin,Params)
{
	if(Params != 3)
	{
		siege_native_args(Plugin,Params,3)

		return 0
	}

	new index = get_param(1),len = get_param(3)

	if(len > 0)
		set_string(2,"",len)

	if(index < 0 || index >= g_Towns || len < 1)
		return 0

	set_string(2,g_TKey[index],len)

	return min(strlen(g_TKey[index]),len)
}

// the display name of a town; returns the length written, 0 for no such town
public _ARP_H9_TownName(Plugin,Params)
{
	if(Params != 3)
	{
		siege_native_args(Plugin,Params,3)

		return 0
	}

	new town[16],t,len = get_param(3)

	get_string(1,town,15)
	t = siege_find(town)

	if(len > 0)
		set_string(2,"",len)

	if(t < 0 || len < 1)
		return 0

	set_string(2,g_TName[t],len)

	return min(strlen(g_TName[t]),len)
}

// the faction that holds the town: 1, 2 or 3 (1 for an unknown town, and for every town while the plugin idles)
public _ARP_H9_TownHolder(Plugin,Params)
{
	if(Params != 1)
	{
		siege_native_args(Plugin,Params,1)

		return ARP_H9_HOLDER_MSR
	}

	new town[16],t

	get_string(1,town,15)
	t = siege_find(town)

	if(t < 0 || siege_idle())
		return ARP_H9_HOLDER_MSR

	return g_Holder[t]
}

// the side that attacks the town, 0 while it is not in siege
public _ARP_H9_SiegeAttacker(Plugin,Params)
{
	if(Params != 1)
	{
		siege_native_args(Plugin,Params,1)

		return 0
	}

	new town[16],t

	get_string(1,town,15)
	t = siege_find(town)

	return t >= 0 && g_Open[t] && !siege_idle() ? siege_attacker(t) : 0
}

// the character key of the town's claimant, "" for none; returns its length
public _ARP_H9_TownClaimant(Plugin,Params)
{
	if(Params != 3)
	{
		siege_native_args(Plugin,Params,3)

		return 0
	}

	new town[16],t,len = get_param(3)

	get_string(1,town,15)
	t = siege_find(town)

	if(len > 0)
		set_string(2,"",len)

	if(t < 0 || len < 1 || siege_idle())
		return 0

	set_string(2,g_CKey[t],len)

	return min(strlen(g_CKey[t]),len)
}

// the slot of the town's claimant while he is in the game with his character loaded, else 0
public _ARP_H9_TownClaimantId(Plugin,Params)
{
	if(Params != 1)
	{
		siege_native_args(Plugin,Params,1)

		return 0
	}

	new town[16],t

	get_string(1,town,15)
	t = siege_find(town)

	if(t < 0 || siege_idle())
		return 0

	return g_CId[t]
}

// the town a property belongs to (property as the property natives take it, 1-based): writes its key and returns the town's index + 1; 0 when the property is in no town of siege.ini
public _ARP_H9_TownOfProperty(Plugin,Params)
{
	if(Params != 3)
	{
		siege_native_args(Plugin,Params,3)

		return 0
	}

	new property = get_param(1),len = get_param(3),name[SG_PROP],t

	if(len > 0)
		set_string(2,"",len)

	if(g_Towns < 1 || len < 1 || property < 1 || !ARP_ValidProperty(property))
		return 0

	ARP_PropertyGetInternalName(property,name,SG_PROP - 1)
	t = siege_town_of(name)

	if(t < 0)
		return 0

	set_string(2,g_TKey[t],len)

	return t + 1
}

// a player's hold on a console is about to start: 1 he may, 0 he may not and why[] says so
public _ARP_H9_SiegeMayClaim(Plugin,Params)
{
	if(Params != 4)
	{
		siege_native_args(Plugin,Params,4)

		return 0
	}

	new town[16],why[96],ok,len = get_param(4)

	get_string(2,town,15)
	ok = siege_mayclaim(get_param(1),siege_find(town),why,95)
	siege_nopct(why)

	if(len > 0)
		set_string(3,why,len)

	return ok
}

// a player's hold has filled: 1 the claim is accepted and being written, 0 refused (the player has been told why)
public _ARP_H9_SiegeClaim(Plugin,Params)
{
	if(Params != 2)
	{
		siege_native_args(Plugin,Params,2)

		return 0
	}

	new town[16]

	get_string(2,town,15)

	return siege_claim(get_param(1),town)
}

// an event or an administrator gives the town to a faction: 1 it is on its way to the database, 0 refused (logged)
public _ARP_H9_TownHand(Plugin,Params)
{
	if(Params != 3)
	{
		siege_native_args(Plugin,Params,3)

		return 0
	}

	new town[16],by[64],why[96],t

	get_string(1,town,15)
	get_string(3,by,63)
	t = siege_find(town)

	if(siege_hand(t,get_param(2),0,by,true,why,95,-1))
		return 1

	log_amx("[SIEGE] hand-over of %s to %d refused (asked by %s): %s",town,get_param(2),by,why)

	return 0
}

// ---------------------------------------------------------------------------------------------------------------------- the commands

// whether this is the server console: id 0, and on a listen server the host, whom ARP_CmdAccess counts as the console too
stock bool:siege_is_console(id)
	return id == 0 || (!is_dedicated_server() && id == 1)

// the server console always may; a player needs the ARP administrator's letter (ARP_CmdAccess) and, for a command that changes a siege, arp_h9_siege_cmd 1
stock bool:siege_gate(id,cid,bool:acts)
{
	if(!ARP_CmdAccess(id,cid,1))
		return false

	if(acts && !siege_is_console(id) && !get_pcvar_num(p_Cmd))
	{
		console_print(id,"[SIEGE] arp_h9_siege_cmd is 0: only the server console may start, end or hand over a siege.")

		return false
	}

	return true
}

// who ran a command, for the log
stock siege_who(id,out[],len)
{
	new name[33],authid[36]

	if(id < 1)
	{
		copy(out,len,"the server console")

		return
	}

	get_user_name(id,name,32)
	get_user_authid(id,authid,35)
	formatex(out,len,"%s<%d><%s>",name,get_user_userid(id),authid)
}

// the usage line of a command, with the keys of the map's towns
stock siege_usage(id,const cmd[],const rest[])
{
	new keys[48]

	for(new t;t < g_Towns;t++)
	{
		if(t)
			add(keys,47,"|")

		add(keys,47,g_TKey[t])
	}

	console_print(id,"[SIEGE] usage: %s <%s%s>%s",cmd,keys,equal(cmd,"arp_h9_siege_hand") ? "" : "|all",rest)
}

// a map with no towns (no siege.ini): the command is answered with the reason, and true
stock bool:siege_no_towns(id)
{
	new text[96]

	if(siege_idle() != 1)
		return false

	siege_idle_cmd_text(1,text,95)
	console_print(id,"[SIEGE] %s.",text)

	return true
}

// the towns a command's argument names: "all", "1" and "*" every town, else one town's key; false for anything else
stock bool:siege_arg_mask(const arg[],&mask)
{
	new t

	mask = 0

	if(equali(arg,"all") || equali(arg,"1") || equali(arg,"*"))
	{
		mask = (1 << g_Towns) - 1

		return g_Towns > 0
	}

	t = siege_find(arg)

	if(t < 0)
		return false

	mask = 1 << t

	return true
}

// arp_h9_siege_start <town|all> [minutes]
public CmdStart(id,level,cid)
{
	#pragma unused level

	if(!siege_gate(id,cid,true))
		return PLUGIN_HANDLED

	new arg[24],mins[12],cur[SG_TEXT],who[80],mask,minutes,idle = siege_idle(),started,t

	read_argv(1,arg,23)
	read_argv(2,mins,11)

	if(idle)
	{
		siege_idle_cmd_text(idle,cur,SG_TEXT - 1)
		console_print(id,"[SIEGE] %s.",cur)

		return PLUGIN_HANDLED
	}

	if(!siege_arg_mask(arg,mask) || (mins[0] && (!is_str_num(mins) || strlen(mins) > 4 || str_to_num(mins) < 0 || str_to_num(mins) > 1440)))
	{
		siege_usage(id,"arp_h9_siege_start"," [minutes 1 to 1440]")

		return PLUGIN_HANDLED
	}

	minutes = mins[0] ? str_to_num(mins) : 0

	siege_who(id,who,79)

	for(t = 0;t < g_Towns;t++)
	{
		if(!(mask & (1 << t)))
			continue

		if(!siege_start(t,minutes,"cmd"))
		{
			if(minutes)
				console_print(id,"[SIEGE] %s is already in siege; it now ends by itself in %d min.",g_TName[t],minutes)
			else
				console_print(id,"[SIEGE] %s is already in siege; it now has no timer.",g_TName[t])

			continue
		}

		started++

		if(minutes)
			console_print(id,"[SIEGE] %s is in siege now; it ends by itself in %d min.",g_TName[t],minutes)
		else
			console_print(id,"[SIEGE] %s is in siege now.",g_TName[t])
	}

	if(started)
		log_amx("[SIEGE] %s ran arp_h9_siege_start %s %s",who,arg,mins)

	return PLUGIN_HANDLED
}

// arp_h9_siege_end <town|all>
public CmdEnd(id,level,cid)
{
	#pragma unused level

	if(!siege_gate(id,cid,true))
		return PLUGIN_HANDLED

	new arg[24],cur[SG_TEXT],who[80],mask,ended,t

	if(siege_no_towns(id))
		return PLUGIN_HANDLED

	read_argv(1,arg,23)

	if(!siege_arg_mask(arg,mask))
	{
		siege_usage(id,"arp_h9_siege_end","")

		return PLUGIN_HANDLED
	}

	// the cvar first: the towns leave its text
	get_pcvar_string(p_Siege,cur,SG_TEXT - 1)
	siege_cvar_set(siege_parse(cur) & ~mask)

	siege_who(id,who,79)

	for(t = 0;t < g_Towns;t++)
	{
		if(!(mask & (1 << t)))
			continue

		if(siege_end(t,"admin"))
		{
			ended++
			console_print(id,"[SIEGE] %s: the siege is ended.",g_TName[t])
		}
		else
			console_print(id,"[SIEGE] %s is not in siege.",g_TName[t])
	}

	if(ended)
		log_amx("[SIEGE] %s ran arp_h9_siege_end %s",who,arg)

	return PLUGIN_HANDLED
}

// arp_h9_siege_status
public CmdStatus(id,level,cid)
{
	#pragma unused level

	if(!siege_gate(id,cid,false))
		return PLUGIN_HANDLED

	new idle = siege_idle(),text[SG_TEXT],claimant[96],when[96],Float:now = get_gametime(),secs,left

	if(idle)
	{
		siege_idle_cmd_text(idle,text,SG_TEXT - 1)
		console_print(id,"[SIEGE] idle: %s.",text)
	}

	for(new t;t < g_Towns;t++)
	{
		if(g_CKey[t][0])
			formatex(claimant,95,"%s (%s)",g_CName[t][0] ? g_CName[t] : "-",g_CKey[t])
		else
			copy(claimant,95,"-")

		siege_nopct(claimant)

		if(g_Open[t])
		{
			secs = floatround(now - g_OpenAt[t])

			if(g_Until[t] > 0.0)
			{
				left = floatround((g_Until[t] - now) / 60.0,floatround_ceil)
				formatex(when,95,"IN SIEGE by %s for %d s, %d min left",siege_word(siege_attacker(t)),secs,left > 0 ? left : 0)
			}
			else
				formatex(when,95,"IN SIEGE by %s for %d s",siege_word(siege_attacker(t)),secs)
		}
		else
			copy(when,95,"closed")

		console_print(id,"[SIEGE] %s %s: holder %s, claimant %s, %s",g_TKey[t],g_TName[t],siege_word(g_Holder[t]),claimant,when)
	}

	get_pcvar_string(p_Siege,text,SG_TEXT - 1)
	siege_nopct(text)
	console_print(id,"[SIEGE] arp_h9_siege ^"%s^"; arp_teamplay_on %d; database %s; %d log rows (read at the map start)",text,p_TeamsOn ? get_pcvar_num(p_TeamsOn) : 0,siege_db_can_write() ? "ok" : "cannot be written",g_LogRows)

	return PLUGIN_HANDLED
}

// arp_h9_siege_hand <town> <msr|ins|pro> [player]
public CmdHand(id,level,cid)
{
	#pragma unused level

	if(!siege_gate(id,cid,true))
		return PLUGIN_HANDLED

	if(!get_pcvar_num(p_Hand))
	{
		console_print(id,"[SIEGE] hand-over is off")

		return PLUGIN_HANDLED
	}

	new arg[24],fac[8],who[40],by[80],why[96],t,faction,target

	if(siege_no_towns(id))
		return PLUGIN_HANDLED

	read_argv(1,arg,23)
	read_argv(2,fac,7)
	read_argv(3,who,39)

	t = siege_find(arg)
	faction = siege_side_num(fac)

	if(t < 0 || !faction)
	{
		siege_usage(id,"arp_h9_siege_hand"," <msr|ins|pro|f<number>> [player]")

		return PLUGIN_HANDLED
	}

	if(who[0])
	{
		target = cmd_target(id,who,0)

		if(!target)
			return PLUGIN_HANDLED
	}

	siege_who(id,by,79)

	if(!siege_hand(t,faction,target,by,false,why,95,id))
	{
		siege_nopct(why)
		console_print(id,"[SIEGE] %s",why)

		return PLUGIN_HANDLED
	}

	// when the database answered at once the answer has been printed already
	if(g_Writing[t])
		console_print(id,"[SIEGE] %s: the hand-over to %s is on its way to the database.",g_TName[t],siege_word(faction))

	return PLUGIN_HANDLED
}
