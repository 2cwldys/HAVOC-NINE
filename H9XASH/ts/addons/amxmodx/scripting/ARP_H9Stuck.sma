#include <amxmodx>
#include <amxmisc>
#include <fakemeta>
#include <hamsandwich>
#include <ApolloRP>
#include <ApolloRP_Chat>
#include <ApolloRP_Events>
#include <h9_vgui>

// H9: ARP_H9Stuck -- /stuck: the transporter takes a player who is stuck to a safe place of the map (arp_h9_stuck 1; the plugin's own default is 0).
//
// A character's last place is put back when it comes into play (arp_h9_logoff_spot, the central characters' places), and a place that is fine for the map's walls can still be
// inside a property or a room that is locked now. /stuck in chat, or arp_stuck in the console, has him stand arp_h9_stuck_time seconds in the transporter's light, with its hum
// (ARP_H9Beam), under the loading bar of the ships' transporter (the notice "stuck.beam"). Then the light takes him and he stands on a safe place.
//
// THE SAFE PLACE: configs/arp/maps/<map>/stuck.ini, when the map has one, has a place in each line, "<x> <y> <z> [<yaw>]": a standing player's origin (the middle of his body,
// 36 units above the floor; a point on the floor itself is taken too) and the way he looks then. Lines that start with ; # or // are notes. Without the file, or when none of
// its places is free, the map's spawn points (info_player_deathmatch, info_player_start). Each list is tried nearest first. A place is free when his body fits there (no wall,
// no player, no NPC), no other player stands on it, his head is not in water or a wall, his feet are not in slime or lava, and there is ground under him. None free: he stays
// where he is and is told so, and may try again at once.
//
// REFUSED while he is dead, an observer or his character is not in play, cuffed or in jail (ARP_JailMod; a search needs that too, and ends with it), wanted by any faction
// (ARP_H9Wanted: a bounty of any size), hurt by somebody or hurting somebody in the last arp_h9_stuck_combat seconds, and within arp_h9_stuck_cooldown seconds of the last time it
// took him away (kept by his Steam ID, else by his address, so that a reconnect does not clear it).
// CALLED OFF, the bar saying why, when he is hurt by somebody, attacks (the attack buttons too), dies, is cuffed, jailed or searched, or leaves. Somebody: a player, a bot or a
// monster, msscript's too (seen by the health he loses without the game's damage, or by ARP_H9_ShieldHit). Falls and hunger are no fight.
//
// arp_h9_stuck_spots, the server's console: the places of this map and whether each is free now.

#define ST_TASK   48410
#define ST_TICK   0.1
#define ST_MAX    256           // places of one list that are tried
#define ST_STAND  36.0          // a standing origin is this far above the floor
#define ST_EYE    28.0          // his eyes above his origin
#define ST_GROUND 128.0         // how far below him there must be ground
#define ST_NEAR   40.0          // another player this near (across) stands on the place
#define ST_TALL   72.0          // and this near up or down

new p_On
new p_Time
new p_Combat
new p_Wait

new Array:g_Spots                        // stuck.ini: x y z yaw
new Array:g_Spawns                       // the map's spawn points: x y z yaw
new Trie:g_Used                          // his Steam ID or address: when it last took him away (get_systime)

new bool:g_On[MAX_PLAYERS + 1]
new Float:g_Till[MAX_PLAYERS + 1]
new g_Secs[MAX_PLAYERS + 1]
new g_Left[MAX_PLAYERS + 1]              // the seconds the bar shows
new Float:g_Fought[MAX_PLAYERS + 1]      // when he was last hurt by somebody, or attacked
new Float:g_Health[MAX_PLAYERS + 1]
new bool:g_Took[MAX_PLAYERS + 1]         // the game's damage reached him since the last tick
new bool:g_Shield[MAX_PLAYERS + 1]       // his combat shielding took a hit since the last tick

public plugin_precache()
	h9vgui_precache()

public plugin_init()
{
	register_plugin("ARP - H9 Stuck","1.0","HAVOC 9")

	p_On = register_cvar("arp_h9_stuck","0")
	p_Time = register_cvar("arp_h9_stuck_time","30")
	p_Combat = register_cvar("arp_h9_stuck_combat","15")
	p_Wait = register_cvar("arp_h9_stuck_cooldown","300")

	ARP_RegisterCmd("arp_stuck","CmdStuck","- the transporter takes you to a safe place of the map, when you are stuck")
	ARP_RegisterChat("/stuck","CmdStuck","- the transporter takes you to a safe place of the map, when you are stuck")
	ARP_RegisterEvent("Player_Cuffed","EventCuffed")
	ARP_RegisterEvent("Player_Jail","EventJail")
	ARP_RegisterEvent("Player_Search","EventSearch")
	register_srvcmd("arp_h9_stuck_spots","CmdSpots")

	RegisterHam(Ham_TakeDamage,"player","Hurt")
	h9vgui_init("stuck")

	g_Spots = ArrayCreate(4)
	g_Spawns = ArrayCreate(4)
	g_Used = TrieCreate()

	set_task(ST_TICK,"Tick",ST_TASK,_,_,"b")
}

