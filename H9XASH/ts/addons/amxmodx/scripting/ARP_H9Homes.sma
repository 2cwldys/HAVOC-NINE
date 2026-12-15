#include <amxmodx>
#include <amxmisc>
#include <fakemeta>
#include <ApolloRP>
#include <ApolloRP_Items>
#include <ApolloRP_Properties>
#include <ApolloRP_H9Cfg>
#include <ApolloRP_H9Box>

// H9: ARP_H9Homes -- a storage container in every owned property (arp_h9_homes 1; needs ARP_Inventory and ARP's SQLite database).
//
// WHERE: configs/arp/maps/<map>/storage.ini has a place in each property of the map. export-map\homespots.mjs finds them; nobody sets them by hand. A property has its
// container for as long as somebody owns it.
//
// NOBODY'S PROPERTY (arp_h9_homes_unowned 1): when the property has no owner (the tax took it back, its owner was killed for good, it was sold) and something is still in
// its container, the container stays and is open to everybody, until it is empty. Then it goes, until the property has an owner again. Whoever buys it finds what is left.
//
// BREAKING IN (arp_h9_homes_raid 1, the owner 2026-12-15): whoever gets into the building (an open door, a lockpick) can open the container and take from it, as a key
// holder can. With arp_h9_homes_raid_online 1 only while its owner is on the server; else it is locked to all but key holders. With arp_h9_homes_raid_alarm 1 the owner
// and the key holders who are on the server are told when somebody without a key opens it (once in 30 seconds a container).
//
// WHO: the property's owner and everybody with a key to it (ARP_H9_PropertyKey). The use key opens it, beside the player's own inventory.
//
// WHAT IS IN IT stays in it until somebody takes it out: over restarts, and when the property is sold or taken back. The next owner finds it there. The contents are in
// the table arp_h9_homes, by the items' names. Each move is written at once, in one step with the player who made it (ApolloRP_H9Store.inc), so a server that dies in between
// neither doubles nor loses anything. The container in the world is filled from memory and holds nothing of its own.
//
// An item this map does not have (its plugin is not loaded) is kept on a cell from HOME_PARK up, where no window shows it, until it is back.

#pragma dynamic 16384

#define ST_WHO "homes"
#include <ApolloRP_H9Store>

#define HOME_MAX 256
#define HOME_NAME 66
#define HOME_PARK 1000
#define HOME_MODEL "models/h9/homebox.mdl"
#define HOME_LID 0.6         // seconds its lid takes
#define HOME_HALF_WIDE 26.0
#define HOME_HALF_DEEP 14.0
#define HOME_HIGH 30.0
// The container seen by whoever has a key (the owner, 2026-12-15): the adventure gate's violet field over it, animated, a purple glow on the box and
// its light (arp_h9_homes_glow). Nobody else is sent any of it, so a stash does not show itself to thieves
#define GLOW_SPR "sprites/h9_beam.spr"     // ARP_H9Beam's light, the gate's field (ARP_H9Gate)
#define GLOW_FRAMES 12
#define GLOW_UP 34.0                       // the field's middle over the container's underside
#define GLOW_SCALE 0.35
#define GLOW_NEAR 1400.0                   // its light is sent to a key holder this near
#define GLOW_MAGIC 0x48394847              // pev iuser2 of a field
#define GLOW_ENTS 4096

enum { LID_SHUT = 0, LID_OPENS, LID_OPEN, LID_SHUTS }

enum _:ROW
{
	R_HOME,                  // the place in g_Name
	R_CELL,
	R_ITEM[33],
	R_NUM
}

native ARP_PropertyNum()

new p_On
new p_Slots
new p_Unowned
new p_Raid
new p_RaidOnline
new p_RaidAlarm
new Float:g_AlarmAt[HOME_MAX]
new p_Central

new g_Num
new g_Name[HOME_MAX][HOME_NAME]          // the property's internal name
new Float:g_At[HOME_MAX][3]
new g_Yaw[HOME_MAX]
new g_Prop[HOME_MAX]                     // its number in the core, 0: the core has no such property
new g_Ent[HOME_MAX]
new bool:g_Solid[HOME_MAX]
new g_Lid[HOME_MAX]
new Float:g_LidAt[HOME_MAX]
new bool:g_Again[HOME_MAX]               // a write of it failed

