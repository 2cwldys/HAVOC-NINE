#include <amxmodx>
#include <amxmisc>
#include <fakemeta>
#include <hamsandwich>
#include <ApolloRP>
#include <ApolloRP_Chat>
#include <ApolloRP_Events>
#include <h9_vgui>
#include <h9_sphere>

// H9: ARP_H9Afk -- the AFK room: a sealed room of the map where a player who steps away waits in safety (docs\ARP_AFK.txt; arp_h9_afk).
//
// A map has an AFK room when configs/arp/maps/<map>/afk.ini names one (h9_tsrp_hive has, export-map\h9_tsrp_hive\afkroom.mjs builds it). The room has no door: only
// this plugin takes a player in and out, so nobody in the game sees, hears or shoots into it.
//
// GOING. /afk in the chat (say or say_team), arp_afk in the console, or "Go AFK" in the menu (M). He stands still in the transporter's light (ARP_H9Beam) for as long as a
// player who leaves the server does (arp_h9_logout_wait, ARP_H9Logout; arp_h9_afk_wait above -1 sets its own), under the same loading bar. Then the light takes him into
// the room. Moving, dying, getting hurt by somebody, attacking, being cuffed, jailed or searched, or getting a bounty call it off, the bar saying why, as /stuck's
// (ARP_H9Stuck). Refused while he is dead or not in play yet, cuffed or in jail, wanted by any faction (ARP_H9Wanted: a bounty of any size; without ARP_H9Wanted nobody is
// wanted), aboard a ship or brought by one, or in a mech he cannot climb out of (ARP_H9Mech, as when he leaves the server).
//
// IN THE ROOM. Nobody can be hurt there, by anything: the game's damage does not reach him, he cannot take damage, and health he loses some other way is given back at
// once. A player who gets a bounty while in it is sent back to the gate. No monster may be in it: every AFK_TICK seconds whatever monster stands in it (msscript's
// mutants, citizens, guards, hunters, salesmen, any FL_MONSTER) is removed as msscript removes its own; a faction soldier that followed somebody in is told to go about
// its rounds (msscript_soldier_order ... free) and put at the gate instead. A bot is let stay while a player is AFK there (one that follows him) and sent to the gate when none is.
//
// COMING BACK. Walk onto the glowing pad at the room's east end, press E on it, or type /afk (or /back) again: he is at the adventure gate at once, with no wait
// (afk.ini [back], else gates.ini's [arrive]). A player who is in the room without having gone there by /afk (his character's saved place was in it, an admin put him
// there) is sent to the gate too, so nobody comes back to the room by a reconnect, a map change or a saved place. Dying in the room is dying anywhere: he comes back
// at a spawn. Leaving the server from the room, he is put at the gate first, so the place his character keeps is the gate's (this plugin is listed before ARP_H9Gate
// and ARP_H9Central for that).
//
// afk.ini:
//   [room]   min = x y z   max = x y z           the room's open inside (the guard box)
//   [arrive] spot = x y z yaw                    where a player comes into the room (a standing origin), one line each; the first free one is used
//   [pad]    origin = x y z   radius = r         the pad of the way back: its middle on the floor, and how near (across) a player's origin is on it
//            name = ...                          the name E shows on it
//   [back]   spot = x y z yaw                    where he comes out at the gate, one line each; none: gates.ini's [arrive]
//
// arp_h9_afk_show, the server's console: the room, its places, and who is in it.

#define AFK_TICK      0.2
#define AFK_TASK      48510
#define AFK_SPOTS     32
#define AFK_STILL     24.0          // units he may move while he waits, as ARP_H9Logout's
#define AFK_NEAR      8.0           // the guard box is the room's inside, grown by this
#define AFK_EYE       28.0          // his eyes above his origin
#define AFK_STAND     36.0          // a standing origin above the floor
#define AFK_WANTED    1.0           // seconds between two looks for a bounty on who is in the room
#define AFK_SAY       1.5           // seconds between two lines of the pad's

new p_On
new p_Wait
new p_Logout                         // ARP_H9Logout's arp_h9_logout_wait

