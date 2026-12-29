#include <amxmodx>
#include <amxmisc>
#include <ApolloRP>
#include <ApolloRP_Chat>
#include <tsx>
#include <tsfun>
#include <ApolloRP_H9Slots>
#include <sqlx>
#include <fakemeta>
#include <hamsandwich>

// H9's TSX (reTS interface 11): the weapons in the hands that belong to items of AMX Mod X's plugins, a bit for each (low: 0 to 31, high: 32 and up). The game
// never drops, disarms or scatters such a weapon, and ts_takeweapon refuses it; msscript's gear has a mask of its own beside it. 0 with an older TSX or game library.
// Declared here, not in tsfun.inc, so that no other plugin has to be built again for it; an older TSX leaves it unresolved (gun_native_filter).
native ts_bindweapons(index,low,high)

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
//
// HELD BY ITS ITEM (arp_h9_guns_held 1, needs arp_h9_guns 1), as the adventure's gear is: a gun an item gives (ARP_TS calls H9Guns_Hold, or H9Guns_Use gives a stored
// one) stays in its cell while it is in the hands, and the window marks it wielded (ARP_Inventory asks H9Guns_HeldItems). One item holds one weapon (g_H): its state is
// the weapon's, looked at ten times a second. Using the item again, /store or the key O put it away into the item; cuffs (Player_Cuffed) put it away too. Whatever
// takes the item from him takes the weapon from his hands, with its state, the way a stored state goes (a drop, a gift, an exchange, a sale, a search, a body, a
// container): of several of one item the stored states go first, the one in his hands last. The drop key (drop, drop_<n>) drops the item as the window does
// (ARP_Inventory's H9Inv_DropOne). What the game throws of it on its own (a death, a disarm, a drop not seen here) does not stay on the ground: it goes back into
// the item with the state last seen; one that somebody took first uses its item up. A gun that becomes a pair with one from the ground, and every held gun when the
// switch goes off, is TS's own again and its item is used up, as stock ARP. Blades and the grenade are never held. A held gun is kept at leaving as "w" with its
// state and handed back held at the next join, while the item is still there.
// The game binds a held gun to its item (ts_bindweapons, H9's TSX and reTS interface 11): it is never dropped, disarmed or scattered, and is gone at a death; the
// look for what the game threw stays for an older game library. A gun picked up off the ground (TS's WorldGun, Ham_Use) becomes its item, held, with the rounds
// and attachments it has, when the inventory has room, as the adventure's gear does; a gun a job or a spawn gives never comes that way and stays TS's own. The
// window shows what is mounted on each one (H9Guns_UnitAttach), without what TS mounts by itself (the AUG's, the Barrett's and the laser rifle's scope, the
// MP5SD's and the Ruger's silencer). So does every other gun he carries that is TS's own once a second (gun_adopt): what TS's spawn or a job handed him, what a
// mech he climbs out of gives back; one of the item he has that has no state holds it, else a new one, so the spawns of a life do not pile items up.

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
#define GUN_HELD 8          // the weapons of one player that their items hold (arp_h9_guns_held)
#define GUN_HELD_TASK 73812
#define GUN_OWED_TASK 73813
#define GUN_GROUND 200.0    // how far from him what the game threw of a held weapon is looked for

enum { R_WEAPON = 0, R_ITEM, R_STATE }

enum _:GUNBOX
{
	GB_SEQ,                 // its row in the table, 0: a central ship's
	GB_KEY[GUN_KEY],
	GB_GUN[GUN_ROW]
}

new p_On
new p_Held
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
new g_PutId,g_PutItem,Float:g_PutAt                  // the item whose weapon is in his hands is given back as its use ends: no state comes with it

new g_H[MAX_PLAYERS + 1][GUN_HELD][GUN_ROW]          // the weapons in his hands that their items hold, with the state last seen
new g_HN[MAX_PLAYERS + 1]
new g_HAll                                           // how many there are in all
new g_WItem[TS_MAX_WEAPONS]                          // the item of each weapon as ARP_TS said it, -1: not asked yet
new bool:g_NoBind                                    // the TSX has no ts_bindweapons
new g_PickHad[MAX_PLAYERS + 1][2]                    // the weapons he carried as he used a gun on the ground, a bit for each
new g_PickGun[MAX_PLAYERS + 1]                       // that gun's entity, 0: none
new g_Owed[MAX_PLAYERS + 1][2]                       // the weapons whose item has left him and which the game has not let go of yet, a bit for each: never made an item of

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

// what the game throws a weapon as (H9's reTS, ts_weapon_info.cpp: the world model); a pair is thrown as two of its single
new const g_WorldModel[TS_MAX_WEAPONS][] =
{
	"","models/w_glock18.mdl","models/w_berettas.mdl","models/w_uzi.mdl","models/w_m3.mdl","models/w_m4.mdl","models/w_mp5sd.mdl","models/w_mp5k.mdl",
	"models/w_berettas.mdl","models/w_mk23.mdl","models/w_mk23.mdl","models/w_usas.mdl","models/w_desert.mdl","models/w_ak47.mdl","models/w_fnh.mdl",
	"models/w_aug.mdl","models/w_uzi.mdl","models/w_skorpion.mdl","models/w_m82.mdl","models/w_pdw.mdl","models/w_spas12.mdl","models/w_gold.mdl",
	"models/w_glock22.mdl","models/w_ump.mdl","","","models/w_mossberg.mdl","models/w_m16.mdl","models/w_ruger.mdl","","models/w_fnh.mdl",
	"models/w_bull.mdl","models/w_m60.mdl","models/w_sawedoff.mdl","","","models/w_contender.mdl","models/w_skorpion.mdl","",
	"models/h9/w_ppsh41.mdl","models/h9/w_laserrifle.mdl","","models/h9/w_mg42.mdl","models/h9/w_smartpistol.mdl","models/h9/w_smartsmg.mdl",
	"models/h9/w_mininglaser.mdl","models/h9/w_flashlight.mdl",
	"","","","","","","","",
	"","","","","","","","",""  // 54 to 63 Strategy's army guns (h9_st_ maps alone), 52: EntMod's entity mover, and 47 to 51: Strategy's tools (the Sapper's Torch, the construction kit, the medpack, the sentry kit, the satchel) and its teleporter kit, 53, are never thrown or dropped
}

