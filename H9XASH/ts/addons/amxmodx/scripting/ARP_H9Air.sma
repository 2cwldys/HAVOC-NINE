#include <amxmodx>
#include <amxmisc>
#include <fakemeta>
#include <hamsandwich>

// H9: ARP_H9Air -- rooms with air and airlocks that cycle, on any map (docs\ARP_AIR.txt; arp_h9_air 1; the plugin's own default is 0).
//
// A map that has configs\arp\maps\<map>\air.ini has them. On a vacuum map (ARP_Uniforms, include\ApolloRP_H9Vacuum.inc) a player in such a room breathes without a suit
// and uses none of its air: this plugin answers ARP_Uniforms' forward ARP_H9_VacuumAir. On any other map the airlocks still cycle, for the look of it.
//
// AN AIRLOCK is a box between an outer door (to the vacuum) and an inner door (to the air), each of one or more func_door leaves. It never has both open. Walk into a door
// or press E on it: the lock shuts the other door (once nobody stands in its way), pumps the air out or in for arp_h9_air_cycle seconds with a hiss, its lights amber, and
// opens the door asked for. The lock's box has air while it was last filled and its outer door is shut. Its lights (env_sprite) are green by a door that opens at once,
// red by one that waits for a cycle, amber while it works.
//
// air.ini (the map's build writes it, or a mapper by hand; ; # and // start a note):
//   [room]                         a part of the map that always has air (as many sections as there are rooms)
//   box = x0 y0 z0 x1 y1 z1        up to 8 boxes a section, the corners in any order
//   [lock <name>]                  an airlock
//   box = x0 y0 z0 x1 y1 z1        its inside, from door to door
//   outer = <name>                 the leaves of its outer door: func_door entities whose netname or targetname this is
//   inner = <name>                 and of its inner door
//   outer_lights = <name>          optional: env_sprite entities by that door, by netname or targetname
//   inner_lights = <name>
//   cycle = 4                      optional: seconds to pump it, in place of arp_h9_air_cycle
// The doors want spawnflags 32 (toggle) and wait -1. Named by netname, they open when walked into with no plugin running, as plain doors; by targetname they stay shut then.
//
// arp_h9_air_status, the server's console: the rooms, the locks and their state.

#define AIR_ROOMS   64
#define AIR_LOCKS   16
#define AIR_LEAVES  8                 // leaves of one door, lights by one door
#define AIR_TICK    0.2
#define AIR_TASK    48810
#define AIR_CLEAR   8.0               // a player this near the doorway stands in its way
#define AIR_WAIT    12.0              // the longest a door is given to shut or open before the lock gives up on it
#define AIR_SAY     2.0               // seconds between two notices to one player

#define OUTER 0
#define INNER 1

enum { ST_IDLE, ST_SHUTTING, ST_PUMPING, ST_OPENING }

new const SND_ASK[] = "buttons/button3.wav"
new const SND_PUMP[] = "ambience/steamburst1.wav"
new const SND_DONE[] = "buttons/bell1.wav"

new const Float:GREEN[3] = {40.0,255.0,90.0}
new const Float:AMBER[3] = {255.0,170.0,30.0}
new const Float:RED[3] = {255.0,40.0,30.0}

new p_On
new p_Cycle

new Float:g_Room[AIR_ROOMS][6]
new g_Rooms

new g_Name[AIR_LOCKS][32]
new Float:g_Box[AIR_LOCKS][6]
new g_DoorName[AIR_LOCKS][2][32]
new g_LightName[AIR_LOCKS][2][32]
new Float:g_Cycle[AIR_LOCKS]
new g_Locks

new g_Leaf[AIR_LOCKS][2][AIR_LEAVES]       // the func_door entities of each door
new g_Leaves[AIR_LOCKS][2]
new Float:g_Way[AIR_LOCKS][2][6]           // each door's doorway: the box of its leaves when shut
new g_Light[AIR_LOCKS][2][AIR_LEAVES]
new g_Lights[AIR_LOCKS][2]

