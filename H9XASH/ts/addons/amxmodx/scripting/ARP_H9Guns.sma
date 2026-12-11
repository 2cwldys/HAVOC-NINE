#include <amxmodx>
#include <amxmisc>
#include <ApolloRP>
#include <ApolloRP_Chat>
#include <tsx>
#include <tsfun>
#include <sqlx>

// H9: ARP_H9Guns -- a weapon keeps its rounds, its fire mode and its attachments (arp_h9_guns 1; needs H9's reTS and TSX).
//
// STORING: arp_storegun (the key O in H9's stock config) or say /store puts the weapon in the player's hands back into the inventory as its ARP item. What was in it
// stays with the item, its state: using the item gives the same weapon back, with no attachment menu. A pair that has no item of its own becomes two of the single
// weapon, each with its own clip. A weapon ARP has no item for stays in the hands.
//
// A STATE FOLLOWS ITS ITEM to another player: ARP_Core says every change of a player's count (ARP_H9_ItemCount). States beyond the new count leave the player: to the
// one whose count of that item rose in the same moment (a gift, an exchange, a search), else to the loose ones, where a pack picked up from the floor (Item_Pickup) or
// a take from a body (ARP_Inventory: H9Guns_Claim) finds them. A bought weapon never gets one. An item without a state gives a new weapon, as stock ARP.
// A container that lasts (a home's, a ship's hold: ApolloRP_H9Box.inc) keeps the states of the weapons in it under its own key, in the table arp_h9_guns_box.
// Those of a central ship (key cship:<ship>:<box>) are in no table here: ARP_H9Ships hands them over as the ship comes in and fetches them with the ship (H9Guns_ShipLoad,
// H9Guns_ShipText).
//
// LEAVING: the weapons a living player carries are kept with the character and handed back at the next join, with the same one in the hands: in the table arp_h9_guns
// under ARP's character key, written when ARP saves the player (Player_Save) and read when ARP has loaded them (Player_Ready); with ARP_H9Central in the central
// character's data instead (it calls H9Central_GunsGet and H9Central_GunsLoad). They are handed back once the player is alive, on the team of their job and not cuffed or
// jailed. A dead player carries none. A weapon this server does not have stays kept.
//
// A MECH'S PILOT (ARP_H9Mech, H9Mech_Piloting): the weapons in his hands are the mech's. /store refuses them, they are not kept with the character, and nothing is handed
// back to him while he pilots. As he climbs in, ARP_H9Mech has every weapon he carries put away as /store does it (H9Guns_StowAll).

#pragma dynamic 32768

#define GUN_STATES 24       // the stored weapons of one player that keep their info
#define GUN_CARRY 32        // the weapons of a kept loadout
#define GUN_LOOSE 96        // states whose item is on the floor or in a body
#define GUN_KEY 128
#define GUN_FLAG 29         // TS's briefcase: the map's, never kept
#define GUN_ROW 2 + TSWS_SIZE
#define GUN_TEXT 2560
#define GUN_TASK 73811
#define GUN_TRIES 10        // seconds a weapon the game refuses is tried again

enum { R_WEAPON = 0, R_ITEM, R_STATE }

enum _:GUNBOX
{
	GB_SEQ,                 // its row in the table, 0: a central ship's
	GB_KEY[GUN_KEY],
	GB_GUN[GUN_ROW]
}

new p_On
new p_TeamplayOn

new g_S[MAX_PLAYERS + 1][GUN_STATES][GUN_ROW]        // the states of the stored weapons
new g_SN[MAX_PLAYERS + 1]
new g_P[MAX_PLAYERS + 1][GUN_CARRY][GUN_ROW]         // the loadout still to be handed back
new g_PN[MAX_PLAYERS + 1]
new g_PHold[MAX_PLAYERS + 1]
new g_PTries[MAX_PLAYERS + 1]
new bool:g_Loaded[MAX_PLAYERS + 1]                   // the kept weapons have been read: only then are they written
new bool:g_Placed[MAX_PLAYERS + 1]
new Float:g_NextAt[MAX_PLAYERS + 1]

new g_L[GUN_LOOSE][GUN_ROW]
new Float:g_LAt[GUN_LOOSE]                           // when it was let go
new g_LFrom[GUN_LOOSE]
new g_LOrder[GUN_LOOSE]                              // 0: free
new g_LSeq

new g_RiseId,g_RiseItem,g_RiseNum,Float:g_RiseAt     // the last rise of a count
new g_ClaimId,g_ClaimItem,Float:g_ClaimAt            // a pack or a container is being taken from
new g_ClaimKey[GUN_KEY]
new g_IntoId,g_IntoItem,Float:g_IntoAt               // the item is being put into a container
new g_IntoKey[GUN_KEY]
new g_GoneId,g_GoneItem,Float:g_GoneAt               // the item is being taken out of the game

new Array:g_Box                                      // GUNBOX, oldest first
new g_BoxSeq
new bool:g_BoxUp                                     // the table has been read