public plugin_cfg()
{
	spots_load()
	spawns_load()
}

public ARP_Init()
	ARP_RegisterPlugin("H9 Stuck","1.0","HAVOC 9","/stuck: the transporter takes a stuck player to a safe place")

public ARP_Error(const Reason[])
{
	#pragma unused Reason

	remove_task(ST_TASK)
	pause("d")
}

public plugin_end()
{
	ArrayDestroy(g_Spots)
	ArrayDestroy(g_Spawns)
	TrieDestroy(g_Used)
}

public client_putinserver(id)
	forget(id)

public client_disconnected(id)
	forget(id)

forget(id)
{
	g_On[id] = false
	g_Fought[id] = 0.0
	g_Health[id] = 0.0
	g_Took[id] = false
	g_Shield[id] = false
}

// ---------------------------------------------------------------------------------------------------------------------- the places

spots_load()
{
	new path[128],map[64]
	get_configsdir(path,charsmax(path))
	get_mapname(map,charsmax(map))
	format(path,charsmax(path),"%s/arp/maps/%s/stuck.ini",path,map)

	new fp = fopen(path,"r")
	if(!fp)
		return

	new line[128],part[4][16],Float:spot[4]
	while(!feof(fp))
	{
		line[0] = 0
		fgets(fp,line,charsmax(line))
		trim(line)
		if(!line[0] || line[0] == ';' || line[0] == '#' || line[0] == '/')
			continue

		for(new i;i < 4;i++)
			part[i][0] = 0
		if(parse(line,part[0],15,part[1],15,part[2],15,part[3],15) < 3)
		{
			log_amx("[ARP] stuck.ini of %s: ^"%s^" is no place (x y z [yaw])",map,line)
			continue
		}
		for(new i;i < 4;i++)
			spot[i] = str_to_float(part[i])
		ArrayPushArray(g_Spots,spot)
	}
	fclose(fp)
}

spawns_load()
{
	static const kinds[][] = {"info_player_deathmatch","info_player_start"}
	new ent,Float:at[3],Float:angles[3],Float:spot[4]
	for(new k;k < sizeof kinds;k++)
	{
		ent = -1
		while((ent = engfunc(EngFunc_FindEntityByString,ent,"classname",kinds[k])) > 0)
		{
			pev(ent,pev_origin,at)
			pev(ent,pev_angles,angles)
			spot[0] = at[0]
			spot[1] = at[1]
			spot[2] = at[2] + 1.0          // as the game puts a player on it
			spot[3] = angles[1]
			ArrayPushArray(g_Spawns,spot)
		}
	}
}

// The nearest free place, from stuck.ini first, then the spawn points. out: x y z yaw
bool:spot_find(id,Float:out[4])
	return spot_pick(id,g_Spots,out) || spot_pick(id,g_Spawns,out)

bool:spot_pick(id,Array:list,Float:out[4])
{
	static bool:tried[ST_MAX]
	new n = min(ArraySize(list),ST_MAX),Float:from[3],Float:spot[4],Float:at[3],Float:far,Float:best_far,best
	if(!n)
		return false

	pev(id,pev_origin,from)
	for(new i;i < n;i++)
		tried[i] = false
	for(new k;k < n;k++)
	{
		best = -1
		for(new i;i < n;i++)
		{
			if(tried[i])
				continue
			ArrayGetArray(list,i,spot)
			at[0] = spot[0]
			at[1] = spot[1]
			at[2] = spot[2]
			far = get_distance_f(from,at)
			if(best < 0 || far < best_far)
			{
				best = i
				best_far = far
			}
		}
		tried[best] = true
		ArrayGetArray(list,best,spot)
		if(spot_at(id,spot,out))
			return true
	}

	return false
}

// The place as it is written, else as a point on the floor
bool:spot_at(id,const Float:spot[4],Float:out[4])
{
	new Float:at[3]
	at[0] = spot[0]
	at[1] = spot[1]
	at[2] = spot[2]
	if(!spot_free(id,at))
	{
		at[2] += ST_STAND
		if(!spot_free(id,at))
			return false
	}
	out[0] = at[0]
	out[1] = at[1]
	out[2] = at[2]
	out[3] = spot[3]

	return true
}

