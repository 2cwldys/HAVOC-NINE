#include <amxmodx>
#include <amxmisc>
#include <fakemeta>
#include <ApolloRP>
#include <ApolloRP_H9Cfg>
#include <ApolloRP_H9Teams>
#include <ApolloRP_H9Cover>
#include <ApolloRP_H9Cloak>

// H9: ARP_H9Radar -- whom a player sees on the radar at the top left of his screen, on roleplay and adventure maps (docs\ARP_RADAR.txt).
//
// The game draws it (client.dll, h9_arpradar.cpp) with the map's own picture; this plugin says who is on it, and only what that player may know. Twice a second,
// to every living player whose game draws it (its userinfo key _h9arpvgui is 3 or more):
//
//   his squad (ARP_H9Tags) and his faction, its soldiers too    anywhere on the map                                              arp_h9_radar_mates
//   monsters and mutants                                        within arp_h9_radar_monsters_range                               arp_h9_radar_monsters
//   people he has greeted (ARP_H9Greet)                         within arp_h9_radar_known_range                                  arp_h9_radar_known
//   strangers, and enemies with their soldiers                  within arp_h9_radar_strangers_range, with nothing in between     arp_h9_radar_strangers
//
// Whose faction is whose is asked of ARP_H9Turrets, who is hostile of ARP_FactionMarks. The Proletarians are no faction. Somebody in disguise is what he passes for, to
// everybody but his squad; somebody under a cloak is on nobody's radar.
//
//   H9Radar: byte flags (1 the first part, 2 the last), byte how many, and for each: byte kind (0 squad, 1 faction, 2 its soldier, 3 greeted, 4 stranger, 5 enemy,
//   6 his soldier, 7 monster), byte the player's slot (0: no player), short x / 4, short y / 4, short z / 4, byte the way he looks (256 for a whole turn)

#define SQUAD 0
#define MATE 1
#define SOLDIER 2
#define KNOWN 3
#define STRANGER 4
#define ENEMY 5
#define FOE 6
#define MONSTER 7

#define SHOWN 48                 // on one radar at most
#define PART 20                  // in one message: it holds 192 bytes
#define BODIES 192               // soldiers and monsters looked at
#define BEATS 5                  // the players are served a fifth at a time, a tenth of a second apart

new p_On,p_Mates,p_Monsters,p_MonstersRange,p_Known,p_KnownRange,p_Strangers,p_StrangersRange
new g_Msg
new g_Beat

new bool:g_There[MAX_PLAYERS + 1]     // alive, and not hidden from everybody
new g_Side[MAX_PLAYERS + 1]
new g_Cover[MAX_PLAYERS + 1]          // the side he passes for, 0 no disguise
new g_Group[MAX_PLAYERS + 1]          // his squad, 0 none
new Float:g_At[MAX_PLAYERS + 1][3]

new g_Body[BODIES],g_BodySide[BODIES],g_Bodies  // side -1: a monster

// the one that is being put together
new g_Kind[SHOWN],g_Slot[SHOWN],g_Num
new Float:g_Spot[SHOWN][3],Float:g_Yaw[SHOWN]

public plugin_precache()
	g_Msg = engfunc(EngFunc_RegUserMsg,"H9Radar",-1)

public plugin_init()
{
	register_plugin("ARP - H9 Radar","1.0","HAVOC 9")

	// 1: players have a radar. 0: nobody has one
	p_On = register_cvar("arp_h9_radar","0")
	// what is on it, each 1 or 0, and how far away it is seen in units (40 are about a metre)
	p_Mates = register_cvar("arp_h9_radar_mates","1")
	p_Monsters = register_cvar("arp_h9_radar_monsters","1")
	p_MonstersRange = register_cvar("arp_h9_radar_monsters_range","1500")
	p_Known = register_cvar("arp_h9_radar_known","1")
	p_KnownRange = register_cvar("arp_h9_radar_known_range","1200")
	p_Strangers = register_cvar("arp_h9_radar_strangers","1")
	p_StrangersRange = register_cvar("arp_h9_radar_strangers_range","800")

	set_task(0.1,"Beat",_,_,_,"b")
}

public ARP_Init()
	ARP_RegisterPlugin("H9 Radar","1.0","HAVOC 9","Whom a player sees on his radar")