new bool:g_Has                       // this map has an AFK room
new Float:g_Min[3]
new Float:g_Max[3]
new Float:g_Arrive[AFK_SPOTS][4]
new g_Arrives
new Float:g_Back[AFK_SPOTS][4]
new g_Backs
new Float:g_Pad[3]
new Float:g_PadReach = 40.0
new g_PadName[48] = "The way back to the Adventure Gate"
new g_PadEnt

new bool:g_Wait[MAX_PLAYERS + 1]          // the light holds him: on his way in
new Float:g_Till[MAX_PLAYERS + 1]
new g_Secs[MAX_PLAYERS + 1]
new g_Left[MAX_PLAYERS + 1]
new Float:g_From[MAX_PLAYERS + 1][3]
new bool:g_In[MAX_PLAYERS + 1]            // in the room by /afk
new Float:g_Life[MAX_PLAYERS + 1]         // the health he keeps in the room
new Float:g_Health[MAX_PLAYERS + 1]       // his health at the last tick, for what takes it without the game's damage
new bool:g_Took[MAX_PLAYERS + 1]
new bool:g_Shield[MAX_PLAYERS + 1]
new Float:g_WantedAt[MAX_PLAYERS + 1]
new Float:g_SaidAt[MAX_PLAYERS + 1]

public plugin_precache()
	h9vgui_precache()

public plugin_init()
{
	register_plugin("ARP - H9 AFK","1.0","HAVOC 9")

	p_On = register_cvar("arp_h9_afk","0")
	p_Wait = register_cvar("arp_h9_afk_wait","-1")

	ARP_RegisterCmd("arp_afk","CmdAfk","- go to the AFK room after the wait of leaving the server, or come back from it at once")
	ARP_RegisterChat("/afk","CmdAfk","- go to the AFK room after the wait of leaving the server, or come back from it at once")
	ARP_RegisterTeamChat("/afk","CmdAfk","- go to the AFK room after the wait of leaving the server, or come back from it at once")
	ARP_RegisterChat("/back","CmdBack","- in the AFK room: back to the adventure gate")
	ARP_RegisterTeamChat("/back","CmdBack","- in the AFK room: back to the adventure gate")
	ARP_RegisterEvent("Menu_Display","EventMenu")
	ARP_RegisterEvent("Player_Cuffed","EventCuffed")
	ARP_RegisterEvent("Player_Jail","EventJail")
	ARP_RegisterEvent("Player_Search","EventSearch")
	register_srvcmd("arp_h9_afk_show","CmdShow")

	RegisterHam(Ham_TakeDamage,"player","HurtBefore")
	RegisterHam(Ham_TraceAttack,"player","ShotBefore")
	RegisterHam(Ham_TakeDamage,"player","HurtAfter",1)
	h9vgui_init("afk")

	room_load()
	if(g_Has)
	{
		if(!g_Backs)
			gate_load()
		// E reaches a zone by its distance (100) and a clear line from his eyes: it stands where a standing player's origin is on the pad
		new Float:use[3]
		use[0] = g_Pad[0]
		use[1] = g_Pad[1]
		use[2] = g_Pad[2] + AFK_STAND + 4.0
		g_PadEnt = ARP_RegisterNpc(g_PadName,use,0.0,"","_Pad",1)
	}

	set_task(AFK_TICK,"Tick",AFK_TASK,_,_,"b")
}

public plugin_cfg()
	p_Logout = get_cvar_pointer("arp_h9_logout_wait")

public ARP_Init()
	ARP_RegisterPlugin("H9 AFK","1.0","HAVOC 9","/afk: a sealed room to wait in, safe, and back to the adventure gate")

public ARP_Error(const Reason[])
{
	#pragma unused Reason

	remove_task(AFK_TASK)
	pause("d")
}

public client_putinserver(id)
	forget(id)

// Leaving from the room: he is put at the gate first, so the place his character keeps is the gate's (ARP_H9Gate's and ARP_H9Central's, later in the list)
public client_disconnected(id)
{
	if(g_Has && id >= 1 && id <= MAX_PLAYERS && is_user_connected(id) && is_user_alive(id) && (g_In[id] || in_room(id)))
	{
		new Float:spot[4]
		if(back_spot(id,spot))
			put(id,spot)
	}
	forget(id)
}

forget(id)
{
	if(id < 1 || id > MAX_PLAYERS)
		return
	g_Wait[id] = false
	g_In[id] = false
	g_Life[id] = 0.0
	g_Health[id] = 0.0
	g_Took[id] = false
	g_Shield[id] = false
	g_WantedAt[id] = 0.0
	g_SaidAt[id] = 0.0
}