new g_Open[AIR_LOCKS]                      // OUTER, INNER or -1
new bool:g_Full[AIR_LOCKS]                 // it has air
new g_Want[AIR_LOCKS]                      // the door asked for, or -1
new g_Step[AIR_LOCKS]
new Float:g_Till[AIR_LOCKS]

new Float:g_Said[MAX_PLAYERS + 1]

public plugin_precache()
{
	precache_sound(SND_ASK)
	precache_sound(SND_PUMP)
	precache_sound(SND_DONE)
}

public plugin_init()
{
	register_plugin("ARP - H9 Air","1.0","HAVOC 9")

	p_On = register_cvar("arp_h9_air","0")
	p_Cycle = register_cvar("arp_h9_air_cycle","4")

	register_srvcmd("arp_h9_air_status","CmdStatus")
	RegisterHam(Ham_Use,"func_door","DoorUse")
	RegisterHam(Ham_Touch,"func_door","DoorTouch")
}

public plugin_cfg()
{
	read_ini()
	if(g_Locks)
		set_task(AIR_TICK,"Tick",AIR_TASK,_,_,"b")
}

// ---------------------------------------------------------------------------------------------------------------------- air.ini

read_ini()
{
	new path[192],map[64]
	get_configsdir(path,charsmax(path))
	get_mapname(map,charsmax(map))
	format(path,charsmax(path),"%s/arp/maps/%s/air.ini",path,map)
	if(!file_exists(path))
		return

	new fp = fopen(path,"r")
	if(!fp)
		return

	new line[256],key[32],value[200],lock = -1,bool:room = false,n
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
			if(close < 0)
			{
				log_amx("[ARP] air.ini of %s, line %d: no ] in ^"%s^"",map,n,line)
				lock = -1
				room = false
				continue
			}
			line[close] = 0
			new head[16],name[48]
			parse(line[1],head,charsmax(head),name,charsmax(name))
			lock = -1
			room = false
			if(equali(head,"room"))
				room = true
			else if(equali(head,"lock") && name[0])
			{
				if(g_Locks >= AIR_LOCKS)
					log_amx("[ARP] air.ini of %s: more than %d locks, [lock %s] left out",map,AIR_LOCKS,name)
				else
				{
					lock = g_Locks++
					copy(g_Name[lock],charsmax(g_Name[]),name)
					g_Cycle[lock] = 0.0
				}
			}
			else
				log_amx("[ARP] air.ini of %s, line %d: [%s] is neither [room] nor [lock <name>]",map,n,line[1])
			continue
		}

		strtok(line,key,charsmax(key),value,charsmax(value),'=')
		trim(key)
		trim(value)

		if(equali(key,"box"))
		{
			new Float:b[6]
			if(!box_of(value,b))
			{
				log_amx("[ARP] air.ini of %s, line %d: ^"%s^" is no box (x0 y0 z0 x1 y1 z1)",map,n,value)
				continue
			}
			if(room)
			{
				if(g_Rooms < AIR_ROOMS)
					g_Room[g_Rooms++] = b
				else
					log_amx("[ARP] air.ini of %s: more than %d room boxes",map,AIR_ROOMS)
			}
			else if(lock >= 0)
				g_Box[lock] = b
			continue
		}
		if(lock < 0)
		{
			log_amx("[ARP] air.ini of %s, line %d: ^"%s^" outside a [lock]",map,n,key)
			continue
		}
		if(equali(key,"outer"))
			copy(g_DoorName[lock][OUTER],charsmax(g_DoorName[][]),value)
		else if(equali(key,"inner"))
			copy(g_DoorName[lock][INNER],charsmax(g_DoorName[][]),value)
		else if(equali(key,"outer_lights"))
			copy(g_LightName[lock][OUTER],charsmax(g_LightName[][]),value)
		else if(equali(key,"inner_lights"))
			copy(g_LightName[lock][INNER],charsmax(g_LightName[][]),value)
		else if(equali(key,"cycle"))
			g_Cycle[lock] = floatmax(str_to_float(value),0.0)
		else
			log_amx("[ARP] air.ini of %s, line %d: no such key ^"%s^"",map,n,key)
	}
	fclose(fp)

	// a lock without both doors found is no lock: it is left out, and said
	for(new l = 0;l < g_Locks;l++)
	{
		for(new side = OUTER;side <= INNER;side++)
		{
			g_Leaves[l][side] = find_named("func_door",g_DoorName[l][side],g_Leaf[l][side])
			g_Lights[l][side] = g_LightName[l][side][0] ? find_named("env_sprite",g_LightName[l][side],g_Light[l][side]) : 0
			way_of(l,side)
		}
		if(!g_Leaves[l][OUTER] || !g_Leaves[l][INNER])
		{
			log_amx("[ARP] air.ini of %s: [lock %s] has no func_door ^"%s^" or ^"%s^": it is left out",map,g_Name[l],g_DoorName[l][OUTER],g_DoorName[l][INNER])
			g_Leaves[l][OUTER] = 0
			g_Leaves[l][INNER] = 0
		}
		g_Open[l] = -1
		g_Want[l] = -1
		g_Full[l] = true
		g_Step[l] = ST_IDLE
		lights(l)
	}
	log_amx("[ARP] air: %d room boxes and %d airlocks on %s",g_Rooms,g_Locks,map)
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
find_named(const classname[],const name[],out[AIR_LEAVES])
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
		if(count < AIR_LEAVES)
			out[count++] = ent
	}
	return count
}