new g_DbKey[MAX_PLAYERS + 1][36]
new g_DbSeq[MAX_PLAYERS + 1]
new g_DbMade
new Float:g_DbFailUntil
new const g_DbTable[] = "arp_h9_guns"
new const g_DbBoxes[] = "arp_h9_guns_box"

// the pairs without an item of their own, and the single weapon of each
new const g_Pairs[][2] = {{10,9},{16,3},{30,14},{37,17},{8,2}}

// ---------------------------------------------------------------------------------------------------------------------- the plugin

public ARP_Init()
{
	ARP_RegisterPlugin("Guns",ARP_VERSION,"H9","A weapon keeps its rounds and attachments in the inventory and between visits")

	g_Box = ArrayCreate(GUNBOX)
	p_On = register_cvar("arp_h9_guns","0")

	ARP_RegisterEvent("Player_Ready","EventReady")
	ARP_RegisterEvent("Player_Save","EventSave")
	ARP_RegisterEvent("Item_Pickup","EventPickup")
}

public plugin_init()
{
	ARP_RegisterCmd("arp_storegun","CmdStore","- puts the weapon in your hands into your inventory, with its rounds and attachments")
	ARP_RegisterChat("/store","CmdStore","- puts the weapon in your hands into your inventory")
	register_srvcmd("arp_h9_guns_list","CmdList")

	p_TeamplayOn = get_cvar_pointer("arp_teamplay_on")

	set_task(1.0,"gun_tick",GUN_TASK,_,_,"b")
}

public ARP_Error(const Reason[])
{
	#pragma unused Reason

	remove_task(GUN_TASK)
	pause("d")
}

public client_putinserver(id)
{
	if(id < 1 || id > MAX_PLAYERS)
		return

	g_SN[id] = 0
	g_PN[id] = 0
	g_PHold[id] = 0
	g_PTries[id] = 0
	g_Loaded[id] = false
	g_Placed[id] = false
	g_NextAt[id] = 0.0
	g_DbKey[id][0] = 0
	g_DbSeq[id]++
}

public ARP_H9_TeamChanged(id,oldteam,newteam)
{
	#pragma unused oldteam,newteam

	if(id >= 1 && id <= MAX_PLAYERS)
		g_Placed[id] = true
}

bool:gun_on()
	return get_pcvar_num(p_On) != 0

// the item ARP_TS registered for a weapon, 0 without one
gun_item(weapon)
{
	if(weapon < 1 || weapon >= TS_MAX_WEAPONS || callfunc_begin("H9_WeaponItem","ARP_TS.amxx") != 1)
		return 0

	callfunc_push_int(weapon)

	return callfunc_end()
}

bool:gun_restrained(id)
{
	if(callfunc_begin("H9_Restrained","ARP_JailMod.amxx") != 1)
		return false

	callfunc_push_int(id)

	return callfunc_end() != 0
}

// the central database keeps the characters of this server
bool:gun_central()
{
	if(callfunc_begin("H9Central_Keeps","ARP_H9Central.amxx") != 1)
		return false

	return callfunc_end() != 0
}

// a stored weapon becomes gear where there is one inventory (ARP_TS, H9_GearGun): 0: no gear is made of it, 1: done, 2: not now
gun_gear_make(id,weapon,attach)
{
	if(!cvar_exists("arp_h9_gear_on") || !get_cvar_num("arp_h9_gear_on") || callfunc_begin("H9_GearGun","ARP_TS.amxx") != 1)
		return 0

	callfunc_push_int(id)
	callfunc_push_int(weapon)
	callfunc_push_int(attach)

	return callfunc_end()
}

gun_copy(to[GUN_ROW],const from[GUN_ROW])
	for(new i;i < GUN_ROW;i++)
		to[i] = from[i]

// he pilots a mech (ARP_H9Mech): what he carries is the mech's
bool:gun_mech(id)
{
	if(callfunc_begin("H9Mech_Piloting","ARP_H9Mech.amxx") != 1)
		return false

	callfunc_push_int(id)

	return callfunc_end() != 0
}

// ---------------------------------------------------------------------------------------------------------------------- storing

// a question to msscript about the player's gear (ApolloRP_H9Gear.inc) and its answer; false: there is no gear on this server
bool:gun_gear(out[],len,const cmd[],id)
{
	out[0] = 0
	if(!cvar_exists("msscript_gear_got") || !get_cvar_num("arp_h9_gear_on"))
		return false

	set_cvar_string("msscript_gear_got","")
	server_cmd("%s %d",cmd,id)
	server_exec()
	get_cvar_string("msscript_gear_got",out,len)

	return true
}

