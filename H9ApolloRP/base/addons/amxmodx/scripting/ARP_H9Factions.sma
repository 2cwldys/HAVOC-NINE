#include <amxmodx>
#include <amxmisc>
#include <engine>
#include <fakemeta>
#include <ApolloRP>
#include <ApolloRP_Chat>
#include <ApolloRP_H9Cfg>
#include <ApolloRP_H9Teams>
#include <ApolloRP_H9Cover>
#include <ApolloRP_H9Pay>
#include <ApolloRP_NPCs>
#include <ApolloRP_VGui>
#include <ApolloRP_H9Treasury>
#define ST_WHO "factions"
#include <ApolloRP_H9Store>

// H9: ARP_H9Factions -- factions that players make (docs\ARP_FACTIONS.txt): founding, ranks and their rights, invitations, the bank. /faction opens
// the faction window, or a menu in a game without it. Money is paid in and taken out at the banks and ATMs (ARP_H9_FactionBank).
//
// THE TEAM. All player-made factions share team 4 (ApolloRP_H9Teams.inc). This plugin tells the core who is in which (ARP_H9_FactionSet), and the core and ARP_TS put a
// member on the team while the job is none of the Republic's or the Insurrection's: those two stay built in and come first. The game library hears it too (h9_faction,
// reTS\dlls\h9_factions.cpp): on team 4 only members of one faction are teammates, and the scoreboard groups them by title.
//
// THE RANKS. Rank 0 is the leader's and there is one leader. The others have names and rights (FACTION_*) that the leader sets; nobody acts on who stands as high or
// higher. Who joins gets the lowest.
//
// THE PAY. The leader gives each rank a pay, the own one too, up to arp_h9_factions_pay. On payday (ARP_Salary) it goes from the faction's bank to the bank account of every
// member who is here and whose rank counts as the job (ARP_H9_RankPay), on top of the job's salary. A bank without the whole pay of a member pays that member nothing.
//
// THE PLAQUES. Who looks at a member reads the rank and the faction. The leader can hide it for all (F_HIDE), a member for himself (M_HIDE, an entry of /menu): then only
// members of the same faction read it, and everybody else the job and its side (ARP_H9_FactionHide). The scoreboard, the towns and the member's own HUD name it always.
//
// THE MODEL (arp_h9_faction_models). The leader chooses one player model of that list, or none (F_MODEL). Who dresses the faction's people asks H9Factions_Model:
// ARP_ForceModel for the members, the plugin that runs the bots of a siege for those.
//
// THE RELATIONS (arp_h9_factions_relations). Two factions, or a faction and the Republic or the Insurrection, are neutral, friends or at war: the part "relations".
//
// THE BOOKS are HAVOC 9's central ones on a central server (the last part of this file), else rows in ARP's SQLite database. Every change is one st_begin ... st_commit, made before memory's money is set (ApolloRP_H9Store.inc).

#pragma dynamic 32768

#if !defined H9VGUI_FACTION_PROTOCOL
	#define H9VGUI_FACTION_PROTOCOL 11  // the game draws the faction window and knows H9FacWin
#endif

#define FC_TASK 74411
#define FW_TASK 74500        // + player: the rest of a long list for a window; + MAX_PLAYERS + 1 + player: of who can be invited
#define FW_MSG 180           // the most bytes of one H9FacWin message
#define FW_RATE 8
#define FC_RANKS 6           // the most ranks of one faction, the leader's included
#define FC_RNAME 24
#define FC_PAGE 6
#define FC_LPAGE 5           // lines of the text menu's list of all factions
#define FC_INVITES 4         // the invitations one player can have open
#define FC_INVITE_SECS 300
#define FC_MEMBERS 100       // a faction is written again in one step when a write failed: that text holds this many
#define FC_BANK 2000000000
#define FC_PAY 1000000        // no arp_h9_factions_pay is more
#define FC_PAY_CENTRAL 30000 // the most the central database takes, as h9web's
#define FC_PAID 24           // the members one change pays: its text holds them with what else changed on them
#define FC_CENTRAL 100000    // the central database's factions have numbers above it
#define FC_LIST 256          // the most factions a window's list has, as the game's
#define FC_LIST_SECS 60      // the central list is asked for again when it is older
#define FC_MODELS 24         // the most models a leader can choose from
#define FC_KNOWN 250         // the most a renew names, as h9web's

enum { B_WAIT = 0, B_LOCAL, B_CENTRAL }

enum _:FAC
{
	F_NUM,                   // its number: never used again
	F_NAME[28],
	F_BANK,
	F_RANKS,                 // how many ranks
	F_RIGHTS[FC_RANKS],
	F_PAY[FC_RANKS],         // what each gets on payday
	F_RNAMES[FC_RANKS * FC_RNAME],
	F_HIDE,                  // 1: not on the members' plaques, for who is not one
	F_MODEL[32],             // the player model of its people, a folder of models\player; empty: none
	F_RESAVE,                // a commit with it failed
	F_REV                    // the central database's rev of it
}

enum _:MEM
{
	M_FAC,
	M_KEY[36],
	M_NAME[32],
	M_RANK,
	M_HIDE                   // 1: he has hidden it on his own plaque
}

// a line of the list of all factions
enum _:ROW
{
	R_NUM,
	R_COUNT,                 // its members
	R_HERE,                  // those in this game
	R_NAME[28],
	R_LEADER[32]
}

// What two sides are to each other, when they are not plain neutral. A side: ARP_H9_SideOf
enum _:REL
{
	RL_A,                    // the lower number
	RL_B,
	RL_STATE,                // H9_RELASK_*
	RL_ASKED                 // the side that waits for the other's answer: to be friends, or in a war for peace; 0 for none
}

enum { RA_WAR = 0, RA_FRIENDS, RA_PEACE, RA_END, RA_ACCEPT, RA_REFUSE }
new const g_RelAct[][] = {"war","friends","peace","end","accept","refuse"}

enum
{
	A_NONE = 0,
	A_EXIT,
	A_MAIN,
	A_ALL,
	A_PREV,
	A_NEXT,
	A_PICK,
	A_FOUND,
	A_FOUND_YES,
	A_JOIN,
	A_JOIN_YES,
	A_MEMBERS,
	A_INVITE,
	A_IN,
	A_OUT,
	A_RANKS,
	A_LEAVE,
	A_LEAVE_YES,
	A_DISSOLVE,
	A_UP,
	A_DOWN,
	A_DISMISS,
	A_LEADER,
	A_LEADER_YES,
	A_RIGHT,
	A_RNAME,
	A_RNEW,
	A_RDEL,
	A_RPAY,
	A_WAGE,
	A_PLAQUE,
	A_MODELS,
	A_MODEL,
	A_SELF,
	A_RELS,
	A_SIDE,                 // the members of the Republic or the Insurrection, for its officers (ARP_H9Ranks)
	A_REL,
	A_RELWAR,
	A_RELWAR_YES,
	A_TREAS,                // the tax rates of the towns the faction holds (ARP_H9Treasury)
	A_TIN,                  // a town's treasury into the faction's bank, on the central books (H9Factions_Treasury)
	A_TOUT                  // the faction's bank into a town's treasury, on the central books
}

enum
{
	L_MEMBERS = 1,
	L_INVITE,
	L_RANKS,
	L_ALL,
	L_RELS,
	L_MODELS
}

new const g_RightName[FACTION_RIGHTS][] = {"Invite people","Promote and dismiss","Take money from the bank","Use the faction's ships","Leader's rooms in our towns"}

new p_On
new p_Fee
new p_Pay
new p_Window
new p_Rel
new p_Models
new p_Central
new p_Lib                                        // h9_factions, 0 with a game library that does not know them
new bool:g_Up

new Array:g_Facs                                 // FAC
new Array:g_Mems                                 // MEM
new g_Next = 1
new g_Books                                      // B_*: where the factions of this map are kept
new Array:g_FacsOwn                              // g_Facs and g_Mems are these, this server's own,
new Array:g_MemsOwn
new Array:g_FacsC                                // or these, the central ones
new Array:g_MemsC
new Array:g_Rels                                 // REL: the relations in use, these or those
new Array:g_RelsOwn
new Array:g_RelsC
new Array:g_InRels                               // those of the faction that is coming in: RL_A the other side
new bool:g_RelsIn                                // it names them
new bool:g_RelsGiven                             // the central database knows relations
new g_Model[FC_MODELS][32]                       // the models a leader can choose: those of arp_h9_faction_models that this map has loaded
new g_ModelNum
new bool:g_ModelGiven                            // the central database knows models
new bool:g_RelResave                             // a commit with one failed
new Array:g_Unknown                              // central numbers that were asked for and are not known yet
new Array:g_Dead                                 // and those that are no more
new bool:g_Fresh                                 // the central database is to be asked soon
new g_InFac[FAC]                                 // the one that is coming in
new Array:g_All                                  // ROW: all factions, as the central database listed them last
new Array:g_AllIn                                // the list that is coming in
new g_AllNum                                     // how many there are: more than it lists at once
new g_AllAt                                      // when the list came, and when it was asked for
new g_AllAsk
new bool:g_AllNo                                 // it cannot be had: the list is what is known here
new Array:g_Rows                                 // ROW: the list as it is shown, with who is here
new Float:g_RowsAt = -9.0
new g_RowsNum
new g_RowsSum
// the sides that are always there, by team from 1: their members are whoever has a job of theirs, and the leader is only a title
new const g_SideName[][] = {"Middle Sea Republic","Insurgency"}
new const g_SideLeader[][] = {"Lord Commander","Dissident Leader"}
new g_SideHere[sizeof(g_SideName)] = {-1,...}    // the players of each in this game; -1: without team play nobody has a side
new bool:g_Ready[MAX_PLAYERS + 1]                // ARP has loaded him
new g_Wait[MAX_PLAYERS + 1]                      // what he did (A_*), until the central database answers
new g_WaitAt[MAX_PLAYERS + 1]
new g_WText[MAX_PLAYERS + 1][32]
new g_WNum[MAX_PLAYERS + 1]
new bool:g_Due[MAX_PLAYERS + 1]                  // it is his payday
new g_ShortAt[MAX_PLAYERS + 1] = {-1,...}        // he was told that the bank cannot pay him, and what it had; -1: not told
new g_LeadAt[MAX_PLAYERS + 1] = {-1,...}         // the same for the leader, about the members

new g_Was[MAX_PLAYERS + 1][36]                   // the key of the character he played last in this stay
new g_In[MAX_PLAYERS + 1]                        // what the core and the game were last told of a player
new g_InRights[MAX_PLAYERS + 1]
new g_Inv[MAX_PLAYERS + 1][FC_INVITES]           // the numbers of the factions that invite
new g_InvTill[MAX_PLAYERS + 1][FC_INVITES]
new g_CentralAt[MAX_PLAYERS + 1]

new g_MAct[MAX_PLAYERS + 1][10]
new g_MArg[MAX_PLAYERS + 1][10]
new g_MFac[MAX_PLAYERS + 1]                      // the faction the menu is about
new g_MKey[MAX_PLAYERS + 1][36]                  // the member it is about
new g_MRank[MAX_PLAYERS + 1]
new g_MSide[MAX_PLAYERS + 1]                     // the side whose relation it is about, and the relation that was shown
new g_MWas[MAX_PLAYERS + 1]
new g_MName2[MAX_PLAYERS + 1][28]                // the name typed for a new faction
new g_List[MAX_PLAYERS + 1]
new g_LPage[MAX_PLAYERS + 1]
new g_Ask[MAX_PLAYERS + 1]
new g_Term[MAX_PLAYERS + 1]                      // the bank or ATM he is at
new g_MsgFac                                     // H9FacWin
new bool:g_Win[MAX_PLAYERS + 1]                  // his faction window is open
new bool:g_WUp[MAX_PLAYERS + 1]                  // it comes up with the next DONE
new g_WHead[MAX_PLAYERS + 1]                     // what was sent last, as sums: HEAD, RANK and INVITES,
new g_WMems[MAX_PLAYERS + 1]                     // and MEMBERS
new g_WParts[MAX_PLAYERS + 1]
new g_WFrom[MAX_PLAYERS + 1] = {-1,...}          // the place in g_Mems where a list that is on its way goes on
new g_WRow[MAX_PLAYERS + 1] = {-1,...}           // the line where the list of all factions goes on
new g_WRows[MAX_PLAYERS + 1]                     // the list that was sent last, as a sum
new g_WSides[MAX_PLAYERS + 1]                    // and the sides above it
new Float:g_WRowsAt[MAX_PLAYERS + 1]
new g_WRel[MAX_PLAYERS + 1] = {-1,...}           // the place in g_Rels where the relations go on
new g_WRels[MAX_PLAYERS + 1]                     // those that were sent last, as a sum; 1 is none
new g_WModels[MAX_PLAYERS + 1] = {1,...}         // the models that were sent last, as a sum; 1 is none
new g_WPeople[MAX_PLAYERS + 1]                   // the player where a list of who can be invited goes on
new Float:g_WTok[MAX_PLAYERS + 1]
new Float:g_WTokAt[MAX_PLAYERS + 1]
new Trie:g_WWho                                  // a member's key to his number
new Array:g_WKeys
new g_WB[FW_MSG + 4]
new g_WLen
new g_WSum
new g_MText[1024]
new g_MLen
new g_MKeys
new g_MRow
new const g_MName[] = "ARP_H9Factions"

// ---------------------------------------------------------------------------------------------------------------------- the plugin

public plugin_precache()
{
	arpvgui_precache()
	g_MsgFac = engfunc(EngFunc_RegUserMsg,"H9FacWin",-1)
}

public ARP_Init()
{
	ARP_RegisterPlugin("Factions",ARP_VERSION,"H9","Factions that players make, with ranks, invitations and a bank")

	// the core has registered arp_h9_factions; arp.cfg is executed only after this, so the switch is read from the file
	p_On = register_cvar("arp_h9_factions","0")
	p_Fee = register_cvar("arp_h9_factions_fee","100000")
	p_Pay = register_cvar("arp_h9_factions_pay","0")
	p_Window = register_cvar("arp_h9_faction_window","0")
	p_Rel = register_cvar("arp_h9_factions_relations","0")
	p_Models = register_cvar("arp_h9_faction_models","")

	if(!h9_cfg_num("arp_h9_factions",0))
		return

	new Handle:conn
	if(!st_open(conn))
	{
		log_amx("[ARP] factions: there are none on this server: %s",g_StErr)
		return
	}

	new bool:read = fc_read(conn)
	SQL_FreeHandle(conn)
	if(!read)
	{
		log_amx("[ARP] factions: they could not be read, so there are none until the next map: %s",g_StErr)
		return
	}
	g_FacsOwn = g_Facs
	g_MemsOwn = g_Mems
	g_RelsOwn = g_Rels
	g_RelsC = ArrayCreate(REL)
	g_InRels = ArrayCreate(REL)
	g_FacsC = ArrayCreate(FAC)
	g_MemsC = ArrayCreate(MEM)
	g_Unknown = ArrayCreate()
	g_Dead = ArrayCreate()
	g_WWho = TrieCreate()
	g_WKeys = ArrayCreate(36)
	g_All = ArrayCreate(ROW)
	g_AllIn = ArrayCreate(ROW)
	g_Rows = ArrayCreate(ROW)

	ARP_RegisterEvent("Player_Ready","EventReady")
	ARP_RegisterEvent("Player_Save","EventSave")
	ARP_RegisterEvent("HUD_Render","EventHud")
	ARP_RegisterEvent("Menu_Display","EventMenu")
	ARP_RegisterChat("/faction","CmdFaction","- all factions, your own with its people and ranks, or creating one")

	g_Up = true
	models_load()
}

// A folder's name and nothing else: it goes into a path, a database and every player's game
bool:model_ok(const name[])
{
	new n
	for(;name[n];n++)
		if(n > 30 || (!isalnum(name[n]) && name[n] != '_' && name[n] != '-'))
			return false

	return n > 0
}

// The place of a model in the list, or -1
model_at(const name[])
{
	for(new k;k < g_ModelNum;k++)
		if(equali(name,g_Model[k]))
			return k

	return -1
}

// The list, loaded with the map. arp.cfg is read as a file, since the cvar is not set yet on a server's first map. The game library builds a player model's path in 64 bytes.
models_load()
{
	static list[1024],rest[1024]
	new name[64],path[96]
	get_pcvar_string(p_Models,list,charsmax(list))
	h9_cfg_text("arp_h9_faction_models",list,charsmax(list))
	while(list[0])
	{
		strtok(list,name,charsmax(name),rest,charsmax(rest),';',1)
		copy(list,charsmax(list),rest)
		trim(name)
		if(!name[0] || model_at(name) >= 0)
			continue
		if(g_ModelNum >= FC_MODELS)
		{
			log_amx("[ARP] factions: arp_h9_faction_models has more than %d models: the rest cannot be chosen.",FC_MODELS)
			return
		}
		if(!model_ok(name) || formatex(path,charsmax(path),"models/player/%s/%s.mdl",name,name) > 63 || !file_exists(path,true))
		{
			log_amx("[ARP] factions: the model %s of arp_h9_faction_models is not installed, or its name is too long or has other signs than letters, digits, _ and -: it cannot be chosen.",name)
			continue
		}
		precache_model(path)
		copy(g_Model[g_ModelNum++],charsmax(g_Model[]),name)
	}
}

// Whether this map has models to choose from; the cvar emptied later switches them off
bool:models_here()
{
	new text[2]

	return g_ModelNum > 0 && get_pcvar_string(p_Models,text,1) > 0
}

// and whether the books in use can keep one
bool:models_on()
	return models_here() && (!g_StCentral || g_ModelGiven)

public plugin_init()
{
	arpvgui_init("arpfaction")
	register_srvcmd("arp_h9_faction","CmdAdmin")
	register_concmd("arp_h9_relation","CmdRelation",_,"<1 Republic|2 Insurgency> <faction> <war|friends|peace|end|accept|refuse> - what these two are to a faction that players made")

	if(!g_Up)
		return

	st_order()
	p_Lib = cvar_exists("h9_factions") ? get_cvar_pointer("h9_factions") : 0
	p_Central = cvar_exists("arp_h9_central") ? get_cvar_pointer("arp_h9_central") : 0

	register_menucmd(register_menuid(g_MName),1023,"MenuKey")
	register_clcmd("arp_faction_name","CmdText")
	register_clcmd("arp_faction_in","CmdText")
	register_clcmd("arp_faction_out","CmdText")
	register_clcmd("arp_faction_rank","CmdText")
	register_clcmd("arp_faction_pay","CmdText")
	register_clcmd("arp_faction_end","CmdText")
	register_clcmd("h9fac","CmdWin")

	set_task(1.0,"fc_tick",FC_TASK,_,_,"b")
}

public ARP_Error(const Reason[])
{
	#pragma unused Reason

	remove_task(FC_TASK)
	pause("d")
}

// The table has this column, with its default in the rows of before. False: it could not be seen or made
bool:fc_column(Handle:conn,const table[],const name[],const type[] = "INTEGER NOT NULL DEFAULT 0")
{
	new text[128],column[16],bool:there
	formatex(text,charsmax(text),"PRAGMA table_info(%s)",table)
	new Handle:q = st_now(conn,text)
	if(q == Empty_Handle)
		return false
	while(SQL_MoreResults(q))
	{
		SQL_ReadResult(q,1,column,charsmax(column))
		if(equal(column,name))
			there = true
		SQL_NextRow(q)
	}
	SQL_FreeHandle(q)
	if(there)
		return true

	formatex(text,charsmax(text),"ALTER TABLE %s ADD COLUMN %s %s",table,name,type)
	q = st_now(conn,text)
	if(q == Empty_Handle)
		return false
	SQL_FreeHandle(q)

	return true
}

