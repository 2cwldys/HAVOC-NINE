#include <amxmodx>
#include <amxmisc>
#include <fakemeta>
#include <hamsandwich>
#include <ApolloRP>
#include <ApolloRP_H9Cfg>

// H9: ARP_H9CombatLog -- who leaves in the middle of a fight with another player pays for it (arp_h9_combatlog; docs\ARP_CENTRAL.txt). Central characters alone.
//
// THE FIGHT: damage between two real players, to health or to combat shielding, counts for both of them for arp_h9_combatlog seconds. A death ends it for the one who died, and for the other
// one if they fought nobody else since. Bots and monsters do not count.
//
// LEAVING is a disconnect, or the change to another character. The end of a map or of the server is none: the engine has put its players back to "connected" by then, and they are no longer
// found in the world. An administrator's kick or ban is none (amx_kick, amx_ban ...); the engine's own command kick, typed by the host or by rcon, cannot be told from a disconnect.
//
// THE PENALTY is a word in the character's central data, "<bank> <skills>", written with the last save (H9Central_FledGet) and read with the next load (H9Central_FledLoad), on whatever server
// that is. The bank pays at once, arp_h9_combatlog_bank percent of what is in it. The skills are the adventure plugin's and exist on adventure maps only, so their part waits for the first one
// the character comes to: arp_h9_combatlog_skills of them lose a level (msscript_skill_lose), and the event log says which.

#define CL_TICK  3.0
#define CL_KICK  2.0         // seconds after an administrator's kick in which a leave is not the player's own
#define CL_MOST  5           // fights whose skills can wait

new p_Time
new p_Bank
new p_Skills

new Float:g_Health
new Float:g_Until[MAX_PLAYERS + 1]       // in a fight until then, 0.0 none
new g_Foe[MAX_PLAYERS + 1]               // with whom, the last one
new Float:g_KickAt = -100.0

new bool:g_Loaded[MAX_PLAYERS + 1]       // a central character is in play
new g_Fine[MAX_PLAYERS + 1]              // what the bank paid: to be told
new g_Owed[MAX_PLAYERS + 1]              // fights whose skills are still to be lost
new bool:g_Logged[MAX_PLAYERS + 1]

public plugin_init()
{
	register_plugin("ARP - H9 Combat Logout","1.0","HAVOC 9")
	p_Time = register_cvar("arp_h9_combatlog","0")
	p_Bank = register_cvar("arp_h9_combatlog_bank","10")
	p_Skills = register_cvar("arp_h9_combatlog_skills","3")

	RegisterHam(Ham_TakeDamage,"player","HurtBefore")
	RegisterHam(Ham_TakeDamage,"player","HurtAfter",1)
	register_event("DeathMsg","Died","a")

	new const kicks[][] = {"amx_kick","amx_ban","amx_banip","amx_addban","amx_kickmenu","amx_banmenu"}
	for(new i;i < sizeof kicks;i++)
		register_concmd(kicks[i],"Kicking")

	set_task(CL_TICK,"Tick",_,_,_,"b")
}

public ARP_Init()
	ARP_RegisterPlugin("H9 Combat Logout","1.0","HAVOC 9","A penalty for leaving in a fight")

public ARP_Error(const Reason[])
	pause("d")

public client_putinserver(id)
{
	quiet(id)
	g_Loaded[id] = false
	g_Owed[id] = 0
	g_Fine[id] = 0
}

quiet(id)
{
	g_Until[id] = 0.0
	g_Foe[id] = 0
	g_Logged[id] = false
}

public Kicking()
{
	g_KickAt = get_gametime()

	return PLUGIN_CONTINUE
}

// ---------------------------------------------------------------------------------------------------------------------- the fight

// the player behind a blow: the one who struck it, or whose the thing is
striker(by)
{
	if(by > MAX_PLAYERS && pev_valid(by))
		by = pev(by,pev_owner)

	return by >= 1 && by <= MAX_PLAYERS && is_user_connected(by) ? by : 0
}

public HurtBefore(id)
	pev(id,pev_health,g_Health)

public HurtAfter(id,inflictor,by,Float:damage,bits)
{
	new Float:now
	pev(id,pev_health,now)
	if(now < g_Health)
		fight(id,striker(by))
}

// ARP_H9Shielding: a player's combat shielding took another's blow
public ARP_H9_ShieldTook(id,by)
	fight(id,by)

fight(id,by)
{
	new Float:time = get_pcvar_float(p_Time)
	if(time <= 0.0 || !by || by == id || is_user_bot(id) || is_user_bot(by) || !is_user_alive(by))
		return

	if(is_user_alive(id))
	{
		g_Until[id] = get_gametime() + time
		g_Foe[id] = by
	}
	g_Until[by] = get_gametime() + time
	g_Foe[by] = id
}

