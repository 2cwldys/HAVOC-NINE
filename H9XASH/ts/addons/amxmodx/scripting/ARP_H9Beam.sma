#include <amxmodx>
#include <amxmisc>
#include <fakemeta>
#include <ApolloRP_H9Cfg>

// H9: ARP_H9Beam -- the transporter, as everybody sees and hears it.
//
// Whoever is about to be taken away stands still for some seconds: at a spacedock, for "Return to ship", before the people aboard beam down (ARP_H9Ships), and before a
// character leaves the world (msscript's character window). For that time a shimmer of violet light rises round him, faint at first and in the end all there is to see of
// him, with a hum that climbs along. If he moves it breaks off and falls away. The one it has hold of sees his own view pulse in the same light.
//
// Whoever comes into the world arrives in it (arp_h9_beamfx_spawn 1): the light closes over the place with its sound, a shimmer stays on him and goes out, and his own view clears from
// the same light. Coming into the world: alive after having been dead, not there, or an observer, which a player is until he has picked a character. Bots arrive in it too.
//
//   H9Beam_Hold(id,seconds)    by callfunc: it takes hold of him and is done after that many seconds. 0: he is let go. Asked again for the same time it goes on as it is
//   H9Beam_Flash(id)           he is taken, or has just arrived: the light closes over his place and goes out
//   H9Beam_Moved(id,x,y,z)     by callfunc: he has just been moved here from x y z on the same map (a transporter, ARP_H9Transporter): the light closes over
//                              the place he left, with its sound, and he arrives where he is now as he would coming into the world
//   H9Beam_Spot(x,y,z)         by callfunc: a soft shimmer over a place, SPOT_TIME seconds, with no sound and nobody's view tinted. Up to SPOTS at once; the oldest gives way
//   H9Beam_Mark(key,x,y,z)     by callfunc: the transporter's light stays over a place, its sprite turning and a soft glow under it, until H9Beam_Unmark(key) or
//                              until the entity key is gone: where a body's things lie until they are taken (ARP_Inventory, arp_h9_deathloot_glow; msscript's
//                              bodies of monsters, chests.cpp). Asked again for the same key it moves there. Up to MARKS at once; the oldest gives way
//   H9Beam_Unmark(key)         by callfunc: that mark goes out
//   arp_h9_beam_mark <entity> <x y z|0>   the same from the server console, for msscript: 0 takes the mark away
//   arp_h9_beam <player> <seconds|0|go [x y z]>   the same from the server console, for msscript. x y z: where he stood, when he is somewhere else already
//   arp_h9_beam_npc <entity>   msscript: one of its NPCs comes into the world (arp_h9_beamfx_npc 1): the light closes over the place with its sound and a
//                              shimmer stays on it and goes out, as on a player who arrives. Up to NPC_ARRIVALS at once; the oldest gives way
//
// arp_h9_beamfx 0: none of it, and nothing is precached. The sprite and the sounds are made by modelling\make-beam-effect.py.

#define TICK 0.1
#define BEAM_TASK 48120
#define FRAMES 12                // of the sprite
#define SHELL 26.0               // the glow on him when it is done
#define WATCH_TASK 48121
#define WATCH 0.2
#define SETTLE 0.3               // seconds from coming alive to the light: he is put in his place meanwhile
#define COME 2.6                 // seconds the shimmer stays on who has arrived
#define NPC_ARRIVALS 16          // NPC arrivals in the light at once (arp_h9_beam_npc)
#define SPOTS 16                 // places in a soft shimmer at once (H9Beam_Spot)
#define SPOT_TIME 2.2            // seconds one of them comes and goes
#define MARKS 64                 // places marked at once until they are looted (H9Beam_Mark): 32 bodies of msscript's and the dead players' things
#define MARK_SHINE 2.0           // seconds between the renewals of a mark's glow

new const g_Sprite[] = "sprites/h9_beam.spr"
enum
{
	SND_HOLD,
	SND_GO,
	SND_LOST
}
new const g_Sounds[][] = {"h9/beam/hold.wav","h9/beam/go.wav","h9/beam/lost.wav"}

new p_On
new p_Spawn
new p_Npc
new bool:g_Up
new g_MsgFade
new bool:g_Runs