public CmdStore(id)
{
	if(!is_user_connected(id))
		return PLUGIN_HANDLED

	if(!is_user_alive(id) || get_gametime() < g_NextAt[id])
		return PLUGIN_HANDLED

	g_NextAt[id] = get_gametime() + 1.0

	if(gun_restrained(id))
	{
		client_print(id,print_chat,"[ARP] You cannot do that now.")
		return PLUGIN_HANDLED
	}

	if(gun_mech(id))
	{
		client_print(id,print_chat,"[ARP] The mech's weapons are part of the mech: they stay with it.")
		return PLUGIN_HANDLED
	}

	// a weapon that is an item of the inventory all the time (the adventure's gear): msscript puts it away
	new said[160]
	if(gun_gear(said,159,"msscript_gear_hand",id) && said[0] == '1')
	{
		if(said[1] && said[2])
			client_print(id,print_chat,"[ARP] %s",said[2])
		return PLUGIN_HANDLED
	}

	if(!gun_on())
	{
		client_print(id,print_chat,"[ARP] This server does not store weapons.")
		return PLUGIN_HANDLED
	}

	if(!g_Loaded[id])
	{
		client_print(id,print_chat,"[ARP] Your character is still loading.")
		return PLUGIN_HANDLED
	}

	new dummy,weapon = ts_getuserwpn(id,dummy,dummy,dummy,dummy)
	if(weapon < 1 || weapon >= TS_MAX_WEAPONS)
	{
		client_print(id,print_chat,"[ARP] You have no weapon in your hands.")
		return PLUGIN_HANDLED
	}

	gun_store(id,weapon,true)
	ARP_SaveUser(id)

	return PLUGIN_HANDLED
}

// Puts a weapon he carries into the inventory as its item, with its state. tell: he is told how it went. Returns the item, 0 when it was not stored;
// g_StoredNum is how many of the item it became (2 for a pair that has no item of its own). The caller saves him.
new g_StoredNum

gun_store(id,weapon,bool:tell)
{
	g_StoredNum = 0

	// one weapon of a pair in use: the pair is stored
	new single,info[TSWS_SIZE]
	for(new i;i < sizeof(g_Pairs);i++)
	{
		if(g_Pairs[i][1] == weapon && ts_weaponstate(id,g_Pairs[i][0],info))
			weapon = g_Pairs[i][0]

		if(g_Pairs[i][0] == weapon)
			single = g_Pairs[i][1]
	}

	new item = gun_item(weapon),num = 1,kind = weapon
	if(!item && single)
	{
		item = gun_item(single)
		num = 2
		kind = single
	}

	if(!item)
	{
		if(tell)
			client_print(id,print_chat,"[ARP] This weapon cannot be stored.")
		return 0
	}

	if(ARP_InvRoom(id,item,num) < num)
	{
		if(tell)
			client_print(id,print_chat,"[ARP] Your inventory is full.")
		return 0
	}

	if(g_SN[id] + num > GUN_STATES)
	{
		if(tell)
			client_print(id,print_chat,"[ARP] You cannot store more weapons.")
		return 0
	}

	weapon = ts_takeweapon(id,weapon,info)
	if(!weapon)
	{
		if(tell)
			client_print(id,print_chat,"[ARP] You cannot store it now.")
		return 0
	}

	new have = ARP_GetUserItemNum(id,item)
	if(!ARP_SetUserItemNum(id,item,have + num) || ARP_GetUserItemNum(id,item) < have + num)
	{
		ARP_SetUserItemNum(id,item,have)
		ts_putweapon(id,weapon,info,TSPUT_ASWAS|TSPUT_HOLD)
		if(single)
			ts_putweapon(id,single,info,TSPUT_ASWAS)
		if(tell)
			client_print(id,print_chat,"[ARP] Your inventory is full.")
		return 0
	}

	new clip = info[TSWS_CLIP],spare = info[TSWS_RESERVE]
	if(num == 2)
	{
		new left = info[TSWS_LEFT],right = info[TSWS_RIGHT]
		if(left + right != clip)
		{
			left = (clip + 1) / 2
			right = clip - left
		}

		info[TSWS_LEFT] = 0
		info[TSWS_RIGHT] = 0
		info[TSWS_BARRELS] = 0
		info[TSWS_CLIP] = left
		gun_keep(id,kind,item,info)
		info[TSWS_CLIP] = right
		info[TSWS_RESERVE] = 0
		gun_keep(id,kind,item,info)
	}
	else
		gun_keep(id,kind,item,info)

	if(tell)
	{
		new name[33]
		ARP_GetItemName(item,name,32)
		if(spare || clip > 1)
			client_print(id,print_chat,"[ARP] You put away %s%s: %d rounds in it, %d spare.",num == 2 ? "two of: " : "the ",name,clip,spare)
		else
			client_print(id,print_chat,"[ARP] You put away the %s.",name)
	}

	g_StoredNum = num

	return item
}

// ARP_H9Mech (callfunc): he climbs into a mech, and every weapon he carries is put away as /store does it, but for the adventure's gear (msscript puts that away).
// items gets the item of each, once for each one it became (at most max). Returns how many went into items, -1 when this server does not store weapons or his
// character is not loaded yet. A weapon that has no item, or no room, stays in his hands: the caller sees it there.
public H9Guns_StowAll(id,items[],max)
{
	if(id < 1 || id > MAX_PLAYERS || !is_user_alive(id) || !gun_on() || !g_Loaded[id])
		return -1

	new gear[160],one[8],info[TSWS_SIZE],n,item
	gun_gear(gear,159,"msscript_gear_guns",id)
	for(new weapon = 1;weapon < TS_MAX_WEAPONS;weapon++)
	{
		if(weapon == GUN_FLAG || !ts_weaponstate(id,weapon,info))
			continue

		formatex(one,7," %d ",weapon)
		if(contain(gear,one) >= 0)
			continue

		item = gun_store(id,weapon,false)
		for(new k;item && k < g_StoredNum && n < max;k++)
			items[n++] = item
	}

	if(n)
		ARP_SaveUser(id)

	return n
}