// the doorway: the box of the leaves as they stand at the start, shut
way_of(l,side)
{
	new Float:lo[3],Float:hi[3]
	for(new k = 0;k < 3;k++)
	{
		g_Way[l][side][k] = 99999.0
		g_Way[l][side][k + 3] = -99999.0
	}
	for(new i = 0;i < g_Leaves[l][side];i++)
	{
		pev(g_Leaf[l][side][i],pev_absmin,lo)
		pev(g_Leaf[l][side][i],pev_absmax,hi)
		for(new k = 0;k < 3;k++)
		{
			g_Way[l][side][k] = floatmin(g_Way[l][side][k],lo[k])
			g_Way[l][side][k + 3] = floatmax(g_Way[l][side][k + 3],hi[k])
		}
	}
}

// ---------------------------------------------------------------------------------------------------------------------- the air

bool:inside(const Float:b[6],const Float:at[3],Float:grow = 0.0)
	return at[0] >= b[0] - grow && at[0] <= b[3] + grow && at[1] >= b[1] - grow && at[1] <= b[4] + grow && at[2] >= b[2] - grow && at[2] <= b[5] + grow

// ARP_Uniforms asks each second, on a vacuum map: PLUGIN_HANDLED where he breathes
public ARP_H9_VacuumAir(id)
{
	if(!get_pcvar_num(p_On) || !is_user_alive(id))
		return PLUGIN_CONTINUE

	new Float:at[3]
	pev(id,pev_origin,at)
	for(new i = 0;i < g_Rooms;i++)
		if(inside(g_Room[i],at))
			return PLUGIN_HANDLED
	for(new l = 0;l < g_Locks;l++)
		if(g_Leaves[l][OUTER] && g_Full[l] && g_Open[l] != OUTER && inside(g_Box[l],at))
			return PLUGIN_HANDLED

	return PLUGIN_CONTINUE
}

// ---------------------------------------------------------------------------------------------------------------------- the doors

lock_of(ent,&side)
{
	for(new l = 0;l < g_Locks;l++)
		for(side = OUTER;side <= INNER;side++)
			for(new i = 0;i < g_Leaves[l][side];i++)
				if(g_Leaf[l][side][i] == ent)
					return l
	return -1
}

// E on a leaf: the lock is asked for that door. A use by anything else (the plugin's own, a button of the map) goes through.
public DoorUse(ent,caller,activator,type,Float:value)
{
	new side,l = lock_of(ent,side)
	if(l < 0)
		return HAM_IGNORED
	if(caller < 1 || caller > MAX_PLAYERS)
		return HAM_IGNORED
	if(get_pcvar_num(p_On) && is_user_alive(caller))
		ask(l,side,caller)
	return HAM_SUPERCEDE
}

