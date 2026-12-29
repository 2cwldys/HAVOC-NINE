#include <amxmodx>
#include <amxmisc>
#include <fakemeta>
#include <ApolloRP>
#include <ApolloRP_NPCs>
#include <ApolloRP_H9Cfg>
#include <ApolloRP_H9Vacuum>
#include <ApolloRP_H9Web>
#define ARPVGUI_PAGED
#include <ApolloRP_VGui>
#include <h9_uinfo> // the one-flag userinfo keys, one by one or packed in _h9f (h9_uinfo_get)

// H9: ARP_H9Gate -- the gate of a city into the adventure matches (docs\ARP_GATE.txt; arp_h9_gate).
//
// A map that has a configs\arp\maps\<map>\gates.ini has a gate: a place with no body, marked by a purple light and ring. Press E at it: a list of every adventure map the game has (every
// adv_ map in maps\), and the one picked is confirmed with "Go". The player then stands still for arp_h9_gate_wait seconds in the transporter's light (ARP_H9Beam), and his game goes
// to that adventure map as his own game, with his character (the user message H9Go: "adv <map> <slot>"; reTS cl_dll\h9_travel.cpp, the engine's h9_adv_start, the menu's
// menu_h9adv_start). A server names a map of the player's own game and never an address; the game of a player who has cl_h9_gatetravel 0 stays where it is.
//
// It is the way into an adventure match from a city, as a ship is, without the ship. The adventure maps go on from one to the next as they always did.
//
// THE WAY BACK. In his own game on an adventure map that he came to by a gate (the menu sets _h9_gate and _h9_gate_from, the server he left), /menu has "Return to the hive". It asks
// havoc9.org for the roleplay servers that are open (ARP_H9Central: H9Central_Servers) and lists them, the one he left first; he picks one and stands still for arp_h9_ships_return
// seconds in the transporter's light, as for "Return to ship" (that one is ARP_H9Ships' and stays in /menu beside it). Then his game goes to that server (the user message H9Go with
// its address, which his game follows only for a server havoc9.org authenticates). He arrives where any character does. Where the gate that sent him out is, he comes out at its
// [arrive] spot in the transporter's light, unless a ship brings him: the server notes who went through the gate (data\arp_h9_gate.txt, three days).
//
// RETURN TO THE HIVE AT A GATE. A gate on any map but the hive (h9_tsrp_hive) has "Return to the hive" in its window as well, for every player. Confirmed, it asks
// havoc9.org for the roleplay servers that are open (H9Central_Servers, as above) and takes the one on the hive map with the most players that has room for him
// and those who go with him (of two as full, the one arp_h9_gate_home names); no hive with room: another open city (h9_tsrp_, not open space, never a test map)
// with room, the busiest. None open, or no answer: the server arp_h9_gate_home names (an IPv4 a.b.c.d:port that havoc9.org authenticates; "" none).
// Neither, and his game reads it (the userinfo key _h9hive): his game looks for itself, in the list havoc9.org gives it (H9Go "hive <n>", n those who go;
// reTS cl_dll\h9_travel.cpp) and says "Looking for an open hive server..." meanwhile. It answers h9_gate_hive <address> <name>, the server it picked in the
// same order (an address the server checks the form of only: each game that is sent to it follows it only when its own list from havoc9.org authenticates
// it), or h9_gate_nohive. An older game, or h9_gate_nohive: in his own game (he runs it) the game changes to the hive map, everybody on it with him, and he
// is told "No hive server is open: loading the hive in your own game"; anywhere else he is told none is open. No answer in HIVE_GIVE seconds: he stays.
// Then it goes as the way back above: arp_h9_ships_return seconds in the light, no mech, his squad, crew and tagged players with him.
//
// JOIN RANDOM. The gate's window starts with "Join random" and "Adventure" (the maps, to pick one). Join random asks havoc9.org for the adventure servers that
// are open now (ARP_H9Central: H9Central_Adventures; dedicated servers first, then games players run on their own PCs, never a test map, with room for
// him and those tagged to him) and sends him to one of them at random. When none is open, or havoc9.org does not answer, his game starts an adventure map
// picked at random, as his own game, as if he had picked it.
//
// HIS SQUAD AND HIS CREW go with him too, whoever of them steps into the light first: the other members of his squad and the owner and crew of a ship he is
// of, when they are within WITH_REACH of him. Who does not want to come moves, as anybody held does.
//
// TAGGED PLAYERS (ARP_H9Tags) go with him: as he steps into the light, every player tagged to him is held in it too (each must stand still as he must), and
// they go where he goes. Into his own game they follow him through havoc9.org's relay: this server tells havoc9.org who they are (ARP_H9Central's
// H9Central_Follow, h9web arpfollow.js) and holds them until it answers, his game waits for that answer (HOST_LATE at most), and each of them is sent
// H9Go "follow" with his name: their games (the engine's h9_follow_join) come into his once it is up and open (ARP_H9Ships keeps the relay open for them).
//
// THE BROWSER GAME (ApolloRP_H9Web.inc) never starts a game of its own. At the gate its player is shown "Join an adventure": the adventure servers that run now
// and that the browser reaches (havoc9.org's answer says web 1), to pick one by hand; grey, with the reason, when there is none. "Adventure" is grey for them.
// "Return to the hive" (at a gate, and in /menu on an adventure map) takes them to an open hive server the browser reaches, or they stay: no server is looked
// for by their game, and no map is loaded. They go along with others to such a server; when the leader ends in a game of his own they stay and are told so.
// When a join fails, their game comes back here by itself (reTS cl_dll\h9_travel.cpp).
//
// gates.ini, one gate for each map:
//   [gate]      name = Adventure Gate    origin = x y z    angle = degrees
//   [arrive]    origin = x y z           angle = degrees   where those come out who return from an adventure (the way back is a later part)
//
// COMING INTO PLAY. arp_h9_autospawn 1, on a roleplay or an adventure map: TS keeps whoever joins a spectator behind its welcome window until he presses
// Fire (its "respawn" command). Here he is brought into play without it as soon as his character is in play: at once when nothing holds him at a character
// screen (ARP's Player_Ready), else as the character he picks, makes, or had in play before a map change, an adventure or a ship comes into play (ARP_H9Central
// says so: H9Gate_Loaded). TS takes the command only once its respawn gate has passed (respawntime, 5 to 30 seconds after the join), so it is sent again until
// then, with H9Go "aboard", which shuts the welcome window and the weapon menu. Never while a round-based mode holds him for the next round (TSPAward 1), never
// for a bot, nor for whom a ship brings (ARP_H9Ships has its own). Where msscript holds players until they have a character (its spawngate.cpp), msscript
// brings them into play, by the same cvar.
//
// THE PLACE HE LOGGED OFF AT (arp_h9_logoff_spot). Where a character stood as it left a map is where it comes out the next time it comes into play there, in
// the same frame as it comes into the world: a local character's in data\arp_h9_spot.txt, a central one's in the character's own data in the central database
// (ARP_H9Central, "spot:<map>" with the SHA-256 of the map's file). A place he cannot stand at (in a wall, out of the world, his head under water, his feet in
// slime or lava, no ground under him) is not used: he comes out where any character does.

#define GATE_MAPS 64
#define GATE_TASK 48200
#define GLOW_TASK 48199
#define GLOW_EVERY 0.5
#define GLOW_RING 2.0                    // seconds between two rings
#define GLOW_NEAR 1500.0                 // who is sent the light
#define WITH_REACH 600.0                 // how near to him his squad and his ship's crew go with him without being tagged to him
#define WITH_MAX 7                       // the most who go with one (h9web arpfollow.js, MAX_FOLLOWERS)
#define GATE_REACH 150.0                 // how far from the gate he may be to confirm and to wait
#define STILL 24.0                       // how far he may move while he waits
#define OUT_DAYS 3                       // how long a note of somebody who went through the gate counts
#define CAME_TASK 48198
#define CAME_GIVE 90.0                   // seconds a returning character is waited for
#define PLACE_TASK 48197
#define PLACE_EVERY 0.1
#define WAKE_GIVE 40.0                   // seconds he is brought into play for at most
#define SHUT_EVERY 1.0                   // seconds between two H9Go "aboard" while TS's respawn gate runs
#define SPOT_EYE 28.0                    // his eyes above his origin
#define SPOT_FEET 36.0                   // his feet below it
#define SPOT_GROUND 128.0                // how far below him there must be ground
#define SPOT_DAYS 7                      // how long the place he logged off at is kept
#define SPOT_MAX 512
#define PICK_RANDOM -2                   // g_Pick: Join random
#define PICK_HIVE -3                     // g_Pick: Return to the hive
#define PICK_WEB -4                      // g_Pick: an adventure server that runs, picked by a player of the browser game (g_WebTo)
#define WEB_NONE "No adventure server is running right now"
#define HIVE_MAP "h9_tsrp_hive"          // the hive, where "Return to the hive" goes
#define HIVE_HERE "@hive"                // g_BackTo: no server to go to, his own game changes to the hive map
#define LATE_TASK 48300                  // the player whose own game this is goes after the others
#define HOST_LATE 3.0                    // seconds he waits for them, so that his game does not close under them
#define HIVE_TASK 48400                  // his game looks for the hive server (H9Go "hive"): how long it has to answer
#define HIVE_GIVE 20.0

enum _:SRV
{
	V_ADDRESS[32],
	V_NAME[40],
	V_MAP[32],
	V_HUMANS,
	V_MAX,
	V_WEB                                // the browser game reaches it
}

enum
{
	MODE_OUT = 0,                        // through the gate, to an adventure map
	MODE_BACK,                           // from an adventure map, to a roleplay server
	MODE_FOLLOW                          // tagged to somebody who goes through the gate: held in the light with him
}

new p_On
new p_Wait
new p_Spot                               // arp_h9_logoff_spot
new bool:g_SpotOn
new Array:g_SpotKey                      // where each character stood when he logged off: his key, the map, the place, the time
new Array:g_SpotMap
new Array:g_SpotAt
new Array:g_SpotWhen
new bool:g_Spotted[MAX_PLAYERS + 1]
new Float:g_SpotSince[MAX_PLAYERS + 1]
new Float:g_SpotTo[MAX_PLAYERS + 1][4]
new p_Auto                               // arp_h9_autospawn
new bool:g_Kind                          // a roleplay or an adventure map
new bool:g_Seen[MAX_PLAYERS + 1]         // TS has put him into the game (its first ResetHUD): before that he is alive where the join put him
new g_Award[MAX_PLAYERS + 1]             // his TSPAward byte: 1 TS holds him until the next round
new bool:g_Wake[MAX_PLAYERS + 1]         // he is being brought into play
new Float:g_WakeSince[MAX_PLAYERS + 1]
new Float:g_ShutAt[MAX_PLAYERS + 1]
new bool:g_WasOut[MAX_PLAYERS + 1]       // a spectator as his "respawn" came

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
new g_GoWait[MAX_PLAYERS + 1]