// ---------------------------------------------------------------------------------------------------------------------- the plugin

public ARP_Init()
{
	ARP_RegisterPlugin("Guns",ARP_VERSION,"H9","A weapon keeps its rounds and attachments in the inventory and between visits")

	g_Box = ArrayCreate(GUNBOX)
	p_On = register_cvar("arp_h9_guns","0")
	p_Held = register_cvar("arp_h9_guns_held","0")

	ARP_RegisterEvent("Player_Ready","EventReady")
	ARP_RegisterEvent("Player_Save","EventSave")
	ARP_RegisterEvent("Item_Pickup","EventPickup")
	ARP_RegisterEvent("Player_Cuffed","EventCuffed")
}

public plugin_natives()
	set_native_filter("gun_native_filter")

// an older TSX has no ts_bindweapons: the plugin loads without it (trap 0) and a call of it, should one still come, does nothing and says nothing (trap 1)
public gun_native_filter(const name[],index,trap)
{
	#pragma unused index

	if(!equal(name,"ts_bindweapons"))
		return PLUGIN_CONTINUE

	if(!trap)
		g_NoBind = true

	return PLUGIN_HANDLED
}

public plugin_init()
{
	// a gun picked up off the ground: TS's WorldGun hands it over when the player uses it
	RegisterHam(Ham_Use,"TSWorldGun","GunGroundUse",0)
	RegisterHam(Ham_Use,"TSWorldGun","GunGroundUsed",1)

	ARP_RegisterCmd("arp_storegun","CmdStore","- puts the weapon in your hands into your inventory, with its rounds and attachments")
	ARP_RegisterChat("/store","CmdStore","- puts the weapon in your hands into your inventory")
	register_srvcmd("arp_h9_guns_list","CmdList")

	// TS's drop key and the weapon bar's right click (drop_<n>), for a gun its item holds
	new cmd[16]
	register_clcmd("drop","CmdDrop")
	for(new weapon = 1;weapon < TS_MAX_WEAPONS;weapon++)
	{
		formatex(cmd,15,"drop_%d",weapon)
		register_clcmd(cmd,"CmdDrop")
	}
	register_event("DeathMsg","EventDeath","a")

	p_TeamplayOn = get_cvar_pointer("arp_teamplay_on")

	for(new weapon;weapon < TS_MAX_WEAPONS;weapon++)
		g_WItem[weapon] = -1

	set_task(1.0,"gun_tick",GUN_TASK,_,_,"b")
	set_task(0.1,"gun_held_tick",GUN_HELD_TASK,_,_,"b")
	set_task(0.1,"gun_owed_task",GUN_OWED_TASK,_,_,"b")
}

public ARP_Error(const Reason[])
{
	#pragma unused Reason

	remove_task(GUN_TASK)
	remove_task(GUN_HELD_TASK)
	remove_task(GUN_OWED_TASK)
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
	g_HAll -= g_HN[id]
	g_HN[id] = 0
	g_PickGun[id] = 0
	g_Owed[id][0] = g_Owed[id][1] = 0
	gun_bind(id)
}

public client_disconnected(id)
{
	if(id < 1 || id > MAX_PLAYERS)
		return

	g_HAll -= g_HN[id]
	g_HN[id] = 0
	gun_bind(id)
}

public ARP_H9_TeamChanged(id,oldteam,newteam)
{
	#pragma unused oldteam,newteam

	if(id >= 1 && id <= MAX_PLAYERS)
		g_Placed[id] = true
}

bool:gun_on()
	return get_pcvar_num(p_On) != 0

// the item ARP_TS registered for a weapon, 0 without one; the items are registered as the map starts, so each answer holds for the map
gun_item(weapon)
{
	if(weapon < 1 || weapon >= TS_MAX_WEAPONS)
		return 0

	if(g_WItem[weapon] >= 0)
		return g_WItem[weapon]

	if(!gun_call("H9_WeaponItem","ARP_TS.amxx"))
		return 0

	callfunc_push_int(weapon)
	g_WItem[weapon] = max(callfunc_end(),0)

	return g_WItem[weapon]
}

bool:gun_held_on()
	return gun_on() && get_pcvar_num(p_Held) != 0

// callfunc_begin into a plugin that runs: it takes a plugin that failed to load or is paused as well, and the call then fails with run time error 19.
// Which plugins run is looked at once a second at most
bool:gun_call(const func[],const file[])
{
	static names[8][32],states[8],Float:at[8],n
	new k
	while(k < n && !equal(names[k],file))
		k++
	if(k == n && n < sizeof(names))
		copy(names[n++],31,file)

	if(k >= n || get_gametime() >= at[k] || at[k] > get_gametime() + 2.0)
	{
		new plugin = is_plugin_loaded(file,true),t[2],status[16]
		if(plugin >= 0)
			get_plugin(plugin,t,1,t,1,t,1,t,1,status,charsmax(status))
		else
			status[0] = 0
		if(k < sizeof(names))
		{
			states[k] = equal(status,"running") || equal(status,"debug")
			at[k] = get_gametime() + 1.0
		}
		else if(!equal(status,"running") && !equal(status,"debug"))
			return false
	}

	return (k >= sizeof(names) || states[k]) && callfunc_begin(func,file) == 1
}