// The tables, every faction, its ranks and its members. False: the read failed, and nothing may be written.
bool:fc_read(Handle:conn)
{
	new const tables[][] =
	{
		"CREATE TABLE IF NOT EXISTS arp_h9_factions (id INTEGER PRIMARY KEY,name TEXT NOT NULL,bank INTEGER NOT NULL,gone INTEGER NOT NULL,hidden INTEGER NOT NULL DEFAULT 0,model TEXT NOT NULL DEFAULT '')",
		"CREATE TABLE IF NOT EXISTS arp_h9_faction_ranks (faction INTEGER NOT NULL,pos INTEGER NOT NULL,name TEXT NOT NULL,rights INTEGER NOT NULL,pay INTEGER NOT NULL DEFAULT 0,PRIMARY KEY(faction,pos))",
		"CREATE TABLE IF NOT EXISTS arp_h9_faction_members (member TEXT PRIMARY KEY,faction INTEGER NOT NULL,name TEXT NOT NULL,rank INTEGER NOT NULL,hidden INTEGER NOT NULL DEFAULT 0)",
		"CREATE TABLE IF NOT EXISTS arp_h9_faction_log (at INTEGER NOT NULL,faction INTEGER NOT NULL,who TEXT NOT NULL,what TEXT NOT NULL)",
		"CREATE TABLE IF NOT EXISTS arp_h9_faction_relations (a INTEGER NOT NULL,b INTEGER NOT NULL,state INTEGER NOT NULL,asked INTEGER NOT NULL DEFAULT 0,PRIMARY KEY(a,b))"
	}

	new Handle:q
	for(new t;t < sizeof(tables);t++)
	{
		q = st_now(conn,tables[t])
		if(q == Empty_Handle)
			return false
		SQL_FreeHandle(q)
	}

	// an older table gets the columns it does not have
	if(!fc_column(conn,"arp_h9_faction_ranks","pay") || !fc_column(conn,"arp_h9_factions","hidden") || !fc_column(conn,"arp_h9_faction_members","hidden") ||
		!fc_column(conn,"arp_h9_factions","model","TEXT NOT NULL DEFAULT ''"))
		return false

	g_Facs = ArrayCreate(FAC)
	g_Mems = ArrayCreate(MEM)
	g_Rels = ArrayCreate(REL)

	q = st_now(conn,"SELECT id,name,bank,gone,hidden,model FROM arp_h9_factions ORDER BY id")
	if(q == Empty_Handle)
		return false
	while(SQL_MoreResults(q))
	{
		new f[FAC]
		f[F_NUM] = SQL_ReadResult(q,0)
		SQL_ReadResult(q,1,f[F_NAME],charsmax(f[F_NAME]))
		f[F_BANK] = SQL_ReadResult(q,2)
		f[F_HIDE] = SQL_ReadResult(q,4) ? 1 : 0
		SQL_ReadResult(q,5,f[F_MODEL],charsmax(f[F_MODEL]))
		if(!model_ok(f[F_MODEL]))
			f[F_MODEL][0] = 0
		g_Next = max(g_Next,f[F_NUM] + 1)
		if(!SQL_ReadResult(q,3))
			ArrayPushArray(g_Facs,f)
		SQL_NextRow(q)
	}
	SQL_FreeHandle(q)

	q = st_now(conn,"SELECT faction,pos,name,rights,pay FROM arp_h9_faction_ranks ORDER BY faction,pos")
	if(q == Empty_Handle)
		return false
	while(SQL_MoreResults(q))
	{
		new f[FAC],i = fac_find(SQL_ReadResult(q,0)),pos = SQL_ReadResult(q,1)
		if(i >= 0 && pos >= 0 && pos < FC_RANKS)
		{
			ArrayGetArray(g_Facs,i,f)
			SQL_ReadResult(q,2,f[F_RNAMES + pos * FC_RNAME],FC_RNAME - 1)
			f[F_RIGHTS + pos] = SQL_ReadResult(q,3) & FACTION_ALL
			f[F_PAY + pos] = clamp(SQL_ReadResult(q,4),0,FC_PAY)
			f[F_RANKS] = max(f[F_RANKS],pos + 1)
			ArraySetArray(g_Facs,i,f)
		}
		SQL_NextRow(q)
	}
	SQL_FreeHandle(q)

	q = st_now(conn,"SELECT member,faction,name,rank,hidden FROM arp_h9_faction_members ORDER BY faction,rank,name")
	if(q == Empty_Handle)
		return false
	while(SQL_MoreResults(q))
	{
		new m[MEM]
		SQL_ReadResult(q,0,m[M_KEY],charsmax(m[M_KEY]))
		m[M_FAC] = SQL_ReadResult(q,1)
		SQL_ReadResult(q,2,m[M_NAME],charsmax(m[M_NAME]))
		m[M_RANK] = SQL_ReadResult(q,3)
		m[M_HIDE] = SQL_ReadResult(q,4) ? 1 : 0

		new i = fac_find(m[M_FAC])
		if(i >= 0)
		{
			m[M_RANK] = clamp(m[M_RANK],0,max(1,ArrayGetCell(g_Facs,i,F_RANKS) - 1))
			ArrayPushArray(g_Mems,m)
		}
		SQL_NextRow(q)
	}
	SQL_FreeHandle(q)

	q = st_now(conn,"SELECT a,b,state,asked FROM arp_h9_faction_relations ORDER BY a,b")
	if(q == Empty_Handle)
		return false
	while(SQL_MoreResults(q))
	{
		new a = SQL_ReadResult(q,0),b = SQL_ReadResult(q,1),stand = SQL_ReadResult(q,2),asked = SQL_ReadResult(q,3)
		if(a >= 1 && a < b && b > ARP_H9_SIDE_BASE && fac_find(b - ARP_H9_SIDE_BASE) >= 0 && (a <= sizeof(g_SideName) || fac_find(a - ARP_H9_SIDE_BASE) >= 0))
			rel_set(a,b,clamp(stand,H9_RELASK_NEUTRAL,H9_RELASK_WAR),asked == a || asked == b ? asked : 0)
		SQL_NextRow(q)
	}
	SQL_FreeHandle(q)

	return true
}

// ---------------------------------------------------------------------------------------------------------------------- players

public client_putinserver(id)
{
	if(id < 1 || id > MAX_PLAYERS)
		return

	st_gone(id)
	g_Ready[id] = false
	g_Was[id][0] = 0
	g_Wait[id] = A_NONE
	pay_forget(id)
	g_In[id] = 0
	g_InRights[id] = 0
	g_Ask[id] = A_NONE
	g_MFac[id] = 0
	g_CentralAt[id] = 0
	g_Term[id] = 0
	g_WTok[id] = 0.0
	g_WTokAt[id] = 0.0
	win_close(id,false)
	arrayset(g_Inv[id],0,FC_INVITES)
	arrayset(g_MAct[id],A_NONE,10)
}

public EventReady(Name[],Data[],Len)
{
	#pragma unused Name,Len

	new id = Data[0]
	if(id < 1 || id > MAX_PLAYERS || !is_user_connected(id))
		return PLUGIN_CONTINUE

	// a central character comes from ARP_H9Central instead (H9Factions_Ready)
	g_Ready[id] = true
	if(g_Books != B_LOCAL)
		return PLUGIN_CONTINUE

	new key[36]
	ARP_GetUserKey(id,key,35)
	if(g_StKnown[id] && !equali(key,g_StKey[id]))
		char_out(id)
	st_loaded(id)
	char_in(id)

	// the name a member is listed with while away is the one last seen
	new i = mem_find(g_StKey[id])
	if(g_StKnown[id] && i >= 0)
	{
		new m[MEM],name[32]
		ArrayGetArray(g_Mems,i,m)
		get_user_name(id,name,31)
		clean_text(name)
		if(!equal(name,m[M_NAME]))
		{
			copy(m[M_NAME],charsmax(m[M_NAME]),name)
			ArraySetArray(g_Mems,i,m)
			st_begin()
			st_mem(m)
			st_commit()
		}
	}
	tell(id)

	return PLUGIN_CONTINUE
}

// The character in play is let go: nothing that was open or asked is another one's
char_out(id)
{
	g_StKnown[id] = false
	g_StKey[id][0] = 0
	g_Wait[id] = A_NONE
	g_Ask[id] = A_NONE
	pay_forget(id)
	g_Term[id] = 0
	g_MFac[id] = 0
	g_MName2[id][0] = 0
	g_MKey[id][0] = 0
	arrayset(g_MAct[id],A_NONE,10)
	win_close(id,true)
	if(is_user_connected(id))
		tell(id)
}

// g_StKey is the key of the one in play now. An invitation is the character's it was made to.
char_in(id)
{
	if(equali(g_Was[id],g_StKey[id]))
		return

	copy(g_Was[id],charsmax(g_Was[]),g_StKey[id])
	arrayset(g_Inv[id],0,FC_INVITES)
	arrayset(g_InvTill[id],0,FC_INVITES)
}

// Whether a character of his is in play. Between two of this server's characters ARP has none loaded
bool:char_here(id)
{
	if(g_StKnown[id] && !g_StCentral && g_Books == B_LOCAL && !ARP_PlayerReady(id))
		char_out(id)

	return g_StKnown[id]
}

public EventSave(Name[],Data[],Len)
{
	#pragma unused Name,Len

	if(Data[0] >= 1 && Data[0] <= MAX_PLAYERS)
		st_saving(Data[0])

	return PLUGIN_CONTINUE
}

// The faction under the player's own lines of the HUD, unless his Job line names it (ARP_H9_JobShown: the rank and the title)
public EventHud(Name[],Data[],Len)
{
	#pragma unused Name,Len

	new id = Data[0]
	if(Data[1] != HUD_PRIM || id < 1 || id > MAX_PLAYERS || !g_In[id] || !is_user_alive(id) || !ARP_PlayerReady(id))
		return

	new i = fac_find(g_In[id]),m = mem_find(g_StKey[id])
	if(i < 0 || m < 0)
		return

	new job[64]
	if(ARP_H9_JobShown(id,job,charsmax(job)))
		return

	new f[FAC]
	ArrayGetArray(g_Facs,i,f)
	ARP_AddHudItem(id,HUD_PRIM,0,"Faction: %s (%s)",f[F_NAME],f[F_RNAMES + ArrayGetCell(g_Mems,m,M_RANK) * FC_RNAME])
}

// The core asks for a title
public ARP_H9_FactionAsk(num,title[],len)
{
	if(!g_Up)
		return 0

	new i = fac_find(num)
	if(i < 0)
		return title_other(num,title,len)

	new f[FAC]
	ArrayGetArray(g_Facs,i,f)

	return copy(title,len - 1,f[F_NAME])
}

// The core and the game library hear what a player is a member of, when that changed
tell(id)
{
	new num,rights,rank,f[FAC],i = -1,m = g_StKnown[id] ? mem_find(g_StKey[id]) : -1
	if(m >= 0)
	{
		num = ArrayGetCell(g_Mems,m,M_FAC)
		i = fac_find(num)
		if(i < 0)
			num = 0
		else
		{
			ArrayGetArray(g_Facs,i,f)
			rank = clamp(ArrayGetCell(g_Mems,m,M_RANK),0,FC_RANKS - 1)
			rights = rank_rights(f,rank)
		}
	}

	// dismissed, or the faction is no more; who did it himself hears it with the answer
	if(g_StCentral && g_In[id] && !num && g_StKnown[id] && g_Wait[id] != A_LEAVE_YES && g_Wait[id] != A_DISSOLVE)
		say(id,"You are no longer in your faction.")

	if(num != g_In[id] && p_Lib)
	{
		if(num)
			server_cmd("h9_faction %d %d ^"%s^"",id,num,f[F_NAME])
		else
			server_cmd("h9_faction %d 0",id)
	}
	if(num != g_In[id] || rights != g_InRights[id])
		ARP_H9_FactionSet(id,num,rights)
	if(num)
	{
		ARP_H9_FactionRank(id,f[F_RNAMES + rank * FC_RNAME],rank_pay(f,rank))
		ARP_H9_FactionHide(id,f[F_HIDE] || ArrayGetCell(g_Mems,m,M_HIDE))
	}

	g_In[id] = num
	g_InRights[id] = rights
}

tell_all()
{
	for(new id = 1;id <= MAX_PLAYERS;id++)
		if(g_StKnown[id] && is_user_connected(id))
			tell(id)
}

public fc_tick()
{
	new now = get_systime()
	books_look()
	pay_tick()
	for(new id = 1;id <= MAX_PLAYERS;id++)
		if(g_StKnown[id] && is_user_connected(id) && char_here(id) && g_Win[id])
			win_look(id)
		else if(g_Win[id])
			win_close(id,true)
	if(g_StCentral)
	{
		if(g_Fresh)
		{
			g_Fresh = false
			books_fresh()
		}
		for(new id = 1;id <= MAX_PLAYERS;id++)
			if(g_Wait[id] && g_WaitAt[id] && now >= g_WaitAt[id] && is_user_connected(id))
			{
				g_WaitAt[id] = 0
				say(id,"HAVOC 9's database does not answer. It is done as soon as it does.")
			}
		return
	}

	for(new id = 1;id <= MAX_PLAYERS;id++)
		if(g_CentralAt[id] && now >= g_CentralAt[id])
		{
			g_CentralAt[id] = 0
			if(st_here(id))
				ARP_SaveUser(id)
		}

	static next
	if(g_StOut || now < next)
		return

	// what a failed commit left unwritten, one faction or player at a time
	for(new i = ArraySize(g_Facs) - 1;i >= 0;i--)
		if(ArrayGetCell(g_Facs,i,F_RESAVE))
		{
			new num = ArrayGetCell(g_Facs,i,F_NUM),m[MEM]
			next = now + 5
			ArraySetCell(g_Facs,i,0,F_RESAVE)
			st_begin()
			st_fac(i)
			st_add("DELETE FROM arp_h9_faction_members WHERE faction=%d;",num)
			for(new k = ArraySize(g_Mems) - 1;k >= 0;k--)
			{
				ArrayGetArray(g_Mems,k,m)
				if(m[M_FAC] == num)
					st_mem(m)
			}
			st_commit()
			return
		}

	if(g_RelResave)
	{
		next = now + 5
		g_RelResave = false
		st_rels()
		return
	}

	if(st_retry())
		next = now + 5
}

// A central character is sent within a few seconds of a change of money
central_soon(id)
{
	if(!g_CentralAt[id] && p_Central && get_pcvar_num(p_Central))
		g_CentralAt[id] = get_systime() + 3
}

// ---------------------------------------------------------------------------------------------------------------------- small things