new Array:g_Rows                         // ROW
new bool:g_Model
new bool:g_Up
new g_Map[64]
new g_MapQ[132]
new g_Menu[MAX_PLAYERS + 1]              // the home his menu is about, -1 for none
new p_Glow
new bool:g_GlowSpr                       // GLOW_SPR precached
new g_Fx[HOME_MAX]                       // the field over a container
new g_HomeOf[GLOW_ENTS]                  // entity number -> its home + 1, for containers and fields
new bool:g_Sees[MAX_PLAYERS + 1][HOME_MAX] // he has a key to that home: he sees its glow
new g_GlowFrame

public plugin_natives()
{
	set_module_filter("ModuleFilter")
	set_native_filter("NativeFilter")
}

public ModuleFilter(const library[])
	return equal(library,"arp_inventory") ? PLUGIN_HANDLED : PLUGIN_CONTINUE

public NativeFilter(const name[],index,trap)
	return (!trap && equal(name,"ARP_Box",7)) ? PLUGIN_HANDLED : PLUGIN_CONTINUE

public plugin_precache()
{
	if(!h9_cfg_num("arp_h9_homes",0))
		return

	get_mapname(g_Map,charsmax(g_Map))
	st_quote(g_MapQ,charsmax(g_MapQ),g_Map)
	places_read()
	if(!g_Num)
		return

	g_Model = file_exists(HOME_MODEL,true) ? true : false
	if(g_Model)
		precache_model(HOME_MODEL)
	if(file_exists(GLOW_SPR,true))
	{
		precache_model(GLOW_SPR)
		g_GlowSpr = true
	}
	else
		log_amx("[ARP] homes: %s is not there: no containers",HOME_MODEL)
}

public plugin_init()
{
	register_plugin("ARP - H9 Home Storage","1.0","HAVOC 9")
	p_On = register_cvar("arp_h9_homes","0")
	p_Slots = register_cvar("arp_h9_homes_slots","48")
	// 1: a container glows violet, with the gate's field over it, for those who have a key to its property. 0: it looks as any box
	p_Glow = register_cvar("arp_h9_homes_glow","1")
	// 1: the container of a property nobody owns stays, open to everybody, while something is in it. 0: it goes with the owner, its contents kept for the next
	p_Unowned = register_cvar("arp_h9_homes_unowned","1")
	// 1: anybody who gets into the building opens its container (a break-in). 0: only key holders
	p_Raid = register_cvar("arp_h9_homes_raid","0")
	// 1: a break-in only while the property's owner is on the server. 0: at any time
	p_RaidOnline = register_cvar("arp_h9_homes_raid_online","1")
	// 1: the owner and the key holders on the server are told when somebody without a key opens it. 0 (the default): nobody is told
	p_RaidAlarm = register_cvar("arp_h9_homes_raid_alarm","0")
	register_srvcmd("arp_h9_homes_list","CmdList")
	arrayset(g_Menu,-1,sizeof(g_Menu))
	st_order()

	ARP_RegisterEvent("Player_Ready","EventReady")
	ARP_RegisterEvent("Player_Save","EventSave")

	if(g_Num && g_Model)
	{
		set_task(2.0,"Begin",0,"",0,"b")
		set_task(0.5,"Tick",1,"",0,"b")
		set_task(0.1,"GlowFrame",2,"",0,"b")
		set_task(0.5,"GlowWho",3,"",0,"b")
		register_forward(FM_AddToFullPack,"GlowPack",0)
		register_forward(FM_AddToFullPack,"GlowPackPost",1)
	}
}

places_read()
{
	new dir[96],path[200],line[160],at[3][16],yaw[8]
	get_configsdir(dir,charsmax(dir))
	formatex(path,charsmax(path),"%s/arp/maps/%s/storage.ini",dir,g_Map)

	new f = fopen(path,"rt")
	if(!f)
		return

	while(g_Num < HOME_MAX && fgets(f,line,charsmax(line)))
	{
		trim(line)
		if(line[0] != '"' || parse(line,g_Name[g_Num],HOME_NAME - 1,at[0],15,at[1],15,at[2],15,yaw,7) < 5)
			continue
		for(new k;k < 3;k++)
			g_At[g_Num][k] = str_to_float(at[k])
		g_Yaw[g_Num++] = str_to_num(yaw)
	}
	if(g_Num == HOME_MAX)
		log_amx("[ARP] homes: %s has more than %d places: the rest is left out",path,HOME_MAX)
	fclose(f)
}