gun_keep(id,weapon,item,const info[TSWS_SIZE])
{
	if(g_SN[id] >= GUN_STATES)
		return 0

	new n = g_SN[id]++
	g_S[id][n][R_WEAPON] = weapon
	g_S[id][n][R_ITEM] = item
	for(new i;i < TSWS_SIZE;i++)
		g_S[id][n][R_STATE + i] = info[i]

	return 1
}

gun_forget(id,n)
{
	g_SN[id]--
	for(new i = n;i < g_SN[id];i++)
		gun_copy(g_S[id][i],g_S[id][i + 1])
}

// ARP_TS: the player uses a weapon's item. 0: it has no state, a new weapon is given; 1: done. The core takes one item as the handler returns, so a weapon the game
// refuses is put back here.
public H9Guns_Use(id,item)
{
	if(id < 1 || id > MAX_PLAYERS || !gun_on() || !is_user_alive(id))
		return 0

	for(new n;n < g_SN[id];n++)
	{
		if(g_S[id][n][R_ITEM] != item)
			continue

		new info[TSWS_SIZE]
		for(new i;i < TSWS_SIZE;i++)
			info[i] = g_S[id][n][R_STATE + i]

		new made = gun_gear_make(id,g_S[id][n][R_WEAPON],info[TSWS_ATTACH])
		if(made == 2)
			ARP_SetUserItemNum(id,item,ARP_GetUserItemNum(id,item) + 1)
		else if(made == 1 || ts_putweapon(id,g_S[id][n][R_WEAPON],info,TSPUT_HOLD))
			gun_forget(id,n)
		else
		{
			ARP_SetUserItemNum(id,item,ARP_GetUserItemNum(id,item) + 1)
			client_print(id,print_chat,"[ARP] You carry one already, or too much to take it in your hands.")
		}

		return 1
	}

	return 0
}

// ---------------------------------------------------------------------------------------------------------------------- a state follows its item

// ARP_Core: the player's count of an item changed
public ARP_H9_ItemCount(id,item,old,num)
{
	if(id < 1 || id > MAX_PLAYERS || (!g_SN[id] && !g_LSeq && num <= old))
		return

	new Float:now = get_gametime()

	if(num > old)
	{
		new bool:claim = g_ClaimId == id && g_ClaimItem == item && g_ClaimAt == now,left = num - old
		if(claim)
			g_ClaimId = 0

		if(claim && g_ClaimKey[0] && (g_BoxUp || equal(g_ClaimKey,"cship:",6)))
		{
			new had = g_SN[id]
			while(left > 0 && gun_box_out(id,item))
				left--
			if(g_SN[id] != had)
				gun_write(id)
			claim = false
		}

		while(left > 0 && gun_claim(id,item,claim,now))
			left--

		// a gift raises the one before it lowers the other
		g_RiseId = id
		g_RiseItem = item
		g_RiseNum = left
		g_RiseAt = now

		return
	}

	new kept,bool:into = g_IntoId == id && g_IntoItem == item && g_IntoAt == now,bool:went
	new bool:gone = g_GoneId == id && g_GoneItem == item && g_GoneAt == now
	g_IntoId = 0
	g_GoneId = 0
	for(new n;n < g_SN[id];n++)
		if(g_S[id][n][R_ITEM] == item)
			kept++

	for(new n = g_SN[id] - 1;n >= 0 && kept > num;n--)
	{
		if(g_S[id][n][R_ITEM] != item)
			continue

		if(gone || (into && gun_box_in(g_S[id][n])))
			went = true
		else if(g_RiseNum > 0 && g_RiseId != id && g_RiseItem == item && g_RiseAt == now && g_SN[g_RiseId] < GUN_STATES)
		{
			g_RiseNum--
			gun_copy(g_S[g_RiseId][g_SN[g_RiseId]++],g_S[id][n])
		}
		else
			gun_loose(id,g_S[id][n],now)

		gun_forget(id,n)
		kept--
	}

	if(went)
		gun_write(id)
}

gun_loose(id,const row[GUN_ROW],Float:now)
{
	new at
	for(new i = 1;i < GUN_LOOSE;i++)
		if(g_LOrder[i] < g_LOrder[at])
			at = i

	gun_copy(g_L[at],row)
	g_LAt[at] = now
	g_LFrom[at] = id
	g_LOrder[at] = ++g_LSeq
}

// the oldest loose state of the item goes to the player: any of them from a pack or a container, else only one let go in this moment
gun_claim(id,item,bool:any_time,Float:now)
{
	if(g_SN[id] >= GUN_STATES)
		return 0

	new at = -1
	for(new i;i < GUN_LOOSE;i++)
		if(g_LOrder[i] && g_L[i][R_ITEM] == item && (any_time || g_LAt[i] == now) && (at < 0 || g_LOrder[i] < g_LOrder[at]))
			at = i

	if(at < 0)
		return 0

	gun_copy(g_S[id][g_SN[id]++],g_L[at])
	g_LOrder[at] = 0

	return 1
}

