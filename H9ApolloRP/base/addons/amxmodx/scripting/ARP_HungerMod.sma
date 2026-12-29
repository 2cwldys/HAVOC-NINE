#include <amxmodx>
#include <amxmisc>
#include <ApolloRP>
#include <engine>
#include <fakemeta>
#include <hamsandwich>
#include <ApolloRP_H9Cfg>

new g_Soda
new g_Fries
new g_Milk
new g_Hotdog
new g_Pizza
new g_Hamburger
new g_Pasta
new g_Steak
new g_Water	// H9: the Water Bottle (arp_h9_water), 0: there is none

new p_HungerEnabled
new p_ThirstEnabled
new p_ThirstKeep

new g_Thirst[MAX_PLAYERS + 1]	// 0 (quenched) to 100; kept in the database under the character's key once his row has been read (the kept thirst, below), and a death starts it again at 0

new g_ThirstKey[MAX_PLAYERS + 1][36]	// the key his row is kept under, as it was when he loaded ("": nothing is read or written for him)
new g_ThirstKnown[MAX_PLAYERS + 1]	// 0: his row has not been read, and his thirst is in memory alone; 1: it has been asked for; 2: it has been read (or he has none), and g_Thirst is what is written
new g_ThirstSeq[MAX_PLAYERS + 1]	// the count of his joins, so that the answer to an old read is ignored
new g_ThirstTable[64]	// the name of the table (thirst_table_name)
new g_ThirstMade	// the table is there
new Float:g_ThirstFailUntil	// after a query failed nothing is tried before this game time

#define THIRST_BACKOFF 60.0	// seconds nothing is tried again after the database failed

#define THIRST_SQL_TABLE_SQLITE "CREATE TABLE IF NOT EXISTS %s (authid VARCHAR(36),thirst INT(11),UNIQUE (authid))"
#define THIRST_SQL_TABLE_MYSQL  "CREATE TABLE IF NOT EXISTS %s (authid VARCHAR(36),thirst INT(11),UNIQUE KEY (authid))"
#define THIRST_SQL_READ         "SELECT thirst FROM %s WHERE authid='%s'"
#define THIRST_SQL_PUT_SQLITE   "INSERT OR REPLACE INTO %s (authid,thirst) VALUES ('%s',%d)"
#define THIRST_SQL_PUT_MYSQL    "REPLACE INTO %s (authid,thirst) VALUES ('%s',%d)"

new g_Starving[MAX_PLAYERS + 1]
new g_Eating[MAX_PLAYERS + 1]

// H9: hunger and thirst that are felt and that kill (arp_h9_starve, Starve below)
new const g_StomachSounds[][] = {"h9/survival/stomach1.wav","h9/survival/stomach2.wav","h9/survival/stomach3.wav"}
new const g_MouthSounds[][] = {"h9/survival/mouth1.wav","h9/survival/mouth2.wav","h9/survival/mouth3.wav"}
new p_Starve
new p_StarveDamage
new p_StarveEvery
new p_StarveNoiseMin
new p_StarveNoiseMax
new bool:g_StarveHeard	// the sounds are there
new g_StarveEnt	// what hurts a starving player: its class is the cause in the log
new Float:g_NoiseAt[MAX_PLAYERS + 1]	// when his belly or his mouth is heard next, 0.0: he is neither hungry nor thirsty enough
new Float:g_HurtAt[MAX_PLAYERS + 1]	// when he is hurt next, 0.0: he is not starving to death