// ---------------------------------------------------------------------------------------------------------------------- the contents

// Once the core has its items and properties
public Begin()
{
	if(!get_pcvar_num(p_On) || ARP_PropertyNum() < 1 || !ARP_ValidItemId(1))
		return

	remove_task(0)
	if(!LibraryExists("arp_inventory",LibType_Library))
	{
		log_amx("[ARP] homes: ARP_Inventory is not loaded: no containers")
		return
	}

	new Handle:conn
	if(!st_open(conn) || !contents_read(conn))
		log_amx("[ARP] homes: no containers: %s",g_StErr)
	else
		g_Up = true
	if(conn != Empty_Handle)
		SQL_FreeHandle(conn)
	if(!g_Up)
		return

	p_Central = cvar_exists("arp_h9_central") ? get_cvar_pointer("arp_h9_central") : 0
	for(new h;h < g_Num;h++)
	{
		g_Prop[h] = ARP_PropertyMatch(_,_,g_Name[h])
		home_sort(h)
	}
	for(new id = 1;id <= MAX_PLAYERS;id++)
		if(is_user_connected(id) && !g_StKnown[id] && ARP_PlayerReady(id))
			st_loaded(id)

	Owners()
	set_task(5.0,"Owners",2,"",0,"b")
	log_amx("[ARP] homes: %d places on %s, %d stacks stored",g_Num,g_Map,ArraySize(g_Rows))
}

bool:contents_read(Handle:conn)
{
	new query[256],name[HOME_NAME],row[ROW]
	g_Rows = ArrayCreate(ROW)

	new Handle:q = st_now(conn,"CREATE TABLE IF NOT EXISTS arp_h9_homes (map TEXT NOT NULL,home TEXT NOT NULL,cell INTEGER NOT NULL,item TEXT NOT NULL,num INTEGER NOT NULL,PRIMARY KEY(map,home,cell))")
	if(q == Empty_Handle)
		return false
	SQL_FreeHandle(q)

	formatex(query,charsmax(query),"SELECT home,cell,item,num FROM arp_h9_homes WHERE map='%s' AND num>0 ORDER BY home,cell",g_MapQ)
	q = st_now(conn,query)
	if(q == Empty_Handle)
		return false
	while(SQL_MoreResults(q))
	{
		SQL_ReadResult(q,0,name,charsmax(name))
		row[R_HOME] = home_named(name)
		row[R_CELL] = SQL_ReadResult(q,1)
		SQL_ReadResult(q,2,row[R_ITEM],32)
		row[R_NUM] = SQL_ReadResult(q,3)
		// one whose property the map no longer has stays in the table
		if(row[R_HOME] >= 0)
			ArrayPushArray(g_Rows,row)
		SQL_NextRow(q)
	}
	SQL_FreeHandle(q)

	return true
}

home_named(const name[])
{
	for(new h;h < g_Num;h++)
		if(equali(g_Name[h],name))
			return h

	return -1
}

item_named(const name[])
	return max(0,ARP_ItemByKey(name))

row_at(h,cell)
{
	for(new r = ArraySize(g_Rows) - 1;r >= 0;r--)
		if(ArrayGetCell(g_Rows,r,R_HOME) == h && ArrayGetCell(g_Rows,r,R_CELL) == cell)
			return r

	return -1
}

cells()
	return clamp(get_pcvar_num(p_Slots),1,256)

// The items this map has go into cells, the others onto parked ones
home_sort(h)
{
	new row[ROW],bool:moved
	for(new r = ArraySize(g_Rows) - 1;r >= 0;r--)
	{
		ArrayGetArray(g_Rows,r,row)
		if(row[R_HOME] != h)
			continue

		new bool:known = item_named(row[R_ITEM]) > 0,to = -1
		if(known == (row[R_CELL] < HOME_PARK))
			continue

		if(!known)
			for(to = HOME_PARK;row_at(h,to) >= 0;)
				to++
		else
			for(new c;c < cells() && to < 0;c++)
				if(row_at(h,c) < 0)
					to = c
		if(to < 0)
			continue

		ArraySetCell(g_Rows,r,to,R_CELL)
		moved = true
	}
	if(moved)
		home_write(h)
}

