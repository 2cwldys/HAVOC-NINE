#include <amxmodx>
#include <amxmisc>
#include <fakemeta>
#include <ApolloRP>
#include <ApolloRP_NPCs>
#include <ApolloRP_H9Cfg>
#define ARPVGUI_PAGED
#include <ApolloRP_VGui>

// H9: ARP_H9Gate -- the gate of a city into the adventure matches (docs\ARP_GATE.txt; arp_h9_gate).
//
// A map that has a configs\arp\maps\<map>\gates.ini has a gate: a place with no body, marked by a purple light and ring. Press E at it: a list of every adventure map the game has (every
// adv_ map in maps\), and the one picked is confirmed with "Go". The player then stands still for arp_h9_gate_wait seconds in the transporter's light (ARP_H9Beam), and his game goes
// to that adventure map as his own game, with his character (the user message H9Go: "adv <map> <slot>"; reTS cl_dll\h9_travel.cpp, the engine's h9_adv_start, the menu's
// menu_h9adv_start). A server names a map of the player's own game and never an address; the game of a player who has cl_h9_gatetravel 0 stays where it is.
//
// It is the way into an adventure match from a city, as a ship is, without the ship. The adventure maps go on from one to the next as they always did.
//
// gates.ini, one gate for each map:
//   [gate]      name = Adventure Gate    origin = x y z    angle = degrees
//   [arrive]    origin = x y z           angle = degrees   where those come out who return from an adventure (the way back is a later part)

#define GATE_MAPS 64
#define GATE_TASK 48200
#define GLOW_TASK 48199
#define GLOW_EVERY 0.5
#define GLOW_RING 2.0                    // seconds between two rings
#define GLOW_NEAR 1500.0                 // who is sent the light
#define GATE_REACH 150.0                 // how far from the gate he may be to confirm and to wait
#define STILL 24.0                       // how far he may move while he waits

new p_On
new p_Wait

new bool:g_Has                           // this map has a gate
new Float:g_At[3]
new Float:g_Angle
new Float:g_ArriveAt[3]
new Float:g_ArriveAngle
new bool:g_Arrive
new g_Ent
new g_Name[33] = "Adventure Gate"

new g_MapNum
new g_Map[GATE_MAPS][40]
new g_Title[GATE_MAPS][40]

new g_Pick[MAX_PLAYERS + 1]              // the map he picked, an index of g_Map, -1 none
new bool:g_Go[MAX_PLAYERS + 1]           // he waits to go
new Float:g_GoTill[MAX_PLAYERS + 1]
new Float:g_GoFrom[MAX_PLAYERS + 1][3]
new g_GoLeft[MAX_PLAYERS + 1]

new g_Sprite
new g_MsgGo
new Float:g_RingAt
new const g_MenuName[] = "ARP_H9Gate_Menu"

public plugin_precache()
{
	arpvgui_precache()
	gates_load()
	g_Sprite = precache_model("sprites/white.spr")
}

public plugin_init()
{
	register_plugin("ARP - H9 Gate","1.0","HAVOC 9")
	arpvgui_init("arpgate")

	p_On = register_cvar("arp_h9_gate","0")
	p_Wait = register_cvar("arp_h9_gate_wait","10")

	register_menucmd(register_menuid(g_MenuName),1023,"GateKey")
	g_MsgGo = engfunc(EngFunc_RegUserMsg,"H9Go",-1)

	if(!g_Has || !h9_cfg_num("arp_h9_gate",0))
		return

	maps_scan()
	g_Ent = ARP_RegisterNpc(g_Name,g_At,g_Angle,"","_Gate",1)
	set_task(GLOW_EVERY,"Glow",GLOW_TASK,_,_,"b")
}

public client_disconnected(id)
{
	g_Go[id] = false
	g_Pick[id] = -1
	remove_task(GATE_TASK + id)
}

public client_putinserver(id)
{
	g_Go[id] = false
	g_Pick[id] = -1
}

// ---------------------------------------------------------------------------------------------------------------------- the file

