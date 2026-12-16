#include <amxmodx>
#include <amxmisc>
#include <fakemeta>
#include <ApolloRP>
#include <ApolloRP_Chat>
#include <ApolloRP_Items>
#include <ApolloRP_Player>
#include <ApolloRP_Events>
#include <ApolloRP_H9Teams>
#include <ApolloRP_H9Cfg>

// H9: ARP_H9Shielding -- combat shielding, a worn field that takes damage before armour and health (arp_h9_shielding 1; docs\ARP_SHIELDING.txt).
//
// FOUR KINDS: yellow, green, blue and violet. Using the item, /shield or the command arp_shield switches it on and off; one is on at a time, and using another changes over to it.
// At nothing left the shell breaks and the item is used up. Blue and violet come back, while on and not hit for a time. Violet is made only of Voidstone, at a Crafting Bench
// (crafting_craft.ini); a game library without violet (the cvar h9_shielding_violet) is told it is blue, and draws it so.
//
// THE POINTS are counted by the game library while one is on (reTS\dlls\h9_shielding.cpp: the command h9_shielding), because every source of damage comes by there. It tells this
// plugin of every change with arp_h9_shield_ev, and of the end. A shell is taken for switched off only when the library says so.
//
// WHAT AN ITEM HAS LEFT is the item itself, so it goes wherever the item goes: a body, a pack, another player, a hold, another server. A full one is an ordinary item by its name, which is
// what the shops and the settings name. A used one is an item with a key, "shield:<colour>#<points>" (ARP_RegisterGear), which the books keep in place of a name. A change turns the one
// into the other in the player's inventory: in steps of SH_STEP points, rounded down, and at most once in SH_GAP seconds, since each turn writes to the database.
//
// A MECH'S PILOT (ARP_H9Mech) has the mech's armour and no shielding: climbing in switches his off (H9Shield_Off), and none is switched on while he pilots (H9Mech_Piloting).
//
// OTHER PLUGINS: ARP_NPCs calls H9Shield_Price and H9Shield_Buy for the recruiters' sale of the green one; ARP_Inventory asks H9Shield_WornItem for the window's WORN mark. ARP_H9_ShieldTook(id,by) is fired when a player's shielding took another player's
// blow: one that it took whole costs no health, and whoever counts blows by health does not see it. ARP_H9_ShieldHit(id) is fired at every hit it took, whoever or whatever did it.

#define SH_KINDS  256       // full and used ones that this map has met
#define SH_STEP   5
#define SH_GAP    1.0
#define SH_BEAT   0.25

#define EV_HIT    1         // h9_shielding.cpp
#define EV_BACK   2
#define EV_BROKE  3
#define EV_DIED   4
#define EV_OFF    5

#define YELLOW    0
#define GREEN     1
#define BLUE      2
#define VIOLET    3
#define COLOURS   4

new const g_Prefix[COLOURS][] = {"shield:yellow#","shield:green#","shield:blue#","shield:violet#"}
new const g_Name[COLOURS][] = {"Combat Shielding (Yellow)","Combat Shielding (Green)","Combat Shielding (Blue)","Combat Shielding (Violet)"}
new const g_Desc[COLOURS][] =
{
	"A field that stops damage. Use it to switch it on or off.",
	"A strong field that stops damage. Use it: on or off.",
	"A very strong field. It recharges while on. Illegal.",
	"The strongest field, cut from Voidstone. It recharges. Illegal."
}
new const g_Sounds[][] = {"on","off","hit1","hit2","hit3","low","break","recharge"}

new p_On
new p_Most[COLOURS]
new p_Rate
new p_Delay
new p_Fall
new p_Price
new g_Fwd
new g_FwdHit
new bool:g_Ready                         // the items are registered and the sounds precached

new g_Kinds
new g_KindItem[SH_KINDS]                 // the item's number
new g_KindColour[SH_KINDS]
new g_KindPoints[SH_KINDS]               // 0: a full one

new g_On[MAX_PLAYERS + 1]                // the item that is on, 0: none
new g_Colour[MAX_PLAYERS + 1]
new g_Points[MAX_PLAYERS + 1]            // what it has left, as the library said last
new g_Next[MAX_PLAYERS + 1]              // the item to change over to, once this one is off
new bool:g_Turn[MAX_PLAYERS + 1]         // this plugin changes the counts
new Float:g_TurnAt[MAX_PLAYERS + 1]