// ARP_Inventory: the player is about to take the item from a container. Key: the name of one that lasts, none for a body.
public H9Guns_Claim(id,item,const key[])
{
	g_ClaimId = id
	g_ClaimItem = item
	g_ClaimAt = get_gametime()
	copy(g_ClaimKey,charsmax(g_ClaimKey),key)

	return 1
}

// ARP_Inventory: the player is about to put the item into a container that lasts
public H9Guns_Into(id,item,const key[])
{
	g_IntoId = key[0] ? id : 0
	g_IntoItem = item
	g_IntoAt = get_gametime()
	copy(g_IntoKey,charsmax(g_IntoKey),key)

	return 1
}

// ARP_H9Wanted: the item is about to be taken from the player for good, and its state with it
public H9Guns_Gone(id,item)
{
	g_GoneId = id
	g_GoneItem = item
	g_GoneAt = get_gametime()

	return 1
}

public EventPickup(Name[],Data[],Len)
{
	#pragma unused Name,Len

	H9Guns_Claim(Data[0],Data[1],"")

	return PLUGIN_CONTINUE
}

// ---------------------------------------------------------------------------------------------------------------------- the containers that last

bool:gun_box_in(const row[GUN_ROW])
{
	new bool:ship = equal(g_IntoKey,"cship:",6) ? true : false
	if(!ship && !g_BoxUp)
		return false

	new box[GUNBOX],text[200],query[640],key[GUN_KEY * 2]
	box[GB_SEQ] = ship ? 0 : ++g_BoxSeq
	copy(box[GB_KEY],GUN_KEY - 1,g_IntoKey)
	for(new i;i < GUN_ROW;i++)
		box[GB_GUN][i] = row[i]
	ArrayPushArray(g_Box,box)
	if(ship)
		return true

	gun_row(text,charsmax(text),0,'s',row)
	copy(key,charsmax(key),g_IntoKey)
	ARP_SqlEscape(key,charsmax(key))
	formatex(query,charsmax(query),"INSERT INTO %s (seq,box,gun) VALUES (%d,'%s','%s')",g_DbBoxes,box[GB_SEQ],key,text)
	ARP_CleverQuery(ARP_SqlHandle(),"GunDbSaved",query)

	return true
}

// the oldest state of the item in the container goes to the player
bool:gun_box_out(id,item)
{
	if(g_SN[id] >= GUN_STATES)
		return false

	new box[GUNBOX],query[96]
	for(new i,n = ArraySize(g_Box);i < n;i++)
	{
		ArrayGetArray(g_Box,i,box)
		if(!equal(box[GB_KEY],g_ClaimKey) || gun_item(box[GB_GUN][R_WEAPON]) != item)
			continue

		new to = g_SN[id]++
		for(new k;k < GUN_ROW;k++)
			g_S[id][to][k] = box[GB_GUN][k]
		g_S[id][to][R_ITEM] = item
		ArrayDeleteItem(g_Box,i)
		if(!box[GB_SEQ])
			return true

		formatex(query,charsmax(query),"DELETE FROM %s WHERE seq=%d",g_DbBoxes,box[GB_SEQ])
		ARP_CleverQuery(ARP_SqlHandle(),"GunDbSaved",query)

		return true
	}

	return false
}

gun_box_load()
{
	new err,msg[128],Handle:db = SQL_Connect(ARP_SqlHandle(),err,msg,127)
	if(db == Empty_Handle)
	{
		gun_db_fail("connect",msg)
		return
	}

	new Handle:q = SQL_PrepareQuery(db,"CREATE TABLE IF NOT EXISTS %s (seq INTEGER PRIMARY KEY,box VARCHAR(128),gun TEXT)",g_DbBoxes),bool:ok = SQL_Execute(q) != 0
	if(ok)
	{
		SQL_FreeHandle(q)
		q = SQL_PrepareQuery(db,"SELECT seq,box,gun FROM %s ORDER BY seq",g_DbBoxes)
		ok = SQL_Execute(q) != 0
	}

	if(ok)
	{
		new box[GUNBOX],text[200],row[GUN_ROW]
		for(;SQL_MoreResults(q);SQL_NextRow(q))
		{
			box[GB_SEQ] = SQL_ReadResult(q,0)
			SQL_ReadResult(q,1,box[GB_KEY],GUN_KEY - 1)
			SQL_ReadResult(q,2,text,charsmax(text))
			g_BoxSeq = box[GB_SEQ]
			if(gun_parse(text,row) != 's')
				continue

			for(new i;i < GUN_ROW;i++)
				box[GB_GUN][i] = row[i]
			ArrayPushArray(g_Box,box)
		}
		g_BoxUp = true
	}
	else
	{
		SQL_QueryError(q,msg,127)
		gun_db_fail("containers",msg)
	}

	SQL_FreeHandle(q)
	SQL_FreeHandle(db)
}