// His body fits there (no wall, no player, no NPC), nobody else stands on it, his head is not in water or a wall nor his feet in slime or lava, and there is ground under him
bool:spot_free(id,const Float:at[3])
{
	new tr = create_tr2(),Float:p[3],Float:part,bool:ok,c
	engfunc(EngFunc_TraceHull,at,at,DONT_IGNORE_MONSTERS,HULL_HUMAN,id,tr)
	ok = !get_tr2(tr,TR_StartSolid) && !get_tr2(tr,TR_AllSolid)
	if(ok)
	{
		p[0] = at[0]
		p[1] = at[1]
		p[2] = at[2] + ST_EYE
		c = engfunc(EngFunc_PointContents,p)
		ok = c != CONTENTS_WATER && c != CONTENTS_SLIME && c != CONTENTS_LAVA && c != CONTENTS_SOLID && c != CONTENTS_SKY
		p[2] = at[2] - ST_STAND + 4.0
		c = engfunc(EngFunc_PointContents,p)
		ok = ok && c != CONTENTS_SLIME && c != CONTENTS_LAVA
	}
	if(ok)
	{
		p[0] = at[0]
		p[1] = at[1]
		p[2] = at[2] - ST_GROUND
		engfunc(EngFunc_TraceHull,at,p,IGNORE_MONSTERS,HULL_HUMAN,id,tr)
		get_tr2(tr,TR_flFraction,part)
		ok = part < 1.0
		if(ok)
		{
			get_tr2(tr,TR_vecEndPos,p)
			p[2] -= ST_STAND + 2.0
			ok = engfunc(EngFunc_PointContents,p) != CONTENTS_SKY
		}
	}
	free_tr2(tr)

	for(new o = 1;ok && o <= MAX_PLAYERS;o++)
	{
		if(o == id || !is_user_alive(o))
			continue
		pev(o,pev_origin,p)
		if(floatabs(p[2] - at[2]) < ST_TALL && floatsqroot((p[0] - at[0]) * (p[0] - at[0]) + (p[1] - at[1]) * (p[1] - at[1])) < ST_NEAR)
			ok = false
	}

	return ok
}

// ---------------------------------------------------------------------------------------------------------------------- /stuck

public CmdStuck(id)
{
	if(!is_user_connected(id) || is_user_bot(id))
		return PLUGIN_HANDLED

	new Float:now = get_gametime(),left
	if(!get_pcvar_num(p_On))
		ARP_ClientPrint(id,"There is no /stuck on this server.")
	else if(g_On[id])
		ARP_ClientPrint(id,"The transporter has you already: %d more seconds.",max(1,floatround(g_Till[id] - now,floatround_ceil)))
	else if(!is_user_alive(id) || pev(id,pev_iuser1))
		ARP_ClientPrint(id,"/stuck works only while you are alive and in the world.")
	else if(!ARP_PlayerReady(id))
		ARP_ClientPrint(id,"Your character is not in play yet.")
	else if(cuffed(id))
		ARP_ClientPrint(id,"Not while you are cuffed.")
	else if(restrained(id))
		ARP_ClientPrint(id,"Not while you are in jail.")
	else if(wanted(id))
		ARP_ClientPrint(id,"Not while you are wanted: /stuck is no way out from the law.")
	else if(g_Fought[id] > 0.0 && (left = floatround(g_Fought[id] + get_pcvar_float(p_Combat) - now,floatround_ceil)) > 0)
		ARP_ClientPrint(id,"Not right after a fight: wait %d more seconds.",left)
	else if((left = cooldown_left(id)) > 0)
		ARP_ClientPrint(id,"You used /stuck a short while ago: wait %d more seconds.",left)
	else
		start(id)

	return PLUGIN_HANDLED
}

start(id)
{
	new secs = clamp(get_pcvar_num(p_Time),0,600)
	if(!secs)
	{
		arrive(id)
		return
	}

	g_On[id] = true
	g_Secs[id] = secs
	g_Left[id] = secs
	g_Till[id] = get_gametime() + float(secs)
	beam_fx(id,secs)
	bar_say(id,secs)
	ARP_ClientPrint(id,"The transporter takes you to a safe place in %d seconds. Getting hurt or attacking stops it.",secs)
}

bar_say(id,left)
{
	new text[96]
	formatex(text,charsmax(text),"To a safe place in %d^nGetting hurt or attacking stops it",left)
	h9vgui_notice_bar(id,"stuck.beam",text,left * 1000 / max(1,g_Secs[id]),1.6,200,160,255,-1.0,0.3)
}