// a weapon its item may hold: one that has an item, not a blade or the grenade, which are thrown and stay TS's own
bool:gun_holdable(weapon)
{
	switch(weapon)
	{
		case 24,25,29,34,35,38,41: return false
	}

	return gun_item(weapon) > 0
}

// the weapon of an item, 0 for an item that is none
gun_weapon_of(item)
{
	for(new weapon = 1;item > 0 && weapon < TS_MAX_WEAPONS;weapon++)
		if(gun_item(weapon) == item)
			return weapon

	return 0
}

// the other weapon of a pair: of a single the pair, of a pair its single; 0 for none
gun_partner(weapon)
{
	for(new i;i < sizeof(g_Pairs);i++)
	{
		if(g_Pairs[i][0] == weapon)
			return g_Pairs[i][1]
		if(g_Pairs[i][1] == weapon)
			return g_Pairs[i][0]
	}

	return 0
}

// he carries the weapon, or its pair or single
bool:gun_owns(id,weapon)
{
	new info[TSWS_SIZE],other = gun_partner(weapon)

	return ts_weaponstate(id,weapon,info) || (other && ts_weaponstate(id,other,info))
}

// a single he holds by its item has become a pair with one from the ground
bool:gun_paired(id,weapon)
{
	new info[TSWS_SIZE]
	for(new i;i < sizeof(g_Pairs);i++)
		if(g_Pairs[i][1] == weapon && ts_weaponstate(id,g_Pairs[i][0],info))
			return true

	return false
}

bool:gun_restrained(id)
{
	if(!gun_call("H9_Restrained","ARP_JailMod.amxx"))
		return false

	callfunc_push_int(id)

	return callfunc_end() != 0
}

// the central database keeps the characters of this server
bool:gun_central()
{
	if(!gun_call("H9Central_Keeps","ARP_H9Central.amxx"))
		return false

	return callfunc_end() != 0
}