public plugin_precache()
{
	if(!h9_cfg_num("arp_h9_shielding",0))
		return

	new path[64]
	for(new i;i < sizeof g_Sounds;i++)
	{
		formatex(path,charsmax(path),"sound/h9_shield/%s.wav",g_Sounds[i])
		if(!file_exists(path,true))
		{
			log_amx("[ARP] shielding: %s is missing: nobody can switch one on.",path)
			return
		}
	}
	for(new i;i < sizeof g_Sounds;i++)
	{
		formatex(path,charsmax(path),"h9_shield/%s.wav",g_Sounds[i])
		precache_sound(path)
	}

	g_Ready = true
}

public plugin_init()
{
	register_plugin("ARP - H9 Shielding","1.0","HAVOC 9")

	p_On = register_cvar("arp_h9_shielding","0")
	p_Most[YELLOW] = register_cvar("arp_h9_shielding_yellow","100")
	p_Most[GREEN] = register_cvar("arp_h9_shielding_green","200")
	p_Most[BLUE] = register_cvar("arp_h9_shielding_blue","350")
	p_Most[VIOLET] = register_cvar("arp_h9_shielding_violet","500")
	p_Rate = register_cvar("arp_h9_shielding_recharge","5")
	p_Delay = register_cvar("arp_h9_shielding_delay","12")
	p_Fall = register_cvar("arp_h9_shielding_fall","0")
	p_Price = register_cvar("arp_h9_shielding_price","20000")

	g_Fwd = CreateMultiForward("ARP_H9_ShieldTook",ET_IGNORE,FP_CELL,FP_CELL)
	g_FwdHit = CreateMultiForward("ARP_H9_ShieldHit",ET_IGNORE,FP_CELL)

	ARP_RegisterCmd("arp_shield","CmdShield","- switches your combat shielding on or off")
	ARP_RegisterChat("/shield","CmdShield","- switches your combat shielding on or off")
	ARP_RegisterEvent("Item_Drop","EventDrop")
	ARP_RegisterEvent("Item_Give","EventGive")
	register_srvcmd("arp_h9_shield_ev","CmdEvent")
	register_srvcmd("arp_h9_shield_list","CmdList")

	set_task(SH_BEAT,"Tick",_,_,_,"b")
}

public ARP_Init()
	ARP_RegisterPlugin("H9 Shielding","1.0","HAVOC 9","Combat shielding")

public ARP_Error(const Reason[])
	pause("d")

// ---------------------------------------------------------------------------------------------------------------------- the items

public ARP_RegisterItems()
{
	if(!h9_cfg_num("arp_h9_shielding",0))
		return

	for(new c;c < COLOURS;c++)
		kind_add(ARP_RegisterItem(g_Name[c],"Shield",g_Desc[c],0),c,0)
}

kind_add(item,colour,points)
{
	if(item < 1 || g_Kinds >= SH_KINDS)
		return

	g_KindItem[g_Kinds] = item
	g_KindColour[g_Kinds] = colour
	g_KindPoints[g_Kinds++] = points
}

kind_of(item)
{
	for(new k;k < g_Kinds;k++)
		if(g_KindItem[k] == item)
			return k

	return -1
}

most(colour)
	return clamp(p_Most[colour] ? get_pcvar_num(p_Most[colour]) : 100,1,30000)

points_of(kind)
	return g_KindPoints[kind] ? min(g_KindPoints[kind],most(g_KindColour[kind])) : most(g_KindColour[kind])

// the core: an item of this key is wanted and not in its table yet
public ARP_H9_GearMake(const key[])
{
	if(!g_Kinds || g_Kinds >= SH_KINDS)
		return 0

	for(new c;c < COLOURS;c++)
	{
		new len = strlen(g_Prefix[c])
		if(!equali(key,g_Prefix[c],len))
			continue

		new points = is_str_num(key[len]) && strlen(key[len]) < 6 ? str_to_num(key[len]) : 0
		if(points < 1)
			return 0

		// the share in steps of five, so that a glance at the name is enough
		new name[33],desc[64],share = min(points,most(c)) * 100 / most(c)
		share = share < 5 ? max(share,1) : share / 5 * 5
		formatex(name,32,"%s %d%%",g_Name[c],share)
		formatex(desc,63,"It has %d of %d points left. Use it: on or off.",min(points,most(c)),most(c))

		new item = ARP_RegisterGear(key,name,g_Name[c],"Shield",desc,0)
		kind_add(item,c,points)

		return max(item,0)
	}

	return 0
}

