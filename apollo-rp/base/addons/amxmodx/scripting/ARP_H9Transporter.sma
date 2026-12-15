#include <amxmodx>
#include <amxmisc>
#include <fakemeta>
#include <hamsandwich>
#include <h9_vgui>

// H9: ARP_H9Transporter -- transporter pads that take players to another place on the same map (docs\ARP_TRANSPORTERS.txt; arp_h9_transporter 1; the plugin's own default is 0).
//
// A map that has configs\arp\maps\<map>\transporters.ini has them. Press E on a transporter's console: whoever pressed it and everybody standing on its pad hold still for
// some seconds in ARP_H9Beam's light, with its hum, and are then taken: the light closes over the place each left, and each arrives at the other end as one who comes into
// the world. Who moves meanwhile stays where he is. Without ARP_H9Beam the same happens with the game's own teleport flash.
//
// transporters.ini (the map's build writes it, or a mapper by hand; ; # and // start a note):
//   [transporter <name>]           a transporter (up to 8)
//   console = <name>               the func_button entities whose netname or targetname this is: E on one starts it
//   pad = x0 y0 z0 x1 y1 z1        who stands here goes along (his origin, the middle of his body, inside), the corners in any order
//   to = x y z [yaw]               where one arrives: the floor under his feet, and which way he looks; up to 8 lines, one for each who goes at once.
//                                  Each takes the first that is free, and nobody arrives on another
//   hold = 3                       optional: seconds to hold still, 1 to 10
//   title = Cinder Station         optional: where it goes, as the players are told
// The console wants spawnflags 1 (it does not move). With no plugin running it is a button that does nothing.
//
// arp_h9_transporter_status, the server's console: the transporters and what each has found.

#define TR_MAX      8
#define TR_SPOTS    8
#define TR_BUTTONS  4
#define TR_TICK     0.1
#define TR_TASK     48840
#define TR_MOVE     24.0              // a rider who moves this far from where he stood stays behind
#define TR_SAY      1.0               // seconds between two notices to one player
#define TR_REST     2.0               // seconds after it has gone before it can be used again

new const SND_ASK[] = "buttons/button3.wav"
new const SND_NO[] = "buttons/button10.wav"

new p_On

new g_Name[TR_MAX][32]
new g_Title[TR_MAX][48]
new g_ConsoleName[TR_MAX][32]
new g_Console[TR_MAX][TR_BUTTONS]
new g_Consoles[TR_MAX]
new Float:g_Pad[TR_MAX][6]
new bool:g_HasPad[TR_MAX]
new Float:g_Spot[TR_MAX][TR_SPOTS][4]
new g_Spots[TR_MAX]
new g_Hold[TR_MAX]
new g_Num

new Float:g_GoAt[TR_MAX]                 // when it takes its riders, 0.0: idle
new Float:g_Rest[TR_MAX]                 // not again before this
new g_Rides[MAX_PLAYERS + 1]             // the transporter he rides, plus one; 0: none
new Float:g_From[MAX_PLAYERS + 1][3]
new Float:g_Said[MAX_PLAYERS + 1]
new g_MsgFade

public plugin_precache()
{
	h9vgui_precache() // its messages are H9 notices (h9vgui_center)
	precache_sound(SND_ASK)
	precache_sound(SND_NO)
}

public plugin_init()
{
	register_plugin("ARP - H9 Transporter","1.0","HAVOC 9")
	h9vgui_init("arptp")

	p_On = register_cvar("arp_h9_transporter","0")

	register_srvcmd("arp_h9_transporter_status","CmdStatus")
	RegisterHam(Ham_Use,"func_button","ButtonUse")
	g_MsgFade = get_user_msgid("ScreenFade")
}

public plugin_cfg()
{
	read_ini()
	if(g_Num)
		set_task(TR_TICK,"Tick",TR_TASK,_,_,"b")
}

public client_disconnected(id)
	g_Rides[id] = 0

// ---------------------------------------------------------------------------------------------------------------------- transporters.ini