// Called off: why, on the bar
stop(id,const why[])
{
	if(!g_On[id])
		return

	g_On[id] = false
	beam_fx(id,0)
	if(is_user_connected(id))
		h9vgui_notice_bar(id,"stuck.beam",why,0,2.0,255,200,120,-1.0,0.3)
}

// The time is up: the light takes him to the nearest free place
arrive(id)
{
	new Float:spot[4]
	if(!spot_find(id,spot))
	{
		beam_fx(id,0)
		h9vgui_notice_bar(id,"stuck.beam","No safe place is free now^nYou stay here",0,3.0,255,200,120,-1.0,0.3)
		ARP_ClientPrint(id,"No safe place on this map is free now. Try /stuck again in a moment.")
		return
	}

	beam_flash(id)

	new Float:at[3],Float:angles[3]
	at[0] = spot[0]
	at[1] = spot[1]
	at[2] = spot[2]
	angles[1] = spot[3]
	engfunc(EngFunc_SetOrigin,id,at)
	set_pev(id,pev_velocity,Float:{0.0,0.0,0.0})
	set_pev(id,pev_basevelocity,Float:{0.0,0.0,0.0})
	set_pev(id,pev_angles,angles)
	set_pev(id,pev_v_angle,angles)
	set_pev(id,pev_fixangle,1)

	new key[40]
	key_of(id,key,charsmax(key))
	TrieSetCell(g_Used,key,get_systime())
	h9vgui_notice_bar(id,"stuck.beam","You are in a safe place",1000,2.0,150,220,150,-1.0,0.3)
}

public Tick()
{
	new on = get_pcvar_num(p_On),Float:now = get_gametime(),Float:health
	for(new id = 1;id <= MAX_PLAYERS;id++)
	{
		if(!is_user_connected(id) || is_user_bot(id))
			continue

		if(!is_user_alive(id))
		{
			g_Health[id] = 0.0
			g_Took[id] = false
			g_Shield[id] = false
			stop(id,"The transporter has lost you")
			continue
		}

		// msscript's monsters take health without the game's damage, and combat shielding takes a hit without any
		pev(id,pev_health,health)
		if(!g_Took[id] && (health < g_Health[id] || g_Shield[id]))
			hurt(id)
		g_Health[id] = health
		g_Took[id] = false
		g_Shield[id] = false

		if(pev(id,pev_button) & (IN_ATTACK | IN_ATTACK2))
			attacked(id)

		if(!g_On[id])
			continue
		if(!on)
		{
			stop(id,"The transporter is switched off^nYou stay here")
			continue
		}
		if(restrained(id))
		{
			stop(id,cuffed(id) ? "You were cuffed^nYou stay here" : "You were jailed^nYou stay here")
			continue
		}
		if(now < g_Till[id])
		{
			new left = floatround(g_Till[id] - now,floatround_ceil)
			if(left != g_Left[id])
			{
				g_Left[id] = left
				bar_say(id,left)
			}
			continue
		}
		g_On[id] = false
		arrive(id)
	}
}

// ---------------------------------------------------------------------------------------------------------------------- what calls it off

hurt(id)
{
	g_Fought[id] = get_gametime()
	stop(id,"You were hurt^nYou stay here")
}

attacked(id)
{
	g_Fought[id] = get_gametime()
	stop(id,"You attacked^nYou stay here")
}

public Hurt(id,inflictor,by,Float:damage,bits)
{
	#pragma unused inflictor,bits

	if(id < 1 || id > MAX_PLAYERS || damage <= 0.0)
		return HAM_IGNORED

	g_Took[id] = true
	if(by > MaxClients && pev_valid(by))
	{
		new owner = pev(by,pev_owner)
		if(owner >= 1 && owner <= MAX_PLAYERS)
			by = owner
	}
	if(by >= 1 && by <= MAX_PLAYERS && by <= MaxClients)
	{
		if(by != id)
		{
			hurt(id)
			attacked(by)
		}
	}
	else if(by > MaxClients && pev_valid(by) && pev(by,pev_flags) & FL_MONSTER)
		hurt(id)

	return HAM_IGNORED
}

// ARP_H9Shielding: his combat shielding took a hit, whoever or whatever did it. The tick counts it when the game's damage did not come with it
public ARP_H9_ShieldHit(id)
	if(id >= 1 && id <= MAX_PLAYERS)
		g_Shield[id] = true