// ---------------------------------------------------------------------------------------------------------------------- handing back

public gun_tick()
{
	if(!gun_on())
		return

	if(!g_BoxUp && gun_db_ready())
		gun_box_load()

	for(new id = 1;id <= MAX_PLAYERS;id++)
	{
		if(!g_PN[id] || g_PTries[id] >= GUN_TRIES || !g_Loaded[id] || !is_user_connected(id) || !is_user_alive(id))
			continue

		if((p_TeamplayOn && get_pcvar_num(p_TeamplayOn) && !g_Placed[id]) || gun_restrained(id) || gun_mech(id))
			continue

		gun_back(id)
	}
}

gun_back(id)
{
	new left,info[TSWS_SIZE],given

	// the one that was in the hands last, so that it is the one selected
	for(new pass;pass < 2;pass++)
	{
		for(new n;n < g_PN[id];n++)
		{
			new weapon = g_P[id][n][R_WEAPON],bool:hold = weapon == g_PHold[id]
			if(!weapon || hold != (pass == 1))
				continue

			for(new i;i < TSWS_SIZE;i++)
				info[i] = g_P[id][n][R_STATE + i]

			if(ts_putweapon(id,weapon,info,hold ? TSPUT_ASWAS|TSPUT_HOLD : TSPUT_ASWAS))
			{
				g_P[id][n][R_WEAPON] = 0
				given++
			}
		}
	}

	for(new n;n < g_PN[id];n++)
		if(g_P[id][n][R_WEAPON])
			gun_copy(g_P[id][left++],g_P[id][n])

	g_PN[id] = left
	g_PTries[id]++

	if(given)
		client_print(id,print_chat,"[ARP] You have the weapons you left with.")
}

// ---------------------------------------------------------------------------------------------------------------------- as text
//
// one entry per weapon, ";" between them: c (carried) or s (stored), the weapon's number and its state; h and the number of the one in the hands

gun_row(text[],len,pos,tag,const row[GUN_ROW])
{
	pos += formatex(text[pos],len - pos,"%c %d",tag,row[R_WEAPON])
	for(new i;i < TSWS_SIZE;i++)
		pos += formatex(text[pos],len - pos," %d",row[R_STATE + i])
	pos += formatex(text[pos],len - pos,";")

	return pos
}

gun_text(id,text[],len)
{
	new pos,row[GUN_ROW],info[TSWS_SIZE],hold = g_PHold[id]
	text[0] = 0

	for(new n;n < g_SN[id];n++)
		pos = gun_row(text,len,pos,'s',g_S[id][n])

	for(new n;n < g_PN[id];n++)
		pos = gun_row(text,len,pos,'c',g_P[id][n])

	// a mech's pilot carries the mech's weapons, which are not his
	if(gun_on() && is_user_alive(id) && !gun_mech(id))
	{
		// what is gear is kept as an item already
		new gear[160],one[8]
		gun_gear(gear,159,"msscript_gear_guns",id)

		for(new weapon = 1,n;weapon < TS_MAX_WEAPONS && n < GUN_CARRY;weapon++)
		{
			if(weapon == GUN_FLAG || gun_pending(id,weapon) || !ts_weaponstate(id,weapon,info))
				continue

			formatex(one,7," %d ",weapon)
			if(contain(gear,one) >= 0)
				continue

			row[R_WEAPON] = weapon
			for(new i;i < TSWS_SIZE;i++)
				row[R_STATE + i] = info[i]
			pos = gun_row(text,len,pos,'c',row)
			n++
		}

		if(!g_PN[id])
		{
			new dummy
			hold = ts_getuserwpn(id,dummy,dummy,dummy,dummy)
			formatex(one,7," %d ",hold)
			if(hold == GUN_FLAG || contain(gear,one) >= 0)
				hold = 0
		}
	}

	if(hold > 0)
		formatex(text[pos],len - pos,"h %d;",hold)
}

bool:gun_pending(id,weapon)
{
	for(new n;n < g_PN[id];n++)
		if(g_P[id][n][R_WEAPON] == weapon)
			return true

	return false
}

// one entry without its ";": its letter, 0 for none that can be read
gun_parse(const text[],row[GUN_ROW])
{
	static entry[200]
	new tag[4],num[16]
	copy(entry,charsmax(entry),text)
	replace(entry,charsmax(entry),";","")

	argbreak(entry,tag,3,entry,charsmax(entry))
	argbreak(entry,num,15,entry,charsmax(entry))
	row[R_WEAPON] = str_to_num(num)
	row[R_ITEM] = 0
	if(row[R_WEAPON] < 1 || row[R_WEAPON] >= TS_MAX_WEAPONS)
		return 0

	for(new i;i < TSWS_SIZE && tag[0] != 'h';i++)
	{
		argbreak(entry,num,15,entry,charsmax(entry))
		row[R_STATE + i] = str_to_num(num)
	}

	return tag[0]
}