read_ini()
{
	new path[192],map[64]
	get_configsdir(path,charsmax(path))
	get_mapname(map,charsmax(map))
	format(path,charsmax(path),"%s/arp/maps/%s/transporters.ini",path,map)
	if(!file_exists(path))
		return

	new fp = fopen(path,"r")
	if(!fp)
		return

	new line[256],key[32],value[200],t = -1,n
	while(!feof(fp))
	{
		fgets(fp,line,charsmax(line))
		trim(line)
		n++
		if(!line[0] || line[0] == ';' || line[0] == '#' || (line[0] == '/' && line[1] == '/'))
			continue

		if(line[0] == '[')
		{
			new close = contain(line,"]")
			t = -1
			if(close < 0)
			{
				log_amx("[ARP] transporters.ini of %s, line %d: no ] in ^"%s^"",map,n,line)
				continue
			}
			line[close] = 0
			new head[16],name[48]
			parse(line[1],head,charsmax(head),name,charsmax(name))
			if(!equali(head,"transporter") || !name[0])
				log_amx("[ARP] transporters.ini of %s, line %d: [%s] is no [transporter <name>]",map,n,line[1])
			else if(g_Num >= TR_MAX)
				log_amx("[ARP] transporters.ini of %s: more than %d transporters, [transporter %s] left out",map,TR_MAX,name)
			else
			{
				t = g_Num++
				copy(g_Name[t],charsmax(g_Name[]),name)
				copy(g_Title[t],charsmax(g_Title[]),name)
				g_Hold[t] = 3
			}
			continue
		}
		if(t < 0)
		{
			log_amx("[ARP] transporters.ini of %s, line %d: ^"%s^" outside a [transporter]",map,n,line)
			continue
		}

		strtok(line,key,charsmax(key),value,charsmax(value),'=')
		trim(key)
		trim(value)

		if(equali(key,"console"))
			copy(g_ConsoleName[t],charsmax(g_ConsoleName[]),value)
		else if(equali(key,"pad"))
		{
			if(box_of(value,g_Pad[t]))
				g_HasPad[t] = true
			else
				log_amx("[ARP] transporters.ini of %s, line %d: ^"%s^" is no box (x0 y0 z0 x1 y1 z1)",map,n,value)
		}
		else if(equali(key,"to"))
		{
			new part[4][16],got = parse(value,part[0],15,part[1],15,part[2],15,part[3],15)
			if(got < 3)
				log_amx("[ARP] transporters.ini of %s, line %d: ^"%s^" is no place (x y z [yaw])",map,n,value)
			else if(g_Spots[t] >= TR_SPOTS)
				log_amx("[ARP] transporters.ini of %s: [transporter %s] has more than %d places to arrive",map,g_Name[t],TR_SPOTS)
			else
			{
				new s = g_Spots[t]++
				for(new k = 0;k < 4;k++)
					g_Spot[t][s][k] = k < got ? str_to_float(part[k]) : 0.0
			}
		}
		else if(equali(key,"hold"))
			g_Hold[t] = clamp(str_to_num(value),1,10)
		else if(equali(key,"title"))
			copy(g_Title[t],charsmax(g_Title[]),value)
		else
			log_amx("[ARP] transporters.ini of %s, line %d: no such key ^"%s^"",map,n,key)
	}
	fclose(fp)

	// one without a console or a place to arrive is none: it is left out, and said
	for(new i = 0;i < g_Num;i++)
	{
		g_Consoles[i] = find_named("func_button",g_ConsoleName[i],g_Console[i])
		if(!g_Consoles[i] || !g_Spots[i])
		{
			log_amx("[ARP] transporters.ini of %s: [transporter %s] has no func_button ^"%s^" or no place to arrive: it is left out",map,g_Name[i],g_ConsoleName[i])
			g_Consoles[i] = 0
		}
	}
	log_amx("[ARP] transporters: %d on %s",g_Num,map)
}

bool:box_of(const text[],Float:b[6])
{
	new part[6][16]
	if(parse(text,part[0],15,part[1],15,part[2],15,part[3],15,part[4],15,part[5],15) != 6)
		return false
	new Float:v[6]
	for(new i = 0;i < 6;i++)
		v[i] = str_to_float(part[i])
	for(new k = 0;k < 3;k++)
	{
		b[k] = floatmin(v[k],v[k + 3])
		b[k + 3] = floatmax(v[k],v[k + 3])
	}
	return true
}