// the item that says these points
item_for(colour,points)
{
	if(points >= most(colour))
	{
		for(new k;k < g_Kinds;k++)
			if(g_KindColour[k] == colour && !g_KindPoints[k])
				return g_KindItem[k]

		return 0
	}

	new key[33]
	points = points < SH_STEP ? max(points,1) : points / SH_STEP * SH_STEP
	formatex(key,32,"%s%d",g_Prefix[colour],points)

	return max(ARP_ItemByKey(key),0)
}

// ARP_Inventory turns one item into another in its cell, where it can (H9Inv_Turn)
bool:turn_in_cell(id,was,now)
{
	new plugin = is_plugin_loaded("ARP_Inventory.amxx",true),temp[2],status[16]
	if(plugin < 0)
		return false

	get_plugin(plugin,temp,1,temp,1,temp,1,temp,1,status,15)
	if((!equal(status,"running") && !equal(status,"debug")) || callfunc_begin("H9Inv_Turn","ARP_Inventory.amxx") != 1)
		return false

	callfunc_push_int(id)
	callfunc_push_int(was)
	callfunc_push_int(now)

	return callfunc_end() == 1
}

// the item that is on becomes the one that says what is left
keep(id)
{
	new was = g_On[id],now = item_for(g_Colour[id],g_Points[id])
	if(!was || !now || was == now || ARP_GetUserItemNum(id,was) < 1)
		return

	g_Turn[id] = true
	g_TurnAt[id] = get_gametime()
	if(!turn_in_cell(id,was,now))
	{
		ARP_SetUserItemNum(id,was,ARP_GetUserItemNum(id,was) - 1)
		ARP_SetUserItemNum(id,now,ARP_GetUserItemNum(id,now) + 1)
	}
	g_Turn[id] = false
	g_On[id] = now

	// no room for it: it is a pack at his feet now
	if(ARP_GetUserItemNum(id,now) < 1)
		gone(id)
}

bool:kept(id)
	return !g_On[id] || g_On[id] == item_for(g_Colour[id],g_Points[id])

// the item is not his any more: the shell goes, and what the library says of its end means nothing
gone(id)
{
	if(!g_On[id])
		return

	g_On[id] = 0
	g_Next[id] = 0
	server_cmd("h9_shielding off %d",id)
}

public ARP_H9_ItemCount(id,item,old,num)
	if(id >= 1 && id <= MAX_PLAYERS && g_On[id] == item && !g_Turn[id] && num < 1)
		gone(id)

public EventDrop(Name[],Data[],Len)
{
	#pragma unused Name,Len
	return leaving(Data[0],Data[1])
}

public EventGive(Name[],Data[],Len)
{
	#pragma unused Name,Len
	return leaving(Data[0],Data[2])
}

// one that was hit a moment ago does not leave him with the points it had before
leaving(id,item)
{
	if(id < 1 || id > MAX_PLAYERS || !g_On[id] || g_On[id] != item || kept(id))
		return PLUGIN_CONTINUE

	keep(id)
	ARP_ClientPrint(id,"Your shielding has just changed. Try again.")

	return PLUGIN_HANDLED
}

// ---------------------------------------------------------------------------------------------------------------------- on and off

// an item's handler: the core calls it when the player uses one
public Shield(id,item)
{
	new kind = kind_of(item)
	if(kind < 0 || !is_user_alive(id))
		return

	if(g_On[id])
	{
		g_Next[id] = g_On[id] == item ? 0 : item
		server_cmd("h9_shielding off %d",id)
		return
	}

	raise(id,kind)
}