public EventCuffed(Name[],Data[],Len)
{
	#pragma unused Name,Len

	if(Data[0] >= 1 && Data[0] <= MAX_PLAYERS && Data[2])
		stop(Data[0],"You were cuffed^nYou stay here")

	return PLUGIN_CONTINUE
}

public EventJail(Name[],Data[],Len)
{
	#pragma unused Name,Len

	if(Data[1] >= 1 && Data[1] <= MAX_PLAYERS)
		stop(Data[1],"You were jailed^nYou stay here")

	return PLUGIN_CONTINUE
}

public EventSearch(Name[],Data[],Len)
{
	#pragma unused Name,Len

	if(Data[1] >= 1 && Data[1] <= MAX_PLAYERS)
		stop(Data[1],"You are being searched^nYou stay here")

	return PLUGIN_CONTINUE
}

// ---------------------------------------------------------------------------------------------------------------------- the other plugins

// a plugin that is in the list and runs
bool:runs(const file[])
{
	new plugin = is_plugin_loaded(file,true),t[2],status[16]
	if(plugin < 0)
		return false

	get_plugin(plugin,t,1,t,1,t,1,t,1,status,charsmax(status))

	return equal(status,"running") || equal(status,"debug")
}

// ARP_JailMod: cuffed or in jail
bool:restrained(id)
{
	if(!runs("ARP_JailMod.amxx") || callfunc_begin("H9_Restrained","ARP_JailMod.amxx") != 1)
		return false
	callfunc_push_int(id)

	return callfunc_end() > 0
}

bool:cuffed(id)
{
	if(!runs("ARP_JailMod.amxx") || callfunc_begin("H9_Cuffed","ARP_JailMod.amxx") != 1)
		return false
	callfunc_push_int(id)

	return callfunc_end() > 0
}

// ARP_H9Wanted: a bounty of any faction on him (none while the bounties are off)
bool:wanted(id)
{
	if(!runs("ARP_H9Wanted.amxx") || callfunc_begin("H9Wanted_List","ARP_H9Wanted.amxx") != 1)
		return false

	new text[256]
	callfunc_push_int(id)
	callfunc_push_array(text,sizeof text)
	callfunc_push_int(charsmax(text))

	return callfunc_end() > 0
}

// The transporter takes hold of him for that many seconds (ARP_H9Beam). 0: he is let go
beam_fx(id,seconds)
{
	if(!runs("ARP_H9Beam.amxx") || callfunc_begin("H9Beam_Hold","ARP_H9Beam.amxx") != 1)
		return
	callfunc_push_int(id)
	callfunc_push_int(seconds)
	callfunc_end()
}

// He is taken: the light closes over his place and lets go of him
beam_flash(id)
{
	if(!runs("ARP_H9Beam.amxx") || callfunc_begin("H9Beam_Flash","ARP_H9Beam.amxx") != 1)
		return
	callfunc_push_int(id)
	callfunc_end()
}

// ---------------------------------------------------------------------------------------------------------------------- the wait between two

// his Steam ID, else his address
key_of(id,key[],len)
{
	get_user_authid(id,key,len)
	if(!key[0] || containi(key,"PENDING") != -1 || containi(key,"LAN") != -1 || equali(key,"STEAM_0:0") || containi(key,"UNKNOWN") != -1 || equali(key,"BOT"))
	{
		new ip[32]
		get_user_ip(id,ip,charsmax(ip),1)
		formatex(key,len,"ip %s",ip)
	}
}

cooldown_left(id)
{
	new key[40],at
	key_of(id,key,charsmax(key))
	if(!TrieGetCell(g_Used,key,at))
		return 0

	return max(0,at + get_pcvar_num(p_Wait) - get_systime())
}

// ---------------------------------------------------------------------------------------------------------------------- the server's console

public CmdSpots()
{
	new map[64]
	get_mapname(map,charsmax(map))
	server_print("stuck: arp_h9_stuck %d on %s, %d places from stuck.ini, %d spawn points",get_pcvar_num(p_On),map,ArraySize(g_Spots),ArraySize(g_Spawns))
	spots_print("stuck.ini",g_Spots)
	spots_print("spawn",g_Spawns)

	return PLUGIN_HANDLED
}

spots_print(const what[],Array:list)
{
	new Float:spot[4],Float:out[4]
	for(new i;i < ArraySize(list);i++)
	{
		ArrayGetArray(list,i,spot)
		server_print("  %s %d: %.0f %.0f %.0f yaw %.0f, %s",what,i + 1,spot[0],spot[1],spot[2],spot[3],spot_at(0,spot,out) ? "free" : "not free")
	}
}