// ---------------------------------------------------------------------------------------------------------------------- afk.ini

room_load()
{
	new path[128],map[64]
	get_configsdir(path,charsmax(path))
	get_mapname(map,charsmax(map))
	format(path,charsmax(path),"%s/arp/maps/%s/afk.ini",path,map)

	new fp = fopen(path,"r")
	if(!fp)
		return

	new line[160],section[16],key[16],value[128],bool:min,bool:max,bool:pad
	while(!feof(fp))
	{
		line[0] = 0
		fgets(fp,line,charsmax(line))
		trim(line)
		if(!line[0] || line[0] == ';' || line[0] == '#' || line[0] == '/')
			continue
		if(line[0] == '[')
		{
			new end = contain(line,"]")
			if(end > 1)
			{
				line[end] = 0
				copy(section,charsmax(section),line[1])
			}
			continue
		}
		new at = contain(line,"=")
		if(at < 1)
			continue
		line[at] = 0
		copy(key,charsmax(key),line)
		copy(value,charsmax(value),line[at + 1])
		trim(key)
		trim(value)

		if(equali(section,"room") && equali(key,"min"))
			min = vector_of(value,g_Min)
		else if(equali(section,"room") && equali(key,"max"))
			max = vector_of(value,g_Max)
		else if(equali(section,"arrive") && equali(key,"spot") && g_Arrives < AFK_SPOTS)
			g_Arrives += spot_of(value,g_Arrive[g_Arrives])
		else if(equali(section,"back") && equali(key,"spot") && g_Backs < AFK_SPOTS)
			g_Backs += spot_of(value,g_Back[g_Backs])
		else if(equali(section,"pad") && equali(key,"origin"))
			pad = vector_of(value,g_Pad)
		else if(equali(section,"pad") && equali(key,"radius"))
			g_PadReach = floatmax(8.0,str_to_float(value))
		else if(equali(section,"pad") && equali(key,"name") && value[0])
			copy(g_PadName,charsmax(g_PadName),value)
	}
	fclose(fp)

	if(!min || !max || !g_Arrives || !pad)
	{
		log_amx("[ARP] afk.ini of %s: no AFK room (it needs [room] min and max, [arrive] spot and [pad] origin)",map)
		return
	}
	for(new a;a < 3;a++)
		if(g_Min[a] > g_Max[a])
		{
			new Float:t = g_Min[a]
			g_Min[a] = g_Max[a]
			g_Max[a] = t
		}
	g_Has = true
}

// gates.ini [arrive], where those come back who went through the gate, is where he comes out
gate_load()
{
	new path[128],map[64]
	get_configsdir(path,charsmax(path))
	get_mapname(map,charsmax(map))
	format(path,charsmax(path),"%s/arp/maps/%s/gates.ini",path,map)

	new fp = fopen(path,"r")
	if(!fp)
		return

	new line[160],section[16],key[16],value[128],Float:at[3],Float:angle,bool:have
	while(!feof(fp))
	{
		line[0] = 0
		fgets(fp,line,charsmax(line))
		trim(line)
		if(!line[0] || line[0] == ';' || line[0] == '#' || line[0] == '/')
			continue
		if(line[0] == '[')
		{
			new end = contain(line,"]")
			if(end > 1)
			{
				line[end] = 0
				copy(section,charsmax(section),line[1])
			}
			continue
		}
		new eq = contain(line,"=")
		if(eq < 1 || !equali(section,"arrive"))
			continue
		line[eq] = 0
		copy(key,charsmax(key),line)
		copy(value,charsmax(value),line[eq + 1])
		trim(key)
		trim(value)
		if(equali(key,"origin"))
			have = vector_of(value,at)
		else if(equali(key,"angle"))
			angle = str_to_float(value)
	}
	fclose(fp)

	if(have)
	{
		g_Back[0][0] = at[0]
		g_Back[0][1] = at[1]
		g_Back[0][2] = at[2]
		g_Back[0][3] = angle
		g_Backs = 1
	}
}