// walking into a leaf asks for it as well; a lock's door is never opened by a touch while the plugin runs
public DoorTouch(ent,other)
{
	new side,l = lock_of(ent,side)
	if(l < 0)
		return HAM_IGNORED
	if(get_pcvar_num(p_On) && other >= 1 && other <= MAX_PLAYERS && is_user_alive(other))
		ask(l,side,other)
	return get_pcvar_num(p_On) ? HAM_SUPERCEDE : HAM_IGNORED
}

ask(l,side,id)
{
	if(g_Open[l] == side && g_Step[l] == ST_IDLE)
		return
	if(g_Want[l] == side)
	{
		say(id,g_Step[l] == ST_PUMPING ? "Airlock: cycling. The door opens in a moment." : "Airlock: the other door is shutting. Stand clear of it.")
		return
	}
	if(g_Step[l] != ST_IDLE)
	{
		say(id,"Airlock: it is cycling for the other door. Wait, then ask again.")
		return
	}
	g_Want[l] = side
	emit_sound(g_Leaf[l][side][0],CHAN_ITEM,SND_ASK,0.6,ATTN_NORM,0,PITCH_NORM)
	say(id,side == OUTER ? "Airlock: cycling to the vacuum. Seal your suit." : "Airlock: cycling to the air.")
	step(l)
}

say(id,const text[])
{
	new Float:now = get_gametime()
	if(now < g_Said[id])
		return
	g_Said[id] = now + AIR_SAY
	client_print(id,print_center,text)
}

// a leaf shut: back at its first place (a shut door's origin is 0); moving: it has speed
bool:leaf_shut(ent)
{
	new Float:v[3]
	pev(ent,pev_origin,v)
	return vector_length(v) < 0.5
}

bool:leaf_still(ent)
{
	new Float:v[3]
	pev(ent,pev_velocity,v)
	return vector_length(v) < 0.5
}

bool:door_shut(l,side)
{
	for(new i = 0;i < g_Leaves[l][side];i++)
		if(!leaf_shut(g_Leaf[l][side][i]) || !leaf_still(g_Leaf[l][side][i]))
			return false
	return true
}

bool:door_open(l,side)
{
	for(new i = 0;i < g_Leaves[l][side];i++)
		if(leaf_shut(g_Leaf[l][side][i]) || !leaf_still(g_Leaf[l][side][i]))
			return false
	return true
}

// each leaf toggled, as the map's own buttons would: flag 32 makes a use shut an open one
door_use(l,side)
{
	for(new i = 0;i < g_Leaves[l][side];i++)
		ExecuteHam(Ham_Use,g_Leaf[l][side][i],0,0,2,1.0)
}

// a player in the doorway, or this near it
bool:way_taken(l,side)
{
	new Float:at[3],Float:lo[3],Float:hi[3],Float:b[6]
	for(new id = 1;id <= MAX_PLAYERS;id++)
	{
		if(!is_user_alive(id))
			continue
		pev(id,pev_absmin,lo)
		pev(id,pev_absmax,hi)
		for(new k = 0;k < 3;k++)
		{
			at[k] = (lo[k] + hi[k]) / 2.0
			b[k] = g_Way[l][side][k] - (hi[k] - lo[k]) / 2.0
			b[k + 3] = g_Way[l][side][k + 3] + (hi[k] - lo[k]) / 2.0
		}
		if(inside(b,at,AIR_CLEAR))
			return true
	}
	return false
}