// Everything in a home, written whole
home_write(h)
{
	new home[140],row[ROW],item[68]
	st_quote(home,charsmax(home),g_Name[h])

	g_Again[h] = false
	st_begin()
	st_touch(h)
	st_add("DELETE FROM arp_h9_homes WHERE map='%s' AND home='%s';",g_MapQ,home)
	for(new r = ArraySize(g_Rows) - 1;r >= 0;r--)
	{
		ArrayGetArray(g_Rows,r,row)
		if(row[R_HOME] != h)
			continue
		st_quote(item,charsmax(item),row[R_ITEM])
		st_add("INSERT INTO arp_h9_homes (map,home,cell,item,num) VALUES ('%s','%s',%d,'%s',%d);",g_MapQ,home,row[R_CELL],item,row[R_NUM])
	}
	st_commit()
}

// ApolloRP_H9Store.inc: a change with this home in it was not written
stock st_mark(num)
	if(num >= 0 && num < g_Num)
		g_Again[num] = true

// What a failed write left, one home or player at a time
retry()
{
	static next
	new now = get_systime()
	if(g_StOut || now < next)
		return

	for(new h;h < g_Num;h++)
		if(g_Again[h])
		{
			next = now + 5
			home_write(h)
			return
		}

	if(st_retry())
		next = now + 5
}

// ---------------------------------------------------------------------------------------------------------------------- the containers

// A property that got an owner gets its container; one that lost its owner keeps it, open to all, while something is in it (arp_h9_homes_unowned), else loses it
public Owners()
{
	new auth[36],bool:on = get_pcvar_num(p_On) != 0,bool:unowned = get_pcvar_num(p_Unowned) != 0
	for(new h;h < g_Num;h++)
	{
		auth[0] = 0
		if(g_Prop[h] && on)
			ARP_PropertyGetOwnerAuth(g_Prop[h],auth,35)

		new bool:want = auth[0] != 0 || (on && unowned && g_Prop[h] && has_stuff(h))
		if(want && !g_Ent[h])
			box_make(h)
		else if(!want && g_Ent[h])
		{
			glow_free(h)
			ARP_BoxFree(g_Ent[h])
			g_Ent[h] = 0
		}
	}
}

// something is in its container that a window shows
bool:has_stuff(h)
{
	new row[ROW]
	for(new r,n = ArraySize(g_Rows);r < n;r++)
	{
		ArrayGetArray(g_Rows,r,row)
		if(row[R_HOME] == h && row[R_CELL] < HOME_PARK && row[R_NUM] > 0)
			return true
	}
	return false
}

enum
{
	ACC_LOCKED = 0,      // no key
	ACC_AWAY,            // no key, and a break-in waits for the owner to be on the server
	ACC_KEY,             // the owner or a key holder
	ACC_NOBODY,          // nobody owns the property (arp_h9_homes_unowned 1)
	ACC_RAID             // a break-in (arp_h9_homes_raid 1)
}

// What he may do with it. The owner is asked now, not at the last Owners()
access_of(h,id)
{
	if(!g_StKnown[id] || !g_Prop[h])
		return ACC_LOCKED
	new auth[36]
	ARP_PropertyGetOwnerAuth(g_Prop[h],auth,35)
	if(!auth[0])
		return get_pcvar_num(p_Unowned) ? ACC_NOBODY : ACC_LOCKED
	if(ARP_H9_PropertyKey(g_Prop[h],id))
		return ACC_KEY
	if(!get_pcvar_num(p_Raid))
		return ACC_LOCKED
	if(get_pcvar_num(p_RaidOnline) && !online(auth))
		return ACC_AWAY
	return ACC_RAID
}

// the player whose character key this is is on the server
bool:online(const auth[])
{
	new key[36]
	for(new id = 1;id <= MAX_PLAYERS;id++)
		if(is_user_connected(id) && !is_user_bot(id))
		{
			ARP_GetUserKey(id,key,35)
			if(equal(key,auth))
				return true
		}
	return false
}