new bool:g_Adv                           // this is an adventure map
new bool:g_Up                            // the gate is on, here or as the way back from an adventure map
new p_Return                             // arp_h9_ships_return, the seconds of the stand-still hold (ARP_H9Ships)
new p_Home                               // arp_h9_gate_home, the hive server when havoc9.org lists none
new bool:g_Hive                          // this map is the hive
new bool:g_HiveAsk[MAX_PLAYERS + 1]      // the gate's "Return to the hive" asked havoc9.org for the servers
new bool:g_HiveLook[MAX_PLAYERS + 1]     // his game looks for the hive server itself (H9Go "hive"), until it answers h9_gate_hive or h9_gate_nohive

new g_Mode[MAX_PLAYERS + 1]
new g_BackTo[MAX_PLAYERS + 1][32]
new g_BackName[MAX_PLAYERS + 1][40]
new Array:g_Srv[MAX_PLAYERS + 1]         // SRV: the servers he was shown
new g_SrvAsk[MAX_PLAYERS + 1]

new g_Lead[MAX_PLAYERS + 1]              // MODE_FOLLOW: the one he goes with
new bool:g_Asking[MAX_PLAYERS + 1]       // Join random: havoc9.org is asked which adventure servers are open
new Float:g_FindAt[MAX_PLAYERS + 1] // finding
new Array:g_AdvOpen[MAX_PLAYERS + 1]     // SRV: what it said, dedicated servers
new Array:g_AdvOwn[MAX_PLAYERS + 1]      // and games players run on their own PCs
new bool:g_WebAsk[MAX_PLAYERS + 1]       // the browser game: the gate's menu waits for that answer
new g_WebCode[MAX_PLAYERS + 1]           // what it was: 200 the list is complete
new g_WebTo[MAX_PLAYERS + 1][SRV]        // the server picked of it
new bool:g_ToWeb[MAX_PLAYERS + 1]        // the browser game reaches the server he goes to
new g_LateTo[MAX_PLAYERS + 1][32]        // where the host goes once the others have gone
new g_FollowOf[MAX_PLAYERS + 1]          // MODE_FOLLOW into the leader's own game: his userid while havoc9.org is asked (H9Gate_Followed), 0 none
new g_FollowName[MAX_PLAYERS + 1][33]    // and his name
new g_LateName[MAX_PLAYERS + 1][40]

new Array:g_OutKey                       // the characters that went through the gate, and when
new Array:g_OutAt
new bool:g_Came[MAX_PLAYERS + 1]
new Float:g_CameSince[MAX_PLAYERS + 1]
new Float:g_CameWake[MAX_PLAYERS + 1]

new g_Sprite
new g_MsgGo
new Float:g_RingAt
// the transporter's field standing at the gate at all times: the violet sprite of ARP_H9Beam's light, animated by the game (env_sprite)
new const g_FieldSprite[] = "sprites/h9_beam.spr"
new bool:g_FieldPrecached
new g_FieldEnt
#define FIELD_TASK 7730
#define FIELD_TICK 0.1
#define FIELD_FRAMES 12        // of the sprite, as ARP_H9Beam runs them
new const g_MenuName[] = "ARP_H9Gate_Menu"

public plugin_precache()
{
	arpvgui_precache()
	gates_load()
	g_Sprite = precache_model("sprites/white.spr")
	if(g_Has && h9_cfg_num("arp_h9_gate",0) && file_exists(g_FieldSprite))
	{
		precache_model(g_FieldSprite)
		g_FieldPrecached = true
	}
}

// The field: the transporter's sprite at the gate, always on, added light over it, its frames run here every FIELD_TICK as ARP_H9Beam runs them
// (an env_sprite's own animation does not run in this game). The sprite faces the viewer, so it stands as a column of violet light from every side
field_make(const Float:at[3])
{
	if(!g_FieldPrecached)
		return 0
	new ent = engfunc(EngFunc_CreateNamedEntity,engfunc(EngFunc_AllocString,"info_target"))
	if(!pev_valid(ent))
		return 0
	engfunc(EngFunc_SetModel,ent,g_FieldSprite)
	engfunc(EngFunc_SetSize,ent,Float:{-1.0,-1.0,-1.0},Float:{1.0,1.0,1.0})
	set_pev(ent,pev_classname,"arp_h9_gatefield")
	set_pev(ent,pev_movetype,MOVETYPE_NOCLIP)
	set_pev(ent,pev_solid,SOLID_NOT)
	set_pev(ent,pev_rendermode,kRenderTransAdd)
	set_pev(ent,pev_renderamt,190.0)
	set_pev(ent,pev_rendercolor,Float:{255.0,255.0,255.0})
	set_pev(ent,pev_scale,0.9)
	engfunc(EngFunc_SetOrigin,ent,at)
	g_FieldEnt = ent
	set_task(FIELD_TICK,"FieldTick",FIELD_TASK,_,_,"b")

	return ent
}

public FieldTick()
{
	if(!g_FieldEnt || !pev_valid(g_FieldEnt))
	{
		remove_task(FIELD_TASK)
		g_FieldEnt = 0
		return
	}
	set_pev(g_FieldEnt,pev_frame,float(floatround(get_gametime() / FIELD_TICK,floatround_floor) % FIELD_FRAMES))
}

public plugin_init()
{
	register_plugin("ARP - H9 Gate","1.0","HAVOC 9")
	arpvgui_init("arpgate")

	p_On = register_cvar("arp_h9_gate","0")
	p_Wait = register_cvar("arp_h9_gate_wait","10")
	p_Home = register_cvar("arp_h9_gate_home","")

	register_menucmd(register_menuid(g_MenuName),1023,"GateKey")
	register_clcmd("h9_gate_hive","CmdGateHive")
	register_clcmd("h9_gate_nohive","CmdGateNoHive")
	g_MsgGo = engfunc(EngFunc_RegUserMsg,"H9Go",-1)

	new map[32]
	get_mapname(map,charsmax(map))
	g_Adv = equali(map,"adv_",4) != 0
	g_Hive = equali(map,HIVE_MAP) != 0

	p_Spot = register_cvar("arp_h9_logoff_spot","0")
	g_SpotOn = h9_cfg_num("arp_h9_logoff_spot",0) != 0
	if(g_SpotOn)
		spot_load()

	p_Auto = register_cvar("arp_h9_autospawn","0")
	g_Kind = g_Adv || roleplay_map()
	register_event("ResetHUD","EventHud","b")
	register_event("TSPAward","EventAward","a")
	register_forward(FM_ClientCommand,"CmdBefore")
	register_forward(FM_ClientCommand,"CmdAfter",1)
	set_task(PLACE_EVERY,"PlaceTick",PLACE_TASK,_,_,"b")

	if(!h9_cfg_num("arp_h9_gate",0) || (!g_Has && !g_Adv))
		return

	g_Up = true
	for(new id = 1;id <= MAX_PLAYERS;id++)
	{
		g_Srv[id] = ArrayCreate(SRV)
		g_AdvOpen[id] = ArrayCreate(SRV)
		g_AdvOwn[id] = ArrayCreate(SRV)
	}

	if(!g_Has)
		return

	out_load()
	set_task(0.1,"CameTick",CAME_TASK,_,_,"b")
	maps_scan()
	g_Ent = ARP_RegisterNpc(g_Name,g_At,g_Angle,"","_Gate",1)
	set_task(GLOW_EVERY,"Glow",GLOW_TASK,_,_,"b")
	field_make(g_At)
}

public ARP_Init()
{
	ARP_RegisterPlugin("H9 Gate",ARP_VERSION,"H9","The gate of a city into the adventure matches, and the way back")
	ARP_RegisterEvent("Menu_Display","EventMenu")
	ARP_RegisterEvent("Player_Ready","EventReady")
}

public client_disconnected(id)
{
	spot_leave(id)
	g_Spotted[id] = false
	g_Seen[id] = false
	g_Award[id] = 0
	g_Wake[id] = false
	g_WasOut[id] = false
	follow_release(id,"Your leader left")
	g_Go[id] = false
	g_Pick[id] = -1
	g_Came[id] = false
	g_WebAsk[id] = false
	g_WebCode[id] = 0
	g_ToWeb[id] = false
	g_Asking[id] = false
	g_HiveAsk[id] = false
	g_HiveLook[id] = false
	g_Lead[id] = 0
	g_LateTo[id][0] = 0
	g_FollowOf[id] = 0
	remove_task(GATE_TASK + id)
	remove_task(LATE_TASK + id)
	remove_task(HIVE_TASK + id)
}

public client_putinserver(id)
{
	g_Spotted[id] = false
	g_Seen[id] = false
	g_Award[id] = 0
	g_Wake[id] = false
	g_WasOut[id] = false
	g_Go[id] = false
	g_Pick[id] = -1
	g_Came[id] = false
	g_WebAsk[id] = false
	g_WebCode[id] = 0
	g_ToWeb[id] = false
	g_HiveAsk[id] = false
	g_HiveLook[id] = false
	remove_task(HIVE_TASK + id)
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
		// a test map (adv_test, adv_signal_test: test anywhere in its name) is no adventure to offer
		if(g_MapNum >= GATE_MAPS || strlen(name) > 39 || containi(name,"test") != -1)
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
	if(!g_MapNum && g_Hive)
	{
		say(id,"This game has no adventure map to go to.")
		return PLUGIN_HANDLED
	}

	// the browser game: the adventures that run are asked for first, and the menu comes with the answer (web_menu)
	if(h9_is_web(id))
	{
		web_ask(id)
		return PLUGIN_HANDLED
	}

	new menu = menu_create(g_Name,"RootMenu")
	if(g_MapNum)
	{
		menu_additem(menu,"Join random","r")
		menu_additem(menu,"Adventure","a")
	}
	// away from the hive: the way back to it
	if(!g_Hive)
		menu_additem(menu,"Return to the hive","h")
	ARP_H9MenuAsked(id)
	arpvgui_menu_display(id,menu,"arpgate.root",g_Name,"RootMenu")

	return PLUGIN_HANDLED
}

// ---- the browser game at the gate

web_ask(id)
{
	new now = get_systime()
	if((g_WebAsk[id] && now < g_SrvAsk[id] + 15) || now < g_SrvAsk[id])
	{
		say(id,"One moment.")
		return
	}
	g_SrvAsk[id] = now + 2
	ArrayClear(g_AdvOpen[id])
	ArrayClear(g_AdvOwn[id])
	g_WebAsk[id] = true
	if(is_plugin_loaded("ARP_H9Central.amxx",true) >= 0 && callfunc_begin("H9Central_Adventures","ARP_H9Central.amxx") == 1)
	{
		callfunc_push_int(id)
		callfunc_push_int(1)
		callfunc_push_int(0)
		callfunc_end()
		return
	}
	web_menu(id,0)
}

// The answer is here (H9Adv_End): what they may take, and in grey what they may not, which says why when it is pressed
web_menu(id,code)
{
	g_WebAsk[id] = false
	g_WebCode[id] = code
	if(!is_user_alive(id) || g_Go[id] || !near(id))
		return

	new menu = menu_create(g_Name,"RootMenu")
	menu_additem(menu,"Join an adventure","j",0,ArraySize(g_AdvOpen[id]) ? -1 : arpvgui_dim())
	menu_additem(menu,"Adventure","a",0,arpvgui_dim())
	if(!g_Hive)
		menu_additem(menu,"Return to the hive","h")
	ARP_H9MenuAsked(id)
	arpvgui_menu_display(id,menu,"arpgate.root",g_Name,"RootMenu")
}

