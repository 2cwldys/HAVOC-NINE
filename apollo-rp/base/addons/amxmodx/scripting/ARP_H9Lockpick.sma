#include <amxmodx>
#include <amxmisc>
#include <fakemeta>
#include <hamsandwich>
#include <ApolloRP>
#include <ApolloRP_Items>
#include <ApolloRP_H9Cfg>
#include <ApolloRP_H9Wanted>
#include <h9_vgui>

// H9: ARP_H9Lockpick -- the Electronic Lockpick (arp_h9_elockpick 1; docs\APOLLO_RP.txt), an item the Black Market sells for arp_h9_elockpick_price (ARP_NPCs).
//
// Used while looking at a door within reach, it drills the lock for arp_h9_elockpick_time seconds: a bar fills (h9_vgui, the slot "lockpick.bar", the look of the
// transporter's countdown in ARP_H9Logout), sparks fly from the lock and the sounds of a mech's repair play (ARP_H9Mech). Moving away, being hurt or dying stops it,
// and he keeps the item. When the bar is full the door opens with a loud clang and the item is used up.
//
// ANY DOOR: whatever is a func_door or a func_door_rotating of the map, an Apollo RP property's, a faction's, a jail cell's, a siege gate, a ship's door. It opens as
// arp_opendoor opens one (ARP_H9Central): the door's master, the name of its lock, is taken off for the one use and put back after it, and the door is used as the
// core uses one (force_use). Its own movement, sounds, wait and targets are the map's; Apollo RP's lock of the property stays as it was, so the door locks again when it
// shuts. The other doors of the same name (the other half of a double door, a gate in two parts) open with it. A door that is open or moving already is not drilled.
//
// THE CRIME: when the door opens, the faction that holds the town he stands in wants him with arp_h9_elockpick_stars stars (4) at least, with the bounty they take
// (ARP_H9Wanted, H9Wanted_StarsCrime). Outside every town, in a town the Proletarians hold, or with arp_h9_wanted 0, nobody puts a bounty on him; the server's log
// has the forcing either way.

#define TASK_TICK 48420
#define TICK 0.2
#define REACH 96.0              // how far from his eyes the door may be
#define MOVE 32.0               // units he may move while he drills (ARP_H9Mech's MX_REP_MOVE)

// What a door keeps in its private data (ARP_H9Central): where it stands (0 open, 1 shut, 2 opening, 3 shutting) and its master, the name of its lock
#define PD_DOOR_STATE  28
#define PD_DOOR_MASTER 59
#define DOOR_SHUT 1

// the sounds of a mech's repair (ARP_H9Mech's g_RepSnd and SND_HAMMER), and the clang
new const g_Snd[][] = {"buttons/spark1.wav","buttons/spark3.wav","buttons/spark4.wav","buttons/spark5.wav","buttons/spark6.wav","items/9mmclip1.wav","buttons/lever1.wav","debris/metal2.wav","debris/metal4.wav"}
new bool:g_SndOk[sizeof g_Snd]
#define SND_HAMMER "ambience/hammer.wav"
new const g_Clang[][] = {"debris/bustmetal1.wav","debris/bustmetal2.wav","doors/doorstop2.wav"}
new bool:g_SndHammer
new g_SndClang = -1
new g_SprSmoke

new p_On,p_Time,p_Stars

new g_Door[MAX_PLAYERS + 1]                // the door he drills; 0: none
new g_ItemOf[MAX_PLAYERS + 1]
new Float:g_From[MAX_PLAYERS + 1][3]
new Float:g_Point[MAX_PLAYERS + 1][3]      // where on the door the sparks fly
new Float:g_Start[MAX_PLAYERS + 1]
new Float:g_End[MAX_PLAYERS + 1]
new Float:g_Hp[MAX_PLAYERS + 1]
new g_Left[MAX_PLAYERS + 1]
new g_Busy                                 // how many drill