// what the lock does next, toward the door wanted
step(l)
{
	new want = g_Want[l],Float:now = get_gametime()
	if(want < 0)
		return

	switch(g_Step[l])
	{
		case ST_IDLE:
		{
			new other = 1 - want
			if(g_Open[l] == other || !door_shut(l,other))
			{
				if(way_taken(l,other))
					return
				if(g_Open[l] == other)
					door_use(l,other)
				g_Open[l] = -1
				g_Step[l] = ST_SHUTTING
				g_Till[l] = now + AIR_WAIT
			}
			else
				pump_or_open(l)
		}
		case ST_SHUTTING:
		{
			if(door_shut(l,1 - want) || now > g_Till[l])
				pump_or_open(l)
		}
		case ST_PUMPING:
		{
			if(now >= g_Till[l])
			{
				g_Full[l] = (want == INNER)
				open_wanted(l)
			}
		}
		case ST_OPENING:
		{
			if(door_open(l,want) || now > g_Till[l])
			{
				g_Open[l] = want
				g_Want[l] = -1
				g_Step[l] = ST_IDLE
				emit_sound(g_Leaf[l][want][0],CHAN_ITEM,SND_DONE,0.5,ATTN_NORM,0,PITCH_NORM)
			}
		}
	}
	lights(l)
}

pump_or_open(l)
{
	new want = g_Want[l]
	if(g_Full[l] == (want == INNER))
	{
		open_wanted(l)
		return
	}
	g_Step[l] = ST_PUMPING
	new Float:cycle = g_Cycle[l] > 0.0 ? g_Cycle[l] : floatmax(get_pcvar_float(p_Cycle),0.5)
	g_Till[l] = get_gametime() + cycle
	emit_sound(g_Leaf[l][want][0],CHAN_STATIC,SND_PUMP,0.8,ATTN_NORM,0,PITCH_NORM)
}

open_wanted(l)
{
	door_use(l,g_Want[l])
	g_Step[l] = ST_OPENING
	g_Till[l] = get_gametime() + AIR_WAIT
}

lights(l)
{
	for(new side = OUTER;side <= INNER;side++)
	{
		new Float:c[3]
		if(g_Step[l] != ST_IDLE)
			c = AMBER
		else if(g_Open[l] == side || g_Full[l] == (side == INNER))
			c = GREEN
		else
			c = RED
		for(new i = 0;i < g_Lights[l][side];i++)
			set_pev(g_Light[l][side][i],pev_rendercolor,c)
	}
}

public Tick()
{
	if(!get_pcvar_num(p_On))
		return
	for(new l = 0;l < g_Locks;l++)
		if(g_Leaves[l][OUTER] && g_Want[l] >= 0)
			step(l)
}

// ---------------------------------------------------------------------------------------------------------------------- the console

public CmdStatus()
{
	new map[64]
	get_mapname(map,charsmax(map))
	server_print("air: arp_h9_air %d on %s, %d room boxes, %d airlocks (arp_h9_air_cycle %.1f)",get_pcvar_num(p_On),map,g_Rooms,g_Locks,get_pcvar_float(p_Cycle))
	for(new i = 0;i < g_Rooms;i++)
		server_print("  room %.0f %.0f %.0f  %.0f %.0f %.0f",g_Room[i][0],g_Room[i][1],g_Room[i][2],g_Room[i][3],g_Room[i][4],g_Room[i][5])
	new const steps[][] = {"idle","shutting","pumping","opening"}
	for(new l = 0;l < g_Locks;l++)
		server_print("  lock %s: outer ^"%s^" %d leaves, inner ^"%s^" %d leaves, %d+%d lights; %s, %s, open: %s, %s, wants %s",g_Name[l],g_DoorName[l][OUTER],g_Leaves[l][OUTER],g_DoorName[l][INNER],
			g_Leaves[l][INNER],g_Lights[l][OUTER],g_Lights[l][INNER],g_Leaves[l][OUTER] ? "in use" : "LEFT OUT",steps[g_Step[l]],g_Open[l] == OUTER ? "outer" : g_Open[l] == INNER ? "inner" : "none",
			g_Full[l] ? "has air" : "empty",g_Want[l] == OUTER ? "outer" : g_Want[l] == INNER ? "inner" : "nothing")
	return PLUGIN_HANDLED
}