// the entities of a class whose netname or targetname is the name given; how many
find_named(const classname[],const name[],out[TR_BUTTONS])
{
	if(!name[0])
		return 0
	new ent = -1,count,text[32]
	while((ent = engfunc(EngFunc_FindEntityByString,ent,"classname",classname)) > 0)
	{
		pev(ent,pev_netname,text,charsmax(text))
		if(!equali(text,name))
		{
			pev(ent,pev_targetname,text,charsmax(text))
			if(!equali(text,name))
				continue
		}
		if(count < TR_BUTTONS)
			out[count++] = ent
	}
	return count
}

bool:inside(const Float:b[6],const Float:at[3])
	return at[0] >= b[0] && at[0] <= b[3] && at[1] >= b[1] && at[1] <= b[4] && at[2] >= b[2] && at[2] <= b[5]

// ---------------------------------------------------------------------------------------------------------------------- the console

public ButtonUse(ent,caller,activator,type,Float:value)
{
	if(!get_pcvar_num(p_On) || activator < 1 || activator > MAX_PLAYERS || !is_user_alive(activator))
		return HAM_IGNORED

	new t = -1
	for(new i = 0;i < g_Num && t < 0;i++)
		for(new k = 0;k < g_Consoles[i];k++)
			if(g_Console[i][k] == ent)
				t = i
	if(t < 0)
		return HAM_IGNORED

	start(t,activator)
	return HAM_IGNORED
}

start(t,id)
{
	new Float:now = get_gametime()
	if(g_GoAt[t] > 0.0 || now < g_Rest[t])
	{
		emit_sound(id,CHAN_ITEM,SND_NO,0.8,ATTN_NORM,0,PITCH_NORM)
		say(id,"The transporter is busy: wait a moment")
		return
	}
	if(g_Rides[id])
		return

	emit_sound(id,CHAN_ITEM,SND_ASK,0.8,ATTN_NORM,0,PITCH_NORM)
	g_GoAt[t] = now + float(g_Hold[t])
	new Float:at[3],riders
	for(new p = 1;p <= MAX_PLAYERS;p++)
	{
		if(!is_user_alive(p) || g_Rides[p])
			continue
		pev(p,pev_origin,at)
		if(p != id && !(g_HasPad[t] && inside(g_Pad[t],at)))
			continue
		if(riders >= g_Spots[t])
		{
			say(p,"The transporter takes no more at once: wait for the next")
			continue
		}
		riders++
		g_Rides[p] = t + 1
		g_From[p] = at
		g_Said[p] = 0.0
		beam_hold(p,g_Hold[t])
	}
}

// ---------------------------------------------------------------------------------------------------------------------- holding still, and going

public Tick()
{
	new Float:now = get_gametime(),Float:at[3]
	for(new p = 1;p <= MAX_PLAYERS;p++)
	{
		new t = g_Rides[p] - 1
		if(t < 0)
			continue
		if(!is_user_alive(p))
		{
			g_Rides[p] = 0
			continue
		}
		pev(p,pev_origin,at)
		if(get_distance_f(at,g_From[p]) > TR_MOVE)
		{
			g_Rides[p] = 0
			beam_hold(p,0)
			g_Said[p] = 0.0
			say(p,"You stay here")
			continue
		}
		if(now < g_GoAt[t])
		{
			new left = floatround(g_GoAt[t] - now,floatround_ceil)
			if(now - g_Said[p] >= TR_SAY)
			{
				h9vgui_center(p,"tp.count",200,160,255,1.2,"Transporter to %s in %d^nHold still",g_Title[t],left)
				g_Said[p] = now
			}
		}
	}

	for(new t = 0;t < g_Num;t++)
		if(g_GoAt[t] > 0.0 && now >= g_GoAt[t])
			go(t)
}