public plugin_precache()
{
	h9vgui_precache()

	if(!h9_cfg_num("arp_h9_elockpick",0))
		return

	for(new i;i < sizeof g_Snd;i++)
		g_SndOk[i] = lp_sound(g_Snd[i])
	g_SndHammer = lp_sound(SND_HAMMER)
	for(new i;i < sizeof g_Clang && g_SndClang < 0;i++)
		if(lp_sound(g_Clang[i]))
			g_SndClang = i
	if(file_exists("sprites/h9_rocket_smoke.spr",true))
		g_SprSmoke = precache_model("sprites/h9_rocket_smoke.spr")
}

bool:lp_sound(const sample[])
{
	new path[96]
	formatex(path,95,"sound/%s",sample)
	if(!file_exists(path,true))
		return false

	precache_sound(sample)
	return true
}

public plugin_init()
{
	register_plugin("ARP - H9 Lockpick","1.0","HAVOC 9")

	p_On = register_cvar("arp_h9_elockpick","0")
	// the price is ARP_NPCs': it reads arp_h9_elockpick_price wherever the item is sold
	register_cvar("arp_h9_elockpick_price","100000")
	p_Time = register_cvar("arp_h9_elockpick_time","10")
	p_Stars = register_cvar("arp_h9_elockpick_stars","4")

	RegisterHam(Ham_TakeDamage,"player","Hurt",1)
	h9vgui_init("lockpick")
}

public ARP_Init()
	ARP_RegisterPlugin("H9 Lockpick","1.0","HAVOC 9","The Electronic Lockpick: forces open any door")

public ARP_Error(const Reason[])
	pause("d")

public ARP_RegisterItems()
{
	if(h9_cfg_num("arp_h9_elockpick",0))
		ARP_RegisterItem("Electronic Lockpick","_ElectronicLockpick","Forces open any door you look at: hold still while it drills. Used up when the door opens. A crime in a town: four stars. Highly illegal.",0)
}

public client_disconnected(id)
	if(g_Door[id])
		lp_end(id)

// ---------------------------------------------------------------------------------------------------------------------- the item

// the item's handler: the core calls it when the player uses one
public _ElectronicLockpick(id,item)
{
	if(!is_user_alive(id))
		return

	if(!get_pcvar_num(p_On))
	{
		ARP_ClientPrint(id,"The Electronic Lockpick does not work here.")
		return
	}
	if(g_Door[id])
	{
		ARP_ClientPrint(id,"You are drilling a lock already.")
		return
	}

	new Float:point[3],door = lp_aim(id,point)
	if(!door)
	{
		ARP_ClientPrint(id,"Look at a door, close to it, and use the Electronic Lockpick.")
		return
	}

	switch(get_pdata_int(door,PD_DOOR_STATE))
	{
		case DOOR_SHUT: {}
		case 0:
		{
			ARP_ClientPrint(id,"That door stands open already.")
			return
		}
		default:
		{
			ARP_ClientPrint(id,"That door is moving: try again when it stands still.")
			return
		}
	}

	new secs = clamp(get_pcvar_num(p_Time),0,120)
	g_Door[id] = door
	g_ItemOf[id] = item
	pev(id,pev_origin,g_From[id])
	g_Point[id] = point
	g_Start[id] = get_gametime()
	g_End[id] = g_Start[id] + float(secs)
	pev(id,pev_health,g_Hp[id])
	g_Left[id] = -1
	if(!g_Busy++)
		set_task(TICK,"Tick",TASK_TICK,_,_,"b")

	if(!secs)
	{
		lp_done(id)
		return
	}

	if(g_SndHammer)
		emit_sound(id,CHAN_BODY,SND_HAMMER,0.6,ATTN_NORM,0,PITCH_NORM)
	ARP_ClientPrint(id,"You drill the lock: %d seconds. Moving away or getting hurt stops it.",secs)
	lp_tick(id,get_gametime())
}