web_list(id)
{
	new count = ArraySize(g_AdvOpen[id]),s[SRV],info[8],text[96],title[40]
	if(!count)
	{
		say(id,g_WebCode[id] == 200 ? WEB_NONE : g_WebCode[id] == -1 ? "Pick a character first." : "HAVOC 9 does not answer. Try again in a moment.")
		return
	}
	new menu = menu_create("Adventures that run now","WebMenu")
	for(new i;i < count;i++)
	{
		ArrayGetArray(g_AdvOpen[id],i,s)
		map_title(s[V_MAP],title,charsmax(title))
		num_to_str(i,info,charsmax(info))
		formatex(text,charsmax(text),"%s%s  %d/%d",title,h9_vacuum_map(s[V_MAP]) ? " (vacuum)" : "",s[V_HUMANS],s[V_MAX])
		menu_additem(menu,text,info)
	}
	ARP_H9MenuAsked(id)
	arpvgui_menu_display(id,menu,"arpgate.web","Adventures that run now","WebMenu")
}

public WebMenu(id,menu,item)
{
	new access,info[8],text[3],callback,i = -1
	if(item >= 0)
	{
		menu_item_getinfo(menu,item,access,info,charsmax(info),text,2,callback)
		i = str_to_num(info)
	}
	menu_destroy(menu)
	if(i < 0 || i >= ArraySize(g_AdvOpen[id]) || !is_user_alive(id) || g_Go[id])
		return PLUGIN_HANDLED

	ArrayGetArray(g_AdvOpen[id],i,g_WebTo[id])
	g_Pick[id] = PICK_WEB
	confirm(id)

	return PLUGIN_HANDLED
}

public RootMenu(id,menu,item)
{
	if(item == MENU_EXIT || !is_user_alive(id))
	{
		menu_destroy(menu)
		return PLUGIN_HANDLED
	}

	new access,info[4],text[3],callback
	menu_item_getinfo(menu,item,access,info,3,text,2,callback)
	menu_destroy(menu)

	if(g_Go[id])
		return PLUGIN_HANDLED
	if(info[0] == 'j')
	{
		web_list(id)
		return PLUGIN_HANDLED
	}
	// a game of their own is not for the browser game
	if(info[0] != 'h' && h9_is_web(id))
	{
		say(id,"Your own adventure needs the downloaded game: havoc9.org/downloads")
		return PLUGIN_HANDLED
	}

	if(info[0] == 'r')
	{
		// alone he goes at once: the count of seconds is his time to think better of it. With others the menu says who comes along
		g_Pick[id] = PICK_RANDOM
		if(with_count(id))
			confirm(id)
		else
			GateKey(id,0)
	}
	else if(info[0] == 'h')
	{
		if(g_Hive)
			return PLUGIN_HANDLED
		g_Pick[id] = PICK_HIVE
		confirm(id)
	}
	else
		maps_menu(id)

	return PLUGIN_HANDLED
}

// Adventure: the maps, to pick one
maps_menu(id)
{
	new menu = menu_create("Adventure","MapMenu")
	for(new m;m < g_MapNum;m++)
	{
		// a map space_maps.ini says is reached by a ship alone is not the gate's
		if(h9_vacuum_shiponly(g_Map[m]))
			continue
		new info[4],text[56]
		num_to_str(m,info,3)
		formatex(text,charsmax(text),"%s%s",g_Title[m],h9_vacuum_map(g_Map[m]) ? " (vacuum)" : "")
		menu_additem(menu,text,info)
	}
	ARP_H9MenuAsked(id)
	arpvgui_menu_display(id,menu,"arpgate.maps","Adventure","MapMenu")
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
	static text[320]
	new m = g_Pick[id],with[64],n = with_count(id)
	if(m != PICK_RANDOM && m != PICK_HIVE && m != PICK_WEB && (m < 0 || m >= g_MapNum))
		return

	new head[80]
	formatex(head,charsmax(head),"%s: press 1 to start",g_Name)
	if(n)
		formatex(with,charsmax(with),"^n^n\w%d of your squad and crew go%s with you.",n,n == 1 ? "es" : "")
	if(m == PICK_WEB)
	{
		new title[40]
		map_title(g_WebTo[id][V_MAP],title,charsmax(title))
		formatex(text,charsmax(text),"\y%s^n^n\w%s^non %s%s^n^n\y1. \wGo through the gate (%d seconds, stand still)^n\y0. \wClose",head,title,g_WebTo[id][V_NAME],with,max(1,get_pcvar_num(p_Wait)))
	}
	else if(m == PICK_HIVE && h9_is_web(id))
		formatex(text,charsmax(text),"\y%s^n^n\wReturn to the hive:^nthe hive server with the most players,^nelse another open city.%s^n^n\y1. \wBeam back (%d seconds, stand still)^n\y0. \wClose",head,with,max(1,back_seconds()))
	else if(m == PICK_HIVE)
		formatex(text,charsmax(text),"\y%s^n^n\wReturn to the hive:^nthe hive server with the most players,^nelse another open city,^nelse the hive in your own game.%s^n^n\y1. \wBeam back (%d seconds, stand still)^n\y0. \wClose",head,with,max(1,back_seconds()))
	else if(m == PICK_RANDOM)
		formatex(text,charsmax(text),"\y%s^n^n\wJoin random:^nan open adventure server, or a random^nadventure map in your own game.%s^n^n\y1. \wGo through the gate (%d seconds, stand still)^n\y0. \wClose",head,with,max(1,get_pcvar_num(p_Wait)))
	else
		formatex(text,charsmax(text),"\y%s^n^n\w%s%s^n^n\y1. \wGo through the gate (%d seconds, stand still)^n\y0. \wClose",head,g_Title[m],with,max(1,get_pcvar_num(p_Wait)))
	ARP_H9MenuAsked(id)
	arpvgui_show_menu(id,MENU_KEY_1|MENU_KEY_0,text,-1,g_MenuName,"arpgate.go",head)
}

// whether he pilots a mech (ARP_H9Mech's H9Mech_Piloting; false without that plugin)
bool:mech_piloting(id)
{
	if(callfunc_begin("H9Mech_Piloting","ARP_H9Mech.amxx") != 1)
		return false
	callfunc_push_int(id)
	return callfunc_end() == 1
}

public GateKey(id,key)
{
	if(key != 0 || !get_pcvar_num(p_On) || !is_user_alive(id) || g_Go[id])
		return PLUGIN_HANDLED

	new m = g_Pick[id]
	if(m != PICK_RANDOM && m != PICK_HIVE && m != PICK_WEB && (m < 0 || m >= g_MapNum))
		return PLUGIN_HANDLED
	// the browser game goes to a server that runs, or stays: whatever menu this key was pressed in
	if(m != PICK_WEB && m != PICK_HIVE && h9_is_web(id))
	{
		say(id,"Your own adventure needs the downloaded game: havoc9.org/downloads")
		return PLUGIN_HANDLED
	}
	if(!near(id))
	{
		say(id,"You are too far from the gate.")
		return PLUGIN_HANDLED
	}
	// a mech does not go through: he climbs out and packs it first
	if(mech_piloting(id))
	{
		say(id,"A mech does not go through the gate. Climb out and stash your mech first.")
		return PLUGIN_HANDLED
	}
	// Return to the hive: havoc9.org says where the hive is open (hive_answer), then the way back's hold
	if(m == PICK_HIVE)
	{
		if(!g_Hive && !g_HiveLook[id])
			hive_ask(id)
		return PLUGIN_HANDLED
	}

	new wait = max(1,get_pcvar_num(p_Wait))
	g_Mode[id] = MODE_OUT
	g_Go[id] = true
	g_GoTill[id] = get_gametime() + float(wait)
	g_GoLeft[id] = wait
	pev(id,pev_origin,g_GoFrom[id])
	beam_fx(id,wait)
	wait_say(id,wait,wait)
	set_task(0.2,"GoTick",GATE_TASK + id,_,_,"b")
	follow_hold(id,wait)

	return PLUGIN_HANDLED
}

// ---------------------------------------------------------------------------------------------------------------------- those tagged to him

tags_leader(id)
{
	if(is_plugin_loaded("ARP_H9Tags.amxx",true) < 0 || callfunc_begin("H9Tags_LeaderOf","ARP_H9Tags.amxx") != 1)
		return 0
	callfunc_push_int(id)
	return callfunc_end()
}

with_count(id)
{
	new n
	for(new p = 1;p <= MAX_PLAYERS;p++)
		if(g_Go[p] && g_Mode[p] == MODE_FOLLOW ? g_Lead[p] == id : goes_with(id,p))
			n++
	return min(n,WITH_MAX)
}

// Whether p goes along when id does (belongs_with). A player of the browser game does when a server may be where he goes, not his own game
bool:goes_with(id,p)
	return belongs_with(id,p) && (!h9_is_web(p) || g_Pick[id] < 0)

// He stays: the way leads where the browser game cannot go
web_stays(p,const name[])
{
	go_off(p,"You stay here",255,200,120)
	say(p,"%s goes where the browser game cannot follow, and you stay here. %s",name,H9_WEB_ONLY)
}

// Tagged to him, wherever p is on the map; else of his squad or of his ship's crew, and near him
bool:belongs_with(id,p)
{
	if(p == id || !is_user_alive(p) || is_user_bot(p) || pev(p,pev_iuser1))
		return false
	if(tags_leader(p) == id)
		return true

	new Float:a[3],Float:b[3]
	pev(id,pev_origin,a)
	pev(p,pev_origin,b)
	if(get_distance_f(a,b) > WITH_REACH)
		return false

	new group = tags_group(id)
	return (group && group == tags_group(p)) || crewmates(id,p)
}

// the number his squad shares here, 0 for none
tags_group(id)
{
	if(is_plugin_loaded("ARP_H9Tags.amxx",true) < 0 || callfunc_begin("H9Tags_GroupOf","ARP_H9Tags.amxx") != 1)
		return 0
	callfunc_push_int(id)
	return callfunc_end()
}

bool:crewmates(id,p)
{
	if(is_plugin_loaded("ARP_H9Ships.amxx",true) < 0 || callfunc_begin("H9Ships_Crewmates","ARP_H9Ships.amxx") != 1)
		return false
	callfunc_push_int(id)
	callfunc_push_int(p)
	return callfunc_end() == 1
}

// They step into the light with him, wherever they are on the map
follow_hold(id,wait)
{
	new name[33],text[96],n
	get_user_name(id,name,charsmax(name))
	for(new p = 1;p <= MAX_PLAYERS && n < WITH_MAX;p++)
	{
		if(!g_Go[p] && h9_is_web(p) && belongs_with(id,p))
			say(p,"%s goes through the gate, and you stay here. %s",name,H9_WEB_ONLY)
		if(g_Go[p] || !goes_with(id,p))
			continue
		n++
		g_Mode[p] = MODE_FOLLOW
		g_Lead[p] = id
		g_Go[p] = true
		g_GoWait[p] = wait
		g_GoTill[p] = get_gametime() + float(wait)
		g_GoLeft[p] = wait
		pev(p,pev_origin,g_GoFrom[p])
		beam_fx(p,wait)
		formatex(text,charsmax(text),"Going with %s in %d^nMove to stay",name,wait)
		h9vgui_notice_bar(p,"gate.beam",text,1000,1.6,200,160,255,-1.0,0.3)
		set_task(0.2,"GoTick",GATE_TASK + p,_,_,"b")
	}
}