public ARP_Init()
{
	ARP_RegisterPlugin("Hunger Mod",ARP_VERSION,"The Apollo RP Team","Creates hunger-related items and settings")
	
	p_HungerEnabled = register_cvar("arp_hunger_enabled","1")
	p_ThirstEnabled = register_cvar("arp_thirst_enabled","1")
	
	// 1: a character's thirst is kept in the database, as his hunger is, and comes back when he joins again; 0: thirst is in memory alone, and a player who joins starts at 0
	p_ThirstKeep = register_cvar("arp_h9_thirst_keep","1")
	
	ARP_RegisterEvent("HUD_Render","EventHudRender")
	ARP_RegisterEvent("Player_Ready","EventPlayerReady")
	ARP_RegisterEvent("Player_Save","EventPlayerSave")
	
	set_task(15.0,"SetHunger",_,_,_,"b")
	set_task(1.0,"CheckHunger",_,_,_,"b")
	set_task(15.0,"SetThirst",_,_,_,"b")

	// H9: 1: a belly or a dry mouth is heard above 90 of the need, and with both needs at 100 a player is hurt until he eats or drinks; 0: stock ARP, needs harm nobody
	p_Starve = register_cvar("arp_h9_starve","0")
	p_StarveDamage = register_cvar("arp_h9_starve_damage","2")
	p_StarveEvery = register_cvar("arp_h9_starve_every","5")
	p_StarveNoiseMin = register_cvar("arp_h9_starve_noise_min","25")
	p_StarveNoiseMax = register_cvar("arp_h9_starve_noise_max","45")
	register_cvar("arp_h9_water","0")
	set_task(1.0,"Starve",_,_,_,"b")
}

public plugin_precache()
{
	if(!h9_cfg_num("arp_h9_starve",0)) return

	new Path[96]
	g_StarveHeard = true
	for(new Count;Count < sizeof g_StomachSounds + sizeof g_MouthSounds;Count++)
	{
		formatex(Path,95,"sound/%s",Count < sizeof g_StomachSounds ? g_StomachSounds[Count] : g_MouthSounds[Count - sizeof g_StomachSounds])
		if(file_exists(Path,true)) continue

		log_amx("[ARP] hunger: %s is missing: no hunger or thirst is heard",Path)
		g_StarveHeard = false
		return
	}
	for(new Count;Count < sizeof g_StomachSounds;Count++) precache_sound(g_StomachSounds[Count])
	for(new Count;Count < sizeof g_MouthSounds;Count++) precache_sound(g_MouthSounds[Count])
}

public plugin_init() register_event("DeathMsg","EventDeathMsg","a")

// Hunger and thirst grow, slow and starve on roleplay maps only. On an adventure map the food is there, and eating it counts for the character all the same,
// so what he has of both is on his screen there too (EventHudRender)
bool:HungerHere()
	return !cvar_exists("arp_h9_adventure_on") || !get_cvar_num("arp_h9_adventure_on")

public CheckHunger()
{
	if(!get_pcvar_num(p_HungerEnabled) || !HungerHere()) return
	
	new Players[MAX_PLAYERS],Playersnum,id,Hunger
	get_players(Players,Playersnum)
	
	for(new Count;Count < Playersnum;Count++)
	{
		id = Players[Count]
		if(!is_user_alive(id)) continue
		
		Hunger = ARP_GetUserHunger(id)
		
		if(!g_Starving[id] && Hunger >= 75)
		{					
			client_print(id,print_chat,"[ARP] You are starting to get very hungry.")
			g_Starving[id] = 1
			ARP_SetUserSpeed(id,Speed_Mul,0.75)
		}
		else if(g_Starving[id] == 1 && Hunger >= 90)
		{
			client_print(id,print_chat,"[ARP] You are starving. You will no longer receive a salary until you eat.")
			g_Starving[id] = 2
		}
		else if(g_Starving[id] && Hunger < 75)
		{
			ARP_SetUserSpeed(id,Speed_Mul,1.0/0.75)
			g_Starving[id] = 0
		}
		else if(g_Starving[id] == 2 && Hunger < 90)
			g_Starving[id] = 1
	}
}

