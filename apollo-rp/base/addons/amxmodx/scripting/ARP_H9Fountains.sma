#include <amxmodx>
#include <amxmisc>
#include <fakemeta>
#include <ApolloRP>
#include <ApolloRP_H9Cfg>

// H9: ARP_H9Fountains -- drinking fountains on the walls of a map: the use key drinks, for nothing (arp_h9_fountains 1; the thirst is ARP_HungerMod's).
//
// WHERE: configs/arp/maps/<map>/fountains.ini has a place in each line, "<x> <y> <z> <yaw>": on the floor at the wall, and where the front looks. export-map\fountainspots.mjs
// finds them for any map; nobody sets them by hand. A map without the file has none.
//
// A drink takes arp_h9_fountain_drink off the thirst (H9Hunger_Drink), and the player waits arp_h9_fountain_pause seconds until the next.

#define FOUNTAINS 64
#define FOUNTAIN_MODEL "models/h9/fountain.mdl"
#define FOUNTAIN_CLASS "arp_h9_fountain"
#define HALF 14.0
#define DEEP 18.0
#define ORIGIN 24.0         // the model's origin is this far before the wall: the game lights it by the floor there
#define TOP 61.0
#define SPOUT 40.0          // how high over the floor the water is
#define REACH 84.0
#define RUNS 2.0            // seconds the water runs

new const g_Sounds[][] = {"h9/survival/drink1.wav","h9/survival/drink2.wav"}

new p_On
new p_Drink
new p_Pause

new g_Num
new Float:g_At[FOUNTAINS][3]
new g_Yaw[FOUNTAINS]
new g_Ent[FOUNTAINS]
new Float:g_Stop[FOUNTAINS]              // when its water stops, 0.0: it does not run
new Float:g_Next[MAX_PLAYERS + 1]        // when he may drink again
new Float:g_Told[MAX_PLAYERS + 1]        // until then the notice on his screen is left alone
new bool:g_Model
new bool:g_Heard
new bool:g_Shown

public plugin_precache()
{
	if(!h9_cfg_num("arp_h9_fountains",0))
		return

	places_read()
	if(!g_Num)
		return

	g_Model = file_exists(FOUNTAIN_MODEL,true) ? true : false
	if(!g_Model)
	{
		log_amx("[ARP] fountains: %s is not there: no fountains",FOUNTAIN_MODEL)
		return
	}
	precache_model(FOUNTAIN_MODEL)

	new path[96]
	g_Heard = true
	for(new i;i < sizeof g_Sounds;i++)
	{
		formatex(path,charsmax(path),"sound/%s",g_Sounds[i])
		if(!file_exists(path,true))
			g_Heard = false
	}
	for(new i;i < sizeof g_Sounds && g_Heard;i++)
		precache_sound(g_Sounds[i])
}

public plugin_init()
{
	register_plugin("ARP - H9 Fountains","1.0","HAVOC 9")
	p_On = register_cvar("arp_h9_fountains","0")
	p_Drink = register_cvar("arp_h9_fountain_drink","20")
	p_Pause = register_cvar("arp_h9_fountain_pause","3")
	register_srvcmd("arp_h9_fountains_list","CmdList")

	if(!g_Num || !g_Model)
		return

	for(new f;f < g_Num;f++)
		fountain_make(f)
	log_amx("[ARP] fountains: %d",g_Num)
	register_forward(FM_PlayerPreThink,"PreThink")
	set_task(0.5,"Tick",0,"",0,"b")
}

public client_putinserver(id)
	g_Next[id] = g_Told[id] = 0.0