public Died()
{
	new id = read_data(2)
	if(id < 1 || id > MAX_PLAYERS)
		return

	new foe = g_Foe[id]
	quiet(id)
	if(foe && g_Foe[foe] == id)
		quiet(foe)
	new by = read_data(1)
	if(by >= 1 && by <= MAX_PLAYERS && g_Foe[by] == id)
		quiet(by)
}

// ---------------------------------------------------------------------------------------------------------------------- leaving

// he leaves by himself: the engine still has him in the world, which it has not when the map or the server ends
bool:in_world(id)
{
	new Float:at[3]
	pev(id,pev_origin,at)

	return engfunc(EngFunc_FindEntityInSphere,id - 1,at,1.0) == id
}

// ARP_H9Central, for every save: 1 something is owed, 0 nothing. leaving: 1 he disconnects, 2 he changes to another character, 0 an ordinary save
public H9Central_FledGet(id,leaving,text[],len)
{
	text[0] = 0
	if(id < 1 || id > MAX_PLAYERS || !g_Loaded[id])
		return -1

	new bank,owed = g_Owed[id],Float:now = get_gametime()
	if(leaving && get_pcvar_float(p_Time) > 0.0 && now < g_Until[id] && now - g_KickAt > CL_KICK && (leaving == 2 || in_world(id)))
	{
		bank = 1
		owed = min(owed + 1,CL_MOST)
		if(!g_Logged[id])
		{
			new name[33]
			get_user_name(id,name,charsmax(name))
			log_amx("[ARP] %s left in a fight with another player: the character pays for it when it is next in play.",name)
			g_Logged[id] = true
		}
	}
	if(!bank && !owed)
		return 0

	formatex(text,len,"%d %d",bank,owed)

	return 1
}

// ARP_H9Central, with every character it loads and with "" when there is none any more. 1: what the bank holds was changed, and is to be saved
public H9Central_FledLoad(id,const text[])
{
	if(id < 1 || id > MAX_PLAYERS)
		return 0

	quiet(id)
	remove_task(id)
	g_Loaded[id] = true
	g_Fine[id] = 0
	g_Owed[id] = 0

	new bank[8],owed[8]
	parse(text,bank,charsmax(bank),owed,charsmax(owed))
	g_Owed[id] = clamp(str_to_num(owed),0,CL_MOST)
	if(!str_to_num(bank))
		return 0

	// a bank below zero is a debt: there is nothing to take
	new have = ARP_GetUserBank(id)
	if(have > 0)
	{
		g_Fine[id] = fine_of(have,clamp(get_pcvar_num(p_Bank),0,100))
		ARP_SetUserBank(id,have - g_Fine[id])
	}
	set_task(4.0,"Tell",id)

	return 1
}

fine_of(have,percent)
	return have / 100 * percent + have % 100 * percent / 100

// a chat line is a format in the player's game: two percent signs there are one on the screen
public Tell(id)
{
	if(!is_user_connected(id))
		return

	if(g_Fine[id] > 0)
	{
		client_print(id,print_chat,"You logged out during PVP, you've been fined (-%d%%%% loss) of your total credits in your bank.",clamp(get_pcvar_num(p_Bank),0,100))
		client_print(id,print_chat,"The fine is %d credits.",g_Fine[id])
	}
	else
		client_print(id,print_chat,"You logged out during PVP. Your bank had nothing to be fined.")
	if(g_Owed[id] && get_pcvar_num(p_Skills) > 0 && get_cvar_num("arp_h9_adventure_on") < 1)
		client_print(id,print_chat,"Some of your skills will be a little lower when you are next on an adventure map.")
}

// ---------------------------------------------------------------------------------------------------------------------- the skills

public Tick()
{
	if(get_cvar_num("arp_h9_adventure_on") < 1 || !cvar_exists("msscript_skill_got"))
		return

	for(new id = 1;id <= MAX_PLAYERS;id++)
		if(g_Loaded[id] && g_Owed[id] && is_user_alive(id))
			lose(id)
}

lose(id)
{
	new num = clamp(get_pcvar_num(p_Skills),0,10) * g_Owed[id]
	if(num > 0)
	{
		set_cvar_num("msscript_skill_got",-1)
		server_cmd("msscript_skill_lose %d %d",id,num)
		server_exec()
		if(get_cvar_num("msscript_skill_got") < 0)
			return       // his adventure character is not in play yet
	}

	g_Owed[id] = 0
	if(callfunc_begin("H9Central_SaveAll","ARP_H9Central.amxx") == 1)
	{
		callfunc_push_int(id)
		callfunc_end()
	}
}