new bool:g_Held[MAX_PLAYERS + 1]
new Float:g_From[MAX_PLAYERS + 1]
new Float:g_Till[MAX_PLAYERS + 1]
new Float:g_Pulse[MAX_PLAYERS + 1]           // when his view is tinted again
new Float:g_Hum[MAX_PLAYERS + 1]             // when the hum's pitch is raised again
new g_Ent[MAX_PLAYERS + 1]
new bool:g_Glows[MAX_PLAYERS + 1]
new g_Fx[MAX_PLAYERS + 1]                    // how he was drawn before
new g_Mode[MAX_PLAYERS + 1]
new Float:g_Amt[MAX_PLAYERS + 1]
new Float:g_Colour[MAX_PLAYERS + 1][3]

new Float:g_GoneAt[MAX_PLAYERS + 1]          // the light over a place where somebody was taken, or has arrived
new g_GoneEnt[MAX_PLAYERS + 1]

new bool:g_Away[MAX_PLAYERS + 1]             // not in the world at the last look
new Float:g_ComeAt[MAX_PLAYERS + 1]          // when he is to arrive, 0.0: he has
new Float:g_Came[MAX_PLAYERS + 1]
new g_ComeEnt[MAX_PLAYERS + 1]               // the shimmer on who has arrived
new g_NpcBody[NPC_ARRIVALS]                  // an NPC arriving: its entity, the light over its place, the shimmer on it, when
new g_NpcGone[NPC_ARRIVALS]
new g_NpcCome[NPC_ARRIVALS]
new Float:g_NpcAt[NPC_ARRIVALS]
new g_SpotEnt[SPOTS]                         // a shimmer over a place, and since when
new Float:g_SpotAt[SPOTS]
new g_MarkKey[MARKS]                         // a mark until its things are taken: the entity it is for (0: free), its light, since when, its next glow
new g_MarkEnt[MARKS]
new Float:g_MarkAt[MARKS]
new Float:g_MarkShine[MARKS]

public plugin_precache()
{
	if(!h9_cfg_num("arp_h9_beamfx",0))
		return

	new path[64]
	g_Up = file_exists(g_Sprite,true) != 0
	for(new i;i < sizeof g_Sounds;i++)
	{
		formatex(path,charsmax(path),"sound/%s",g_Sounds[i])
		if(!file_exists(path,true))
			g_Up = false
	}
	if(!g_Up)
		return

	precache_model(g_Sprite)
	for(new i;i < sizeof g_Sounds;i++)
		precache_sound(g_Sounds[i])
}

public plugin_init()
{
	register_plugin("ARP - H9 Beam","1.0","HAVOC 9")
	p_On = register_cvar("arp_h9_beamfx","0")
	p_Spawn = register_cvar("arp_h9_beamfx_spawn","0")
	// 1: msscript's NPCs arrive in the transporter's light as players do (arp_h9_beam_npc)
	p_Npc = register_cvar("arp_h9_beamfx_npc","0")
	register_srvcmd("arp_h9_beam","CmdBeam")
	register_srvcmd("arp_h9_beam_npc","CmdBeamNpc")
	register_srvcmd("arp_h9_beam_mark","CmdBeamMark")
	g_MsgFade = get_user_msgid("ScreenFade")

	for(new id = 1;id <= MAX_PLAYERS;id++)
		g_Away[id] = true
	if(g_Up)
		set_task(WATCH,"Watch",WATCH_TASK,"",0,"b")
}

public client_putinserver(id)
{
	g_Away[id] = true
	g_ComeAt[id] = 0.0
}

public Watch()
{
	new Float:now = get_gametime(),last = min(get_maxplayers(),MAX_PLAYERS)
	for(new id = 1;id <= last;id++)
	{
		if(!is_user_connected(id) || is_user_hltv(id))
			continue
		if(!is_user_alive(id) || pev(id,pev_iuser1))
		{
			g_Away[id] = true
			g_ComeAt[id] = 0.0
			continue
		}
		if(g_Away[id])
		{
			g_Away[id] = false
			g_ComeAt[id] = now + SETTLE
		}
		if(g_ComeAt[id] > 0.0 && now >= g_ComeAt[id])
		{
			g_ComeAt[id] = 0.0
			if(get_pcvar_num(p_Spawn))
				arrive(id,now)
		}
	}
}