// He did not go: those held with him are let go (not those for whom havoc9.org is asked already: its answer decides)
follow_release(id,const why[])
{
	for(new p = 1;p <= MAX_PLAYERS;p++)
		if(g_Go[p] && g_Mode[p] == MODE_FOLLOW && g_Lead[p] == id && p != id && !g_FollowOf[p])
			go_off(p,why,255,200,120)
}

// He goes: those still held with him go where he goes. to: an address, or "adv <map>" (his own game: follow_own).
// How many went, or are asked for
follow_send(id,const to[],const title[],bool:own)
{
	if(own)
		return follow_own(id)

	new name[33],sent
	get_user_name(id,name,charsmax(name))
	for(new p = 1;p <= MAX_PLAYERS;p++)
	{
		if(p == id || !g_Go[p] || g_Mode[p] != MODE_FOLLOW || g_Lead[p] != id)
			continue
		if(!g_ToWeb[id] && h9_is_web(p))
		{
			web_stays(p,name)
			continue
		}
		g_Go[p] = false
		remove_task(GATE_TASK + p)
		beam_flash(p)
		leaving(p,200)
		h9vgui_center(p,"gate.say",200,160,255,3.0,"With %s to %s",name,title)
		log_amx("[ARP] gate: %N goes with %N to %s",p,id,to)
		out_mark(p)
		engfunc(EngFunc_MessageBegin,MSG_ONE,g_MsgGo,Float:{0.0,0.0,0.0},p)
		write_string(to)
		write_string(title)
		message_end()
		sent++
	}
	return sent
}

// He goes into his own game: those held with him follow him there through havoc9.org's relay. havoc9.org is told who they are
// (ARP_H9Central: H9Central_Follow, h9web arpfollow.js); they stay held in the light until it answers (H9Gate_Followed). How many are asked for
follow_own(id)
{
	new name[33],list[128],one[8],n
	new uid = get_user_userid(id)
	get_user_name(id,name,charsmax(name))
	for(new p = 1;p <= MAX_PLAYERS;p++)
	{
		if(p == id || !g_Go[p] || g_Mode[p] != MODE_FOLLOW || g_Lead[p] != id)
			continue
		if(h9_is_web(p))
		{
			web_stays(p,name)
			continue
		}
		formatex(one,charsmax(one),n ? " %d" : "%d",p)
		add(list,charsmax(list),one)
		n++
		g_Asking[p] = true           // GoTick holds him as he is
		g_FollowOf[p] = uid
		copy(g_FollowName[p],charsmax(g_FollowName[]),name)
	}
	if(n && !central_follow(id,list))
	{
		follow_answer(uid,0,0)
		return 0
	}
	return n
}

bool:central_follow(id,const list[])
{
	if(is_plugin_loaded("ARP_H9Central.amxx",true) < 0 || callfunc_begin("H9Central_Follow","ARP_H9Central.amxx") != 1)
		return false
	callfunc_push_int(id)
	callfunc_push_str(list,false)
	return callfunc_end() == 1
}

// havoc9.org's answer (ARP_H9Central): with 200 and followers, those held for the leader of that userid follow him; with anything else they stay
public H9Gate_Followed(uid,code,followers)
	follow_answer(uid,code,followers)

follow_answer(uid,code,followers)
{
	if(!uid)
		return
	for(new p = 1;p <= MAX_PLAYERS;p++)
	{
		if(!g_Go[p] || g_Mode[p] != MODE_FOLLOW || g_FollowOf[p] != uid)
			continue
		g_FollowOf[p] = 0
		if(code != 200 || followers < 1)
		{
			go_off(p,"Your leader went into their own game",255,200,120)
			say(p,"%s went into their own game, and HAVOC 9 could not open it to you%s. You stay here.",g_FollowName[p],code ? "" : " (no answer)")
			continue
		}
		g_Go[p] = false
		g_Asking[p] = false
		remove_task(GATE_TASK + p)
		beam_fx(p,0)
		h9vgui_notice_bar(p,"gate.beam","Following your leader^nYour game goes to theirs when it is up",0,4.0,200,160,255,-1.0,0.3)
		h9vgui_center(p,"gate.say",200,160,255,4.0,"Following %s into their game",g_FollowName[p])
		log_amx("[ARP] gate: %N follows %s into their own game",p,g_FollowName[p])
		out_mark(p)
		go_message(p,"follow",g_FollowName[p])
	}

	// the leader's own game waited for this answer (go_map)
	new lead = find_player("k",uid)
	if(lead && g_LateTo[lead][0] && task_exists(LATE_TASK + lead))
	{
		remove_task(LATE_TASK + lead)
		go_message(lead,g_LateTo[lead],g_LateName[lead])
		g_LateTo[lead][0] = 0
	}
}

// Whether this game is his own: the player whose PC runs it. When he leaves it, it closes
bool:hosting(id)
	return id == 1 && !is_dedicated_server()

// ARP_H9Central: he leaves this server in the next seconds and it is not his doing; 0: he stays
leaving(id,seconds)
{
	if(is_plugin_loaded("ARP_H9Central.amxx",true) < 0 || callfunc_begin("H9Central_Leaving","ARP_H9Central.amxx") != 1)
		return
	callfunc_push_int(id)
	callfunc_push_int(seconds)
	callfunc_end()
}

// His game goes to that server. In his own game, after the others he takes along, so that it does not close under them
leader_go(id,const to[],const title[],others)
{
	if(others && hosting(id))
	{
		copy(g_LateTo[id],charsmax(g_LateTo[]),to)
		copy(g_LateName[id],charsmax(g_LateName[]),title)
		set_task(HOST_LATE,"LateGo",LATE_TASK + id)
		return
	}
	go_message(id,to,title)
}

public LateGo(task)
{
	new id = task - LATE_TASK
	if(id >= 1 && id <= MAX_PLAYERS && is_user_connected(id) && g_LateTo[id][0])
		go_message(id,g_LateTo[id],g_LateName[id])
	g_LateTo[id][0] = 0
}

go_message(id,const to[],const title[])
{
	// the gate sends him away: that is no unsafe leave ("follow" waits up to three minutes for the leader's game)
	if(!equal(to,"aboard"))
		leaving(id,200)
	engfunc(EngFunc_MessageBegin,MSG_ONE,g_MsgGo,Float:{0.0,0.0,0.0},id)
	write_string(to)
	write_string(title)
	message_end()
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
	if(g_Mode[id] == MODE_BACK)
		formatex(text,charsmax(text),"Beaming back in %d^nMove to stay",left)
	else
		formatex(text,charsmax(text),"Through the gate in %d^nMove to stay",left)
	h9vgui_notice_bar(id,"gate.beam",text,left * 1000 / max(1,wait),1.6,200,160,255,-1.0,0.3)
}

go_off(id,const why[],r,g,b)
{
	g_Go[id] = false
	g_Asking[id] = false
	g_FollowOf[id] = 0
	remove_task(GATE_TASK + id)
	beam_fx(id,0)
	if(hosting(id))
		leaving(id,0)
	if(is_user_connected(id))
		h9vgui_notice_bar(id,"gate.beam",why,0,2.0,r,g,b,-1.0,0.3)
	if(g_Mode[id] != MODE_FOLLOW)
		follow_release(id,"Your leader stays here")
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
		go_off(id,g_Mode[id] == MODE_BACK ? "The transporter has lost you" : "The gate has lost you",255,200,120)
		return
	}
	if(g_Asking[id])
	{
		finding(id)
		return
	}

	new Float:at[3],Float:now = get_gametime()
	pev(id,pev_origin,at)
	if(get_distance_f(at,g_GoFrom[id]) > STILL)
	{
		go_off(id,"You stay here",150,220,150)
		return
	}
	if(g_Mode[id] == MODE_FOLLOW)
	{
		// held until the one he goes with goes, or stays
		new lead = g_Lead[id]
		if(!lead || !is_user_connected(lead) || !g_Go[lead])
		{
			go_off(id,"Your leader stays here",255,200,120)
			return
		}
		new left = max(0,floatround(g_GoTill[id] - now,floatround_ceil))
		if(left != g_GoLeft[id] && left > 0)
		{
			g_GoLeft[id] = left
			new name[33],text[96]
			get_user_name(lead,name,charsmax(name))
			formatex(text,charsmax(text),"Going with %s in %d^nMove to stay",name,left)
			h9vgui_notice_bar(id,"gate.beam",text,left * 1000 / max(1,g_GoWait[id]),1.6,200,160,255,-1.0,0.3)
		}
		return
	}

	if(now < g_GoTill[id])
	{
		new left = floatround(g_GoTill[id] - now,floatround_ceil)
		if(left != g_GoLeft[id])
		{
			g_GoLeft[id] = left
			wait_say(id,left,g_Mode[id] == MODE_BACK ? max(1,g_GoWait[id]) : max(1,get_pcvar_num(p_Wait)))
		}
		return
	}

	if(g_Mode[id] == MODE_BACK)
		back(id)
	else
		go(id)
}

// While havoc9.org is asked (as long as it takes: up to 16 seconds) he is told so, again and again, so that the words neither go early nor stay on
finding(id)
{
	new Float:now = get_gametime()
	if(now < g_FindAt[id])
		return
	g_FindAt[id] = now + 1.0
	h9vgui_notice_bar(id,"gate.beam","Finding an open adventure...",1000,1.6,200,160,255,-1.0,0.3)
}

// Join random: havoc9.org says which adventure servers are open (H9Adv_End). Without ARP_H9Central, a map of his own game
go(id)
{
	if(g_Pick[id] == PICK_WEB)
	{
		go_server(id,g_WebTo[id])
		return
	}
	if(g_Pick[id] != PICK_RANDOM)
	{
		go_map(id)
		return
	}

	ArrayClear(g_AdvOpen[id])
	ArrayClear(g_AdvOwn[id])
	new people = 1 + with_count(id) // before the call is opened: it asks other plugins by callfunc itself, and one opened inside another is never closed
	if(is_plugin_loaded("ARP_H9Central.amxx",true) >= 0 && callfunc_begin("H9Central_Adventures","ARP_H9Central.amxx") == 1)
	{
		g_Asking[id] = true
		g_FindAt[id] = 0.0
		finding(id)
		callfunc_push_int(id)
		callfunc_push_int(people)
		callfunc_push_int(0)
		callfunc_end()
		return
	}
	random_map(id)
}

public H9Adv_Begin(id)
{
	if(id >= 1 && id <= MAX_PLAYERS && g_Up)
	{
		ArrayClear(g_AdvOpen[id])
		ArrayClear(g_AdvOwn[id])
	}
}