public ARP_Error(const Reason[])
{
	#pragma unused Reason
	pause("d")
}

public Beat()
{
	if(!get_pcvar_num(p_On))
		return

	g_Beat = (g_Beat + 1) % (BEATS * 2)
	if(g_Beat % BEATS == 0)
		people()
	if(g_Beat == 1)
		bodies()

	new key[4]
	for(new id = 1 + g_Beat % BEATS;id <= MAX_PLAYERS;id += BEATS)
	{
		if(!is_user_alive(id) || is_user_bot(id))
			continue
		get_user_info(id,"_h9arpvgui",key,charsmax(key))
		if(str_to_num(key) >= 3)
			serve(id)
	}
}

// ---------------------------------------------------------------------------------------------------------------------- who is about

people()
{
	new name[33],bool:squads = g_Beat == 0
	for(new id = 1;id <= MAX_PLAYERS;id++)
	{
		g_There[id] = is_user_alive(id) && !(pev(id,pev_effects) & EF_NODRAW) && !h9_cloaked(id) && !(pev(id,pev_rendermode) && pev_float(id,pev_renderamt) <= 1.0)
		if(!is_user_connected(id))
		{
			g_Group[id] = g_Side[id] = g_Cover[id] = 0
			continue
		}
		g_Side[id] = asked("H9Turret_Side","ARP_H9Turrets.amxx",id,0)
		g_Cover[id] = h9_cover(id,name,32)
		if(squads)
			g_Group[id] = asked("H9Tags_GroupOf","ARP_H9Tags.amxx",id,-1)
	}
}

// msscript's soldiers and monsters: the two marks they have (noise1 ms_guard with the side in team, noise3 ms_hostile)
bodies()
{
	new ent = MAX_PLAYERS,mark[12]
	g_Bodies = 0
	while((ent = engfunc(EngFunc_FindEntityByString,ent,"noise1","ms_guard")) > 0 && g_Bodies < BODIES)
		if(lives(ent))
		{
			g_Body[g_Bodies] = ent
			g_BodySide[g_Bodies++] = max(pev(ent,pev_team),0)
		}
	ent = MAX_PLAYERS
	while((ent = engfunc(EngFunc_FindEntityByString,ent,"noise3","ms_hostile")) > 0 && g_Bodies < BODIES)
	{
		pev(ent,pev_noise1,mark,charsmax(mark))
		if(!equal(mark,"ms_guard") && lives(ent))
		{
			g_Body[g_Bodies] = ent
			g_BodySide[g_Bodies++] = -1
		}
	}
}

bool:lives(ent)
	return pev_valid(ent) && pev(ent,pev_deadflag) == DEAD_NO && pev_float(ent,pev_health) > 0.0 && !(pev(ent,pev_effects) & EF_NODRAW)

Float:pev_float(ent,field)
{
	new Float:value
	pev(ent,field,value)
	return value
}

// a number another plugin answers for a player; 0 without that plugin. more: a second argument, -1 for none
asked(const func[],const plugin[],id,more)
{
	if(callfunc_begin(func,plugin) != 1)
		return 0
	callfunc_push_int(id)
	if(more >= 0)
		callfunc_push_int(more)
	return callfunc_end()
}

bool:hostile(id,to,mine,his)
{
	if(callfunc_begin("H9Marks_Hostile","ARP_FactionMarks.amxx") == 1)
	{
		callfunc_push_int(id)
		callfunc_push_int(to)
		callfunc_push_int(mine)
		callfunc_push_int(his)
		return callfunc_end() > 0
	}
	return enemies(mine,his)
}

bool:enemies(mine,his)
{
	if((mine == ARP_H9_TEAM_MSR && his == ARP_H9_TEAM_INSURRECTION) || (mine == ARP_H9_TEAM_INSURRECTION && his == ARP_H9_TEAM_MSR))
		return true
	return mine > 0 && his > 0 && mine != his && ARP_H9_Relation(mine,his) == H9_REL_WAR
}

bool:faction(side)
	return side > 0 && side != ARP_H9_TEAM_PROLETARIAN

bool:sees(id,const Float:from[3],const Float:to[3])
{
	new Float:end[3],Float:part
	end[0] = to[0]
	end[1] = to[1]
	end[2] = to[2] + 20.0
	engfunc(EngFunc_TraceLine,from,end,IGNORE_MONSTERS,id,0)
	get_tr2(0,TR_flFraction,part)
	return part >= 1.0
}