// a break-in: the owner and the key holders on the server are told, once in 30 seconds a container
alarm(h,thief)
{
	if(!get_pcvar_num(p_RaidAlarm) || get_gametime() < g_AlarmAt[h])
		return
	g_AlarmAt[h] = get_gametime() + 30.0
	new name[33]
	ARP_PropertyGetExternalName(g_Prop[h],name,charsmax(name))
	for(new id = 1;id <= MAX_PLAYERS;id++)
		if(id != thief && is_user_connected(id) && !is_user_bot(id) && g_StKnown[id] && ARP_H9_PropertyKey(g_Prop[h],id))
		{
			client_print(id,print_chat,"[ARP] Somebody is going through the storage of %s!",name[0] ? name : "your property")
			client_print(id,print_center,"Somebody is going through your storage!")
		}
}

// he cannot open it: tells him why
bool:refused(id,acc)
{
	if(acc == ACC_AWAY)
		client_print(id,print_chat,"[ARP] It is locked: its owner is away.")
	else if(acc == ACC_LOCKED)
		client_print(id,print_chat,"[ARP] It is locked: you have no key to this property.")
	else
		return false
	return true
}

box_make(h)
{
	new name[33],key[132],row[ROW],Float:angles[3]
	ARP_PropertyGetExternalName(g_Prop[h],name,charsmax(name))
	formatex(key,charsmax(key),"home:%s:%s",g_Map,g_Name[h])

	new ent = ARP_BoxMake(name[0] ? name : "Storage",g_At[h],cells(),HOME_MODEL,key)
	if(!ent)
	{
		static said
		if(!said++)
			log_amx("[ARP] homes: no more containers can be made: %s and others have none, what is in them is kept",g_Name[h])
		return
	}

	angles[1] = float(g_Yaw[h])
	set_pev(ent,pev_angles,angles)
	set_pev(ent,pev_framerate,1.0)
	g_Ent[h] = ent
	g_Solid[h] = false
	lid(h,LID_SHUT)
	glow_make(h)

	for(new r = ArraySize(g_Rows) - 1;r >= 0;r--)
	{
		ArrayGetArray(g_Rows,r,row)
		if(row[R_HOME] == h && row[R_CELL] < HOME_PARK)
			ARP_BoxSet(ent,row[R_CELL],item_named(row[R_ITEM]),row[R_NUM])
	}
}

// ---------------------------------------------------------------------------------------------------------------------- the glow, for key holders

glow_make(h)
{
	if(g_Ent[h] > 0 && g_Ent[h] < GLOW_ENTS)
		g_HomeOf[g_Ent[h]] = h + 1
	if(!g_GlowSpr || g_Fx[h])
		return

	new ent = engfunc(EngFunc_CreateNamedEntity,engfunc(EngFunc_AllocString,"info_target"))
	if(!pev_valid(ent))
		return
	new Float:at[3]
	at[0] = g_At[h][0]
	at[1] = g_At[h][1]
	at[2] = g_At[h][2] + GLOW_UP
	engfunc(EngFunc_SetModel,ent,GLOW_SPR)
	engfunc(EngFunc_SetSize,ent,Float:{-8.0,-8.0,-8.0},Float:{8.0,8.0,8.0})
	engfunc(EngFunc_SetOrigin,ent,at)
	set_pev(ent,pev_classname,"arp_h9_homeglow")
	set_pev(ent,pev_iuser2,GLOW_MAGIC)
	set_pev(ent,pev_movetype,MOVETYPE_NONE)
	set_pev(ent,pev_solid,SOLID_NOT)
	set_pev(ent,pev_rendermode,kRenderTransAdd)
	set_pev(ent,pev_renderamt,170.0)
	set_pev(ent,pev_rendercolor,Float:{255.0,255.0,255.0})
	set_pev(ent,pev_scale,GLOW_SCALE)
	g_Fx[h] = ent
	if(ent < GLOW_ENTS)
		g_HomeOf[ent] = h + 1
}