places_read()
{
	new path[200],map[64],line[160],at[3][16],yaw[8]
	get_configsdir(path,charsmax(path))
	get_mapname(map,charsmax(map))
	format(path,charsmax(path),"%s/arp/maps/%s/fountains.ini",path,map)

	new f = fopen(path,"rt")
	if(!f)
		return

	while(fgets(f,line,charsmax(line)))
	{
		trim(line)
		if(!line[0] || line[0] == ';' || parse(line,at[0],15,at[1],15,at[2],15,yaw,7) < 4)
			continue
		if(g_Num >= FOUNTAINS)
		{
			log_amx("[ARP] fountains: %s has more than %d places: the rest is left out",path,FOUNTAINS)
			break
		}
		for(new k;k < 3;k++)
			g_At[g_Num][k] = str_to_float(at[k])
		g_Yaw[g_Num++] = str_to_num(yaw)
	}
	fclose(f)
}

fountain_make(f)
{
	new ent = engfunc(EngFunc_CreateNamedEntity,engfunc(EngFunc_AllocString,"info_target"))
	if(!pev_valid(ent))
		return

	new Float:angles[3],Float:at[3]
	angles[1] = float(g_Yaw[f])
	at[0] = g_At[f][0] + floatcos(angles[1],degrees) * ORIGIN
	at[1] = g_At[f][1] + floatsin(angles[1],degrees) * ORIGIN
	at[2] = g_At[f][2]
	g_Ent[f] = ent
	set_pev(ent,pev_classname,FOUNTAIN_CLASS)
	engfunc(EngFunc_SetModel,ent,FOUNTAIN_MODEL)
	set_pev(ent,pev_angles,angles)
	set_pev(ent,pev_movetype,MOVETYPE_NONE)
	set_pev(ent,pev_takedamage,0.0)
	set_pev(ent,pev_framerate,1.0)
	engfunc(EngFunc_SetOrigin,ent,at)
	fountain_show(f,false)
}

// Its box is the model's, from its back to its front, turned to one of the four sides the tool knows
fountain_show(f,bool:on)
{
	new ent = g_Ent[f],Float:low[3],Float:high[3],Float:x,Float:y
	if(!pev_valid(ent))
		return

	set_pev(ent,pev_effects,on ? 0 : EF_NODRAW)
	set_pev(ent,pev_solid,on ? SOLID_BBOX : SOLID_NOT)

	x = float(floatround(floatcos(float(g_Yaw[f]),degrees)))
	y = float(floatround(floatsin(float(g_Yaw[f]),degrees)))
	low[0] = x != 0.0 ? floatmin(x * -ORIGIN,x * (DEEP - ORIGIN)) : -HALF
	high[0] = x != 0.0 ? floatmax(x * -ORIGIN,x * (DEEP - ORIGIN)) : HALF
	low[1] = y != 0.0 ? floatmin(y * -ORIGIN,y * (DEEP - ORIGIN)) : -HALF
	high[1] = y != 0.0 ? floatmax(y * -ORIGIN,y * (DEEP - ORIGIN)) : HALF
	high[2] = TOP
	engfunc(EngFunc_SetSize,ent,low,high)
}

fountain_run(f,bool:on)
{
	g_Stop[f] = on ? get_gametime() + RUNS : 0.0
	set_pev(g_Ent[f],pev_sequence,on ? 1 : 0)
	set_pev(g_Ent[f],pev_frame,0.0)
	set_pev(g_Ent[f],pev_animtime,get_gametime())
}