arrive(id,Float:now)
{
	// a ship has just set him down in the same light
	if(!works() || g_GoneEnt[id] && now - g_GoneAt[id] < 1.4)
		return

	new Float:at[3]
	pev(id,pev_origin,at)
	flash(id,at)
	come_end(id)
	g_ComeEnt[id] = light_make(at)
	g_Came[id] = now
	tint(id,COME,235,true)
}

come_end(id)
{
	if(g_ComeEnt[id] && pev_valid(g_ComeEnt[id]))
		engfunc(EngFunc_RemoveEntity,g_ComeEnt[id])
	g_ComeEnt[id] = 0
}

// On him wherever he goes, fainter and fainter
come_tick(id,Float:now)
{
	new Float:part = (now - g_Came[id]) / COME,Float:at[3]
	if(part >= 1.0 || !is_user_alive(id) || !pev_valid(g_ComeEnt[id]))
	{
		come_end(id)
		return
	}
	pev(id,pev_origin,at)
	light_set(g_ComeEnt[id],at,255.0 * (1.0 - part) * (1.0 - part),0.46 - 0.1 * part,now)
}

// msscript: one of its NPCs has come into the world
public CmdBeamNpc()
{
	new arg[8]
	read_argv(1,arg,charsmax(arg))
	new ent = str_to_num(arg)
	if(!works() || !get_pcvar_num(p_Npc) || ent <= MAX_PLAYERS || !pev_valid(ent))
		return PLUGIN_HANDLED

	// a free place, else the oldest arrival gives way
	new slot = -1,Float:now = get_gametime(),Float:at[3]
	for(new i;i < NPC_ARRIVALS && slot < 0;i++)
		if(!g_NpcGone[i] && !g_NpcCome[i])
			slot = i
	if(slot < 0)
	{
		slot = 0
		for(new i = 1;i < NPC_ARRIVALS;i++)
			if(g_NpcAt[i] < g_NpcAt[slot])
				slot = i
	}
	npc_end(slot)

	pev(ent,pev_origin,at)
	g_NpcBody[slot] = ent
	g_NpcAt[slot] = now
	g_NpcGone[slot] = light_make(at)
	g_NpcCome[slot] = light_make(at)
	engfunc(EngFunc_EmitAmbientSound,0,at,g_Sounds[SND_GO],0.9,ATTN_NORM,0,PITCH_NORM)
	shine(at,30,10)
	runs()

	return PLUGIN_HANDLED
}

npc_end(i)
{
	if(g_NpcGone[i] && pev_valid(g_NpcGone[i]))
		engfunc(EngFunc_RemoveEntity,g_NpcGone[i])
	if(g_NpcCome[i] && pev_valid(g_NpcCome[i]))
		engfunc(EngFunc_RemoveEntity,g_NpcCome[i])
	g_NpcGone[i] = g_NpcCome[i] = g_NpcBody[i] = 0
}

// the light over its place goes out in 1.4 seconds; the shimmer on it follows it, fainter and fainter, for COME seconds
npc_tick(i,Float:now)
{
	new Float:age = now - g_NpcAt[i],Float:at[3]
	if(g_NpcGone[i])
	{
		if(age >= 1.4 || !pev_valid(g_NpcGone[i]))
		{
			if(pev_valid(g_NpcGone[i]))
				engfunc(EngFunc_RemoveEntity,g_NpcGone[i])
			g_NpcGone[i] = 0
		}
		else
		{
			pev(g_NpcGone[i],pev_origin,at)
			light_set(g_NpcGone[i],at,255.0 * (1.0 - age / 1.4),0.48 - 0.1 * age,now)
		}
	}
	if(g_NpcCome[i])
	{
		new Float:part = age / COME
		if(part >= 1.0 || !pev_valid(g_NpcCome[i]) || !pev_valid(g_NpcBody[i]))
		{
			if(pev_valid(g_NpcCome[i]))
				engfunc(EngFunc_RemoveEntity,g_NpcCome[i])
			g_NpcCome[i] = 0
		}
		else
		{
			pev(g_NpcBody[i],pev_origin,at)
			light_set(g_NpcCome[i],at,255.0 * (1.0 - part) * (1.0 - part),0.46 - 0.1 * part,now)
		}
	}
	if(!g_NpcGone[i] && !g_NpcCome[i])
		g_NpcBody[i] = 0
}