// H9: once a second (arp_h9_starve 1, roleplay maps only). Above 90 of a need the belly or the dry mouth is heard now and then, by the player and faintly by who stands right beside him.
// With every need that is switched on at 100 he is hurt arp_h9_starve_damage every arp_h9_starve_every seconds, until he eats or drinks or is dead.
public Starve()
{
	if(!get_pcvar_num(p_Starve) || !HungerHere()) return

	new Hungry = get_pcvar_num(p_HungerEnabled),Thirsty = get_pcvar_num(p_ThirstEnabled)
	if(!Hungry && !Thirsty) return

	new Players[MAX_PLAYERS],Playersnum,id,Float:Now = get_gametime()
	get_players(Players,Playersnum,"ach")

	for(new Count;Count < Playersnum;Count++)
	{
		id = Players[Count]

		// not loaded, or in the character screen
		if(!ARP_PlayerReady(id) || pev(id,pev_iuser1) || (Thirsty && g_ThirstKnown[id] == 1)) continue

		new Hunger = Hungry ? ARP_GetUserHunger(id) : 0,Thirst = Thirsty ? g_Thirst[id] : 0

		if(Hunger <= 90 && Thirst <= 90)
			g_NoiseAt[id] = 0.0
		else if(g_NoiseAt[id] <= 0.0)
			g_NoiseAt[id] = Now + random_float(2.0,8.0)
		else if(Now >= g_NoiseAt[id])
		{
			new Float:Least = floatmax(5.0,get_pcvar_float(p_StarveNoiseMin))
			g_NoiseAt[id] = Now + random_float(Least,floatmax(Least + 0.1,get_pcvar_float(p_StarveNoiseMax)))
			StarveNoise(id,Hunger > 90 && (Thirst <= 90 || random_num(0,1)))
		}

		if((Hungry && Hunger < 100) || (Thirsty && Thirst < 100))
			g_HurtAt[id] = 0.0
		else if(g_HurtAt[id] <= 0.0)
		{
			g_HurtAt[id] = Now + floatmax(1.0,get_pcvar_float(p_StarveEvery))
			client_print(id,print_chat,"[ARP] You are dying of %s. Find something to eat or drink.",!Thirsty ? "hunger" : !Hungry ? "thirst" : "hunger and thirst")
		}
		else if(Now >= g_HurtAt[id] && StarveMay(id))
		{
			g_HurtAt[id] = Now + floatmax(1.0,get_pcvar_float(p_StarveEvery))
			StarveHurt(id,Hungry ? "Starved to death" : "Died of thirst")
		}
	}
}

StarveNoise(id,Stomach)
{
	if(!g_StarveHeard) return

	// ATTN 4 is gone at 250 units
	if(Stomach) emit_sound(id,CHAN_STATIC,g_StomachSounds[random_num(0,sizeof g_StomachSounds - 1)],0.45,4.0,0,random_num(92,106))
	else emit_sound(id,CHAN_STATIC,g_MouthSounds[random_num(0,sizeof g_MouthSounds - 1)],0.45,4.0,0,random_num(95,106))
}

// a plugin that is in the list and runs
bool:Runs(const File[])
{
	new Plugin = is_plugin_loaded(File,true),Temp[2],Status[16]
	if(Plugin < 0) return false

	get_plugin(Plugin,Temp,1,Temp,1,Temp,1,Temp,1,Status,15)
	return equal(Status,"running") || equal(Status,"debug")
}

// Nobody is starved in god mode, under the protection after a spawn (ARP_H9SpawnGuard takes his takedamage), in cuffs or in a jail
bool:StarveMay(id)
{
	new Float:Takes
	pev(id,pev_takedamage,Takes)
	if(Takes == 0.0 || pev(id,pev_flags) & FL_GODMODE) return false

	if(!Runs("ARP_JailMod.amxx") || callfunc_begin("H9_Restrained","ARP_JailMod.amxx") != 1) return true
	callfunc_push_int(id)
	return callfunc_end() ? false : true
}