public H9Adv_Add(id,const address[],const name[],const map[],const n[])
{
	// Join random never sends anyone to a vacuum map (include\ApolloRP_H9Vacuum.inc)
	if(id < 1 || id > MAX_PLAYERS || !g_Up || (!g_Asking[id] && !g_WebAsk[id]) || !address[0] || h9_vacuum_shiponly(map))
		return
	// the browser game is shown what it reaches, and its player picks by hand, so a vacuum map too
	if(g_WebAsk[id] ? !n[3] : h9_vacuum_map(map))
		return

	new s[SRV]
	copy(s[V_ADDRESS],charsmax(s[V_ADDRESS]),address)
	copy(s[V_NAME],charsmax(s[V_NAME]),name[0] ? name : address)
	copy(s[V_MAP],charsmax(s[V_MAP]),map)
	s[V_HUMANS] = n[0]
	s[V_MAX] = n[1]
	s[V_WEB] = n[3]
	ArrayPushArray(n[2] ? g_AdvOwn[id] : g_AdvOpen[id],s)
}

// One of the open ones at random, a dedicated server when there is one; none, or no answer: a map of his own game
public H9Adv_End(id,code)
{
	if(id >= 1 && id <= MAX_PLAYERS && g_WebAsk[id])
	{
		web_menu(id,code)
		return
	}
	if(id < 1 || id > MAX_PLAYERS || !g_Up || !g_Asking[id])
		return
	g_Asking[id] = false
	if(!is_user_alive(id) || !g_Go[id])
	{
		go_off(id,"The gate has lost you",255,200,120)
		return
	}

	new Array:list = ArraySize(g_AdvOpen[id]) ? g_AdvOpen[id] : g_AdvOwn[id],count = ArraySize(list)
	if(code != 200 || !count)
	{
		if(code == -1)
			say(id,"No character of yours is in play here: a random adventure in your own game.")
		else if(code != 200)
			say(id,"HAVOC 9 does not answer: a random adventure in your own game.")
		else
			say(id,"No adventure server is open now: a random adventure in your own game.")
		random_map(id)
		return
	}

	new s[SRV]
	ArrayGetArray(list,random(count),s)
	go_server(id,s)
}

// His game goes to that server
go_server(id,const s[SRV])
{
	g_Go[id] = false
	remove_task(GATE_TASK + id)
	g_ToWeb[id] = s[V_WEB] != 0
	beam_flash(id)
	h9vgui_center(id,"gate.say",200,160,255,3.0,"Through the gate to %s",s[V_NAME])
	log_amx("[ARP] gate: %N joins %s (%s, %s)",id,s[V_NAME],s[V_ADDRESS],s[V_MAP])
	out_mark(id)
	leader_go(id,s[V_ADDRESS],s[V_NAME],follow_send(id,s[V_ADDRESS],s[V_NAME],false))
}

// A map of his own game, at random
random_map(id)
{
	if(!g_MapNum)
	{
		go_off(id,"There is no adventure to go to",255,200,120)
		return
	}
	// never a vacuum map: those are gone to by hand
	new pick[GATE_MAPS],n
	for(new m;m < g_MapNum;m++)
		if(!h9_vacuum_map(g_Map[m]) && !h9_vacuum_shiponly(g_Map[m]))
			pick[n++] = m
	if(!n)
	{
		go_off(id,"There is no adventure to go to",255,200,120)
		return
	}
	g_Pick[id] = pick[random(n)]
	go_map(id)
}

// His game goes to the adventure map, with the character he plays
go_map(id)
{
	new m = g_Pick[id]
	// never a game of their own for the browser game, whichever way led here: they stay
	if(h9_is_web(id))
	{
		go_off(id,"You stay here",255,200,120)
		say(id,"%s. You stay here.",WEB_NONE)
		return
	}
	g_Go[id] = false
	remove_task(GATE_TASK + id)
	if(m < 0 || m >= g_MapNum || !is_user_connected(id))
	{
		follow_release(id,"Your leader stays here")
		return
	}

	new to[64]
	new slot = central_slot(id)
	if(slot > 0)
		formatex(to,charsmax(to),"adv %s %d",g_Map[m],slot)
	else
		formatex(to,charsmax(to),"adv %s",g_Map[m])

	beam_flash(id)
	h9vgui_center(id,"gate.say",200,160,255,3.0,"Through the gate to %s",g_Title[m])
	log_amx("[ARP] gate: %N goes to %s (slot %d)",id,g_Map[m],slot)
	out_mark(id)
	if(follow_send(id,to,g_Title[m],true))
	{
		// his game goes when havoc9.org has heard who follows him (follow_answer), HOST_LATE at most: his character is still here for that call
		copy(g_LateTo[id],charsmax(g_LateTo[]),to)
		copy(g_LateName[id],charsmax(g_LateName[]),g_Title[m])
		if(!task_exists(LATE_TASK + id))
			set_task(HOST_LATE,"LateGo",LATE_TASK + id)
		return
	}
	go_message(id,to,g_Title[m])
}

// ---------------------------------------------------------------------------------------------------------------------- the way back

// His own game, on an adventure map, which he came to by a gate (the menu left _h9_gate and _h9_gate_from)
bool:return_ok(id)
{
	if(!g_Up || !g_Adv || !is_user_connected(id) || is_user_bot(id))
		return false
	// the browser game came to a server that runs, and this is its way back too
	if(h9_is_web(id))
		return true
	if(id != 1 || is_dedicated_server())
		return false

	return cvar_exists("_h9_gate") && get_cvar_num("_h9_gate") == 1
}

// The server he left, "" when the menu did not know one
gate_from(out[],len)
{
	out[0] = 0
	if(cvar_exists("_h9_gate_from"))
		get_cvar_string("_h9_gate_from",out,len)
	if(equal(out,"-"))
		out[0] = 0
}

back_seconds()
{
	if(!p_Return)
		p_Return = get_cvar_pointer("arp_h9_ships_return")

	return p_Return ? max(0,get_pcvar_num(p_Return)) : 30
}

public EventMenu(const name[],const data[],len)
{
	#pragma unused name,len

	new id = data[0]
	if(id >= 1 && id <= MAX_PLAYERS && return_ok(id))
		ARP_AddMenuItem(id,"Return to the hive","CmdReturn")

	return PLUGIN_CONTINUE
}

// /menu, Return to the hive: havoc9.org says which servers are open
public CmdReturn(id)
{
	if(!return_ok(id) || !is_user_alive(id))
		return PLUGIN_HANDLED

	if(g_Go[id])
	{
		say(id,"You are on your way. Move to stay.")
		return PLUGIN_HANDLED
	}

	new now = get_systime()
	if(now < g_SrvAsk[id])
	{
		say(id,"One moment.")
		return PLUGIN_HANDLED
	}

	g_SrvAsk[id] = now + 3
	g_HiveAsk[id] = false
	ArrayClear(g_Srv[id])
	if(is_plugin_loaded("ARP_H9Central.amxx",true) >= 0 && callfunc_begin("H9Central_Servers","ARP_H9Central.amxx") == 1)
	{
		callfunc_push_int(id)
		callfunc_end()
		say(id,"Asking HAVOC 9 which servers are open...")
	}
	else
		H9Gate_ServersEnd(id,0)

	return PLUGIN_HANDLED
}

// The gate's "Return to the hive", confirmed: havoc9.org says which servers are open, and hive_answer picks
hive_ask(id)
{
	new now = get_systime()
	if(now < g_SrvAsk[id])
	{
		say(id,"One moment.")
		return
	}

	g_SrvAsk[id] = now + 3
	g_HiveAsk[id] = true
	ArrayClear(g_Srv[id])
	if(is_plugin_loaded("ARP_H9Central.amxx",true) >= 0 && callfunc_begin("H9Central_Servers","ARP_H9Central.amxx") == 1)
	{
		say(id,"Asking HAVOC 9 where the hive is open...")
		callfunc_push_int(id)
		callfunc_end()
	}
	else
		H9Gate_ServersEnd(id,0)
}

// The hive server with the most players that has room for him and those who go with him (of two as full, the one arp_h9_gate_home
// names); else another open city with room, the busiest (city_map); else the server arp_h9_gate_home names; else his game looks itself
// (hive_look); else, in his own game, the hive map here. Then the way back's hold, as /menu's Return
hive_answer(id,code)
{
	if(!is_user_alive(id) || g_Go[id] || g_Hive)
		return
	if(!near(id))
	{
		say(id,"You are too far from the gate.")
		return
	}

	new home[32],s[SRV],best = -1,room = 1 + with_count(id)
	get_pcvar_string(p_Home,home,charsmax(home))
	trim(home)
	g_ToWeb[id] = false
	best = hive_best(id,room,true,home)
	if(best < 0)
		best = hive_best(id,room,false,home)

	if(best >= 0)
	{
		ArrayGetArray(g_Srv[id],best,s)
		copy(g_BackTo[id],31,s[V_ADDRESS])
		copy(g_BackName[id],39,s[V_NAME])
		g_ToWeb[id] = s[V_WEB] != 0
	}
	else if(h9_is_web(id))
	{
		say(id,code == 200 ? "No hive server is open right now. You stay here." : "HAVOC 9's register does not answer. You stay here; try again in a moment.")
		return
	}
	else if(home[0])
	{
		copy(g_BackTo[id],31,home)
		copy(g_BackName[id],39,"the hive")
	}
	else if(reads_hive(id))
	{
		hive_look(id,room)
		return
	}
	else if(!hive_local(id))
	{
		say(id,code == 200 ? "No hive server is open now." : "HAVOC 9's register does not answer. Try again in a moment.")
		return
	}

	back_begin(id)
}

// The index in his list of the server with the most players and room for `room`: on the hive map (hive), else on another city. -1 none
hive_best(id,room,bool:hive,const home[])
{
	new s[SRV],best = -1,most = -1,count = ArraySize(g_Srv[id]),bool:web = h9_is_web(id)
	for(new i;i < count;i++)
	{
		ArrayGetArray(g_Srv[id],i,s)
		if(web && !s[V_WEB])
			continue
		if((hive ? !equali(s[V_MAP],HIVE_MAP) : !city_map(s[V_MAP])) || (s[V_MAX] && s[V_MAX] - s[V_HUMANS] < room))
			continue
		if(s[V_HUMANS] > most || (s[V_HUMANS] == most && home[0] && equal(s[V_ADDRESS],home)))
		{
			best = i
			most = s[V_HUMANS]
		}
	}
	return best
}

// another city of the roleplay: h9_tsrp_ and a name, not open space (ships only), never a test map (reTS h9_travel_calc.h, CityMap)
bool:city_map(const map[])
{
	return strlen(map) > 8 && equali(map,"h9_tsrp_",8) && !equali(map,"h9_tsrp_space") && containi(map,"test") == -1
}

// whether his game looks for the hive server itself (the userinfo key _h9hive, reTS cl_dll\h9_travel.cpp)
bool:reads_hive(id)
{
	if(is_user_bot(id))
		return false
	new v[4]
	h9_uinfo_get(id,"_h9hive",v,charsmax(v))
	return str_to_num(v) >= 1
}

// No server to go to: in his own game the hive map here, and he is told so. false: he does not run this game (or it has no hive map)
bool:hive_local(id)
{
	if(!hosting(id) || !is_map_valid(HIVE_MAP))
		return false
	copy(g_BackTo[id],31,HIVE_HERE)
	copy(g_BackName[id],39,"the hive")
	h9vgui_center(id,"gate.say",200,160,255,4.0,"No hive server is open: loading the hive in your own game")
	client_print(id,h9vgui_supported(id) && h9_look_on(id) ? print_console : print_chat,"[ARP] No hive server is open: loading the hive in your own game.")
	return true
}