go(t)
{
	new bool:taken[TR_SPOTS]
	g_GoAt[t] = 0.0
	g_Rest[t] = get_gametime() + TR_REST
	for(new p = 1;p <= MAX_PLAYERS;p++)
	{
		if(g_Rides[p] != t + 1)
			continue
		g_Rides[p] = 0
		if(!is_user_alive(p))
			continue

		new s = free_spot(t,p,taken)
		if(s < 0)
		{
			beam_hold(p,0)
			say(p,"There is no room at the other end: try again")
			continue
		}
		taken[s] = true

		new Float:to[3],Float:look[3]
		to[0] = g_Spot[t][s][0]
		to[1] = g_Spot[t][s][1]
		to[2] = g_Spot[t][s][2] + 37.0
		look[1] = g_Spot[t][s][3]
		engfunc(EngFunc_SetOrigin,p,to)
		set_pev(p,pev_velocity,Float:{0.0,0.0,0.0})
		set_pev(p,pev_angles,look)
		set_pev(p,pev_v_angle,look)
		set_pev(p,pev_fixangle,1)
		arrived(p,g_From[p],to)
		h9vgui_center(p,"tp.say",200,160,255,3.0,"%s",g_Title[t])
	}
}

// the first place to arrive that nobody else is to take and nothing stands in
free_spot(t,id,const bool:taken[TR_SPOTS])
{
	new Float:at[3],tr = create_tr2(),found = -1
	for(new s = 0;s < g_Spots[t] && found < 0;s++)
	{
		if(taken[s])
			continue
		at[0] = g_Spot[t][s][0]
		at[1] = g_Spot[t][s][1]
		at[2] = g_Spot[t][s][2] + 37.0
		engfunc(EngFunc_TraceHull,at,at,DONT_IGNORE_MONSTERS,HULL_HUMAN,id,tr)
		if(!get_tr2(tr,TR_StartSolid) && !get_tr2(tr,TR_AllSolid) && get_tr2(tr,TR_InOpen))
			found = s
	}
	free_tr2(tr)
	return found
}

// ARP_H9Beam takes hold of him for that many seconds; 0: he is let go
beam_hold(id,seconds)
{
	if(callfunc_begin("H9Beam_Hold","ARP_H9Beam.amxx") != 1)
		return
	callfunc_push_int(id)
	callfunc_push_int(seconds)
	callfunc_end()
}

// The light where he was, and where he is: ARP_H9Beam's, or without it the game's own teleport flash
arrived(id,const Float:from[3],const Float:to[3])
{
	if(callfunc_begin("H9Beam_Moved","ARP_H9Beam.amxx") == 1)
	{
		callfunc_push_int(id)
		callfunc_push_float(from[0])
		callfunc_push_float(from[1])
		callfunc_push_float(from[2])
		if(callfunc_end())
			return
	}
	for(new k = 0;k < 2;k++)
	{
		engfunc(EngFunc_MessageBegin,MSG_PVS,SVC_TEMPENTITY,k ? to : from,0)
		write_byte(TE_TELEPORT)
		engfunc(EngFunc_WriteCoord,k ? to[0] : from[0])
		engfunc(EngFunc_WriteCoord,k ? to[1] : from[1])
		engfunc(EngFunc_WriteCoord,k ? to[2] : from[2])
		message_end()
	}
	if(g_MsgFade)
	{
		message_begin(MSG_ONE_UNRELIABLE,g_MsgFade,{0,0,0},id)
		write_short(1<<12)
		write_short(1<<10)
		write_short(0)
		write_byte(170)
		write_byte(110)
		write_byte(255)
		write_byte(180)
		message_end()
	}
}

say(id,const text[])
{
	new Float:now = get_gametime()
	if(now - g_Said[id] < TR_SAY)
		return
	g_Said[id] = now
	h9vgui_center(id,"tp.say",255,200,120,3.0,"%s",text)
}

// ---------------------------------------------------------------------------------------------------------------------- the console of the server

public CmdStatus()
{
	server_print("arp_h9_transporter %d: %d transporters",get_pcvar_num(p_On),g_Num)
	for(new t = 0;t < g_Num;t++)
	{
		server_print("  [%s] to %s: console ^"%s^" (%d found), %s, %d places to arrive, hold %d s, %s",g_Name[t],g_Title[t],g_ConsoleName[t],g_Consoles[t],
			g_HasPad[t] ? "a pad" : "no pad (only who presses it)",g_Spots[t],g_Hold[t],g_Consoles[t] ? (g_GoAt[t] > 0.0 ? "taking riders" : "ready") : "LEFT OUT")
	}
	return PLUGIN_HANDLED
}