// The fountain the player looks at, or -1: in reach, near the middle of his view and not behind a wall
fountain_at(id)
{
	new Float:eye[3],Float:dir[3],Float:to[3],Float:spout[3],Float:len,Float:part
	pev(id,pev_origin,eye)
	pev(id,pev_view_ofs,to)
	for(new k;k < 3;k++)
		eye[k] += to[k]

	for(new f;f < g_Num;f++)
	{
		if(floatabs(g_At[f][0] - eye[0]) > REACH + DEEP || floatabs(g_At[f][1] - eye[1]) > REACH + DEEP || !pev_valid(g_Ent[f]))
			continue

		spout[0] = g_At[f][0] + floatcos(float(g_Yaw[f]),degrees) * DEEP * 0.5
		spout[1] = g_At[f][1] + floatsin(float(g_Yaw[f]),degrees) * DEEP * 0.5
		spout[2] = g_At[f][2] + SPOUT
		for(new k;k < 3;k++)
			to[k] = spout[k] - eye[k]
		len = vector_length(to)
		if(len < 1.0 || len > REACH)
			continue

		pev(id,pev_v_angle,dir)
		angle_vector(dir,ANGLEVECTOR_FORWARD,dir)
		if((to[0] * dir[0] + to[1] * dir[1] + to[2] * dir[2]) / len < 0.8)
			continue

		engfunc(EngFunc_TraceLine,eye,spout,IGNORE_MONSTERS,id,0)
		get_tr2(0,TR_flFraction,part)
		if(part >= 1.0)
			return f
	}

	return -1
}

public PreThink(id)
{
	if(!g_Shown || !(pev(id,pev_button) & IN_USE) || pev(id,pev_oldbuttons) & IN_USE || !is_user_alive(id))
		return FMRES_IGNORED

	new f = fountain_at(id)
	if(f >= 0)
		fountain_use(id,f)
	return FMRES_IGNORED
}

// a plugin that is in the list and runs
bool:runs(const file[])
{
	new plugin = is_plugin_loaded(file,true),t[2],status[16]
	if(plugin < 0)
		return false

	get_plugin(plugin,t,1,t,1,t,1,t,1,status,charsmax(status))
	return equal(status,"running") || equal(status,"debug")
}

fountain_use(id,f)
{
	new Float:now = get_gametime()
	if(now < g_Next[id])
		return

	// what is left of his thirst; -1: he is not thirsty; -2: there is no thirst on this server, and the water is only water
	new left = -2
	if(runs("ARP_HungerMod.amxx") && callfunc_begin("H9Hunger_Drink","ARP_HungerMod.amxx") == 1)
	{
		callfunc_push_int(id)
		callfunc_push_int(get_pcvar_num(p_Drink))
		left = callfunc_end()
	}

	g_Told[id] = now + 2.5
	if(left == -1)
	{
		ARP_ClientPrint(id,"You are not thirsty.")
		return
	}

	g_Next[id] = now + floatmax(0.5,get_pcvar_float(p_Pause))
	fountain_run(f,true)
	if(g_Heard)
		emit_sound(g_Ent[f],CHAN_BODY,g_Sounds[random_num(0,sizeof g_Sounds - 1)],0.7,ATTN_IDLE,0,random_num(95,105))
	if(left)
		ARP_ClientPrint(id,"You drink.")
	else
		ARP_ClientPrint(id,"You drink. You are not thirsty any more.")
}

// The switch, the water that stops, and what a player who looks at a fountain is told
public Tick()
{
	new bool:on = get_pcvar_num(p_On) ? true : false
	if(on != g_Shown)
	{
		g_Shown = on
		for(new f;f < g_Num;f++)
			fountain_show(f,on)
	}
	if(!on)
		return

	new Float:now = get_gametime()
	for(new f;f < g_Num;f++)
		if(g_Stop[f] > 0.0 && now >= g_Stop[f] && pev_valid(g_Ent[f]))
			fountain_run(f,false)

	new players[MAX_PLAYERS],num
	get_players(players,num,"ach")
	for(new i;i < num;i++)
		if(now >= g_Told[players[i]] && fountain_at(players[i]) >= 0)
			ARP_ClientPrint(players[i],"Water fountain^nPress use (default e) to drink")
}

public CmdList()
{
	server_print("[ARP] fountains: %d, %s",g_Num,g_Shown ? "on" : "off")
	for(new f;f < g_Num;f++)
		server_print("  %d: %.0f %.0f %.0f, looks %d",f + 1,g_At[f][0],g_At[f][1],g_At[f][2],g_Yaw[f])
	return PLUGIN_HANDLED
}