// His game looks for the hive server in havoc9.org's list (H9Go "hive <n>") and answers h9_gate_hive or h9_gate_nohive
hive_look(id,room)
{
	new word[16]
	formatex(word,charsmax(word),"hive %d",clamp(room,1,64))
	g_HiveLook[id] = true
	remove_task(HIVE_TASK + id)
	set_task(HIVE_GIVE,"HiveLate",HIVE_TASK + id)
	h9vgui_notice_bar(id,"gate.beam","Looking for an open hive server...",1000,HIVE_GIVE,200,160,255,-1.0,0.3)
	client_print(id,h9vgui_supported(id) && h9_look_on(id) ? print_console : print_chat,"[ARP] Looking for an open hive server...")
	log_amx("[ARP] gate: %N's game looks for an open hive server",id)
	engfunc(EngFunc_MessageBegin,MSG_ONE,g_MsgGo,Float:{0.0,0.0,0.0},id)
	write_string(word)
	write_string("the hive")
	message_end()
}

public HiveLate(task)
{
	new id = task - HIVE_TASK
	if(id < 1 || id > MAX_PLAYERS || !g_HiveLook[id])
		return
	g_HiveLook[id] = false
	if(is_user_connected(id))
	{
		h9vgui_notice_bar(id,"gate.beam","No hive server found",0,2.0,255,200,120,-1.0,0.3)
		say(id,"Your game did not find a hive server in time (or cl_h9_gatetravel is 0). You stay here.")
	}
}

// the answer of his game is still wanted, and he can go: alive, at the gate, not on his way already
bool:hive_looked(id)
{
	if(!g_Up || !g_Has || g_Hive || !g_HiveLook[id])
		return false
	g_HiveLook[id] = false
	remove_task(HIVE_TASK + id)
	if(!is_user_alive(id) || g_Go[id])
		return false
	if(!near(id))
	{
		say(id,"You are too far from the gate.")
		return false
	}
	return true
}

// h9_gate_hive <address> <name>: the server his game picked from havoc9.org's list. Only the form of the address is checked here:
// his game and each follower's go there only when their own list from havoc9.org authenticates it (H9Go, reTS cl_dll\h9_travel.cpp)
public CmdGateHive(id)
{
	if(id < 1 || id > MAX_PLAYERS || !g_HiveLook[id])
		return PLUGIN_HANDLED
	new to[32],name[40]
	read_argv(1,to,charsmax(to))
	read_argv(2,name,charsmax(name))
	if(!address_ok(to))
	{
		g_HiveLook[id] = false
		remove_task(HIVE_TASK + id)
		return PLUGIN_HANDLED
	}
	if(!hive_looked(id))
		return PLUGIN_HANDLED
	for(new i;name[i];i++)
		if(name[i] == '%' || name[i] == '^"' || name[i] == ';' || name[i] < 32)
			name[i] = ' '
	trim(name)
	copy(g_BackTo[id],31,to)
	copy(g_BackName[id],39,name[0] ? name : "the hive")
	log_amx("[ARP] gate: %N's game picked %s (%s) for the hive",id,g_BackName[id],to)
	back_begin(id)
	return PLUGIN_HANDLED
}

// h9_gate_nohive: his game found no open hive server either. In his own game the hive map here; else he is told
public CmdGateNoHive(id)
{
	if(id < 1 || id > MAX_PLAYERS || !hive_looked(id))
		return PLUGIN_HANDLED
	if(hive_local(id))
		back_begin(id)
	else
		say(id,"No hive server is open now.")
	return PLUGIN_HANDLED
}

// "a.b.c.d:port", every number in range, and nothing else
bool:address_ok(const s[])
{
	new i,group,digits,value
	for(group = 0;group < 4;group++)
	{
		for(digits = 0,value = 0;s[i] >= '0' && s[i] <= '9' && digits < 3;i++,digits++)
			value = value * 10 + s[i] - '0'
		if(!digits || value > 255 || s[i] != (group < 3 ? '.' : ':'))
			return false
		i++
	}
	for(digits = 0,value = 0;s[i] >= '0' && s[i] <= '9' && digits < 5;i++,digits++)
		value = value * 10 + s[i] - '0'
	return digits > 0 && !s[i] && value >= 1 && value <= 65535
}

// No hive server to go to, in his own game: it changes to the hive map, and everybody on it comes along, those held with him too
hive_here(id)
{
	for(new p = 1;p <= MAX_PLAYERS;p++)
	{
		if(p == id || !g_Go[p] || g_Mode[p] != MODE_FOLLOW || g_Lead[p] != id)
			continue
		g_Go[p] = false
		remove_task(GATE_TASK + p)
		beam_flash(p)
	}
	beam_flash(id)
	h9vgui_center(id,"gate.say",200,160,255,3.0,"Beaming to the hive")
	log_amx("[ARP] gate: %N returns to the hive: this game changes to %s",id,HIVE_MAP)
	set_task(1.0,"HiveChange")
}

public HiveChange()
	server_cmd("changelevel %s",HIVE_MAP)

// ARP_H9Central: the answer begins, and is given one server at a time
public H9Gate_ServersBegin(id)
{
	if(id >= 1 && id <= MAX_PLAYERS && g_Up)
		ArrayClear(g_Srv[id])
}

public H9Gate_ServersAdd(id,const address[],const name[],const map[],const n[])
{
	if(id < 1 || id > MAX_PLAYERS || !g_Up || !address[0])
		return

	new s[SRV]
	copy(s[V_ADDRESS],charsmax(s[V_ADDRESS]),address)
	copy(s[V_NAME],charsmax(s[V_NAME]),name[0] ? name : address)
	copy(s[V_MAP],charsmax(s[V_MAP]),map)
	s[V_HUMANS] = n[0]
	s[V_MAX] = n[1]
	s[V_WEB] = n[2]
	// what the browser game does not reach is not offered to it
	if(!s[V_WEB] && h9_is_web(id))
		return
	ArrayPushArray(g_Srv[id],s)
}

// 200: the list is complete. 0: nobody answered, and the one he left is all there is
public H9Gate_ServersEnd(id,code)
{
	// the gate's "Return to the hive" asked
	if(id >= 1 && id <= MAX_PLAYERS && g_HiveAsk[id])
	{
		g_HiveAsk[id] = false
		if(g_Up)
			hive_answer(id,code)
		return
	}
	if(id < 1 || id > MAX_PLAYERS || !g_Up || !is_user_alive(id) || !return_ok(id))
		return

	new from[32],s[SRV],count = ArraySize(g_Srv[id])
	if(!h9_is_web(id))
		gate_from(from,charsmax(from))

	if(!count && !from[0])
	{
		say(id,code == 200 ? "No roleplay server is open now." : "HAVOC 9's register does not answer. Try again in a moment.")
		return
	}

	new menu = menu_create("Return to the hive","ServerMenu"),bool:known
	for(new i;i < count;i++)
	{
		ArrayGetArray(g_Srv[id],i,s)
		if(from[0] && equal(s[V_ADDRESS],from))
		{
			known = true
			server_item(menu,i,s,true)
		}
	}

	// the one he left, when the list does not have it
	if(from[0] && !known)
		menu_additem(menu,"The server you came from","o")

	for(new i;i < count;i++)
	{
		ArrayGetArray(g_Srv[id],i,s)
		if(!from[0] || !equal(s[V_ADDRESS],from))
			server_item(menu,i,s,false)
	}

	ARP_H9MenuAsked(id)
	arpvgui_menu_display(id,menu,"arpgate.back","Return to the hive","ServerMenu")
}

server_item(menu,i,const s[SRV],bool:home)
{
	new info[8],text[96]
	num_to_str(i,info,charsmax(info))
	formatex(text,charsmax(text),"%s%s  %d/%d",s[V_NAME],home ? " (you came from here)" : "",s[V_HUMANS],s[V_MAX])
	menu_additem(menu,text,info)
}

public ServerMenu(id,menu,item)
{
	if(item == MENU_EXIT || !is_user_alive(id) || !return_ok(id))
	{
		menu_destroy(menu)
		return PLUGIN_HANDLED
	}

	new access,info[8],text[3],callback
	menu_item_getinfo(menu,item,access,info,charsmax(info),text,2,callback)
	menu_destroy(menu)

	if(g_Go[id])
		return PLUGIN_HANDLED

	g_ToWeb[id] = false
	if(info[0] == 'o')
	{
		gate_from(g_BackTo[id],31)
		copy(g_BackName[id],39,"the server you came from")
	}
	else
	{
		new s[SRV],i = str_to_num(info)
		if(i < 0 || i >= ArraySize(g_Srv[id]))
			return PLUGIN_HANDLED
		ArrayGetArray(g_Srv[id],i,s)
		copy(g_BackTo[id],31,s[V_ADDRESS])
		copy(g_BackName[id],39,s[V_NAME])
		g_ToWeb[id] = s[V_WEB] != 0
	}

	if(!g_BackTo[id][0])
		return PLUGIN_HANDLED

	back_begin(id)

	return PLUGIN_HANDLED
}

// He stands still for the seconds of "Return to ship", in the transporter's light
back_begin(id)
{
	if(mech_piloting(id))
	{
		say(id,"A mech does not go through the gate. Climb out and stash your mech first.")
		return
	}
	g_Pick[id] = PICK_HIVE
	new wait = back_seconds()
	if(wait < 1)
	{
		back(id)
		return
	}

	// his own game closes as he goes and takes his last save down with it: havoc9.org hears it now (not when it only changes to the hive map)
	if(hosting(id) && !equal(g_BackTo[id],HIVE_HERE))
		leaving(id,wait + 60)
	g_Mode[id] = MODE_BACK
	g_Go[id] = true
	g_GoWait[id] = wait
	g_GoTill[id] = get_gametime() + float(wait)
	g_GoLeft[id] = wait
	pev(id,pev_origin,g_GoFrom[id])
	beam_fx(id,wait)
	wait_say(id,wait,wait)
	set_task(0.2,"GoTick",GATE_TASK + id,_,_,"b")
	follow_hold(id,wait)
}

// His game goes to that server
back(id)
{
	g_Go[id] = false
	remove_task(GATE_TASK + id)
	if(!is_user_connected(id) || !g_BackTo[id][0])
		return
	if(equal(g_BackTo[id],HIVE_HERE))
	{
		hive_here(id)
		return
	}

	beam_flash(id)
	h9vgui_center(id,"gate.say",200,160,255,3.0,"Beaming to %s",g_BackName[id])
	log_amx("[ARP] gate: %N returns to %s (%s)",id,g_BackName[id],g_BackTo[id])
	leader_go(id,g_BackTo[id],g_BackName[id],follow_send(id,g_BackTo[id],g_BackName[id],false))
}

// ---------------------------------------------------------------------------------------------------------------------- who went through the gate

datadir_note(out[],len)
{
	get_datadir(out,len)
	add(out,len,"/arp_h9_gate.txt")
}