// the door he looks at within reach, and the point of it his eyes meet; 0 for none
lp_aim(id,Float:point[3])
{
	new Float:from[3],Float:to[3],Float:ofs[3],Float:ang[3]
	pev(id,pev_origin,from)
	pev(id,pev_view_ofs,ofs)
	pev(id,pev_v_angle,ang)
	engfunc(EngFunc_MakeVectors,ang)
	global_get(glb_v_forward,to)
	for(new i;i < 3;i++)
	{
		from[i] += ofs[i]
		to[i] = from[i] + to[i] * REACH
	}
	engfunc(EngFunc_TraceLine,from,to,0,id,0)
	new ent = get_tr2(0,TR_pHit)
	if(!lp_is_door(ent))
		return 0

	get_tr2(0,TR_vecEndPos,point)
	return ent
}

bool:lp_is_door(ent)
{
	new cls[24]
	if(ent <= MAX_PLAYERS || !pev_valid(ent))
		return false

	pev(ent,pev_classname,cls,charsmax(cls))
	return equal(cls,"func_door") || equal(cls,"func_door_rotating")
}

public Tick()
{
	new Float:now = get_gametime()
	for(new id = 1;id <= MAX_PLAYERS;id++)
		if(g_Door[id])
			lp_tick(id,now)
}

// every tick of the drilling: what stops it, the bar, the sparks and the sounds
lp_tick(id,Float:now)
{
	if(!is_user_alive(id))
	{
		lp_stop(id,"")
		return
	}

	new door = g_Door[id]
	if(!pev_valid(door) || get_pdata_int(door,PD_DOOR_STATE) != DOOR_SHUT)
	{
		lp_stop(id,"The door moved^nYou keep the lockpick")
		return
	}
	if(!g_ItemOf[id] || ARP_GetUserItemNum(id,g_ItemOf[id]) < 1)
	{
		lp_stop(id,"You have no lockpick now")
		return
	}

	new Float:at[3],Float:hp
	pev(id,pev_origin,at)
	if(get_distance_f(at,g_From[id]) > MOVE)
	{
		lp_stop(id,"You moved away^nYou keep the lockpick")
		return
	}
	// msscript's monsters take health without the game's damage
	pev(id,pev_health,hp)
	if(hp < g_Hp[id])
	{
		lp_stop(id,"You were hurt^nYou keep the lockpick")
		return
	}
	g_Hp[id] = hp

	if(now >= g_End[id])
	{
		lp_done(id)
		return
	}

	new left = floatround(g_End[id] - now,floatround_ceil),secs = max(floatround(g_End[id] - g_Start[id]),1)
	if(left != g_Left[id])
	{
		g_Left[id] = left
		new text[96]
		formatex(text,95,"Drilling the lock: %d s^nHold still",left)
		h9vgui_notice_bar(id,"lockpick.bar",text,(secs - left) * 1000 / secs,1.6,200,160,255,-1.0,0.3)
	}

	// the drill on the lock: sparks about the point, now and then a little smoke and a sound
	new Float:p[3]
	p[0] = g_Point[id][0] + random_float(-3.0,3.0)
	p[1] = g_Point[id][1] + random_float(-3.0,3.0)
	p[2] = g_Point[id][2] + random_float(-3.0,3.0)
	message_begin_f(MSG_PVS,SVC_TEMPENTITY,p)
	write_byte(TE_SPARKS)
	write_coord_f(p[0])
	write_coord_f(p[1])
	write_coord_f(p[2])
	message_end()
	if(g_SprSmoke && !random(4))
	{
		message_begin_f(MSG_PVS,SVC_TEMPENTITY,p)
		write_byte(TE_SPRITE)
		write_coord_f(p[0])
		write_coord_f(p[1])
		write_coord_f(p[2])
		write_short(g_SprSmoke)
		write_byte(3)
		write_byte(90)
		message_end()
	}

	if(!random(2))
	{
		new pick[sizeof g_Snd],n
		for(new i;i < sizeof g_Snd;i++)
			if(g_SndOk[i])
				pick[n++] = i
		if(n)
			engfunc(EngFunc_EmitAmbientSound,0,p,g_Snd[pick[random(n)]],0.8,ATTN_NORM,0,random_num(92,108))
	}
}