// The game's own damage, with its red flash on every side, for what hurts him is where he is. It comes from within, as drowning does: neither armour nor a combat shielding stops it.
// No player is behind it, so nobody has a kill or a bounty of it
StarveHurt(id,const Cause[])
{
	if(get_pcvar_float(p_StarveDamage) < 1.0) return

	if(!pev_valid(g_StarveEnt))
	{
		g_StarveEnt = engfunc(EngFunc_CreateNamedEntity,engfunc(EngFunc_AllocString,"info_target"))
		if(!pev_valid(g_StarveEnt)) return
		set_pev(g_StarveEnt,pev_classname,"starvation")
	}

	new Float:Origin[3]
	pev(id,pev_origin,Origin)
	engfunc(EngFunc_SetOrigin,g_StarveEnt,Origin)

	// what the notice at a permanent death says of him
	if(Runs("ARP_H9Central.amxx") && callfunc_begin("H9Central_DeathBy","ARP_H9Central.amxx") == 1)
	{
		callfunc_push_int(id)
		callfunc_push_str(Cause,false)
		callfunc_end()
	}

	ExecuteHamB(Ham_TakeDamage,id,g_StarveEnt,g_StarveEnt,get_pcvar_float(p_StarveDamage),DMG_DROWN)
}

// H9: ARP_H9Fountains: a player drinks water that is no item. What is left of his thirst; -1: he is not thirsty; -2: there is no thirst here
public H9Hunger_Drink(id,Amount)
{
	if(!get_pcvar_num(p_ThirstEnabled) || g_ThirstKnown[id] == 1) return -2
	if(g_Thirst[id] <= 0) return -1

	return g_Thirst[id] = max(g_Thirst[id] - max(Amount,0),0)
}

public SetHunger()
{
	if(!get_pcvar_num(p_HungerEnabled) || !HungerHere() || random_num(0,5)) return
	
	new Players[MAX_PLAYERS],Playersnum,id
	get_players(Players,Playersnum)
	
	for(new Count;Count < Playersnum;Count++)
	{
		id = Players[Count]
		if(!is_user_alive(id)) continue
		
		ARP_SetUserHunger(id,ARP_GetUserHunger(id) + 1)
	}
}

// Thirst is a second need beside hunger: it rises faster than hunger and only a drink quenches it. It harms nobody by itself; with arp_h9_starve 1 both together do (Starve).
// Switched by arp_thirst_enabled; kept in the database, as hunger is, while arp_h9_thirst_keep is 1 (the kept thirst, below).
public SetThirst()
{
	if(!get_pcvar_num(p_ThirstEnabled) || !HungerHere() || random_num(0,2)) return

	new Players[MAX_PLAYERS],Playersnum,id
	get_players(Players,Playersnum)

	for(new Count;Count < Playersnum;Count++)
	{
		id = Players[Count]

		// a player whose row could not be read is asked for it again
		if(!g_ThirstKnown[id] && g_ThirstKey[id][0]) thirst_ask(id)

		if(!is_user_alive(id)) continue

		if(g_Thirst[id] < 100) g_Thirst[id]++
	}
}

public client_putinserver(id)
{
	g_Thirst[id] = 0
	g_ThirstKey[id][0] = 0
	g_ThirstKnown[id] = 0
	g_ThirstSeq[id]++
	g_NoiseAt[id] = g_HurtAt[id] = 0.0
}

public EventDeathMsg()
{
	new id = read_data(2)

	// H9: he is fed again, and as fast as before
	if(g_Starving[id] && is_user_connected(id)) ARP_SetUserSpeed(id,Speed_Mul,1.0/0.75)
	g_NoiseAt[id] = g_HurtAt[id] = 0.0

	// a death quenches the thirst, as ARP_Core's own death handler feeds the hunger
	g_Thirst[id] = 0
	client_disconnect(id)
}

public client_disconnect(id)
	g_Starving[id] = g_Eating[id] = 0

public ARP_Salary(id)
{
	if(get_pcvar_num(p_HungerEnabled) && g_Starving[id] == 2) return PLUGIN_HANDLED
	
	return PLUGIN_CONTINUE
}