raise(id,kind)
{
	if(!get_pcvar_num(p_On) || !g_Ready || !cvar_exists("h9_shielding_lib"))
	{
		ARP_ClientPrint(id,"Combat shielding does not work here.")
		return
	}

	// a mech's pilot: the mech has its own armour
	if(callfunc_begin("H9Mech_Piloting","ARP_H9Mech.amxx") == 1)
	{
		callfunc_push_int(id)
		if(callfunc_end())
		{
			ARP_ClientPrint(id,"Not in a mech: it has its own armour.")
			return
		}
	}

	new colour = g_KindColour[kind],points = points_of(kind),Float:rate,Float:delay
	if(colour == BLUE || colour == VIOLET)
	{
		rate = floatmax(get_pcvar_float(p_Rate),0.0)
		delay = floatmax(get_pcvar_float(p_Delay),0.0)
	}

	g_On[id] = g_KindItem[kind]
	g_Colour[id] = colour
	g_Points[id] = points
	g_TurnAt[id] = 0.0

	server_cmd("h9_shielding map 1")
	server_cmd("h9_shielding fall %d",get_pcvar_num(p_Fall) ? 1 : 0)
	// violet is 4 to a game library that has it (h9_shielding_violet), blue's 3 to an older one
	server_cmd("h9_shielding on %d %d %d %d %.2f %.2f",id,colour == VIOLET && !cvar_exists("h9_shielding_violet") ? BLUE + 1 : colour + 1,points,most(colour),delay,rate)
	server_exec()

	ARP_ClientPrint(id,"%s is on: %d of %d points.",g_Name[colour],points,most(colour))
}

// ARP_H9Mech (callfunc): he climbs into a mech, and a shell that is on goes off as a switch-off does (the item keeps what it has left). 1 when one was on
public H9Shield_Off(id)
{
	if(id < 1 || id > MAX_PLAYERS || !g_On[id])
		return 0

	g_Next[id] = 0
	server_cmd("h9_shielding off %d",id)
	server_exec()

	return 1
}

// ARP_Inventory (callfunc): the item of the shell he has on, which his window marks worn as it marks the adventure's armour; 0 for none
public H9Shield_WornItem(id)
	return id >= 1 && id <= MAX_PLAYERS && is_user_connected(id) ? g_On[id] : 0

// /shield: off, or on with the strongest he has; of two of a kind, the one that has less
public CmdShield(id)
{
	if(!is_user_alive(id))
		return PLUGIN_HANDLED

	new item = g_On[id],best = -1
	for(new k;!item && k < g_Kinds;k++)
		if(ARP_GetUserItemNum(id,g_KindItem[k]) > 0 && (best < 0 || g_KindColour[k] > g_KindColour[best] || (g_KindColour[k] == g_KindColour[best] && points_of(k) < points_of(best))))
			best = k

	if(!item && best < 0)
	{
		ARP_ClientPrint(id,"You have no combat shielding.")
		return PLUGIN_HANDLED
	}

	// as if he used the item, so that whatever keeps him from using one keeps him from this
	ARP_UserUseItem(id,item ? item : g_KindItem[best])

	return PLUGIN_HANDLED
}

// the library: arp_h9_shield_ev <slot> <what> <points left> <the player who did it, or 0>
public CmdEvent()
{
	new text[12]
	read_argv(1,text,11)
	new id = str_to_num(text)
	read_argv(2,text,11)
	new what = str_to_num(text)
	read_argv(3,text,11)
	new points = str_to_num(text)
	read_argv(4,text,11)
	new by = str_to_num(text)

	if(id < 1 || id > MAX_PLAYERS || !is_user_connected(id))
		return PLUGIN_HANDLED

	new ret
	if(by >= 1 && by <= MAX_PLAYERS && by != id && is_user_connected(by))
		ExecuteForward(g_Fwd,ret,id,by)
	if(what == EV_HIT || what == EV_BROKE)
		ExecuteForward(g_FwdHit,ret,id)

	if(!g_On[id])
		return PLUGIN_HANDLED

	if(what == EV_BROKE)
	{
		new item = g_On[id]
		g_On[id] = 0
		g_Next[id] = 0
		ARP_SetUserItemNum(id,item,max(ARP_GetUserItemNum(id,item) - 1,0))
		ARP_ClientPrint(id,"Your %s is used up.",g_Name[g_Colour[id]])

		return PLUGIN_HANDLED
	}

	g_Points[id] = points
	if(what == EV_HIT || what == EV_BACK)
	{
		if(get_gametime() - g_TurnAt[id] >= SH_GAP)
			keep(id)

		return PLUGIN_HANDLED
	}

	// off
	keep(id)
	new next = g_Next[id]
	g_On[id] = 0
	g_Next[id] = 0

	if(what == EV_OFF)
	{
		ARP_ClientPrint(id,"%s is off: %d of %d points left.",g_Name[g_Colour[id]],points,most(g_Colour[id]))

		new kind = next ? kind_of(next) : -1
		if(kind >= 0 && is_user_alive(id) && ARP_GetUserItemNum(id,next) > 0)
			raise(id,kind)
	}

	return PLUGIN_HANDLED
}