// the game's own damage stops it at once
public Hurt(id,inflictor,attacker,Float:damage,bits)
{
	if(id >= 1 && id <= MAX_PLAYERS && g_Door[id] && damage > 0.0)
		lp_stop(id,"You were hurt^nYou keep the lockpick")

	return HAM_IGNORED
}

// the drilling ends, done or not
lp_end(id)
{
	if(g_SndHammer && is_user_connected(id))
		emit_sound(id,CHAN_BODY,SND_HAMMER,0.0,ATTN_NORM,SND_STOP,PITCH_NORM)
	g_Door[id] = 0
	g_ItemOf[id] = 0
	if(g_Busy > 0 && !--g_Busy)
		remove_task(TASK_TICK)
}

// it stops: the item stays his, the door shut
lp_stop(id,const why[])
{
	lp_end(id)
	if(why[0] && is_user_connected(id))
	{
		h9vgui_notice_bar(id,"lockpick.bar",why,0,2.5,255,120,100,-1.0,0.3)
		ARP_ClientPrint(id,"The drilling stopped. You keep the Electronic Lockpick.")
	}
}

// done: the door opens, the item is used up, and the town's holder wants him
lp_done(id)
{
	new door = g_Door[id],item = g_ItemOf[id],Float:p[3]
	p = g_Point[id]
	lp_end(id)

	if(!is_user_alive(id) || !pev_valid(door) || get_pdata_int(door,PD_DOOR_STATE) != DOOR_SHUT)
		return
	if(!item || ARP_GetUserItemNum(id,item) < 1)
	{
		ARP_ClientPrint(id,"You have no Electronic Lockpick now.")
		return
	}

	new name[33],other[33],n = lp_open(id,door)
	pev(door,pev_targetname,name,32)
	for(new e = MAX_PLAYERS;name[0] && (e = engfunc(EngFunc_FindEntityByString,e,"targetname",name)) > 0;)
		if(e != door && lp_is_door(e) && get_pdata_int(e,PD_DOOR_STATE) == DOOR_SHUT)
		{
			pev(e,pev_targetname,other,32)
			if(equal(other,name))
				n += lp_open(id,e)
		}

	if(get_pdata_int(door,PD_DOOR_STATE) == DOOR_SHUT)
	{
		// the door did not take the use: nothing was forced
		h9vgui_notice_bar(id,"lockpick.bar","The door would not move^nYou keep the lockpick",0,3.0,255,120,100,-1.0,0.3)
		ARP_ClientPrint(id,"The lock gave, but the door would not move. You keep the Electronic Lockpick.")
		return
	}

	ARP_SetUserItemNum(id,item,ARP_GetUserItemNum(id,item) - 1)

	if(g_SndClang >= 0)
		engfunc(EngFunc_EmitAmbientSound,0,p,g_Clang[g_SndClang],1.0,ATTN_NORM,0,random_num(90,100))
	message_begin_f(MSG_PVS,SVC_TEMPENTITY,p)
	write_byte(TE_SPARKS)
	write_coord_f(p[0])
	write_coord_f(p[1])
	write_coord_f(p[2])
	message_end()

	h9vgui_notice_bar(id,"lockpick.bar","The lock is broken^nThe door opens",1000,3.0,150,220,150,-1.0,0.3)
	ARP_ClientPrint(id,"The lock is broken and the door opens. The Electronic Lockpick is used up.")

	new side = h9_crime_stars(id,clamp(get_pcvar_num(p_Stars),1,5)),who[33],auth[36]
	get_user_name(id,who,32)
	get_user_authid(id,auth,35)
	log_amx("[ARP_H9Lockpick] %s (%s) forced the door %d ^"%s^" (%d in all); %s",who,auth,door,name,n,side ? "the town's holder wants him for it" : "nobody wants him for it (no town, a Proletarian town, or no bounties)")
}

// One door opens, as arp_opendoor opens one: its master is taken off for the one use and is back after it
lp_open(id,door)
{
	new master = get_pdata_int(door,PD_DOOR_MASTER)
	set_pdata_int(door,PD_DOOR_MASTER,0)
	force_use(id,door)
	set_pdata_int(door,PD_DOOR_MASTER,master)

	return 1
}