gun_read(id,const text[])
{
	static entry[200],rest[GUN_TEXT]
	new row[GUN_ROW],tag,items[GUN_STATES][2],kinds

	g_SN[id] = 0
	g_PN[id] = 0
	g_PHold[id] = 0
	g_PTries[id] = 0
	copy(rest,charsmax(rest),text)

	while(rest[0])
	{
		new end = contain(rest,";")
		if(end < 0)
			break

		copy(entry,min(end,charsmax(entry)),rest)
		copy(rest,charsmax(rest),rest[end + 1])

		tag = gun_parse(entry,row)
		if(tag == 'h')
			g_PHold[id] = row[R_WEAPON]
		else if(tag == 'c' && g_PN[id] < GUN_CARRY && !gun_pending(id,row[R_WEAPON]))
			gun_copy(g_P[id][g_PN[id]++],row)
		else if(tag == 's' && g_SN[id] < GUN_STATES)
		{
			// never more states than the player has of the item
			row[R_ITEM] = gun_item(row[R_WEAPON])
			if(!row[R_ITEM])
				continue

			new k
			while(k < kinds && items[k][0] != row[R_ITEM])
				k++
			if(k == kinds)
			{
				items[k][0] = row[R_ITEM]
				items[k][1] = ARP_GetUserItemNum(id,row[R_ITEM])
				kinds++
			}

			if(items[k][1]-- > 0)
				gun_copy(g_S[id][g_SN[id]++],row)
		}
	}
}

// ---------------------------------------------------------------------------------------------------------------------- the table

gun_db_fail(const what[],const why[])
{
	if(get_gametime() >= g_DbFailUntil)
		log_amx("[ARP] guns: the table could not be used (%s: %s); tried again in a minute.",what,why)

	g_DbFailUntil = get_gametime() + 60.0
}

bool:gun_db_ready()
{
	if(get_gametime() < g_DbFailUntil || ARP_SqlHandle() == Empty_Handle)
		return false

	if(g_DbMade)
		return true

	new err,msg[128],Handle:db = SQL_Connect(ARP_SqlHandle(),err,msg,127)
	if(db == Empty_Handle)
	{
		gun_db_fail("connect",msg)
		return false
	}

	new Handle:q = SQL_PrepareQuery(db,"CREATE TABLE IF NOT EXISTS %s (authid VARCHAR(36),guns TEXT,updated INT(11),UNIQUE%s (authid))",g_DbTable,ARP_SqlMode() == MYSQL ? " KEY" : "")
	new bool:ok = SQL_Execute(q) != 0
	if(!ok)
	{
		SQL_QueryError(q,msg,127)
		gun_db_fail("create",msg)
	}

	SQL_FreeHandle(q)
	SQL_FreeHandle(db)
	g_DbMade = ok

	return ok
}

public EventReady(Name[],Data[],Len)
{
	#pragma unused Name,Len

	new id = Data[0]
	if(id < 1 || id > MAX_PLAYERS || is_user_bot(id))
		return PLUGIN_CONTINUE

	g_DbSeq[id]++

	// the central character brings its own
	if(!gun_on() || gun_central())
		return PLUGIN_CONTINUE

	g_Loaded[id] = false
	ARP_GetUserKey(id,g_DbKey[id],35)
	if(!g_DbKey[id][0] || !gun_db_ready())
		return PLUGIN_CONTINUE

	new key[72],query[200],data[3]
	copy(key,71,g_DbKey[id])
	ARP_SqlEscape(key,71)
	formatex(query,199,"SELECT guns FROM %s WHERE authid='%s'",g_DbTable,key)

	data[0] = id
	data[1] = get_user_userid(id)
	data[2] = g_DbSeq[id]

	ARP_CleverQuery(ARP_SqlHandle(),"GunDbLoaded",query,data,3)

	return PLUGIN_CONTINUE
}

public GunDbLoaded(failstate,Handle:query,error[],errnum,data[],size,Float:queuetime)
{
	#pragma unused size,queuetime

	new id = data[0]
	if(id < 1 || id > MAX_PLAYERS || !is_user_connected(id) || get_user_userid(id) != data[1] || g_DbSeq[id] != data[2])
		return PLUGIN_CONTINUE

	if(failstate != TQUERY_SUCCESS || errnum)
	{
		gun_db_fail("read",error)
		return PLUGIN_CONTINUE
	}

	static text[GUN_TEXT]
	text[0] = 0
	if(SQL_NumResults(query) > 0)
		SQL_ReadResult(query,0,text,charsmax(text))

	gun_read(id,text)
	g_Loaded[id] = true

	return PLUGIN_CONTINUE
}

public EventSave(Name[],Data[],Len)
{
	#pragma unused Name,Len

	if(Data[0] >= 1 && Data[0] <= MAX_PLAYERS)
		gun_write(Data[0])

	return PLUGIN_CONTINUE
}