// a soft shimmer over a place: it comes up, stands and goes out
public H9Beam_Spot(Float:x,Float:y,Float:z)
{
	if(!works())
		return 0

	// a free one, else the oldest gives way
	new slot = -1,Float:at[3]
	for(new i;i < SPOTS && slot < 0;i++)
		if(!g_SpotEnt[i])
			slot = i
	if(slot < 0)
	{
		slot = 0
		for(new i = 1;i < SPOTS;i++)
			if(g_SpotAt[i] < g_SpotAt[slot])
				slot = i
		if(pev_valid(g_SpotEnt[slot]))
			engfunc(EngFunc_RemoveEntity,g_SpotEnt[slot])
	}

	at[0] = x
	at[1] = y
	at[2] = z
	g_SpotEnt[slot] = light_make(at)
	if(!g_SpotEnt[slot])
		return 0
	g_SpotAt[slot] = get_gametime()
	light_set(g_SpotEnt[slot],at,1.0,0.3,g_SpotAt[slot])
	shine(at,12,floatround(SPOT_TIME * 10.0))
	runs()

	return 1
}

// the transporter's light over a place until what lies there is taken: the light stays, turning, and glows
public H9Beam_Mark(key,Float:x,Float:y,Float:z)
{
	if(!works() || key <= 0 || !pev_valid(key))
		return 0

	// its own, else a free one, else the oldest gives way
	new slot = -1,Float:at[3],Float:now = get_gametime()
	for(new i;i < MARKS && slot < 0;i++)
		if(g_MarkKey[i] == key)
			slot = i
	for(new i;i < MARKS && slot < 0;i++)
		if(!g_MarkKey[i])
			slot = i
	if(slot < 0)
	{
		slot = 0
		for(new i = 1;i < MARKS;i++)
			if(g_MarkAt[i] < g_MarkAt[slot])
				slot = i
		mark_end(slot)
	}

	at[0] = x
	at[1] = y
	at[2] = z
	if(g_MarkKey[slot] == key && pev_valid(g_MarkEnt[slot]))
	{
		engfunc(EngFunc_SetOrigin,g_MarkEnt[slot],at)
		return 1
	}
	g_MarkEnt[slot] = light_make(at)
	if(!g_MarkEnt[slot])
		return 0
	g_MarkKey[slot] = key
	g_MarkAt[slot] = now
	g_MarkShine[slot] = 0.0
	runs()

	return 1
}

public H9Beam_Unmark(key)
{
	for(new i;i < MARKS;i++)
		if(g_MarkKey[i] && g_MarkKey[i] == key)
			mark_end(i)
	return 1
}

// msscript: arp_h9_beam_mark <entity> <x y z>, or <entity> 0 to take it away
public CmdBeamMark()
{
	new arg[16],Float:at[3]
	read_argv(1,arg,charsmax(arg))
	new key = str_to_num(arg)
	if(read_argc() < 5)
	{
		H9Beam_Unmark(key)
		return PLUGIN_HANDLED
	}
	for(new i;i < 3;i++)
	{
		read_argv(i + 2,arg,charsmax(arg))
		at[i] = str_to_float(arg)
	}
	H9Beam_Mark(key,at[0],at[1],at[2])

	return PLUGIN_HANDLED
}

mark_end(i)
{
	if(g_MarkEnt[i] && pev_valid(g_MarkEnt[i]))
		engfunc(EngFunc_RemoveEntity,g_MarkEnt[i])
	g_MarkEnt[i] = g_MarkKey[i] = 0
}