// The second HUD: a living player's hunger and thirst as needs (a bar each in an H9 player's panel at the top right, the text "Hunger: 42%" for
// every other player) and, from 90 of a need, a status line under them (Starving, Dehydrated). Nothing of a need that is off, or while the account
// is still loading, and no thirst while its row is being read.
public EventHudRender(Name[],Data[],Len)
{
	new id = Data[0]
	if(!is_user_alive(id) || Data[1] != HUD_SEC || ARP_SqlHandle() == Empty_Handle || !ARP_PlayerReady(id))
		return
	
	new Hungry = get_pcvar_num(p_HungerEnabled),Thirsty = get_pcvar_num(p_ThirstEnabled) && g_ThirstKnown[id] != 1
	
	if(Hungry) ARP_AddNeedItem(id,"Hunger",ARP_GetUserHunger(id))
	if(Thirsty) ARP_AddNeedItem(id,"Thirst",g_Thirst[id])
	
	if(Hungry && g_Starving[id] == 2) ARP_AddHudItemKind(id,HUD_SEC,0,HUDK_STATUS,"Starving")
	if(Thirsty && g_Thirst[id] >= 90) ARP_AddHudItemKind(id,HUD_SEC,0,HUDK_STATUS,"Dehydrated")
}

// ---------------------------------------------------------------------------------------------------------------------- the kept thirst
//
// Thirst is kept in the database, as hunger is, and comes back when the character joins again (arp_h9_thirst_keep 1, with arp_thirst_enabled 1; with either at 0 nothing below reads or writes anything,
// no table is made, and thirst is in memory alone: a player who joins starts at 0). Hunger is a column of ARP_Core's users table; thirst is a table of its own, arp_h9_thirst (authid, thirst), made with
// CREATE TABLE IF NOT EXISTS the first time it is needed, with one row for each character under the key ARP keeps his rows under (ARP_GetUserKey), so a rename, a rejoin and a second character on an
// account cannot swap two characters' thirst. A map whose own users table is not arp_users has a table named after that table (thirst_table_name), as the property tax names its tables. No row of any ARP
// table is added or changed, and going back is dropping the table.
//
//   READ   the character has loaded (ARP_Core's Player_Ready): his row is asked for. Thirst is what it holds, or 0 for a character that has none, as hunger is for a new character. Until the answer comes,
//          and for a player whose row cannot be asked for or read (the database is down, the table cannot be made, a statement fails, his key is none), thirst is in memory alone and nothing of it is
//          written; a player whose row could not be read is asked again at the next passes of SetThirst.
//   WRITE  ARP_Core saves the character (its Player_Save event: every arp_save_interval seconds, when he leaves, at a map change and when the server stops, which are the moments his hunger is written):
//          his thirst is written with it, by one statement under his key. Only for a player whose row has been read, so a thirst that was never read does not write over what the database holds.
//   DEATH  a death sets thirst to 0 in memory, as ARP_Core's death handler does hunger; the 0 is written at the next save.
//
// A statement is run by the core's worker, in order with the core's own: the row of a player who joins again is read after the row of his last save was written. A failed statement is said once in the log
// and the database is left alone for a minute.

// the key of a player's character, the one ARP keeps his rows under (ARP_GetUserKey: his authid, or the key of his havoc9.org account); none for a bot, a player who is not here and an authid ARP does not
// save a character under (pending, LAN, unknown)
stock thirst_key(id,key[],len)
{
	key[0] = 0

	if(id < 1 || id > MAX_PLAYERS || !is_user_connected(id) || is_user_bot(id))
		return

	new authid[36]
	get_user_authid(id,authid,35)
	ARP_GetUserKey(id,key,len)

	if(equal(key,authid) && (containi(key,"PENDING") != -1 || containi(key,"LAN") != -1 || equali(key,"STEAM_0:0") || containi(key,"UNKNOWN") != -1))
		key[0] = 0
}