// The next line "key = value" or "[section]": 1 a section (its name in key), 2 a key, 0 the end
ini_next(file,key[],klen,value[],vlen)
{
	static line[512]
	while(!feof(file))
	{
		line[0] = 0
		fgets(file,line,charsmax(line))
		trim(line)
		if(!line[0] || line[0] == ';' || line[0] == '#' || (line[0] == '/' && line[1] == '/'))
			continue

		if(line[0] == '[')
		{
			new end = contain(line,"]")
			if(end > 1)
				line[end] = 0
			copy(key,klen,line[1])
			trim(key)
			return 1
		}

		new pos = contain(line,"=")
		if(pos < 1)
			continue
		copy(value,vlen,line[pos + 1])
		trim(value)
		line[pos] = 0
		copy(key,klen,line)
		trim(key)
		return 2
	}

	return 0
}

ini_vector(const value[],Float:out[3])
{
	new part[3][16]
	parse(value,part[0],15,part[1],15,part[2],15)
	for(new i;i < 3;i++)
		out[i] = str_to_float(part[i])
}

gates_load()
{
	new file = ARP_FileOpen("gates.ini","r")
	if(!file)
		return

	new key[64],value[128],what,section
	while((what = ini_next(file,key,charsmax(key),value,charsmax(value))))
	{
		if(what == 1)
		{
			section = equali(key,"gate") ? 1 : equali(key,"arrive") ? 2 : 0
			continue
		}

		if(section == 1)
		{
			if(equali(key,"origin"))
			{
				ini_vector(value,g_At)
				g_Has = true
			}
			else if(equali(key,"angle"))
				g_Angle = str_to_float(value)
			else if(equali(key,"name") && value[0])
				copy(g_Name,charsmax(g_Name),value)
		}
		else if(section == 2)
		{
			if(equali(key,"origin"))
			{
				ini_vector(value,g_ArriveAt)
				g_Arrive = true
			}
			else if(equali(key,"angle"))
				g_ArriveAngle = str_to_float(value)
		}
	}
	fclose(file)
}

// ---------------------------------------------------------------------------------------------------------------------- the maps

// Every adv_ map the game has, in order, with a title made of its name
maps_scan()
{
	new name[64],dir = open_dir("maps",name,charsmax(name))
	if(!dir)
		return

	do
	{
		new len = strlen(name)
		if(len < 9 || !equali(name,"adv_",4) || !equali(name[len - 4],".bsp"))
			continue
		name[len - 4] = 0
		if(g_MapNum >= GATE_MAPS || strlen(name) > 39)
			continue

		new at = g_MapNum
		while(at > 0 && strcmp(g_Map[at - 1],name) > 0)
		{
			copy(g_Map[at],39,g_Map[at - 1])
			at--
		}
		copy(g_Map[at],39,name)
		g_MapNum++
	}
	while(next_file(dir,name,charsmax(name)))
	close_dir(dir)

	for(new m;m < g_MapNum;m++)
		map_title(g_Map[m],g_Title[m],39)
}

// "adv_mars_base" -> "Mars Base"
map_title(const map[],out[],len)
{
	copy(out,len,map[4])
	new bool:up = true
	for(new i;out[i];i++)
	{
		if(out[i] == '_')
		{
			out[i] = ' '
			up = true
		}
		else if(up)
		{
			out[i] = toupper(out[i])
			up = false
		}
	}
}

// ---------------------------------------------------------------------------------------------------------------------- the light