bool:vector_of(const text[],Float:out[3])
{
	new part[3][16]
	if(parse(text,part[0],15,part[1],15,part[2],15) < 3)
		return false
	for(new a;a < 3;a++)
		out[a] = str_to_float(part[a])
	return true
}

spot_of(const text[],Float:out[4])
{
	new part[4][16]
	if(parse(text,part[0],15,part[1],15,part[2],15,part[3],15) < 3)
		return 0
	for(new a;a < 4;a++)
		out[a] = str_to_float(part[a])
	return 1
}

// ---------------------------------------------------------------------------------------------------------------------- where

bool:in_box(const Float:at[3],Float:grow)
{
	for(new a;a < 3;a++)
		if(at[a] < g_Min[a] - grow || at[a] > g_Max[a] + grow)
			return false
	return true
}

bool:in_room(id)
{
	new Float:at[3]
	pev(id,pev_origin,at)
	return in_box(at,AFK_NEAR)
}

// His body fits there (no wall, no player, no NPC), nobody stands on it, his head is not in water or a wall
bool:spot_free(id,const Float:at[3])
{
	new tr = create_tr2(),Float:p[3],bool:ok,c
	engfunc(EngFunc_TraceHull,at,at,DONT_IGNORE_MONSTERS,HULL_HUMAN,id,tr)
	ok = !get_tr2(tr,TR_StartSolid) && !get_tr2(tr,TR_AllSolid)
	free_tr2(tr)
	if(ok)
	{
		p[0] = at[0]
		p[1] = at[1]
		p[2] = at[2] + AFK_EYE
		c = engfunc(EngFunc_PointContents,p)
		ok = c != CONTENTS_WATER && c != CONTENTS_SLIME && c != CONTENTS_LAVA && c != CONTENTS_SOLID && c != CONTENTS_SKY
	}
	for(new o = 1;ok && o <= MAX_PLAYERS;o++)
	{
		if(o == id || !is_user_alive(o))
			continue
		pev(o,pev_origin,p)
		if(floatabs(p[2] - at[2]) < 72.0 && floatsqroot((p[0] - at[0]) * (p[0] - at[0]) + (p[1] - at[1]) * (p[1] - at[1])) < 36.0)
			ok = false
	}
	return ok
}

// The first free place of a list; none free: the first, at least he is there
bool:pick(id,const Float:list[][4],n,Float:out[4])
{
	if(!n)
		return false
	new Float:at[3],k = 0
	for(new i;i < n;i++)
	{
		at[0] = list[i][0]
		at[1] = list[i][1]
		at[2] = list[i][2]
		if(spot_free(id,at))
		{
			k = i
			break
		}
	}
	for(new a;a < 4;a++)
		out[a] = list[k][a]
	return true
}

bool:back_spot(id,Float:out[4])
	return pick(id,g_Back,g_Backs,out)

// He is put there, his way and his speed with him
put(id,const Float:spot[4])
{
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
}

// ---------------------------------------------------------------------------------------------------------------------- /afk, /back, the menu, the pad

public CmdAfk(id)
{
	if(!is_user_connected(id) || is_user_bot(id))
		return PLUGIN_HANDLED

	if(g_In[id] || (g_Has && is_user_alive(id) && in_room(id)))
		come_back(id,"You are back at the adventure gate")
	else
		ask(id)

	return PLUGIN_HANDLED
}

public CmdBack(id)
{
	if(!is_user_connected(id) || is_user_bot(id))
		return PLUGIN_HANDLED

	if(g_In[id] || (g_Has && is_user_alive(id) && in_room(id)))
		come_back(id,"You are back at the adventure gate")
	else
		ARP_ClientPrint(id,"/back works in the AFK room. /afk takes you there.")

	return PLUGIN_HANDLED
}

public EventMenu(const name[],const data[],len)
{
	#pragma unused name,len

	new id = data[0]
	if(id < 1 || id > MAX_PLAYERS || !g_Has || !is_user_alive(id))
		return PLUGIN_CONTINUE

	if(g_In[id] || in_room(id))
		ARP_AddMenuItem(id,"Leave the AFK room","MenuAfk")
	else if(on())
		ARP_AddMenuItem(id,"Go AFK","MenuAfk")

	return PLUGIN_CONTINUE
}

public MenuAfk(id)
	return CmdAfk(id)