glow_free(h)
{
	if(g_Ent[h] > 0 && g_Ent[h] < GLOW_ENTS)
		g_HomeOf[g_Ent[h]] = 0
	if(g_Fx[h])
	{
		if(g_Fx[h] < GLOW_ENTS)
			g_HomeOf[g_Fx[h]] = 0
		if(pev_valid(g_Fx[h]))
			set_pev(g_Fx[h],pev_flags,pev(g_Fx[h],pev_flags) | FL_KILLME)
		g_Fx[h] = 0
	}
	for(new id = 1;id <= MAX_PLAYERS;id++)
		g_Sees[id][h] = false
}

// Who has a key to which container, and its light to those near it
public GlowWho()
{
	// the keys are asked every 2 seconds (each is a call into the properties for every container), the light sent every half second
	static n
	new bool:keys = n++ % 4 == 0
	new bool:on = g_Up && get_pcvar_num(p_On) != 0 && get_pcvar_num(p_Glow) != 0,Float:at[3],Float:d
	for(new id = 1;id <= MAX_PLAYERS;id++)
	{
		new bool:here = on && is_user_connected(id) && !is_user_bot(id) && g_StKnown[id]
		if(here)
			pev(id,pev_origin,at)
		for(new h;h < g_Num;h++)
		{
			if(!here || !g_Ent[h])
				g_Sees[id][h] = false
			else if(keys)
				g_Sees[id][h] = g_Prop[h] && ARP_H9_PropertyKey(g_Prop[h],id)
			if(!g_Sees[id][h] || !is_user_alive(id))
				continue
			d = get_distance_f(at,g_At[h])
			if(d > GLOW_NEAR)
				continue
			// a soft violet light, as the gate's, for him alone
			message_begin(MSG_ONE_UNRELIABLE,SVC_TEMPENTITY,_,id)
			write_byte(TE_DLIGHT)
			write_coord(floatround(g_At[h][0]))
			write_coord(floatround(g_At[h][1]))
			write_coord(floatround(g_At[h][2] + 24.0))
			write_byte(9)                  // radius, in tens of units
			write_byte(150)
			write_byte(60)
			write_byte(255)
			write_byte(7)                  // tenths of a second: until the next
			write_byte(2)
			message_end()
		}
	}
}

// The fields' frames, as the gate runs its own (an env_sprite's animation does not run in this game)
public GlowFrame()
{
	g_GlowFrame = (g_GlowFrame + 1) % GLOW_FRAMES
	for(new h;h < g_Num;h++)
		if(g_Fx[h] && pev_valid(g_Fx[h]))
			set_pev(g_Fx[h],pev_frame,float(g_GlowFrame))
}

// A field goes only to those with a key to its container
public GlowPack(es,e,ent,host,hostflags,player,pSet)
{
	if(player || ent <= 0 || ent >= GLOW_ENTS || !g_HomeOf[ent] || host < 1 || host > MAX_PLAYERS)
		return FMRES_IGNORED
	new h = g_HomeOf[ent] - 1
	if(ent != g_Fx[h] || g_Sees[host][h])
		return FMRES_IGNORED
	forward_return(FMV_CELL,0)
	return FMRES_SUPERCEDE
}

// ... and the container glows violet for them alone
public GlowPackPost(es,e,ent,host,hostflags,player,pSet)
{
	if(player || ent <= 0 || ent >= GLOW_ENTS || !g_HomeOf[ent] || host < 1 || host > MAX_PLAYERS || !get_orig_retval())
		return FMRES_IGNORED
	new h = g_HomeOf[ent] - 1
	if(ent != g_Ent[h] || !g_Sees[host][h])
		return FMRES_IGNORED
	set_es(es,ES_RenderFx,kRenderFxGlowShell)
	set_es(es,ES_RenderColor,{150,60,255})
	set_es(es,ES_RenderAmt,10)
	return FMRES_IGNORED
}

home_of(ent)
{
	for(new h;h < g_Num;h++)
		if(ent > 0 && g_Ent[h] == ent)
			return h

	return -1
}

lid(h,how)
{
	g_Lid[h] = how
	g_LidAt[h] = get_gametime()
	set_pev(g_Ent[h],pev_sequence,how)
	set_pev(g_Ent[h],pev_frame,0.0)
	set_pev(g_Ent[h],pev_animtime,get_gametime())
}