public Glow()
{
	if(!get_pcvar_num(p_On))
		return

	new Float:now = get_gametime(),bool:ring = now - g_RingAt >= GLOW_RING
	if(ring)
		g_RingAt = now

	new seen
	for(new id = 1;id <= MAX_PLAYERS;id++)
		if(is_user_connected(id) && !is_user_bot(id) && is_user_alive(id) && entity_near(id))
			seen = id
	if(!seen)
		return

	engfunc(EngFunc_MessageBegin,MSG_PVS,SVC_TEMPENTITY,g_At,0)
	write_byte(TE_DLIGHT)
	engfunc(EngFunc_WriteCoord,g_At[0])
	engfunc(EngFunc_WriteCoord,g_At[1])
	engfunc(EngFunc_WriteCoord,g_At[2])
	write_byte(22)
	write_byte(170)
	write_byte(60)
	write_byte(255)
	write_byte(7)
	write_byte(3)
	message_end()

	if(!ring)
		return

	engfunc(EngFunc_MessageBegin,MSG_PVS,SVC_TEMPENTITY,g_At,0)
	write_byte(TE_BEAMCYLINDER)
	engfunc(EngFunc_WriteCoord,g_At[0])
	engfunc(EngFunc_WriteCoord,g_At[1])
	engfunc(EngFunc_WriteCoord,g_At[2] - 30.0)
	engfunc(EngFunc_WriteCoord,g_At[0])
	engfunc(EngFunc_WriteCoord,g_At[1])
	engfunc(EngFunc_WriteCoord,g_At[2] + 70.0)
	write_short(g_Sprite)
	write_byte(0)
	write_byte(0)
	write_byte(20)
	write_byte(8)
	write_byte(0)
	write_byte(170)
	write_byte(60)
	write_byte(255)
	write_byte(160)
	write_byte(0)
	message_end()
}

bool:entity_near(id)
{
	new Float:at[3]
	pev(id,pev_origin,at)
	return get_distance_f(at,g_At) <= GLOW_NEAR
}

// ---------------------------------------------------------------------------------------------------------------------- the panel

say(id,const fmt[],any:...)
{
	static text[192]
	new len = copy(text,charsmax(text),"[ARP] ")
	vformat(text[len],charsmax(text) - len,fmt,3)
	for(new i;text[i];i++)
		if(text[i] == '%')
			text[i] = '?'
	client_print(id,print_chat,"%s",text)
}

bool:near(id)
{
	new Float:at[3]
	pev(id,pev_origin,at)
	return get_distance_f(at,g_At) <= GATE_REACH
}

// E at the gate
public _Gate(id,ent)
{
	#pragma unused ent

	if(!get_pcvar_num(p_On) || !is_user_alive(id) || is_user_bot(id))
		return PLUGIN_HANDLED

	if(g_Go[id])
	{
		say(id,"You are on your way. Move to stay.")
		return PLUGIN_HANDLED
	}
	if(!g_MapNum)
	{
		say(id,"This game has no adventure map to go to.")
		return PLUGIN_HANDLED
	}

	new menu = menu_create("Adventure gate","MapMenu")
	for(new m;m < g_MapNum;m++)
	{
		new info[4]
		num_to_str(m,info,3)
		menu_additem(menu,g_Title[m],info)
	}
	arpvgui_menu_display(id,menu,"arpgate.maps","Adventure gate","MapMenu")

	return PLUGIN_HANDLED
}

public MapMenu(id,menu,item)
{
	if(item == MENU_EXIT || !is_user_alive(id))
	{
		menu_destroy(menu)
		return PLUGIN_HANDLED
	}

	new access,info[4],text[3],callback
	menu_item_getinfo(menu,item,access,info,3,text,2,callback)
	menu_destroy(menu)

	new m = str_to_num(info)
	if(m < 0 || m >= g_MapNum)
		return PLUGIN_HANDLED

	g_Pick[id] = m
	confirm(id)

	return PLUGIN_HANDLED
}

confirm(id)
{
	static text[256]
	new m = g_Pick[id]
	if(m < 0 || m >= g_MapNum)
		return

	formatex(text,charsmax(text),"\y%s^n^n\w%s^n^n\y1. \wGo through the gate (%d seconds, stand still)^n\y0. \wClose",g_Name,g_Title[m],max(1,get_pcvar_num(p_Wait)))
	arpvgui_show_menu(id,MENU_KEY_1|MENU_KEY_0,text,-1,g_MenuName,"arpgate.go",g_Name)
}