gun_write(id)
{
	if(!gun_on() || !g_Loaded[id] || !g_DbKey[id][0] || gun_central() || !gun_db_ready())
		return

	static text[GUN_TEXT],query[GUN_TEXT + 240]
	new key[72]
	gun_text(id,text,charsmax(text))
	copy(key,71,g_DbKey[id])
	ARP_SqlEscape(key,71)

	// the text holds letters, numbers, spaces and semicolons only
	formatex(query,charsmax(query),"%s INTO %s (authid,guns,updated) VALUES ('%s','%s',%d)",ARP_SqlMode() == MYSQL ? "REPLACE" : "INSERT OR REPLACE",g_DbTable,key,text,get_systime())
	ARP_CleverQuery(ARP_SqlHandle(),"GunDbSaved",query)
}

public GunDbSaved(failstate,Handle:query,error[],errnum,data[],size,Float:queuetime)
{
	#pragma unused query,data,size,queuetime

	if(failstate != TQUERY_SUCCESS || errnum)
		gun_db_fail("write",error)

	return PLUGIN_CONTINUE
}

// ---------------------------------------------------------------------------------------------------------------------- ARP_H9Central (callfunc)

public H9Central_GunsGet(id,text[],len)
{
	text[0] = 0
	if(id < 1 || id > MAX_PLAYERS || !g_Loaded[id])
		return -1   // not known yet: the database keeps what it has

	gun_text(id,text,len)

	return text[0] ? 1 : 0
}

// the central character is in: its items first, then this. The weapons of whoever played before go.
public H9Central_GunsLoad(id,const text[])
{
	if(id < 1 || id > MAX_PLAYERS)
		return 0

	g_DbSeq[id]++
	g_DbKey[id][0] = 0

	for(new i;i < GUN_LOOSE;i++)
		if(g_LOrder[i] && g_LFrom[i] == id && g_LAt[i] == get_gametime())
			g_LOrder[i] = 0

	if(gun_on() && is_user_alive(id))
	{
		new info[TSWS_SIZE]
		for(new weapon = 1;weapon < TS_MAX_WEAPONS;weapon++)
			ts_takeweapon(id,weapon,info)
	}

	gun_read(id,text)
	g_Loaded[id] = true

	return 1
}

// ---------------------------------------------------------------------------------------------------------------------- ARP_H9Ships (callfunc), central ships
//
// The weapons in a ship's containers as text: the container's number, "|" and the weapon as above, for each

public H9Guns_ShipText(num,text[],len)
{
	new box[GUNBOX],row[GUN_ROW],entry[216],key[24],pos,left
	new klen = formatex(key,charsmax(key),"cship:%d:",num)
	text[0] = 0
	for(new i,n = ArraySize(g_Box);i < n;i++)
	{
		ArrayGetArray(g_Box,i,box)
		if(!equal(box[GB_KEY],key,klen))
			continue

		for(new k;k < GUN_ROW;k++)
			row[k] = box[GB_GUN][k]
		new at = formatex(entry,charsmax(entry),"%d|",str_to_num(box[GB_KEY][klen]))
		at = gun_row(entry,charsmax(entry),at,'s',row)
		if(pos + at > len)
			left++
		else
			pos += copy(text[pos],len - pos,entry)
	}
	if(left)
		log_amx("[ARP] guns: ship %d has more weapons than the central database keeps apart: %d come back as new ones.",num,left)

	return pos
}

// The ship is here, with this text; or it is not any more, with none
public H9Guns_ShipLoad(num,const text[])
{
	new box[GUNBOX],row[GUN_ROW],entry[216],key[24],klen = formatex(key,charsmax(key),"cship:%d:",num)
	for(new i = ArraySize(g_Box) - 1;i >= 0;i--)
	{
		ArrayGetArray(g_Box,i,box)
		if(equal(box[GB_KEY],key,klen))
			ArrayDeleteItem(g_Box,i)
	}

	for(new from,end,bar;text[from];from = end + 1)
	{
		end = from
		while(text[end] && text[end] != ';')
			end++
		if(!text[end])
			break

		copy(entry,min(end - from,charsmax(entry)),text[from])
		bar = contain(entry,"|")
		if(bar < 1 || gun_parse(entry[bar + 1],row) != 's')
			continue

		box[GB_SEQ] = 0
		formatex(box[GB_KEY],GUN_KEY - 1,"cship:%d:%d",num,str_to_num(entry))
		for(new k;k < GUN_ROW;k++)
			box[GB_GUN][k] = row[k]
		ArrayPushArray(g_Box,box)
	}

	return 1
}

// arp_h9_guns_list: the server console's view of what is kept
public CmdList()
{
	static text[GUN_TEXT]
	new name[33],loose

	for(new id = 1;id <= MAX_PLAYERS;id++)
	{
		if(!is_user_connected(id) || (!g_Loaded[id] && !g_SN[id]))
			continue

		get_user_name(id,name,32)
		gun_text(id,text,charsmax(text))
		server_print("#%d %s: loaded %d, stored %d, to hand back %d: %s",id,name,g_Loaded[id],g_SN[id],g_PN[id],text)
	}

	for(new i;i < GUN_LOOSE;i++)
		if(g_LOrder[i])
			loose++
	server_print("arp_h9_guns %d, loose states %d, in containers %d",get_pcvar_num(p_On),loose,ArraySize(g_Box))

	return PLUGIN_HANDLED
}