// E on the pad
public _Pad(id,ent)
{
	#pragma unused ent

	if(is_user_alive(id) && !is_user_bot(id) && (g_In[id] || in_room(id)))
		come_back(id,"You are back at the adventure gate")

	return PLUGIN_HANDLED
}

bool:on()
	return g_Has && get_pcvar_num(p_On) != 0 && (!cvar_exists("arp_h9") || get_cvar_num("arp_h9") != 0)

// the seconds: arp_h9_afk_wait, else those of leaving the server
wait_seconds()
{
	new secs = get_pcvar_num(p_Wait)
	if(secs < 0)
		secs = p_Logout ? get_pcvar_num(p_Logout) : 30
	return clamp(secs,0,300)
}

// Whether he may go now; why not, told to him
bool:may_go(id)
{
	if(!g_Has)
		ARP_ClientPrint(id,"There is no AFK room on this map.")
	else if(!on())
		ARP_ClientPrint(id,"There is no /afk on this server.")
	else if(!is_user_alive(id) || pev(id,pev_iuser1))
		ARP_ClientPrint(id,"/afk works only while you are alive and in the world.")
	else if(!ARP_PlayerReady(id))
		ARP_ClientPrint(id,"Your character is not in play yet.")
	else if(cuffed(id))
		ARP_ClientPrint(id,"You can't go AFK while you are cuffed.")
	else if(restrained(id))
		ARP_ClientPrint(id,"You can't go AFK while you are in jail.")
	else if(wanted(id))
		ARP_ClientPrint(id,"You can't go AFK while you're wanted.")
	else if(riding(id) || coming(id))
		ARP_ClientPrint(id,"You can't go AFK while you are aboard a ship.")
	else
		return true

	return false
}

ask(id)
{
	if(g_Wait[id])
	{
		ARP_ClientPrint(id,"The transporter has you already: %d more seconds. Move to stay.",max(1,floatround(g_Till[id] - get_gametime(),floatround_ceil)))
		return
	}
	if(!may_go(id))
		return

	// a mech's pilot climbs out first (ARP_H9Mech), as when he leaves the server; where he cannot, he stays and is told why
	if(runs("ARP_H9Mech.amxx") && callfunc_begin("H9Mech_Eject","ARP_H9Mech.amxx") == 1)
	{
		callfunc_push_int(id)
		if(callfunc_end() < 0)
			return
	}

	new secs = wait_seconds()
	if(!secs)
	{
		go_in(id)
		return
	}

	g_Wait[id] = true
	g_Secs[id] = secs
	g_Left[id] = secs
	g_Till[id] = get_gametime() + float(secs)
	pev(id,pev_origin,g_From[id])
	beam_hold(id,secs)
	bar_say(id,secs)
	ARP_ClientPrint(id,"You go to the AFK room in %d seconds. Moving, getting hurt or attacking stops it.",secs)
}

bar_say(id,left)
{
	new text[96]
	formatex(text,charsmax(text),"To the AFK room in %d^nMove to stay",left)
	h9vgui_notice_bar(id,"afk.beam",text,left * 1000 / max(1,g_Secs[id]),1.6,200,160,255,-1.0,0.3)
}

// Called off: why, on the bar
stop(id,const why[])
{
	if(!g_Wait[id])
		return

	g_Wait[id] = false
	beam_hold(id,0)
	if(is_user_connected(id))
		h9vgui_notice_bar(id,"afk.beam",why,0,2.0,255,200,120,-1.0,0.3)
}

// The time is up: the light takes him into the room
go_in(id)
{
	g_Wait[id] = false
	// once more, as the time ends: nothing that refuses him may have come up meanwhile
	if(!may_go(id))
	{
		beam_hold(id,0)
		h9vgui_notice_bar(id,"afk.beam","You stay here",0,2.0,255,200,120,-1.0,0.3)
		return
	}

	new Float:spot[4],Float:from[3]
	pick(id,g_Arrive,g_Arrives,spot)
	pev(id,pev_origin,from)
	g_In[id] = true
	pev(id,pev_health,g_Life[id])
	g_Health[id] = g_Life[id]
	safe(id)
	put(id,spot)
	arrived(id,from)
	h9vgui_notice_bar(id,"afk.beam","You are AFK^nNothing can hurt you here",1000,3.0,150,220,150,-1.0,0.3)
	ARP_ClientPrint(id,"You are in the AFK room. Walk onto the glowing pad, press E on it, or type /afk or /back to go back to the adventure gate.")
}