// Solid once nobody stands in its place
solid(h)
{
	new Float:low[3],Float:high[3],Float:at[3],bool:turned = g_Yaw[h] % 180 == 90
	low[0] = turned ? -HOME_HALF_WIDE : -HOME_HALF_DEEP
	low[1] = turned ? -HOME_HALF_DEEP : -HOME_HALF_WIDE
	high[0] = -low[0]
	high[1] = -low[1]
	high[2] = HOME_HIGH

	for(new id = 1;id <= MAX_PLAYERS;id++)
	{
		if(!is_user_alive(id))
			continue
		pev(id,pev_origin,at)
		if(floatabs(at[0] - g_At[h][0]) < high[0] + 17.0 && floatabs(at[1] - g_At[h][1]) < high[1] + 17.0 && floatabs(at[2] - g_At[h][2]) < 72.0)
			return
	}

	set_pev(g_Ent[h],pev_solid,SOLID_BBOX)
	set_pev(g_Ent[h],pev_movetype,MOVETYPE_NONE)
	engfunc(EngFunc_SetSize,g_Ent[h],low,high)
	engfunc(EngFunc_SetOrigin,g_Ent[h],g_At[h])
	g_Solid[h] = true
}

public Tick()
{
	if(!g_Up)
		return

	new Float:now = get_gametime()
	for(new h;h < g_Num;h++)
	{
		if(!g_Ent[h])
			continue
		if(!g_Solid[h])
			solid(h)
		if(g_Lid[h] == LID_OPENS && now > g_LidAt[h] + HOME_LID)
			lid(h,LID_OPEN)
		else if(g_Lid[h] == LID_SHUTS && now > g_LidAt[h] + HOME_LID)
			lid(h,LID_SHUT)
		else if(g_Lid[h] == LID_OPEN && !ARP_BoxUsers(g_Ent[h]))
			lid(h,LID_SHUTS)
	}

	retry()
}

// ---------------------------------------------------------------------------------------------------------------------- the players

// Not when he leaves: the core saves him after that
public client_putinserver(id)
{
	st_gone(id)
	g_Menu[id] = -1
}

public EventReady(Name[],Data[],Len)
{
	#pragma unused Name,Len

	if(Data[0] >= 1 && Data[0] <= MAX_PLAYERS && is_user_connected(Data[0]))
		st_loaded(Data[0])

	return PLUGIN_CONTINUE
}

public EventSave(Name[],Data[],Len)
{
	#pragma unused Name,Len

	if(g_Up && Data[0] >= 1 && Data[0] <= MAX_PLAYERS)
		st_saving(Data[0])

	return PLUGIN_CONTINUE
}

public ARP_BoxAsk(id,ent,what,cell,item,boxnum,idnum)
{
	new h = home_of(ent)
	if(h < 0)
		return 0

	new acc = access_of(h,id)
	if(refused(id,acc))
		return 1
	if(what == BOX_OPEN)
	{
		if(acc == ACC_NOBODY)
			client_print(id,print_chat,"[ARP] Nobody owns this property: its storage is open to anyone.")
		else if(acc == ACC_RAID)
		{
			client_print(id,print_chat,"[ARP] This is not yours: whatever you take is stolen.")
			alarm(h,id)
		}
		if(g_Lid[h] != LID_OPEN)
			lid(h,LID_OPENS)
		return 0
	}

	st_begin()
	st_touch(h)
	home_cell(h,cell,item,boxnum)
	st_item(id,item,idnum)
	st_commit()

	// the container is this server's own. A central character is sent a tenth of a second later, with what he has then
	if(p_Central && callfunc_begin("H9Central_Save","ARP_H9Central.amxx") == 1)
	{
		callfunc_push_int(id)
		callfunc_end()
	}

	return 0
}

// From one of its cells to another: both cells are written in one step
public ARP_BoxMove(id,ent,from,to,num)
{
	new h = home_of(ent)
	if(h < 0)
		return 0

	if(refused(id,access_of(h,id)))
		return 1

	new fitem,fnum,titem,tnum
	box_moved(ent,from,to,num,fitem,fnum,titem,tnum)
	st_begin()
	st_touch(h)
	home_cell(h,from,fitem,fnum)
	home_cell(h,to,titem,tnum)
	st_commit()

	return 0
}