clean_text(text[])
{
	for(new i;text[i];i++)
		if(text[i] == '%' || text[i] == '\' || text[i] == '"' || text[i] == '|' || (text[i] > 0 && text[i] < 32))
			text[i] = '?'
}

say(id,const fmt[],any:...)
{
	static text[192]
	new len = copy(text,charsmax(text),"[ARP] ")
	vformat(text[len],charsmax(text) - len,fmt,3)
	for(new i;text[i];i++)
		if(text[i] == '%')
			text[i] = '?'
	client_print(id,print_chat,"%s",text)
	win_note(id,text[len])
}

// To every member who is here
say_fac(num,const fmt[],any:...)
{
	static text[160]
	vformat(text,charsmax(text),fmt,3)
	for(new id = 1;id <= MAX_PLAYERS;id++)
		if(g_In[id] == num && is_user_connected(id))
			say(id,"%s",text)
}

// A name as typed: letters, digits and a few signs, least to most characters, single spaces. False: it is not one.
bool:name_ok(const typed[],out[],least,most)
{
	new n,bool:space
	for(new i;typed[i];i++)
	{
		new c = typed[i]
		if((c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == '-' || c == 39 || c == '.' || c == '&')
		{
			if(space && n && n < most)
				out[n++] = ' '
			space = false
			if(n >= most)
				return false
			out[n++] = c
		}
		else if(c == ' ')
			space = true
		else
			return false
	}
	out[n] = 0

	return n >= least
}

// A title nobody else has: no other faction's and no built-in side's
bool:title_free(const name[],except)
{
	new const taken[][] = {"Middle Sea Republic","Insurrection","Proletarian","Proletarians","Factions","Insurgency","Civilian","Administration","Ministry of Defense","Medical Division",
		"Labor Protection","Consolidated Labor Protection","Insurgent Headquarters"}
	for(new i;i < sizeof(taken);i++)
		if(equali(name,taken[i]))
			return false

	for(new i = ArraySize(g_Facs) - 1;i >= 0;i--)
	{
		new f[FAC]
		ArrayGetArray(g_Facs,i,f)
		if(f[F_NUM] != except && equali(f[F_NAME],name))
			return false
	}

	return true
}

// What a payment of amount leaves: the bank account first, then the wallet. False: there is not enough.
bool:can_pay(id,amount,&bank,&wallet)
{
	bank = ARP_GetUserBank(id)
	wallet = ARP_GetUserWallet(id)

	if(amount < 0 || max(bank,0) + max(wallet,0) < amount || max(bank,0) + max(wallet,0) < 0)
		return false

	new part = min(max(bank,0),amount)
	bank -= part
	wallet -= amount - part

	return true
}

fac_find(num)
{
	if(num > 0)
		for(new i = ArraySize(g_Facs) - 1;i >= 0;i--)
			if(ArrayGetCell(g_Facs,i,F_NUM) == num)
				return i

	return -1
}

mem_find(const key[])
{
	if(!key[0])
		return -1

	new m[MEM]
	for(new i = ArraySize(g_Mems) - 1;i >= 0;i--)
	{
		ArrayGetArray(g_Mems,i,m)
		if(equali(m[M_KEY],key))
			return i
	}

	return -1
}

mem_count(num)
{
	new n
	for(new i = ArraySize(g_Mems) - 1;i >= 0;i--)
		if(ArrayGetCell(g_Mems,i,M_FAC) == num)
			n++

	return n
}

player_of(const key[])
{
	for(new id = 1;id <= MAX_PLAYERS;id++)
		if(g_StKnown[id] && is_user_connected(id) && equali(key,g_StKey[id]))
			return id

	return 0
}

rank_rights(const f[FAC],rank)
	return rank == 0 ? FACTION_ALL : (rank > 0 && rank < f[F_RANKS] ? f[F_RIGHTS + rank] & FACTION_ALL : 0)

// The most a rank can be given for a payday; 0: no rank is paid on this server
pay_most()
	return clamp(get_pcvar_num(p_Pay),0,g_StCentral ? FC_PAY_CENTRAL : FC_PAY)

// What a rank pays here. The central database pays what it has; this server's own factions never more than the most of today
rank_pay(const f[FAC],rank)
{
	new most = pay_most()
	if(!most || rank < 0 || rank >= f[F_RANKS])
		return 0

	return g_StCentral ? f[F_PAY + rank] : min(f[F_PAY + rank],most)
}

// The player's own faction, rank and rights, read again at every step: the place in g_Facs, or -1 after saying so
mine(id,f[FAC],&rank,&rights)
{
	new m = mem_find(g_StKey[id]),i = m < 0 ? -1 : fac_find(ArrayGetCell(g_Mems,m,M_FAC))
	if(i < 0)
	{
		say(id,"You are in no faction.")
		return -1
	}

	ArrayGetArray(g_Facs,i,f)
	rank = ArrayGetCell(g_Mems,m,M_RANK)
	rights = rank_rights(f,rank)

	return i
}

// The side that comes before a faction: 1 or 2 when the job is the Republic's or the Insurrection's, else 0
built_in(id)
{
	new team = ARP_H9_TeamOf(id)

	return team == ARP_H9_TEAM_MSR || team == ARP_H9_TEAM_INSURRECTION ? team : 0
}

// ---------------------------------------------------------------------------------------------------------------------- the books

// A change with this faction failed, or with 0 one of the relations: fc_tick writes it whole
stock st_mark(num)
{
	if(!num)
		g_RelResave = true
	new i = fac_find(num)
	if(i >= 0)
		ArraySetCell(g_Facs,i,1,F_RESAVE)
}

st_fac(i)
{
	new f[FAC],name[60]
	ArrayGetArray(g_Facs,i,f)
	st_quote(name,charsmax(name),f[F_NAME])
	st_touch(f[F_NUM])
	st_add("INSERT OR REPLACE INTO arp_h9_factions (id,name,bank,gone,hidden,model) VALUES (%d,'%s',%d,0,%d,'%s');DELETE FROM arp_h9_faction_ranks WHERE faction=%d;",f[F_NUM],name,f[F_BANK],f[F_HIDE],f[F_MODEL],f[F_NUM])
	for(new r;r < f[F_RANKS];r++)
	{
		st_quote(name,charsmax(name),f[F_RNAMES + r * FC_RNAME])
		st_add("INSERT INTO arp_h9_faction_ranks (faction,pos,name,rights,pay) VALUES (%d,%d,'%s',%d,%d);",f[F_NUM],r,name,f[F_RIGHTS + r],f[F_PAY + r])
	}
}

st_mem(const m[MEM])
{
	new key[76],name[68]
	st_quote(key,charsmax(key),m[M_KEY])
	st_quote(name,charsmax(name),m[M_NAME])
	st_touch(m[M_FAC])
	st_add("INSERT OR REPLACE INTO arp_h9_faction_members (member,faction,name,rank,hidden) VALUES ('%s',%d,'%s',%d,%d);",key,m[M_FAC],name,m[M_RANK],m[M_HIDE])
}

st_mem_off(num,const member[])
{
	new key[76]
	st_quote(key,charsmax(key),member)
	st_touch(num)
	st_add("DELETE FROM arp_h9_faction_members WHERE member='%s';",key)
}

st_line(num,const who[],const fmt[],any:...)
{
	new raw[128],text[260],name[76]
	vformat(raw,charsmax(raw),fmt,4)
	st_quote(text,charsmax(text),raw)
	st_quote(name,charsmax(name),who)
	st_add("INSERT INTO arp_h9_faction_log (at,faction,who,what) VALUES (%d,%d,'%s','%s');",get_systime(),num,name,text)
}

// ---------------------------------------------------------------------------------------------------------------------- menus

menu_begin(id,const head[])
{
	g_MLen = formatex(g_MText,charsmax(g_MText),"\y%s^n",head)
	g_MKeys = 0
	g_MRow = 0
	g_Ask[id] = A_NONE
	for(new k;k < 10;k++)
	{
		g_MAct[id][k] = A_NONE
		g_MArg[id][k] = 0
	}
}

menu_line(const fmt[],any:...)
{
	static text[160]
	vformat(text,charsmax(text),fmt,2)
	g_MLen += formatex(g_MText[g_MLen],charsmax(g_MText) - g_MLen,"\w%s^n",text)
}

menu_gap()
	g_MLen += copy(g_MText[g_MLen],charsmax(g_MText) - g_MLen,"^n")

// A row on the next free key, 1 to 9. A row that cannot be chosen now (act A_NONE) is dim.
menu_row(id,act,arg,const fmt[],any:...)
{
	static text[128]
	vformat(text,charsmax(text),fmt,5)
	if(g_MRow >= 9)
		return

	new k = g_MRow++
	if(act != A_NONE)
	{
		g_MKeys |= 1 << k
		g_MAct[id][k] = act
		g_MArg[id][k] = arg
	}
	g_MLen += formatex(g_MText[g_MLen],charsmax(g_MText) - g_MLen,act == A_NONE ? "\d%d. %s^n" : "\y%d. \w%s^n",k + 1,text)
}

// A player with the faction window sees it there; always: the menus the window does not have
menu_show(id,bool:always = false)
{
	if(!always && win_uses(id))
	{
		win_look(id)
		return
	}
	g_MKeys |= MENU_KEY_0
	g_MAct[id][9] = A_EXIT
	formatex(g_MText[g_MLen],charsmax(g_MText) - g_MLen,"^n\y0. \wClose")
	arpvgui_show_menu(id,g_MKeys,g_MText,-1,g_MName,"faction","Faction")
}

ask(id,what,const cmd[],const fmt[],any:...)
{
	static text[160]
	vformat(text,charsmax(text),fmt,5)
	g_Ask[id] = what
	say(id,"%s",text)
	client_cmd(id,"messagemode %s",cmd)
}

public CmdFaction(id)
{
	if(!g_Up || id < 1 || id > MAX_PLAYERS)
		return PLUGIN_HANDLED
	if(!get_pcvar_num(p_On))
		say(id,"Factions are switched off on this server.")
	else if(!char_here(id))
		say(id,"Your character is not loaded yet.")
	else
	{
		g_Fresh = true
		if(win_uses(id))
			win_open(id)
		else
			menu_all(id,0)
	}

	return PLUGIN_HANDLED
}

public MenuKey(id,key)
{
	if(id < 1 || id > MAX_PLAYERS || key < 0 || key > 9 || !g_Up || !char_here(id) || !get_pcvar_num(p_On))
		return PLUGIN_HANDLED

	new act = g_MAct[id][key],arg = g_MArg[id][key]
	arrayset(g_MAct[id],A_NONE,10)

	switch(act)
	{
		case A_MAIN: menu_main(id)
		case A_ALL: menu_all(id,0)
		case A_PREV,A_NEXT:
		{
			g_LPage[id] += act == A_NEXT ? 1 : -1
			if(g_List[id] == L_ALL)
				menu_all(id,g_LPage[id])
			else if(g_List[id] == L_RELS)
				menu_rels(id,g_LPage[id])
			else
				list_page(id)
		}
		case A_PICK: list_pick(id,arg)
		case A_FOUND: ask(id,A_FOUND,"arp_faction_name","Type the faction's name: 3 to 24 letters, digits, spaces and - ' . &")
		case A_FOUND_YES: do_found(id)
		case A_JOIN: menu_join(id,arg)
		case A_JOIN_YES: do_join(id)
		case A_MEMBERS: list_open(id,L_MEMBERS)
		case A_INVITE: list_open(id,L_INVITE)
		case A_IN: if(at_bank(id)) ask(id,A_IN,"arp_faction_in","How much do you pay into the faction's bank?")
		case A_OUT: if(at_bank(id)) ask(id,A_OUT,"arp_faction_out","How much do you take out of the faction's bank?")
		case A_RANKS: list_open(id,L_RANKS)
		case A_LEAVE: menu_leave(id)
		case A_LEAVE_YES: do_leave(id)
		case A_DISSOLVE: ask(id,A_DISSOLVE,"arp_faction_end","The faction ends for everybody in it, and its bank goes to you. Type its name to do it.")
		case A_UP: do_rank(id,-1)
		case A_DOWN: do_rank(id,1)
		case A_DISMISS: do_dismiss(id)
		case A_LEADER: menu_leader(id)
		case A_LEADER_YES: do_leader(id)
		case A_RIGHT: do_right(id,arg)
		case A_RNAME: ask(id,A_RNAME,"arp_faction_rank","Type the rank's name: 2 to 20 letters, digits, spaces and - ' . &")
		case A_RPAY: ask(id,A_RPAY,"arp_faction_pay","What does this rank get each payday, out of the faction's bank? 0 to %d",pay_most())
		case A_RNEW: ask(id,A_RNEW,"arp_faction_rank","Type the new rank's name: 2 to 20 letters, digits, spaces and - ' . &")
		case A_RDEL: do_rank_del(id)
		case A_PLAQUE: do_plaque(id,arg)
		case A_MODELS: list_open(id,L_MODELS)
		case A_RELS: menu_rels(id,0)
		case A_SIDE: side_open(id)
		case A_REL: do_relate(id,g_MSide[id],arg,g_MWas[id])
		case A_RELWAR: menu_war(id)
		case A_RELWAR_YES: do_relate(id,g_MSide[id],RA_WAR,g_MWas[id])
		case A_TREAS: h9_treasury_rates_menu(id)
	}

	return PLUGIN_HANDLED
}

menu_main(id)
{
	new f[FAC],rank,rights,online
	if(mem_find(g_StKey[id]) < 0)
	{
		menu_all(id,0)
		return
	}
	if(mine(id,f,rank,rights) < 0)
		return
	for(new p = 1;p <= MAX_PLAYERS;p++)
		if(g_In[p] == f[F_NUM])
			online++

	menu_begin(id,f[F_NAME])
	menu_line("You are %s.",f[F_RNAMES + rank * FC_RNAME])
	menu_line("Members: %d, here now: %d",mem_count(f[F_NUM]),online)
	menu_line("Bank: $%d (at any bank or ATM)",f[F_BANK])
	// its pay tax, which every member pays on his paychecks to its capital (ARP_H9Treasury): with a capital, or for its town officers when it has none
	new capital[32],paypct = h9_treasury_side_pay(ARP_H9_SIDE_BASE + f[F_NUM],capital,charsmax(capital))
	if(paypct >= 0 && capital[0])
		menu_line("Pay tax %d%% to %s",paypct,capital)
	else if(paypct >= 0 && h9_treasury_officer(id) > ARP_H9_SIDE_BASE)
		menu_line("No capital: no pay tax")
	if(built_in(id))
		menu_line("Your job comes first: you stand with its side.")
	menu_gap()
	menu_row(id,A_MEMBERS,0,"Members")
	menu_row(id,rights & FACTION_INVITE ? A_INVITE : A_NONE,0,"Invite somebody")
	menu_row(id,A_RANKS,0,"Ranks")
	menu_row(id,rank ? A_NONE : A_PLAQUE,!f[F_HIDE],"Shown on plaques: %s",f[F_HIDE] ? "no" : "yes")
	if(models_on())
	{
		new model[32]
		model_name(f,model)
		menu_row(id,rank ? A_NONE : A_MODELS,0,"Faction model: %s%s",model,f[F_MODEL][0] && model_at(f[F_MODEL]) < 0 ? " (not on this server)" : "")
	}
	if(rel_on())
		menu_row(id,A_RELS,0,"Relations")
	if(rank == 0)
		menu_row(id,A_DISSOLVE,0,"End the faction")
	else
		menu_row(id,A_LEAVE,0,"Leave the faction")
	if(h9_treasury_officer(id) > ARP_H9_SIDE_BASE)
		menu_row(id,A_TREAS,0,"Town taxes and treasury")
	menu_row(id,A_ALL,0,"All factions")
	menu_show(id)
}

// All factions, a line each. The player's own can be opened; who is in none answers invitations here and creates one
menu_all(id,page)
{
	new f[FAC],r[ROW],rank,own = win_fac(id,f,rank) < 0 ? 0 : f[F_NUM],now = get_systime(),i,at,num
	all_ask()
	rows_make()
	num = ArraySize(g_Rows)
	for(i = 0;i < num && own;i++)
		if(ArrayGetCell(g_Rows,i,R_NUM) == own)
		{
			num--
			break
		}
	page = clamp(page,0,max(0,(num - 1) / FC_LPAGE))
	g_List[id] = L_ALL
	g_LPage[id] = page

	new side = built_in(id),job[64]
	menu_begin(id,"Factions")
	if(side)
	{
		ARP_H9_JobShown(id,job,charsmax(job))
		menu_line("You are %s%s%s.",job,job[0] ? ", " : "",g_SideName[side - 1])
	}
	else if(own)
		menu_line("You are %s of %s.",f[F_RNAMES + rank * FC_RNAME],f[F_NAME])
	else
		menu_line("You are in no faction.")
	menu_gap()
	if(!page)
	{
		for(i = 0;i < sizeof(g_SideName);i++)
			if(g_SideHere[i] < 0)
				menu_line("%s: %s%s",g_SideName[i],g_SideLeader[i],side == i + 1 ? " (yours)" : "")
			else
				menu_line("%s: %s, %d here%s",g_SideName[i],g_SideLeader[i],g_SideHere[i],side == i + 1 ? " (yours)" : "")
		menu_gap()
	}
	if(num)
		menu_line("Made by players:")
	else
		menu_line("%s",own ? "There is no other faction made by players." : all_known() ? "Nobody has made a faction yet." : "The list is on its way: look again in a moment.")
	for(i = 0;i < ArraySize(g_Rows) && at < (page + 1) * FC_LPAGE;i++)
	{
		ArrayGetArray(g_Rows,i,r)
		if(r[R_NUM] == own || at++ < page * FC_LPAGE)
			continue
		menu_line("%s: %s%s%d member%s, %d here",r[R_NAME],r[R_LEADER],r[R_LEADER][0] ? ", " : "",r[R_COUNT],r[R_COUNT] == 1 ? "" : "s",r[R_HERE])
	}
	menu_gap()
	if(own)
		menu_row(id,A_MAIN,0,"%s (yours)",f[F_NAME])
	for(new k;k < FC_INVITES && !own;k++)
	{
		i = now < g_InvTill[id][k] ? fac_find(g_Inv[id][k]) : -1
		if(i < 0)
			continue
		ArrayGetArray(g_Facs,i,f)
		menu_row(id,A_JOIN,f[F_NUM],"Answer the invitation of %s",f[F_NAME])
	}
	if(!own)
		menu_row(id,A_FOUND,0,"Create a faction ($%d)",max(0,get_pcvar_num(p_Fee)))
	if(officer(id))
		menu_row(id,A_SIDE,0,"Members of %s",g_SideName[side - 1])
	if(page)
		menu_row(id,A_PREV,0,"Back")
	if((page + 1) * FC_LPAGE < num)
		menu_row(id,A_NEXT,0,"More")
	menu_show(id)
}

// Whether he is an officer of the Republic or the Insurrection, who demotes and removes its members (ARP_H9Ranks)
bool:officer(id)
{
	if(!built_in(id) || !runs("ARP_H9Ranks.amxx") || callfunc_begin("H9Rank_Officer","ARP_H9Ranks.amxx") != 1)
		return false
	callfunc_push_int(id)

	return callfunc_end() > 0
}

// ... their menu, in place of the window
side_open(id)
{
	if(!officer(id))
		return
	win_close(id,true)
	if(callfunc_begin("H9Rank_Members","ARP_H9Ranks.amxx") != 1)
		return
	callfunc_push_int(id)
	callfunc_end()
}

// ---- the list of all factions: this server's own books have them all. Of the central ones a server knows those of its people, and asks for the rest

all_ask()
{
	new now = get_systime()
	if(!g_StCentral || now - g_AllAt < FC_LIST_SECS || now - g_AllAsk < 15)
		return

	g_AllAsk = now
	g_AllNo = !central_begin("H9Central_Factions") || callfunc_end() != 1
}

bool:all_known()
	return !g_StCentral || g_AllAt || g_AllNo || (g_AllAsk && get_systime() - g_AllAsk >= 10)

// The central database's list, as ARP_H9Central reads it
public H9Factions_ListBegin()
	if(g_Up)
		ArrayClear(g_AllIn)

public H9Factions_ListAdd(num,members,const name[],const leader[])
{
	new r[ROW]
	if(!g_Up || num <= FC_CENTRAL || ArraySize(g_AllIn) >= FC_LIST)
		return

	r[R_NUM] = num
	r[R_COUNT] = clamp(members,0,9999)
	copy(r[R_NAME],charsmax(r[R_NAME]),name)
	copy(r[R_LEADER],charsmax(r[R_LEADER]),leader)
	clean_text(r[R_NAME])
	clean_text(r[R_LEADER])
	ArrayPushArray(g_AllIn,r)
}

// all: how many factions there are, -1 when the list could not be read
public H9Factions_ListEnd(all)
{
	if(!g_Up)
		return
	if(all < 0)
	{
		g_AllNo = true
		return
	}

	new Array:was = g_All
	g_All = g_AllIn
	g_AllIn = was
	ArrayClear(g_AllIn)
	g_AllNum = all
	g_AllAt = get_systime()
	g_RowsAt = -9.0
}

// The lines as they are now: who is here first, then by size and by name. Made at most every two seconds
rows_make()
{
	new Float:now = get_gametime()
	if(now - g_RowsAt < 2.0)
		return

	new r[ROW],f[FAC],k[12],i,at,size = ArraySize(g_Facs),Trie:place = TrieCreate()
	g_RowsAt = now
	ArrayClear(g_Rows)
	for(i = 0;i < size;i++)
	{
		ArrayGetArray(g_Facs,i,f)
		r[R_NUM] = f[F_NUM]
		copy(r[R_NAME],charsmax(r[R_NAME]),f[F_NAME])
		num_to_str(f[F_NUM],k,charsmax(k))
		TrieSetCell(place,k,ArrayPushArray(g_Rows,r))
	}
	// the members of those that are known here are counted; the others are as the list has them
	for(i = 0;i < ArraySize(g_Mems);i++)
	{
		num_to_str(ArrayGetCell(g_Mems,i,M_FAC),k,charsmax(k))
		if(!TrieGetCell(place,k,at))
			continue
		ArraySetCell(g_Rows,at,ArrayGetCell(g_Rows,at,R_COUNT) + 1,R_COUNT)
		if(ArrayGetCell(g_Mems,i,M_RANK) == 0)
		{
			new m[MEM]
			ArrayGetArray(g_Mems,i,m)
			ArrayGetArray(g_Rows,at,r)
			copy(r[R_LEADER],charsmax(r[R_LEADER]),m[M_NAME])
			ArraySetArray(g_Rows,at,r)
		}
	}
	size = g_StCentral ? ArraySize(g_All) : 0
	for(i = 0;i < size;i++)
	{
		ArrayGetArray(g_All,i,r)
		num_to_str(r[R_NUM],k,charsmax(k))
		if(!TrieKeyExists(place,k) && ArrayFindValue(g_Dead,r[R_NUM]) < 0)
			TrieSetCell(place,k,ArrayPushArray(g_Rows,r))
	}
	// who is here, as others take him for: in a disguise he is of its side, and not of his own
	new side,cover[33]
	arrayset(g_SideHere,get_cvar_num("arp_teamplay") && get_cvar_num("arp_teamplay_on") ? 0 : -1,sizeof(g_SideHere))
	for(new p = 1;p <= MAX_PLAYERS;p++)
	{
		if(!is_user_connected(p) || is_user_bot(p))
			continue
		side = h9_cover(p,cover,charsmax(cover))
		num_to_str(g_In[p],k,charsmax(k))
		if(g_In[p] && !side && TrieGetCell(place,k,at))
			ArraySetCell(g_Rows,at,ArrayGetCell(g_Rows,at,R_HERE) + 1,R_HERE)
		if(!side)
			side = built_in(p)
		if(side >= 1 && side <= sizeof(g_SideHere) && g_SideHere[side - 1] >= 0)
			g_SideHere[side - 1]++
	}
	TrieDestroy(place)
	ArraySortEx(g_Rows,"rows_order")

	size = ArraySize(g_Rows)
	g_RowsNum = g_StCentral ? max(size,g_AllNum) : size
	g_WSum = g_RowsNum + 1
	for(i = 0;i < size && i < FC_LIST;i++)
	{
		ArrayGetArray(g_Rows,i,r)
		w_row(r,0)
		w_end(0,false)
	}
	g_RowsSum = g_WSum
}

public rows_order(Array:list,const a[],const b[],const data[],size)
{
	#pragma unused list,data,size

	if(a[R_HERE] != b[R_HERE])
		return b[R_HERE] - a[R_HERE]
	if(a[R_COUNT] != b[R_COUNT])
		return b[R_COUNT] - a[R_COUNT]

	return strcmp(a[R_NAME],b[R_NAME],true)
}

menu_confirm(id,const head[],act,const yes[],const fmt[],any:...)
{
	static text[160]
	vformat(text,charsmax(text),fmt,6)
	menu_begin(id,head)
	menu_line("%s",text)
	menu_gap()
	menu_row(id,act,0,"%s",yes)
	menu_row(id,A_MAIN,0,"No")
	menu_show(id)
}

// ---- lists: members, who can be invited, ranks, models

list_open(id,what)
{
	g_List[id] = what
	g_LPage[id] = 0
	list_page(id)
}

list_page(id)
{
	new f[FAC],rank,rights,entry[FC_MEMBERS + FC_RANKS + MAX_PLAYERS],num
	if(mine(id,f,rank,rights) < 0)
		return

	switch(g_List[id])
	{
		case L_MEMBERS:
		{
			// by rank, as they came
			for(new r;r < f[F_RANKS];r++)
				for(new i;i < ArraySize(g_Mems) && num < FC_MEMBERS;i++)
					if(ArrayGetCell(g_Mems,i,M_FAC) == f[F_NUM] && ArrayGetCell(g_Mems,i,M_RANK) == r)
						entry[num++] = i
		}
		case L_INVITE:
		{
			for(new p = 1;p <= MAX_PLAYERS;p++)
				if(p != id && g_StKnown[p] && is_user_connected(p) && mem_find(g_StKey[p]) < 0)
					entry[num++] = p
		}
		case L_RANKS:
		{
			for(new r;r < f[F_RANKS];r++)
				entry[num++] = r
		}
		case L_MODELS:
		{
			if(rank || !models_on())
			{
				menu_main(id)
				return
			}
			// 0 is none
			for(new k;k <= g_ModelNum;k++)
				entry[num++] = k
		}
		default: return
	}

	g_LPage[id] = clamp(g_LPage[id],0,max(0,(num - 1) / FC_PAGE))
	new from = g_LPage[id] * FC_PAGE,m[MEM],name[32]

	menu_begin(id,f[F_NAME])
	switch(g_List[id])
	{
		case L_MEMBERS: menu_line("Members: %d",num)
		case L_INVITE: menu_line("%s",num ? "Who is invited?" : "Nobody here is without a faction.")
		case L_RANKS: menu_line("Ranks, the highest first")
		case L_MODELS:
		{
			model_name(f,name)
			menu_line("The model of your people: %s",name)
		}
	}
	menu_gap()
	for(new e = from;e < num && e < from + FC_PAGE;e++)
		switch(g_List[id])
		{
			case L_MEMBERS:
			{
				ArrayGetArray(g_Mems,entry[e],m)
				menu_row(id,A_PICK,m[M_RANK],"%s, %s%s",m[M_NAME],f[F_RNAMES + m[M_RANK] * FC_RNAME],player_of(m[M_KEY]) ? " (here)" : "")
				g_MArg[id][g_MRow - 1] = entry[e]
			}
			case L_INVITE:
			{
				get_user_name(entry[e],name,31)
				clean_text(name)
				menu_row(id,A_PICK,get_user_userid(entry[e]),"%s",name)
			}
			case L_RANKS:
			{
				if(pay_most())
					menu_row(id,rank == 0 ? A_PICK : A_NONE,entry[e],"%s, $%d a payday",f[F_RNAMES + entry[e] * FC_RNAME],rank_pay(f,entry[e]))
				else
					menu_row(id,rank == 0 && entry[e] ? A_PICK : A_NONE,entry[e],"%s",f[F_RNAMES + entry[e] * FC_RNAME])
			}
			case L_MODELS: menu_row(id,A_PICK,entry[e],"%s",entry[e] ? g_Model[entry[e] - 1] : "None")
		}

	if(g_List[id] == L_RANKS && rank == 0 && f[F_RANKS] < FC_RANKS)
		menu_row(id,A_RNEW,0,"Add a rank")
	if(g_LPage[id])
		menu_row(id,A_PREV,0,"Back")
	if(from + FC_PAGE < num)
		menu_row(id,A_NEXT,0,"More")
	menu_row(id,A_MAIN,0,"The faction")
	menu_show(id)
}

list_pick(id,arg)
{
	switch(g_List[id])
	{
		case L_MEMBERS:
		{
			// the place in the list may have moved since the menu was shown: the menu after it names the person again
			new m[MEM]
			if(arg < 0 || arg >= ArraySize(g_Mems))
				return
			ArrayGetArray(g_Mems,arg,m)
			copy(g_MKey[id],charsmax(g_MKey[]),m[M_KEY])
			menu_member(id)
		}
		case L_INVITE: do_invite(id,arg)
		case L_MODELS: do_model(id,arg)
		case L_RANKS:
		{
			g_MRank[id] = arg
			menu_rank(id)
		}
		case L_RELS:
		{
			g_MSide[id] = arg
			menu_rel(id)
		}
	}
}

// The member of the menu: the place in g_Mems, or -1 when that person is not in the player's faction
other(id,const f[FAC],m[MEM])
{
	new k = mem_find(g_MKey[id])
	if(k < 0 || ArrayGetCell(g_Mems,k,M_FAC) != f[F_NUM])
	{
		say(id,"That person is not in the faction.")
		return -1
	}
	ArrayGetArray(g_Mems,k,m)

	return k
}

menu_member(id)
{
	new f[FAC],m[MEM],rank,rights
	if(mine(id,f,rank,rights) < 0 || other(id,f,m) < 0)
		return

	new bool:may = (rights & FACTION_PEOPLE) && m[M_RANK] > rank
	menu_begin(id,m[M_NAME])
	menu_line("%s of %s",f[F_RNAMES + m[M_RANK] * FC_RNAME],f[F_NAME])
	menu_gap()
	menu_row(id,may && m[M_RANK] - 1 > rank ? A_UP : A_NONE,0,"Promote")
	menu_row(id,may && m[M_RANK] + 1 < f[F_RANKS] ? A_DOWN : A_NONE,0,"Demote")
	menu_row(id,may ? A_DISMISS : A_NONE,0,"Dismiss")
	if(rank == 0 && m[M_RANK])
		menu_row(id,A_LEADER,0,"Make leader in your place")
	menu_row(id,A_MEMBERS,0,"Members")
	menu_show(id)
}

menu_rank(id)
{
	new f[FAC],rank,rights,r = g_MRank[id]
	if(mine(id,f,rank,rights) < 0 || rank || r < (pay_most() ? 0 : 1) || r >= f[F_RANKS])
		return

	menu_begin(id,f[F_RNAMES + r * FC_RNAME])
	menu_line("%s",r ? "What this rank may do:" : "This rank has every right.")
	menu_gap()
	if(r)
	{
		for(new k;k < FACTION_RIGHTS;k++)
			menu_row(id,A_RIGHT,k,"%s: %s",g_RightName[k],f[F_RIGHTS + r] & (1 << k) ? "yes" : "no")
		menu_row(id,A_RNAME,0,"Another name")
		menu_row(id,f[F_RANKS] > 2 ? A_RDEL : A_NONE,0,"Remove this rank")
	}
	if(pay_most())
		menu_row(id,A_RPAY,0,"Pay: $%d a payday",rank_pay(f,r))
	menu_row(id,A_RANKS,0,"Ranks")
	menu_show(id)
}

menu_join(id,num)
{
	new f[FAC],i = fac_find(num)
	if(i < 0)
	{
		say(id,"That faction is no more.")
		return
	}
	ArrayGetArray(g_Facs,i,f)
	g_MFac[id] = num
	menu_confirm(id,f[F_NAME],A_JOIN_YES,"Join","Do you join %s?",f[F_NAME])
}

menu_leave(id)
{
	new f[FAC],rank,rights
	if(mine(id,f,rank,rights) >= 0)
		menu_confirm(id,f[F_NAME],A_LEAVE_YES,"Leave","Do you leave %s?",f[F_NAME])
}

menu_leader(id)
{
	new f[FAC],m[MEM],rank,rights
	if(mine(id,f,rank,rights) >= 0 && !rank && other(id,f,m) >= 0)
		menu_confirm(id,f[F_NAME],A_LEADER_YES,"Yes","%s becomes the leader, and you take the next rank. Do you want that?",m[M_NAME])
}

// ---------------------------------------------------------------------------------------------------------------------- what is done

// Whether the player can be in a faction at all; says why not
bool:can_be_in(id,bool:aloud)
{
	if(mem_find(g_StKey[id]) >= 0)
	{
		if(aloud)
			say(id,"You are in a faction already.")
		return false
	}

	new side = built_in(id)
	if(side)
	{
		if(aloud)
			say(id,"Your job is the %s's: leave it first.",side == ARP_H9_TEAM_MSR ? "Middle Sea Republic" : "Insurrection")
		return false
	}

	return true
}

mem_make(id,m[MEM],num,rank)
{
	m[M_FAC] = num
	m[M_RANK] = rank
	m[M_HIDE] = 0
	copy(m[M_KEY],charsmax(m[M_KEY]),g_StKey[id])
	get_user_name(id,m[M_NAME],charsmax(m[M_NAME]))
	clean_text(m[M_NAME])
}

// Whether he can found one with this name, which g_MName2 then has; says why not
bool:found_ok(id,const typed[])
{
	new name[28]
	if(!can_be_in(id,true))
		return false
	if(!name_ok(typed,name,3,24))
	{
		say(id,"A faction's name has 3 to 24 letters, digits, spaces and - ' . &")
		return false
	}
	if(!title_free(name,0))
	{
		say(id,"%s is taken.",name)
		return false
	}
	copy(g_MName2[id],charsmax(g_MName2[]),name)

	return true
}

do_found_ask(id,const typed[])
	if(found_ok(id,typed))
		menu_confirm(id,"Create a faction",A_FOUND_YES,"Create it","%s, for $%d?",g_MName2[id],max(0,get_pcvar_num(p_Fee)))

do_found(id)
{
	new name[28],fee = max(0,get_pcvar_num(p_Fee)),bank,wallet
	copy(name,charsmax(name),g_MName2[id])
	g_MName2[id][0] = 0

	if(!name[0] || !can_be_in(id,true))
		return
	if(!title_free(name,0))
	{
		say(id,"%s is taken.",name)
		return
	}
	if(!can_pay(id,fee,bank,wallet))
	{
		say(id,"Creating a faction costs $%d. You do not have the money.",fee)
		return
	}
	if(g_StCentral)
	{
		op(id,A_FOUND_YES,fee,bank,wallet,"",0,"^"do^":^"found^",^"name^":^"%s^",^"amount^":%d",name,fee)
		return
	}

	new f[FAC],m[MEM]
	f[F_NUM] = g_Next++
	copy(f[F_NAME],charsmax(f[F_NAME]),name)
	f[F_RANKS] = 3
	copy(f[F_RNAMES],FC_RNAME - 1,"Leader")
	copy(f[F_RNAMES + FC_RNAME],FC_RNAME - 1,"Officer")
	copy(f[F_RNAMES + 2 * FC_RNAME],FC_RNAME - 1,"Member")
	f[F_RIGHTS] = FACTION_ALL
	f[F_RIGHTS + 1] = FACTION_INVITE | FACTION_PEOPLE | FACTION_SHIPS
	f[F_RIGHTS + 2] = FACTION_SHIPS
	mem_make(id,m,f[F_NUM],0)

	new i = ArrayPushArray(g_Facs,f)
	ArrayPushArray(g_Mems,m)
	st_begin()
	st_fac(i)
	st_mem(m)
	st_line(f[F_NUM],g_StKey[id],"founded %s for %d",name,fee)
	st_money(id,bank,wallet)
	st_commit()
	ARP_SetUserBank(id,bank)
	ARP_SetUserWallet(id,wallet)
	central_soon(id)

	tell(id)
	say(0,"%s has founded the faction %s.",m[M_NAME],name)
	log_amx("[ARP] factions: %s (%s) founded %d, %s",m[M_NAME],g_StKey[id],f[F_NUM],name)
	menu_main(id)
}

do_invite(id,userid)
{
	new f[FAC],rank,rights,to = find_player("k",userid),name[32],own[32]
	if(mine(id,f,rank,rights) < 0)
		return
	if(!(rights & FACTION_INVITE))
	{
		say(id,"Your rank may not invite.")
		return
	}
	if(!to || !char_here(to))
	{
		say(id,"That person has left.")
		return
	}

	get_user_name(to,name,31)
	clean_text(name)
	if(mem_count(f[F_NUM]) >= FC_MEMBERS)
	{
		say(id,"A faction has at most %d members.",FC_MEMBERS)
		return
	}
	if(!can_be_in(to,false))
	{
		say(id,"%s is in a faction, or has a job of the Republic or the Insurrection.",name)
		return
	}

	get_user_name(id,own,31)
	clean_text(own)
	if(!g_StCentral)
	{
		invite_give(id,to,f,own)
		return
	}
	for(new k;k < FC_INVITES;k++)
		if(g_Inv[to][k] == f[F_NUM] && get_systime() < g_InvTill[to][k] - FC_INVITE_SECS + 20)
		{
			say(id,"%s has just been invited.",name)
			return
		}
	op(id,A_INVITE,0,0,0,"",userid,"^"do^":^"invite^",^"member^":^"%s^"",g_StKey[to])
}

// own: the name of who invites
invite_give(id,to,const f[FAC],const own[])
{
	new name[32]
	get_user_name(to,name,31)
	clean_text(name)

	// the place this faction has already, else the one that runs out first
	new at,now = get_systime()
	for(new k = FC_INVITES - 1;k >= 0;k--)
		if(g_InvTill[to][k] < g_InvTill[to][at])
			at = k
	for(new k;k < FC_INVITES;k++)
		if(g_Inv[to][k] == f[F_NUM])
		{
			if(now < g_InvTill[to][k] - FC_INVITE_SECS + 20)
			{
				say(id,"%s has just been invited.",name)
				return
			}
			at = k
		}
	g_Inv[to][at] = f[F_NUM]
	g_InvTill[to][at] = now + FC_INVITE_SECS

	say(id,"%s is invited, for %d minutes.",name,FC_INVITE_SECS / 60)
	say(to,"%s invites you to join %s. Say /faction to answer.",own,f[F_NAME])
}

do_join(id)
{
	new f[FAC],m[MEM],i = fac_find(g_MFac[id]),bool:asked,now = get_systime()
	for(new k;k < FC_INVITES;k++)
		if(g_Inv[id][k] == g_MFac[id] && now < g_InvTill[id][k])
			asked = true
	if(i < 0 || !asked)
	{
		say(id,"That invitation has run out.")
		return
	}
	if(!can_be_in(id,true))
		return

	ArrayGetArray(g_Facs,i,f)
	if(mem_count(f[F_NUM]) >= FC_MEMBERS)
	{
		say(id,"%s is full.",f[F_NAME])
		return
	}

	if(g_StCentral)
	{
		op(id,A_JOIN_YES,0,0,0,"",0,"^"do^":^"join^",^"faction^":%d",f[F_NUM])
		return
	}

	mem_make(id,m,f[F_NUM],f[F_RANKS] - 1)
	ArrayPushArray(g_Mems,m)
	arrayset(g_Inv[id],0,FC_INVITES)
	arrayset(g_InvTill[id],0,FC_INVITES)
	st_begin()
	st_mem(m)
	st_line(f[F_NUM],g_StKey[id],"joined")
	st_commit()

	tell(id)
	say_fac(f[F_NUM],"%s has joined %s.",m[M_NAME],f[F_NAME])
}

// A member goes: by leaving or dismissed
mem_remove(k,const who[],const what[])
{
	new m[MEM],id
	ArrayGetArray(g_Mems,k,m)
	ArrayDeleteItem(g_Mems,k)
	st_begin()
	st_mem_off(m[M_FAC],m[M_KEY])
	st_line(m[M_FAC],who,"%s %s",what,m[M_KEY])
	st_commit()

	id = player_of(m[M_KEY])
	if(id)
		tell(id)
}

do_leave(id)
{
	new f[FAC],rank,rights
	if(mine(id,f,rank,rights) < 0)
		return
	if(!rank)
	{
		say(id,"The leader cannot leave: make somebody else leader first, or end the faction.")
		return
	}
	if(g_StCentral)
	{
		op(id,A_LEAVE_YES,0,0,0,"",0,"^"do^":^"leave^"")
		return
	}

	new name[32]
	get_user_name(id,name,31)
	clean_text(name)
	mem_remove(mem_find(g_StKey[id]),g_StKey[id],"left:")
	say(id,"You have left %s.",f[F_NAME])
	say_fac(f[F_NUM],"%s has left %s.",name,f[F_NAME])
}

do_dismiss(id)
{
	new f[FAC],m[MEM],rank,rights
	if(mine(id,f,rank,rights) < 0)
		return
	new k = other(id,f,m)
	if(k < 0 || !(rights & FACTION_PEOPLE) || m[M_RANK] <= rank)
		return

	if(g_StCentral)
	{
		op(id,A_DISMISS,0,0,0,m[M_NAME],0,"^"do^":^"dismiss^",^"member^":^"%s^"",m[M_KEY])
		return
	}
	mem_remove(k,g_StKey[id],"dismissed")
	new who = player_of(m[M_KEY])
	if(who)
		say(who,"You are no longer in %s.",f[F_NAME])
	say_fac(f[F_NUM],"%s is no longer in %s.",m[M_NAME],f[F_NAME])
	list_open(id,L_MEMBERS)
}

do_rank(id,step)
{
	new f[FAC],m[MEM],rank,rights,fac = mine(id,f,rank,rights)
	if(fac < 0)
		return
	new k = other(id,f,m)
	if(k < 0 || !(rights & FACTION_PEOPLE) || m[M_RANK] <= rank || m[M_RANK] + step <= rank || m[M_RANK] + step >= f[F_RANKS])
		return

	if(g_StCentral)
	{
		op(id,A_UP,0,0,0,m[M_NAME],m[M_RANK] + step,"^"do^":^"rank^",^"member^":^"%s^",^"was^":%d,^"to^":%d",m[M_KEY],m[M_RANK],m[M_RANK] + step)
		return
	}

	new who = player_of(m[M_KEY]),fine,bank,pct = clamp(get_cvar_num("arp_h9_ranks_fine"),0,100)
	if(step > 0 && who && pct > 0)
	{
		bank = ARP_GetUserBank(who)
		fine = min(bank / 100 * pct + bank % 100 * pct / 100,FC_BANK - f[F_BANK])
	}

	m[M_RANK] += step
	ArraySetArray(g_Mems,k,m)
	st_begin()
	st_mem(m)
	if(fine > 0)
	{
		f[F_BANK] += fine
		ArraySetArray(g_Facs,fac,f)
		st_fac(fac)
		st_money(who,bank - fine,ARP_GetUserWallet(who))
	}
	st_line(f[F_NUM],g_StKey[id],"%s is now %s",m[M_KEY],f[F_RNAMES + m[M_RANK] * FC_RNAME])
	if(fine > 0)
		st_line(f[F_NUM],g_StKey[id],"%s paid a fine of %d, the bank has %d",m[M_KEY],fine,f[F_BANK])
	st_commit()

	if(fine > 0)
		ARP_SetUserBank(who,bank - fine)
	if(who)
		tell(who)
	if(fine > 0)
		say(who,"Your demotion costs you a fine of $%d, which goes to the faction's bank.",fine)
	say_fac(f[F_NUM],"%s is now %s of %s.",m[M_NAME],f[F_RNAMES + m[M_RANK] * FC_RNAME],f[F_NAME])
	menu_member(id)
}

do_leader(id)
{
	new f[FAC],m[MEM],o[MEM],rank,rights
	if(mine(id,f,rank,rights) < 0 || rank)
		return
	new k = other(id,f,m),own = mem_find(g_StKey[id])
	if(k < 0 || !m[M_RANK] || own < 0)
		return

	if(g_StCentral)
	{
		op(id,A_LEADER_YES,0,0,0,m[M_NAME],0,"^"do^":^"leader^",^"member^":^"%s^"",m[M_KEY])
		return
	}

	ArrayGetArray(g_Mems,own,o)
	o[M_RANK] = 1
	m[M_RANK] = 0
	ArraySetArray(g_Mems,own,o)
	ArraySetArray(g_Mems,k,m)
	st_begin()
	st_mem(o)
	st_mem(m)
	st_line(f[F_NUM],g_StKey[id],"made %s the leader",m[M_KEY])
	st_commit()

	tell_all()
	say_fac(f[F_NUM],"%s leads %s now.",m[M_NAME],f[F_NAME])
}

do_right(id,k)
{
	new f[FAC],rank,rights,r = g_MRank[id],i = mine(id,f,rank,rights)
	if(i < 0 || rank || r < 1 || r >= f[F_RANKS] || k < 0 || k >= FACTION_RIGHTS)
		return

	if(g_StCentral)
	{
		op(id,A_RIGHT,0,0,0,"",0,"^"do^":^"right^",^"rank^":%d,^"was^":^"%s^",^"rights^":%d",r,f[F_RNAMES + r * FC_RNAME],f[F_RIGHTS + r] ^ (1 << k))
		return
	}

	f[F_RIGHTS + r] ^= 1 << k
	ArraySetArray(g_Facs,i,f)
	st_begin()
	st_fac(i)
	st_line(f[F_NUM],g_StKey[id],"%s: %s %s",f[F_RNAMES + r * FC_RNAME],g_RightName[k],f[F_RIGHTS + r] & (1 << k) ? "yes" : "no")
	st_commit()
	tell_all()
	menu_rank(id)
}

do_rank_name(id,const typed[],bool:fresh)
{
	new f[FAC],rank,rights,r = g_MRank[id],name[FC_RNAME],i = mine(id,f,rank,rights)
	if(i < 0 || rank)
		return
	if(!name_ok(typed,name,2,20))
	{
		say(id,"A rank's name has 2 to 20 letters, digits, spaces and - ' . &")
		return
	}

	if(fresh)
	{
		if(f[F_RANKS] >= FC_RANKS)
			return
		if(g_StCentral)
		{
			op(id,A_RNEW,0,0,0,"",0,"^"do^":^"rnew^",^"name^":^"%s^"",name)
			return
		}
		r = f[F_RANKS]++
		f[F_RIGHTS + r] = 0
		f[F_PAY + r] = 0
		g_MRank[id] = r
	}
	else if(r < 1 || r >= f[F_RANKS])
		return

	if(g_StCentral)
	{
		op(id,A_RNAME,0,0,0,"",0,"^"do^":^"rname^",^"rank^":%d,^"was^":^"%s^",^"name^":^"%s^"",r,f[F_RNAMES + r * FC_RNAME],name)
		return
	}

	copy(f[F_RNAMES + r * FC_RNAME],FC_RNAME - 1,name)
	ArraySetArray(g_Facs,i,f)
	st_begin()
	st_fac(i)
	st_line(f[F_NUM],g_StKey[id],"rank %d is called %s",r,name)
	st_commit()
	tell_all()
	menu_rank(id)
}

do_rank_pay(id,const typed[])
{
	new f[FAC],rank,rights,r = g_MRank[id],most = pay_most(),i = mine(id,f,rank,rights)
	if(i < 0 || rank || r < 0 || r >= f[F_RANKS])
		return
	if(!most)
	{
		say(id,"No rank is paid on this server.")
		return
	}

	new pay = typed[0] && is_str_num(typed) && strlen(typed) < 10 ? str_to_num(typed) : -1
	if(pay < 0 || pay > most)
	{
		say(id,"A rank's pay is a number from 0 to %d.",most)
		return
	}
	if(g_StCentral)
	{
		op(id,A_RPAY,0,0,0,"",0,"^"do^":^"rpay^",^"rank^":%d,^"was^":^"%s^",^"pay^":%d",r,f[F_RNAMES + r * FC_RNAME],pay)
		return
	}

	f[F_PAY + r] = pay
	ArraySetArray(g_Facs,i,f)
	st_begin()
	st_fac(i)
	st_line(f[F_NUM],g_StKey[id],"%s: pay %d",f[F_RNAMES + r * FC_RNAME],pay)
	st_commit()
	tell_all()
	menu_rank(id)
}

// Who had the rank gets the one below it, or the one above it when it was the lowest
do_rank_del(id)
{
	new f[FAC],m[MEM],rank,rights,r = g_MRank[id],i = mine(id,f,rank,rights)
	if(i < 0 || rank || r < 1 || r >= f[F_RANKS] || f[F_RANKS] <= 2)
		return

	new name[FC_RNAME]
	copy(name,charsmax(name),f[F_RNAMES + r * FC_RNAME])
	if(g_StCentral)
	{
		op(id,A_RDEL,0,0,0,name,0,"^"do^":^"rdel^",^"rank^":%d,^"was^":^"%s^"",r,name)
		return
	}
	f[F_RANKS]--
	for(new k = r;k < f[F_RANKS];k++)
	{
		f[F_RIGHTS + k] = f[F_RIGHTS + k + 1]
		f[F_PAY + k] = f[F_PAY + k + 1]
		copy(f[F_RNAMES + k * FC_RNAME],FC_RNAME - 1,f[F_RNAMES + (k + 1) * FC_RNAME])
	}
	ArraySetArray(g_Facs,i,f)

	st_begin()
	st_fac(i)
	st_add("UPDATE arp_h9_faction_members SET rank=rank-1 WHERE faction=%d AND (rank>%d OR rank>=%d);",f[F_NUM],r,f[F_RANKS])
	st_line(f[F_NUM],g_StKey[id],"removed the rank %s",name)
	st_commit()
	for(new k = ArraySize(g_Mems) - 1;k >= 0;k--)
	{
		ArrayGetArray(g_Mems,k,m)
		if(m[M_FAC] == f[F_NUM] && (m[M_RANK] > r || m[M_RANK] >= f[F_RANKS]))
		{
			m[M_RANK]--
			ArraySetArray(g_Mems,k,m)
		}
	}
	tell_all()
	say(id,"The rank %s is gone.",name)
	list_open(id,L_RANKS)
}

// The leader: whether who is not a member reads the faction on the members' plaques
do_plaque(id,hide)
{
	new f[FAC],rank,rights,i = mine(id,f,rank,rights)
	if(i < 0)
		return
	if(rank)
	{
		say(id,"Only the leader can do that.")
		return
	}
	if(g_StCentral)
	{
		op(id,A_PLAQUE,0,0,0,"",0,"^"do^":^"plaque^",^"hidden^":%d",hide ? 1 : 0)
		return
	}

	f[F_HIDE] = hide ? 1 : 0
	ArraySetArray(g_Facs,i,f)
	st_begin()
	st_fac(i)
	st_line(f[F_NUM],g_StKey[id],"on plaques: %s",hide ? "hidden" : "shown")
	st_commit()
	tell_all()
	plaque_said(f)
	menu_main(id)
}

plaque_said(const f[FAC])
	say_fac(f[F_NUM],f[F_HIDE] ? "%s is hidden on your plaques now: only its members see it there." : "%s is shown on your plaques now, unless you hide it on yours (/menu).",f[F_NAME])

// The leader: the model of the faction's people. k: its place in the list and 1, 0 for none
do_model(id,k)
{
	new f[FAC],rank,rights,i = mine(id,f,rank,rights),model[32]
	if(i < 0)
		return
	if(rank)
	{
		say(id,"Only the leader can do that.")
		return
	}
	if(!models_on() || k < 0 || k > g_ModelNum)
	{
		say(id,"That model is not on this server.")
		return
	}
	if(k)
		copy(model,charsmax(model),g_Model[k - 1])
	if(equal(model,f[F_MODEL]))
	{
		menu_main(id)
		return
	}
	if(g_StCentral)
	{
		op(id,A_MODEL,0,0,0,"",0,"^"do^":^"model^",^"model^":^"%s^"",model)
		return
	}

	copy(f[F_MODEL],charsmax(f[F_MODEL]),model)
	ArraySetArray(g_Facs,i,f)
	st_begin()
	st_fac(i)
	st_line(f[F_NUM],g_StKey[id],"model: %s",k ? model : "none")
	st_commit()
	model_said(f)
	menu_main(id)
}

// as the menu names it
model_name(const f[FAC],name[32])
{
	copy(name,charsmax(name),f[F_MODEL])
	if(!name[0])
		copy(name,charsmax(name),"none")
}

model_said(const f[FAC])
	say_fac(f[F_NUM],f[F_MODEL][0] ? "The model of %s is %s now." : "%s has no model of its own any more.",f[F_NAME],f[F_MODEL])

// The model the leader of this faction chose, for a plugin that dresses its people (callfunc; out with callfunc_push_array): 1, and its name in out, whose last cell is len.
// 0: none is chosen, or the chosen one is not loaded on this map. It reads memory alone; a central faction that is not known here is asked for with the next renew.
public H9Factions_Model(num,out[],len)
{
	out[0] = 0
	if(!g_Up || num < 1 || !get_pcvar_num(p_On) || !models_here())
		return 0

	new f[FAC],i = fac_find(num)
	if(i >= 0)
		ArrayGetArray(g_Facs,i,f)
	else if(num > FC_CENTRAL)
	{
		new title[28]
		title_other(num,title,sizeof(title))
		return 0
	}
	else
	{
		// one of this server's own on a central map
		for(i = g_StCentral ? ArraySize(g_FacsOwn) - 1 : -1;i >= 0 && ArrayGetCell(g_FacsOwn,i,F_NUM) != num;i--) {}
		if(i < 0)
			return 0
		ArrayGetArray(g_FacsOwn,i,f)
	}

	i = model_at(f[F_MODEL])
	if(i < 0)
		return 0
	copy(out,len,g_Model[i])

	return 1
}

// ---- the entries of /menu: the faction window, for everybody, and a member's own plaque

public EventMenu(Name[],Data[],Len)
{
	#pragma unused Name,Len

	new id = Data[0],f[FAC],rank
	if(id < 1 || id > MAX_PLAYERS || !g_Up || !get_pcvar_num(p_On) || !char_here(id))
		return PLUGIN_CONTINUE

	ARP_AddMenuItem(id,"Factions","CmdFaction")
	if(win_fac(id,f,rank) < 0)
		return PLUGIN_CONTINUE

	new text[48]
	formatex(text,charsmax(text),"Faction on my plaque: %s",f[F_HIDE] ? "hidden by the leader" : self_hidden(id) ? "hidden" : "shown")
	ARP_AddMenuItem(id,text,"MenuSelf")

	// the tax rates of the towns the faction holds, for its leader and the ranks with FACTION_TOWN (ARP_H9Treasury): the faction window has no row for it
	if(h9_treasury_officer(id) > ARP_H9_SIDE_BASE)
		ARP_AddMenuItem(id,"Town taxes and treasury","MenuTreasury")

	// a non-zero answer would stop the menu
	return PLUGIN_CONTINUE
}

self_hidden(id)
{
	new m = mem_find(g_StKey[id])

	return m < 0 ? 0 : ArrayGetCell(g_Mems,m,M_HIDE)
}

public MenuSelf(id)
{
	new f[FAC],rank,rights,m[MEM]
	if(id < 1 || id > MAX_PLAYERS || !g_Up || !get_pcvar_num(p_On) || !char_here(id) || mine(id,f,rank,rights) < 0)
		return PLUGIN_HANDLED
	if(f[F_HIDE])
	{
		say(id,"The leader has hidden %s on its members' plaques: only members see it there.",f[F_NAME])
		return PLUGIN_HANDLED
	}

	new k = mem_find(g_StKey[id])
	ArrayGetArray(g_Mems,k,m)
	if(g_StCentral)
	{
		op(id,A_SELF,0,0,0,"",0,"^"do^":^"self^",^"hidden^":%d",m[M_HIDE] ? 0 : 1)
		return PLUGIN_HANDLED
	}

	m[M_HIDE] = m[M_HIDE] ? 0 : 1
	ArraySetArray(g_Mems,k,m)
	st_begin()
	st_mem(m)
	st_commit()
	tell(id)
	self_said(id,f,rank)

	return PLUGIN_HANDLED
}

// What others read on his plaque now
self_said(id,const f[FAC],rank)
{
	new job = ARP_GetUserJobId(id),name[33]
	if(ARP_ValidJobId(job))
		ARP_GetJobName(job,name,32)

	if(built_in(id))
		say(id,"%s is %s on your plaque, but your job comes first: others see that and its side.",f[F_NAME],self_hidden(id) ? "hidden" : "shown")
	else if(!self_hidden(id))
		say(id,"Others see on your plaque now: %s, %s.",f[F_RNAMES + rank * FC_RNAME],f[F_NAME])
	else
		say(id,"Others see on your plaque now: %s, and no faction. Members of %s still see it.",name[0] ? name : "no job",f[F_NAME])
}

// in true: into the faction's bank; false: out of it, into the player's own bank account
do_money(id,const typed[],bool:in)
{
	new f[FAC],rank,rights,bank,wallet,amount = is_str_num(typed) && strlen(typed) < 10 ? str_to_num(typed) : 0,i = mine(id,f,rank,rights)
	if(i < 0)
		return
	if(amount < 1)
	{
		say(id,"Type an amount, in digits.")
		return
	}

	if(in)
	{
		if(f[F_BANK] > FC_BANK - amount)
		{
			say(id,"The faction's bank does not hold that much.")
			return
		}
		if(!can_pay(id,amount,bank,wallet))
		{
			say(id,"You do not have $%d.",amount)
			return
		}
		f[F_BANK] += amount
	}
	else
	{
		if(!(rights & FACTION_BANK))
		{
			say(id,"Your rank may not take money out.")
			return
		}
		if(amount > f[F_BANK])
		{
			say(id,"The faction's bank has $%d.",f[F_BANK])
			return
		}
		bank = ARP_GetUserBank(id)
		wallet = ARP_GetUserWallet(id)
		if(bank > FC_BANK - amount)
		{
			say(id,"Your bank account does not hold that much.")
			return
		}
		bank += amount
		f[F_BANK] -= amount
	}
	if(g_StCentral)
	{
		op(id,in ? A_IN : A_OUT,in ? amount : 0,bank,wallet,"",amount,"^"do^":^"%s^",^"amount^":%d",in ? "pay" : "take",amount)
		return
	}

	ArraySetArray(g_Facs,i,f)
	st_begin()
	st_fac(i)
	st_line(f[F_NUM],g_StKey[id],"%s %d, the bank has %d",in ? "paid in" : "took out",amount,f[F_BANK])
	st_money(id,bank,wallet)
	st_commit()
	ARP_SetUserBank(id,bank)
	ARP_SetUserWallet(id,wallet)
	central_soon(id)

	new name[32]
	get_user_name(id,name,31)
	clean_text(name)
	say_fac(f[F_NUM],"%s %s $%d. %s has $%d now.",name,in ? "paid in" : "took out",amount,f[F_NAME],f[F_BANK])
	menu_bank(id)
}

// The faction with all its members is gone. Its number stays in the books, so that it is never given again; a town it held is the Republic's again (ARP_Siege sees it).
fac_end(i,const who[],payee)
{
	new f[FAC],m[MEM]
	ArrayGetArray(g_Facs,i,f)

	st_begin()
	st_touch(f[F_NUM])
	st_add("UPDATE arp_h9_factions SET gone=1,bank=0 WHERE id=%d;DELETE FROM arp_h9_faction_members WHERE faction=%d;DELETE FROM arp_h9_faction_ranks WHERE faction=%d;",f[F_NUM],f[F_NUM],f[F_NUM])
	st_touch(0)
	st_add("DELETE FROM arp_h9_faction_relations WHERE a=%d OR b=%d;",ARP_H9_SIDE_BASE + f[F_NUM],ARP_H9_SIDE_BASE + f[F_NUM])
	st_line(f[F_NUM],who,"ended %s, the bank had %d",f[F_NAME],f[F_BANK])

	new leader[36],bank,wallet
	for(new k = ArraySize(g_Mems) - 1;k >= 0;k--)
	{
		ArrayGetArray(g_Mems,k,m)
		if(m[M_FAC] == f[F_NUM] && !m[M_RANK])
			copy(leader,charsmax(leader),m[M_KEY])
	}
	if(!payee)
		payee = player_of(leader)
	if(f[F_BANK] > 0 && payee)
	{
		bank = min(ARP_GetUserBank(payee),FC_BANK - f[F_BANK]) + f[F_BANK]
		wallet = ARP_GetUserWallet(payee)
		st_money(payee,bank,wallet)
	}
	else if(f[F_BANK] > 0 && leader[0])
		st_credit(leader,f[F_BANK])
	st_commit()
	if(f[F_BANK] > 0 && payee)
	{
		ARP_SetUserBank(payee,bank)
		central_soon(payee)
	}

	say_fac(f[F_NUM],"%s is no more.",f[F_NAME])
	for(new k = ArraySize(g_Mems) - 1;k >= 0;k--)
		if(ArrayGetCell(g_Mems,k,M_FAC) == f[F_NUM])
			ArrayDeleteItem(g_Mems,k)
	ArrayDeleteItem(g_Facs,i)
	rel_forget(ARP_H9_SIDE_BASE + f[F_NUM])
	tell_all()
	log_amx("[ARP] factions: %s ended %d, %s (bank %d)",who,f[F_NUM],f[F_NAME],f[F_BANK])
}

do_end(id,const typed[])
{
	new f[FAC],rank,rights,i = mine(id,f,rank,rights)
	if(i < 0 || rank)
		return
	if(!equali(typed,f[F_NAME]))
	{
		say(id,"That is not its name. Nothing has changed.")
		return
	}
	if(g_StCentral)
	{
		op(id,A_DISSOLVE,0,0,0,f[F_NAME],0,"^"do^":^"end^",^"name^":^"%s^"",f[F_NAME])
		return
	}
	fac_end(i,g_StKey[id],id)
}

// ---- what was typed

public CmdText(id)
{
	if(id < 1 || id > MAX_PLAYERS || !g_Up || !char_here(id) || !get_pcvar_num(p_On))
		return PLUGIN_HANDLED

	new cmd[24],text[64]
	read_argv(0,cmd,charsmax(cmd))
	read_args(text,charsmax(text))
	remove_quotes(text)
	typed(id,cmd,text)

	return PLUGIN_HANDLED
}

// Only the answer to the question that was asked last
typed(id,const cmd[],text[])
{
	new what = g_Ask[id]
	g_Ask[id] = A_NONE
	trim(text)
	if(what == A_NONE || !text[0])
		return

	if(what == A_FOUND && equal(cmd,"arp_faction_name"))
		do_found_ask(id,text)
	else if(what == A_IN && equal(cmd,"arp_faction_in") && at_bank(id))
		do_money(id,text,true)
	else if(what == A_OUT && equal(cmd,"arp_faction_out") && at_bank(id))
		do_money(id,text,false)
	else if((what == A_RNAME || what == A_RNEW) && equal(cmd,"arp_faction_rank"))
		do_rank_name(id,text,what == A_RNEW)
	else if(what == A_RPAY && equal(cmd,"arp_faction_pay"))
		do_rank_pay(id,text)
	else if(what == A_DISSOLVE && equal(cmd,"arp_faction_end"))
		do_end(id,text)
}

// ---------------------------------------------------------------------------------------------------------------------- the window
//
// A game that draws the faction window (_h9vgui H9VGUI_FACTION_PROTOCOL, reTS\cl_dll\h9_faction.cpp) gets the faction in the message H9FacWin and answers with the client
// command h9fac; every other one has the menus. The command is only a wish: it picks the member, the rank or the faction and calls the same do_* as the menus do, where
// each right is checked. What the server has to say goes to the chat and to the window.
//
// H9FacWin, its first byte the op (strings end in 0):
//   1 HEAD     byte flags (1 central books, 2 the credit sign, 4 in a faction, 8 the job's side comes first, 16 hidden on plaques, 32 it has relations), byte own rank, byte ranks, byte most ranks,
//              byte members here, short members, long bank, long fee, long the most a rank can be paid (0: none is paid),
//              long mark of the rank names, string title
//   2 RANK     byte place, byte rights, long pay, string name
//   3 MEMBERS  byte 1 when the list begins, byte n, n times { long who, byte rank (+128 here), string name }
//   4 DONE     byte what came (1 HEAD, RANK and INVITES, 2 MEMBERS), byte 1 when the window comes up
//   5 CLOSE
//   6 INVITES  byte n, n times { long faction, string title }
//   7 PEOPLE   byte 1 when the list begins, byte 1 when it ends, byte n, n times { short user id, string name }
//   8 NOTE     string
//   9 LIST     byte 1 when the list begins, byte 1 when it ends, short factions there are, byte n, n times { long faction, byte 1 for the player's own, short members,
//              byte members here, string title, string the leader's name }: all factions that players made
//  10 SIDES    byte the player's own (its team, 0: his job is of none), string that job's name, byte n, n times { byte team, short members (65535: not known),
//              byte here (255: not known), string title, string the leader's title }: the sides that are always there
//  11 RELATIONS byte 1 when the list begins, byte 1 when it ends, byte n, n times { long side (ARP_H9_SideOf), byte H9_RELASK_* (+4 they ask, +8 the player's faction has asked),
//              string title }: the sides his faction is not plain neutral to
//  12 MODELS   byte 1 when the list begins, byte 1 when it ends, byte n, string the faction's model (empty: none), n times { string model }: those its leader can choose; none: no such setting
//
// h9fac open | close | people | up|down|dismiss|leader <who> | invite <user id> | right <mark> <rank> <right> <0|1> | rname <mark> <rank> <name> | radd <name> |
//   rdel <mark> <rank> | rpay <mark> <rank> <pay> | plaque <0 hidden|1 shown> | model <0 none|1> <model> | leave | end <name> | found <name> | join <faction> |
//   rel <side> <war|friends|peace|end|accept|refuse> <the relation the window showed>
// who: a number that stands for a member's key on this map (win_who). mark: of the rank names the window showed; a rank is changed only while they are still the same.

bool:win_uses(id)
	return g_MsgFac > 0 && get_pcvar_num(p_On) && get_pcvar_num(p_Window) && is_user_connected(id) && !is_user_bot(id) && h9vgui_protocol(id) >= H9VGUI_FACTION_PROTOCOL && arpvgui_wanted(id)

// ---- a message: made in g_WB, then sent, or only added to g_WSum to see if it is another one than before

w_byte(v)
{
	if(g_WLen < FW_MSG)
		g_WB[g_WLen++] = v & 0xFF
}

w_short(v)
{
	w_byte(v)
	w_byte(v >> 8)
}

w_long(v)
{
	w_short(v)
	w_short(v >> 16)
}

w_text(const text[])
{
	for(new i;text[i] && g_WLen < FW_MSG - 1;i++)
		w_byte(text[i])
	w_byte(0)
}

w_end(id,bool:send)
{
	if(send)
	{
		engfunc(EngFunc_MessageBegin,MSG_ONE,g_MsgFac,Float:{0.0,0.0,0.0},id)
		for(new i;i < g_WLen;i++)
			write_byte(g_WB[i])
		message_end()
	}
	else
		for(new i;i < g_WLen;i++)
			g_WSum = (g_WSum ^ g_WB[i]) * 16777619
	g_WLen = 0
}

// ---- what it shows

// The player's faction without a word: the place in g_Facs, or -1
win_fac(id,f[FAC],&rank)
{
	new m = mem_find(g_StKey[id]),i = m < 0 ? -1 : fac_find(ArrayGetCell(g_Mems,m,M_FAC))
	if(i >= 0)
	{
		ArrayGetArray(g_Facs,i,f)
		rank = ArrayGetCell(g_Mems,m,M_RANK)
	}

	return i
}

win_mark(const f[FAC])
{
	new mark = f[F_RANKS]
	for(new r;r < f[F_RANKS];r++)
		for(new i;i < FC_RNAME && f[F_RNAMES + r * FC_RNAME + i];i++)
			mark = ((mark ^ (f[F_RNAMES + r * FC_RNAME + i] & 0xFF)) * 16777619) + r

	return mark
}

// The number a member has for the windows of this map
win_who(const key[])
{
	new low[36],who
	copy(low,charsmax(low),key)
	strtolower(low)
	if(!TrieGetCell(g_WWho,low,who))
	{
		who = ArrayPushString(g_WKeys,low) + 1
		TrieSetCell(g_WWho,low,who)
	}

	return who
}

bool:win_here(num,const key[])
{
	for(new p = 1;p <= MAX_PLAYERS;p++)
		if(g_In[p] == num && equali(key,g_StKey[p]) && is_user_connected(p))
			return true

	return false
}

// HEAD, the RANKs and INVITES
win_head(id,bool:send)
{
	new f[FAC],rank,online,flags,i = win_fac(id,f,rank)
	if(g_StCentral)
		flags |= 1
	if(arp_credit_sign(id))
		flags |= 2
	if(i >= 0)
		flags |= 4
	if(built_in(id))
		flags |= 8
	if(f[F_HIDE])
		flags |= 16
	if(i >= 0 && rel_on())
		flags |= 32
	if(officer(id))
		flags |= 64
	for(new p = 1;p <= MAX_PLAYERS && i >= 0;p++)
		if(g_In[p] == f[F_NUM])
			online++

	w_byte(1)
	w_byte(flags)
	w_byte(rank)
	w_byte(f[F_RANKS])
	w_byte(FC_RANKS)
	w_byte(online)
	w_short(i < 0 ? 0 : mem_count(f[F_NUM]))
	w_long(f[F_BANK])
	w_long(max(0,get_pcvar_num(p_Fee)))
	w_long(pay_most())
	w_long(win_mark(f))
	w_text(f[F_NAME])
	w_end(id,send)

	for(new r;r < f[F_RANKS];r++)
	{
		w_byte(2)
		w_byte(r)
		w_byte(rank_rights(f,r))
		w_long(rank_pay(f,r))
		w_text(f[F_RNAMES + r * FC_RNAME])
		w_end(id,send)
	}

	new n,now = get_systime()
	w_byte(6)
	w_byte(0)
	for(new k;k < FC_INVITES && i < 0;k++)
	{
		new v = now < g_InvTill[id][k] ? fac_find(g_Inv[id][k]) : -1
		if(v < 0)
			continue
		new o[FAC]
		ArrayGetArray(g_Facs,v,o)
		w_long(o[F_NUM])
		w_text(o[F_NAME])
		n++
	}
	g_WB[1] = n
	w_end(id,send)
}

w_member(const m[MEM])
{
	w_long(win_who(m[M_KEY]))
	w_byte(m[M_RANK] | (win_here(m[M_FAC],m[M_KEY]) ? 128 : 0))
	w_text(m[M_NAME])
}

w_row(const r[ROW],own)
{
	w_long(r[R_NUM])
	w_byte(r[R_NUM] == own)
	w_short(r[R_COUNT])
	w_byte(min(255,r[R_HERE]))
	w_text(r[R_NAME])
	w_text(r[R_LEADER])
}

// What the list of members looks like now, as one number
win_mems_sum(num)
{
	new m[MEM]
	g_WSum = num + 1
	for(new i;i < ArraySize(g_Mems);i++)
		if(ArrayGetCell(g_Mems,i,M_FAC) == num)
		{
			ArrayGetArray(g_Mems,i,m)
			w_member(m)
			w_end(0,false)
		}

	return g_WSum
}

win_open(id)
{
	g_Win[id] = true
	g_WHead[id] = 0
	g_WMems[id] = 0
	g_WFrom[id] = -1
	g_WUp[id] = true
	g_WRow[id] = -1
	g_WRows[id] = 0
	g_WSides[id] = 0
	g_WRowsAt[id] = -9.0
	g_WRel[id] = -1
	g_WRels[id] = 1
	// a game that has models from before gets them again, or none
	if(g_WModels[id] != 1)
		g_WModels[id] = 0
	remove_task(FW_TASK + id)
	remove_task(FW_TASK + 2 * (MAX_PLAYERS + 1) + id)
	remove_task(FW_TASK + 3 * (MAX_PLAYERS + 1) + id)
	win_look(id)
}

// tell: the game hears it too
win_close(id,bool:tell_him)
{
	if(g_Win[id] && tell_him && is_user_connected(id) && g_MsgFac > 0 && h9vgui_protocol(id) >= H9VGUI_FACTION_PROTOCOL)
	{
		w_byte(5)
		w_end(id,true)
	}
	g_Win[id] = false
	remove_task(FW_TASK + 3 * (MAX_PLAYERS + 1) + id)
	remove_task(FW_TASK + 2 * (MAX_PLAYERS + 1) + id)
	remove_task(FW_TASK + id)
	remove_task(FW_TASK + MAX_PLAYERS + 1 + id)
}

// Sends what is not as the player's window shows it
win_look(id)
{
	if(!g_Win[id])
		return
	if(!g_StKnown[id] || !win_uses(id))
	{
		win_close(id,true)
		return
	}
	win_all(id)
	win_rels(id)
	win_models(id)
	// a list of members is on its way: this is done again behind it
	if(g_WFrom[id] >= 0)
		return

	new f[FAC],rank,num = win_fac(id,f,rank) < 0 ? 0 : f[F_NUM]
	g_WParts[id] = 0
	g_WSum = 1
	win_head(id,false)
	new head = g_WSum,mems = win_mems_sum(num)
	if(head != g_WHead[id] || g_WUp[id])
	{
		g_WHead[id] = head
		g_WParts[id] |= 1
		win_head(id,true)
	}
	if(mems != g_WMems[id] || g_WUp[id])
	{
		g_WMems[id] = mems
		g_WParts[id] |= 2
		g_WFrom[id] = 0
		win_mems(id,num,3)
	}
	else if(g_WParts[id])
		win_done(id)
}

// The models to choose from and the faction's own, when they are not as the window has them
win_models(id)
{
	new f[FAC],rank,most = win_fac(id,f,rank) >= 0 && models_on() ? g_ModelNum : 0,sum = 1
	if(most)
	{
		for(new i;i < sizeof(f[F_MODEL]) && f[F_MODEL + i];i++)
			sum = (sum ^ f[F_MODEL + i]) * 16777619
		sum *= 2   // never 1
	}
	if(sum == g_WModels[id])
		return
	g_WModels[id] = sum

	new k,n
	do
	{
		w_byte(12)
		w_byte(k == 0)
		w_byte(0)
		w_byte(0)
		if(most)
			w_text(f[F_MODEL])
		else
			w_byte(0)
		for(n = 0;k < most && g_WLen + strlen(g_Model[k]) < FW_MSG;k++,n++)
			w_text(g_Model[k])
		g_WB[2] = k >= most
		g_WB[3] = n
		w_end(id,true)
	}
	while(k < most)
}

win_done(id)
{
	w_byte(4)
	w_byte(g_WParts[id])
	w_byte(g_WUp[id] ? 1 : 0)
	w_end(id,true)
	g_WUp[id] = false
	g_WParts[id] = 0
}

// The next members, in so many messages at most; the rest a moment later
win_mems(id,num,most)
{
	new m[MEM],i = g_WFrom[id],size = ArraySize(g_Mems),n
	for(new sent;sent < most;sent++)
	{
		n = 0
		w_byte(3)
		w_byte(i == 0)
		w_byte(0)
		for(;i < size;i++)
		{
			if(ArrayGetCell(g_Mems,i,M_FAC) != num)
				continue
			ArrayGetArray(g_Mems,i,m)
			if(g_WLen + 6 + strlen(m[M_NAME]) > FW_MSG)
				break
			w_member(m)
			n++
		}
		g_WB[2] = n
		w_end(id,true)
		if(i >= size)
		{
			g_WFrom[id] = -1
			win_done(id)
			return
		}
	}
	g_WFrom[id] = i
	set_task(0.1,"win_more",FW_TASK + id)
}

public win_more(task)
{
	new id = task - FW_TASK,f[FAC],rank
	if(!g_Win[id] || g_WFrom[id] < 0)
		return
	if(!g_StKnown[id] || !win_uses(id))
	{
		win_close(id,true)
		return
	}

	// another list than the one that was begun: from the start
	new num = win_fac(id,f,rank) < 0 ? 0 : f[F_NUM],sum = win_mems_sum(num)
	if(sum != g_WMems[id])
	{
		g_WMems[id] = sum
		g_WFrom[id] = 0
	}
	win_mems(id,num,6)
}

// The list of all factions, when it is not as the window has it: at once when the window opens, then at most every five seconds
win_all(id)
{
	new f[FAC],rank,own = win_fac(id,f,rank) < 0 ? 0 : f[F_NUM],Float:now = get_gametime()
	all_ask()
	rows_make()
	g_WSum = 1
	win_sides(id,false)
	if(g_WSum != g_WSides[id])
	{
		g_WSides[id] = g_WSum
		win_sides(id,true)
	}
	if(g_WRow[id] >= 0 || !all_known() || (now - g_WRowsAt[id] < 5.0 && g_WRows[id]))
		return
	if(g_RowsSum + own == g_WRows[id])
		return
	g_WRows[id] = g_RowsSum + own
	g_WRowsAt[id] = now
	g_WRow[id] = 0
	win_rows(id,own,3)
}

win_sides(id,bool:send)
{
	new side = built_in(id),job[64]
	if(side)
		ARP_H9_JobShown(id,job,charsmax(job))
	job[32] = 0
	w_byte(10)
	w_byte(side)
	w_text(job)
	w_byte(sizeof(g_SideName))
	for(new i;i < sizeof(g_SideName);i++)
	{
		w_byte(i + 1)
		w_short(65535)
		w_byte(g_SideHere[i] < 0 ? 255 : min(254,g_SideHere[i]))
		w_text(g_SideName[i])
		w_text(g_SideLeader[i])
	}
	w_end(id,send)
}

// The next lines, in so many messages at most; the rest a moment later
win_rows(id,own,most)
{
	new r[ROW],i = g_WRow[id],size = min(FC_LIST,ArraySize(g_Rows)),n
	for(new sent;sent < most;sent++)
	{
		n = 0
		w_byte(9)
		w_byte(i == 0)
		w_byte(0)
		w_short(g_RowsNum)
		w_byte(0)
		for(;i < size;i++)
		{
			ArrayGetArray(g_Rows,i,r)
			if(g_WLen + 10 + strlen(r[R_NAME]) + strlen(r[R_LEADER]) > FW_MSG)
				break
			w_row(r,own)
			n++
		}
		g_WB[2] = i >= size ? 1 : 0
		g_WB[5] = n
		w_end(id,true)
		if(i >= size)
		{
			g_WRow[id] = -1
			return
		}
	}
	g_WRow[id] = i
	set_task(0.1,"win_rows_more",FW_TASK + 2 * (MAX_PLAYERS + 1) + id)
}

public win_rows_more(task)
{
	new id = task - FW_TASK - 2 * (MAX_PLAYERS + 1),f[FAC],rank
	if(!g_Win[id] || g_WRow[id] < 0)
		return
	if(!g_StKnown[id] || !win_uses(id))
	{
		win_close(id,true)
		return
	}

	// another list than the one that was begun: from the start
	new own = win_fac(id,f,rank) < 0 ? 0 : f[F_NUM]
	if(g_RowsSum + own != g_WRows[id])
	{
		g_WRows[id] = g_RowsSum + own
		g_WRow[id] = 0
	}
	win_rows(id,own,6)
}

// Who can be invited, from this player on; the rest of a long list a moment later
win_people(id,from)
{
	new f[FAC],rank,name[32],n,sent
	if(win_fac(id,f,rank) < 0 || !(rank_rights(f,rank) & FACTION_INVITE))
		return

	w_people(from == 1)
	for(new p = from;p <= MAX_PLAYERS;p++)
	{
		if(p == id || !g_StKnown[p] || !is_user_connected(p) || mem_find(g_StKey[p]) >= 0)
			continue
		get_user_name(p,name,31)
		clean_text(name)
		if(g_WLen + 3 + strlen(name) > FW_MSG)
		{
			g_WB[3] = n
			w_end(id,true)
			n = 0
			if(++sent >= 6)
			{
				g_WPeople[id] = p
				set_task(0.1,"win_people_more",FW_TASK + MAX_PLAYERS + 1 + id)
				return
			}
			w_people(false)
		}
		w_short(get_user_userid(p))
		w_text(name)
		n++
	}
	g_WB[2] = 1
	g_WB[3] = n
	w_end(id,true)
}

w_people(bool:first)
{
	w_byte(7)
	w_byte(first ? 1 : 0)
	w_byte(0)
	w_byte(0)
}

public win_people_more(task)
{
	new id = task - FW_TASK - MAX_PLAYERS - 1
	if(g_Win[id] && g_StKnown[id] && win_uses(id))
		win_people(id,g_WPeople[id])
}

// text: as the chat has it
win_note(id,const text[])
{
	if(id < 1 || id > MAX_PLAYERS || !g_Win[id] || !win_uses(id))
		return

	static shown[160]
	copy(shown,charsmax(shown),text)
	if(arp_credit_sign(id))
		arp_credit_convert(shown,sizeof(shown),false)
	w_byte(8)
	w_text(shown)
	w_end(id,true)
}

// ---- what its player wants

bool:win_pick(id,who)
{
	if(who < 1 || who > ArraySize(g_WKeys))
	{
		say(id,"That person is not in the faction.")
		return false
	}
	ArrayGetString(g_WKeys,who - 1,g_MKey[id],charsmax(g_MKey[]))

	return true
}

// The rank r of the rank names with this mark: false when they are others by now
bool:win_rank(id,mark,r)
{
	new f[FAC],rank
	if(win_fac(id,f,rank) < 0 || win_mark(f) != mark)
	{
		say(id,"The ranks have changed. Look again.")
		return false
	}
	g_MRank[id] = r

	return true
}

public CmdWin(id)
{
	if(id < 1 || id > MAX_PLAYERS || !g_Up || !char_here(id) || !win_uses(id))
		return PLUGIN_HANDLED

	// FW_RATE commands a second, and as many at once
	new Float:now = get_gametime(),what[12],a[64],b[32],c[8]
	g_WTok[id] = floatmin(float(FW_RATE),g_WTok[id] + floatmax(0.0,now - g_WTokAt[id]) * FW_RATE)
	g_WTokAt[id] = now
	read_argv(1,what,charsmax(what))
	if(equal(what,"close"))
	{
		win_close(id,false)
		return PLUGIN_HANDLED
	}
	if(g_WTok[id] < 1.0)
		return PLUGIN_HANDLED
	g_WTok[id] -= 1.0

	if(equal(what,"open"))
		return CmdFaction(id)
	if(!g_Win[id])
		return PLUGIN_HANDLED

	read_argv(2,a,charsmax(a))
	read_argv(3,b,charsmax(b))
	trim(a)
	new num = str_to_num(a)
	if(equal(what,"people"))
	{
		remove_task(FW_TASK + MAX_PLAYERS + 1 + id)
		win_people(id,1)
	}
	else if(equal(what,"up") || equal(what,"down"))
	{
		if(win_pick(id,num))
			do_rank(id,what[0] == 'u' ? -1 : 1)
	}
	else if(equal(what,"dismiss"))
	{
		if(win_pick(id,num))
			do_dismiss(id)
	}
	else if(equal(what,"leader"))
	{
		if(win_pick(id,num))
			do_leader(id)
	}
	else if(equal(what,"invite"))
		do_invite(id,num)
	else if(equal(what,"right"))
	{
		new f[FAC],rank,r = str_to_num(b),k
		read_argv(4,c,charsmax(c))
		k = str_to_num(c)
		read_argv(5,c,charsmax(c))
		if(win_rank(id,num,r) && win_fac(id,f,rank) >= 0 && r >= 1 && r < f[F_RANKS] && k >= 0 && k < FACTION_RIGHTS && (f[F_RIGHTS + r] & (1 << k) ? 1 : 0) != (str_to_num(c) ? 1 : 0))
			do_right(id,k)
	}
	else if(equal(what,"rname"))
	{
		read_argv(4,a,charsmax(a))
		if(win_rank(id,num,str_to_num(b)))
			do_rank_name(id,a,false)
	}
	else if(equal(what,"radd"))
		do_rank_name(id,a,true)
	else if(equal(what,"rdel"))
	{
		if(win_rank(id,num,str_to_num(b)))
			do_rank_del(id)
	}
	else if(equal(what,"rpay"))
	{
		read_argv(4,a,charsmax(a))
		if(win_rank(id,num,str_to_num(b)))
			do_rank_pay(id,a)
	}
	else if(equal(what,"plaque"))
	{
		new f[FAC],rank
		if(a[0] && win_fac(id,f,rank) >= 0 && f[F_HIDE] != (num ? 0 : 1))
			do_plaque(id,num ? 0 : 1)
	}
	else if(equal(what,"model"))
	{
		new k = num ? model_at(b) + 1 : 0
		if(a[0])
			do_model(id,num && !k ? -1 : k)
	}
	else if(equal(what,"side"))
		side_open(id)
	else if(equal(what,"leave"))
		do_leave(id)
	else if(equal(what,"end"))
		do_end(id,a)
	else if(equal(what,"found"))
	{
		if(found_ok(id,a))
			do_found(id)
	}
	else if(equal(what,"join"))
	{
		g_MFac[id] = num
		do_join(id)
	}
	else if(equal(what,"rel"))
	{
		read_argv(4,c,charsmax(c))
		g_MSide[id] = num
		for(new k;k < sizeof(g_RelAct);k++)
			if(equal(b,g_RelAct[k]))
				do_relate(id,num,k,str_to_num(c))
	}
	win_look(id)

	return PLUGIN_HANDLED
}

// ---------------------------------------------------------------------------------------------------------------------- relations
//
// Two sides are neutral, friends or at war: the factions that players made, the Republic and the Insurrection, as numbers of ARP_H9_SideOf. War is declared by one side and begins
// at once. Friends, and peace in a war, are asked for and come with the other side's yes. Either ends a friendship. A faction's leader decides for it; for the Republic and the
// Insurrection the ARP administrators do (arp_h9_relation), or with the central books H9's site admins. Those two are always at war with each other, and nobody changes that.
// What it means is the other plugins': they ask the core (ARP_H9_Relation), and the core asks here. With arp_h9_factions_relations 0 everybody is neutral.

bool:rel_on()
	return get_pcvar_num(p_On) && get_pcvar_num(p_Rel) && (!g_StCentral || g_RelsGiven)

public ARP_H9_RelationAsk(sideA,sideB)
{
	if(!g_Up || !get_pcvar_num(p_On) || !get_pcvar_num(p_Rel))
		return H9_RELASK_NEUTRAL
	if(sideA <= sizeof(g_SideName) && sideB <= sizeof(g_SideName))
		return H9_RELASK_WAR

	new asked

	return rel_get(sideA,sideB,asked)
}

rel_find(a,b)
{
	new lo = min(a,b),hi = max(a,b)
	for(new i = ArraySize(g_Rels) - 1;i >= 0;i--)
		if(ArrayGetCell(g_Rels,i,RL_A) == lo && ArrayGetCell(g_Rels,i,RL_B) == hi)
			return i

	return -1
}

// H9_RELASK_*. asked: the side that waits for the other's answer, 0 for none
rel_get(a,b,&asked)
{
	new i = rel_find(a,b)
	asked = i < 0 ? 0 : ArrayGetCell(g_Rels,i,RL_ASKED)

	return i < 0 ? H9_RELASK_NEUTRAL : ArrayGetCell(g_Rels,i,RL_STATE)
}

rel_set(a,b,stand,asked)
{
	new r[REL],i = rel_find(a,b)
	r[RL_A] = min(a,b)
	r[RL_B] = max(a,b)
	r[RL_STATE] = stand
	r[RL_ASKED] = asked
	if(stand == H9_RELASK_NEUTRAL && !asked)
	{
		if(i >= 0)
			ArrayDeleteItem(g_Rels,i)
	}
	else if(i >= 0)
		ArraySetArray(g_Rels,i,r)
	else
		ArrayPushArray(g_Rels,r)
}

// A faction is no more
rel_forget(side)
{
	for(new i = ArraySize(g_Rels) - 1;i >= 0;i--)
		if(ArrayGetCell(g_Rels,i,RL_A) == side || ArrayGetCell(g_Rels,i,RL_B) == side)
			ArrayDeleteItem(g_Rels,i)
}

// The other side of the row i, 0 when it is not about this side
rel_other(i,side)
{
	new a = ArrayGetCell(g_Rels,i,RL_A),b = ArrayGetCell(g_Rels,i,RL_B)

	return a == side ? b : b == side ? a : 0
}

// The place of the row whose first cell is this number, -1 for none
row_find(Array:list,num)
{
	for(new i = ArraySize(list) - 1;i >= 0;i--)
		if(ArrayGetCell(list,i,0) == num)
			return i

	return -1
}

side_name(side,out[],len)
{
	new i,r[ROW]
	if(side <= sizeof(g_SideName))
		return copy(out,len,side >= 1 ? g_SideName[side - 1] : "")

	new num = side - ARP_H9_SIDE_BASE
	if(fac_find(num) < 0 && g_StCentral)
	{
		i = row_find(g_All,num)
		if(i >= 0)
		{
			ArrayGetArray(g_All,i,r)
			return copy(out,len,r[R_NAME])
		}
	}

	return ARP_H9_FactionAsk(num,out,len + 1)
}

// To everybody of a side who is here
say_side(side,const text[])
{
	if(side > ARP_H9_SIDE_BASE)
	{
		say_fac(side - ARP_H9_SIDE_BASE,"%s",text)
		return
	}
	for(new id = 1;id <= MAX_PLAYERS;id++)
		if(is_user_connected(id) && !is_user_bot(id) && built_in(id) == side)
			say(id,"%s",text)
}

// To who decides for a side: a faction's leader; for the two others the administrators who are here
say_lead(side,const fmt[],any:...)
{
	static text[160]
	vformat(text,charsmax(text),fmt,3)
	for(new id = 1;id <= MAX_PLAYERS;id++)
	{
		if(!is_user_connected(id) || is_user_bot(id))
			continue
		if(side > ARP_H9_SIDE_BASE)
		{
			new m = g_In[id] == side - ARP_H9_SIDE_BASE ? mem_find(g_StKey[id]) : -1
			if(m >= 0 && !ArrayGetCell(g_Mems,m,M_RANK))
				say(id,"%s",text)
		}
		else if(!g_StCentral && ARP_PlayerReady(id) && ARP_AdminAccess(id) > 0)
			say(id,"%s",text)
	}
}

// What has changed between two sides, for those of them who are here
rel_told(a,b,had,asked,stand,ask_now)
{
	new x[28],y[28],text[128]
	side_name(a,x,charsmax(x))
	side_name(b,y,charsmax(y))
	if(stand != had)
	{
		formatex(text,charsmax(text),stand == H9_RELASK_WAR ? "%s and %s are at war." : stand == H9_RELASK_FRIENDS ? "%s and %s are friends now." : had == H9_RELASK_WAR ? "%s and %s have made peace." : "%s and %s are friends no longer.",x,y)
		say_side(a,text)
		say_side(b,text)
		log_amx("[ARP] factions: %s",text)
		return
	}
	if(ask_now == asked)
		return

	new from = ask_now ? ask_now : asked,to = from == a ? b : a
	if(from != a)
	{
		copy(text,charsmax(text),x)
		copy(x,charsmax(x),y)
		copy(y,charsmax(y),text)
	}
	if(!ask_now)
	{
		say_lead(from,"%s says no to %s.",y,stand == H9_RELASK_WAR ? "peace" : "being friends")
		say_lead(to,"%s hears that your answer is no.",x)
		return
	}
	say_lead(from,"%s has been asked %s.",y,stand == H9_RELASK_WAR ? "for peace" : "to be friends")
	if(to > ARP_H9_SIDE_BASE)
		say_lead(to,"%s asks %s. Say /faction and open Relations to answer.",x,stand == H9_RELASK_WAR ? "for peace" : "to be friends")
	else
		say_lead(to,"%s asks the %s %s. In the console: arp_h9_relation %d %d accept (or refuse)",x,y,stand == H9_RELASK_WAR ? "for peace" : "to be friends",to,from - ARP_H9_SIDE_BASE)
}

// What a side does towards another one, in this server's own books. was: the relation that who does it has seen. False: error says why not
bool:rel_do(side,to,act,was,const who[],error[],len)
{
	new asked,had = rel_get(side,to,asked),stand = had,ask_now,name[28]
	error[0] = 0
	if(to == side || to < 1 || (to > sizeof(g_SideName) && fac_find(to - ARP_H9_SIDE_BASE) < 0))
	{
		copy(error,len,"There is no such faction any more.")
		return false
	}
	if(side <= sizeof(g_SideName) && to <= sizeof(g_SideName))
	{
		copy(error,len,"The Middle Sea Republic and the Insurgency are always at war.")
		return false
	}

	side_name(to,name,charsmax(name))
	new bool:fits = was == had
	switch(act)
	{
		case RA_WAR:
		{
			if(fits && had == H9_RELASK_FRIENDS)
			{
				formatex(error,len,"You are friends with %s: end the friendship first.",name)
				return false
			}
			fits = fits && had == H9_RELASK_NEUTRAL
			stand = H9_RELASK_WAR
		}
		case RA_FRIENDS,RA_PEACE:
		{
			fits = fits && had == (act == RA_PEACE ? H9_RELASK_WAR : H9_RELASK_NEUTRAL)
			if(fits && asked == side)
			{
				formatex(error,len,"You have asked %s already.",name)
				return false
			}
			// both want it
			if(asked == to)
				stand = act == RA_PEACE ? H9_RELASK_NEUTRAL : H9_RELASK_FRIENDS
			else
				ask_now = side
		}
		case RA_END:
		{
			fits = fits && had == H9_RELASK_FRIENDS
			stand = H9_RELASK_NEUTRAL
		}
		case RA_ACCEPT,RA_REFUSE:
		{
			fits = fits && asked == to
			if(act == RA_ACCEPT)
				stand = had == H9_RELASK_WAR ? H9_RELASK_NEUTRAL : H9_RELASK_FRIENDS
		}
		default: fits = false
	}
	if(!fits)
	{
		copy(error,len,"That has changed in the meantime. Look again.")
		return false
	}

	rel_set(side,to,stand,ask_now)
	st_begin()
	st_touch(0)
	if(stand || ask_now)
		st_add("INSERT OR REPLACE INTO arp_h9_faction_relations (a,b,state,asked) VALUES (%d,%d,%d,%d);",min(side,to),max(side,to),stand,ask_now)
	else
		st_add("DELETE FROM arp_h9_faction_relations WHERE a=%d AND b=%d;",min(side,to),max(side,to))
	if(side > ARP_H9_SIDE_BASE)
		st_line(side - ARP_H9_SIDE_BASE,who,"%s towards side %d, %s",g_RelAct[act],to,name)
	if(to > ARP_H9_SIDE_BASE)
		st_line(to - ARP_H9_SIDE_BASE,who,"%s by side %d",g_RelAct[act],side)
	st_commit()
	rel_told(side,to,had,asked,stand,ask_now)

	return true
}

// All rows again, after a change with one has failed
st_rels()
{
	new r[REL]
	st_begin()
	st_touch(0)
	st_add("DELETE FROM arp_h9_faction_relations;")
	for(new i;i < ArraySize(g_Rels);i++)
	{
		ArrayGetArray(g_Rels,i,r)
		st_add("%s(%d,%d,%d,%d)",i ? "," : "INSERT INTO arp_h9_faction_relations (a,b,state,asked) VALUES ",r[RL_A],r[RL_B],r[RL_STATE],r[RL_ASKED])
	}
	if(ArraySize(g_Rels))
		st_add(";")
	st_commit()
}

// The leader, from a menu or the window
do_relate(id,to,act,was)
{
	new f[FAC],rank,rights,error[96]
	if(mine(id,f,rank,rights) < 0)
		return
	if(!rel_on())
	{
		say(id,"Relations are switched off on this server.")
		return
	}
	if(rank)
	{
		say(id,"Only the leader decides about relations.")
		return
	}
	if(act < 0 || act >= sizeof(g_RelAct))
		return
	if(g_StCentral)
	{
		op(id,A_REL,0,0,0,"",0,"^"do^":^"relation^",^"with^":%d,^"act^":^"%s^",^"was^":%d",to > ARP_H9_SIDE_BASE ? to - ARP_H9_SIDE_BASE : to,g_RelAct[act],was)
		return
	}

	if(!rel_do(ARP_H9_SIDE_BASE + f[F_NUM],to,act,was,g_StKey[id],error,charsmax(error)))
		say(id,"%s",error)
	menu_rel(id)
}

// ---- the text menus

new const g_RelWord[][] = {"neutral","friends","at war"}

// Every other side, in the window's order: the two that are always there, who waits for an answer, wars, friends, the rest
rel_list(own,out[],most)
{
	new n,side,asked,stand,size = ArraySize(g_Rows),all[FC_LIST],alls
	for(new i;i < size && alls < FC_LIST;i++)
		if(ARP_H9_SIDE_BASE + ArrayGetCell(g_Rows,i,R_NUM) != own)
			all[alls++] = ARP_H9_SIDE_BASE + ArrayGetCell(g_Rows,i,R_NUM)
	for(new i;i < ArraySize(g_Rels) && alls < FC_LIST;i++)
	{
		side = rel_other(i,own)
		if(side > ARP_H9_SIDE_BASE && row_find(g_Rows,side - ARP_H9_SIDE_BASE) < 0)
			all[alls++] = side
	}

	for(side = 1;side <= sizeof(g_SideName) && n < most;side++)
		out[n++] = side
	for(new group;group < 4;group++)
		for(new i;i < alls && n < most;i++)
		{
			stand = rel_get(own,all[i],asked)
			if((asked ? 0 : stand == H9_RELASK_WAR ? 1 : stand == H9_RELASK_FRIENDS ? 2 : 3) == group)
				out[n++] = all[i]
		}

	return n
}

menu_rels(id,page)
{
	new f[FAC],rank,rights,sides[FC_LIST + sizeof(g_SideName)],name[28],asked,stand
	if(!rel_on() || mine(id,f,rank,rights) < 0)
		return

	all_ask()
	rows_make()
	new own = ARP_H9_SIDE_BASE + f[F_NUM],num = rel_list(own,sides,sizeof(sides))
	page = clamp(page,0,(num - 1) / FC_PAGE)
	g_List[id] = L_RELS
	g_LPage[id] = page
	menu_begin(id,f[F_NAME])
	menu_line("Relations with the other factions")
	menu_gap()
	for(new i = page * FC_PAGE;i < num && i < (page + 1) * FC_PAGE;i++)
	{
		side_name(sides[i],name,charsmax(name))
		stand = rel_get(own,sides[i],asked)
		menu_row(id,A_PICK,sides[i],"%s: %s%s",name,g_RelWord[stand],!asked ? "" : asked == own ? " (you asked)" : " (they ask)")
	}
	if(page)
		menu_row(id,A_PREV,0,"Back")
	if((page + 1) * FC_PAGE < num)
		menu_row(id,A_NEXT,0,"More")
	menu_row(id,A_MAIN,0,"The faction")
	menu_show(id)
}

// The side g_MSide. What is chosen is done only while the relation is still the one that is shown (g_MWas)
menu_rel(id)
{
	new f[FAC],rank,rights,name[28],asked,to = g_MSide[id]
	if(win_uses(id))
	{
		win_look(id)
		return
	}
	if(!rel_on() || to < 1 || mine(id,f,rank,rights) < 0 || !side_name(to,name,charsmax(name)))
		return

	new own = ARP_H9_SIDE_BASE + f[F_NUM],stand = rel_get(own,to,asked)
	g_MWas[id] = stand
	menu_begin(id,name)
	menu_line("%s and %s: %s",f[F_NAME],name,g_RelWord[stand])
	menu_line("%s",stand == H9_RELASK_WAR ? "Harming each other is no crime and raises no bounty." : stand == H9_RELASK_FRIENDS ? "You cannot harm each other." : "Harming each other is a crime, as with anybody.")
	if(asked)
		menu_line("%s %s.",asked == own ? "You asked" : "They ask",stand == H9_RELASK_WAR ? "for peace" : "to be friends")
	if(rank)
		menu_line("Only the leader decides about relations.")
	menu_gap()
	if(!rank)
	{
		if(asked == to)
		{
			menu_row(id,A_REL,RA_ACCEPT,"Accept")
			menu_row(id,A_REL,RA_REFUSE,"Refuse")
		}
		else if(stand != H9_RELASK_FRIENDS)
			menu_row(id,asked ? A_NONE : A_REL,stand == H9_RELASK_WAR ? RA_PEACE : RA_FRIENDS,stand == H9_RELASK_WAR ? "Ask for peace" : "Ask to be friends")
		if(stand == H9_RELASK_FRIENDS)
			menu_row(id,A_REL,RA_END,"End the friendship")
		if(stand == H9_RELASK_NEUTRAL)
			menu_row(id,A_RELWAR,0,"Declare war")
	}
	menu_row(id,A_RELS,0,"Relations")
	menu_show(id)
}

menu_war(id)
{
	new name[28]
	if(g_MSide[id] >= 1 && side_name(g_MSide[id],name,charsmax(name)))
		menu_confirm(id,name,A_RELWAR_YES,"Declare war","The war with %s begins at once, for both. It ends when both leaders want peace.",name)
}

// ---- the window's part

// The relations of the player's faction, when they are not as the window has them
win_rels(id)
{
	new own = rel_own(id),sum
	if(g_WRel[id] >= 0)
		return

	sum = rel_sum(own)
	if(sum == g_WRels[id])
		return
	g_WRels[id] = sum
	g_WRel[id] = 0
	win_rels_send(id,own,4)
}

// The side of the player's faction, 0 when it has no relations to show
rel_own(id)
{
	new f[FAC],rank

	return rel_on() && win_fac(id,f,rank) >= 0 ? ARP_H9_SIDE_BASE + f[F_NUM] : 0
}

rel_sum(own)
{
	g_WSum = own + 1
	for(new i;own && i < ArraySize(g_Rels);i++)
		if(w_rel(i,own))
			w_end(0,false)

	return g_WSum
}

bool:w_rel(i,own)
{
	new side = rel_other(i,own),name[28],asked = ArrayGetCell(g_Rels,i,RL_ASKED)
	if(!side)
		return false

	side_name(side,name,charsmax(name))
	if(g_WLen + 6 + strlen(name) > FW_MSG)
		return false
	w_long(side)
	w_byte(ArrayGetCell(g_Rels,i,RL_STATE) | (!asked ? 0 : asked == own ? 8 : 4))
	w_text(name)

	return true
}

win_rels_send(id,own,most)
{
	new i = g_WRel[id],size = own ? ArraySize(g_Rels) : 0,n
	for(new sent;sent < most;sent++)
	{
		n = 0
		w_byte(11)
		w_byte(i == 0)
		w_byte(0)
		w_byte(0)
		for(;i < size;i++)
			if(w_rel(i,own))
				n++
			else if(rel_other(i,own))
				break
		g_WB[2] = i >= size ? 1 : 0
		g_WB[3] = n
		w_end(id,true)
		if(i >= size)
		{
			g_WRel[id] = -1
			return
		}
	}
	g_WRel[id] = i
	set_task(0.1,"win_rels_more",FW_TASK + 3 * (MAX_PLAYERS + 1) + id)
}

public win_rels_more(task)
{
	new id = task - FW_TASK - 3 * (MAX_PLAYERS + 1)
	if(!g_Win[id] || g_WRel[id] < 0)
		return
	if(!g_StKnown[id] || !win_uses(id))
	{
		win_close(id,true)
		return
	}

	// other relations than those that were begun: from the start
	new own = rel_own(id),sum = rel_sum(own)
	if(sum != g_WRels[id])
	{
		g_WRels[id] = sum
		g_WRel[id] = 0
	}
	win_rels_send(id,own,6)
}

// ---- the Republic and the Insurrection on a server with its own books: arp_h9_relation <1 Republic|2 Insurgency> <faction> <war|friends|peace|end|accept|refuse>

public CmdRelation(id,level,cid)
{
	#pragma unused level

	new a[24],what[12],who[36],error[96],name[28],side,to,asked,act = -1
	if(!ARP_CmdAccess(id,cid,1))
		return PLUGIN_HANDLED
	if(!g_Up || !get_pcvar_num(p_On) || !get_pcvar_num(p_Rel))
	{
		console_print(id,"[ARP] relations are off: arp_h9_factions and arp_h9_factions_relations")
		return PLUGIN_HANDLED
	}
	if(g_StCentral)
	{
		console_print(id,"[ARP] this server's factions are HAVOC 9's central ones: H9's site admins speak for the Republic and the Insurgency")
		return PLUGIN_HANDLED
	}

	read_argv(1,a,charsmax(a))
	side = equal(a,"1") || equali(a,"republic") || equali(a,"msr") ? 1 : equal(a,"2") || equali(a,"insurgency") || equali(a,"insurrection") ? 2 : 0
	read_argv(2,a,charsmax(a))
	to = ARP_H9_SIDE_BASE + max(0,str_to_num(a))
	read_argv(3,what,charsmax(what))
	for(new k;k < sizeof(g_RelAct);k++)
		if(equali(what,g_RelAct[k]))
			act = k
	if(!side || act < 0)
	{
		console_print(id,"[ARP] arp_h9_relation <1 Republic | 2 Insurgency> <faction's number> <war | friends | peace | end | accept | refuse>")
		for(new i;i < ArraySize(g_Rels);i++)
		{
			side = ArrayGetCell(g_Rels,i,RL_A)
			to = ArrayGetCell(g_Rels,i,RL_B)
			if(side > sizeof(g_SideName))
				continue
			asked = ArrayGetCell(g_Rels,i,RL_ASKED)
			side_name(to,name,charsmax(name))
			console_print(id,"  %d %s, %d %s: %s%s",side,g_SideName[side - 1],to - ARP_H9_SIDE_BASE,name,g_RelWord[ArrayGetCell(g_Rels,i,RL_STATE)],!asked ? "" : asked == side ? ", asked by the side" : ", asked by the faction")
		}
		return PLUGIN_HANDLED
	}

	if(id)
		get_user_authid(id,who,charsmax(who))
	else
		copy(who,charsmax(who),"console")
	if(rel_do(side,to,act,rel_get(side,to,asked),who,error,charsmax(error)))
	{
		side_name(to,name,charsmax(name))
		console_print(id,"[ARP] %s and %s: %s",g_SideName[side - 1],name,g_RelWord[rel_get(side,to,asked)])
	}
	else
		console_print(id,"[ARP] %s",error)

	return PLUGIN_HANDLED
}

// ---- the central database's, with the faction that is coming in (H9Factions_In). with 0: it names its relations from here on. asked: 1 they ask, 2 the faction does

public H9Factions_InRel(with,stand,asked)
{
	new r[REL],side = ARP_H9_SIDE_BASE + g_InFac[F_NUM]
	if(!with)
	{
		g_RelsIn = true
		ArrayClear(g_InRels)
		return
	}
	if(!g_RelsIn || with < 0 || (with > sizeof(g_SideName) && with <= FC_CENTRAL) || stand < H9_RELASK_NEUTRAL || stand > H9_RELASK_WAR)
		return

	r[RL_A] = with > sizeof(g_SideName) ? ARP_H9_SIDE_BASE + with : with
	r[RL_STATE] = stand
	r[RL_ASKED] = asked == 1 ? r[RL_A] : asked == 2 ? side : 0
	ArrayPushArray(g_InRels,r)
}

// They are taken over, and who is here hears what is new. known: the faction was known here before
rel_in(side,bool:known)
{
	new r[REL],other,asked,had
	if(!g_RelsIn)
		return

	g_RelsIn = false
	g_RelsGiven = true
	for(new i = ArraySize(g_Rels) - 1;i >= 0;i--)
	{
		other = rel_other(i,side)
		if(other && row_find(g_InRels,other) < 0)
		{
			r[RL_A] = other
			r[RL_STATE] = H9_RELASK_NEUTRAL
			r[RL_ASKED] = 0
			ArrayPushArray(g_InRels,r)
		}
	}
	for(new i;i < ArraySize(g_InRels);i++)
	{
		ArrayGetArray(g_InRels,i,r)
		other = r[RL_A]
		had = rel_get(side,other,asked)
		if(had == r[RL_STATE] && asked == r[RL_ASKED])
			continue
		rel_set(side,other,r[RL_STATE],r[RL_ASKED])
		if(rel_on() && (known || (other > ARP_H9_SIDE_BASE && fac_find(other - ARP_H9_SIDE_BASE) >= 0)))
			rel_told(side,other,had,asked,r[RL_STATE],r[RL_ASKED])
	}
}

// ---------------------------------------------------------------------------------------------------------------------- the bank terminal

// ARP_NPCs asks at a bank or an ATM. ent 0: whether the player has a faction with a bank, 1 or 0. ent: the terminal, where its menu comes up.
public ARP_H9_FactionBank(id,ent)
{
	if(!g_Up || id < 1 || id > MAX_PLAYERS || !get_pcvar_num(p_On) || !char_here(id))
		return 0

	new f[FAC],rank
	if(win_fac(id,f,rank) < 0)
		return 0
	if(ent > 0)
	{
		g_Term[id] = ent
		g_Fresh = true
		menu_bank(id)
	}

	return 1
}

// Whether the player still stands at the terminal; says so when not
bool:at_bank(id)
	return g_Term[id] > 0 && is_user_alive(id) && is_valid_ent(g_Term[id]) && ARP_NpcDistance(id,g_Term[id]) ? true : false

menu_bank(id)
{
	new f[FAC],rank,rights
	if(!at_bank(id) || mine(id,f,rank,rights) < 0)
		return

	menu_begin(id,"The faction's bank")
	menu_line("%s has $%d.",f[F_NAME],f[F_BANK])
	menu_line("You have $%d in the bank, $%d with you.",ARP_GetUserBank(id),ARP_GetUserWallet(id))
	menu_gap()
	menu_row(id,A_IN,0,"Pay in")
	menu_row(id,rights & FACTION_BANK && f[F_BANK] > 0 ? A_OUT : A_NONE,0,rights & FACTION_BANK ? "Take out" : "Take out (not your rank)")
	menu_show(id,true)
}

// ---------------------------------------------------------------------------------------------------------------------- the towns' treasuries (ARP_H9Treasury)

public MenuTreasury(id)
	h9_treasury_rates_menu(id)

// What a faction's bank holds (callfunc, ARP_H9Treasury), -1 for no such faction
public H9Factions_Bank(num)
{
	new i = g_Up ? fac_find(num) : -1

	return i < 0 ? -1 : ArrayGetCell(g_Facs,i,F_BANK)
}

// Money between a town's treasury and the faction's bank, at the treasury's console (callfunc, ARP_H9Treasury). amount > 0: into the faction's bank, which the treasury has given already;
// amount < 0: out of it, which the treasury takes when this says 1. The officer's rank needs FACTION_BANK. Local books: 1 done, at once. The central books: 2, on its way: the sum goes
// through his bank (into the faction's bank as his own payment, out of it as his own taking), and what is left in his bank when the answer comes goes to the treasury (treasury_back).
// 0: refused, and he was told why.
public H9Factions_Treasury(id,amount,const town[])
{
	if(!g_Up || id < 1 || id > MAX_PLAYERS || !get_pcvar_num(p_On) || !char_here(id) || !amount)
		return 0

	new f[FAC],rank,rights,i = mine(id,f,rank,rights),bank,wallet,n = amount > 0 ? amount : -amount
	if(i < 0)
		return 0
	if(!(rights & FACTION_BANK))
	{
		say(id,"Your rank may not move the faction's money.")
		return 0
	}
	if(g_Wait[id])
	{
		say(id,"One moment: what you did before is still being written.")
		return 0
	}
	if(amount > 0 && f[F_BANK] > FC_BANK - n)
	{
		say(id,"The faction's bank does not hold that much.")
		return 0
	}
	if(amount < 0 && n > f[F_BANK])
	{
		say(id,"The faction's bank has $%d.",f[F_BANK])
		return 0
	}

	if(g_StCentral)
	{
		bank = ARP_GetUserBank(id)
		wallet = ARP_GetUserWallet(id)
		if(bank > FC_BANK - n)
		{
			say(id,"Your bank account does not hold that much.")
			return 0
		}
		if(amount > 0)
		{
			// the treasury's money is his for a moment, and he pays it in: his bank is as it was
			ARP_SetUserBank(id,bank + n)
			op(id,A_TIN,1,bank,wallet,town,n,"^"do^":^"pay^",^"amount^":%d",n)
			if(g_Wait[id] != A_TIN)
			{
				ARP_SetUserBank(id,bank)
				return 0
			}
		}
		else
		{
			op(id,A_TOUT,1,bank + n,wallet,town,n,"^"do^":^"take^",^"amount^":%d",n)
			if(g_Wait[id] != A_TOUT)
				return 0
		}
		return 2
	}

	f[F_BANK] += amount
	ArraySetArray(g_Facs,i,f)
	st_begin()
	st_fac(i)
	st_line(f[F_NUM],g_StKey[id],"moved %d %s the treasury of %s, the bank has %d",n,amount > 0 ? "from" : "to",town,f[F_BANK])
	st_commit()

	new name[32]
	get_user_name(id,name,31)
	clean_text(name)
	say_fac(f[F_NUM],"%s moved $%d %s the treasury of a town. %s has $%d now.",name,n,amount > 0 ? "into the bank from" : "out of the bank into",f[F_NAME],f[F_BANK])

	return 1
}

// the central books: what a move with a treasury left in his bank goes to it (ARP_H9Treasury takes it from his bank)
treasury_back(id,amount,const town[])
{
	if(amount < 1 || !town[0] || !h9_plugin_runs(H9TR_PLUGIN) || callfunc_begin("H9Treasury_Back",H9TR_PLUGIN) != 1)
	{
		log_amx("[ARP] factions: $%d of a move with the treasury of %s stays in the bank of %d: ARP_H9Treasury is not running",amount,town,id)
		return
	}

	callfunc_push_int(id)
	callfunc_push_int(amount)
	callfunc_push_str(town,false)
	callfunc_end()
}

// Whether the character with this key leads one of this server's own factions: 1 or 0 (callfunc, ARP_H9Chars: such a character is not deleted)
public H9Factions_Leads(const key[])
{
	if(!g_Up || !key[0] || !get_pcvar_num(p_On))
		return 0

	new m[MEM]
	for(new i = ArraySize(g_MemsOwn) - 1;i >= 0;i--)
	{
		ArrayGetArray(g_MemsOwn,i,m)
		if(!m[M_RANK] && equali(m[M_KEY],key))
			return 1
	}

	return 0
}

// ---------------------------------------------------------------------------------------------------------------------- payday

// The core, once a minute for each player on a roleplay map, and at the payday (ARP_H9_PaydayNow; always with arp_h9_payday 0). A plugin before this one that keeps the salary back (hunger, jail) ends the forward: no pay of the rank either.
public ARP_Salary(id)
{
	if(ARP_H9_PaydayNow() && g_Up && id >= 1 && id <= MAX_PLAYERS && get_pcvar_num(p_On) && char_here(id) && ARP_H9_RankPay(id) > 0)
		g_Due[id] = true

	return PLUGIN_CONTINUE
}

pay_forget(id)
{
	g_Due[id] = false
	g_ShortAt[id] = -1
	g_LeadAt[id] = -1
}

// Once a second: who has a payday is paid, all of a faction in one change
pay_tick()
{
	static was = -1
	new most = pay_most()
	if(most != was)
	{
		was = most
		tell_all()
	}

	for(new id = 1;id <= MAX_PLAYERS;id++)
	{
		if(!g_Due[id] && g_ShortAt[id] < 0 && g_LeadAt[id] < 0)
			continue

		new i = is_user_connected(id) && get_pcvar_num(p_On) && char_here(id) ? fac_find(g_In[id]) : -1
		if(i < 0)
		{
			pay_forget(id)
			continue
		}

		// money has come in since he was told: he is told again when that is not enough
		new bank = ArrayGetCell(g_Facs,i,F_BANK)
		if(g_ShortAt[id] >= 0)
			g_ShortAt[id] = bank > g_ShortAt[id] ? -1 : bank
		if(g_LeadAt[id] >= 0)
			g_LeadAt[id] = bank > g_LeadAt[id] ? -1 : bank

		if(!g_Due[id])
			continue
		if(g_StCentral)
			pay_ask(id,i)
		else
			pay_fac(i)
	}
}

// The members of one of this server's own factions whose payday it is, FC_PAID of them at most
pay_fac(i)
{
	new f[FAC],who[FC_PAID],pays[FC_PAID],n,sum
	ArrayGetArray(g_Facs,i,f)
	for(new id = 1;id <= MAX_PLAYERS && n < FC_PAID;id++)
	{
		if(!g_Due[id] || g_In[id] != f[F_NUM] || !is_user_connected(id) || !char_here(id))
			continue

		g_Due[id] = false
		new pay = ARP_H9_RankPay(id)
		if(pay < 1 || ARP_GetUserBank(id) > FC_BANK - pay)
			continue
		if(pay > f[F_BANK])
		{
			pay_short(id,f,pay)
			continue
		}
		f[F_BANK] -= pay
		sum += pay
		who[n] = id
		pays[n++] = pay
	}
	if(!n)
		return

	ArraySetArray(g_Facs,i,f)
	st_begin()
	st_touch(f[F_NUM])
	st_add("UPDATE arp_h9_factions SET bank=%d WHERE id=%d;",f[F_BANK],f[F_NUM])
	st_line(f[F_NUM],"payday","paid %d to %d, the bank has %d",sum,n,f[F_BANK])
	for(new k;k < n;k++)
		st_money(who[k],ARP_GetUserBank(who[k]) + pays[k],ARP_GetUserWallet(who[k]))
	st_commit()
	for(new k;k < n;k++)
	{
		ARP_SetUserBank(who[k],ARP_GetUserBank(who[k]) + pays[k])
		central_soon(who[k])
	}
}

// The central database pays him, when nothing else of his is on its way. It reads the rank, the pay and the bank itself.
pay_ask(id,i)
{
	if(g_Wait[id])
		return

	new f[FAC],pay = ARP_H9_RankPay(id),done
	g_Due[id] = false
	ArrayGetArray(g_Facs,i,f)
	if(pay < 1)
		return
	if(pay > f[F_BANK])
	{
		pay_short(id,f,pay)
		return
	}
	if(central_begin("H9Central_Op"))
	{
		callfunc_push_int(id)
		callfunc_push_str("^"do^":^"wage^"",false)
		done = callfunc_end()
	}
	if(done != 1)
	{
		g_Due[id] = true
		return
	}

	g_Wait[id] = A_WAGE
	g_WaitAt[id] = 0
}

// The bank does not have his pay: he and the leader hear it once, and again after money has come in that is not enough either
pay_short(id,const f[FAC],pay)
{
	if(g_ShortAt[id] < 0)
		say(id,"%s cannot pay you $%d: its bank has $%d.",f[F_NAME],pay,f[F_BANK])
	g_ShortAt[id] = f[F_BANK]

	for(new p = 1;p <= MAX_PLAYERS;p++)
	{
		if(g_In[p] != f[F_NUM] || !is_user_connected(p))
			continue
		new m = mem_find(g_StKey[p])
		if(m < 0 || ArrayGetCell(g_Mems,m,M_RANK))
			continue
		if(g_LeadAt[p] < 0 && p != id)
			say(p,"%s cannot pay all its members: its bank has $%d.",f[F_NAME],f[F_BANK])
		g_LeadAt[p] = f[F_BANK]
	}
}

// ---- the server console: arp_h9_faction list | rename <number> <name> | end <number>

public CmdAdmin()
{
	new what[16],arg[16],text[64],f[FAC]
	read_argv(1,what,charsmax(what))
	read_argv(2,arg,charsmax(arg))
	read_argv(3,text,charsmax(text))
	if(!g_Up)
	{
		server_print("[ARP] factions are off (arp_h9_factions 0 as the map loaded), or the database could not be read.")
		return PLUGIN_HANDLED
	}

	new i = fac_find(str_to_num(arg))
	if(g_StCentral && (equali(what,"rename") || equali(what,"end")))
	{
		server_print("[ARP] this server's factions are HAVOC 9's central ones: H9's site admins rename or end them on havoc9.org")
		return PLUGIN_HANDLED
	}
	if(equali(what,"rename") || equali(what,"end"))
	{
		if(i < 0)
		{
			server_print("[ARP] there is no faction %s: arp_h9_faction list",arg)
			return PLUGIN_HANDLED
		}
		ArrayGetArray(g_Facs,i,f)
		if(equali(what,"end"))
		{
			fac_end(i,"console",0)
			server_print("[ARP] %s is no more.",f[F_NAME])
			return PLUGIN_HANDLED
		}

		new name[28]
		if(!name_ok(text,name,3,24) || !title_free(name,f[F_NUM]))
		{
			server_print("[ARP] a name has 3 to 24 letters, digits, spaces and - ' . & and is not taken")
			return PLUGIN_HANDLED
		}
		st_begin()
		st_line(f[F_NUM],"console","renamed from %s to %s",f[F_NAME],name)
		copy(f[F_NAME],charsmax(f[F_NAME]),name)
		ArraySetArray(g_Facs,i,f)
		st_fac(i)
		st_commit()

		// the game hears the new title with the number
		for(new id = 1;id <= MAX_PLAYERS;id++)
			if(g_In[id] == f[F_NUM] && p_Lib)
				server_cmd("h9_faction %d %d ^"%s^"",id,f[F_NUM],name)
		say_fac(f[F_NUM],"Your faction is called %s now.",name)
		server_print("[ARP] faction %d is called %s now.",f[F_NUM],name)
		return PLUGIN_HANDLED
	}

	server_print("[ARP] factions: %d. arp_h9_faction list | rename <number> <name> | end <number>",ArraySize(g_Facs))
	for(new k;k < ArraySize(g_Facs);k++)
	{
		new m[MEM],leader[32]
		ArrayGetArray(g_Facs,k,f)
		for(new n = ArraySize(g_Mems) - 1;n >= 0;n--)
		{
			ArrayGetArray(g_Mems,n,m)
			if(m[M_FAC] == f[F_NUM] && !m[M_RANK])
				copy(leader,charsmax(leader),m[M_NAME])
		}
		server_print("  %d %s: leader %s, %d members, bank %d, %d ranks",f[F_NUM],f[F_NAME],leader[0] ? leader : "-",mem_count(f[F_NUM]),f[F_BANK],f[F_RANKS])
	}

	return PLUGIN_HANDLED
}

// ---------------------------------------------------------------------------------------------------------------------- the central database
//
// On a central server (docs\ARP_CENTRAL.txt) the books are HAVOC 9's (h9web arpfactions.js), the same on every such server. Nothing is changed here first: what a player does goes
// to the database with his save (H9Central_Op), it decides, and what it answers is taken over whole (H9Factions_In ... H9Factions_InEnd). What a thing costs is taken from him as it
// is sent; what he gets, or gets back, ARP_H9Central adds when the answer comes.
//
// The map decides once where the books are. This server's own factions stay in its own database, with the low numbers; the central ones begin at FC_CENTRAL + 1.

books(what)
{
	if(g_Books == what)
		return

	g_Books = what
	g_StCentral = what == B_CENTRAL
	g_Facs = g_StCentral ? g_FacsC : g_FacsOwn
	g_Mems = g_StCentral ? g_MemsC : g_MemsOwn
	g_Rels = g_StCentral ? g_RelsC : g_RelsOwn
	g_RowsAt = -9.0
	for(new id = 1;id <= MAX_PLAYERS;id++)
	{
		g_StKnown[id] = false
		g_StKey[id][0] = 0
		if(!is_user_connected(id))
			continue
		if(!g_StCentral && g_Ready[id])
			st_loaded(id)
		tell(id)
	}
	if(g_StCentral)
		log_amx("[ARP] factions: they are HAVOC 9's central ones on this map; this server's own %d stay in its database",ArraySize(g_FacsOwn))
}

// A plugin that is in the list and runs. A call into one that did not load would end the caller's function
bool:runs(const file[])
{
	new plugin = is_plugin_loaded(file,true),t[2],status[16]
	if(plugin < 0)
		return false

	get_plugin(plugin,t,1,t,1,t,1,t,1,status,charsmax(status))

	return equal(status,"running") || equal(status,"debug")
}

bool:central_begin(const func[])
	return runs("ARP_H9Central.amxx") && callfunc_begin(func,"ARP_H9Central.amxx") == 1

// Where the books are: asked until ARP_H9Central knows, and after that only an end of central on this map changes it
books_look()
{
	static since
	new now = get_systime(),what
	if(!since)
		since = now

	// H9Central_State: 0 not used on this server, 1 used, 2 not known yet
	if(central_begin("H9Central_State"))
		what = callfunc_end()
	if(what == 2 && g_Books == B_WAIT && now - since >= 30)
	{
		if(central_begin("H9Central_Local"))
			callfunc_end()
		// ARP_H9Central waits longer while h9_presence is still reaching havoc9.org: the factions wait with it
		what = 0
		if(central_begin("H9Central_State"))
			what = callfunc_end()
	}
	if(what != 2)
		books(what ? B_CENTRAL : B_LOCAL)
}

// What ARP_H9Central knows may be old by a minute: it asks now
books_fresh()
{
	if(central_begin("H9Central_RenewSoon"))
		callfunc_end()
}

// ---- what a player does

// Sent to the database. json: the op's fields (h9web arpfactions.js), of names that name_ok has passed. cost: bank and wallet are what is left of his money.
// text and num: what the answer's message needs.
op(id,act,cost,bank,wallet,const text[],num,const fmt[],any:...)
{
	static json[192]
	vformat(json,charsmax(json),fmt,9)
	if(g_Wait[id])
	{
		say(id,"%s",g_Wait[id] == A_WAGE ? "One moment: your pay is just being written." : "One moment: what you did before is still being written.")
		return
	}

	new was = ARP_GetUserBank(id),had = ARP_GetUserWallet(id),done
	if(cost)
	{
		ARP_SetUserBank(id,bank)
		ARP_SetUserWallet(id,wallet)
	}
	if(central_begin("H9Central_Op"))
	{
		callfunc_push_int(id)
		callfunc_push_str(json,false)
		done = callfunc_end()
	}
	if(done != 1)
	{
		if(cost)
		{
			ARP_SetUserBank(id,was)
			ARP_SetUserWallet(id,had)
		}
		say(id,"That cannot be done now. Try again in a moment.")
		return
	}

	g_Wait[id] = act
	g_WaitAt[id] = get_systime() + 10
	copy(g_WText[id],charsmax(g_WText[]),text)
	g_WNum[id] = num
}

// The database's answer. The factions it is about are here already, as they are now. num: the faction
// Another plugin's op is answered here too (ARP_Core's owe, about no faction). One player has one op on its way at a time, so it is not this plugin's when he waits for none.
public H9Factions_Answer(id,ok,num,delta,const message[])
{
	if(id < 1 || id > MAX_PLAYERS || !is_user_connected(id))
		return

	new act = g_Wait[id]
	if(act == A_NONE || (ok && num < 1))
	{
		if(!ok)
			say(id,"%s",message)
		return
	}
	g_Wait[id] = A_NONE
	if(!g_StCentral)
		return

	new own[32],f[FAC],i = fac_find(num)
	if(i >= 0)
		ArrayGetArray(g_Facs,i,f)

	// a move between a town's treasury and the faction's bank (H9Factions_Treasury): the money that is in his bank now goes to the treasury, from a move into the faction's bank that
	// was refused (its sum is back in his bank) or from a move out of it that was made
	if(act == A_TIN || act == A_TOUT)
	{
		if((act == A_TIN && !ok) || (act == A_TOUT && ok))
			treasury_back(id,g_WNum[id],g_WText[id])
		if(!ok)
		{
			say(id,"%s",message)
			return
		}
		get_user_name(id,own,31)
		clean_text(own)
		say_fac(num,"%s moved $%d %s the treasury of a town. %s has $%d now.",own,g_WNum[id],act == A_TIN ? "into the bank from" : "out of the bank into",f[F_NAME],f[F_BANK])
		return
	}
	if(act == A_WAGE)
	{
		new pay = ARP_H9_RankPay(id)
		if(!ok && i >= 0 && num == g_In[id] && pay > f[F_BANK])
			pay_short(id,f,pay)
		return
	}
	if(!ok)
	{
		say(id,"%s",message)
		return
	}

	new m = mem_find(g_StKey[id])
	if(m >= 0)
	{
		new mem[MEM]
		ArrayGetArray(g_Mems,m,mem)
		copy(own,31,mem[M_NAME])
	}
	else
	{
		get_user_name(id,own,31)
		clean_text(own)
	}

	switch(act)
	{
		case A_FOUND_YES:
		{
			say(0,"%s has founded the faction %s.",own,f[F_NAME])
			menu_main(id)
		}
		case A_INVITE:
		{
			new to = find_player("k",g_WNum[id])
			if(to && g_StKnown[to])
				invite_give(id,to,f,own)
		}
		case A_JOIN_YES: say_fac(num,"%s has joined %s.",own,f[F_NAME])
		case A_LEAVE_YES:
		{
			say(id,"You have left %s.",f[F_NAME])
			say_fac(num,"%s has left %s.",own,f[F_NAME])
		}
		case A_DISMISS:
		{
			say_fac(num,"%s is no longer in %s.",g_WText[id],f[F_NAME])
			list_open(id,L_MEMBERS)
		}
		case A_UP:
		{
			if(g_WNum[id] >= 0 && g_WNum[id] < f[F_RANKS])
				say_fac(num,"%s is now %s of %s.",g_WText[id],f[F_RNAMES + g_WNum[id] * FC_RNAME],f[F_NAME])
			menu_member(id)
		}
		case A_LEADER_YES: say_fac(num,"%s leads %s now.",g_WText[id],f[F_NAME])
		case A_PLAQUE:
		{
			plaque_said(f)
			menu_main(id)
		}
		case A_MODEL:
		{
			model_said(f)
			menu_main(id)
		}
		case A_REL: menu_rel(id)
		case A_SELF: if(m >= 0) self_said(id,f,clamp(ArrayGetCell(g_Mems,m,M_RANK),0,FC_RANKS - 1))
		case A_RIGHT,A_RNAME,A_RPAY: menu_rank(id)
		case A_RNEW:
		{
			g_MRank[id] = max(1,f[F_RANKS] - 1)
			menu_rank(id)
		}
		case A_RDEL:
		{
			say(id,"The rank %s is gone.",g_WText[id])
			list_open(id,L_RANKS)
		}
		case A_IN,A_OUT:
		{
			say_fac(num,"%s %s $%d. %s has $%d now.",own,act == A_IN ? "paid in" : "took out",g_WNum[id],f[F_NAME],f[F_BANK])
			menu_bank(id)
		}
		case A_DISSOLVE:
		{
			if(delta > 0)
				say(id,"%s is no more. Its bank had $%d, which is in your bank account.",g_WText[id],delta)
			else
				say(id,"%s is no more.",g_WText[id])
		}
	}
	win_look(id)
}

// ---- players

// His central character is in play
public H9Factions_Ready(id,const member[])
{
	if(!g_Up || id < 1 || id > MAX_PLAYERS)
		return

	books(B_CENTRAL)
	copy(g_StKey[id],charsmax(g_StKey[]),member)
	g_StKnown[id] = member[0] != 0
	g_Wait[id] = A_NONE
	char_in(id)
	tell(id)
}

// It is let go, or is about to be loaded again
public H9Factions_Gone(id)
{
	if(!g_StCentral || id < 1 || id > MAX_PLAYERS || !g_StKnown[id])
		return

	char_out(id)
}

// ---- the factions as the database has them

// One begins. 0: what is here is newer. hidden: 0 from a caller that does not name it. model: named only when the database knows models
public H9Factions_In(num,rev,bank,const name[],hidden,const model[])
{
	if(!g_Up || num <= FC_CENTRAL)
		return 0

	books(B_CENTRAL)
	new i = fac_find(num)
	if(i >= 0 && ArrayGetCell(g_Facs,i,F_REV) > rev)
		return 0

	arrayset(g_InFac,0,sizeof(g_InFac))
	g_RelsIn = false
	g_InFac[F_NUM] = num
	g_InFac[F_REV] = rev
	g_InFac[F_BANK] = bank
	g_InFac[F_HIDE] = numargs() > 4 && hidden ? 1 : 0
	if(numargs() > 5)
	{
		g_ModelGiven = true
		if(model_ok(model))
			copy(g_InFac[F_MODEL],charsmax(g_InFac[F_MODEL]),model)
	}
	copy(g_InFac[F_NAME],charsmax(g_InFac[F_NAME]),name)
	clean_text(g_InFac[F_NAME])
	for(new k = ArraySize(g_Mems) - 1;k >= 0;k--)
		if(ArrayGetCell(g_Mems,k,M_FAC) == num)
			ArrayDeleteItem(g_Mems,k)

	return 1
}

// pay: 0 from a caller that does not name it
public H9Factions_InRank(const name[],rights,pay)
{
	new r = g_InFac[F_RANKS]
	if(r >= FC_RANKS)
		return

	copy(g_InFac[F_RNAMES + r * FC_RNAME],FC_RNAME - 1,name)
	g_InFac[F_RIGHTS + r] = rights & FACTION_ALL
	g_InFac[F_PAY + r] = numargs() > 2 ? clamp(pay,0,FC_PAY) : 0
	g_InFac[F_RANKS]++
}

// hidden: 0 from a caller that does not name it
public H9Factions_InMember(const key[],const name[],rank,hidden)
{
	// he may stand in another one still, as it was before he changed
	new k = mem_find(key),m[MEM]
	if(k >= 0)
		ArrayDeleteItem(g_Mems,k)

	m[M_FAC] = g_InFac[F_NUM]
	m[M_RANK] = rank
	m[M_HIDE] = numargs() > 3 && hidden ? 1 : 0
	copy(m[M_KEY],charsmax(m[M_KEY]),key)
	copy(m[M_NAME],charsmax(m[M_NAME]),name)
	clean_text(m[M_NAME])
	ArrayPushArray(g_Mems,m)
}

public H9Factions_InEnd()
{
	new i = fac_find(g_InFac[F_NUM]),bool:title,f[FAC]
	if(i >= 0)
	{
		ArrayGetArray(g_Facs,i,f)
		title = !equal(f[F_NAME],g_InFac[F_NAME])
		ArraySetArray(g_Facs,i,g_InFac)
	}
	else
		ArrayPushArray(g_Facs,g_InFac)
	unknown_off(g_InFac[F_NUM])
	rel_in(ARP_H9_SIDE_BASE + g_InFac[F_NUM],i >= 0)

	// the game hears a new title with the number
	if(title && p_Lib)
		for(new id = 1;id <= MAX_PLAYERS;id++)
			if(g_In[id] == g_InFac[F_NUM] && is_user_connected(id))
				server_cmd("h9_faction %d %d ^"%s^"",id,g_InFac[F_NUM],g_InFac[F_NAME])
	tell_all()
}

// There is none with that number any more
public H9Factions_Dead(num)
{
	if(!g_StCentral || num <= FC_CENTRAL)
		return

	unknown_off(num)
	ArrayPushCell(g_Dead,num)
	rel_forget(ARP_H9_SIDE_BASE + num)
	new i = fac_find(num)
	if(i < 0)
		return

	ArrayDeleteItem(g_Facs,i)
	for(new k = ArraySize(g_Mems) - 1;k >= 0;k--)
		if(ArrayGetCell(g_Mems,k,M_FAC) == num)
			ArrayDeleteItem(g_Mems,k)
	tell_all()
}

unknown_off(num)
{
	new k = ArrayFindValue(g_Unknown,num)
	if(k >= 0)
		ArrayDeleteItem(g_Unknown,k)
}

// The factions known here and their revs, for the next renew: [number,rev],... (makes no callfunc of its own)
public H9Factions_Known(out[],len)
{
	new n,at
	out[0] = 0
	if(!g_StCentral)
		return 0

	for(new i = ArraySize(g_Unknown) - 1;i >= 0 && n < FC_KNOWN && at < len - 24;i--,n++)
		at += formatex(out[at],len - at,"%s[%d,0]",n ? "," : "",ArrayGetCell(g_Unknown,i))
	for(new i = ArraySize(g_Facs) - 1;i >= 0 && n < FC_KNOWN && at < len - 24;i--,n++)
		at += formatex(out[at],len - at,"%s[%d,%d]",n ? "," : "",ArrayGetCell(g_Facs,i,F_NUM),ArrayGetCell(g_Facs,i,F_REV))

	return n
}

// The title of a number that is not in the books in use: one of this server's own on a central map, or a central one that is not known yet (a town's holder, a ship's crew).
// 0: there is none
title_other(num,title[],len)
{
	if(num > FC_CENTRAL)
	{
		if(ArrayFindValue(g_Dead,num) >= 0)
			return 0
		if(ArrayFindValue(g_Unknown,num) < 0)
		{
			ArrayPushCell(g_Unknown,num)
			g_Fresh = true
		}
		return copy(title,len - 1,"A faction")
	}

	new f[FAC]
	for(new i = g_StCentral ? ArraySize(g_FacsOwn) - 1 : -1;i >= 0;i--)
	{
		ArrayGetArray(g_FacsOwn,i,f)
		if(f[F_NUM] == num)
			return copy(title,len - 1,f[F_NAME])
	}

	return 0
}