// Out of the room, to the gate, at once
come_back(id,const say[])
{
	if(!is_user_alive(id))
	{
		g_In[id] = false
		return
	}

	new Float:spot[4],Float:from[3]
	if(!back_spot(id,spot))
	{
		ARP_ClientPrint(id,"This map has no adventure gate to go back to. Ask an admin.")
		return
	}
	pev(id,pev_origin,from)
	g_In[id] = false
	unsafe(id)
	put(id,spot)
	arrived(id,from)
	h9vgui_notice_bar(id,"afk.beam",say,1000,2.5,150,220,150,-1.0,0.3)
}

// Nothing hurts him: no damage, and the health he has is kept
safe(id)
	set_pev(id,pev_takedamage,DAMAGE_NO)

unsafe(id)
{
	if(!is_user_alive(id) || pev(id,pev_iuser1))
		return
	new Float:takes
	pev(id,pev_takedamage,takes)
	if(takes == DAMAGE_NO)
		set_pev(id,pev_takedamage,DAMAGE_AIM)
}

// ---------------------------------------------------------------------------------------------------------------------- the guard

public Tick()
{
	new Float:now = get_gametime(),Float:health,bool:someone = false
	for(new id = 1;id <= MAX_PLAYERS;id++)
	{
		if(!is_user_connected(id))
			continue

		if(!is_user_alive(id) || pev(id,pev_iuser1))
		{
			if(g_Wait[id])
				stop(id,"The transporter has lost you")
			g_In[id] = false
			g_Health[id] = 0.0
			continue
		}

		// what takes health without the game's damage (msscript's monsters), and a hit on his shielding
		pev(id,pev_health,health)
		new bool:hit = !g_Took[id] && (health < g_Health[id] || g_Shield[id])
		g_Took[id] = false
		g_Shield[id] = false

		if(g_Has && in_room(id))
		{
			if(is_user_bot(id))
			{
				safe(id)
				g_Health[id] = health
				continue
			}
			if(!g_In[id])
			{
				// not here by /afk: a saved place, a reconnect, a map change or an admin put him here
				come_back(id,"You were in the AFK room^nYou are at the adventure gate")
				ARP_ClientPrint(id,"You were in the AFK room. You are back at the adventure gate.")
				continue
			}
			someone = true
			safe(id)
			if(health < g_Life[id])
				set_pev(id,pev_health,g_Life[id])
			else
				g_Life[id] = health
			pev(id,pev_health,g_Health[id])

			if(now - g_WantedAt[id] >= AFK_WANTED)
			{
				g_WantedAt[id] = now
				if(wanted(id))
				{
					come_back(id,"You are wanted^nYou are at the adventure gate")
					ARP_ClientPrint(id,"You are wanted: you can't stay in the AFK room. You are back at the adventure gate.")
					continue
				}
			}
			if(on_pad(id))
			{
				come_back(id,"You are back at the adventure gate")
				continue
			}
			continue
		}

		if(g_In[id])
		{
			// out of the room some other way (/stuck, a transporter, an admin)
			g_In[id] = false
			unsafe(id)
		}
		g_Health[id] = health

		if(!g_Wait[id])
			continue
		if(hit)
		{
			stop(id,"You were hurt^nYou stay here")
			continue
		}
		if(pev(id,pev_button) & (IN_ATTACK | IN_ATTACK2))
		{
			stop(id,"You attacked^nYou stay here")
			continue
		}
		if(!on())
		{
			stop(id,"/afk is switched off^nYou stay here")
			continue
		}
		if(restrained(id))
		{
			stop(id,cuffed(id) ? "You were cuffed^nYou stay here" : "You were jailed^nYou stay here")
			continue
		}
		new Float:at[3]
		pev(id,pev_origin,at)
		at[2] = g_From[id][2]
		if(get_distance_f(at,g_From[id]) > AFK_STILL)
		{
			stop(id,"You stay here")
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
		go_in(id)
	}

	if(g_Has)
		sweep(someone)
}

// A bot in the room is sent to the gate when nobody is AFK there (one that follows a player who is may stay); any monster in it goes at once
sweep(bool:someone)
{
	new Float:spot[4],Float:at[3]
	if(!someone)
		for(new id = 1;id <= MAX_PLAYERS;id++)
			if(is_user_alive(id) && is_user_bot(id) && in_room(id) && back_spot(id,spot))
			{
				put(id,spot)
				unsafe(id)
			}

	new Float:middle[3],Float:reach = 0.0
	for(new a;a < 3;a++)
	{
		middle[a] = (g_Min[a] + g_Max[a]) / 2.0
		reach += (g_Max[a] - middle[a] + 64.0) * (g_Max[a] - middle[a] + 64.0)
	}
	reach = floatsqroot(reach)

	new ent = MaxClients,mark[12]
	while((ent = h9_sphere_next(ent,middle,reach)) > 0)
	{
		if(ent <= MaxClients || !pev_valid(ent) || ent == g_PadEnt)
			continue
		if(!(pev(ent,pev_flags) & FL_MONSTER) || pev(ent,pev_flags) & FL_KILLME)
			continue
		pev(ent,pev_origin,at)
		if(!in_box(at,32.0))
			continue

		// a faction soldier that followed somebody in: free again, and at the gate
		pev(ent,pev_noise1,mark,charsmax(mark))
		if(equal(mark,"ms_guard") && pev(ent,pev_iuser3) == -1 && pev(ent,pev_health) > 0.0 && back_spot(0,spot))
		{
			server_cmd("msscript_soldier_order %d free 0",ent)
			at[0] = spot[0]
			at[1] = spot[1]
			at[2] = spot[2]
			engfunc(EngFunc_SetOrigin,ent,at)
			set_pev(ent,pev_velocity,Float:{0.0,0.0,0.0})
			continue
		}
		// anything else: removed as msscript removes its own (the engine frees it at the end of the frame)
		set_pev(ent,pev_flags,pev(ent,pev_flags) | FL_KILLME)
	}
}

bool:on_pad(id)
{
	new Float:at[3]
	pev(id,pev_origin,at)
	if(at[2] < g_Pad[2] || at[2] > g_Pad[2] + AFK_STAND + 48.0)
		return false
	return floatsqroot((at[0] - g_Pad[0]) * (at[0] - g_Pad[0]) + (at[1] - g_Pad[1]) * (at[1] - g_Pad[1])) <= g_PadReach
}

// ---------------------------------------------------------------------------------------------------------------------- what is no harm in the room, and what calls the wait off

public HurtBefore(id,inflictor,by,Float:damage,bits)
{
	#pragma unused inflictor,by,damage,bits

	if(id >= 1 && id <= MAX_PLAYERS && g_Has && is_user_alive(id) && in_room(id))
		return HAM_SUPERCEDE
	return HAM_IGNORED
}

public ShotBefore(id,attacker,Float:damage,Float:direction[3],trace,bits)
{
	#pragma unused attacker,damage,direction,trace,bits

	if(id >= 1 && id <= MAX_PLAYERS && g_Has && is_user_alive(id) && in_room(id))
		return HAM_SUPERCEDE
	return HAM_IGNORED
}

// Hurt by somebody while he waits: the wait is off. Somebody: a player, a bot or a monster; falls and hunger are no fight
public HurtAfter(id,inflictor,by,Float:damage,bits)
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
			stop(id,"You were hurt^nYou stay here")
			stop(by,"You attacked^nYou stay here")
		}
	}
	else if(by > MaxClients && pev_valid(by) && pev(by,pev_flags) & FL_MONSTER)
		stop(id,"You were hurt^nYou stay here")

	return HAM_IGNORED
}