// A cell of a home as it will be, in memory and in the change that is being made; num 0 empties it
home_cell(h,cell,item,num)
{
	new row[ROW],r = row_at(h,cell),home[140],name[68]
	row[R_HOME] = h
	row[R_CELL] = cell
	if(num > 0)
		ARP_GetItemKey(item,row[R_ITEM],32)
	row[R_NUM] = num
	if(num < 1)
	{
		if(r >= 0)
			ArrayDeleteItem(g_Rows,r)
	}
	else if(r >= 0)
		ArraySetArray(g_Rows,r,row)
	else
		ArrayPushArray(g_Rows,row)

	st_quote(home,charsmax(home),g_Name[h])
	st_quote(name,charsmax(name),row[R_ITEM])
	if(num < 1)
		st_add("DELETE FROM arp_h9_homes WHERE map='%s' AND home='%s' AND cell=%d;",g_MapQ,home,cell)
	else
		st_add("INSERT OR REPLACE INTO arp_h9_homes (map,home,cell,item,num) VALUES ('%s','%s',%d,'%s',%d);",g_MapQ,home,cell,name,num)
}

// A game without the inventory window: one menu of what is in it and what the player has
public ARP_BoxMenu(id,ent)
{
	new h = home_of(ent)
	if(h < 0)
		return

	g_Menu[id] = h
	new m = menu_create("Storage^nTake out, or put in","MenuDone"),row[ROW],text[64],info[16],name[33]
	for(new r,n = ArraySize(g_Rows);r < n;r++)
	{
		ArrayGetArray(g_Rows,r,row)
		if(row[R_HOME] != h || row[R_CELL] >= HOME_PARK)
			continue
		new kind = item_named(row[R_ITEM])
		if(kind)
			ARP_GetItemName(kind,name,32)
		else
			copy(name,32,row[R_ITEM])
		formatex(text,charsmax(text),"Take %s x %d",name,row[R_NUM])
		formatex(info,charsmax(info),"t %d",row[R_CELL])
		menu_additem(m,text,info)
	}
	for(new i = 1;ARP_ValidItemId(i);i++)
	{
		new n = ARP_GetUserItemNum(id,i)
		if(n < 1)
			continue
		ARP_GetItemName(i,name,32)
		formatex(text,charsmax(text),"Put in %s x %d",name,n)
		formatex(info,charsmax(info),"p %d",i)
		menu_additem(m,text,info)
	}
	menu_display(id,m)
}

public MenuDone(id,m,row)
{
	new h = g_Menu[id],info[16],name[4],acc,call
	if(row >= 0)
		menu_item_getinfo(m,row,acc,info,charsmax(info),name,charsmax(name),call)
	menu_destroy(m)
	if(row < 0 || h < 0 || !g_Ent[h] || !is_user_alive(id))
	{
		g_Menu[id] = -1
		return PLUGIN_HANDLED
	}

	// ARP_Inventory checks how far away he is, and asks ARP_BoxAsk above
	new what = str_to_num(info[2]),item,num
	if(info[0] == 't')
	{
		ARP_BoxGet(g_Ent[h],what,item,num)
		if(num > 0)
			ARP_BoxTake(id,g_Ent[h],what,num)
	}
	else
		ARP_BoxPut(id,g_Ent[h],what,ARP_GetUserItemNum(id,what))
	ARP_BoxMenu(id,g_Ent[h])

	return PLUGIN_HANDLED
}

public CmdList()
{
	new auth[36],count
	server_print("homes: up %d, %d places, waiting writes %d",g_Up,g_Num,g_StOut)
	for(new h;g_Up && h < g_Num;h++)
	{
		auth[0] = 0
		if(g_Prop[h])
			ARP_PropertyGetOwnerAuth(g_Prop[h],auth,35)
		count = 0
		for(new r = ArraySize(g_Rows) - 1;r >= 0;r--)
			if(ArrayGetCell(g_Rows,r,R_HOME) == h)
				count++
		if(g_Ent[h] || count)
			server_print("HOME %s property %d entity %d solid %d lid %d stacks %d owner %s",g_Name[h],g_Prop[h],g_Ent[h],g_Solid[h],g_Lid[h],count,auth)
	}

	return PLUGIN_HANDLED
}