// it comes up in a second, then breathes; the glow under it is renewed every MARK_SHINE seconds
mark_tick(i,Float:now)
{
	if(!pev_valid(g_MarkKey[i]) || !pev_valid(g_MarkEnt[i]) || !works())
	{
		mark_end(i)
		return
	}
	new Float:at[3],Float:up = floatmin((now - g_MarkAt[i]) / 1.0,1.0)
	pev(g_MarkEnt[i],pev_origin,at)
	light_set(g_MarkEnt[i],at,up * (150.0 + 50.0 * floatsin(now * 120.0,degrees)),0.3,now)
	if(now >= g_MarkShine[i])
	{
		g_MarkShine[i] = now + MARK_SHINE
		shine(at,12,floatround(MARK_SHINE * 10.0) + 2)
	}
}

spot_tick(i,Float:now)
{
	new Float:part = (now - g_SpotAt[i]) / SPOT_TIME,Float:at[3]
	if(part >= 1.0 || !pev_valid(g_SpotEnt[i]))
	{
		if(pev_valid(g_SpotEnt[i]))
			engfunc(EngFunc_RemoveEntity,g_SpotEnt[i])
		g_SpotEnt[i] = 0
		return
	}
	pev(g_SpotEnt[i],pev_origin,at)
	light_set(g_SpotEnt[i],at,190.0 * floatsin(part * 180.0,degrees),0.3,now)
}

public CmdBeam()
{
	new arg[8],what[8]
	read_argv(1,arg,charsmax(arg))
	read_argv(2,what,charsmax(what))
	new id = str_to_num(arg)
	if(id < 1 || id > MAX_PLAYERS || !what[0])
	{
		server_print("arp_h9_beam <player's slot> <seconds|0|go [x y z]>")
		return PLUGIN_HANDLED
	}
	if(equali(what,"go"))
	{
		new Float:at[3],num[16]
		if(read_argc() >= 6)
			for(new i;i < 3;i++)
			{
				read_argv(3 + i,num,charsmax(num))
				at[i] = str_to_float(num)
			}
		else if(is_user_connected(id))
			pev(id,pev_origin,at)
		flash(id,at)
	}
	else
		H9Beam_Hold(id,str_to_num(what))

	return PLUGIN_HANDLED
}

bool:works()
	return g_Up && get_pcvar_num(p_On) != 0

public H9Beam_Hold(id,seconds)
{
	if(id < 1 || id > MAX_PLAYERS)
		return 0
	if(seconds < 1)
	{
		if(g_Held[id])
			let_go(id,true)
		return 1
	}
	if(!works() || !is_user_alive(id))
		return 0

	new Float:now = get_gametime(),Float:at[3]
	if(g_Held[id] && floatabs(now + float(seconds) - g_Till[id]) < 1.6)
		return 1
	if(!g_Held[id])
	{
		g_Glows[id] = false
		pev(id,pev_origin,at)
		g_Ent[id] = light_make(at)
	}
	g_Held[id] = true
	g_From[id] = now
	g_Till[id] = now + float(seconds)
	g_Pulse[id] = now
	g_Hum[id] = now + 1.0
	emit_sound(id,CHAN_STATIC,g_Sounds[SND_HOLD],0.35,ATTN_STATIC,0,80)
	runs()

	return 1
}

public H9Beam_Flash(id)
{
	new Float:at[3]
	if(id < 1 || id > MAX_PLAYERS || !is_user_connected(id))
		return 0

	pev(id,pev_origin,at)
	return flash(id,at)
}

// Moved on the same map: the light where he was, and he arrives where he is
public H9Beam_Moved(id,Float:x,Float:y,Float:z)
{
	if(id < 1 || id > MAX_PLAYERS || !is_user_connected(id))
		return 0
	if(g_Held[id])
		let_go(id,false)
	if(!works())
		return 0

	new Float:from[3],Float:at[3],Float:now = get_gametime()
	from[0] = x
	from[1] = y
	from[2] = z
	engfunc(EngFunc_EmitAmbientSound,0,from,g_Sounds[SND_GO],0.9,ATTN_NORM,0,PITCH_NORM)
	H9Beam_Spot(x,y,z)
	shine(from,30,10)
	pev(id,pev_origin,at)
	flash(id,at)
	come_end(id)
	g_ComeEnt[id] = light_make(at)
	g_Came[id] = now
	tint(id,COME,235,true)

	return 1
}