// ARP_H9Shielding: his combat shielding took a hit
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

// ARP_H9Wanted: a bounty of any size from any faction, that is a star or more (h9_stars, ApolloRP_H9Wanted.inc). None while the bounties are off or the plugin does not run
bool:wanted(id)
{
	if(!runs("ARP_H9Wanted.amxx") || callfunc_begin("H9Wanted_List","ARP_H9Wanted.amxx") != 1)
		return false

	new text[256]
	callfunc_push_int(id)
	callfunc_push_array(text,sizeof text)
	callfunc_push_int(charsmax(text))
	if(callfunc_end() < 1)
		return false

	// a line for each faction: "side|faction|bounty|on sight"
	new line[64],rest[256],part[4][40]
	copy(rest,charsmax(rest),text)
	while(rest[0])
	{
		strtok(rest,line,charsmax(line),rest,charsmax(rest),'^n')
		for(new k;k < 4;k++)
			part[k][0] = 0
		explode_bar(line,part)
		if(str_to_num(part[2]) > 0)
			return true
	}
	return false
}

explode_bar(const line[],part[4][40])
{
	new k,n
	for(new i;line[i] && k < 4;i++)
	{
		if(line[i] == '|')
		{
			part[k][n] = 0
			k++
			n = 0
			continue
		}
		if(n < 39)
			part[k][n++] = line[i]
	}
	if(k < 4)
		part[k][n] = 0
}