// a stored weapon becomes gear where there is one inventory (ARP_TS, H9_GearGun): 0: no gear is made of it, 1: done, 2: not now
gun_gear_make(id,weapon,attach)
{
	if(!cvar_exists("arp_h9_gear_on") || !get_cvar_num("arp_h9_gear_on") || !gun_call("H9_GearGun","ARP_TS.amxx"))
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
	if(!gun_call("H9Mech_Piloting","ARP_H9Mech.amxx"))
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

// the weapons he carries that are msscript's gear, a bit for each (two words): each has an item of its own already, and the game lets nobody but msscript take it
gun_gear_mask(id,out[2])
{
	new gear[160],one[8]
	out[0] = out[1] = 0
	if(!gun_gear(gear,159,"msscript_gear_guns",id))
		return

	for(new weapon = 1;weapon < TS_MAX_WEAPONS;weapon++)
	{
		formatex(one,7," %d ",weapon)
		if(contain(gear,one) >= 0)
			out[weapon / 32] |= 1 << (weapon % 32)
	}
}

// The item of a weapon has left him, and the game would not let go of the weapon: it is asked for again ten times a second, and until it is gone no item is made of it.
// One that is gear by now is msscript's, with its own item
gun_owed_tick(id)
{
	new info[TSWS_SIZE],gear[2],bool:asked
	if(gun_mech(id))
		return

	for(new weapon = 1;weapon < TS_MAX_WEAPONS;weapon++)
	{
		new word = weapon / 32,bit = 1 << (weapon % 32)
		if(!(g_Owed[id][word] & bit))
			continue

		if(!asked)
		{
			gun_gear_mask(id,gear)
			asked = true
		}
		if((gear[word] & bit) || !is_user_alive(id) || !ts_weaponstate(id,weapon,info) || ts_takeweapon(id,weapon,info))
			g_Owed[id][word] &= ~bit
	}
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

	// one that its item holds goes back into the item
	gun_held_check(id)
	new h = gun_held_weapon(id,weapon)
	if(h >= 0)
		gun_put_away(id,h,true)
	else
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

	// what an item holds goes back into it first
	gun_held_check(id)
	for(new h = g_HN[id] - 1;h >= 0;h--)
	{
		item = g_H[id][h][R_ITEM]
		if(gun_put_away(id,h,false) && n < max)
			items[n++] = item
	}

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

// the states the player has of an item: stored, and the one in his hands that the item holds
gun_kept_of(id,item)
{
	new kept = gun_held_find(id,item) >= 0 ? 1 : 0
	for(new n;n < g_SN[id];n++)
		if(g_S[id][n][R_ITEM] == item)
			kept++

	return kept
}

gun_forget(id,n)
{
	g_SN[id]--
	for(new i = n;i < g_SN[id];i++)
		gun_copy(g_S[id][i],g_S[id][i + 1])
}

// ARP_TS: the player uses a weapon's item. 0: it has no state, a new weapon is given; 1: done. The core takes one item as the handler returns, so a weapon the game
// refuses is put back here, and so is the item that holds the weapon in his hands (arp_h9_guns_held).
public H9Guns_Use(id,item)
{
	if(id < 1 || id > MAX_PLAYERS || !gun_on() || !is_user_alive(id))
		return 0

	new bool:held = gun_held_on() && g_Loaded[id]
	if(held)
	{
		// the item that holds the weapon in his hands puts it away
		gun_held_check(id)
		new h = gun_held_find(id,item)
		if(h >= 0)
		{
			gun_put_away(id,h,true)
			gun_put_back(id,item)
			ARP_SaveUser(id)
			return 1
		}

		// a weapon like it that is TS's own is in his hands or at his belt: one item, one weapon
		new weapon = gun_weapon_of(item)
		if(gun_holdable(weapon) && gun_owns(id,weapon))
		{
			new name[33]
			ARP_GetItemName(item,name,32)
			client_print(id,print_chat,"[ARP] You carry a weapon like the %s already. Store that one first.",name)
			gun_put_back(id,item)
			return 1
		}
	}

	for(new n;n < g_SN[id];n++)
	{
		if(g_S[id][n][R_ITEM] != item)
			continue

		new info[TSWS_SIZE]
		for(new i;i < TSWS_SIZE;i++)
			info[i] = g_S[id][n][R_STATE + i]

		new made = gun_gear_make(id,g_S[id][n][R_WEAPON],info[TSWS_ATTACH]),name[33]
		if(!made)
			ARP_GetItemName(item,name,32)
		if(made == 2 || (!made && !gun_owns(id,g_S[id][n][R_WEAPON]) && h9_slots_refuse(id,g_S[id][n][R_WEAPON],name)))
			ARP_SetUserItemNum(id,item,ARP_GetUserItemNum(id,item) + 1)
		else if(made == 1)
			gun_forget(id,n)
		else if(ts_putweapon(id,g_S[id][n][R_WEAPON],info,TSPUT_HOLD))
		{
			// its item holds it: the state is the weapon's from now on
			if(held && gun_holdable(g_S[id][n][R_WEAPON]) && g_HN[id] < GUN_HELD && !gun_paired(id,g_S[id][n][R_WEAPON]))
			{
				gun_link(id,g_S[id][n][R_WEAPON],item,info)
				if(!gun_put_back(id,item))
					gun_unlink(id,g_HN[id] - 1)
			}
			gun_forget(id,n)
		}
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
	if(id < 1 || id > MAX_PLAYERS || (!g_SN[id] && !g_HN[id] && !g_LSeq && num <= old))
		return

	new Float:now = get_gametime()

	if(num > old)
	{
		// the item that holds the weapon in his hands, given back as its use ends
		if(g_PutId == id && g_PutItem == item && g_PutAt == now)
		{
			g_PutId = 0
			return
		}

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

	// the one its item holds in his hands counts, and goes last
	new h = gun_held_find(id,item),hand = h >= 0 ? 1 : 0
	for(new n = g_SN[id] - 1;n >= 0 && kept + hand > num;n--)
	{
		if(g_S[id][n][R_ITEM] != item)
			continue

		if(gun_leave(id,g_S[id][n],gone,into,now))
			went = true

		gun_forget(id,n)
		kept--
	}

	if(hand && kept + hand > num)
	{
		new row[GUN_ROW]
		gun_unhold(id,h,row)
		if(gun_leave(id,row,gone,into,now))
			went = true
	}

	if(went)
		gun_write(id)
}

// a state leaves the player with its item: for good, into a container that lasts, to the one whose count of it rose in this moment, or loose. True for the first two
bool:gun_leave(id,const row[GUN_ROW],bool:gone,bool:into,Float:now)
{
	if(gone || (into && gun_box_in(row)))
		return true

	if(g_RiseNum > 0 && g_RiseId != id && g_RiseItem == row[R_ITEM] && g_RiseAt == now && g_SN[g_RiseId] < GUN_STATES)
	{
		g_RiseNum--
		gun_copy(g_S[g_RiseId][g_SN[g_RiseId]++],row)
	}
	else
		gun_loose(id,row,now)

	return false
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

// ---------------------------------------------------------------------------------------------------------------------- held by its item (arp_h9_guns_held)

gun_held_find(id,item)
{
	for(new h;h < g_HN[id];h++)
		if(g_H[id][h][R_ITEM] == item)
			return h

	return -1
}

gun_held_weapon(id,weapon)
{
	for(new h;weapon > 0 && h < g_HN[id];h++)
		if(g_H[id][h][R_WEAPON] == weapon)
			return h

	return -1
}

gun_link(id,weapon,item,const info[TSWS_SIZE])
{
	if(g_HN[id] >= GUN_HELD)
		return

	new h = g_HN[id]++
	g_H[id][h][R_WEAPON] = weapon
	g_H[id][h][R_ITEM] = item
	for(new i;i < TSWS_SIZE;i++)
		g_H[id][h][R_STATE + i] = info[i]
	g_HAll++
	gun_bind(id)
}

// The game is told which weapons in his hands their items hold (ts_bindweapons); unbind: none, before the game is asked to take one (it refuses a bound weapon)
gun_bind(id,bool:unbind = false)
{
	// a mech's pilot: the game library keeps his weapons by the mech's own mark (ARP_H9Mech), and his mask is left as it is
	if(g_NoBind || id < 1 || id > MAX_PLAYERS || !is_user_connected(id) || (is_user_alive(id) && gun_mech(id)))
		return

	new low,high
	for(new h;!unbind && h < g_HN[id];h++)
	{
		new weapon = g_H[id][h][R_WEAPON]
		if(weapon < 32)
			low |= 1 << weapon
		else
			high |= 1 << (weapon - 32)
	}

	ts_bindweapons(id,low,high)
}

// what TS mounts on a weapon by itself (msscript's MSEquip_Builtin): never the item's, never on its tile
gun_builtin(weapon)
{
	switch(weapon)
	{
		case 6,28: return TSA_SILENCER
		case 15,18,40: return TSA_SCOPE
	}

	return 0
}

gun_unlink(id,h)
{
	if(h < 0 || h >= g_HN[id])
		return

	g_HN[id]--
	g_HAll--
	for(new i = h;i < g_HN[id];i++)
		gun_copy(g_H[id][i],g_H[id][i + 1])
	gun_bind(id)
}

// The core takes one of the item as its use ends: the one that holds the weapon in his hands is given back first, with no state. False when it did not come back
bool:gun_put_back(id,item)
{
	new had = ARP_GetUserItemNum(id,item)
	g_PutId = id
	g_PutItem = item
	g_PutAt = get_gametime()
	ARP_SetUserItemNum(id,item,had + 1)
	g_PutId = 0

	return ARP_GetUserItemNum(id,item) > had
}

// The weapon goes from his hands back into the item that holds it, which keeps its state. False when it stays: no room for its state, or the game kept it
bool:gun_put_away(id,h,bool:tell)
{
	new weapon = g_H[id][h][R_WEAPON],item = g_H[id][h][R_ITEM],info[TSWS_SIZE]
	if(g_SN[id] >= GUN_STATES)
	{
		if(tell)
			client_print(id,print_chat,"[ARP] You cannot store more weapons.")
		return false
	}

	gun_bind(id,true)
	if(!ts_takeweapon(id,weapon,info))
	{
		gun_bind(id)
		if(tell)
			client_print(id,print_chat,"[ARP] You cannot store it now.")
		return false
	}

	gun_unlink(id,h)
	gun_keep(id,weapon,item,info)

	if(tell)
	{
		new name[33]
		ARP_GetItemName(item,name,32)
		if(info[TSWS_RESERVE] || info[TSWS_CLIP] > 1)
			client_print(id,print_chat,"[ARP] You put away the %s: %d rounds in it, %d spare.",name,info[TSWS_CLIP],info[TSWS_RESERVE])
		else
			client_print(id,print_chat,"[ARP] You put away the %s.",name)
	}

	return true
}

// The item that holds the weapon leaves him, and the weapon his hands: row is its state, as it is now, or as it was last seen when the game threw it
gun_unhold(id,h,row[GUN_ROW])
{
	new info[TSWS_SIZE],weapon = g_H[id][h][R_WEAPON]
	gun_copy(row,g_H[id][h])
	gun_bind(id,true)
	if(ts_takeweapon(id,weapon,info))
	{
		for(new i;i < TSWS_SIZE;i++)
			row[R_STATE + i] = info[i]
	}
	else
	{
		gun_ground(id,weapon)
		// refused, and still in his hands: without this gun_tick made a new item of it every second, and each could be dropped in turn
		if(is_user_alive(id) && ts_weaponstate(id,weapon,info))
			g_Owed[id][weapon / 32] |= 1 << (weapon % 32)
	}

	gun_unlink(id,h)
}

// The weapon stays in his hands as TS's own and its item is used up, as stock ARP has it
gun_release(id,h)
{
	new item = g_H[id][h][R_ITEM]
	gun_unlink(id,h)
	H9Guns_Gone(id,item)
	ARP_SetUserItemNum(id,item,max(ARP_GetUserItemNum(id,item) - 1,0))
}

// The weapon is no longer in his hands: back into its item with the state last seen
gun_stow_seen(id,h)
{
	new info[TSWS_SIZE]
	for(new i;i < TSWS_SIZE;i++)
		info[i] = g_H[id][h][R_STATE + i]

	new weapon = g_H[id][h][R_WEAPON],item = g_H[id][h][R_ITEM]
	gun_unlink(id,h)
	gun_keep(id,weapon,item,info)
}

// What the game threw of a held weapon near him (TS's WorldGun: a death, a disarm, a drop not seen here) does not stay on the ground. True when it was there
bool:gun_ground(id,weapon)
{
	if(weapon < 1 || weapon >= TS_MAX_WEAPONS || !g_WorldModel[weapon][0])
		return false

	// a pair is thrown as two of its single
	new want = 1
	for(new i;i < sizeof(g_Pairs);i++)
		if(g_Pairs[i][0] == weapon)
			want = 2

	new ent,found,model[64],Float:here[3],Float:there[3]
	pev(id,pev_origin,here)
	while(found < want && (ent = engfunc(EngFunc_FindEntityByString,ent,"classname","WorldGun")) > 0)
	{
		// the game clears a thrown gun's owner as it lands
		new owner = pev(ent,pev_owner)
		if((owner && owner != id) || (pev(ent,pev_flags) & FL_KILLME))
			continue

		pev(ent,pev_model,model,63)
		pev(ent,pev_origin,there)
		if(!equal(model,g_WorldModel[weapon]) || get_distance_f(here,there) > GUN_GROUND)
			continue

		set_pev(ent,pev_solid,SOLID_NOT)
		set_pev(ent,pev_effects,pev(ent,pev_effects) | EF_NODRAW)
		set_pev(ent,pev_flags,pev(ent,pev_flags) | FL_KILLME)
		found++
	}

	return found > 0
}

// Each weapon its item holds is still in his hands, or is settled now: the switch went off, or it became a pair with one from the ground (TS's own, its item used
// up); he is cuffed or jailed (put away); it is gone from him (back into the item, or the item used up when somebody else has it)
gun_held_check(id)
{
	if(id < 1 || id > MAX_PLAYERS || !g_HN[id])
		return

	if(!is_user_connected(id))
	{
		g_HAll -= g_HN[id]
		g_HN[id] = 0
		return
	}

	new bool:alive = is_user_alive(id) != 0,bool:on = gun_held_on(),info[TSWS_SIZE]
	if(alive && gun_mech(id))
		return

	for(new h = g_HN[id] - 1;h >= 0;h--)
	{
		new weapon = g_H[id][h][R_WEAPON]
		if(alive && ts_weaponstate(id,weapon,info))
		{
			for(new i;i < TSWS_SIZE;i++)
				g_H[id][h][R_STATE + i] = info[i]

			if(!on || gun_paired(id,weapon))
				gun_release(id,h)
			else if(gun_restrained(id) && !gun_put_away(id,h,false))
				gun_release(id,h)
			continue
		}

		if(gun_ground(id,weapon) || !alive)
			gun_stow_seen(id,h)
		else
			gun_release(id,h)
	}
}

public gun_held_tick()
{
	if(g_HAll <= 0)
		return

	for(new id = 1;id <= MAX_PLAYERS;id++)
		if(g_HN[id])
			gun_held_check(id)
}

public gun_owed_task()
{
	for(new id = 1;id <= MAX_PLAYERS;id++)
		if((g_Owed[id][0] || g_Owed[id][1]) && is_user_connected(id))
			gun_owed_tick(id)
}

// TS's drop key (the weapon in his hands) and the weapon bar's right click (drop_<n>): a weapon its item holds is dropped as that item, out of the hands and out of
// the inventory in one step, as the window drops it; a cuffed or jailed player puts it away
public CmdDrop(id)
{
	// a mech's pilot: his weapons are the mech's, and ARP_H9Mech answers his drop key
	if(id < 1 || id > MAX_PLAYERS || !g_HN[id] || !is_user_alive(id) || gun_mech(id))
		return PLUGIN_CONTINUE

	new cmd[16],weapon,dummy
	read_argv(0,cmd,15)
	if(equal(cmd,"drop_",5))
		weapon = str_to_num(cmd[5])
	else
		weapon = ts_getuserwpn(id,dummy,dummy,dummy,dummy)

	gun_held_check(id)
	new h = gun_held_weapon(id,weapon)
	if(h < 0)
		return PLUGIN_CONTINUE

	if(gun_restrained(id))
	{
		gun_put_away(id,h,false)
		return PLUGIN_HANDLED
	}

	// the window's drop says why it could not; ARP's own drop where his items are in no cells
	new item = g_H[id][h][R_ITEM],done = -1
	if(gun_call("H9Inv_DropOne","ARP_Inventory.amxx"))
	{
		callfunc_push_int(id)
		callfunc_push_int(item)
		done = callfunc_end()
	}

	if(done < 0 && ARP_UserDropItem(id,item,1) != ARP_ITEM_OK)
		client_print(id,print_chat,"[ARP] You cannot drop that now.")

	return PLUGIN_HANDLED
}

// cuffs go on: what his items hold goes back into them before Apollo RP has him drop his weapons
public EventCuffed(Name[],Data[],Len)
{
	#pragma unused Name

	new id = Len >= 3 ? Data[0] : 0
	if(id < 1 || id > MAX_PLAYERS || !Data[2] || !g_HN[id])
		return PLUGIN_CONTINUE

	gun_held_check(id)
	for(new h = g_HN[id] - 1;h >= 0;h--)
		if(!gun_put_away(id,h,false))
			gun_release(id,h)

	return PLUGIN_CONTINUE
}

// what the game threw of a held weapon as he died goes back into its item (the body has his items when arp_h9_deathloot is on: ARP_H9_ItemCount took them first)
public EventDeath()
{
	new id = read_data(2)
	if(id >= 1 && id <= MAX_PLAYERS && g_HN[id])
		gun_held_check(id)
}

// ARP_TS (callfunc): an item gave a weapon, which is in his hands now. With arp_h9_guns_held 1 the item stays in its cell while it is there and holds it.
// 1: done; 0: not here (the item is used up, as stock ARP); 2: the game did not give the weapon, and the item is to be given back
public H9Guns_Hold(id,weapon,item)
{
	if(id < 1 || id > MAX_PLAYERS || !gun_held_on() || !g_Loaded[id] || !is_user_alive(id) || !gun_holdable(weapon) || gun_item(weapon) != item)
		return 0

	new info[TSWS_SIZE]
	if(!ts_weaponstate(id,weapon,info))
		return 2

	if(g_HN[id] >= GUN_HELD || gun_held_find(id,item) >= 0 || gun_held_weapon(id,weapon) >= 0 || gun_paired(id,weapon) || gun_mech(id))
		return 0

	gun_link(id,weapon,item,info)
	if(!gun_put_back(id,item))
	{
		gun_unlink(id,g_HN[id] - 1)
		return 0
	}

	return 1
}

// A gun on the ground (TS's WorldGun) is used: what he carries now, to see after the game's own use which weapon it gave him
public GunGroundUse(ent,caller,activator,type,Float:value)
{
	#pragma unused caller,type,value

	new id = activator
	if(id < 1 || id > MAX_PLAYERS || !gun_held_on() || !g_Loaded[id] || !is_user_alive(id) || gun_mech(id) || gun_restrained(id))
		return HAM_IGNORED

	gun_carried(id,g_PickHad[id])
	g_PickGun[id] = ent

	return HAM_IGNORED
}

// ... and after it: a single new weapon, with an item, that is no pair, becomes that item, held as it was handed over, when the inventory has room for it
public GunGroundUsed(ent,caller,activator,type,Float:value)
{
	#pragma unused caller,type,value

	new id = activator
	if(id < 1 || id > MAX_PLAYERS || g_PickGun[id] != ent)
		return HAM_IGNORED

	g_PickGun[id] = 0
	if(!gun_held_on() || !is_user_alive(id))
		return HAM_IGNORED

	new now[2],got
	gun_carried(id,now)
	for(new weapon = 1;weapon < TS_MAX_WEAPONS;weapon++)
	{
		new bit = weapon < 32 ? 1 << weapon : 1 << (weapon - 32),word = weapon < 32 ? 0 : 1
		if((now[word] & bit) && !(g_PickHad[id][word] & bit))
		{
			if(got)
				return HAM_IGNORED // two came (a pair): TS's own
			got = weapon
		}
	}

	new gear[2]
	if(got)
		gun_gear_mask(id,gear)
	if(got && !(gear[got / 32] & (1 << (got % 32))) && gun_adopt(id,got,true))
	{
		new name[33]
		ARP_GetItemName(gun_item(got),name,32)
		client_print(id,print_chat,"[ARP] The %s is in your inventory, in your hands.",name)
		ARP_SaveUser(id)
	}

	return HAM_IGNORED
}

// A gun he carries that is TS's own becomes the item that holds it: one picked up off the ground (fresh: a new one of the item), or one TS's spawn,
// a job, a mech he climbs out of or any other give handed him (not fresh: one of the item he has that has no state of its own holds it, and only when
// none is free a new one comes, so that the spawns of a life do not pile items up). Nothing for a gun with no item, a blade, the grenade, a pair, one
// held already, or no room. True when it is held now
bool:gun_adopt(id,weapon,bool:fresh)
{
	new item = gun_item(weapon),info[TSWS_SIZE]
	if(!gun_holdable(weapon) || !item || gun_paired(id,weapon) || gun_held_find(id,item) >= 0 || gun_held_weapon(id,weapon) >= 0 || g_HN[id] >= GUN_HELD)
		return false
	if(!ts_weaponstate(id,weapon,info))
		return false

	if(!fresh && gun_kept_of(id,item) < ARP_GetUserItemNum(id,item))
	{
		gun_link(id,weapon,item,info)
		return true
	}

	if(ARP_InvRoom(id,item,1) < 1)
		return false

	gun_link(id,weapon,item,info)
	if(!gun_put_back(id,item))
	{
		gun_unlink(id,g_HN[id] - 1)
		return false
	}

	return true
}

// the weapons he carries, a bit for each (two words)
gun_carried(id,out[2])
{
	new info[TSWS_SIZE]
	out[0] = 0
	out[1] = 0
	for(new weapon = 1;weapon < TS_MAX_WEAPONS;weapon++)
		if(weapon != GUN_FLAG && ts_weaponstate(id,weapon,info))
		{
			if(weapon < 32)
				out[0] |= 1 << weapon
			else
				out[1] |= 1 << (weapon - 32)
		}
}

// ARP_TS (callfunc): the item that holds this weapon in his hands, 0 for none
public H9Guns_HeldItem(id,weapon)
{
	if(id < 1 || id > MAX_PLAYERS)
		return 0

	new h = gun_held_weapon(id,weapon)

	return h >= 0 ? g_H[id][h][R_ITEM] : 0
}

// ARP_Inventory (callfunc): the items that hold the weapons in his hands, for the window's marks. How many went into items
public H9Guns_HeldItems(id,items[],max)
{
	if(id < 1 || id > MAX_PLAYERS)
		return 0

	new n
	for(new h;h < g_HN[id] && n < max;h++)
		items[n++] = g_H[id][h][R_ITEM]

	return n
}

// ARP_Inventory (callfunc): what is mounted on the guns of an item, for the window to draw on its tile as it does for gear (silencer 1, laser sight 2, flashlight 4,
// scope 8: TS's TSA_* bits are the same): what every one of them that has a state agrees on, 0 when they differ; 0 without arp_h9_guns_held
public H9Guns_Attach(id,item)
{
	if(id < 1 || id > MAX_PLAYERS || item < 1 || !gun_held_on())
		return 0

	new attach = -1,num = ARP_GetUserItemNum(id,item),states
	for(new h;h < g_HN[id];h++)
		if(g_H[id][h][R_ITEM] == item)
		{
			states++
			attach = gun_attach_join(attach,gun_row_attach(g_H[id][h]))
		}
	for(new n;n < g_SN[id];n++)
		if(g_S[id][n][R_ITEM] == item)
		{
			states++
			attach = gun_attach_join(attach,gun_row_attach(g_S[id][n]))
		}

	// one without a state is a new one, with nothing on it
	if(states < num)
		attach = gun_attach_join(attach,0)

	return attach > 0 ? attach & 15 : 0
}

gun_attach_join(was,attach)
	return was < 0 || was == (attach & 15) ? attach & 15 : 0

// what is mounted on a state's weapon that is the item's (not what TS mounts by itself)
gun_row_attach(const row[GUN_ROW])
	return row[R_STATE + TSWS_ATTACH] & 15 & ~(gun_builtin(row[R_WEAPON]) | gun_builtin(gun_partner(row[R_WEAPON])))

// ARP_Inventory (callfunc): what is mounted on each one of an item he has, in the order his cells hold them: the one in his hands first, then the stored ones,
// then 0 for each new one. How many went into out
public H9Guns_UnitAttach(id,item,out[],max)
{
	if(id < 1 || id > MAX_PLAYERS || item < 1 || !gun_held_on())
		return 0

	new num = min(ARP_GetUserItemNum(id,item),max),n
	for(new h;h < g_HN[id] && n < num;h++)
		if(g_H[id][h][R_ITEM] == item)
			out[n++] = gun_row_attach(g_H[id][h])
	for(new s;s < g_SN[id] && n < num;s++)
		if(g_S[id][s][R_ITEM] == item)
			out[n++] = gun_row_attach(g_S[id][s])
	while(n < num)
		out[n++] = 0

	return n
}

// ARP_Inventory (callfunc): a number that changes when what is mounted on the guns of his items changes, asked four times a second for an open window
public H9Guns_AttachSign(id)
{
	if(id < 1 || id > MAX_PLAYERS || !gun_held_on())
		return 0

	new sign = g_HN[id] * 7919 + g_SN[id]
	for(new h;h < g_HN[id];h++)
		sign = sign * 31 + g_H[id][h][R_ITEM] * 16 + gun_row_attach(g_H[id][h])
	for(new n;n < g_SN[id];n++)
		sign = sign * 31 + g_S[id][n][R_ITEM] * 16 + gun_row_attach(g_S[id][n])

	return sign
}

// ARP_TS (callfunc, ARP_H9Wanted's seizure): a weapon its item holds is taken for good with its item. 1 when it was one
public H9Guns_Take(id,weapon)
{
	if(id < 1 || id > MAX_PLAYERS)
		return 0

	new h = gun_held_weapon(id,weapon)
	if(h < 0)
		return 0

	new item = g_H[id][h][R_ITEM],info[TSWS_SIZE]
	gun_bind(id,true)
	ts_takeweapon(id,weapon,info)
	gun_unlink(id,h)
	H9Guns_Gone(id,item)
	ARP_SetUserItemNum(id,item,max(ARP_GetUserItemNum(id,item) - 1,0))

	return 1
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
		if(!g_Loaded[id] || !is_user_connected(id) || !is_user_alive(id))
			continue

		if((p_TeamplayOn && get_pcvar_num(p_TeamplayOn) && !g_Placed[id]) || gun_restrained(id) || gun_mech(id))
			continue

		if(g_PN[id] && g_PTries[id] < GUN_TRIES)
			gun_back(id)

		// the guns TS's spawn or a job gave him are items too, as bought ones (arp_h9_guns_held)
		if(gun_held_on())
		{
			new carried[2],gear[2],adopted
			gun_carried(id,carried)
			if(carried[0] || carried[1])
				gun_gear_mask(id,gear)

			// one that is gear has its item: what was made of it here before is taken back
			for(new h = g_HN[id] - 1;h >= 0;h--)
				if(gear[g_H[id][h][R_WEAPON] / 32] & (1 << (g_H[id][h][R_WEAPON] % 32)))
				{
					gun_release(id,h)
					adopted++
				}

			for(new weapon = 1;weapon < TS_MAX_WEAPONS;weapon++)
			{
				new word = weapon / 32,bit = 1 << (weapon % 32)
				if((carried[word] & bit) && !((gear[word] | g_Owed[id][word]) & bit) && gun_held_weapon(id,weapon) < 0 && !gun_pending(id,weapon) && gun_adopt(id,weapon,false))
					adopted++
			}
			if(adopted)
				ARP_SaveUser(id)
		}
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

			// one its item held: nothing while the item is not there any more; held again, or else the item keeps its state
			new item = g_P[id][n][R_ITEM]
			if(item && (gun_kept_of(id,item) >= ARP_GetUserItemNum(id,item) || !gun_held_on() || g_HN[id] >= GUN_HELD || gun_held_find(id,item) >= 0 ||
				gun_owns(id,weapon)))
			{
				if(gun_kept_of(id,item) < ARP_GetUserItemNum(id,item))
					gun_keep(id,weapon,item,info)
				g_P[id][n][R_WEAPON] = 0
				continue
			}

			if(ts_putweapon(id,weapon,info,hold ? TSPUT_ASWAS|TSPUT_HOLD : TSPUT_ASWAS))
			{
				if(item)
					gun_link(id,weapon,item,info)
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
// one entry per weapon, ";" between them: w (held by its item, arp_h9_guns_held), s (stored) or c (carried), the weapon's number and its state; h and the number
// of the one in the hands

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
	new pos,row[GUN_ROW],info[TSWS_SIZE],hold = g_PHold[id],bool:alive = is_user_alive(id) != 0
	text[0] = 0

	// the held ones first, so that they come before the stored ones of their item when its count is shared out; a dead player's is its item's state
	for(new h;h < g_HN[id];h++)
	{
		gun_copy(row,g_H[id][h])
		if(alive && ts_weaponstate(id,row[R_WEAPON],info))
			for(new i;i < TSWS_SIZE;i++)
				row[R_STATE + i] = info[i]
		pos = gun_row(text,len,pos,alive ? 'w' : 's',row)
	}

	for(new n;n < g_PN[id];n++)
		if(g_P[id][n][R_ITEM])
			pos = gun_row(text,len,pos,'w',g_P[id][n])

	for(new n;n < g_SN[id];n++)
		pos = gun_row(text,len,pos,'s',g_S[id][n])

	for(new n;n < g_PN[id];n++)
		if(!g_P[id][n][R_ITEM])
			pos = gun_row(text,len,pos,'c',g_P[id][n])

	// a mech's pilot carries the mech's weapons, which are not his
	if(gun_on() && is_user_alive(id) && !gun_mech(id))
	{
		// what is gear is kept as an item already
		new gear[160],one[8]
		gun_gear(gear,159,"msscript_gear_guns",id)

		for(new weapon = 1,n;weapon < TS_MAX_WEAPONS && n < GUN_CARRY;weapon++)
		{
			if(weapon == GUN_FLAG || gun_pending(id,weapon) || gun_held_weapon(id,weapon) >= 0 || !ts_weaponstate(id,weapon,info))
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
	new row[GUN_ROW],tag,items[GUN_STATES + GUN_CARRY][2],kinds,info[TSWS_SIZE]

	// what the items of the character before held goes with them
	for(new h = g_HN[id] - 1;h >= 0;h--)
	{
		gun_bind(id,true)
		ts_takeweapon(id,g_H[id][h][R_WEAPON],info)
		gun_unlink(id,h)
	}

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
		else if((tag == 's' && g_SN[id] < GUN_STATES) || (tag == 'w' && g_PN[id] < GUN_CARRY && !gun_pending(id,row[R_WEAPON])))
		{
			// never more states than the player has of the item; a held one is handed back held (gun_back)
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

			if(items[k][1]-- <= 0)
				continue

			if(tag == 'w')
				gun_copy(g_P[id][g_PN[id]++],row)
			else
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
		if(!is_user_connected(id) || (!g_Loaded[id] && !g_SN[id] && !g_HN[id]))
			continue

		get_user_name(id,name,32)
		gun_text(id,text,charsmax(text))
		server_print("#%d %s: loaded %d, stored %d, held by their items %d, to hand back %d: %s",id,name,g_Loaded[id],g_SN[id],g_HN[id],g_PN[id],text)
	}

	for(new i;i < GUN_LOOSE;i++)
		if(g_LOrder[i])
			loose++
	server_print("arp_h9_guns %d, arp_h9_guns_held %d, loose states %d, in containers %d",get_pcvar_num(p_On),get_pcvar_num(p_Held),loose,ArraySize(g_Box))

	return PLUGIN_HANDLED
}