// the name of the table, once: arp_h9_thirst, and for a map whose users table is not arp_users that table's letters, digits and underscores after it, so that characters a map's own users table keeps apart
// keep their thirst apart
stock thirst_table_name()
{
	new users[64]

	ARP_GetTable(USERS,users,63)
	copy(g_ThirstTable,63,"arp_h9_thirst")

	if(equali(users,"arp_users"))
		return

	new n = strlen(g_ThirstTable)
	g_ThirstTable[n++] = '_'

	for(new i;users[i] && n < 63;i++)
	{
		new c = users[i]
		if((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_')
			g_ThirstTable[n++] = c
	}

	g_ThirstTable[n] = 0
}

// a failed query: said once in a while in the log, and the database is left alone for a time
stock thirst_db_fail(const what[],const why[])
{
	if(get_gametime() >= g_ThirstFailUntil)
		log_amx("[ARP] thirst: the database failed (%s: %s): thirst is not read or stored for now",what,why)

	g_ThirstFailUntil = get_gametime() + THIRST_BACKOFF
}

// whether the table is there (made once, here, with a query that waits: a few milliseconds, and the queries after it can rely on it)
stock bool:thirst_db_table()
{
	if(g_ThirstMade)
		return true

	thirst_table_name()

	new err,msg[128],Handle:db = SQL_Connect(ARP_SqlHandle(),err,msg,127)
	if(db == Empty_Handle || err)
	{
		thirst_db_fail("connect",msg)

		return false
	}

	new query[300]

	if(ARP_SqlMode() == MYSQL)
		formatex(query,299,THIRST_SQL_TABLE_MYSQL,g_ThirstTable)
	else
		formatex(query,299,THIRST_SQL_TABLE_SQLITE,g_ThirstTable)

	new Handle:st = SQL_PrepareQuery(db,"%s",query),bool:ok = SQL_Execute(st) ? true : false
	if(!ok)
		SQL_QueryError(st,msg,127)

	SQL_FreeHandle(st)
	SQL_FreeHandle(db)

	if(!ok)
	{
		thirst_db_fail("create",msg)

		return false
	}

	g_ThirstMade = 1

	return true
}

// whether thirst may be read and written now: it is on and kept, the database is up, nothing failed a moment ago, and the table is there
stock bool:thirst_db_ready()
{
	if(!get_pcvar_num(p_ThirstEnabled) || !get_pcvar_num(p_ThirstKeep) || get_gametime() < g_ThirstFailUntil || ARP_SqlHandle() == Empty_Handle)
		return false

	return thirst_db_table()
}

// the row of a player is asked for (thirst is what it holds, or 0 for a character that has none); the answer is ThirstDbRead
stock thirst_ask(id)
{
	if(!g_ThirstKey[id][0] || !thirst_db_ready())
		return

	new key[72],query[200],data[3]

	copy(key,71,g_ThirstKey[id])
	ARP_SqlEscape(key,71)
	formatex(query,199,THIRST_SQL_READ,g_ThirstTable,key)

	data[0] = id
	data[1] = get_user_userid(id)
	data[2] = g_ThirstSeq[id]

	g_ThirstKnown[id] = 1

	ARP_CleverQuery(ARP_SqlHandle(),"ThirstDbRead",query,data,3)
}

// the answer to the read of a row: his thirst is what it holds, unless he is gone (or another joined in his slot) meanwhile. A row that cannot be read leaves thirst in memory alone.
public ThirstDbRead(failstate,Handle:query,error[],errnum,data[],size,Float:queuetime)
{
	#pragma unused size,queuetime

	new id = data[0]

	if(id < 1 || id > MAX_PLAYERS || !is_user_connected(id) || get_user_userid(id) != data[1] || g_ThirstSeq[id] != data[2] || g_ThirstKnown[id] != 1)
		return PLUGIN_CONTINUE

	if(failstate != TQUERY_SUCCESS || errnum)
	{
		g_ThirstKnown[id] = 0
		thirst_db_fail("read",error)

		return PLUGIN_CONTINUE
	}

	g_Thirst[id] = SQL_NumResults(query) > 0 ? clamp(SQL_ReadResult(query,0),0,100) : 0
	g_ThirstKnown[id] = 2

	return PLUGIN_CONTINUE
}

// his thirst is written under his key, once his row has been read: a character whose row was not read is never written, so what the database holds is not written over
stock thirst_save(id)
{
	if(id < 1 || id > MAX_PLAYERS || g_ThirstKnown[id] != 2 || !g_ThirstKey[id][0] || !thirst_db_ready())
		return

	new key[72],query[200]

	copy(key,71,g_ThirstKey[id])
	ARP_SqlEscape(key,71)

	if(ARP_SqlMode() == MYSQL)
		formatex(query,199,THIRST_SQL_PUT_MYSQL,g_ThirstTable,key,g_Thirst[id])
	else
		formatex(query,199,THIRST_SQL_PUT_SQLITE,g_ThirstTable,key,g_Thirst[id])

	ARP_CleverQuery(ARP_SqlHandle(),"ThirstDbDone",query)
}

// the answer to a write: a failed one is said once, and the next save writes the thirst again
public ThirstDbDone(failstate,Handle:query,error[],errnum,data[],size,Float:queuetime)
{
	#pragma unused query,data,size,queuetime

	if(failstate != TQUERY_SUCCESS || errnum)
		thirst_db_fail("write",error)

	return PLUGIN_CONTINUE
}

// the character has loaded (ARP_Core's Player_Ready): with thirst kept, his row is asked for, once in his stay in the game
public EventPlayerReady(Name[],Data[],Len)
{
	#pragma unused Name,Len

	new id = Data[0]

	if(id < 1 || id > MAX_PLAYERS || g_ThirstKnown[id] || !get_pcvar_num(p_ThirstEnabled) || !get_pcvar_num(p_ThirstKeep))
		return PLUGIN_CONTINUE

	thirst_key(id,g_ThirstKey[id],35)
	thirst_ask(id)

	return PLUGIN_CONTINUE
}

// ARP_Core saves the character (every arp_save_interval seconds, when he leaves, at a map change, when the server stops): his thirst is written with it
public EventPlayerSave(Name[],Data[],Len)
{
	#pragma unused Name,Len

	thirst_save(Data[0])

	return PLUGIN_CONTINUE
}

public ARP_RegisterItems()
{
	g_Soda = ARP_RegisterItem("Soda","_Food","A can of soda, heals 5 hunger and, with thirst on, 35 thirst.",1)
	g_Fries = ARP_RegisterItem("Fries","_Food","A bag of fries, heals 10 hunger.",1)
	g_Milk = ARP_RegisterItem("Milk","_Food","A box of milk, heals 15 hunger and, with thirst on, 30 thirst.",1)
	g_Hotdog = ARP_RegisterItem("Hotdog","_Food","A weiner wrapped in bread, heals 25 hunger.",1)
	g_Pizza = ARP_RegisterItem("Pizza","_Food","A slice of pepperoni pizza, heals 30 hunger.",1)
	g_Hamburger = ARP_RegisterItem("Hamburger","_Food","A hamburger made of beef, heals 40 hunger.",1)
	g_Pasta = ARP_RegisterItem("Pasta","_Food","A plate of pasta with tomato sauce, heals 50 hunger.",1)
	g_Steak = ARP_RegisterItem("Steak","_Food","A long well cooked piece of beef, heals 80 hunger.",1)
	if(h9_cfg_num("arp_h9_water",0)) g_Water = ARP_RegisterItem("Water Bottle","_Food","A bottle of clean water, with thirst on heals 40 thirst.",1)
}

//public client_PreThink(id)
//	if(g_Starving[id] || g_Eating[id])
//		entity_set_float(id,EV_FL_maxspeed,g_MaxSpeed[id] / (1.5 * (g_Starving[id] ? 1 : 0) + 1.5 * g_Eating[id]))

public _Food(id,ItemId)
{
	if(g_Eating[id])
	{
		client_print(id,print_chat,"[ARP] You are already eating.")
		return ARP_SetUserItemNum(id,ItemId,ARP_GetUserItemNum(id,ItemId) + 1)
	}
	
	new CurArray[4],Msg[9] = "eating"
	CurArray[0] = id
	CurArray[1] = ItemId
	
	if(ItemId == g_Soda)
	{
		CurArray[2] = 5
		Msg = "drinking"
	}
	else if(ItemId == g_Fries)
		CurArray[2] = 10
	else if(ItemId == g_Milk)
	{
		CurArray[2] = 15
		Msg = "drinking"
	}
	else if(ItemId == g_Hotdog)
		CurArray[2] = 25
	else if(ItemId == g_Pizza)
		CurArray[2] = 30
	else if(ItemId == g_Hamburger)
		CurArray[2] = 40
	else if(ItemId == g_Pasta)
		CurArray[2] = 50
	else if(ItemId == g_Steak)
		CurArray[2] = 80
	else if(ItemId == g_Water)
		Msg = "drinking"

	CurArray[3] = Msg[0] == 'd' ? 1 : 0
	
	// H9: whoever is hungry at all may eat; it was refused while the food would still more hunger than he had, a steak below 80 of 100.
	// a drink also quenches thirst, so a thirsty player may drink with no hunger to heal
	if((ItemId == g_Water || ARP_GetUserHunger(id) < 1) && !(get_pcvar_num(p_ThirstEnabled) && g_Thirst[id] > 0 && (ItemId == g_Soda || ItemId == g_Milk || ItemId == g_Water)))
	{
		ARP_SetUserItemNum(id,ItemId,ARP_GetUserItemNum(id,ItemId) + 1)
		return client_print(id,print_chat,"[ARP] You are not %s.",ItemId == g_Water ? "thirsty" : Msg[0] == 'd' ? "hungry or thirsty" : "hungry")
	}
	
	new ItemName[33]
	ARP_GetItemName(ItemId,ItemName,32)
	
	client_print(id,print_chat,"[ARP] You are %s the %s.",Msg,ItemName)
	
	//if(!g_Starving[id]) g_MaxSpeed[id] = entity_get_float(id,EV_FL_maxspeed)
	if(HungerHere())
		ARP_SetUserSpeed(id,Speed_Mul,0.5)
	g_Eating[id] = 1
	
	ARP_ItemSet(id)

	set_task(1.0,"Eat",_,CurArray,4)
	
	return PLUGIN_CONTINUE
}

public Eat(CurArray[4])
{
	new id = CurArray[0],Food = CurArray[2],Hunger = ARP_GetUserHunger(id)
	
	if(Food > 5 && Hunger > 0)
	{
		Food -= 5
		ARP_SetUserHunger(id,Hunger - 5)
		
		CurArray[2] = Food

		set_task(1.0,"Eat",_,CurArray,4)
	}
	else
	{
		ARP_SetUserHunger(id,Hunger - Food)
		
		if(CurArray[1] == g_Soda) g_Thirst[id] = max(g_Thirst[id] - 35,0)
		else if(CurArray[1] == g_Milk) g_Thirst[id] = max(g_Thirst[id] - 30,0)
		else if(CurArray[1] == g_Water) g_Thirst[id] = max(g_Thirst[id] - 40,0)
		
		new ItemName[33]
		ARP_GetItemName(CurArray[1],ItemName,32)
		
		client_print(id,print_chat,"[ARP] You are done %s the %s.",CurArray[3] ? "drinking" : "eating",ItemName)
		
		ARP_ItemDone(id)
		
		if(HungerHere())
			ARP_SetUserSpeed(id,Speed_Mul,2.0)
		
		g_Eating[id] = 0
	}
}