// The characters that went through the gate, with the time, from the file. Notes older than OUT_DAYS are dropped
out_load()
{
	g_OutKey = ArrayCreate(40)
	g_OutAt = ArrayCreate(1)

	new path[128],line[96],key[40],when[16]
	datadir_note(path,charsmax(path))
	new f = fopen(path,"rt")
	if(!f)
		return

	new now = get_systime()
	while(fgets(f,line,charsmax(line)))
	{
		trim(line)
		if(!line[0])
			continue
		parse(line,key,charsmax(key),when,charsmax(when))
		new at = str_to_num(when)
		if(!key[0] || at + OUT_DAYS * 86400 < now)
			continue
		ArrayPushString(g_OutKey,key)
		ArrayPushCell(g_OutAt,at)
	}
	fclose(f)
}

out_save()
{
	new path[128],key[40]
	datadir_note(path,charsmax(path))
	new f = fopen(path,"wt")
	if(!f)
		return

	for(new i,n = ArraySize(g_OutKey);i < n;i++)
	{
		ArrayGetString(g_OutKey,i,key,charsmax(key))
		fprintf(f,"^"%s^" %d^n",key,ArrayGetCell(g_OutAt,i))
	}
	fclose(f)
}

out_find(const key[])
{
	new have[40]
	for(new i = ArraySize(g_OutKey) - 1;i >= 0;i--)
	{
		ArrayGetString(g_OutKey,i,have,charsmax(have))
		if(equal(have,key))
			return i
	}

	return -1
}

// He goes through the gate
out_mark(id)
{
	new key[40]
	ARP_GetUserKey(id,key,charsmax(key))
	if(!key[0] || !g_OutKey)
		return

	new at = out_find(key)
	if(at >= 0)
	{
		ArrayDeleteItem(g_OutKey,at)
		ArrayDeleteItem(g_OutAt,at)
	}
	ArrayPushString(g_OutKey,key)
	ArrayPushCell(g_OutAt,get_systime())
	out_save()
}

// He is here again: true when he went through the gate of this server and came back
bool:out_take(const key[])
{
	new at = out_find(key)
	if(at < 0)
		return false

	new when = ArrayGetCell(g_OutAt,at)
	ArrayDeleteItem(g_OutKey,at)
	ArrayDeleteItem(g_OutAt,at)
	out_save()

	return when + OUT_DAYS * 86400 >= get_systime()
}

// ---------------------------------------------------------------------------------------------------------------------- the arrival

public EventReady(const name[],const data[],len)
{
	#pragma unused name,len

	new id = data[0]
	if(id < 1 || id > MAX_PLAYERS || is_user_bot(id))
		return PLUGIN_CONTINUE

	came_ready(id)
	// on the central database ARP_H9Central holds him at its character screen, and the character he picks comes with its place (H9Gate_Loaded)
	if(central_holds())
		return PLUGIN_CONTINUE

	spot_ready(id)
	if(riding(id) || coming(id))
		g_Spotted[id] = false
	// a new character of this server, or one with no place kept on this map: out of the gate, as a central one
	else if(g_SpotOn && get_pcvar_num(p_Spot) && !g_Spotted[id] && !g_Came[id])
		came_set(id)
	arrive(id)
	return PLUGIN_CONTINUE
}

// He comes out at the gate's [arrive] spot as he comes into the world. The time is kept with it: CameTick drops a mark that is CAME_GIVE old
came_set(id)
{
	if(!g_Up || !g_Has || !g_Arrive || !get_pcvar_num(p_On))
		return

	g_Came[id] = true
	g_CameSince[id] = get_gametime()
	g_CameWake[id] = g_CameSince[id]
}

// He went through the gate of this server and is back: he comes out at its [arrive] spot
came_ready(id)
{
	if(!g_Up || !g_Has || !g_Arrive || !g_OutKey || !get_pcvar_num(p_On))
		return

	new key[40]
	ARP_GetUserKey(id,key,charsmax(key))
	if(!key[0] || !out_take(key))
		return

	g_Came[id] = true
	g_CameSince[id] = get_gametime()
	g_CameWake[id] = g_CameSince[id] + 2.5
}

// A ship brings him aboard (ARP_H9Ships)
bool:riding(id)
{
	if(is_plugin_loaded("ARP_H9Ships.amxx",true) < 0 || callfunc_begin("H9Ships_Riding","ARP_H9Ships.amxx") != 1)
		return false
	callfunc_push_int(id)
	return callfunc_end() != 0
}

// A ship is bringing his character here, or the transporter is taking him to one (ARP_H9Ships)
bool:coming(id)
{
	if(is_plugin_loaded("ARP_H9Ships.amxx",true) < 0 || callfunc_begin("H9Ships_Bringing","ARP_H9Ships.amxx") != 1)
		return false
	callfunc_push_int(id)
	return callfunc_end() != 0
}

// ---------------------------------------------------------------------------------------------------------------------- where he logged off

spot_path(out[],len)
{
	get_datadir(out,len)
	add(out,len,"/arp_h9_spot.txt")
}

spot_load()
{
	g_SpotKey = ArrayCreate(40)
	g_SpotMap = ArrayCreate(32)
	g_SpotAt = ArrayCreate(3)
	g_SpotWhen = ArrayCreate(1)

	new path[128],line[200],key[40],map[32],x[16],y[16],z[16],yaw[16],when[16]
	spot_path(path,charsmax(path))
	new f = fopen(path,"rt")
	if(!f)
		return

	new now = get_systime()
	while(fgets(f,line,charsmax(line)))
	{
		trim(line)
		if(!line[0])
			continue
		parse(line,key,charsmax(key),map,charsmax(map),x,15,y,15,z,15,yaw,15,when,15)
		new at = str_to_num(when)
		if(!key[0] || !map[0] || at + SPOT_DAYS * 86400 < now)
			continue
		new Float:p[3]
		p[0] = floatstr(x)
		p[1] = floatstr(y)
		p[2] = floatstr(z)
		ArrayPushString(g_SpotKey,key)
		ArrayPushString(g_SpotMap,map)
		ArrayPushArray(g_SpotAt,p)
		ArrayPushCell(g_SpotWhen,at)
		// the yaw rides in the time's place of a second cell: kept with the place
		ArrayPushCell(g_SpotWhen,str_to_num(yaw))
	}
	fclose(f)
}

spot_save()
{
	new path[128],key[40],map[32]
	spot_path(path,charsmax(path))
	new f = fopen(path,"wt")
	if(!f)
		return

	for(new i,n = ArraySize(g_SpotKey);i < n;i++)
	{
		new Float:p[3]
		ArrayGetString(g_SpotKey,i,key,charsmax(key))
		ArrayGetString(g_SpotMap,i,map,charsmax(map))
		ArrayGetArray(g_SpotAt,i,p)
		fprintf(f,"^"%s^" ^"%s^" %d %d %d %d %d^n",key,map,floatround(p[0]),floatround(p[1]),floatround(p[2]),ArrayGetCell(g_SpotWhen,i * 2 + 1),ArrayGetCell(g_SpotWhen,i * 2))
	}
	fclose(f)
}

spot_find(const key[])
{
	new have[40]
	for(new i = ArraySize(g_SpotKey) - 1;i >= 0;i--)
	{
		ArrayGetString(g_SpotKey,i,have,charsmax(have))
		if(equal(have,key))
			return i
	}

	return -1
}

spot_drop(at)
{
	ArrayDeleteItem(g_SpotKey,at)
	ArrayDeleteItem(g_SpotMap,at)
	ArrayDeleteItem(g_SpotAt,at)
	ArrayDeleteItem(g_SpotWhen,at * 2 + 1)
	ArrayDeleteItem(g_SpotWhen,at * 2)
}

// He logs off: where he stands is kept, unless he is dead, on his way through the gate or aboard a ship, which have their own places for him
spot_leave(id)
{
	if(!g_SpotOn || !g_SpotKey || !get_pcvar_num(p_Spot) || is_user_bot(id) || !is_user_connected(id))
		return

	new key[40]
	ARP_GetUserKey(id,key,charsmax(key))
	// a central character's place goes with it to the central database (H9Gate_Spot)
	if(!key[0] || equal(key,"H9:",3))
		return

	new at = spot_find(key)
	if(at >= 0)
		spot_drop(at)

	if(!is_user_alive(id) || g_Go[id] || g_Came[id] || riding(id) || coming(id))
	{
		spot_save()
		return
	}

	new map[32],Float:p[3],Float:angles[3]
	get_mapname(map,charsmax(map))
	pev(id,pev_origin,p)
	pev(id,pev_angles,angles)
	mech_spot(id,p)
	while(ArraySize(g_SpotKey) >= SPOT_MAX)
		spot_drop(0)
	ArrayPushString(g_SpotKey,key)
	ArrayPushString(g_SpotMap,map)
	ArrayPushArray(g_SpotAt,p)
	ArrayPushCell(g_SpotWhen,get_systime())
	ArrayPushCell(g_SpotWhen,floatround(angles[1]))
	spot_save()
}

// His local character is in play: if it logged off on this map, he is put back there as he comes into the world (place_now)
spot_ready(id)
{
	g_Spotted[id] = false
	if(!g_SpotOn || !g_SpotKey || !get_pcvar_num(p_Spot) || id < 1 || id > MAX_PLAYERS || is_user_bot(id))
		return

	new key[40]
	ARP_GetUserKey(id,key,charsmax(key))
	new at = key[0] && !equal(key,"H9:",3) ? spot_find(key) : -1
	if(at < 0)
		return

	new map[32],have[32]
	get_mapname(map,charsmax(map))
	ArrayGetString(g_SpotMap,at,have,charsmax(have))
	new when = ArrayGetCell(g_SpotWhen,at * 2)
	new yaw = ArrayGetCell(g_SpotWhen,at * 2 + 1)
	new Float:p[3]
	ArrayGetArray(g_SpotAt,at,p)
	spot_drop(at)
	spot_save()
	if(!equal(have,map) || when + SPOT_DAYS * 86400 < get_systime())
		return

	g_SpotTo[id][0] = p[0]
	g_SpotTo[id][1] = p[1]
	g_SpotTo[id][2] = p[2]
	g_SpotTo[id][3] = float(yaw)
	g_Spotted[id] = true
	g_SpotSince[id] = get_gametime()
}

// ARP_H9Central: his central character is in play now. spot: where it left this map, "x y z yaw time" from the character's own data when the map's file
// is the same, or ""
public H9Gate_Loaded(id,const spot[])
{
	if(id < 1 || id > MAX_PLAYERS || !is_user_connected(id) || is_user_bot(id))
		return

	g_Spotted[id] = false
	// ARP_H9Central: the character has been on another map since it left this one; it comes out of the adventure gate, as a traveller does
	if(equal(spot,"elsewhere"))
	{
		g_Came[id] = false
		if(!riding(id) && !coming(id))
			came_set(id)
		arrive(id)
		return
	}
	new x[16],y[16],z[16],yaw[16],when[16]
	if(spot[0] && g_SpotOn && get_pcvar_num(p_Spot) && parse(spot,x,charsmax(x),y,charsmax(y),z,charsmax(z),yaw,charsmax(yaw),when,charsmax(when)) == 5
	&& str_to_num(when) + SPOT_DAYS * 86400 >= get_systime())
	{
		g_SpotTo[id][0] = floatstr(x)
		g_SpotTo[id][1] = floatstr(y)
		g_SpotTo[id][2] = floatstr(z)
		g_SpotTo[id][3] = floatstr(yaw)
		g_Spotted[id] = true
		g_SpotSince[id] = get_gametime()
	}
	// a ship brings him aboard: its place is his
	if(riding(id) || coming(id))
	{
		g_Spotted[id] = false
		g_Came[id] = false
	}
	arrive(id)
}