// ---------------------------------------------------------------------------------------------------------------------- one player's radar

put_on(kind,slot,ent,const Float:at[3])
{
	new Float:angles[3]
	if(g_Num >= SHOWN)
		return
	pev(ent,pev_angles,angles)
	g_Kind[g_Num] = kind
	g_Slot[g_Num] = slot
	g_Spot[g_Num][0] = at[0]
	g_Spot[g_Num][1] = at[1]
	g_Spot[g_Num][2] = at[2]
	g_Yaw[g_Num++] = angles[1]
}

serve(id)
{
	new Float:eye[3],Float:ofs[3],Float:at[3],Float:away
	new bool:mates = get_pcvar_num(p_Mates) > 0,bool:known = get_pcvar_num(p_Known) > 0,bool:strangers = get_pcvar_num(p_Strangers) > 0,bool:monsters = get_pcvar_num(p_Monsters) > 0
	new Float:knownRange = get_pcvar_float(p_KnownRange),Float:strangerRange = get_pcvar_float(p_StrangersRange),Float:monsterRange = get_pcvar_float(p_MonstersRange)
	new mine = g_Side[id],later[MAX_PLAYERS],n

	g_Num = 0
	pev(id,pev_origin,eye)
	pev(id,pev_view_ofs,ofs)
	eye[2] += ofs[2]

	// his own first: they have their place on it whatever else there is
	for(new p = 1;p <= MAX_PLAYERS;p++)
	{
		if(p == id || !g_There[p] || !is_user_alive(p))
			continue
		pev(p,pev_origin,g_At[p])
		if(mates && g_Group[id] && g_Group[p] == g_Group[id])
			put_on(SQUAD,p,p,g_At[p])
		else if(mates && faction(mine) && (g_Cover[p] ? g_Cover[p] : g_Side[p]) == mine)
			put_on(MATE,p,p,g_At[p])
		else
			later[n++] = p
	}

	for(new i;i < n;i++)
	{
		new p = later[i],his = g_Cover[p] ? g_Cover[p] : g_Side[p]
		away = vector_distance(eye,g_At[p])
		if(strangers && away <= strangerRange && hostile(id,p,mine,his) && sees(id,eye,g_At[p]))
			put_on(ENEMY,p,p,g_At[p])
		else if(known && away <= knownRange && !g_Cover[p] && !h9_stranger(id,p))
			put_on(KNOWN,p,p,g_At[p])
		else if(strangers && away <= strangerRange && sees(id,eye,g_At[p]))
			put_on(STRANGER,p,p,g_At[p])
	}

	for(new i;i < g_Bodies;i++)
	{
		new ent = g_Body[i],side = g_BodySide[i]
		if(!lives(ent))
			continue
		pev(ent,pev_origin,at)
		away = vector_distance(eye,at)
		if(side < 0)
		{
			if(monsters && away <= monsterRange)
				put_on(MONSTER,0,ent,at)
		}
		else if(faction(mine) && side == mine)
		{
			if(mates)
				put_on(SOLDIER,0,ent,at)
		}
		else if(strangers && away <= strangerRange && enemies(mine,side) && sees(id,eye,at))
			put_on(FOE,0,ent,at)
	}

	send(id)
}

send(id)
{
	new from,part
	do
	{
		part = min(g_Num - from,PART)
		engfunc(EngFunc_MessageBegin,MSG_ONE_UNRELIABLE,g_Msg,Float:{0.0,0.0,0.0},id)
		write_byte((from == 0 ? 1 : 0) | (from + part >= g_Num ? 2 : 0))
		write_byte(part)
		for(new i = from;i < from + part;i++)
		{
			write_byte(g_Kind[i])
			write_byte(g_Slot[i])
			write_short(clamp(floatround(g_Spot[i][0] / 4.0),-32768,32767))
			write_short(clamp(floatround(g_Spot[i][1] / 4.0),-32768,32767))
			write_short(clamp(floatround(g_Spot[i][2] / 4.0),-32768,32767))
			write_byte(floatround(g_Yaw[i] * 256.0 / 360.0) & 255)
		}
		message_end()
		from += part
	}
	while(from < g_Num)
}