public GateKey(id,key)
{
	if(key != 0 || !get_pcvar_num(p_On) || !is_user_alive(id) || g_Go[id])
		return PLUGIN_HANDLED

	new m = g_Pick[id]
	if(m < 0 || m >= g_MapNum)
		return PLUGIN_HANDLED
	if(!near(id))
	{
		say(id,"You are too far from the gate.")
		return PLUGIN_HANDLED
	}

	new wait = max(1,get_pcvar_num(p_Wait))
	g_Go[id] = true
	g_GoTill[id] = get_gametime() + float(wait)
	g_GoLeft[id] = wait
	pev(id,pev_origin,g_GoFrom[id])
	beam_fx(id,wait)
	wait_say(id,wait,wait)
	set_task(0.2,"GoTick",GATE_TASK + id,_,_,"b")

	return PLUGIN_HANDLED
}

// ---------------------------------------------------------------------------------------------------------------------- the way out

// The transporter takes hold of him for that many seconds (ARP_H9Beam). 0: he is let go
beam_fx(id,seconds)
{
	if(is_plugin_loaded("ARP_H9Beam.amxx",true) < 0 || callfunc_begin("H9Beam_Hold","ARP_H9Beam.amxx") != 1)
		return
	callfunc_push_int(id)
	callfunc_push_int(seconds)
	callfunc_end()
}

beam_flash(id)
{
	if(is_plugin_loaded("ARP_H9Beam.amxx",true) < 0 || callfunc_begin("H9Beam_Flash","ARP_H9Beam.amxx") != 1)
		return
	callfunc_push_int(id)
	callfunc_end()
}

// The slot of the character in play, 0 for none or when the game keeps no central characters
central_slot(id)
{
	if(is_plugin_loaded("ARP_H9Central.amxx",true) < 0 || callfunc_begin("H9Central_Slot","ARP_H9Central.amxx") != 1)
		return 0
	callfunc_push_int(id)
	return callfunc_end()
}

wait_say(id,left,wait)
{
	new text[96]
	formatex(text,charsmax(text),"Through the gate in %d^nMove to stay",left)
	h9vgui_notice_bar(id,"gate.beam",text,left * 1000 / max(1,wait),1.6,200,160,255,-1.0,0.3)
}

go_off(id,const why[],r,g,b)
{
	g_Go[id] = false
	remove_task(GATE_TASK + id)
	beam_fx(id,0)
	if(is_user_connected(id))
		h9vgui_notice_bar(id,"gate.beam",why,0,2.0,r,g,b,-1.0,0.3)
}

public GoTick(task)
{
	new id = task - GATE_TASK
	if(id < 1 || id > MAX_PLAYERS || !g_Go[id])
	{
		remove_task(task)
		return
	}
	if(!is_user_alive(id))
	{
		go_off(id,"The gate has lost you",255,200,120)
		return
	}

	new Float:at[3],Float:now = get_gametime()
	pev(id,pev_origin,at)
	if(get_distance_f(at,g_GoFrom[id]) > STILL)
	{
		go_off(id,"You stay here",150,220,150)
		return
	}
	if(now < g_GoTill[id])
	{
		new left = floatround(g_GoTill[id] - now,floatround_ceil)
		if(left != g_GoLeft[id])
		{
			g_GoLeft[id] = left
			wait_say(id,left,max(1,get_pcvar_num(p_Wait)))
		}
		return
	}

	go(id)
}

// His game goes to the adventure map, with the character he plays
go(id)
{
	new m = g_Pick[id]
	g_Go[id] = false
	remove_task(GATE_TASK + id)
	if(m < 0 || m >= g_MapNum || !is_user_connected(id))
		return

	new to[64]
	new slot = central_slot(id)
	if(slot > 0)
		formatex(to,charsmax(to),"adv %s %d",g_Map[m],slot)
	else
		formatex(to,charsmax(to),"adv %s",g_Map[m])

	beam_flash(id)
	client_print(id,print_center,"Through the gate to %s",g_Title[m])
	log_amx("[ARP] gate: %N goes to %s (slot %d)",id,g_Map[m],slot)

	engfunc(EngFunc_MessageBegin,MSG_ONE,g_MsgGo,Float:{0.0,0.0,0.0},id)
	write_string(to)
	write_string(g_Title[m])
	message_end()
}