// ARP_H9Central, at each save of a central character: where it is on this map, kept with it (at: x y z yaw). 1 a place, 0 none (dead, a spectator, on
// his way through the gate, aboard a ship, which have places of their own), -1 the place is not kept (arp_h9_logoff_spot 0): the database keeps what it has
public H9Gate_Spot(id,Float:at[4])
{
	if(id < 1 || id > MAX_PLAYERS || !g_SpotOn || !get_pcvar_num(p_Spot) || is_user_bot(id))
		return -1

	// not in the world yet: the place it came with stays
	if(g_Spotted[id])
	{
		for(new i;i < 4;i++)
			at[i] = g_SpotTo[id][i]
		return 1
	}
	if(!g_Seen[id])
		return -1
	if(!is_user_connected(id) || !is_user_alive(id) || pev(id,pev_iuser1) || g_Go[id] || g_Came[id] || riding(id) || coming(id))
		return 0

	new Float:p[3],Float:angles[3]
	pev(id,pev_origin,p)
	pev(id,pev_angles,angles)
	mech_spot(id,p)
	at[0] = p[0]
	at[1] = p[1]
	at[2] = p[2]
	at[3] = angles[1]
	return 1
}

// a mech's pilot (ARP_H9Mech) leaves from where he would climb out, beside the mech, which stands where he sat
mech_spot(id,Float:p[3])
{
	if(callfunc_begin("H9Mech_LeaveSpot","ARP_H9Mech.amxx") != 1)
		return
	new out[3]
	callfunc_push_int(id)
	callfunc_push_array(out,3,true)
	if(callfunc_end() == 1)
	{
		p[0] = Float:out[0]
		p[1] = Float:out[1]
		p[2] = Float:out[2]
	}
}

// ---------------------------------------------------------------------------------------------------------------------- coming into play

// TS's first ResetHUD for him comes with its InitHUD, which makes the joiner a spectator: from then on alive means in the world
public EventHud(id)
{
	if(id >= 1 && id <= MAX_PLAYERS)
		g_Seen[id] = true
}

public EventAward()
{
	new id = read_data(1)
	if(id >= 1 && id <= MAX_PLAYERS)
		g_Award[id] = read_data(2)
}

// A roleplay map by its name (ARP_Core's H9_RoleplayMap)
bool:roleplay_map()
{
	new map[64]
	get_mapname(map,charsmax(map))
	return equali(map,"rp_",3) || equali(map,"tsrp_",5) || containi(map,"_rp_") != -1 || containi(map,"_tsrp_") != -1
}

// ARP_H9Central plays this map on the central database: it holds a loaded player at its character screen and says when a character is in play
bool:central_holds()
{
	if(is_plugin_loaded("ARP_H9Central.amxx",true) < 0 || callfunc_begin("H9Central_State","ARP_H9Central.amxx") != 1)
		return false
	return callfunc_end() == 1
}

// msscript holds every player a spectator until he has a character (its spawngate.cpp) and brings him into play itself: a "respawn" from here would
// get past that hold
bool:ms_gates()
{
	if(!cvar_exists("msscript_central"))
		return false
	new mode[16]
	if(cvar_exists("msscript_mode"))
		get_cvar_string("msscript_mode",mode,charsmax(mode))
	return !equali(mode,"off")
}

// His character has come into play: in the world already (it was loaded again), he stays where he stands; else he comes out at its place as he comes
// into the world, and with arp_h9_autospawn he is brought into it
arrive(id)
{
	if(g_Seen[id] && is_user_alive(id) && !pev(id,pev_iuser1))
	{
		g_Spotted[id] = false
		place_now(id)
	}
	else if(!ms_gates())
		wake_begin(id)
}

wake_begin(id)
{
	if(!g_Kind || !get_pcvar_num(p_Auto) || is_user_bot(id))
		return

	g_Wake[id] = true
	g_WakeSince[id] = get_gametime()
	g_ShutAt[id] = 0.0
	wake_step(id)
}

// TS's own "respawn", the command Fire sends: it takes a spectator into play once his respawn gate has passed and says nothing before. His welcome window
// and weapon menu go (H9Go "aboard", reTS cl_dll\h9_travel.cpp). He is put where he comes out in the same frame
wake_step(id)
{
	new Float:now = get_gametime()
	if(!is_user_connected(id) || now - g_WakeSince[id] > WAKE_GIVE || !get_pcvar_num(p_Auto))
	{
		g_Wake[id] = false
		return
	}
	if(!g_Seen[id])
		return
	if(!pev(id,pev_iuser1))
	{
		// in the world by Fire or by another plugin; dead and no spectator yet: TS's view of his death, a spectator next
		if(is_user_alive(id))
		{
			g_Wake[id] = false
			place_now(id)
		}
		return
	}
	// a round-based mode holds him until the next round (TSPAward 1); a ship brings its own people into play (ARP_H9Ships)
	if(g_Award[id] == 1 || riding(id) || coming(id))
	{
		g_Wake[id] = false
		return
	}
	if(now >= g_ShutAt[id])
	{
		g_ShutAt[id] = now + SHUT_EVERY
		go_message(id,"aboard","")
	}
	engclient_cmd(id,"respawn")
	if(!is_user_alive(id) || pev(id,pev_iuser1))
		return

	g_Wake[id] = false
	go_message(id,"aboard","")
	place_now(id)
}

// He has just come into the world, or his character has come into play while he is in it: out at the gate's [arrive] spot when he is back from an adventure
// through it, else where this character left this map. Nothing while a ship brings him or the gate takes him
place_now(id)
{
	if(g_Came[id])
	{
		g_Came[id] = false
		g_Spotted[id] = false
		if(!riding(id))
			put_arrive(id)
		return
	}
	if(!g_Spotted[id])
		return

	g_Spotted[id] = false
	if(g_Go[id] || riding(id) || coming(id) || !get_pcvar_num(p_Spot))
		return

	new Float:p[3],Float:angles[3]
	p[0] = g_SpotTo[id][0]
	p[1] = g_SpotTo[id][1]
	p[2] = g_SpotTo[id][2]
	if(!spot_fits(id,p))
		return

	engfunc(EngFunc_SetOrigin,id,p)
	set_pev(id,pev_velocity,Float:{0.0,0.0,0.0})
	set_pev(id,pev_basevelocity,Float:{0.0,0.0,0.0})
	angles[1] = g_SpotTo[id][3]
	set_pev(id,pev_angles,angles)
	set_pev(id,pev_v_angle,angles)
	set_pev(id,pev_fixangle,1)
}

// A place he can come out at: his body fits there (not in a wall, not out of the world), his head is not under water nor his feet in slime or lava, and
// there is ground under him (not the void, nor the air where a ship stood that has gone)
bool:spot_fits(id,const Float:p[3])
{
	new tr = create_tr2(),Float:at[3],Float:far,bool:ok,c
	engfunc(EngFunc_TraceHull,p,p,IGNORE_MONSTERS,HULL_HUMAN,id,tr)
	ok = !get_tr2(tr,TR_StartSolid) && !get_tr2(tr,TR_AllSolid)
	if(ok)
	{
		at[0] = p[0]
		at[1] = p[1]
		at[2] = p[2] + SPOT_EYE
		c = engfunc(EngFunc_PointContents,at)
		ok = c != CONTENTS_WATER && c != CONTENTS_SLIME && c != CONTENTS_LAVA && c != CONTENTS_SOLID && c != CONTENTS_SKY
		at[2] = p[2] - SPOT_FEET + 4.0
		c = engfunc(EngFunc_PointContents,at)
		ok = ok && c != CONTENTS_SLIME && c != CONTENTS_LAVA
	}
	if(ok)
	{
		at[2] = p[2] - SPOT_GROUND
		engfunc(EngFunc_TraceHull,p,at,IGNORE_MONSTERS,HULL_HUMAN,id,tr)
		get_tr2(tr,TR_flFraction,far)
		ok = far < 1.0
		if(ok)
		{
			get_tr2(tr,TR_vecEndPos,at)
			at[2] -= SPOT_FEET + 2.0
			ok = engfunc(EngFunc_PointContents,at) != CONTENTS_SKY
		}
	}
	free_tr2(tr)
	return ok
}

// The "respawn" command (Fire, or msscript's): who was a spectator as it came and is in the world after it is put where he comes out, in this frame
public CmdBefore(id)
{
	if(id >= 1 && id <= MAX_PLAYERS && (g_Spotted[id] || g_Came[id]))
		g_WasOut[id] = pev(id,pev_iuser1) != 0 && is_respawn()
	return FMRES_IGNORED
}

public CmdAfter(id)
{
	if(id < 1 || id > MAX_PLAYERS || !g_WasOut[id])
		return FMRES_IGNORED

	g_WasOut[id] = false
	if(g_Seen[id] && is_user_alive(id) && !pev(id,pev_iuser1))
	{
		g_Wake[id] = false
		place_now(id)
	}
	return FMRES_IGNORED
}

bool:is_respawn()
{
	new cmd[8]
	read_argv(0,cmd,charsmax(cmd))
	return equali(cmd,"respawn") != 0
}

// Those brought into play; and whoever has a place to come out at and came into the world by a way the command above does not see
public PlaceTick()
{
	new Float:now = get_gametime()
	for(new id = 1;id <= MAX_PLAYERS;id++)
	{
		if(g_Wake[id])
			wake_step(id)
		if(!g_Spotted[id])
			continue
		if(!is_user_connected(id) || now - g_SpotSince[id] > CAME_GIVE)
		{
			g_Spotted[id] = false
			continue
		}
		if(g_Seen[id] && is_user_alive(id) && !pev(id,pev_iuser1))
			place_now(id)
	}
}

// He is alive and has been placed by the game: he comes out at the gate
public CameTick()
{
	new Float:now = get_gametime()
	for(new id = 1;id <= MAX_PLAYERS;id++)
	{
		if(!g_Came[id])
			continue
		if(!is_user_connected(id) || now - g_CameSince[id] > CAME_GIVE)
		{
			g_Came[id] = false
			continue
		}
		if(now < g_CameWake[id] || !g_Seen[id] || !is_user_alive(id) || pev(id,pev_iuser1))
			continue

		g_Came[id] = false
		if(!riding(id))
			put_arrive(id)
	}
}

put_arrive(id)
{
	new Float:zero[3]
	engfunc(EngFunc_SetOrigin,id,g_ArriveAt)
	set_pev(id,pev_velocity,zero)
	set_pev(id,pev_v_angle,zero)
	new Float:angles[3]
	angles[1] = g_ArriveAngle
	set_pev(id,pev_angles,angles)
	set_pev(id,pev_fixangle,1)
	beam_flash(id)
}