flash(id,const Float:at[3])
{
	if(!is_user_connected(id))
		return 0
	if(g_Held[id])
		let_go(id,false)
	if(!works())
		return 0

	if(g_GoneEnt[id] && pev_valid(g_GoneEnt[id]))
		engfunc(EngFunc_RemoveEntity,g_GoneEnt[id])
	g_GoneEnt[id] = light_make(at)
	g_GoneAt[id] = get_gametime()
	// the place sounds, not he: he may be gone before it is over
	engfunc(EngFunc_EmitAmbientSound,0,at,g_Sounds[SND_GO],0.9,ATTN_NORM,0,PITCH_NORM)
	shine(at,30,10)
	tint(id,0.9,200)
	runs()

	return 1
}

public client_disconnected(id)
{
	if(g_Held[id])
		let_go(id,false)
	come_end(id)
	g_Away[id] = true
}

runs()
{
	if(g_Runs)
		return
	g_Runs = true
	set_task(TICK,"Tick",BEAM_TASK,"",0,"b")
}

public Tick()
{
	new Float:now = get_gametime(),bool:any
	for(new id = 1;id <= MAX_PLAYERS;id++)
	{
		if(g_Held[id])
		{
			any = true
			held_tick(id,now)
		}
		if(g_GoneEnt[id])
		{
			any = true
			gone_tick(id,now)
		}
		if(g_ComeEnt[id])
		{
			any = true
			come_tick(id,now)
		}
	}
	for(new i;i < NPC_ARRIVALS;i++)
		if(g_NpcGone[i] || g_NpcCome[i])
		{
			any = true
			npc_tick(i,now)
		}
	for(new i;i < SPOTS;i++)
		if(g_SpotEnt[i])
		{
			any = true
			spot_tick(i,now)
		}
	for(new i;i < MARKS;i++)
		if(g_MarkKey[i])
		{
			any = true
			mark_tick(i,now)
		}
	if(!any)
	{
		g_Runs = false
		remove_task(BEAM_TASK)
	}
}

held_tick(id,Float:now)
{
	// whoever asked for it ends it. A second later it ends by itself
	if(!is_user_alive(id) || now > g_Till[id] + 1.5)
	{
		let_go(id,is_user_alive(id) != 0)
		return
	}

	new Float:part = floatclamp((now - g_From[id]) / floatmax(g_Till[id] - g_From[id],0.1),0.0,1.0),Float:at[3]
	new Float:much = 0.12 + 0.88 * part * part
	pev(id,pev_origin,at)
	light_set(g_Ent[id],at,much * 255.0,0.36 + 0.1 * part,now)

	if(!g_Glows[id])
	{
		g_Glows[id] = true
		g_Fx[id] = pev(id,pev_renderfx)
		g_Mode[id] = pev(id,pev_rendermode)
		pev(id,pev_renderamt,g_Amt[id])
		pev(id,pev_rendercolor,g_Colour[id])
	}
	// somebody who is drawn in a way of his own (a cloak, a fade) keeps it
	if(g_Mode[id] == kRenderNormal && g_Fx[id] == kRenderFxNone)
	{
		new Float:colour[3]
		colour[0] = 60.0 + 110.0 * much
		colour[1] = 20.0 + 70.0 * much
		colour[2] = 90.0 + 165.0 * much
		set_pev(id,pev_renderfx,kRenderFxGlowShell)
		set_pev(id,pev_rendercolor,colour)
		set_pev(id,pev_renderamt,1.0 + SHELL * much)
	}

	if(now >= g_Pulse[id])
	{
		new Float:every = 1.6 - 0.9 * part
		g_Pulse[id] = now + every
		tint(id,every,floatround(14.0 + 96.0 * much))
		shine(at,floatround(6.0 + 14.0 * much),floatround(every * 10.0) + 1)
	}
	if(now >= g_Hum[id])
	{
		g_Hum[id] = now + 1.0
		emit_sound(id,CHAN_STATIC,g_Sounds[SND_HOLD],0.35 + 0.5 * part,ATTN_STATIC,SND_CHANGE_PITCH | SND_CHANGE_VOL,80 + floatround(50.0 * part))
	}
}

