#include <amxmodx>
#include <amxmisc>
#include <fakemeta>
#include <hamsandwich>
#include <ApolloRP>
#include <ApolloRP_Chat>

// H9: ARP_H9SpawnGuard -- who comes into the world cannot be hurt for arp_h9_spawnprotect seconds, on roleplay and adventure maps. He is a little translucent with a white light about him,
// as in the match modes (ts_matchmode, tsm_spawnprotect). It ends early when he attacks. Coming into the world: alive after having been dead, not there, or an observer, which a player is
// until he has picked a character (msscript, spawngate.cpp). Bots have none.

#define SG_TASK    5519
#define SG_EVERY   0.2
#define SG_GRACE   1.0          // the attack button does not end it in the first second: he may still hold it from before
#define SG_MODE    2            // kRenderTransTexture: renderamt is the opacity
#define SG_AMT     149.0        // the odd value marks the look as this plugin's own

new p_Time

new bool:g_Out[MAX_PLAYERS + 1]         // not in the world at the last look
new Float:g_From[MAX_PLAYERS + 1]
new Float:g_Until[MAX_PLAYERS + 1]      // 0.0: not protected

public plugin_init()
{
	ARP_RegisterPlugin("H9 Spawn Guard","1.0","H9","Who comes into the world cannot be hurt for a moment")

	p_Time = register_cvar("arp_h9_spawnprotect","0")

	RegisterHam(Ham_TakeDamage,"player","HurtBefore")
	register_event("DeathMsg","EventDeath","a")

	for(new id = 1;id <= MAX_PLAYERS;id++)
		g_Out[id] = true

	set_task(SG_EVERY,"guard_tick",SG_TASK,_,_,"b")
}

public ARP_Error(const Reason[])
{
	#pragma unused Reason

	remove_task(SG_TASK)
	pause("d")
}

public client_putinserver(id)
{
	g_Out[id] = true
	g_Until[id] = 0.0
}

public client_disconnected(id)
{
	g_Out[id] = true
	g_Until[id] = 0.0
}

public EventDeath()
{
	new id = read_data(2)
	if(id < 1 || id > MAX_PLAYERS)
		return

	guard_end(id)
	g_Out[id] = true
}

public HurtBefore(id,inflictor,by,Float:damage,bits)
	return id >= 1 && id <= MAX_PLAYERS && g_Until[id] > get_gametime() ? HAM_SUPERCEDE : HAM_IGNORED

public guard_tick()
{
	new Float:now = get_gametime(),last = min(get_maxplayers(),MAX_PLAYERS)
	for(new id = 1;id <= last;id++)
	{
		if(!is_user_connected(id) || is_user_bot(id) || is_user_hltv(id))
			continue

		if(!is_user_alive(id) || pev(id,pev_iuser1))
		{
			guard_end(id)
			g_Out[id] = true
			continue
		}

		if(g_Out[id])
		{
			g_Out[id] = false
			guard_begin(id,now)
		}

		if(g_Until[id] <= 0.0)
			continue
		if(now >= g_Until[id])
		{
			guard_end(id)
			ARP_ClientPrint(id,"Your protection is over.")
			continue
		}
		if(now - g_From[id] > SG_GRACE && pev(id,pev_button) & (IN_ATTACK | IN_ATTACK2))
		{
			guard_end(id)
			ARP_ClientPrint(id,"You attacked: your protection is over.")
			continue
		}

		set_pev(id,pev_takedamage,0.0)
		guard_light(id)
	}
}

guard_begin(id,Float:now)
{
	new Float:time = get_pcvar_float(p_Time)
	if(time <= 0.0)
		return

	g_From[id] = now
	g_Until[id] = now + time

	// not over a look that somebody else gave him
	if(pev(id,pev_rendermode) == kRenderNormal && pev(id,pev_renderfx) == kRenderFxNone)
	{
		set_pev(id,pev_rendermode,SG_MODE)
		set_pev(id,pev_renderamt,SG_AMT)
	}

	ARP_ClientPrint(id,"Nobody can hurt you for %d seconds, or until you attack.",floatround(time,floatround_ceil))
}

guard_end(id)
{
	if(g_Until[id] <= 0.0)
		return

	g_Until[id] = 0.0
	if(!is_user_connected(id))
		return

	new Float:amt
	pev(id,pev_renderamt,amt)
	if(pev(id,pev_rendermode) == SG_MODE && amt == SG_AMT)
	{
		set_pev(id,pev_rendermode,kRenderNormal)
		set_pev(id,pev_renderamt,255.0)
	}

	new Float:takes
	pev(id,pev_takedamage,takes)
	if(is_user_alive(id) && !pev(id,pev_iuser1) && takes == 0.0)
		set_pev(id,pev_takedamage,2.0)
}

guard_light(id)
{
	new Float:at[3]
	pev(id,pev_origin,at)

	engfunc(EngFunc_MessageBegin,MSG_PVS,SVC_TEMPENTITY,at,0)
	write_byte(TE_DLIGHT)
	engfunc(EngFunc_WriteCoord,at[0])
	engfunc(EngFunc_WriteCoord,at[1])
	engfunc(EngFunc_WriteCoord,at[2])
	write_byte(9)           // the radius in tens of units
	write_byte(255)
	write_byte(255)
	write_byte(255)
	write_byte(3)           // tenths of a second
	write_byte(2)
	message_end()
}