// what could not be turned at once, and what changed without a word: another character, the switch
public Tick()
{
	new on = get_pcvar_num(p_On)
	for(new id = 1;id <= MAX_PLAYERS;id++)
	{
		if(!g_On[id])
			continue

		if(!is_user_connected(id))
			g_On[id] = 0
		else if(ARP_GetUserItemNum(id,g_On[id]) < 1)
			gone(id)
		else if(!on)
		{
			g_Next[id] = 0
			server_cmd("h9_shielding off %d",id)
		}
		else if(get_gametime() - g_TurnAt[id] >= SH_GAP && !kept(id))
			keep(id)
	}
}

public client_putinserver(id)
	forget(id)

public client_disconnect(id)
	forget(id)

forget(id)
{
	g_On[id] = 0
	g_Next[id] = 0
	g_Points[id] = 0
	g_Turn[id] = false
	g_TurnAt[id] = 0.0
}

public CmdList()
{
	server_print("shielding: arp_h9_shielding %d, ready %d, library %d, %d kinds",get_pcvar_num(p_On),g_Ready ? 1 : 0,cvar_exists("h9_shielding_lib"),g_Kinds)
	for(new k,name[33],key[33];k < g_Kinds;k++)
	{
		ARP_GetItemName(g_KindItem[k],name,32)
		ARP_GetItemKey(g_KindItem[k],key,32)
		server_print("  item %d ^"%s^" key ^"%s^" points %d",g_KindItem[k],name,key,points_of(k))
	}
	for(new id = 1;id <= MAX_PLAYERS;id++)
		if(g_On[id])
			server_print("  player %d has item %d on, %d points",id,g_On[id],g_Points[id])

	return PLUGIN_HANDLED
}

// ---------------------------------------------------------------------------------------------------------------------- the recruiters' sale (ARP_NPCs, callfunc)

// what the green one costs at a recruiter's; -1: it is not sold
public H9Shield_Price()
	return g_Ready && g_Kinds > GREEN && get_pcvar_num(p_On) ? max(get_pcvar_num(p_Price),0) : -1

// a player asks the recruiter of a side (1 the Republic, 2 the Insurrection) for one. He is told how it went; 1 when he has it. It is paid from the wallet, then from the bank
public H9Shield_Buy(id,office)
{
	new cost = H9Shield_Price(),item = g_KindItem[GREEN]
	if(cost < 0)
	{
		ARP_ClientPrint(id,"Combat shielding is not sold now.")
		return 0
	}
	if(ARP_H9_SideOf(id) != office)
	{
		ARP_ClientPrint(id,"Combat shielding is for members. Join first.")
		return 0
	}

	new wallet = ARP_GetUserWallet(id),bank = ARP_GetUserBank(id),cash = min(cost,max(wallet,0))
	if(cost - cash > max(bank,0))
	{
		ARP_ClientPrint(id,"You do not have the $%d that it costs.",cost)
		return 0
	}
	if(ARP_InvRoom(id,item,1) < 1)
	{
		ARP_ClientPrint(id,"Your inventory is full.")
		return 0
	}

	ARP_SetUserItemNum(id,item,ARP_GetUserItemNum(id,item) + 1)
	if(cash)
		ARP_SetUserWallet(id,wallet - cash)
	if(cost > cash)
		ARP_SetUserBank(id,bank - (cost - cash))

	ARP_ClientPrint(id,"You have purchased a %s.",g_Name[GREEN])

	return 1
}