let_go(id,bool:lost)
{
	g_Held[id] = false
	if(g_Ent[id] && pev_valid(g_Ent[id]))
		engfunc(EngFunc_RemoveEntity,g_Ent[id])
	g_Ent[id] = 0
	if(!is_user_connected(id))
		return

	emit_sound(id,CHAN_STATIC,g_Sounds[SND_HOLD],0.0,ATTN_STATIC,SND_STOP,PITCH_NORM)
	if(lost)
		emit_sound(id,CHAN_STATIC,g_Sounds[SND_LOST],0.6,ATTN_NORM,0,PITCH_NORM)
	// the glow is taken back only where it is still this one
	if(g_Glows[id] && g_Mode[id] == kRenderNormal && g_Fx[id] == kRenderFxNone && pev(id,pev_renderfx) == kRenderFxGlowShell)
	{
		set_pev(id,pev_renderfx,g_Fx[id])
		set_pev(id,pev_rendermode,g_Mode[id])
		set_pev(id,pev_renderamt,g_Amt[id])
		set_pev(id,pev_rendercolor,g_Colour[id])
	}
	g_Glows[id] = false
}

// Over the place: narrower and brighter at first, then out
gone_tick(id,Float:now)
{
	new ent = g_GoneEnt[id],Float:age = now - g_GoneAt[id],Float:at[3]
	if(!pev_valid(ent))
	{
		g_GoneEnt[id] = 0
		return
	}
	if(age >= 1.4)
	{
		engfunc(EngFunc_RemoveEntity,ent)
		g_GoneEnt[id] = 0
		return
	}
	pev(ent,pev_origin,at)
	light_set(ent,at,255.0 * (1.0 - age / 1.4),0.48 - 0.1 * age,now)
}

light_make(const Float:at[3])
{
	new ent = engfunc(EngFunc_CreateNamedEntity,engfunc(EngFunc_AllocString,"info_target"))
	if(!pev_valid(ent))
		return 0

	engfunc(EngFunc_SetModel,ent,g_Sprite)
	engfunc(EngFunc_SetSize,ent,Float:{-1.0,-1.0,-1.0},Float:{1.0,1.0,1.0})
	set_pev(ent,pev_classname,"arp_h9_beam")
	set_pev(ent,pev_movetype,MOVETYPE_NOCLIP)
	set_pev(ent,pev_solid,SOLID_NOT)
	set_pev(ent,pev_rendermode,kRenderTransAdd)
	set_pev(ent,pev_rendercolor,Float:{255.0,255.0,255.0})
	light_set(ent,at,20.0,0.36,get_gametime())

	return ent
}

light_set(ent,const Float:at[3],Float:amount,Float:scale,Float:now)
{
	if(!ent || !pev_valid(ent))
		return

	set_pev(ent,pev_renderamt,floatclamp(amount,0.0,255.0))
	set_pev(ent,pev_scale,scale)
	set_pev(ent,pev_frame,float(floatround(now / TICK,floatround_floor) % FRAMES))
	engfunc(EngFunc_SetOrigin,ent,at)
}

shine(const Float:at[3],radius,tenths)
{
	engfunc(EngFunc_MessageBegin,MSG_PVS,SVC_TEMPENTITY,at,0)
	write_byte(TE_DLIGHT)
	engfunc(EngFunc_WriteCoord,at[0])
	engfunc(EngFunc_WriteCoord,at[1])
	engfunc(EngFunc_WriteCoord,at[2])
	write_byte(clamp(radius,1,60))
	write_byte(150)
	write_byte(80)
	write_byte(255)
	write_byte(clamp(tenths,1,50))
	write_byte(clamp(radius,4,40))
	message_end()
}

// His view in the transporter's light, and clear again after those seconds
tint(id,Float:seconds,alpha,bool:sure = false)
{
	if(!g_MsgFade || is_user_bot(id))
		return

	message_begin(sure ? MSG_ONE : MSG_ONE_UNRELIABLE,g_MsgFade,_,id)
	write_short(floatround(seconds * 4096.0))
	write_short(0)
	write_short(0)
	write_byte(150)
	write_byte(90)
	write_byte(255)
	write_byte(clamp(alpha,0,255))
	message_end()
}