// ARP_H9Ships: aboard a ship, or a ship or its transporter is bringing him
bool:riding(id)
{
	if(!runs("ARP_H9Ships.amxx") || callfunc_begin("H9Ships_Riding","ARP_H9Ships.amxx") != 1)
		return false
	callfunc_push_int(id)
	return callfunc_end() != 0
}

bool:coming(id)
{
	if(!runs("ARP_H9Ships.amxx") || callfunc_begin("H9Ships_Bringing","ARP_H9Ships.amxx") != 1)
		return false
	callfunc_push_int(id)
	return callfunc_end() != 0
}

// The transporter takes hold of him for that many seconds (ARP_H9Beam). 0: he is let go
beam_hold(id,seconds)
{
	if(!runs("ARP_H9Beam.amxx") || callfunc_begin("H9Beam_Hold","ARP_H9Beam.amxx") != 1)
		return
	callfunc_push_int(id)
	callfunc_push_int(seconds)
	callfunc_end()
}

// The light where he was, and where he is: ARP_H9Beam's, or without it the game's own teleport flash
arrived(id,const Float:from[3])
{
	if(runs("ARP_H9Beam.amxx") && callfunc_begin("H9Beam_Moved","ARP_H9Beam.amxx") == 1)
	{
		callfunc_push_int(id)
		callfunc_push_float(from[0])
		callfunc_push_float(from[1])
		callfunc_push_float(from[2])
		if(callfunc_end())
			return
	}
	new Float:to[3]
	pev(id,pev_origin,to)
	for(new k = 0;k < 2;k++)
	{
		engfunc(EngFunc_MessageBegin,MSG_PVS,SVC_TEMPENTITY,k ? to : from,0)
		write_byte(TE_TELEPORT)
		engfunc(EngFunc_WriteCoord,k ? to[0] : from[0])
		engfunc(EngFunc_WriteCoord,k ? to[1] : from[1])
		engfunc(EngFunc_WriteCoord,k ? to[2] : from[2])
		message_end()
	}
}

// ---------------------------------------------------------------------------------------------------------------------- the server's console

public CmdShow()
{
	new map[64]
	get_mapname(map,charsmax(map))
	if(!g_Has)
	{
		server_print("afk: %s has no AFK room (configs/arp/maps/%s/afk.ini)",map,map)
		return PLUGIN_HANDLED
	}
	server_print("afk: arp_h9_afk %d on %s, wait %d s; the room %.0f %.0f %.0f .. %.0f %.0f %.0f; %d places in, %d at the gate; the pad %.0f %.0f %.0f within %.0f",
		get_pcvar_num(p_On),map,wait_seconds(),g_Min[0],g_Min[1],g_Min[2],g_Max[0],g_Max[1],g_Max[2],g_Arrives,g_Backs,g_Pad[0],g_Pad[1],g_Pad[2],g_PadReach)
	new name[33]
	for(new id = 1;id <= MAX_PLAYERS;id++)
	{
		if(!is_user_connected(id))
			continue
		if(g_In[id] || (is_user_alive(id) && in_room(id)))
		{
			get_user_name(id,name,charsmax(name))
			server_print("  in the room: #%d %s%s",id,name,g_In[id] ? "" : " (not by /afk)")
		}
		else if(g_Wait[id])
		{
			get_user_name(id,name,charsmax(name))
			server_print("  on his way: #%d %s, %d s",id,name,max(0,floatround(g_Till[id] - get_gametime(),floatround_ceil)))
		}
	}
	return PLUGIN_HANDLED
}
